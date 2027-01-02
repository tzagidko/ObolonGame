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

// ---------------------------------------------------------------- Оружие в руках. Пистолеты — в ObolonCarry.cpp

// Рукоять почти вертикальна: кулак охватывает её, костяшки вперёд, большой палец вверх.
FQuat ObolonRider::GripTurn() { return FRotator(-12, 0, 0).Quaternion(); }

namespace ObolonRider
{
    static float Bump(float A, float B, float C, float D, float V) { return Smooth(A, B, V) * (1 - Smooth(C, D, V)); }
    /** Путь через точки: от одной к другой с остановкой в каждой. */
    static FVector Path(float T, std::initializer_list<TPair<float, FVector>> Points)
    {
        const TPair<float, FVector>* Was = Points.begin();
        for (const auto& P : Points)
        {
            if (T <= P.Key) return Was == &P ? P.Value : FMath::Lerp(Was->Value, P.Value, double(Smooth(Was->Key, P.Key, T)));
            Was = &P;
        }
        return Was->Value;
    }

    /** Корпус к цели. Вокруг собственной оси, а не вокруг отвеса: иначе наклон вперёд ушёл бы вбок, и в приседе спину скосило бы вправо. */
    static void Face(FObolonRiderPose& P, const FCarry& C, float Ready, float Blade, float Up, float Roll)
    {
        P.Body.Pitch += Up * .34f * Ready - 3 * Ready;
        P.Body = (P.Body.Quaternion() * FRotator(0, Blade, 0).Quaternion()).Rotator();
        P.Twist -= Blade * .7f;
        P.Head = FQuat::Slerp(P.Head.Quaternion(), FRotator(Up * .9f - 5, C.Aim.Yaw, Roll).Quaternion(), Ready).Rotator();
    }

    /** Один удар: замах, попадание, проводка. Точки — от своего плеча: вперёд, наружу, вверх. Поворот — оружия или кулака. */
    struct FBlow { FVector Back, Hit, End; FRotator TurnBack, TurnHit, TurnEnd; float Yaw; bool bLeft; };
    static FBlow BlowOf(EBlow B)
    {
        switch (B)
        {
        case EBlow::SlashRight: return {FVector(6, 24, 6), FVector(50, -6, 0), FVector(30, -40, -14), FRotator(-6, 70, -50), FRotator(-52, 8, -70), FRotator(-48, -74, -80), 26, false};
        case EBlow::SlashLeft: return {FVector(24, -36, 4), FVector(52, 0, 2), FVector(26, 34, -6), FRotator(-30, -84, 70), FRotator(-52, -4, 70), FRotator(-40, 74, 60), -22, false};
        case EBlow::Thrust: return {FVector(2, 14, -14), FVector(56, -10, -2), FVector(34, -6, -8), FRotator(-52, 6, 0), FRotator(-58, -4, 0), FRotator(-50, -6, 0), 22, false};
        case EBlow::Heavy: return {FVector(-4, 10, 30), FVector(50, -8, 2), FVector(32, -18, -40), FRotator(40, 8, -10), FRotator(-46, -6, -14), FRotator(-96, -12, -20), 30, false};
        case EBlow::PunchLeft: return {FVector(16, 2, -8), FVector(55, 14, 3), FVector(38, 10, 0), FRotator(30, 14, 30), FRotator(2, 6, 70), FRotator(12, 6, 50), -18, true};
        case EBlow::PunchHeavy: return {FVector(-2, 22, -14), FVector(44, -18, 8), FVector(28, -30, 6), FRotator(20, 40, -40), FRotator(8, -52, -60), FRotator(6, -80, -60), 38, false};
        default: return {FVector(12, 4, -10), FVector(55, -14, 3), FVector(38, -10, 0), FRotator(30, -14, -30), FRotator(2, -6, -70), FRotator(12, -6, -50), 24, false};
        }
    }

    // Нож, граната и кулаки: опущенная рука просто идёт вместе с шагом, поднятая работает от плеча.
    static FHeld OneHand(FObolonRiderPose& P, const FCarry& C)
    {
        const FObolonRiderPose Free = P;
        const bool bFists = C.Hold == EHold::Fists, bThrow = C.Hold == EHold::Throw, bBlow = C.Blow != EBlow::None;
        const float Up = float(FRotator::NormalizeAxis(C.Aim.Pitch));
        // Удар начинается из стойки и в неё же возвращается.
        const float Ready = FMath::Max3(C.Ready * (1 - C.Low), bBlow ? Bump(0, .12f, .8f, 1, C.BlowAt) : 0.f, C.bTossing ? Bump(0, .01f, .75f, 1, C.Toss) : 0.f);
        const FBlow Blow = BlowOf(C.Blow);
        const float Wind = bBlow ? Bump(0, .28f, .3f, .46f, C.BlowAt) : 0, Go = bBlow ? Bump(.3f, .44f, .62f, 1, C.BlowAt) : 0;
        Face(P, C, Ready, C.Blade * Ready + Blow.Yaw * (Wind - Go) + (C.bTossing ? 26 * (Bump(0, .01f, .1f, .3f, C.Toss) - Bump(.1f, .35f, .6f, 1, C.Toss)) : bThrow ? 22 * Ready : 0), Up, 0);
        if (bBlow) P.Body.Pitch -= 7 * Go;

        const FQuat Chest = P.Body.Quaternion(), Way = FRotator(0, C.Yaw, 0).Quaternion();
        const FVector Shoulder = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 16, 45)), Left = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, -17, 44));
        const FQuat Tilted = FRotator(Up * .55f, C.Yaw, 0).Quaternion(); // удар идёт туда, куда смотрят, но руки за взглядом поднимаются не полностью
        FHeld H;

        // Правая
        FVector Rest = Free.HandRight + Way.RotateVector(FVector(3, 1.5, 4) + C.Sway * .3f + C.LowOffset);
        const FQuat Hang = Free.HandTurnRight.Quaternion() * GripTurn().Inverse();
        FVector At;
        FQuat Turn;
        if (bThrow)
        {
            const FVector Back(-14, 15, 19), Off(46, -2, 26), End(36, -20, -26);
            At = Shoulder + Way.RotateVector(C.bTossing ? Path(C.Toss, {{0.f, Back}, {.32f, Off}, {.62f, End}, {1.f, End}}) : Back);
            Turn = Way * (C.bTossing ? FRotator(FMath::Lerp(96.f, -40.f, Smooth(0, .6f, C.Toss)), 0, 0) : FRotator(96, 0, 0)).Quaternion();
        }
        else if (bFists)
        {
            At = Shoulder + Way.RotateVector(FVector(25, -9, 1));
            Turn = Way * FRotator(52, -26, -18).Quaternion();
        }
        else
        {
            At = Shoulder + Way.RotateVector(FVector(29, -2, -17));
            Turn = Way * FRotator(-12, -16, -8).Quaternion();
        }
        At += Way.RotateVector(C.Sway * .4f);
        // Левая
        FVector LeftAt;
        FQuat LeftTurn;
        if (bThrow) { LeftAt = Left + Way.RotateVector(FVector(43, 3, 9) * (1 - .6f * (C.bTossing ? Smooth(.1f, .5f, C.Toss) : 0))); LeftTurn = Way * Frame(FVector(.9, .1, .4), FVector(-.3, .5, .8)); }
        else { LeftAt = Left + Way.RotateVector(bFists ? FVector(32, 8, 3) : FVector(27, 9, -9)); LeftTurn = Way * Frame(FVector(.55, .35, .75), FVector(-.6, .65, .3)); }
        if (C.Guard > 0 && !bThrow)
        {
            // Блок: кулаки у висков или клинок поперёк груди.
            At = FMath::Lerp(At, Shoulder + Way.RotateVector(bFists ? FVector(25, -13, 13) : FVector(31, -15, 5)), double(C.Guard));
            LeftAt = FMath::Lerp(LeftAt, Left + Way.RotateVector(bFists ? FVector(27, 12, 14) : FVector(27, 15, -2)), double(C.Guard));
            if (!bFists) Turn = FQuat::Slerp(Turn, Way * FRotator(6, -84, 0).Quaternion(), C.Guard);
        }

        if (bBlow)
        {
            // Рука, которая бьёт, идёт по дуге; вторая остаётся у лица.
            const FVector From = Blow.bLeft ? Left : Shoulder;
            const FVector Guard = Way.UnrotateVector((Blow.bLeft ? LeftAt : At) - From);
            const FQuat Held = Tilted.Inverse() * (Blow.bLeft ? LeftTurn * GripTurn().Inverse() : Turn);
            const FVector Spot = Path(C.BlowAt, {{0.f, Guard}, {.28f, Blow.Back}, {.31f, Blow.Back}, {.45f, Blow.Hit}, {.62f, Blow.End}, {1.f, Guard}});
            const float T = C.BlowAt;
            const FQuat Bent = T < .3f ? FQuat::Slerp(Held, Blow.TurnBack.Quaternion(), Smooth(0, .28f, T)) : T < .45f ? FQuat::Slerp(Blow.TurnBack.Quaternion(), Blow.TurnHit.Quaternion(), Smooth(.3f, .43f, T))
                : T < .62f ? FQuat::Slerp(Blow.TurnHit.Quaternion(), Blow.TurnEnd.Quaternion(), Smooth(.45f, .62f, T)) : FQuat::Slerp(Blow.TurnEnd.Quaternion(), Held, Smooth(.62f, 1, T));
            (Blow.bLeft ? LeftAt : At) = From + Tilted.RotateVector(Spot);
            (Blow.bLeft ? LeftTurn : Turn) = Tilted * Bent;
            if (Blow.bLeft) LeftTurn = LeftTurn * GripTurn();
            // Пустая рука уходит с дороги у клинка.
            else if (!bFists) LeftAt += Way.RotateVector(FVector(-8, -3, 8)) * Bump(.28f, .45f, .7f, 1, T);
        }
        FVector Grip = FMath::Lerp(Rest, At, double(Ready));
        FQuat Hold = FQuat::Slerp(Hang, Turn, Ready);
        // Из рюкзака: рука поднимается из-за спины снизу.
        if (C.Raise > 0) Grip += Way.RotateVector(FVector(-14, 5, -12)) * Smooth(0, 1, C.Raise);
        H.Gun = FTransform(Hold, Grip);
        P.HandRight = Grip;
        P.HandTurnRight = (Hold * GripTurn()).Rotator();

        if (Ready > 0)
        {
            P.HandLeft = FMath::Lerp(Free.HandLeft, LeftAt, double(Ready));
            P.HandTurnLeft = FQuat::Slerp(Free.HandTurnLeft.Quaternion(), LeftTurn, Ready).Rotator();
        }
        if (C.bPlace && C.Away > 0) { if (C.bBack) FromBack(P, H, C, C.Fore, Free); else FromBelt(P, H, C, Way, Free); }
        P.ElbowLeft *= 1 - Ready;
        P.ElbowRight *= 1 - Ready;
        P.Grip = FMath::Lerp(P.Grip, .85f, FMath::Max(Ready, bFists ? 0.f : .75f));
        P.Elbows = FMath::Lerp(P.Elbows, .55f, Ready);
        P.Plumb = 0;
        return H;
    }
}

ObolonRider::FHeld ObolonRider::Carry(FObolonRiderPose& P, const FCarry& C)
{
    if (C.Hold == EHold::Pistol) return Pistol(P, C);
    if (C.Hold > EHold::Pistol) return OneHand(P, C);
    const FObolonRiderPose Free = P;
    const float Ready = C.Ready * (1 - C.Low), Up = float(FRotator::NormalizeAxis(C.Aim.Pitch));
    const double Trunk = P.Body.Yaw; // грудь на ходу поворачивается за ногами, опущенное оружие идёт вместе с ней
    // Стрелок стоит вполоборота, левое плечо впереди; корпус помогает поднять и опустить ствол.
    // Заряжает — левое плечо ещё дальше вперёд, к гнезду. Выстрел толкает правое назад.
    // Прикладом: правое плечо назад, потом вперёд вместе с ударом.
    const bool bButt = C.Blow == EBlow::Butt;
    const float Wind = bButt ? Bump(0, .28f, .3f, .46f, C.BlowAt) : 0, Go = bButt ? Bump(.3f, .44f, .62f, 1, C.BlowAt) : 0;
    Face(P, C, Ready, FMath::Lerp(C.Blade * Ready + 10 * (1 - C.Ready) * (1 - C.Low), 24.f, LoadWork(C)) + 26 * (Wind - Go) - C.Blade * Ready * Go, Up, 9 * (1 - Go));
    if (bButt) P.Body.Pitch -= 7 * Go;
    P.Body = (P.Body.Quaternion() * FRotator(.5f * C.Kick, .9f * C.Kick, 0).Quaternion()).Rotator();

    // Место рукояти: у плеча, на поясе, поперёк груди. Плечо берём от позы корпуса, поэтому от него оружие не отрывается.
    const FQuat Chest = P.Body.Quaternion(), Way = FRotator(0, C.Yaw + FMath::FindDeltaAngleDegrees(double(C.Yaw), Trunk) * (1 - C.Ready), 0).Quaternion();
    const FVector Shoulder = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 16, 45));
    const FQuat Shot = C.Aim.Quaternion();
    const FVector AtShoulder = Shoulder + Shot.RotateVector(FVector(C.Stock + 5 - C.Kick, -3, 3.5) + C.ReadyOffset);
    const FVector AtBelt = Shoulder + Way.RotateVector(FVector(24 - C.Kick, 1, -26) + C.LowOffset);
    const FVector AtChest = Shoulder + Way.RotateVector(FVector(24, -5, -22) + C.LowOffset);
    FVector Grip = FMath::Lerp(FMath::Lerp(AtBelt, AtChest, double(C.Low)), AtShoulder, double(Ready));
    Grip += Way.RotateVector(C.Sway * (1 - .7 * Ready));
    Grip += Way.RotateVector(FVector(-3, 3, -11 + 5 * P.Curl / 19) * C.Raise);
    const FQuat Down = (Way * FRotator(-27, -24, 0).Quaternion()), Across = (Way * FRotator(33, -52, -12).Quaternion());
    FQuat Turn = FQuat::Slerp(FQuat::Slerp(Down, Across, C.Low), Shot * FRotator(C.Kick * 1.1f, 0, -.6f * C.Kick).Quaternion(), Ready);
    Turn = Turn * FRotator(-38 * C.Raise, 0, 0).Quaternion();
    LoadPose(P, C, Shoulder, Way, Up, Grip, Turn);
    if (bButt)
    {
        // Ствол уходит к левому плечу, приклад описывает дугу справа налево на высоте груди и лица.
        const FQuat Straight = FRotator(Up * .4f, C.Yaw, 0).Quaternion(), Was = Straight.Inverse() * Turn;
        const FQuat Back = FRotator(34, -34, -14).Quaternion(), Hit = FRotator(16, -112, -18).Quaternion(), End = FRotator(10, -132, -18).Quaternion();
        const FVector Rest = Straight.UnrotateVector(Grip - Shoulder);
        const float T = C.BlowAt;
        Grip = Shoulder + Straight.RotateVector(Path(T, {{0.f, Rest}, {.28f, FVector(15, 8, -16)}, {.31f, FVector(15, 8, -16)}, {.45f, FVector(42, -15, -3)}, {.62f, FVector(35, -27, -1)}, {1.f, Rest}}));
        Turn = Straight * (T < .3f ? FQuat::Slerp(Was, Back, Smooth(0, .28f, T)) : T < .45f ? FQuat::Slerp(Back, Hit, Smooth(.3f, .44f, T)) : T < .62f ? FQuat::Slerp(Hit, End, Smooth(.45f, .62f, T)) : FQuat::Slerp(End, Was, Smooth(.62f, 1, T)));
    }

    FHeld H;
    H.Gun = FTransform(Turn, Grip);
    const FTransform& Gun = H.Gun;
    P.HandRight = Grip;
    P.HandTurnRight = (Turn * GripTurn()).Rotator();
    // Левая: снизу под цевьём, большой палец вдоль ствола.
    // Далеко внизу или вверху цевьё не достать — ладонь съезжает по нему ближе к рукояти.
    FVector Fore = C.Fore;
    const FVector Left = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, -17, 44));
    for (int32 I = 0; I < 6; ++I) Fore.X = FMath::Max(8., Fore.X - 1.3 * FMath::Max(0., FVector::Dist(Gun.TransformPositionNoScale(Fore), Left) - 58));
    P.HandLeft = FMath::Lerp(Gun.TransformPositionNoScale(Fore), Left + Way.RotateVector(FVector(16, 4, -36)), double(Smooth(.25f, .8f, C.Raise))); // новое оружие ещё за спиной
    P.HandTurnLeft = (Turn * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1))).Rotator();
    P.ElbowLeft = P.ElbowRight = FVector::ZeroVector;
    P.Grip = .82f;
    if (C.ReloadAt > 0 || C.Bolt > 0) LoadLong(P, H, C, Left, Shoulder, Way, Fore);
    else if (C.Trick) IdleLong(P, H, C, Left, Shoulder, Way, Fore);
    if (C.bPlace && C.Away > 0) { if (C.bCase) FromCase(P, H, C, Fore, Free); else FromBack(P, H, C, Fore, Free); }
    P.Elbows = FMath::Lerp(.45f, .7f, Ready);
    P.Plumb = Ready;
    return H;
}

// Хват одной руки. Пока он не задан, рука сжата, как другая.
static void Loosen(FObolonRiderPose& P, int32 S, float To, float Weight)
{
    float& G = S ? P.GripRight : P.GripLeft;
    G = FMath::Lerp(G < 0 ? P.Grip : G, To, Weight);
}

void ObolonRider::Reach(FObolonRiderPose& P, const FVector& Aim, float Yaw, float Weight, bool bLeft)
{
    if (Weight <= 0) return;
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    // За спину и поперёк груди рука не идёт: наружу до 95 градусов, внутрь до 65. Дальше она держится границы и опускается (герой пробегает мимо).
    FVector Side = Way.UnrotateVector(Aim - P.Hips);
    const double Out = bLeft ? -1 : 1, Far = Side.Size2D();
    if (Far < 12) return;
    const double Turned = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(Side.Y * Out, Side.X)) - 15), Kept = FMath::DegreesToRadians(FMath::Clamp(Turned, -80., 80.) + 15);
    const float W = Smooth(0, 1, Weight) * (1 - Smooth(10, 60, float(FMath::Abs(Turned) - 80)));
    if (W <= 0) return;
    Side = FVector(FMath::Cos(Kept) * Far, FMath::Sin(Kept) * Far * Out, Side.Z);
    const FVector Point = P.Hips + Way.RotateVector(Side);
    // За низким предметом герой наклоняется.
    const FVector Shoulder0 = P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, 16, 45));
    const double Low = FMath::Clamp((Shoulder0.Z - Point.Z - 40) / 60, 0., 1.);
    P.Body.Pitch -= 24 * float(Low) * W;
    P.Curl += 9 * float(Low) * W;
    P.Hips += Way.RotateVector(FVector(-5, 0, -16)) * Low * W;
    const FVector Shoulder = P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, bLeft ? -16 : 16, 45));
    const FVector To = Shoulder + (Point - Shoulder).GetClampedToMaxSize(54);
    FVector& Hand = bLeft ? P.HandLeft : P.HandRight;
    FRotator& Turn = bLeft ? P.HandTurnLeft : P.HandTurnRight;
    Hand = FMath::Lerp(Hand, To, double(W));
    Turn = FQuat::Slerp(Turn.Quaternion(), Frame((To - Shoulder).GetSafeNormal(UE_SMALL_NUMBER, Way.GetForwardVector()), Way.RotateVector(FVector(0, bLeft ? .5 : -.5, .85))), W).Rotator();
    if (P.GripRight >= 0) Loosen(P, bLeft ? 0 : 1, .3f, W);
    else if (!bLeft) P.Grip = FMath::Lerp(P.Grip, .3f, W);
    if (!bLeft) P.Index *= 1 - W;
}

void ObolonRider::Treat(FObolonRiderPose& P, float Yaw, float Time, float Weight)
{
    if (Weight <= 0) return;
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    const double W = Smooth(0, 1, Weight);
    P.Head = FQuat::Slerp(P.Head.Quaternion(), FRotator(-34, Yaw - 8, 0).Quaternion(), float(W)).Rotator();
    P.Curl += 7 * float(W);
    const FVector Chest = P.Hips + P.Body.Quaternion().RotateVector(FVector(0, 0, 38));
    const FVector Arm = Chest + Way.RotateVector(FVector(31, 5, -14 + .8 * FMath::Sin(Time * 2.3)));
    // Правая обматывает предплечье: ходит вокруг него кругом.
    const FVector Round = Chest + Way.RotateVector(FVector(29, -6, -13)) + Way.RotateVector(FVector(7.5 * FMath::Cos(Time * 6.5), 2 * FMath::Sin(Time * 1.1), 7.5 * FMath::Sin(Time * 6.5)));
    P.HandLeft = FMath::Lerp(P.HandLeft, Arm, W);
    P.HandTurnLeft = FQuat::Slerp(P.HandTurnLeft.Quaternion(), Way * Frame(FVector(.35, .92, .1), FVector(.3, 0, .95)), float(W)).Rotator();
    P.HandRight = FMath::Lerp(P.HandRight, Round, W);
    P.HandTurnRight = FQuat::Slerp(P.HandTurnRight.Quaternion(), Way * Frame(FVector(.6, -.75, -.1), FVector(.4, .2, .9)), float(W)).Rotator();
    for (int32 S = 0; S < 2; ++S) Loosen(P, S, .55f, float(W));
    P.Index *= 1 - float(W);
    P.Wrist *= 1 - float(W);
    P.Elbows = FMath::Lerp(P.Elbows, .4f, float(W));
}

void ObolonRider::LeanOver(FObolonRiderPose& P, const FTransform& Edge, float Time, float Weight)
{
    if (Weight <= 0) return;
    const double W = Smooth(0, 1, Weight);
    const FQuat Way = FRotator(0, Edge.Rotator().Yaw, 0).Quaternion();
    const float Breath = FMath::Sin(Time * 1.5f), Shift = FMath::Sin(Time * .31f); // дышит и изредка переносит вес
    P.Hips += Way.RotateVector(FVector(-9, 2.2 * Shift, -3 + .25 * Breath)) * W;
    P.Body.Pitch -= (27 + .5f * Breath) * float(W);
    P.Body.Roll += 1.6f * Shift * float(W);
    P.Curl += 13 * float(W);
    P.Head.Pitch += 9 * float(W); // смотрит вперёд, а не в подоконник
    const FVector At = Edge.GetLocation();
    P.HandLeft = FMath::Lerp(P.HandLeft, At + Way.RotateVector(FVector(15, -3, 7.5)), W);
    P.HandRight = FMath::Lerp(P.HandRight, At + Way.RotateVector(FVector(11, 7, 5)), W);
    P.HandTurnLeft = FQuat::Slerp(P.HandTurnLeft.Quaternion(), Way * Frame(FVector(.62, .78, .05), FVector(.1, 0, 1)), float(W)).Rotator();
    P.HandTurnRight = FQuat::Slerp(P.HandTurnRight.Quaternion(), Way * Frame(FVector(.66, -.75, 0), FVector(.1, 0, 1)), float(W)).Rotator();
    for (int32 S = 0; S < 2; ++S) Loosen(P, S, .35f, float(W));
    P.Index *= 1 - float(W);
    P.Wrist *= 1 - float(W);
    P.Elbows = FMath::Lerp(P.Elbows, .9f, float(W));
}

void ObolonRider::SitDown(FObolonRiderPose& P, const FTransform& Edge, float Time, float Weight)
{
    if (Weight <= 0) return;
    const double W = Smooth(0, 1, Weight);
    const FQuat Way = FRotator(0, Edge.Rotator().Yaw, 0).Quaternion();
    const FVector At = Edge.GetLocation();
    const float Breath = FMath::Sin(Time * 1.5f), Shift = FMath::Sin(Time * .27f);
    P.Hips = FMath::Lerp(P.Hips, At + Way.RotateVector(FVector(-15, .8 * Shift, 11.5 + .2 * Breath)), W);
    P.Body.Pitch -= (9 + .6f * Breath) * float(W);
    P.Curl += 9 * float(W);
    P.Head.Pitch += 5 * float(W);
    for (int32 S = 0; S < 2; ++S)
    {
        const double Out = S ? 1 : -1;
        FVector Foot = At + Way.RotateVector(FVector(S ? 27 : 33, 13 * Out, 0));
        Foot.Z = P.Foot(S).Z;
        P.Foot(S) = FMath::Lerp(P.Foot(S), Foot, W);
        P.FootTurn(S) = FQuat::Slerp(P.FootTurn(S).Quaternion(), Way * FRotator(0, 9 * Out, 0).Quaternion(), float(W)).Rotator();
        // Ладони лежат на бёдрах.
        P.Hand(S) = FMath::Lerp(P.Hand(S), At + Way.RotateVector(FVector(9, 14.5 * Out, 21)), W);
        P.HandTurn(S) = FQuat::Slerp(P.HandTurn(S).Quaternion(), Way * Frame(FVector(.93, -.22 * Out, -.22), FVector(.12, -.62 * Out, .7)), float(W)).Rotator();
        Loosen(P, S, .3f, float(W));
    }
    P.Index *= 1 - float(W);
    P.Wrist *= 1 - float(W);
    P.Knees = FMath::Lerp(P.Knees, .3f, float(W));
    P.Elbows = FMath::Lerp(P.Elbows, .6f, float(W));
}

void ObolonRider::LeanBack(FObolonRiderPose& P, float Yaw, float Room, float Time, float Weight)
{
    if (Weight <= 0 || Room <= 0) return;
    const double W = Smooth(0, 1, Weight), Back = FMath::Min(double(Room), 34.);
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    // Таз отходит к стене, ступни — вполовину меньше: опора остаётся под телом. Плечи добирают наклоном.
    const double Seat = Back * .8, Step = Back * .45;
    P.Hips += Way.RotateVector(FVector(-Seat, 0, -2.4 - .035 * Seat)) * W;
    P.Body.Pitch += FMath::RadiansToDegrees(FMath::Atan2(Back - Seat, 44.)) * float(W);
    P.Curl += (3 + .4f * FMath::Sin(Time * 1.5f)) * float(W);
    P.Head.Pitch -= 4 * float(W);
    P.FootLeft += Way.RotateVector(FVector(-Step + 7, 0, 0)) * W;
    P.FootRight += Way.RotateVector(FVector(-Step - 3, 0, 0)) * W;
}

void ObolonRider::Take(FObolonRiderPose& P, int32 S, const FVector& At, const FQuat& Turn, float Grip, float Weight)
{
    if (Weight <= 0) return;
    P.Hand(S) = FMath::Lerp(P.Hand(S), At, double(Weight));
    P.HandTurn(S) = FQuat::Slerp(P.HandTurn(S).Quaternion(), Turn, Weight).Rotator();
    Loosen(P, S, Grip, Weight);
    FVector& Elbow = S ? P.ElbowRight : P.ElbowLeft;
    Elbow *= 1 - Weight;
    P.Elbows = FMath::Lerp(P.Elbows, .32f, Weight);
    if (!S) { P.Pinch *= 1 - Weight; return; }
    P.Index *= 1 - Weight;
    P.Wrist *= 1 - Weight;
    P.Loose *= 1 - Weight;
}

void ObolonRider::Flinch(FObolonRiderPose& P, const FVector& Push)
{
    const double Size = Push.Size2D();
    if (Size < .01) return;
    const FVector In = FRotator(0, P.Body.Yaw, 0).UnrotateVector(Push);
    P.Body.Pitch -= float(In.X) * 11; // удар в грудь отбрасывает назад, в спину — вперёд
    P.Body.Roll += float(In.Y) * 10;
    P.Head.Pitch -= float(In.X) * 9;
    P.Curl += 5 * float(Size);
    const FVector Shift = Push * 5 - FVector(0, 0, 2.5 * Size);
    P.Hips += Shift * .5;
    P.HandLeft += Shift;
    P.HandRight += Shift;
}

void ObolonRider::Wince(FObolonRiderPose& P, int32 Limb, float Yaw, float Size)
{
    if (Size < .01f) return;
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    if (Limb < 2)
    {
        // Плечо отбрасывает назад. Левая рука при этом срывается с цевья, правая держит рукоять.
        const float Out = Limb ? 1 : -1;
        P.Body = (P.Body.Quaternion() * FRotator(0, 17 * Out * Size, 6 * Out * Size).Quaternion()).Rotator();
        if (!Limb) { P.HandLeft += Local(Way, -9, -5, -17) * Size; Loosen(P, 0, .35f, Size); }
        P.Head.Yaw += 9 * Out * Size;
        return;
    }
    if (Limb < 4)
    {
        // Колено подламывается: таз уходит вниз и к раненой ноге.
        const float Out = Limb == 3 ? 1 : -1;
        const FVector Drop = Local(Way, 2, 6 * Out, -15) * Size;
        P.Hips += Drop;
        P.HandLeft += Drop * .8;
        P.HandRight += Drop * .8;
        P.Body.Roll += 7 * Out * Size;
        P.Curl += 9 * Size;
        P.Knees += .15f * Size;
        return;
    }
    P.Head = (P.Head.Quaternion() * FRotator(16 * Size, 14 * Size, 0).Quaternion()).Rotator();
}

void ObolonRider::Favour(FObolonRiderPose& P, int32 S, float Yaw, float Phase, float Going, float Weight)
{
    if (Weight <= .01f) return;
    const float Out = S ? 1 : -1;
    // Опора на раненую ногу — половина шага от её касания: в это время корпус валится на неё и проседает.
    const float Own = FMath::Frac(Phase - (S ? .5f : 0)), On = Own < .5f ? FMath::Sin(Own * 2 * UE_PI) : 0;
    const float Sag = FMath::Lerp(.45f, On, Going) * Weight;
    const FVector Drop = Local(FRotator(0, Yaw, 0).Quaternion(), 0, 4 * Out, -6.5) * Sag;
    P.Hips += Drop;
    P.HandLeft += Drop;
    P.HandRight += Drop;
    P.Body.Roll += 6 * Out * Sag;
    P.Body.Pitch -= 5 * Weight;
    P.Curl += 5 * Weight;
}

void ObolonRider::Signal(FObolonRiderPose& P, ESign Sign, const FVector& To, float Yaw, float Time, float Weight)
{
    if (Weight <= 0) return;
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    const float W = Smooth(0, 1, Weight);
    const FVector Shoulder = P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, -16, 45));
    const FVector Aim = ((To - Shoulder) * FVector(1, 1, .3)).GetSafeNormal(UE_SMALL_NUMBER, Way.GetForwardVector());
    FVector Hand;
    FQuat Turn;
    switch (Sign)
    {
    case ESign::There: // вытянутая рука, ладонь ребром, два коротких тычка
        Hand = Shoulder + Aim * (47 + 5 * FMath::Sin(Time * 9)) + FVector(0, 0, 6);
        Turn = Frame(Aim, Way.RotateVector(FVector(0, .4, .9)));
        break;
    case ESign::Stop: // поднятая ладонь
        Hand = Shoulder + Local(Way, 27, -9, 25);
        Turn = Frame(FVector::UpVector + Way.GetForwardVector() * .15, Way.RotateVector(FVector(-.95, .1, .2)));
        break;
    default: // машет к себе
    {
        const float Beat = .5f + .5f * FMath::Sin(Time * 8);
        Hand = Shoulder + Local(Way, 30 - 17 * Beat, -20, 13 + 11 * Beat);
        Turn = Frame(Way.RotateVector(FVector(.75 - 1.1 * Beat, 0, .6 + .4 * Beat)), Way.RotateVector(FVector(.6, 0, .8)));
    }
    }
    P.HandLeft = FMath::Lerp(P.HandLeft, Hand, double(W));
    P.HandTurnLeft = FQuat::Slerp(P.HandTurnLeft.Quaternion(), Turn, W).Rotator();
    Loosen(P, 0, .06f, W);
}

void ObolonRider::Rest(FObolonRiderPose& P, ERest Kind, const FVector& Ground, float Seat, float Yaw, float Time, float Weight)
{
    if (Kind == ERest::None || Weight <= 0) return;
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    FObolonRiderPose To = P;
    const float Breath = FMath::Sin(Time * 1.4f);
    if (Kind == ERest::Sleep)
    {
        // Лежит на спине, руки на животе.
        To = Tumble(Ground + FVector(0, 0, 60), Ground + FVector(0, 0, Seat), Yaw, 0, -1, 1, 0, 0);
        const FVector Belly = To.Hips + To.Body.Quaternion().RotateVector(FVector(13 + Breath, 0, 20));
        for (int32 S = 0; S < 2; ++S)
        {
            To.Hand(S) = Belly + Local(Way, S ? 0 : 5, S ? 5 : -5, 0);
            To.HandTurn(S) = (Way * FRotator(0, S ? -80 : 80, S ? -90 : 90).Quaternion()).Rotator();
        }
        P = Mix(P, To, Smooth(0, 1, Weight));
        return;
    }
    if (Kind == ERest::Sit)
    {
        // Таз на сиденье, стопы перед ним, локти на коленях. На земле ноги вытянуты дальше.
        const float Low = 1 - Smooth(12, 40, Seat);
        To.Hips = Ground + Local(Way, -2, 0, Seat + 11);
        To.Body = FRotator(-15 + Breath * .6f, Yaw, 0);
        To.Head = FRotator(-7 + 5 * FMath::Sin(Time * .37f), Yaw + 16 * FMath::Sin(Time * .23f), 0);
        To.Curl = 15;
        for (int32 S = 0; S < 2; ++S)
        {
            const float Out = S ? 1 : -1;
            To.Foot(S) = Ground + Local(Way, 45 + 14 * Low, 15 * Out, 0);
            To.FootTurn(S) = FRotator(0, Yaw + 11 * Out, 0);
            To.Hand(S) = To.Hips + Local(Way, 33, 7 * Out, 12 - 3 * Low);
            To.HandTurn(S) = (Way * FRotator(-22, -34 * Out, -35 * Out).Quaternion()).Rotator();
        }
        To.Knees = .35f;
        To.Elbows = .5f;
        To.Grip = .35f;
    }
    else if (Kind == ERest::Warm)
    {
        // Протягивает ладони к огню, временами трёт их.
        const float Rub = Smooth(.55f, .7f, FMath::Frac(Time * .09f)) * (1 - Smooth(.92f, 1, FMath::Frac(Time * .09f)));
        To.Body.Pitch -= 7;
        To.Curl += 7;
        To.Head = FRotator(-24, Yaw + 6 * FMath::Sin(Time * .3f), 0);
        const FVector Chest = To.Hips + To.Body.Quaternion().RotateVector(FVector(0, 0, 30));
        for (int32 S = 0; S < 2; ++S)
        {
            const float Out = S ? 1 : -1;
            To.Hand(S) = Chest + FMath::Lerp(Local(Way, 42, 13 * Out, -2 + Breath), Local(Way, 27 + 3 * Out * FMath::Sin(Time * 13), 2.5 * Out, 0), double(Rub));
            To.HandTurn(S) = FQuat::Slerp(Frame(Way.RotateVector(FVector(.95, 0, .3)), Way.RotateVector(FVector(-.3, 0, .95))), Way * FRotator(20, -30 * Out, 80 * Out).Quaternion(), Rub).Rotator();
        }
        To.Grip = .08f;
    }
    else
    {
        // Курит: правая у бедра, раз в восемь секунд — к губам и обратно, голова чуть вверх на выдохе.
        const float T = FMath::Fmod(Time, 8.f), Up = Smooth(1, 1.9f, T) * (1 - Smooth(3, 3.9f, T)), Out_ = Smooth(3.4f, 4, T) * (1 - Smooth(5, 5.8f, T));
        const FVector Mouth = To.Hips + To.Body.Quaternion().RotateVector(FVector(17, 5, 60)), Side = Ground + Local(Way, 15, 26, 100);
        To.HandRight = FMath::Lerp(Side, Mouth, double(Up));
        To.HandTurnRight = FQuat::Slerp(Way * FRotator(-15, -30, -30).Quaternion(), Frame(Way.RotateVector(FVector(-.2, -.55, .8)), Way.RotateVector(FVector(.9, .3, .3))), Up).Rotator();
        To.Head.Pitch += 13 * Out_ - 4 * Up;
        To.Grip = .3f;
        To.Elbows = FMath::Lerp(.3f, .1f, Up);
    }
    P = Mix(P, To, Smooth(0, 1, Weight));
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
    P.GripLeft = FMath::Lerp(A.GripLeft < 0 ? A.Grip : A.GripLeft, B.GripLeft < 0 ? B.Grip : B.GripLeft, Part);
    P.GripRight = FMath::Lerp(A.GripRight < 0 ? A.Grip : A.GripRight, B.GripRight < 0 ? B.Grip : B.GripRight, Part);
    P.Index = FMath::Lerp(A.Index, B.Index, Part);
    P.Pinch = FMath::Lerp(A.Pinch, B.Pinch, Part);
    P.Wrist = FMath::Lerp(A.Wrist, B.Wrist, Part);
    P.Knees = FMath::Lerp(A.Knees, B.Knees, Part);
    P.Elbows = FMath::Lerp(A.Elbows, B.Elbows, Part);
    P.Plumb = FMath::Lerp(A.Plumb, B.Plumb, Part);
    for (int32 S = 0; S < 2; ++S) P.Fingers[S] = FObolonFingers::Mix(A.Fingers[S], B.Fingers[S], Part);
    return P;
}

FObolonRiderPose ObolonRider::Climb(const FObolonRiderPose& Foot, const FObolonRiderPose& Ride, const FTransform& Seat, bool bHorse, float Part)
{
    Part = FMath::Clamp(Part, 0.f, 1.f);
    const FQuat Q = Seat.GetRotation();
    const FVector From = Q.UnrotateVector(Foot.Hips - Seat.GetLocation());
    const int32 Near = From.Y > 0 ? 1 : 0, Far = 1 - Near; // с какой стороны стоял: та нога и первая
    const float Out = Near ? 1 : -1, Soft = 5 * Smooth(0, .1f, Part) * (1 - Smooth(.9f, 1, Part)); // нога тянется к стремени и к платформе, не щёлкая коленом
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
        P.Supple = Soft;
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
        Key(-16, 73, -66, FVector(-28, 74, -160), 18, 62, 0),  // стоит у бока, нога в стремени: до него почти шаг, иначе колено сложилось бы вдвое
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
    // Нога поднимается в стремя перед телом: сначала вперёд, потом вверх. Сходит — обратно.
    const float Step = Smooth(0, .3f, Part);
    P.Foot(Near) = FMath::Lerp(Foot.Foot(Near), Ride.Foot(Near), double(Smooth(0, .27f, Part)));
    P.Foot(Near).Z = FMath::Lerp(Foot.Foot(Near).Z, Ride.Foot(Near).Z, double(Step)) + 6 * FMath::Sin(Step * UE_PI);
    P.Supple = Soft;
    return P;
}

// ---------------------------------------------------------------- Скелет

float FObolonEase::Step(float To, float Dt, float Rate)
{
    const float Off = At - To, Fade = FMath::Exp(-Rate * Dt), Run = (Speed + Rate * Off) * Dt;
    At = To + (Off + Run) * Fade;
    Speed = (Speed - Rate * Run) * Fade;
    return At;
}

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
        const FVector Upper = Rest[LowerArm + S * Side] - Rest[UpperArm + S * Side], Line = (Wrist - Rest[UpperArm + S * Side]).GetSafeNormal();
        RestElbow[S] = (Upper - Line * (Upper | Line)).GetSafeNormal();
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

// Таз, спина, шея и голова не зависят ни от рук, ни от ног.
void FObolonRiderRig::Trunk(const FObolonRiderPose& P, const FVector& Origin, FQuat* Turns, FVector* Places) const
{
    const FQuat Body = P.Body.Quaternion(), Back = RestBody.Inverse();
    auto Bent = [&](float Share, float Hip = 0) { return Body * FRotator(P.Curl * Share, P.Twist * Hip, P.Tilt * Hip).Quaternion() * Back; };
    Turns[Pelvis] = Bent(.55f, 1);
    Turns[Spine1] = Bent(.25f, .66f);
    Turns[Spine2] = Bent(-.12f, .3f);
    Turns[Spine3] = Bent(-.5f);
    Turns[Head] = P.Head.Quaternion() * Back;
    Turns[Neck] = FQuat::Slerp(Turns[Spine3], Turns[Head], .5f);
    Places[Pelvis] = P.Hips - Origin;
    for (int32 I = Spine1; I <= Head; ++I) Places[I] = Places[I - 1] + Turns[I - 1].RotateVector(Rest[I] - Rest[I - 1]);
}

FTransform FObolonRiderRig::Ahead(const FObolonRiderPose& P, int32 Bone) const
{
    FQuat Turns[Head + 1];
    FVector Places[Head + 1];
    Trunk(P, FVector::ZeroVector, Turns, Places);
    return FTransform(Turns[Bone] * RestBody, Places[Bone] - Turns[Bone].RotateVector(Rest[Bone]));
}

FVector FObolonRiderRig::GetPads(int32 S, float Grip) const
{
    FObolonRiderRig Q = *this;
    Q.Turn[Hand + S * Side] = FQuat::Identity;
    Q.Grasp(S, Grip);
    const FVector Skin = Q.Turn[Fingers + 15 * S + 3 * 2 + 2].RotateVector(Palm[S]) * 1.1; // от кости до кожи
    return Q.GetPalm(S).InverseTransformPositionNoScale((Q.GetTip(S, 1) + Q.GetTip(S, 2)) * .5 + Skin);
}

void FObolonRiderRig::Solve(const FObolonRiderPose& P, const FVector& Origin, float Dt)
{
    Passed = Dt;
    Trunk(P, Origin, Turn, At);
    PelvisAt = At[Pelvis];
    for (int32 S = 0; S < 2; ++S)
    {
        Arm(P, S, Origin);
        Leg(P, S, Origin);
        const float Own = S ? P.GripRight : P.GripLeft;
        Grasp(S, Own < 0 ? P.Grip : Own, S ? P.Index : 0, S ? 0 : P.Pinch, &P.Fingers[S], Dt);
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

void FObolonRiderRig::Pull(int32 S, const FVector& To, float Part, const FVector& Nudge)
{
    if (Part <= 0) return;
    const int32 U = UpperArm + S * Side, L = LowerArm + S * Side, H = Hand + S * Side;
    // К прямой руке локоть подходит плавно: на последних сантиметрах кисть чуть не достаёт, зато он не щёлкает.
    const FVector Now = At[H] - At[U], Goal = To - At[U], From = Now.GetSafeNormal(), Up = Goal.GetSafeNormal(UE_SMALL_NUMBER, From);
    const double Near = (Rest[L] - Rest[U]).Size() + (Rest[H] - Rest[L]).Size() - 2, Far = Goal.Size(), Long = Far > Near ? Near + 2 * (1 - FMath::Exp((Near - Far) / 2)) : Far;
    // Кисть идёт вокруг плеча, как у поднятой руки. По прямой она прошла бы у самой груди, и локоть вывернуло бы в сторону.
    FVector Wrist = At[U] + FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(From, Up), Part).RotateVector(From) * FMath::Lerp(Now.Size(), Long, double(Part)), Bend;
    // У почти прямой руки сгиба не видно: его сторону держит сам сустав, иначе локоть перекинулся бы на другую.
    const FVector Line = (At[H] - At[U]).GetSafeNormal(), Was = (At[L] - At[U]) + Turn[U].RotateVector(RestElbow[S]) * 2, Out = Was - Line * (Was | Line);
    // Сгиб поворачивается вместе с рукой: заново отсчитанный от новой линии, он у сложенной руки перекинулся бы через плечо.
    const FVector Along_ = FQuat::FindBetweenNormals(Line, (Wrist - At[U]).GetSafeNormal(UE_SMALL_NUMBER, Line)).RotateVector(Out);
    const FVector Elbow = Joint(At[U], Wrist, (Rest[L] - Rest[U]).Size(), (Rest[H] - Rest[L]).Size(), Along_ + Nudge * Part, Bend);
    const FVector WasAxis = Line ^ Out.GetSafeNormal(UE_SMALL_NUMBER, Bend), Hinge = (Wrist - At[U]) ^ Bend; // ось локтя, а не сторона сгиба: так же, как в Arm
    Turn[U] = Align(At[L] - At[U], WasAxis, Elbow - At[U], Hinge) * Turn[U];
    Turn[L] = Align(At[H] - At[L], WasAxis, Wrist - Elbow, Hinge) * Turn[L];
    At[L] = Elbow;
    At[H] = Wrist;
}

void FObolonRiderRig::Spread(int32 S, const FVector& Around, float Angle)
{
    const FQuat Q(Around, Angle);
    const int32 U = UpperArm + S * Side;
    for (int32 I = U; I <= Hand + S * Side; ++I) { At[I] = At[U] + Q.RotateVector(At[I] - At[U]); Turn[I] = Q * Turn[I]; }
    for (int32 I = Fingers + 15 * S; I < Fingers + 15 * S + 15; ++I) Turn[I] = Q * Turn[I];
}

FTransform FObolonRiderRig::GetSole(int32 S) const
{
    const int32 F = Foot + S * Side;
    const FQuat Q = (Turn[F] * RestFoot[S]).GetNormalized();
    return FTransform(Q, At[F] - Q.RotateVector(FVector(-9, 0, Rest[F].Z)));
}

void FObolonRiderRig::Stand(int32 S, const FVector& Sole, float Soft)
{
    const int32 T = Thigh + S * Side, C = T + 1, F = T + 2;
    Child(T, Pelvis);
    Child(C, T);
    Child(F, C);
    FVector Ankle = Sole + (Turn[F] * RestFoot[S]).RotateVector(FVector(-9, 0, Rest[F].Z)), Bend;
    if (Soft > 0)
    {
        const double Far = FVector::Dist(Ankle, At[T]), Near = (Rest[C] - Rest[T]).Size() + (Rest[F] - Rest[C]).Size() - .5 - Soft;
        if (Far > Near) Ankle = At[T] + (Ankle - At[T]) * ((Near + Soft * (1 - FMath::Exp((Near - Far) / Soft))) / Far);
    }
    const FVector Line = (At[F] - At[T]).GetSafeNormal(), Was = (At[C] - At[T]) + Turn[T].RotateVector(RestBody.GetForwardVector()) * 2, Out = Was - Line * (Was | Line);
    const FVector Knee = Joint(At[T], Ankle, (Rest[C] - Rest[T]).Size(), (Rest[F] - Rest[C]).Size(), FQuat::FindBetweenNormals(Line, (Ankle - At[T]).GetSafeNormal(UE_SMALL_NUMBER, Line)).RotateVector(Out), Bend);
    const FVector WasBend = Out.GetSafeNormal(UE_SMALL_NUMBER, Bend);
    Turn[T] = Align(At[C] - At[T], WasBend, Knee - At[T], Bend) * Turn[T];
    Turn[C] = Align(At[F] - At[C], WasBend, Ankle - Knee, Bend) * Turn[C];
    At[C] = Knee;
    At[F] = Ankle;
}

FTransform FObolonRiderRig::GetPalm(int32 S) const
{
    const FQuat& Fist = Turn[Hand + S * Side];
    return FTransform(Fist * RestHand[S], At[Hand + S * Side] + Fist.RotateVector(Along[S] * 8.2 + Palm[S] * 2.6));
}

FVector FObolonRiderRig::GetTip(int32 S, int32 Finger) const
{
    const int32 H = Hand + S * Side, K = Fingers + 15 * S + 3 * Finger;
    const FVector First = Rest[K + 1] - Rest[K], Last = Rest[K + 2] - Rest[K + 1];
    // Своего сустава у кончика нет: последняя фаланга чуть короче средней.
    return At[H] + Turn[H].RotateVector(Rest[K] - Rest[H]) + Turn[K].RotateVector(First) + Turn[K + 1].RotateVector(Last) + Turn[K + 2].RotateVector(Last * .9);
}

void FObolonRiderRig::Arm(const FObolonRiderPose& P, int32 S, const FVector& Origin)
{
    const int32 K = S * Side, C = Clavicle + K, U = UpperArm + K, L = LowerArm + K, H = Hand + K;
    const float Out = S ? 1 : -1;
    const FQuat Chest = Turn[Spine3] * RestBody, Asked = P.HandTurn(S).Quaternion();
    const double Upper = (Rest[L] - Rest[U]).Size(), Lower = (Rest[H] - Rest[L]).Size();
    // У почти прямой опущенной руки отвес совпал бы с самой рукой: куда смотрит локоть, тогда решает грудь.
    Turn[C] = Turn[Spine3];
    Child(C, Spine3);
    const FVector Hangs = P.Hand(S) - Origin - (At[C] + Turn[C].RotateVector(Rest[U] - Rest[C]));
    const float Bent = 1 - FMath::SmoothStep(.75f, .93f, float(-Hangs.Z / FMath::Max(1., Hangs.Size())));
    // Локоть висит. У согнутой руки кисть рядом с плечом, и «вниз» от наклонённой груди — уже почти назад: локоть вывернуло бы вверх, к уху.
    const FVector& Own = S ? P.ElbowRight : P.ElbowLeft;
    const FVector Pole = FMath::Lerp(Chest.RotateVector(FVector(-.45, Out * P.Elbows, -.8)), FRotator(0, P.Body.Yaw, 0).RotateVector(FVector(-.1, Out * P.Elbows, -1)), double(P.Plumb * FMath::Lerp(1.f, Bent, P.Wrist))) * (1 - FMath::Min(1., Own.Size())) + Own;
    FQuat Given, Fist;
    FVector Wrist, Elbow, Bend, Raw, Line, Last = FVector::ZeroVector;
    // Aside — на сколько градусов локоть ещё в стороне от места, куда его тянет отвес.
    // Подогнать кисть под локоть можно двумя способами, поэтому подгонка начинается с того, как рука лежала в прошлом кадре.
    FPast& M = Past[S];
    Given = M.bKnown && P.Wrist > 0 ? Asked * M.Local : Asked;
    auto Put = [&](float Aside)
    {
        Elbow = Joint(At[U], Wrist, Upper, Lower, Pole, Bend);
        Line = (Wrist - At[U]).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
        Raw = Bend;
        if (FMath::Abs(Aside) <= .05f) return;
        const FQuat By(Line, FMath::DegreesToRadians(double(Aside)));
        Elbow = At[U] + By.RotateVector(Elbow - At[U]);
        Bend = By.RotateVector(Bend);
    };
    auto Bring = [&](float Aside)
    {
        for (int32 I = 0; ; ++I)
        {
            // Предмет лежит в ладони, а не в запястье.
            Fist = Given * RestHand[S].Inverse();
            Hold[S] = Fist.RotateVector(Along[S] * 8.2 + Palm[S] * 2.6);
            Wrist = P.Hand(S) - Origin - Hold[S];

            // Ключица тянется за рукой.
            Turn[C] = Turn[Spine3];
            Child(C, Spine3);
            const FVector Shoulder = At[C] + Turn[C].RotateVector(Rest[U] - Rest[C]), Reach = Chest.UnrotateVector(Wrist - Shoulder);
            const double Far = FMath::Clamp(Reach.Size() / (Upper + Lower), 0., 1.2);
            const float Swing = float(FMath::Clamp(Reach.X / 60, -.4, 1.) * 13 * Far), Shrug = float(FMath::Clamp(Reach.Z / 60 + .15, 0., 1.) * 22);
            Turn[C] = Chest * FRotator(0, -Out * Swing, -Out * Shrug).Quaternion() * RestBody.Inverse();
            Child(U, C);
            Put(Aside);
            if (P.Wrist <= 0 || I == 7) break;
            // Запястье гнётся до 50° свободно, дальше всё туже и не дальше 72°: ладонь на месте, а кисть доворачивается к предплечью.
            const FVector Fore = (Wrist - Elbow).GetSafeNormal();
            // За спиной и на затворе предмет в ладони проворачивается: рука идёт как ей удобно, большим пальцем к плечу.
            const FQuat Want = S && P.Loose > 0 ? FQuat::Slerp(Asked, FRotationMatrix::MakeFromXZ(Fore, -Bend).ToQuat(), P.Loose) : Asked;
            const FVector Knuckles = Want.GetForwardVector();
            double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Fore | Knuckles, -1., 1.)));
            FVector Axis = (Knuckles ^ Fore).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
            // Предмет прошёл за спину предплечью: кисть продолжает гнуться в ту же сторону, а не перекидывается в другую.
            if (Angle > 125 && (Axis | Lean[S]) < 0) { Axis = -Axis; Angle = 360 - Angle; }
            if (I == 6) Last = Axis;
            const double Extra = Angle <= 50 ? 0 : Angle - 50 - 22 * (1 - FMath::Exp((50 - Angle) / 22));
            // По полшага: у руки, сложенной к бедру, локоть ходит вслед за кистью.
            Given = FQuat::Slerp(Given, FQuat(Axis, FMath::DegreesToRadians(Extra * P.Wrist)) * Want, .6f);
        }
    };
    // Кисть прошла мимо отвеса локтя — его сторона меняется сразу на пол-оборота. Локоть обходит руку за несколько кадров, а не перекидывается.
    const float Rests = M.Off.At, Eased = M.Off.Step(0, Passed, 15), Returns = Eased - Rests;
    Bring(M.Off.At);
    if (M.bKnown)
    {
        const float Most = 1200 * Passed;
        auto Turned = [&] { const FVector Here = Chest.UnrotateVector(Line), Now = Chest.UnrotateVector(Raw), Was = FQuat::FindBetweenNormals(M.Line, Here).RotateVector(M.Bend); return FMath::RadiansToDegrees(float(FMath::Atan2((Was ^ Now) | Here, Was | Now))); };
        float Moved = Turned();
        if (FMath::Abs(Moved) > Most)
        {
            const float Goes = M.Seen * Moved > 0 ? FMath::Clamp(M.Seen * Passed, -Most, Most) : 0;
            Bring(FRotator3f::NormalizeAxis(Eased + Goes - Moved));
            // Кисть подстроилась под новый локоть, и отвес тянет его уже иначе: последняя поправка — при той же кисти.
            M.Off.At = FRotator3f::NormalizeAxis(Eased + Goes - Turned());
            // Почти пол-оборота можно пройти с любой стороны: та, что дальше от тела.
            if (FMath::Abs(M.Off.At) > 140 && (FQuat(Chest.UnrotateVector(Line), FMath::DegreesToRadians(M.Off.At * .5)).RotateVector(Chest.UnrotateVector(Raw)) | FVector(-.3, Out, -.4)) < 0) M.Off.At -= FMath::Sign(M.Off.At) * 360;
            Put(M.Off.At);
            Moved = Goes;
        }
        if (Passed > 0) M.Seen = (Moved + Returns) / Passed;
    }
    // И кисть, которой за кадр стало удобнее согнуться в другую сторону, доходит туда сама.
    const FQuat Local = Asked.Inverse() * Given;
    if (M.bKnown)
    {
        const FQuat Jump = M.Local * Local.Inverse();
        FQuat Late(M.Around, FMath::DegreesToRadians(double(M.Fist.Step(0, Passed, 18))));
        // Скачок — то, что не продолжает движение прошлого кадра: быстрый, но плавный доворот им не считается.
        const bool bJumped = FMath::RadiansToDegrees(Jump.AngularDistance(M.Went)) > 1500 * Passed;
        if (Passed > 0) M.Went = bJumped ? FQuat::Identity : Jump;
        if (bJumped)
        {
            Late = Late * Jump;
            if (Late.W < 0) Late = Late * -1.;
            double Left = 0;
            Late.ToAxisAndAngle(M.Around, Left);
            M.Fist.Set(float(FMath::RadiansToDegrees(Left)));
        }
        if (FMath::Abs(M.Fist.At) > .1f)
        {
            auto Lay = [&](float Part)
            {
                Given = Asked * FQuat(M.Around, FMath::DegreesToRadians(double(M.Fist.At * Part))) * Local;
                Fist = Given * RestHand[S].Inverse();
                Hold[S] = Fist.RotateVector(Along[S] * 8.2 + Palm[S] * 2.6);
                Wrist = P.Hand(S) - Origin - Hold[S];
                Put(M.Off.At);
                return ((Wrist - Elbow).GetSafeNormal() | Given.GetForwardVector()) > .31; // запястье согнуто не больше чем на 72°
            };
            // По дороге запястье гнётся не дальше, чем может: что сверх того, проходит сразу.
            if (!Lay(1) && P.Wrist > 0)
            {
                float Fits = 0, Over = 1;
                for (int32 I = 0; I < 5; ++I) { const float Mid = (Fits + Over) / 2; (Lay(Mid) ? Fits : Over) = Mid; }
                Lay(Fits);
                M.Fist.At *= Fits;
            }
        }
    }
    M.Local = Local;
    M.Line = Chest.UnrotateVector(Line);
    M.Bend = Chest.UnrotateVector(Raw);
    Lean[S] = Last;
    Slack[S] = Given.Inverse() * Asked;
    // Кости держатся за ось локтя: она поперёк обеих всегда. Сторона сгиба у сложенной вдвое руки ложится вдоль предплечья, и оно за кадр перевернулось бы.
    const FVector RestAxis = (Rest[H] - Rest[U]) ^ RestElbow[S], Hinge = Line ^ Bend;
    Turn[U] = Align(Rest[L] - Rest[U], RestAxis, Elbow - At[U], Hinge);
    Turn[L] = Align(Rest[H] - Rest[L], RestAxis, Wrist - Elbow, Hinge);
    At[L] = Elbow;
    At[H] = Wrist;
    Turn[H] = Fist;

    // Кисть развёрнута относительно предплечья: разворот делят предплечье и плечо, иначе рукав перекрутится у запястья.
    const FVector Axis = (Wrist - Elbow).GetSafeNormal();
    const FQuat Off = Fist * Turn[L].Inverse();
    double Angle = 2 * FMath::Atan2(FVector(Off.X, Off.Y, Off.Z) | Axis, Off.W) * Out;
    while (Angle > UE_DOUBLE_PI * 1.55) Angle -= 2 * UE_DOUBLE_PI; // только внутрь, как у живой руки
    while (Angle < -UE_DOUBLE_PI * .45) Angle += 2 * UE_DOUBLE_PI;
    if (M.bKnown)
    {
        // Вышел за край этого промежутка — рукав не перекручивается на целый оборот, а идёт дальше, пока рука это терпит. Всё, что быстрее, доходит за несколько кадров.
        const double Goes = Angle + 2 * UE_DOUBLE_PI * FMath::RoundToDouble((M.Twist - Angle) / (2 * UE_DOUBLE_PI)), Moved = Goes - M.Twist, Most = FMath::DegreesToRadians(1500. * Passed);
        M.Roll.Step(0, Passed, 18);
        if (FMath::Abs(Moved) > Most) M.Roll.At -= float(Moved - FMath::Sign(Moved) * Most);
        if (Goes > -UE_DOUBLE_PI * .9 && Goes < UE_DOUBLE_PI * 2) Angle = Goes;
        else M.Roll.At += float(Goes - Angle);
    }
    M.Twist = Angle;
    M.bKnown = true;
    Angle = (Angle + M.Roll.At) * Out;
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
    if (P.Supple > .1f)
    {
        const double Far = FVector::Dist(Ankle, At[T]), Near = (Rest[C] - Rest[T]).Size() + (Rest[F] - Rest[C]).Size() - .3 - P.Supple;
        if (Far > Near) Ankle = At[T] + (Ankle - At[T]) * ((Near + P.Supple * (1 - FMath::Exp((Near - Far) / P.Supple))) / Far);
    }
    FVector Bend;
    const FVector& Own = S ? P.KneeRight : P.KneeLeft;
    const FVector Pole = P.Body.Quaternion().RotateVector(FRotator(0, P.Twist, 0).RotateVector(FVector(1, Out * P.Knees, .15))) * (1 - FMath::Min(1., Own.Size())) + Own;
    const FVector Knee = Joint(At[T], Ankle, (Rest[C] - Rest[T]).Size(), (Rest[F] - Rest[C]).Size(), Pole, Bend);
    const FVector Line = (Rest[F] - Rest[T]).GetSafeNormal(), Front = RestBody.GetForwardVector(), RestBend = (Front - Line * (Front | Line)).GetSafeNormal();
    Turn[T] = Align(Rest[C] - Rest[T], RestBend, Knee - At[T], Bend);
    Turn[C] = Align(Rest[F] - Rest[C], RestBend, Ankle - Knee, Bend);
    At[C] = Knee;
    At[F] = Ankle;
}

void FObolonRiderRig::SetHinges(TConstArrayView<FQuat> In)
{
    bHinges = In.Num() == 30;
    for (int32 I = 0; bHinges && I < 30; ++I) JointAxes[I] = In[I];
}

FObolonFingers FObolonFingers::Mix(const FObolonFingers& A, const FObolonFingers& B, float Part)
{
    FObolonFingers F;
    const float X = A.Weight * (1 - Part), Y = B.Weight * Part;
    F.Weight = X + Y;
    if (F.Weight > 0) for (int32 D = 0; D < 5; ++D) for (int32 J = 0; J < Parts; ++J) F.By[D][J] = (A.By[D][J] * X + B.By[D][J] * Y) / F.Weight;
    return F;
}

void FObolonRiderRig::Grasp(int32 S, float Grip, float Index, float Pinch, const FObolonFingers* Fit, float Dt)
{
    const FQuat& Fist = Turn[Hand + S * Side];
    if (bHinges)
    {
        // Кулак героя: у каждого пальца свои оси, вторая фаланга гнётся не дальше 85°.
        using F = FObolonFingers;
        static const float Full[5][F::Parts] = {{20, 34, 40, 22, 0}, {68, 82, 44, 0, 0}, {70, 84, 46, 0, 0}, {72, 84, 46, 0, 0}, {72, 82, 46, 0, 0}}, Straight[] = {16, 14, 8, 0, 0};
        const float Given = Fit ? FMath::Clamp(Fit->Weight, 0.f, 1.f) : 0;
        FDigits& Now = Digits[S];
        for (int32 D = 0; D < 5; ++D)
        {
            // Пальцы закрываются волной: каждый следующий за указательным отстаёт ещё на две с половиной сотых секунды.
            const float Late = Fit && Fit->bSwift ? .012f : .02f + .025f * FMath::Max(0, D - 1), Part = Dt < 0 || !Now.bKnown ? 1 : 1 - FMath::Exp(-Dt / Late);
            // Раскрываются же сразу: иначе ладонь уже на новом месте, а палец ещё согнут по-старому и стоит в оружии.
            const float Out = Dt < 0 || !Now.bKnown ? 1 : 1 - FMath::Exp(-Dt / .015f);
            float By[F::Parts];
            for (int32 J = 0; J < F::Parts; ++J)
            {
                By[J] = Full[D][J] * Grip;
                if (D == 1) By[J] = FMath::Lerp(By[J], Straight[J], Index);
                if (Given > 0) By[J] = FMath::Lerp(By[J], Fit->By[D][J], Given);
                By[J] = FMath::Lerp(Now.By[D][J], By[J], J <= F::Tip && By[J] < Now.By[D][J] ? Out : Part);
                if (Dt >= 0) Now.By[D][J] = By[J];
            }
            // Ось X сустава смотрит так, что плюс — к ладони на обеих руках; остальные две зеркальны. Порядок поворотов — как у модели: X, потом Y, потом Z.
            const double Hand_ = S ? -1 : 1;
            auto Joint_ = [&](int32 J, double X, double Y, double Z)
            {
                auto Rad = [](double V) { return FMath::DegreesToRadians(V); };
                const FQuat& Own = JointAxes[15 * S + 3 * D + J];
                return Own * FQuat(FVector::ZAxisVector, -Rad(Z * Hand_)) * FQuat(FVector::YAxisVector, -Rad(Y * Hand_)) * FQuat(FVector::XAxisVector, -Rad(X)) * Own.Inverse();
            };
            const int32 K = Fingers + 15 * S + 3 * D;
            Turn[K] = Fist * Joint_(0, By[F::Base], By[F::Roll], By[F::Aside]);
            Turn[K + 1] = Turn[K] * Joint_(1, By[F::Middle], 0, 0);
            Turn[K + 2] = Turn[K + 1] * Joint_(2, By[F::Tip], 0, 0);
        }
        if (Dt >= 0) Now.bKnown = true;
        if (Pinch > 0) Nip(S, Pinch);
        return;
    }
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
                static const float Straight[] = {16, 14, 8};
                Sum += D == 1 ? FMath::Lerp(Curl[J] * Grip, Straight[J], Index) : Curl[J] * Grip;
                Bend = FQuat(Across, FMath::DegreesToRadians(Sum));
            }
            Turn[Fingers + 15 * S + 3 * D + J] = Fist * Bend;
        }
    }
    if (Pinch > 0) Nip(S, Pinch);
}

// Щепоть: большой тянется к кончику указательного и чуть выгнут наружу; между подушечками остаётся место для патрона.
void FObolonRiderRig::Nip(int32 S, float Pinch)
{
    const FQuat& Fist = Turn[Hand + S * Side];
    const int32 T = Fingers + 15 * S;
    const FVector First = Rest[T + 1] - Rest[T], Last = Rest[T + 2] - Rest[T + 1], Out = RestHand[S].GetUpVector();
    const FVector To = Fist.UnrotateVector(GetTip(S, 1) - At[Hand + S * Side]) + Rest[Hand + S * Side] - Rest[T] + Out * 2.3;
    const double Long = First.Size() + Last.Size() * 1.9, Bow = FMath::Acos(FMath::Clamp((3 * To.Size() / Long - 1) / 2, .3, 1.));
    const FQuat Aim = FQuat::FindBetweenVectors(First + Last * 1.9, To);
    const FVector Axis = FVector::CrossProduct(To, Out).GetSafeNormal();
    for (int32 J = 0; J < 3; ++J) Turn[T + J] = FQuat::Slerp(Turn[T + J], Fist * FQuat(Axis, Bow * (1 - J)) * Aim, Pinch);
}
