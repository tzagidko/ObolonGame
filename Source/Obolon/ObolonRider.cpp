#include "ObolonRider.h"

namespace ObolonRider
{
    static FVector Local(const FQuat& Q, double X, double Y, double Z) { return Q.RotateVector(FVector(X, Y, Z)); }
    static float Wave(float Phase, float Shift = 0) { return FMath::Sin((Phase + Shift) * UE_TWO_PI); }
    static float Smooth(float A, float B, float V) { return FMath::SmoothStep(A, B, V); }
    /** Поворот, у которого X смотрит вдоль Forward, а Z — как можно ближе к Up. */
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(); }

    constexpr double LegReach = 79.5; // от бедра до щиколотки, нога целиком 81,8 см

    static FObolonRiderPose HorsePose(const FHorse& H)
    {
        FObolonRiderPose P;
        const FQuat Seat = H.Saddle.GetRotation();
        const FVector At = H.Saddle.GetLocation();
        const float Walk = H.Gaits[0] * H.Move, Trot = H.Gaits[1] * H.Move, Canter = H.Gaits[2] * H.Move, Gallop = H.Gaits[3] * H.Move, Fast = Canter * .45f + Gallop;
        const float Breath = FMath::Sin(H.Time * 1.7f);

        // Рысь: облегчается, раз за шаг привстаёт в стременах. Кентер: таз раскачивается в такт. Галоп: стоит в стременах, спина низко.
        const float Post = Trot * (.5f + .5f * Wave(H.Phase, .1f)), Rock = Wave(H.Phase, .62f);
        const float Lift = 7 * Post + Canter * (1.5f + 1.5f * Rock) + Gallop * (5 + 2 * Rock) + 6 * H.Air;
        const float Fore = 5 * Post - 4 * Gallop - 6 * H.Air + 1.6f * Walk * Wave(H.Phase * 2, .2f) + Canter * 2.5f * Rock;
        P.Hips = At + Local(Seat, Fore - 2, 1.3f * Walk * Wave(H.Phase, .1f), 10.5f + Lift);

        // Наклон вперёд, градусов. В толчке прыжка ложится к шее, к приземлению выпрямляется.
        float Lean = 1 + 2 * Walk + Trot * (9 + 5 * (Post - .5f)) + Canter * (10 - 4 * Rock) + Gallop * (33 - 3 * Rock);
        Lean = FMath::Lerp(Lean, FMath::Lerp(36.f, 14.f, Smooth(.35f, 1, H.Leap)), H.Air) + FMath::Clamp(H.Acceleration * .012f, -11.f, 5.f);
        const float Side = FMath::Clamp(H.TurnRate * (.04f + .1f * Fast), -11.f, 11.f);
        P.Body = FRotator(H.Slope * .35f - Lean, H.Yaw + FMath::Clamp(H.TurnRate * .06f, -7.f, 7.f), Side);
        P.Curl = 7 + 5 * Fast + 6 * H.Air + .8f * Breath;
        // Голова смотрит вперёд, в поворот, а стоя лениво оглядывается.
        const float Idle = 1 - H.Move;
        P.Head = FRotator(-4 + 1.5f * Breath * Idle - 3 * Fast, H.Yaw + FMath::Clamp(H.TurnRate * .35f, -28.f, 28.f) + Idle * 13 * FMath::Sin(H.Time * .43f) * FMath::Sin(H.Time * .17f), Side * .3f);

        // Кулаки большим пальцем вверх, чуть внутрь. Ступни на перекладине, носок выше пятки, немного наружу.
        const FQuat Facing = FRotator(P.Body.Pitch * .25f, P.Body.Yaw, 0).Quaternion();
        for (int32 S = 0; S < 2; ++S)
        {
            const float Out = S ? 1 : -1;
            P.Hand(S) = H.Rein[S];
            P.HandTurn(S) = (Facing * FRotator(-14, -12 * Out, -14 * Out).Quaternion()).Rotator();
            P.Foot(S) = H.Stirrup[S] + Local(Seat, -2.5, 0, -1); // перекладина чуть впереди подушечки: ремень не режет голень
            P.FootTurn(S) = (Seat * FRotator(9 + 6 * Gallop + 4 * H.Air, 17 * Out, 0).Quaternion()).Rotator();
        }
        // Выше, чем пускают ноги, не привстать: ступни остаются в стременах, колени чуть согнуты.
        for (int32 S = 0; S < 2; ++S)
        {
            const FVector Leg = P.Hips + Local(Seat, 0, S ? 11.3 : -11.3, -1) - (P.Foot(S) + P.FootTurn(S).Quaternion().RotateVector(FVector(-9, 0, 10.6)));
            const double Flat = Leg.X * Leg.X + Leg.Y * Leg.Y, Tall = FMath::Sqrt(FMath::Max(100., LegReach * LegReach - Flat));
            P.Hips.Z -= FMath::Max(0., Leg.Z - Tall);
        }
        P.Knees = .62f;
        P.Elbows = .35f;
        P.Grip = 1;
        return P;
    }

    static FObolonRiderPose ScooterPose(const FScooter& S)
    {
        FObolonRiderPose P;
        const FQuat Board = S.Board.GetRotation();
        const FRotator Way = S.Board.Rotator();
        const float Push = FMath::Clamp(S.Push, -14.f, 14.f), Breath = FMath::Sin(S.Time * 1.9f), Jitter = S.Shake * FMath::Sin(S.Time * 31);
        // Стоит боком к ходу на треть, колени мягкие; тормозит — садится назад, разгоняется — ложится на руль.
        const float Bend = 3 + 4 * S.Share + 17 * S.Squat + .35f * FMath::Abs(Push);
        P.Hips = S.Board.TransformPositionNoScale(FVector(-13 - 4 * S.Share - .55f * Push - 8 * S.Squat, 1.5f, 18 + 90 - Bend + .4f * Jitter));
        const float Twist = 13;
        P.Body = FRotator(-8 - 5 * S.Share - Push * 1.1f - 9 * S.Squat, Way.Yaw + Twist * .6f + 5 * S.Steer, S.Lean * 1.2f);
        P.Curl = 9 + 5 * S.Share + 6 * S.Squat + .8f * Breath;
        P.Head = FRotator(-5 - 2 * S.Share + 1.2f * Breath * (1 - S.Share), Way.Yaw + 16 * S.Steer + (1 - S.Share) * 11 * FMath::Sin(S.Time * .47f) * FMath::Sin(S.Time * .19f), S.Lean * .35f);
        // Руль: кулаки сверху, большие пальцы внутрь. Линия хвата — от руки к руке.
        const FVector Bar = (S.Grip[1] - S.Grip[0]).GetSafeNormal(UE_SMALL_NUMBER, Board.GetRightVector()), Reach = Local(Board, 1, 0, -.42);
        for (int32 I = 0; I < 2; ++I)
        {
            P.Hand(I) = S.Grip[I];
            P.HandTurn(I) = Frame((Reach - Bar * (Reach | Bar)).GetSafeNormal(), I ? -Bar : Bar).Rotator();
            P.Foot(I) = S.Foot[I];
        }
        P.FootTurnLeft = (Board * FRotator(0, -5, 0).Quaternion()).Rotator();
        P.FootTurnRight = (Board * FRotator(0, 24, 0).Quaternion()).Rotator();
        P.Knees = .12f;
        P.Elbows = .75f;
        P.Grip = 1;
        return P;
    }
}

FObolonRiderPose ObolonRider::OnHorse(const FHorse& H) { return HorsePose(H); }
FObolonRiderPose ObolonRider::OnScooter(const FScooter& S) { return ScooterPose(S); }

FObolonRiderPose ObolonRider::Stand(const FVector& Ground, float Yaw)
{
    FObolonRiderPose P;
    const FQuat Q = FRotator(0, Yaw, 0).Quaternion();
    P.Hips = Ground + FVector(0, 0, 91.5);
    P.Body = FRotator(-1, Yaw, 0);
    P.Head = FRotator(-2, Yaw, 0);
    P.Curl = 4;
    for (int32 S = 0; S < 2; ++S)
    {
        const float Out = S ? 1 : -1;
        P.Hand(S) = Ground + Local(Q, 9, 27 * Out, 82);
        P.HandTurn(S) = (Q * FRotator(-78, -20 * Out, 0).Quaternion()).Rotator();
        P.Foot(S) = Ground + Local(Q, 8, 12.5 * Out, 0);
        P.FootTurn(S) = FRotator(0, Yaw + 8 * Out, 0);
    }
    P.Grip = .3f;
    P.Knees = .1f;
    P.Elbows = .3f;
    return P;
}

FObolonRiderPose ObolonRider::Tumble(const FVector& Middle, const FVector& Ground, float Yaw, float Time, float Flat, float Drop, float Up, float Flail)
{
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion(), Turn = Way * FRotator(-84 * Flat, 0, 14 * FMath::Sin(Time * 5) * Flail).Quaternion();
    FObolonRiderPose P;
    P.Body = Turn.Rotator();
    P.Curl = -9 * Flail - 5 * Drop * (1 - Up) + 26 * FMath::Sin(Up * UE_PI);
    P.Head = (Way * FRotator(-62 * Flat, 12 * Drop * (1 - Up), 0).Quaternion()).Rotator();
    // Встаёт через корточки: таз сначала подаётся назад над ступнями, потом вверх.
    const FVector Lying = Ground + FVector(0, 0, 17), Squat = Ground + Local(Way, -14, 0, 48);
    const FVector Rising = FMath::Lerp(FMath::Lerp(Lying, Squat, double(Smooth(0, .55f, Up))), Ground + FVector(0, 0, 91.5), double(Smooth(.4f, 1, Up)));
    P.Hips = FMath::Lerp(Middle, Rising, double(Drop));
    const FObolonRiderPose Tall = Stand(Ground, Yaw);
    const float Feet = Smooth(.05f, .5f, Up), Hands = Smooth(.5f, 1, Up);
    for (int32 S = 0; S < 2; ++S)
    {
        const float Out = S ? 1 : -1, Swing = FMath::Sin(Time * 11 + Out) * Flail;
        // В полёте руки навстречу земле, ноги отстают. Лежит на груди, ладони у плеч. Вставая, опирается на них.
        const FVector Shoulders = P.Hips + Turn.GetUpVector() * 45;
        const FVector Fly = Shoulders + Local(Way, 34 * Flat + 10, Out * (25 + 10 * Flail), 18 * Swing - 14 * Flat);
        const FVector Press = Ground + Local(Way, Flat < 0 ? FMath::Lerp(-24.f, -34.f, Smooth(0, .5f, Up)) : FMath::Lerp(56.f, 34.f, Smooth(0, .5f, Up)), Out * 27, 3); // на спине опирается сзади
        P.Hand(S) = FMath::Lerp(FMath::Lerp(Fly, Press, double(Drop)), Tall.Hand(S), double(Hands));
        const FQuat Open = Way * FRotator(-35 * Flat, -14 * Out, -80 * Out).Quaternion(), Flatly = Way * FRotator(0, -22 * Out, -88 * Out).Quaternion();
        P.HandTurn(S) = FQuat::Slerp(FQuat::Slerp(Open, Flatly, Drop), Tall.HandTurn(S).Quaternion(), Hands).Rotator();
        const FVector Trail = P.Hips - Turn.GetUpVector() * (80 - 9 * Flail + 9 * Drop) + Local(Way, -6 * Swing, Out * (13 + 9 * Flail), 20 * Swing * Flat);
        P.Foot(S) = FMath::Lerp(Trail, Tall.Foot(S) + Local(Way, S ? -16 * (1 - Hands) : 6 * (1 - Hands), 0, 0), double(Feet));
        const FQuat Toes = Turn * FRotator(-52 * Flat, 10 * Out, 0).Quaternion();
        P.FootTurn(S) = FQuat::Slerp(Toes, Tall.FootTurn(S).Quaternion(), Feet).Rotator();
        P.Hand(S).Z = FMath::Max(P.Hand(S).Z, Ground.Z + 3);
        P.Foot(S).Z = FMath::Max(P.Foot(S).Z, Ground.Z);
    }
    P.Grip = .18f + .1f * Hands;
    P.Knees = .25f;
    P.Elbows = FMath::Lerp(.9f, .3f, Hands);
    return P;
}

// ---------------------------------------------------------------- Оружие в руках

// Рукоять почти вертикальна: кулак охватывает её, костяшки вперёд, большой палец вверх.
FQuat ObolonRider::GripTurn() { return FRotator(-12, 0, 0).Quaternion(); }

FTransform ObolonRider::Carry(FObolonRiderPose& P, const FCarry& C)
{
    const float Ready = C.Ready * (1 - C.Low), Up = float(FRotator::NormalizeAxis(C.Aim.Pitch));
    const double Trunk = P.Body.Yaw; // грудь на ходу поворачивается за ногами, опущенное оружие идёт вместе с ней
    // Стрелок стоит вполоборота, левое плечо впереди; корпус помогает поднять и опустить ствол.
    const float Blade = 30 * Ready + 10 * (1 - C.Ready) * (1 - C.Low);
    P.Body.Pitch += Up * .34f * Ready - 3 * Ready;
    // Вокруг собственной оси корпуса, а не вокруг отвеса: иначе наклон вперёд ушёл бы вбок, и в приседе спину скосило бы вправо.
    P.Body = (P.Body.Quaternion() * FRotator(0, Blade, 0).Quaternion()).Rotator();
    P.Twist -= Blade * .7f;
    P.Head = FQuat::Slerp(P.Head.Quaternion(), FRotator(Up * .9f - 5, C.Aim.Yaw, 9).Quaternion(), Ready).Rotator();

    // Место рукояти: у плеча, на поясе, поперёк груди. Плечо берём от позы корпуса, поэтому от него оружие не отрывается.
    const FQuat Chest = P.Body.Quaternion(), Way = FRotator(0, C.Yaw + FMath::FindDeltaAngleDegrees(double(C.Yaw), Trunk) * (1 - C.Ready), 0).Quaternion();
    const FVector Shoulder = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 16, 45));
    const FQuat Shot = C.Aim.Quaternion();
    const FVector AtShoulder = Shoulder + Shot.RotateVector(FVector(C.Stock + 5 - C.Kick, -3, 3.5));
    const FVector AtBelt = Shoulder + Way.RotateVector(FVector(24 - C.Kick, 1, -26));
    const FVector AtChest = Shoulder + Way.RotateVector(FVector(24, -5, -22));
    FVector Grip = FMath::Lerp(FMath::Lerp(AtBelt, AtChest, double(C.Low)), AtShoulder, double(Ready));
    Grip += Way.RotateVector(C.Sway * (1 - .7 * Ready));
    Grip += Way.RotateVector(FVector(-1, -1, -7) * C.Reload + FVector(-3, 3, -11 + 5 * P.Curl / 19) * C.Raise);
    const FQuat Down = (Way * FRotator(-27, -24, 0).Quaternion()), Across = (Way * FRotator(33, -52, -12).Quaternion());
    FQuat Turn = FQuat::Slerp(FQuat::Slerp(Down, Across, C.Low), Shot * FRotator(C.Kick * .9f, 0, 0).Quaternion(), Ready);
    Turn = Turn * FRotator(16 * C.Reload - 38 * C.Raise, 0, -24 * C.Reload).Quaternion();

    const FTransform Gun(Turn, Grip);
    P.HandRight = Grip;
    P.HandTurnRight = (Turn * GripTurn()).Rotator();
    // Левая: снизу под цевьём, большой палец вдоль ствола. На перезарядке идёт к магазину и обратно.
    // Далеко внизу или вверху цевьё не достать — ладонь съезжает по нему ближе к рукояти.
    FVector Fore = FMath::Lerp(C.Fore, FVector(12, -2, -13), double(C.Reload));
    const FVector Left = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, -17, 44));
    for (int32 I = 0; I < 6; ++I) Fore.X = FMath::Max(8., Fore.X - 1.3 * FMath::Max(0., FVector::Dist(Gun.TransformPositionNoScale(Fore), Left) - 58));
    P.HandLeft = FMath::Lerp(Gun.TransformPositionNoScale(Fore), Left + Way.RotateVector(FVector(16, 4, -36)), double(Smooth(.25f, .8f, C.Raise))); // новое оружие ещё за спиной
    // До магазина у пояса рука дотягивается не из всякого наклона: ладонь останавливается, где может.
    if (const FVector Out = P.HandLeft - Left; Out.SizeSquared() > 54 * 54) P.HandLeft = FMath::Lerp(P.HandLeft, Left + Out.GetSafeNormal() * 54, double(C.Reload));
    P.HandTurnLeft = (Turn * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1))).Rotator();
    P.Grip = .82f;
    P.Elbows = FMath::Lerp(.45f, .7f, Ready);
    P.Plumb = Ready;
    return Gun;
}

FObolonRiderPose ObolonRider::Mix(const FObolonRiderPose& A, const FObolonRiderPose& B, float Part)
{
    if (Part <= 0) return A;
    if (Part >= 1) return B;
    const double T = Part;
    auto Turn = [Part](const FRotator& X, const FRotator& Y) { return FQuat::Slerp(X.Quaternion(), Y.Quaternion(), Part).Rotator(); };
    FObolonRiderPose P;
    P.Hips = FMath::Lerp(A.Hips, B.Hips, T);
    P.Body = Turn(A.Body, B.Body);
    P.Head = Turn(A.Head, B.Head);
    for (int32 S = 0; S < 2; ++S)
    {
        P.Hand(S) = FMath::Lerp(A.Hand(S), B.Hand(S), T);
        P.Foot(S) = FMath::Lerp(A.Foot(S), B.Foot(S), T);
        P.HandTurn(S) = Turn(A.HandTurn(S), B.HandTurn(S));
        P.FootTurn(S) = Turn(A.FootTurn(S), B.FootTurn(S));
    }
    P.Curl = FMath::Lerp(A.Curl, B.Curl, Part);
    P.Twist = FMath::Lerp(A.Twist, B.Twist, Part);
    P.Tilt = FMath::Lerp(A.Tilt, B.Tilt, Part);
    P.ToeLeft = FMath::Lerp(A.ToeLeft, B.ToeLeft, Part);
    P.ToeRight = FMath::Lerp(A.ToeRight, B.ToeRight, Part);
    P.Grip = FMath::Lerp(A.Grip, B.Grip, Part);
    P.Knees = FMath::Lerp(A.Knees, B.Knees, Part);
    P.Elbows = FMath::Lerp(A.Elbows, B.Elbows, Part);
    P.Plumb = FMath::Lerp(A.Plumb, B.Plumb, Part);
    return P;
}

FObolonRiderPose ObolonRider::Climb(const FObolonRiderPose& Foot, const FObolonRiderPose& Ride, const FTransform& Seat, bool bHorse, float Part)
{
    Part = FMath::Clamp(Part, 0.f, 1.f);
    const FQuat Q = Seat.GetRotation();
    const FVector From = Q.UnrotateVector(Foot.Hips - Seat.GetLocation());
    const int32 Near = From.Y > 0 ? 1 : 0, Far = 1 - Near; // с какой стороны стоял: та нога и первая
    const float Out = Near ? 1 : -1;
    if (!bHorse)
    {
        // Самокат: ближняя нога встаёт на платформу, потом вторая.
        FObolonRiderPose P = Mix(Foot, Ride, Smooth(0, 1, Part));
        for (int32 S = 0; S < 2; ++S)
        {
            const float T = S == Near ? Smooth(0, .6f, Part) : Smooth(.4f, 1, Part);
            P.Foot(S) = FMath::Lerp(Foot.Foot(S), Ride.Foot(S), double(T)) + FVector(0, 0, 15 * FMath::Sin(T * UE_PI));
            const float Reach = Smooth(0, .65f, Part);
            P.Hand(S) = FMath::Lerp(Foot.Hand(S), Ride.Hand(S), double(Reach)) + FVector(0, 0, 7 * FMath::Sin(Reach * UE_PI));
        }
        return P;
    }
    // Лошадь: нога в стремя, толчок, другая нога через круп, садится.
    auto Key = [&](double HX, double HY, double HZ, const FVector& FarFoot, float Lean, float Yaw, float Loose)
    {
        FObolonRiderPose P = Ride;
        P.Hips = Seat.GetLocation() + Q.RotateVector(FVector(HX, HY * Out, HZ));
        P.Body = (Q * FRotator(-Lean, -Yaw * Out, 0).Quaternion()).Rotator();
        P.Head = (Q * FRotator(-14, -Yaw * .4f * Out, 0).Quaternion()).Rotator();
        P.Foot(Far) = Seat.GetLocation() + Q.RotateVector(FVector(FarFoot.X, FarFoot.Y * Out, FarFoot.Z));
        P.FootTurn(Far) = (Q * FRotator(-20 * Loose, -Yaw * Out, 0).Quaternion()).Rotator();
        P.Curl = 14;
        P.Knees = .3f;
        return P;
    };
    FObolonRiderPose Keys[6] = {Foot,
        Key(-8, 58, -68, FVector(-22, 62, -160), 12, 62, 0),   // стоит у бока, нога в стремени
        Key(-6, 40, 4, FVector(-34, 50, -62), 24, 40, 1),      // поднялся на стремени
        Key(-3, 16, 25, FVector(-74, 6, 24), 34, 14, 1),       // нога над крупом
        Key(-1, 3, 22, FVector(-34, -49, -4), 20, 3, .6f),     // перенёс
        Ride};
    static const float Times[] = {0, .3f, .56f, .74f, .87f, 1};
    int32 I = 0;
    while (I < 4 && Part > Times[I + 1]) ++I;
    const float T = (Part - Times[I]) / (Times[I + 1] - Times[I]);
    FObolonRiderPose P = Mix(Keys[I], Keys[I + 1], Smooth(0, 1, T));
    // Места ведёт гладкая кривая через все ключи, а не ломаная с остановками.
    auto Curve = [&](auto&& Pick)
    {
        auto Slope = [&](int32 K) { return K == 0 || K == 5 ? FVector::ZeroVector : (Pick(Keys[K + 1]) - Pick(Keys[K - 1])) / (Times[K + 1] - Times[K - 1]); };
        const double H = Times[I + 1] - Times[I], X = T, X2 = X * X, X3 = X2 * X;
        return Pick(Keys[I]) * (2 * X3 - 3 * X2 + 1) + Slope(I) * (H * (X3 - 2 * X2 + X)) + Pick(Keys[I + 1]) * (3 * X2 - 2 * X3) + Slope(I + 1) * (H * (X3 - X2));
    };
    P.Hips = Curve([](const FObolonRiderPose& K) { return K.Hips; });
    P.Foot(Far) = Curve([Far](const FObolonRiderPose& K) { return K.Foot(Far); });
    // Нога поднимается в стремя по дуге.
    const float Step = Smooth(0, .3f, Part);
    P.Foot(Near) = FMath::Lerp(Foot.Foot(Near), Ride.Foot(Near), double(Step)) + Q.RotateVector(FVector(0, Out * 12, 14)) * FMath::Sin(Step * UE_PI);
    return P;
}

// ---------------------------------------------------------------- Скелет

FName FObolonRiderRig::NameOf(int32 Bone)
{
    static const TCHAR* Names[] = {TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("neck_01"), TEXT("head"),
        TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"),
        TEXT("clavicle_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"),
        TEXT("lid_top_l"), TEXT("lid_bottom_l"), TEXT("lid_top_r"), TEXT("lid_bottom_r")};
    static const TCHAR* Digits[] = {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")};
    if (Bone < Fingers) return FName(Names[Bone]);
    if (Bone >= Toes) return FName(Bone == Toes ? TEXT("ball_l") : TEXT("ball_r"));
    const int32 I = Bone - Fingers;
    return FName(*FString::Printf(TEXT("%s_0%d_%s"), Digits[I % 15 / 3], I % 3 + 1, I < 15 ? TEXT("l") : TEXT("r")));
}

bool FObolonRiderRig::Init(TFunctionRef<bool(FName, FVector&)> Find)
{
    bReady = false;
    for (int32 I = 0; I < Count; ++I)
        if (!Find(NameOf(I), Rest[I]) && I < LidTop) return false; // без век и пальцев можно
    const FVector Right = (Rest[UpperArmR] - Rest[UpperArm]).GetSafeNormal(), Up = FVector::UpVector, Forward = FVector::CrossProduct(Right, Up).GetSafeNormal();
    RestBody = FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat();
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 F = Fingers + 15 * S;
        const FVector Wrist = Rest[Hand + S * Side], Knuckles = Rest[F + 6], Thumbs = (Rest[F + 3] - Rest[F + 12]).GetSafeNormal();
        Along[S] = (Knuckles - Wrist).GetSafeNormal();
        RestHand[S] = FRotationMatrix::MakeFromXZ(Along[S], Thumbs).ToQuat(); // X — к костяшкам, Z — к большому пальцу
        Palm[S] = RestHand[S].GetRightVector() * (S ? -1 : 1);               // из ладони наружу
        if (!Find(FName(S ? TEXT("ball_r") : TEXT("ball_l")), RestToe[S])) return false;
        FVector Toe = RestToe[S];
        Toe -= Rest[Foot + S * Side];
        Toe.Z = 0;
        RestFoot[S] = FRotationMatrix::MakeFromXZ(Toe, Up).ToQuat();
    }
    return bReady = true;
}

// Поворот, переводящий исходные направление и сгиб в новые.
static FQuat Align(const FVector& FromDir, const FVector& FromBend, const FVector& ToDir, const FVector& ToBend)
{
    return FRotationMatrix::MakeFromXZ(ToDir, ToBend).ToQuat() * FRotationMatrix::MakeFromXZ(FromDir, FromBend).ToQuat().Inverse();
}

// Сустав между A и B при длинах костей U и L, сгиб в сторону Bend.
static FVector Joint(const FVector& A, FVector& B, double U, double L, const FVector& Bend, FVector& Out)
{
    FVector Dir = (B - A).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
    const double D = FMath::Clamp((B - A).Size(), FMath::Abs(U - L) + 1, (U + L) * .998);
    B = A + Dir * D;
    const double X = (D * D + U * U - L * L) / (2 * D);
    Out = (Bend - Dir * (Bend | Dir)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    return A + Dir * X + Out * FMath::Sqrt(FMath::Max(0., U * U - X * X));
}

void FObolonRiderRig::Solve(const FObolonRiderPose& P, const FVector& Origin)
{
    const FQuat Body = P.Body.Quaternion(), Back = RestBody.Inverse();
    auto Bent = [&](float Share, float Hip = 0) { return Body * FRotator(P.Curl * Share, P.Twist * Hip, P.Tilt * Hip).Quaternion() * Back; };
    Turn[Pelvis] = Bent(.55f, 1);
    Turn[Spine1] = Bent(.25f, .66f);
    Turn[Spine2] = Bent(-.12f, .3f);
    Turn[Spine3] = Bent(-.5f);
    Turn[Head] = P.Head.Quaternion() * Back;
    Turn[Neck] = FQuat::Slerp(Turn[Spine3], Turn[Head], .5f);
    At[Pelvis] = PelvisAt = P.Hips - Origin;
    for (int32 I = Spine1; I <= Head; ++I) Child(I, I - 1);
    for (int32 S = 0; S < 2; ++S)
    {
        Arm(P, S, Origin);
        Leg(P, S, Origin);
        Grasp(S, P.Grip);
        // Моргает: веки сходятся вокруг оси глаз.
        const FVector Axis = Turn[Head].RotateVector(RestBody.GetRightVector());
        Turn[LidTop + 2 * S] = FQuat(Axis, FMath::DegreesToRadians(19 * P.Blink)) * Turn[Head];
        Turn[LidBottom + 2 * S] = FQuat(Axis, FMath::DegreesToRadians(-14 * P.Blink)) * Turn[Head];
    }
}

void FObolonRiderRig::BlendFrom(const FObolonRiderRig& From, const FVector& Shift, float Part)
{
    if (Part >= 1) return;
    for (int32 I = 0; I < Count; ++I)
    {
        Turn[I] = FQuat::Slerp(From.Turn[I], Turn[I], Part);
        At[I] = FMath::Lerp(From.At[I] + Shift, At[I], double(Part));
    }
    PelvisAt = FMath::Lerp(From.PelvisAt + Shift, PelvisAt, double(Part));
}

FTransform FObolonRiderRig::GetPalm(int32 S) const
{
    const FQuat& Fist = Turn[Hand + S * Side];
    return FTransform(Fist * RestHand[S], At[Hand + S * Side] + Fist.RotateVector(Along[S] * 8.2 + Palm[S] * 2.6));
}

void FObolonRiderRig::Arm(const FObolonRiderPose& P, int32 S, const FVector& Origin)
{
    const int32 K = S * Side, C = Clavicle + K, U = UpperArm + K, L = LowerArm + K, H = Hand + K;
    const float Out = S ? 1 : -1;
    const FQuat Chest = Turn[Spine3] * RestBody, Fist = P.HandTurn(S).Quaternion() * RestHand[S].Inverse();
    // Предмет лежит в ладони, а не в запястье.
    Hold[S] = Fist.RotateVector(Along[S] * 8.2 + Palm[S] * 2.6);
    FVector Wrist = P.Hand(S) - Origin - Hold[S];

    // Ключица тянется за рукой.
    Turn[C] = Turn[Spine3];
    Child(C, Spine3);
    const double Upper = (Rest[L] - Rest[U]).Size(), Lower = (Rest[H] - Rest[L]).Size();
    const FVector Shoulder = At[C] + Turn[C].RotateVector(Rest[U] - Rest[C]), Reach = Chest.UnrotateVector(Wrist - Shoulder);
    const double Far = FMath::Clamp(Reach.Size() / (Upper + Lower), 0., 1.2);
    const float Swing = float(FMath::Clamp(Reach.X / 60, -.4, 1.) * 13 * Far), Shrug = float(FMath::Clamp(Reach.Z / 60 + .15, 0., 1.) * 22);
    Turn[C] = Chest * FRotator(0, -Out * Swing, -Out * Shrug).Quaternion() * RestBody.Inverse();
    Child(U, C);

    FVector Bend;
    // Локоть висит. У согнутой руки кисть рядом с плечом, и «вниз» от наклонённой груди — уже почти назад: локоть вывернуло бы вверх, к уху.
    const FVector Pole = FMath::Lerp(Chest.RotateVector(FVector(-.45, Out * P.Elbows, -.8)), FRotator(0, P.Body.Yaw, 0).RotateVector(FVector(-.1, Out * P.Elbows, -1)), double(P.Plumb));
    const FVector Elbow = Joint(At[U], Wrist, Upper, Lower, Pole, Bend);
    const FVector Line = (Rest[H] - Rest[U]).GetSafeNormal(), Mid = Rest[L] - Rest[U];
    const FVector RestBend = (Mid - Line * (Mid | Line)).GetSafeNormal();
    Turn[U] = Align(Rest[L] - Rest[U], RestBend, Elbow - At[U], Bend);
    Turn[L] = Align(Rest[H] - Rest[L], RestBend, Wrist - Elbow, Bend);
    At[L] = Elbow;
    At[H] = Wrist;
    Turn[H] = Fist;

    // Кисть развёрнута относительно предплечья: разворот делят предплечье и плечо, иначе рукав перекрутится у запястья.
    const FVector Axis = (Wrist - Elbow).GetSafeNormal();
    const FQuat Off = Fist * Turn[L].Inverse();
    double Angle = 2 * FMath::Atan2(FVector(Off.X, Off.Y, Off.Z) | Axis, Off.W) * Out;
    while (Angle > UE_DOUBLE_PI * 1.55) Angle -= 2 * UE_DOUBLE_PI; // только внутрь, как у живой руки
    while (Angle < -UE_DOUBLE_PI * .45) Angle += 2 * UE_DOUBLE_PI;
    Angle *= Out;
    Turn[L] = FQuat(Axis, Angle * .62) * Turn[L];
    Turn[U] = FQuat((Elbow - At[U]).GetSafeNormal(), Angle * .22) * Turn[U];
}

void FObolonRiderRig::Leg(const FObolonRiderPose& P, int32 S, const FVector& Origin)
{
    const int32 K = S * Side, T = Thigh + K, C = Calf + K, F = Foot + K;
    const float Out = S ? 1 : -1;
    Turn[F] = P.FootTurn(S).Quaternion() * RestFoot[S].Inverse();
    Turn[Toes + S] = P.FootTurn(S).Quaternion() * FRotator(P.Toe(S), 0, 0).Quaternion() * RestFoot[S].Inverse();
    // Опора — подошва под подушечкой ступни, 9 см впереди щиколотки.
    FVector Ankle = P.Foot(S) - Origin + P.FootTurn(S).Quaternion().RotateVector(FVector(-9, 0, Rest[F].Z));
    Child(T, Pelvis);
    FVector Bend;
    const FVector Pole = P.Body.Quaternion().RotateVector(FRotator(0, P.Twist, 0).RotateVector(FVector(1, Out * P.Knees, .15)));
    const FVector Knee = Joint(At[T], Ankle, (Rest[C] - Rest[T]).Size(), (Rest[F] - Rest[C]).Size(), Pole, Bend);
    const FVector Line = (Rest[F] - Rest[T]).GetSafeNormal(), Front = RestBody.GetForwardVector(), RestBend = (Front - Line * (Front | Line)).GetSafeNormal();
    Turn[T] = Align(Rest[C] - Rest[T], RestBend, Knee - At[T], Bend);
    Turn[C] = Align(Rest[F] - Rest[C], RestBend, Ankle - Knee, Bend);
    At[C] = Knee;
    At[F] = Ankle;
}

void FObolonRiderRig::Grasp(int32 S, float Grip)
{
    const FQuat& Fist = Turn[Hand + S * Side];
    const FVector Across = FVector::CrossProduct(Along[S], Palm[S]).GetSafeNormal(); // вокруг неё пальцы сгибаются к ладони
    static const float Curl[] = {70, 92, 48};
    for (int32 D = 0; D < 5; ++D)
    {
        float Sum = 0;
        for (int32 J = 0; J < 3; ++J)
        {
            FQuat Bend;
            if (D == 0)
            {
                // Большой палец ложится поперёк, навстречу остальным.
                static const float Thumb[] = {24, 30, 34};
                Sum += Thumb[J] * Grip;
                const FVector Tip = (Rest[Fingers + 15 * S + 2] - Rest[Fingers + 15 * S]).GetSafeNormal();
                Bend = FQuat(FVector::CrossProduct(Tip, (Palm[S] + Along[S] * .55).GetSafeNormal()).GetSafeNormal(), FMath::DegreesToRadians(Sum));
            }
            else
            {
                Sum += Curl[J] * Grip;
                Bend = FQuat(Across, FMath::DegreesToRadians(Sum));
            }
            Turn[Fingers + 15 * S + 3 * D + J] = Fist * Bend;
        }
    }
}
