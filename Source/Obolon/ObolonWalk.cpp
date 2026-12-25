#include "ObolonWalk.h"

// ---------------------------------------------------------------- Обзор

void FObolonLook::Orbit(float Degrees)
{
    bBack = false;
    Offset = FRotator::NormalizeAxis(Offset + Degrees);
}

void FObolonLook::Return(float Dt, float FullTime)
{
    if (!bBack)
    {
        if (FMath::Abs(Offset) < .01f) { Offset = 0; return; }
        // Почти точно спереди обе стороны одинаково близки: всегда обходит с одной, иначе она менялась бы от дрожания мыши.
        From = Offset < -175 ? Offset + 360 : Offset;
        Time = FMath::Max(.01f, FullTime * FMath::Sqrt(FMath::Abs(From) / 180));
        Clock = 0;
        bBack = true;
    }
    Clock += Dt;
    // По часам, а не по кадрам: при любой частоте кадров путь один и тот же.
    Offset = FRotator::NormalizeAxis(From * (1 - FMath::SmoothStep(0.f, 1.f, Clock / Time)));
    if (Clock >= Time) Reset();
}

float FObolonLook::Align(float Dt, float Rate, float MaxSpeed)
{
    bBack = false;
    const float Left = Offset < -175 ? Offset + 360 : Offset;
    float Turn = FMath::Clamp(Left * (1 - FMath::Exp(-Rate * Dt)), -MaxSpeed * Dt, MaxSpeed * Dt);
    if (FMath::Abs(Left - Turn) < .05f) Turn = Left;
    Offset = FRotator::NormalizeAxis(Left - Turn);
    return Turn;
}

// ---------------------------------------------------------------- Походка

namespace
{
    float Ease(float V) { return FMath::SmoothStep(0.f, 1.f, V); }
    float Damped(float Now, float To, float Dt, float Rate) { return FMath::Lerp(To, Now, FMath::Exp(-Rate * Dt)); }

    /** Наклон ступни за шаг, когда идут вперёд: Q — доля опоры, U — доля переноса. Плюс — носок вверх. */
    float Rolling(float Q, float Run) { return FMath::Lerp(8 - 6 * Run, 0.f, Ease(Q / .22f)) - FMath::Lerp(26.f, 40.f, Run) * Ease((Q - .5f) / .5f); }
    float Swinging(float U, float Run)
    {
        const float Off = -FMath::Lerp(26.f, 40.f, Run), On = 8 - 6 * Run;
        return U < .35f ? FMath::Lerp(Off, Off - 22 * Run, Ease(U / .35f)) : FMath::Lerp(Off - 22 * Run, On, Ease((U - .35f) / .6f));
    }
    /** Сколько тело проходит над одной стопой, см. */
    float Contact(float Speed, float Crouch) { return FMath::Lerp(FMath::GetMappedRangeValueClamped(FVector2f(60, 600), FVector2f(58, 88), Speed), 92.f, Crouch); }
    constexpr float HipHeight = 91.5f, LegReach = 79.f;
}

float FObolonWalk::GetStride(float Speed)
{
    static const float At[] = {0, 100, 225, 300, 450, 700, 1000}, Long[] = {90, 122, 190, 232, 320, 440, 560};
    int32 I = 0;
    while (I < 5 && Speed > At[I + 1]) ++I;
    return FMath::Lerp(Long[I], Long[I + 1], FMath::Clamp((Speed - At[I]) / (At[I + 1] - At[I]), 0.f, 1.f));
}

void FObolonWalk::Land(float Speed) { SinkSpeed -= FMath::Min(Speed, 1200.f) * .62f; }

FVector FObolonWalk::Home(int32 S, const FFrame& F, float Moving) const
{
    const float Out = S ? 1 : -1;
    // В приседе левая впереди, правая позади на носке.
    const float X = 8 + Crouch * (1 - Moving) * (S ? -17 : 15), Y = FMath::Lerp(12.5f, 8.f, Moving * FMath::Clamp((Pace - 200) / 300, 0.f, 1.f)) + 4 * Crouch;
    return F.Feet + FRotator(0, F.Yaw + Hip * Moving, 0).RotateVector(FVector(X, Out * Y, 0));
}

FVector FObolonWalk::Ground(const FVector& At, const FFrame& F, FFloor Floor, FVector* Normal) const
{
    double Z = F.Feet.Z;
    FVector N = FVector::UpVector;
    // Выше шага и глубоко внизу — уже не опора: стол, край крыши.
    if (!Floor(FVector(At.X, At.Y, F.Feet.Z), Z, N) || Z > F.Feet.Z + 50 || Z < F.Feet.Z - 50) { Z = F.Feet.Z; N = FVector::UpVector; }
    if (Normal) *Normal = N;
    return FVector(At.X, At.Y, Z);
}

void FObolonWalk::Lift(FLeg& L) const
{
    L.bUp = true;
    L.U = 0;
    L.From = L.To = L.At;
    L.FromYaw = L.ToYaw = L.Yaw;
    L.FromPitch = L.Pitch;
}

void FObolonWalk::Touch(FLeg& L, FFloor Floor, const FFrame& F)
{
    const double Was = L.At.Z;
    const float Far = FVector::Dist2D(L.At, L.From);
    L.At = Ground(L.At, F, Floor, &L.Normal);
    L.Settle = FMath::Clamp(float(Was - L.At.Z), -12.f, 30.f); // остаток высоты уходит за пару кадров, а не скачком
    L.bUp = false;
    if (!L.bHush && Far > 14 && Loud <= 0) ++Planted;
    L.bHush = false;
}

FObolonRiderPose FObolonWalk::Step(const FFrame& F, FFloor Floor)
{
    const float Dt = FMath::Clamp(F.Dt, 0.f, .1f);
    const FVector Flat(F.Velocity.X, F.Velocity.Y, 0);
    const float Speed = Flat.Size();
    if (bReady && FVector::DistSquared(F.Feet, LastFeet) > FMath::Square(FMath::Max(120.f, float(F.Velocity.Size()) * F.Dt * 2 + 60))) Reset();
    if (!bReady)
    {
        bReady = bWasGround = true;
        bMoving = bBack = false;
        Phase = Pace = Go = Air = Hip = Drop = Lean = Side = Restless = Sink = SinkSpeed = 0;
        Crouch = F.bCrouch ? 1 : 0;
        Height = float(F.Feet.Z);
        for (int32 S = 0; S < 2; ++S)
        {
            Legs[S] = FLeg();
            Legs[S].At = Ground(Home(S, F, 0), F, Floor, &Legs[S].Normal);
            Legs[S].Yaw = F.Yaw + (S ? 8 : -8);
        }
    }
    LastFeet = F.Feet;
    Time += Dt;
    Loud = FMath::Max(0.f, Loud - Dt);
    // Пружина приземления. Малые шаги не дают ей взорваться на низкой частоте кадров.
    for (float Left = Dt; Left > 0; Left -= .01f)
    {
        const float H = FMath::Min(Left, .01f);
        SinkSpeed += (-220 * Sink - 22 * SinkSpeed) * H;
        Sink = FMath::Min(0.f, Sink + SinkSpeed * H);
    }

    // ---- Куда и как быстро идёт. Только по настоящей скорости: упёрся в стену — ноги стоят.
    const bool bWas = bMoving;
    bMoving = F.bGround && Speed > (bMoving ? 14 : 26);
    Pace = Damped(Pace, Speed, Dt, 14);
    Go = Damped(Go, bMoving ? 1 : 0, Dt, 11);
    Crouch = Damped(Crouch, F.bCrouch ? 1 : 0, Dt, 11);
    Air = Damped(Air, F.bGround ? 0 : 1, Dt, F.bGround ? 18 : 11);
    if (Speed > 1) LastWay = Flat / Speed;
    const FVector Way = LastWay;
    const float Angle = FMath::FindDeltaAngleDegrees(F.Yaw, float(Way.Rotation().Yaw));
    if (FMath::Abs(Angle) > 112) bBack = true;
    else if (FMath::Abs(Angle) < 80) bBack = false;
    const float Run = FMath::Clamp((Pace - 240) / 260, 0.f, 1.f) * (1 - Crouch);
    // Таз поворачивается к направлению шага, назад — к обратному; стоя — за ступнями, пока они не переступили.
    const float Feet = (FMath::FindDeltaAngleDegrees(F.Yaw, Legs[0].Yaw) + FMath::FindDeltaAngleDegrees(F.Yaw, Legs[1].Yaw)) / 2;
    const float WantHip = bMoving ? FMath::Clamp(float(FRotator::NormalizeAxis(Angle + (bBack ? 180 : 0))) * .62f, -58.f, 58.f) : F.bGround ? FMath::Clamp(Feet * .7f, -40.f, 40.f) : 0;
    Hip = Damped(Hip, WantHip, Dt, bMoving ? 9 : 12);

    const float Stride = FMath::Lerp(GetStride(Pace), GetStride(Pace) * .96f, Crouch), Stand = Contact(Pace, Crouch), Duty = FMath::Clamp(Stand / Stride, .18f, .64f);
    const float LegYaw = F.Yaw + Hip, Forward = FMath::Cos(FMath::DegreesToRadians(Angle - Hip));

    if (F.bGround && !bWasGround)
    {
        // Касание: стопы встают там, где были в полёте. Звук приземления даёт сам персонаж.
        Loud = .12f;
        for (FLeg& L : Legs) { L.From = L.At; L.bHush = true; Touch(L, Floor, F); L.bHush = false; }
        const int32 Lead = ((Legs[1].At - Legs[0].At) | Way) > 0 ? 1 : 0;
        Phase = FMath::Frac(1.f - .5f * Lead);
        Restless = .2f;
    }
    else if (bMoving && !bWas)
    {
        // Первой идёт поднятая стопа, а если стоят обе — та, что дальше сзади.
        const int32 First = Legs[0].bUp ? 0 : Legs[1].bUp ? 1 : ((Legs[1].At - Legs[0].At) | Way) < 0 ? 1 : 0;
        Phase = FMath::Frac(Duty + (Legs[First].bUp ? Legs[First].U * (1 - Duty) : 0) - .5f * First + 1);
    }
    bWasGround = F.bGround;

    if (bMoving) Phase = FMath::Frac(Phase + Speed * Dt / Stride);
    const float Level = float(F.Feet.Z);
    Height = F.bGround ? FMath::Clamp(Damped(Height, Level, Dt, 13), Level - 34, Level + 34) : Level;

    // ---- Таз
    const float Beat = FMath::Cos(UE_TWO_PI * (2 * Phase - Duty)), Swing = FMath::Sin(UE_TWO_PI * (Phase - Duty / 2 + .25f));
    const float Low = FMath::Max(F.Low, 0.f), Breath = FMath::Sin(Time * 1.6f);
    float Tall = HipHeight - Go * (3 + 3.5f * Run) - Go * FMath::Lerp(.9f, 3.f, Run) * Beat + .25f * Breath * (1 - Go);
    Tall = FMath::Lerp(Tall, 50.f - 1.2f * Go * Beat, FMath::Max(Crouch, .85f * Low)) + FMath::Max(Sink, -34.f * (1 - .6f * Crouch));
    const FQuat Body = FRotator(0, F.Yaw, 0).Quaternion(), Pelvis = FRotator(0, LegYaw, 0).Quaternion();
    FObolonRiderPose P;
    P.Hips = FVector(F.Feet.X, F.Feet.Y, Height + Tall) + Pelvis.RotateVector(FVector(0, -1.6 * Swing * Go * (1 - Air), 0)) + Body.RotateVector(FVector(-7 * Crouch - 5 * Low, 0, 0));

    // ---- Ноги
    for (int32 S = 0; S < 2; ++S)
    {
        FLeg& L = Legs[S];
        const float Out = S ? 1 : -1;
        L.Settle = Damped(L.Settle, 0, Dt, 30);
        if (!F.bGround)
        {
            // В воздухе стопы идут за телом: одно колено впереди, к земле ноги вытягиваются.
            if (!L.bUp) { L.bUp = true; L.U = .5f; L.FromPitch = L.Pitch; }
            const float Fall = FMath::Clamp(float(-F.Velocity.Z / 450), -.4f, 1.f), Fold = 1 - FMath::Max(0.f, Fall);
            const FVector Rel = Pelvis.RotateVector(FVector((S ? -12 : 20) * (.45f + .55f * Fold) + 6, Out * 11, -(HipHeight - 2) + (S ? 14 : 24) * Fold));
            const FVector Moved = L.At + F.Velocity * Dt; // едет вместе с телом, а не остаётся на месте отрыва
            L.At = P.Hips + FMath::Lerp(Rel, Moved - P.Hips, double(FMath::Exp(-11 * Dt)));
            L.Pitch = Damped(L.Pitch, -12 - 22 * Fold, Dt, 10);
            L.Yaw += FMath::FindDeltaAngleDegrees(L.Yaw, LegYaw + 5 * Out) * (1 - FMath::Exp(-12 * Dt));
            L.Normal = FVector::UpVector;
            continue;
        }
        if (bMoving)
        {
            const float Q = FMath::Frac(Phase + .5f * S);
            if (!L.bUp && Q >= Duty && Q < Duty + .4f) Lift(L);
            if (L.bUp && Q < Duty && (L.U > .5f || Q < Duty * .5f)) { L.At = FVector(L.To.X, L.To.Y, L.At.Z); Touch(L, Floor, F); L.Yaw = L.ToYaw; }
            if (L.bUp)
            {
                L.U = FMath::Max(L.U, FMath::Clamp((Q - Duty) / (1 - Duty), 0.f, 1.f));
                // Встанет впереди таза на половину пути, который тело пройдёт над ней.
                const FVector Goal = Ground(Home(S, F, 1) + Way * ((1 - Q) * Stride + Stand * .5f), F, Floor);
                L.To = L.U < .12f ? Goal : FMath::Lerp(Goal, L.To, double(FMath::Exp(-24 * Dt)));
                L.ToYaw = LegYaw + 4 * Out;
            }
            else
            {
                const float T = Q / Duty;
                L.Pitch = Damped(L.Pitch, FMath::Lerp(Rolling(1 - T, Run) * .8f, Rolling(T, Run), (Forward + 1) / 2), Dt, 40);
            }
        }
        else
        {
            const FVector Want = Home(S, F, 0);
            const float WantYaw = F.Yaw + (8 + 6 * Crouch) * Out;
            if (!L.bUp)
            {
                const FLeg& Other = Legs[1 - S];
                const float Off = FVector::Dist2D(L.At, Want), Turn = FMath::Abs(FMath::FindDeltaAngleDegrees(L.Yaw, WantYaw));
                const float Theirs = FVector::Dist2D(Other.At, Home(1 - S, F, 0));
                // Переступает по одной, первой — та, что дальше от своего места.
                if (!Other.bUp && (Off > 13 || Turn > 34 || (Restless <= 0 && (Off > 4 || Turn > 13))) && (Off + Turn * .3f >= Theirs - 1 || Theirs < 4)) Lift(L);
                L.Pitch = Damped(L.Pitch, S ? -34 * Crouch : 0, Dt, 14);
            }
            if (L.bUp)
            {
                const FVector Goal = Ground(Want, F, Floor);
                L.To = L.U <= 0 ? Goal : FMath::Lerp(Goal, L.To, double(FMath::Exp(-22 * Dt))); // остановился посреди шага: стопа доводится, а не прыгает
                L.ToYaw = WantYaw;
                L.U = FMath::Min(1.f, L.U + Dt / .24f);
                if (L.U >= 1) { L.At = FVector(L.To.X, L.To.Y, L.At.Z); L.Yaw = L.ToYaw; Touch(L, Floor, F); Restless = .1f; }
            }
        }
        if (L.bUp)
        {
            const float E = Ease(L.U), Far = FMath::Clamp(float(FVector::Dist2D(L.From, L.To)) / 60, .25f, 1.f);
            const double Rise = L.To.Z - L.From.Z;
            FVector At = FMath::Lerp(L.From, L.To, double(E));
            // Вверх по ступеням стопа сначала поднимается, вниз — сначала выносится вперёд.
            At.Z = L.From.Z + Rise * (Rise > 0 ? Ease(L.U * 1.8f) : Ease(L.U * 1.6f - .6f)) + FMath::Sin(UE_PI * FMath::Pow(L.U, .8f)) * Far * FMath::Lerp(10.f, 25.f, Run * Go);
            if (L.U > .02f || Rise != 0) L.At = At;
            L.Yaw = L.FromYaw + FMath::FindDeltaAngleDegrees(L.FromYaw, L.ToYaw) * E;
            const float Air_ = FMath::Lerp(Swinging(1 - L.U, Run) * .5f, Swinging(L.U, Run), (Forward + 1) / 2) * Go;
            L.Pitch = FMath::Lerp(L.FromPitch, Air_, Ease(L.U / .3f));
        }
    }
    Restless -= Dt;

    // ---- Таз опускается, если нога не достаёт до опоры, и поднимается обратно плавно.
    auto Hang = [&](int32 S, const FVector& Hips)
    {
        const FQuat Sole = FRotator(Legs[S].Pitch, Legs[S].Yaw, 0).Quaternion();
        return Hips + Pelvis.RotateVector(FVector(0, S ? 11.3 : -11.3, -1)) - (Legs[S].At + FVector(0, 0, Legs[S].Settle) + Sole.RotateVector(FVector(-9, 0, 10.6)));
    };
    float Need = 0;
    if (F.bGround) for (int32 S = 0; S < 2; ++S)
    {
        const FVector Leg = Hang(S, P.Hips);
        const double Off = Leg.X * Leg.X + Leg.Y * Leg.Y, High = FMath::Sqrt(FMath::Max(100., double(LegReach) * LegReach - Off));
        const float Weight = Legs[S].bUp ? FMath::Max(1 - Ease(Legs[S].U / .4f), Ease((Legs[S].U - .55f) / .4f)) : 1.f;
        Need = FMath::Max(Need, float(Leg.Z - High) * Weight);
    }
    Need = FMath::Min(Need, 40.f);
    Drop = Damped(Drop, Need, Dt, Need > Drop ? 32 : 12);
    P.Hips.Z -= Drop;

    for (int32 S = 0; S < 2; ++S)
    {
        const FLeg& L = Legs[S];
        FVector At = L.At + FVector(0, 0, L.Settle);
        // Носок выше пятки: опора переносится на пятку, иначе она ушла бы в пол.
        At.Z += FMath::Max(0., 17 * FMath::Sin(FMath::DegreesToRadians(double(L.Pitch))));
        const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector, L.Normal);
        const FQuat Sole = Slope * FRotator(L.Pitch, L.Yaw, 0).Quaternion();
        // Дальше, чем пускает нога, стопы не бывает: у края крыши или на резком развороте.
        const FVector Joint = P.Hips + Pelvis.RotateVector(FVector(0, S ? 11.3 : -11.3, -1)), Heel = Sole.RotateVector(FVector(-9, 0, 10.6)), Leg = At + Heel - Joint;
        if (Leg.SizeSquared() > LegReach * LegReach) At = Joint + Leg.GetSafeNormal() * LegReach - Heel;
        P.Foot(S) = At;
        P.FootTurn(S) = Sole.Rotator();
    }

    // ---- Корпус, голова, свободные руки
    const float Ahead = FMath::Cos(FMath::DegreesToRadians(Angle)), Across = FMath::Sin(FMath::DegreesToRadians(Angle));
    Lean = Damped(Lean, (bMoving ? (3 + 9 * Run) * Ahead : 0) + 6 * Air, Dt, 8);
    Side = Damped(Side, bMoving ? (1 + 3.5f * Run) * Across : 0, Dt, 8);
    const float Squat = FMath::Max(Crouch, .85f * Low), Twirl = 5 * Swing * Go * (1 - Air);
    P.Body = FRotator(-1 - Lean - 25 * Squat + Sink * .5f, F.Yaw - Twirl * .5f, Side);
    P.Twist = Hip + Twirl;
    P.Curl = 4 + .7f * Breath + 4 * Run * Go + 15 * Squat - Sink * .3f;
    P.Head = FRotator(-2 + FMath::Clamp(F.Pitch, -45.f, 45.f) * .35f - 2 * Run * Go, F.Yaw, 0);
    P.Knees = FMath::Lerp(.1f, .3f, Squat);
    P.Elbows = .3f;
    P.Grip = .3f;
    const FQuat Chest = P.Body.Quaternion();
    const FVector Neck = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 0, 45));
    for (int32 S = 0; S < 2; ++S)
    {
        const float Out = S ? 1 : -1, Fore = -Out * FMath::Sin(UE_TWO_PI * (Phase - Duty / 2 + .25f)) * Go * (1 - Air); // рука навстречу ноге
        const FVector Hang_(5 + 22 * Fore * (.6f + Run) + 9 * Run * Go + 14 * Squat, Out * (27 - 6 * Run * Go + 9 * Air), -54 + Run * Go * (17 + 8 * Fore) + 14 * Air + 13 * Squat);
        P.Hand(S) = Neck + Body.RotateVector(Hang_);
        P.HandTurn(S) = (Body * FRotator(-78 + 62 * Run * Go + 30 * Fore + 25 * Air + 25 * Squat, -20 * Out * (1 - Run * Go), 0).Quaternion()).Rotator();
    }
    return P;
}
