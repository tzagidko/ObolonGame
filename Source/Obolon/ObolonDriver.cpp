#include "ObolonDriver.h"
#include "ObolonRider.h"

namespace ObolonDriver
{
    // Руль: середина обода, его радиус, «вверх» по плоскости обода (от водителя), середина сиденья.
    static const FVector Rim(158.2, -45.6, 150.6), RimUp(.828, 0, .56), Seat(111, -48.4, 118.5), Knob(150, 12, 133), Key(171, -25, 139);
    constexpr double RimRadius = 19;
    // Петли передних дверей, ручка снаружи и внутри от петли, для левой двери.
    static const FVector Hinge(201.1, -98, 0), Outer(-94, -3.5, 136), Inner(-68, 11, 117);

    static float Smooth(float A, float B, float T) { return FMath::SmoothStep(A, B, T); }
    /** Кисть: X — от запястья к костяшкам, Z — к большому пальцу. */
    static FQuat Turn(const FVector& X, const FVector& Z) { return FRotationMatrix::MakeFromXZ(X, Z).ToQuat(); }

    struct FPoint { float T; FVector V; };
    /** Гладкая кривая через точки. Две одинаковые подряд — остановка. */
    static FVector Track(TConstArrayView<FPoint> P, float T)
    {
        const int32 N = P.Num();
        if (T <= P[0].T) return P[0].V;
        if (T >= P[N - 1].T) return P[N - 1].V;
        int32 I = 0;
        while (I < N - 2 && T > P[I + 1].T) ++I;
        auto Slope = [&](int32 K) -> FVector
        {
            if (K <= 0 || K >= N - 1) return FVector::ZeroVector;
            const FVector A = (P[K].V - P[K - 1].V) / (P[K].T - P[K - 1].T), B = (P[K + 1].V - P[K].V) / (P[K + 1].T - P[K].T);
            FVector S;
            // По каждой оси без перелёта: где направление меняется, точка — остановка.
            for (int32 J = 0; J < 3; ++J) S[J] = A[J] * B[J] <= 0 ? 0 : 2 * A[J] * B[J] / (A[J] + B[J]);
            return S;
        };
        const double H = P[I + 1].T - P[I].T, X = (T - P[I].T) / H, X2 = X * X, X3 = X2 * X;
        return P[I].V * (2 * X3 - 3 * X2 + 1) + Slope(I) * (H * (X3 - 2 * X2 + X)) + P[I + 1].V * (3 * X2 - 2 * X3) + Slope(I + 1) * (H * (X3 - X2));
    }

    static FRotator Angles(const FVector& V) { return FRotator(V.X, V.Y, V.Z); }
    /** Секунда посадки без переползания: справа в 2,3 с, когда дверь уже хлопнула, герой перебирается на своё место, и часы стоят. */
    constexpr float CrossAt = 2.3f;
    static float Clock(float T, bool bRight) { return !bRight || T < CrossAt ? T : FMath::Max(CrossAt, T - Crosses); }
}

FObolonRiderPose ObolonDriver::AtWheel(const FCab& C)
{
    FObolonRiderPose P;
    const FQuat Q = C.Car.GetRotation();
    const float Breath = FMath::Sin(C.Time * 1.5f), Rattle = C.Shake * .35f * FMath::Sin(C.Time * 31);
    // Корпус качается против поворота и толчков, таз прижат к сиденью.
    const float Roll = FMath::Clamp(-C.Side * 1.5f, -7.f, 7.f), Pitch = FMath::Clamp(C.Push * .9f, -5.f, 3.f);
    const FVector Hips = Seat + FVector(0, 0, .25 * Rattle);
    P.Body = (Q * FRotator(4 + Pitch + .4f * Breath, 30 * C.Back, Roll).Quaternion()).Rotator();
    P.Twist = -24 * C.Back;
    P.Curl = 5 - .6f * Breath;
    P.Head = (Q * FRotator(-3 - 3 * C.Back, FMath::Lerp(C.Look, 104.f, C.Back), Roll * .3f).Quaternion()).Rotator();
    P.Hips = C.Car.TransformPosition(Hips);

    // Руки на «без четверти три», вместе с рулём.
    const FVector Axis = FVector(0, 1, 0) ^ RimUp; // к водителю и вверх
    for (int32 S = 0; S < 2; ++S)
    {
        const double Out = S ? 1 : -1, A = FMath::DegreesToRadians(C.Steer);
        // Руль вправо: левая рука идёт от водителя, правая — к нему.
        const FVector Along = FVector(0, 1, 0) * FMath::Cos(A) - RimUp * FMath::Sin(A);
        FVector At = Rim + Along * (Out * RimRadius);
        // Большой палец сверху; кисть идёт за ободом наполовину, остальное добирает хват.
        const FQuat With = FQuat(Axis.GetSafeNormal(), -A * .55);
        FQuat Hand = With * Turn(FVector(.9, -.16 * Out, -.38), FVector(.42, 0, .9));
        float Grip = .82f;
        if (S && C.Shift > 0)
        {
            const float Part = Smooth(0, 1, C.Shift);
            At = FMath::Lerp(At, Knob + FVector(-1, 0, 2), double(Part)) + FVector(-5, 0, 7) * FMath::Sin(Part * UE_PI);
            Hand = FQuat::Slerp(Hand, Turn(FVector(.86, .05, -.5), FVector(.1, -1, .05)), Part);
            Grip = FMath::Lerp(Grip, .7f, Part);
        }
        P.Hand(S) = C.Car.TransformPosition(At);
        P.HandTurn(S) = (Q * Hand).Rotator();
        (S ? P.GripRight : P.GripLeft) = Grip;
    }
    // Правая нога на газе и тормозе, левая у сцепления.
    const FVector Gas(170 + 3.5 * C.Gas, -29, 96.5 - 1.5 * C.Gas), Stop(170 + 4 * C.Brake, -42.5, 97.5 - 1.5 * C.Brake), Rest(159, -58, 97), Clutch(169.5 + 4 * C.Clutch, -56, 98 - 1.5 * C.Clutch);
    const float ToBrake = Smooth(0, .35f, C.Brake), ToClutch = Smooth(0, .4f, C.Clutch);
    P.FootRight = C.Car.TransformPosition(FMath::Lerp(Gas, Stop, double(ToBrake)) + FVector(-3, 0, 2.5) * FMath::Sin(ToBrake * UE_PI));
    P.FootTurnRight = (Q * FRotator(33 - 9 * FMath::Max(C.Gas * (1 - ToBrake), C.Brake), 6, 0).Quaternion()).Rotator();
    P.FootLeft = C.Car.TransformPosition(FMath::Lerp(Rest, Clutch, double(ToClutch)) + FVector(-2, 0, 2.5) * FMath::Sin(ToClutch * UE_PI));
    P.FootTurnLeft = (Q * FRotator(14 + 18 * ToClutch - 9 * C.Clutch, -6, 0).Quaternion()).Rotator();
    P.Grip = .82f;
    P.Wrist = 1;
    P.Knees = .12f;
    P.Elbows = .28f;
    P.Supple = 3;
    return P;
}

float ObolonDriver::Length(bool bRight, bool bOut) { return (bOut ? Leaves : Boards) + (bRight ? Crosses : 0); }

FTransform ObolonDriver::Spot(bool bRight)
{
    const double Out = bRight ? 1 : -1;
    return FTransform(FRotator(0, -62 * Out, 0), FVector(84, 156 * Out, 0));
}

float ObolonDriver::Door(float T, bool bRight)
{
    // Открывает настежь; пока забирается, дверь сама отходит назад, оттуда её и тянут.
    T = Clock(T, bRight);
    return 62 * Smooth(OpensAt, .88f, T) - 34 * Smooth(1.25f, 1.9f, T) - 28 * Smooth(2.f, ShutsAt, T);
}

FVector ObolonDriver::Handle(bool bRight, float Angle, bool bInside)
{
    FVector P = Hinge + FRotator(0, Angle, 0).RotateVector(bInside ? Inner : Outer);
    if (bRight) P.Y = -P.Y;
    return P;
}

FObolonRiderPose ObolonDriver::Board(const FObolonRiderPose& Foot, const FObolonRiderPose& Ride, const FTransform& Car, bool bRight, float T)
{
    const float Full = Length(bRight, false);
    T = FMath::Clamp(T, 0.f, Full);
    // Справа путь тот же в зеркале, а потом герой перебирается через кожух мотора на своё место.
    const float Late = bRight ? FMath::Clamp(T - CrossAt, 0.f, Crosses) : 0, At = Clock(T, bRight);
    const float Cross = bRight ? Smooth(0, Crosses, Late) : 0;
    const FTransform Inv = Car.Inverse();
    const double Out = bRight ? 1 : -1;
    const int32 Near = bRight ? 1 : 0, Far = 1 - Near; // ближняя к двери рука и нога — та, что остаётся снаружи последней
    auto Side = [Out](const FVector& V) { return FVector(V.X, V.Y * Out, V.Z); };
    auto Local = [&](const FVector& V) { FVector L = Inv.TransformPosition(V); L.Y *= Out; return L; }; // «наружу» всегда плюс

    // Земля под героем бывает выше или ниже, чем под колёсами.
    const FVector HipsWas = Local(Foot.Hips), FootNear = Local(Foot.Foot(Near)), FootFar = Local(Foot.Foot(Far));
    const double Ground = HipsWas.Z - 91.5;
    FObolonRiderPose P = Foot;

    // Таз: у двери, шаг назад от её края, на подножку, пригнувшись внутрь, на сиденье.
    const FVector Stands(84, 153, Ground + 90);
    const FPoint Hips[] = {{0, HipsWas}, {.3f, Stands}, {.62f, FVector(79, 158, Ground + 90)}, {.92f, FVector(84, 146, Ground + 90)}, {1.14f, FVector(88, 131, Ground + 90)}, {1.28f, FVector(92, 113, 104)},
        {1.5f, FVector(106, 90, 131)}, {1.82f, FVector(113, 62, 127)}, {2.1f, FVector(111, 48.4, 118.5)}, {Boards, FVector(111, 48.4, 118.5)}};
    // Корпус: тангаж (плюс — назад), курс (плюс — внутрь машины), крен.
    const FPoint Body[] = {{0, FVector(-2, 62, 0)}, {.3f, FVector(-4, 64, 0)}, {.62f, FVector(-2, 60, 0)}, {.92f, FVector(-8, 62, 0)}, {1.18f, FVector(-20, 52, 0)}, {1.5f, FVector(-34, 30, 0)},
        {1.82f, FVector(-15, 9, 0)}, {2.03f, FVector(-10, -16, -19)}, {2.2f, FVector(-5, -12, -10)}, {2.5f, FVector(2, 0, 0)}, {Boards, FVector(4, 0, 0)}};
    const FPoint Head[] = {{0, FVector(-10, 60, 0)}, {.3f, FVector(-16, 50, 0)}, {.92f, FVector(-24, 50, 0)}, {1.5f, FVector(-30, 20, 0)}, {1.85f, FVector(-8, -20, 0)}, {2.15f, FVector(-16, -48, 0)}, {2.5f, FVector(-14, 12, 0)}, {Boards, FVector(-3, 0, 0)}};
    // Ближняя нога встаёт на подножку, последней заходит в кабину; дальняя идёт внутрь первой.
    const FVector Step(70, 80, 53.5);
    const FPoint LegNear[] = {{0, FootNear}, {.84f, FootNear}, {1.0f, FMath::Lerp(FootNear, Step, .55) + FVector(0, 0, 26)}, {1.14f, Step}, {1.66f, Step}, {1.84f, FVector(112, 84, 112)}, {2.04f, FVector(159, 58, 97)}, {Boards, FVector(159, 58, 97)}};
    const FPoint LegFar[] = {{0, FootFar}, {1.1f, FootFar}, {1.3f, FVector(96, 112, 74)}, {1.52f, FVector(135, 66, 118)}, {1.74f, FVector(170, 30, 97)}, {Boards, FVector(170, 29, 96.5)}};

    const FVector H = Side(Track(Hips, At)), B = Track(Body, At), E = Track(Head, At);
    FVector Slide = FVector::ZeroVector;
    if (bRight)
    {
        // Правое сиденье стоит впереди левого на 14 см и выше на 4. Перебрался через кожух: приподнялся, переставил ноги, сел.
        const double On = Smooth(1.5f, 2.1f, At) * (1 - Cross);
        Slide = FVector(14 * On, -96.8 * Cross, 4 * On + 13 * FMath::Sin(Cross * UE_PI));
    }
    P.Hips = Car.TransformPosition(H + Slide);
    const FQuat Q = Car.GetRotation();
    // Слева «внутрь» — вправо по курсу, справа — влево.
    auto Yawed = [&](const FVector& V) { return Q * Angles(FVector(V.X, -V.Y * Out, -V.Z * Out)).Quaternion(); };
    P.Body = Yawed(B).Rotator();
    P.Head = Yawed(E).Rotator();
    P.Curl = 5 + 22 * Smooth(1, 1.4f, At) * (1 - Smooth(1.6f, 2.05f, At)) + 8 * FMath::Sin(Cross * UE_PI);
    P.Twist = 0;
    P.Tilt = 0;
    P.Knees = .25f;
    P.Elbows = .3f;
    P.Supple = 4;
    P.Wrist = 1;
    P.KneeLeft = P.KneeRight = P.ElbowLeft = P.ElbowRight = FVector::ZeroVector;

    auto Leg = [&](int32 S, TConstArrayView<FPoint> Path, float Lifts, float Lands, const FVector& Ends)
    {
        FVector At_ = Side(Track(Path, At));
        if (bRight)
        {
            // Ноги переставляются по очереди: сначала дальняя от двери.
            const float Part = S == Far ? Smooth(0, .55f, Late / Crosses) : Smooth(.4f, 1, Late / Crosses);
            if (Late > 0) At_ = FMath::Lerp(At_, Ends, double(Part)) + FVector(0, 0, 13 * FMath::Sin(Part * UE_PI));
        }
        P.Foot(S) = Car.TransformPosition(At_);
        const float Up = Smooth(Lifts, Lands, At);
        P.FootTurn(S) = FQuat::Slerp(Foot.FootTurn(S).Quaternion(), Ride.FootTurn(S).Quaternion(), Up).Rotator();
        // В воздухе носок вниз.
        P.FootTurn(S) = (P.FootTurn(S).Quaternion() * FRotator(-22 * FMath::Sin(Up * UE_PI), 0, 0).Quaternion()).Rotator();
    };
    Leg(Near, LegNear, .84f, 2.04f, Inv.TransformPosition(Ride.Foot(Near)));
    Leg(Far, LegFar, 1.1f, 1.74f, Inv.TransformPosition(Ride.Foot(Far)));

    // Ближняя рука ведёт дверь: ручка снаружи, обод руля или спинка, ручка изнутри. Дальняя — стойка, потом руль и ключ.
    struct FHold { float T; FVector At; FQuat Turn; float Grip; };
    const float Angle = Door(At, bRight);
    const FQuat Swing = FRotator(0, -Out * Angle, 0).Quaternion();
    auto Lay = [&](int32 S, TConstArrayView<FHold> Path)
    {
        int32 I = 0;
        while (I < Path.Num() - 2 && At > Path[I + 1].T) ++I;
        const FHold &A = Path[I], &Z = Path[I + 1];
        const float Part = Smooth(0, 1, (At - A.T) / (Z.T - A.T));
        const double Far_ = FVector::Dist(A.At, Z.At);
        P.Hand(S) = Car.TransformPosition(FMath::Lerp(A.At, Z.At, double(Part)) + FVector(0, 0, FMath::Min(9., Far_ * .12) * FMath::Sin(Part * UE_PI)));
        P.HandTurn(S) = (Q * FQuat::Slerp(A.Turn, Z.Turn, Part)).Rotator();
        (S ? P.GripRight : P.GripLeft) = FMath::Lerp(A.Grip, Z.Grip, Part);
    };
    auto Own = [&](int32 S, float When, const FObolonRiderPose& From, const FVector& Move = FVector(0))
    {
        const float Grip = S ? From.GripRight : From.GripLeft;
        return FHold{When, Inv.TransformPosition(From.Hand(S)) + Move, Q.Inverse() * From.HandTurn(S).Quaternion(), Grip < 0 ? From.Grip : Grip};
    };
    // Ладонь на ручке снаружи: пальцами под неё, внутри — на себя.
    const FQuat Pulls = Swing * Turn(Side(FVector(.25, -.95, .1)), FVector(.1, 0, 1)), Shuts = Swing * Turn(Side(FVector(.5, .8, -.1)), FVector(.1, 0, 1));
    const FVector OuterAt = Handle(bRight, Angle, false), InnerAt = Handle(bRight, Angle, true);
    const FQuat Props = Turn(Side(FVector(.8, .1, .1)), FVector(-.05, 0, 1));
    const FVector Post = Side(FVector(103, 97, 166)), Ring = Side(FVector(146, 60, 146));
    const bool bEnds = bRight && Late > 0; // справа руль берут, только перебравшись
    {
        // На высадке и на посадке одна и та же дорога.
        const FHold Path[] = {Own(Near, 0, Foot), {TakesAt, OuterAt, Pulls, .75f}, {.74f, OuterAt, Pulls, .75f}, {1.12f, Side(FVector(120, 104, 142)), Props, .35f}, {1.45f, bRight ? Side(FVector(128, 60, 130)) : Ring, Props, .6f},
            {1.82f, bRight ? Side(FVector(128, 60, 130)) : Ring, Props, .6f}, {2.02f, InnerAt, Shuts, .7f}, {ShutsAt, InnerAt, Shuts, .7f}, Own(Near, 2.6f, Ride), Own(Near, Boards, Ride)};
        Lay(Near, Path);
        if (bEnds)
        {
            // Дверь захлопнул до того, как перебрался; дальше опирается о сиденье и тянется к рулю.
            const float Part = Smooth(.35f, 1, Late / Crosses);
            P.Hand(Near) = FMath::Lerp(P.Hand(Near), Ride.Hand(Near), double(Part));
            P.HandTurn(Near) = FQuat::Slerp(P.HandTurn(Near).Quaternion(), Ride.HandTurn(Near).Quaternion(), Part).Rotator();
        }
    }
    {
        // Справа до руля не достать: опирается о кожух мотора, через него и перебирается.
        const FQuat Palm = Turn(Side(FVector(.9, -.3, -.3)), FVector(.2, -.2 * Out, 1));
        const FHold Cover{1.95f, Side(FVector(132, 9, 121)), Palm, .1f}, Leans{2.5f, Side(FVector(132, 9, 121)), Palm, .1f};
        const FHold Keyed{2.74f, Key, Turn(FVector(.9, .2, -.1), FVector(.1, -.3, 1)), .9f}, KeyOff{2.84f, Key, Turn(FVector(.9, .2, -.1), FVector(.1, .5, .8)), .9f};
        const FHold Path[] = {Own(Far, 0, Foot), Own(Far, .6f, Foot, Side(FVector(4, -3, 4))), {1.02f, Post, Turn(Side(FVector(.45, -.85, .2)), FVector(.1, .1, 1)), .7f}, {1.5f, Post, Turn(Side(FVector(.45, -.85, .2)), FVector(.1, .1, 1)), .7f},
            bRight ? Cover : Own(Far, 1.95f, Ride), bRight ? Leans : Own(Far, KeyAt, Ride), bRight ? Own(Far, 2.74f, Ride) : Keyed, bRight ? Own(Far, 2.84f, Ride) : KeyOff, Own(Far, Boards, Ride)};
        Lay(Far, Path);
        if (bEnds)
        {
            const float Part = Smooth(.3f, .9f, Late / Crosses);
            P.Hand(Far) = FMath::Lerp(P.Hand(Far), Ride.Hand(Far), double(Part));
            P.HandTurn(Far) = FQuat::Slerp(P.HandTurn(Far).Quaternion(), Ride.HandTurn(Far).Quaternion(), Part).Rotator();
        }
    }
    P.Grip = .5f;
    P.Index = 0;
    P.Loose = 0;
    P.Pinch = 0;
    // От того, как стоял, и к тому, как сидит, — без щелчка.
    if (At < .3f) P = ObolonRider::Mix(Foot, P, Smooth(0, .3f, At));
    const float Ends = Smooth(2.35f, Boards, At);
    return Ends > 0 ? ObolonRider::Mix(P, Ride, Ends) : P;
}
