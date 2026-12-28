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

float FObolonLook::GetLeft() const
{
    // Разворот почти кругом: сторона, в которую уже пошёл, сохраняется, даже если мышь перевела взгляд через границу ±180.
    const float Off = FRotator::NormalizeAxis(Offset - Goal);
    if (FMath::Abs(Off) > 150 && Off * Side < 0) return Off + 360 * Side;
    return Side == 0 && Off < -175 ? Off + 360 : Off;
}

float FObolonLook::Take(float Turn)
{
    const float Left = GetLeft();
    Side = Turn != 0 ? FMath::Sign(Turn) : Side;
    const float Rest = FRotator::NormalizeAxis(Left - Turn);
    Offset = FRotator::NormalizeAxis(Rest + Goal);
    if (FMath::Abs(Rest) < 150) Side = 0;
    return Turn;
}

float FObolonLook::Align(float Dt, float Rate, float MaxSpeed)
{
    bBack = false;
    const float Left = GetLeft();
    float Turn = FMath::Clamp(Left * (1 - FMath::Exp(-Rate * Dt)), -MaxSpeed * Dt, MaxSpeed * Dt);
    if (FMath::Abs(Left - Turn) < .05f) Turn = Left;
    Speed = Dt > 0 ? Turn / Dt : 0;
    return Take(Turn);
}

float FObolonLook::Follow(float Dt, float Rate, float MaxSpeed)
{
    bBack = false;
    const float Left = GetLeft();
    if (FMath::Abs(Left) < .02f && FMath::Abs(Speed) < 1) { Speed = 0; return Take(Left); }
    // Пружина без перелёта. Разгон ограничен: корпус сначала трогается, а не прыгает на полную скорость. Малые шаги — чтобы путь не зависел от частоты кадров.
    float Turn = 0;
    for (float Rest = FMath::Min(Dt, .1f); Rest > 0; Rest -= 1.f / 240)
    {
        const float H = FMath::Min(Rest, 1.f / 240), Way = FMath::Sign(Left - Turn);
        const float Push = (Rate * Rate * (Left - Turn) - 2 * Rate * Speed) * Way;
        Speed = FMath::Clamp(Speed + Way * FMath::Min(Push, MaxSpeed * 8) * H, -MaxSpeed, MaxSpeed);
        Turn += Speed * H;
    }
    return Take(Turn);
}

float FObolonLook::Settle(float Dt)
{
    bBack = false;
    const float Left = GetLeft();
    float Turn = Speed * (1 - FMath::Exp(-16 * Dt)) / 16;
    Speed *= FMath::Exp(-16 * Dt);
    if (FMath::Abs(Speed) < 2) Speed = 0;
    if (Turn * Left <= 0 || FMath::Abs(Turn) > FMath::Abs(Left)) { Speed = 0; Turn = 0; } // только к взгляду и не дальше него
    return Take(Turn);
}

// ---------------------------------------------------------------- Ключевые позы

namespace
{
    constexpr float LegReach = 80;    // от бедра до щиколотки; у прямой ноги 80,6, но там колено щёлкает: малейший сдвиг уводит его на сантиметры
    constexpr float Tallest = 92.2f;  // таз стоящего над землёй

    constexpr float ToeLong = 9, ToeHigh = 2.5f; // от сустава пальцев до носка и насколько он выше земли, см
    /** На сколько градусов вся ступня уже встала на кончик носка: пальцы гнутся примерно на 30, дальше она перекатывается через него. */
    float Tiptoe(float Heel) { return Heel < 20 ? 0 : Heel < 40 ? FMath::Square(Heel - 20) / 40 : Heel - 30; }
    /** Куда при этом уходит сустав пальцев. */
    FVector OverTip(float Heel, float Part)
    {
        double Sin, Cos;
        FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(double(Tiptoe(Heel) * Part)));
        return FVector(ToeLong * (1 - Cos) + ToeHigh * Sin, 0, ToeLong * Sin + ToeHigh * (Cos - 1));
    }

    struct FObolonMark { float T, V; };

    /** Кривая через ключи: гладкая, на концах останавливается. Starts и Ends — если движение там не кончается: доля наклона крайнего отрезка. */
    template <int32 N> float Along(const FObolonMark (&K)[N], float T, float Starts = 0, float Ends = 0)
    {
        int32 I = 0;
        while (I < N - 2 && T > K[I + 1].T) ++I;
        auto Between = [&](int32 A, int32 B) { return (K[B].V - K[A].V) / (K[B].T - K[A].T); };
        auto Slope = [&](int32 J) { return J == 0 ? Starts * Between(0, 1) : J == N - 1 ? Ends * Between(N - 2, N - 1) : Between(J - 1, J + 1); };
        const float H = K[I + 1].T - K[I].T, X = FMath::Clamp((T - K[I].T) / H, 0.f, 1.f), X2 = X * X, X3 = X2 * X;
        return K[I].V * (2 * X3 - 3 * X2 + 1) + Slope(I) * H * (X3 - 2 * X2 + X) + K[I + 1].V * (3 * X2 - 2 * X3) + Slope(I + 1) * H * (X3 - X2);
    }

    /** Замкнутая кривая через восемь поз цикла. */
    float Around(const float (&K)[8], float T)
    {
        const float P = FMath::Frac(T) * 8;
        const int32 I = FMath::FloorToInt(P) & 7;
        const float X = P - FMath::FloorToInt(P), A = K[(I + 7) & 7], B = K[I], C = K[(I + 1) & 7], D = K[(I + 2) & 7];
        return B + .5f * X * (C - A + X * (2 * A - 5 * B + 4 * C - D + X * (3 * (B - C) + D - A)));
    }

    /**
     * Один вид шага. Ступня: наклон (плюс — носок вверх) по доле опоры и по доле переноса, подъём подушечки в переносе, см.
     * Bob — высота таза от касания одной ноги до касания другой. Arm и Elbow — плечо вперёд и сгиб локтя, градусов; ноль цикла — касание ногой той же стороны,
     * поэтому рука в нём позади.
     */
    struct FGait
    {
        FObolonMark Roll[6], Swing[7], Rise[7];
        float Bob[8], Arm[8], Elbow[8];
        float Front, Stand;             // где касается впереди таза и сколько тело проходит над стопой, см
        float Tall, Lean, Curl;         // высота таза, наклон вперёд от голеностопа, изгиб спины
        float Hips, Chest, Tilt, Sway;  // размах: таз и грудь вокруг вертикали, перекос таза, градусов; таз в стороны, см
        float Width, Open, Grip;        // стопа от середины, рука от бока, градусов; кулак
    };

    // Шаг: пятка, перекат на всю стопу, отрыв пятки, толчок носком, перенос низко над землёй.
    const FGait Walking = {
        {{0, 17}, {.16f, 1}, {.45f, 0}, {.68f, -9}, {.86f, -30}, {1, -48}},
        {{0, -48}, {.14f, -52}, {.34f, -30}, {.55f, -6}, {.75f, 9}, {.9f, 17}, {1, 17}},
        {{0, 0}, {.14f, 5}, {.32f, 7}, {.5f, 5}, {.7f, 5}, {.88f, 3}, {1, 0}},
        {-1.5f, -2.f, -1.f, .7f, 1.8f, 2.f, 1.f, -.6f},
        {-21, -18, -8, 6, 17, 20, 11, -7}, {13, 13, 16, 22, 29, 31, 25, 17},
        35, 64, 89.f, 6, 5, 5, 6, 2.6f, 2.2f, 7, 8, .34f};
    // Бег трусцой: стопа ставится под себя почти плашмя, колено мягко принимает вес, после толчка обе ноги в воздухе, пятка подтягивается назад и вверх.
    // Путь стопы у бега и спринта — из записи ALS: пятка рано отрывается, голень складывается за спиной и выносится вперёд уже опускаясь.
    const FGait Jogging = {
        {{0, 7}, {.18f, 0}, {.42f, -10}, {.64f, -35}, {.84f, -55}, {1, -76}},
        {{0, -76}, {.14f, -81}, {.3f, -79}, {.46f, -48}, {.62f, -8}, {.8f, 12}, {1, 7}},
        {{0, 0}, {.14f, 17}, {.28f, 27}, {.42f, 20}, {.58f, 8}, {.78f, 6}, {1, 0}},
        {-.6f, -2.7f, -3.3f, -1.6f, 1.2f, 2.8f, 2.8f, 1.4f},
        {-41, -36, -20, 4, 24, 28, 14, -18}, {84, 82, 80, 84, 94, 98, 94, 88},
        31, 72, 86.2f, 10, 5, 8, 9, 3.2f, 1.2f, 5.5f, 17, .66f};
    // Спринт: касание передней частью стопы, корпус наклонён, колено высоко, пятка почти у ягодицы, руки работают широко.
    const FGait Sprinting = {
        {{0, 2}, {.2f, -4}, {.45f, -24}, {.65f, -45}, {.84f, -64}, {1, -85}},
        {{0, -85}, {.14f, -105}, {.3f, -129}, {.46f, -94}, {.62f, -31}, {.8f, 12}, {1, 2}},
        {{0, 0}, {.14f, 26}, {.28f, 42}, {.42f, 31}, {.58f, 16}, {.78f, 11}, {1, 0}},
        {-.6f, -2.4f, -2.8f, -1.2f, 1.2f, 2.4f, 2.4f, 1.f},
        {-58, -52, -30, 6, 36, 44, 24, -24}, {82, 76, 72, 84, 104, 110, 102, 92},
        25, 72, 86.f, 17, 6, 10, 12, 3.4f, .8f, 4.5f, 17, .85f};
    // Назад: сначала подушечка, потом пятка; ноги далеко не выносит, корпус прямой.
    const FGait Retreating = {
        {{0, -24}, {.22f, -9}, {.45f, 0}, {.7f, 1}, {.88f, 5}, {1, 11}},
        {{0, 11}, {.18f, 4}, {.38f, -14}, {.56f, -26}, {.76f, -31}, {.9f, -27}, {1, -24}},
        {{0, 0}, {.18f, 6}, {.38f, 13}, {.54f, 14}, {.74f, 10}, {.9f, 4}, {1, 0}},
        {-.8f, -2.f, -2.2f, -.8f, 1.f, 2.f, 1.9f, .7f},
        {20, 17, 8, -5, -15, -18, -10, 6}, {62, 60, 56, 52, 50, 50, 54, 60},
        34, 66, 85.5f, 4, 6, 5, 5, 2.4f, 1.6f, 8, 12, .5f};
    // В приседе: короткий мягкий шаг на согнутых ногах, таз почти не ходит вверх-вниз.
    const FGait Creeping = {
        {{0, 9}, {.18f, 1}, {.45f, 0}, {.66f, -10}, {.85f, -27}, {1, -42}},
        {{0, -42}, {.16f, -44}, {.36f, -28}, {.56f, -8}, {.76f, 5}, {.9f, 10}, {1, 9}},
        {{0, 0}, {.16f, 6}, {.36f, 11}, {.54f, 11}, {.74f, 8}, {.9f, 4}, {1, 0}},
        {-.5f, -.9f, -.6f, .2f, .8f, .9f, .5f, -.2f},
        {-4, -2, 6, 16, 24, 26, 18, 6}, {58, 58, 60, 64, 70, 72, 68, 62},
        37, 72, 57, 33, 16, 6, 6, 1.6f, 1.8f, 10, 14, .45f};

    /** Смесь видов шага на этой скорости. Всё спрашивается через неё, поэтому при смене темпа меняются только доли, а фаза продолжается. */
    struct FBlend
    {
        const FGait* Of[5] = {&Walking, &Jogging, &Sprinting, &Retreating, &Creeping};
        float Part[5];
        FBlend(float Pace, float Crouch, float Back, float Aim)
        {
            const float Jog = FMath::SmoothStep(FMath::Lerp(150.f, 210.f, Aim), FMath::Lerp(330.f, 480.f, Aim), Pace), Dash = FMath::SmoothStep(460.f, 680.f, Pace);
            const float Up = (1 - Crouch) * (1 - Back);
            Part[0] = Up * (1 - Jog);
            Part[1] = Up * (Jog - Dash);
            Part[2] = Up * Dash;
            Part[3] = (1 - Crouch) * Back;
            Part[4] = Crouch;
        }
        template <typename T> float Sum(T&& Ask) const
        {
            float V = 0;
            for (int32 I = 0; I < 5; ++I) if (Part[I] != 0) V += Part[I] * Ask(*Of[I]);
            return V;
        }
        float Of1(float FGait::* What) const { return Sum([What](const FGait& G) { return G.*What; }); }
    };

    float Smooth(float V) { return FMath::SmoothStep(0.f, 1.f, V); }
    float Damped(float Now, float To, float Dt, float Rate) { return FMath::Lerp(To, Now, FMath::Exp(-Rate * Dt)); }
    float YawTo(float From, float To) { return FMath::FindDeltaAngleDegrees(From, To); }
    /** Плавная случайная величина от -1 до 1: в каждой целой точке своя, между ними без рывков. Одинаковый путь — одинаковые движения. */
    float Wander(double At, uint32 Seed)
    {
        const double Whole = FMath::FloorToDouble(At);
        auto Dot = [Seed](int64 I) { return float(HashCombineFast(GetTypeHash(I), Seed * 2654435761u) % 2001) / 1000 - 1; };
        return FMath::Lerp(Dot(int64(Whole)), Dot(int64(Whole) + 1), Smooth(float(At - Whole)));
    }
    // ---- Подкат: места от подошв, по ходу, вправо, вверх, см
    const FVector SlideHips(-10, 0, 17), SlideHeel(80, -13, 1), SlideAnkle(10, 0, 8);
    /** Правая ступня лежит на внешнем ребре под левым бедром: носок влево и вперёд, подъём — по ходу. */
    FQuat SlideSole() { return FRotationMatrix::MakeFromXZ(FVector(.6, -.8, 0), FVector(.79, .59, .13)).ToQuat(); }
    /** Пружина без перелёта: догоняет цель и сохраняет скорость, с которой её застали. */
    void Spring(FVector& At, FVector& Speed, const FVector& To, float Dt, float Rate)
    {
        const FVector Off = At - To, Run = (Speed + Off * Rate) * Dt;
        const double Fade = FMath::Exp(-Rate * Dt);
        At = To + (Off + Run) * Fade;
        Speed = (Speed - Run * Rate) * Fade;
    }
    /** Доля времени переноса, какой её видит стопа: в середине она чуть впереди часов. */
    float Carried(float U) { return FMath::Pow(U, .94f); }
    /**
     * Сколько пройти за кадр к цели, до которой осталось Off: за этот кадр уходит Part оставшегося времени. Начинает с той скорости, с какой застали,
     * и к сроку встаёт. Цель сдвинулась или срок изменился — путь гнётся, а не рвётся.
     */
    template <typename T> T Approach(const T& Off, T& Speed, float Part, float Dt)
    {
        if (Part >= 1) { Speed *= 0; return Off; }
        if (Part <= 0 || Dt <= 0) return Off * 0;
        const float Left = Dt / Part, Rest = 1 - Part;
        const T Way = Off * (Part * Part * (3 - 2 * Part)) + Speed * (Left * Part * Rest * Rest);
        Speed = Off * (6 * Part * Rest / Left) + Speed * (Rest * (1 - 3 * Part));
        return Way;
    }
}

float FObolonWalk::GetStride(float Speed, bool bCrouch)
{
    static const FObolonMark Long[] = {{0, 76}, {100, 118}, {200, 160}, {300, 218}, {450, 300}, {700, 415}, {1000, 520}};
    int32 I = 0;
    while (I < 5 && Speed > Long[I + 1].T) ++I;
    const float V = FMath::Lerp(Long[I].V, Long[I + 1].V, FMath::Clamp((Speed - Long[I].T) / (Long[I + 1].T - Long[I].T), 0.f, 1.f));
    return bCrouch ? FMath::Min(V, 100 + Speed * .27f) : V;
}

// ---------------------------------------------------------------- Опора

// Таз в момент касания уже летит вниз с этой скоростью: ноги гасят её, а не начинают с нуля.
void FObolonWalk::Land(float Speed) { Fell = FMath::Max(Fell, FMath::Min(Speed, 1200.f)); }

FVector FObolonWalk::Home(int32 S, const FFrame& F) const
{
    const float Out = S ? 1 : -1, Low = Crouch.At, Knee = Kneel.At;
    // Стоит вполоборота, левая чуть впереди. В приседе левая впереди всей стопой, правая позади на носке; без прицела опускается на правое колено.
    return F.Feet + FRotator(0, F.Yaw, 0).RotateVector(FVector(5 + (S ? -6 - 15 * Low - 13 * Knee : 5 + 13 * Low + 8 * Knee), Out * (12 + 3.5f * Low - (S ? 6.5f : 0) * Knee), 0));
}

FVector FObolonWalk::Ground(const FVector& At, const FFrame& F, FFloor Floor, FVector* Normal, float Ahead) const
{
    const double Base = F.Feet.Z + Ahead;
    double Z = Base;
    FVector N = FVector::UpVector;
    // Выше шага и глубоко внизу — уже не опора: стол, край крыши.
    bool bFound = Floor(FVector(At.X, At.Y, Base), Z, N) && Z <= Base + 50 && Z >= Base - 50;
    // Впереди лестница или подъём, а тело ещё на ровном: земля там выше, чем ищут обычно. Стол и стена не в счёт: на полпути к ним она не поднимается.
    if (const double Far = FVector::Dist2D(At, F.Feet); !bFound && F.bGround && Far > 50) for (const double More : {45., 90.})
    {
        const FVector Half = FMath::Lerp(F.Feet, At, .55);
        double High = 0, Mid = 0;
        FVector Up = FVector::UpVector, Any;
        if (!Floor(FVector(At.X, At.Y, Base + More), High, Up) || High - Base > .95 * Far || High < Base) continue;
        const double Rise = High - Base;
        if (!Floor(FVector(Half.X, Half.Y, Base + .5 * Rise), Mid, Any) || Mid - Base < .25 * Rise || Mid - Base > .9 * Rise) continue;
        Z = High;
        N = Up;
        bFound = true;
        break;
    }
    if (!bFound) { Z = Base; N = FVector::UpVector; }
    if (Normal) *Normal = N;
    return FVector(At.X, At.Y, Z);
}

void FObolonWalk::Lift(FLeg& L) const
{
    L.bLoose = L.bUp;
    L.bUp = true;
    L.U = 0;
    L.From = L.To = L.At;
    L.ToYaw = L.Yaw;
    L.FromPitch = L.Pitch;
    L.ToNormal = L.Normal;
    L.Flow = FVector::ZeroVector;
    L.Spin = L.Span = L.Pin = 0;
    L.Rate = 100; // новый перенос сразу идёт своим темпом
    L.bLate = L.bBrake = false;
    L.bFresh = true;
}

void FObolonWalk::Redirect(FLeg& L) const
{
    const FVector Keep = L.Speed.GetClampedToMaxSize2D(900);
    const float Turn = FMath::Clamp(L.Spin, -600.f, 600.f);
    Lift(L);
    // Вниз — тем быстрее, чем выше стопа: в землю она с этой скоростью не уходит.
    L.Flow = FVector(Keep.X, Keep.Y, FMath::Clamp(Keep.Z, -FMath::Clamp(12 * (L.At.Z - LastFeet.Z), 60., 600.), 160 + 8 * FMath::Max(0., LastFeet.Z - L.At.Z))); // вверх — тоже, если стопа ещё под краем
    L.Spin = Turn;
}

void FObolonWalk::Touch(FLeg& L, FFloor Floor, const FFrame& F)
{
    const double Was = L.At.Z;
    const float Far = FVector::Dist2D(L.At, L.From);
    L.At = Ground(L.At, F, Floor, &L.ToNormal, FMath::Clamp(float(L.To.Z - F.Feet.Z), -70.f, 70.f));
    L.Settle = FMath::Clamp(float(Was - L.At.Z), -12.f, 30.f); // остаток высоты уходит за пару кадров, а не скачком
    L.bUp = L.bLate = false;
    L.bBrake = L.Pin > 0;
    L.U = L.Pin = 0;
    if (!L.bHush && Far > 14 && Loud <= 0)
    {
        ++Planted;
        if (bDodge) Loud = .19f; // мелкие шажки не трещат
    }
    L.bHush = false;
}

void FObolonWalk::Begin(const FFrame& F, FFloor Floor)
{
    bReady = bWasGround = true;
    bWasSlide = false;
    bMoving = bBack = bDodge = bFlew = false;
    for (FObolonEase* E : {&Go, &Hip, &Chest, &Gaze, &LeanX, &LeanY, &OwnX, &OwnY, &BankX, &BankY, &Weight, &Back, &Duck, &Dodge, &Kneel, &Slid, &Gait, &HighLag}) E->Set(0);
    Crouch.Set(F.bCrouch ? 1 : 0);
    ArmLag.Set(0);
    ArmPace.Set(0);
    BodyLag.Set(0);
    bTaken = false;
    Drop.Set(0);
    bPalms = false;
    Soars = ArmPhase = ArmMove = Phase = Pace = Air = Climb = Restless = SwayZ = Sink = SinkSpeed = Fell = Aloft = Leap = Stretch = Near = Stays = Long = AirPhase = Hard = Brace = PhaseRate = PaceSpeed = Slips = Paces = Halts = 0;
    Flips = Still = Turned = 0;
    Sway = Course = FVector::ZeroVector;
    LastVelocity = F.Velocity;
    Height = float(F.Feet.Z);
    for (int32 S = 0; S < 2; ++S)
    {
        Legs[S] = FLeg();
        Legs[S].At = Ground(Home(S, F), F, Floor, &Legs[S].Normal);
        Legs[S].ToNormal = Legs[S].Normal;
        Legs[S].Yaw = F.Yaw + (S ? 13 : -7);
        Legs[S].Was = Legs[S].At;
    }
}

// ---------------------------------------------------------------- Кадр

FObolonRiderPose FObolonWalk::Step(const FFrame& F, FFloor Floor)
{
    const float Dt = FMath::Clamp(F.Dt, 0.f, .1f);
    const FVector Flat(F.Velocity.X, F.Velocity.Y, 0);
    const float Speed = Flat.Size();
    if (bReady && FVector::DistSquared(F.Feet, LastFeet) > FMath::Square(FMath::Max(120.f, float(F.Velocity.Size()) * F.Dt * 2 + 60))) Reset();
    if (!bReady) Begin(F, Floor);
    LastFeet = F.Feet;
    Clock += Dt;
    Loud = FMath::Max(0.f, Loud - Dt);

    // Ноги после клипа: та, что стояла, так и стоит, другая продолжает шаг со своей скоростью.
    const bool bTook = bTaken;
    if (bTaken) for (int32 S = 0; S < 2; ++S)
    {
        FLeg& L = Legs[S];
        const FTaken& T = Taken[S];
        const FVector Right = T.Sole.GetUnitAxis(EAxis::Y), Front_ = T.Sole.GetUnitAxis(EAxis::X);
        L.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Right.X, Right.Y));
        const FQuat Even = FRotator(0, L.Yaw, 0).Quaternion();
        L.Pitch = L.PitchWas = FMath::Clamp(FMath::RadiansToDegrees(float(FMath::Atan2(Front_.Z, Front_ | Even.GetForwardVector()))), -135.f, 45.f);
        // Обратно к Rolled: место стопы, как если бы она стояла ровно.
        const FVector Ball(3.9, 0, 3.9);
        L.At = T.Sole.GetLocation() + (L.Pitch > 0 ? FVector(0, 0, -17 * FMath::Sin(FMath::DegreesToRadians(double(L.Pitch)))) : FRotator(L.Pitch, L.Yaw, 0).RotateVector(Ball) - Even.RotateVector(Ball + OverTip(-L.Pitch, FMath::Clamp(Go.At, 0.f, 1.f))));
        L.Was = L.At;
        L.Speed = T.Speed;
        L.Spin = L.Settle = L.Nods = 0;
        FVector Normal;
        const FVector Spot = Ground(L.At, F, Floor, &Normal);
        const float High = float(L.At.Z - Spot.Z);
        // Стоит — только та, что у самой земли: оставшаяся ниже края ещё поднимается к нему.
        if (F.bGround && FMath::Abs(High) < 5 && T.Speed.SizeSquared() < FMath::Square(120))
        {
            L.bUp = L.bHush = false;
            L.U = 0;
            L.Settle = FMath::Max(High, -6.f);
            L.At = Spot;
            L.Normal = L.ToNormal = Normal;
        }
        else
        {
            Redirect(L);
            if (!F.bGround) L.Flow = T.Speed - F.Velocity;
        }
    }
    bTaken = false;

    // ---- Куда и как быстро идёт. Только по настоящей скорости: упёрся в стену — ноги стоят.
    const bool bWas = bMoving;
    const float Aim = FMath::Clamp(F.Aim, 0.f, 1.f);
    // На развороте скорость проходит через ноль за кадр-другой: это не остановка, шаг не начинается заново.
    Still = Speed > (bMoving ? 14 : 26) ? 0 : Still + Dt;
    const bool bSlide = F.bSlide && F.bGround;
    // Приземлился и дальше не идёт: стоит на обеих ногах, пока тело гасит скорость, а не семенит.
    if (F.bGround && !bWasGround && !F.bGo && !bSlide) Brace = .3f;
    Brace = F.bGround && !F.bGo && !bSlide && Speed > 14 ? FMath::Max(0.f, Brace - Dt) : 0;
    bMoving = F.bGround && !bSlide && Brace <= 0 && (Still <= 0 || (bMoving && Still < .04f));
    Slips = Damped(Slips, bSlide ? 1 : 0, Dt, 24);
    Slid.Step(Slips, Dt, 18);
    // Просят обратно, а он ещё бежит вперёд: скорость пройдёт через ноль за десять кадров. Ноги в это время не ждут своего такта.
    const bool bTurns = bMoving && bWas && F.bReverse && bWasGround && Speed > 90;
    if (bTurns && Turned <= 0) for (FLeg& L : Legs) if (L.bUp && L.Pin <= 0 && L.U > .28f)
    {
        // Нога, которая шла вперёд, упирается там, где она есть, и от неё тело уходит обратно.
        const FVector Off = L.At + FVector(L.Flow.X, L.Flow.Y, 0) * .03 - F.Feet;
        const double Runs = Off | LastWay, Stops = .035 * Speed;
        L.Pin = FMath::Min(1 / .2f, (1 - L.U) / .08f);
        L.To = Ground(F.Feet + Off + LastWay * (FMath::Clamp(Runs, Stops - 36, Stops + 28) - Runs), F, Floor, &L.ToNormal);
        L.ToYaw = L.Yaw + FMath::Clamp(YawTo(L.Yaw, F.Yaw + F.Turn), -25.f, 25.f);
    }
    Turned = bTurns ? .3f : FMath::Max(0.f, Turned - Dt);
    Halts = Damped(Halts, F.Halt < 1000 || Turned > 0 ? 1 : 0, Dt, 14);
    {
        FObolonEase E{Pace, PaceSpeed};
        Pace = FMath::Max(0.f, E.Step(Speed, Dt, 30));
        PaceSpeed = E.Speed;
    }
    ArmPace.Step(Pace, Dt, 13);
    Go.Step(bMoving ? 1 : 0, Dt, bMoving ? 20 : 13);
    Paces = Damped(Paces, bMoving ? 1 : F.bGround ? 0 : Stretch, Dt, 28);
    Gait.Step(Paces, Dt, 16); // руки в прыжке с разбега остаются в беге
    Crouch.Step(F.bCrouch ? 1 : 0, Dt, 15);
    Duck.Step(F.bCrouch ? FMath::Clamp((FMath::Lerp(138.f, 152.f, Aim) - F.Ceiling) / FMath::Lerp(26.f, 40.f, Aim), 0.f, 1.f) : 0, Dt, 16);
    Air = Damped(Air, F.bGround ? 0 : 1, Dt, F.bGround ? 16 : 11);
    if (Speed > 1) LastWay = Flat / Speed;
    const FVector Way = LastWay;
    // Мечется влево-вправо или вперёд-назад. Каждый разворот на ходу — повод не поворачивать таз вслед за скоростью, а отступить приставным шагом:
    // ноги короче и ниже, корпус остаётся лицом вперёд. Пошёл в одну сторону — обычный шаг возвращается сам.
    if (bMoving && Speed > 40)
    {
        if ((Course | Way) < -.15) { Flips = FMath::Min(1.f, Flips + FMath::Lerp(.36f, .62f, Aim)); Course = Way; }
        else Course = FMath::Lerp(Way, Course, double(FMath::Exp(-9 * Dt)));
    }
    else Course *= FMath::Exp(-4 * Dt);
    Flips *= FMath::Exp(-(bMoving ? 1.9f : 3.f) * Dt);
    Dodge.Step(F.bGround ? Smooth(Flips * 1.35f) : 0, Dt, 16);
    const float Shuffle = FMath::Clamp(Dodge.At, 0.f, 1.f);
    const bool bDodged = bDodge;
    bDodge = bMoving && (Shuffle > (bDodge ? .3f : .5f) || (bDodge && Legs[0].bUp && Legs[1].bUp)); // обычный шаг начинается с опоры
    if ((bDodge != bDodged || bMoving != bWas) && F.bGround && bWasGround && !bSlide && !bWasSlide) for (FLeg& L : Legs) if (L.bUp) Redirect(L);
    Kneel.Step(F.bGround && !bMoving && !bSlide && F.bCrouch && Dodge.At < .2f ? (1 - Aim) * FMath::Clamp((Crouch.At - .7f) / .3f, 0.f, 1.f) : 0, Dt, bMoving ? 14 : 7);
    const float Goal = F.Yaw + F.Turn, Low = FMath::Clamp(Crouch.At, 0.f, 1.f), Moving = FMath::Clamp(Go.At, 0.f, 1.f);
    // Назад или вперёд — относительно курса, к которому тело доворачивается: на развороте человек сразу шагает вперёд.
    const float Angle = YawTo(Goal, float(Way.Rotation().Yaw));
    if (FMath::Abs(Angle) > 112) bBack = true;
    else if (FMath::Abs(Angle) < 98) bBack = false;
    Back.Step(bBack ? 1 : 0, Dt, 14);

    const FBlend G(Pace, Low, FMath::Clamp(Back.At, 0.f, 1.f) * FMath::Clamp(Pace / 120, 0.f, 1.f), Aim);
    const float Steep = FMath::Clamp(Climb / FMath::Max(150.f, Pace), -.7f, .7f) * Go.At; // уклон под ногами по ходу
    const float Stride = FMath::Lerp(GetStride(Pace), GetStride(Pace, true), Low) * (1 - .13f * Back.At * (1 - Low)) * (1 - .4f * FMath::Abs(Steep)) * (1 - .35f * Shuffle);
    const float Stand = FMath::Min(G.Of1(&FGait::Stand), Stride * .62f), Front = G.Of1(&FGait::Front) * Stand / FMath::Max(1.f, G.Of1(&FGait::Stand)), Duty = Stand / Stride;

    // ---- Повороты. Таз идёт к направлению шага, назад — к обратному; грудь следует за ним, голова остаётся на взгляде. С прицелом грудь держит цель.
    const float Side = float(FRotator::NormalizeAxis(Angle + (bBack ? 180 : 0)));
    const float Toes = (YawTo(F.Yaw, Legs[0].Yaw + 7) + YawTo(F.Yaw, Legs[1].Yaw - 13)) / 2; // куда смотрят стоящие ступни
    const float Aside = FMath::Clamp(Side * FMath::Lerp(.8f, .62f, Aim), -72.f, 72.f) * (1 - .82f * Shuffle);
    const float SlideYaw = float(F.SlideWay.Rotation().Yaw);
    const float WantHip = bMoving ? FMath::Clamp(F.Turn + Aside, -78.f, 78.f) : bSlide ? FMath::Clamp(YawTo(F.Yaw, SlideYaw), -75.f, 75.f) : F.bGround ? FMath::Clamp(Toes * .7f, -40.f, 40.f) : Hip.At * .9f;
    const float WantChest = (bMoving ? FMath::Clamp(F.Turn * .6f + Aside * .68f, -52.f, 52.f) : WantHip * .35f) * (1 - Aim);
    Hip.Step(WantHip, Dt, bMoving ? 13 : 14);
    Chest.Step(WantChest, Dt, 12);
    Gaze.Step(FMath::Clamp(F.Turn, -62.f, 62.f), Dt, 16);
    const float LegYaw = F.Yaw + Hip.At;
    const float LandYaw = F.Yaw + (bMoving ? FMath::Clamp(F.Turn + Aside, -100.f, 100.f) : 0); // куда таз смотрит к касанию
    const FQuat Facing = FRotator(0, LandYaw, 0).Quaternion();

    // ---- Касание и отрыв всего тела
    if (F.bGround && !bWasGround)
    {
        Loud = .12f; // звук приземления даёт сам персонаж
        Hard = FMath::Clamp((Fell - 560) / 560, 0.f, 1.f);
        SinkSpeed = -Fell * (bMoving ? .7f + .06f * Hard : .84f);
        Long = FMath::Min(Long, .8f);
        for (int32 S = 0; S < 2; ++S)
        {
            FLeg& L = Legs[S];
            // На бегу принимает одна нога, другая продолжает шаг. С места и на остановке — обе.
            if (bMoving && S != Lead)
            {
                Redirect(L);
                if (F.bRoll) L.Flow -= FVector(F.Velocity.X, F.Velocity.Y, 0); // в кувырок нога летит дальше вместе с телом
                continue;
            }
            // Место прежнего шага осталось там, откуда спрыгнул. Опору ищет на высоте подошв, иначе стопа встала бы в воздухе.
            L.From = L.To = FVector(L.At.X, L.At.Y, F.Feet.Z);
            L.bHush = true;
            Touch(L, Floor, F);
        }
        Climb = 0;
        Restless = .25f;
    }
    const bool bLeft = !F.bGround && bWasGround;
    if (bLeft)
    {
        Aloft = Near = 0;
        AirPhase = Phase;
        Stays = F.bGo ? 0 : 1;
        Leap = F.Velocity.Z > 150 ? 1 : 0;
        Stretch = FMath::Clamp((Speed - 120) / 250, 0.f, 1.f);
        // Вперёд идёт нога, которая уже в переносе, или та, что позади.
        Lead = Legs[0].bUp != Legs[1].bUp ? (Legs[0].bUp ? 0 : 1) : ((Legs[1].At - Legs[0].At) | Way) < 0 ? 1 : 0;
    }
    if (F.bGround) Fell = 0;
    bWasGround = F.bGround;
    const bool bSlides = bSlide && !bWasSlide;
    if (bWasSlide && !bSlide && F.bGround)
    {
        // Из подката встаёт через вытянутую левую: пятка упирается, правая выходит из-под тела вперёд.
        for (FLeg& L : Legs) Redirect(L);
        if (bMoving) { Touch(Legs[0], Floor, F); ++Planted; }
    }
    bWasSlide = bSlide;
    if (!F.bGround)
    {
        Aloft += Dt;
        Near = Damped(Near, Smooth((.34f - F.Landing) / .28f), Dt, 24);
        Stays = Damped(Stays, F.bGo ? 0 : 1, Dt, 9);
        // Шаг не обрывается на толчке: к касанию рука и таз приходят туда же, куда ведущая нога.
        const float Left = FMath::Frac(.5f * Lead - AirPhase + 1);
        Phase = FMath::Frac(AirPhase + (Left > .72f ? 0 : Left) * FMath::Max(.85f * Smooth(Aloft / .7f), Near));
    }
    Long = Damped(Long, F.bGround ? 0 : FMath::SmoothStep(720.f, 1080.f, float(-F.Velocity.Z)) * (1 - .45f * Near), Dt, F.bGround ? 11 : 8);
    // Пружина приземления: после высокого падения мягче, и встаёт дольше. Малые шаги не дают ей взорваться на низкой частоте кадров.
    const float Stiff = FMath::Lerp(170.f, 92.f, Hard), Damp = FMath::Lerp(22.f, 17.f, Hard);
    for (float Left = Dt; Left > 0; Left -= .005f)
    {
        const float H = FMath::Min(Left, .005f);
        SinkSpeed += (-Stiff * Sink - Damp * SinkSpeed) * H;
        Sink = FMath::Min(0.f, Sink + SinkSpeed * H);
    }

    // ---- Фаза: пройденный путь, сверенный с местом опорной стопы
    auto Share = [&](int32 S) { return FMath::Frac(Phase + .5f * S); };
    auto Worn = [&](int32 S) { return (Front - float((Legs[S].At - F.Feet) | Way)) / FMath::Max(1.f, Stand); }; // сколько опоры уже пройдено, по месту
    const float Before[2] = {Share(0), Share(1)};
    bool bJumped = false;
    if (bMoving) Strides += Speed * Dt / Stride;
    if (bMoving)
    {
        const bool bUp0 = Legs[0].bUp, bUp1 = Legs[1].bUp;
        if (bDodge) Phase = FMath::Frac(Phase + Speed * Dt / Stride); // ноги ставит не фаза, она нужна только рукам
        else if (!bWas || bDodged)
        {
            // Первый шаг. Вес уходит на одну ногу, другая сразу отрывается: та, что уже в воздухе, дальше сзади или со стороны движения.
            const float Late = float((Legs[1].At - Legs[0].At) | Way), Aside_ = float(FRotator(0, LegYaw, 0).UnrotateVector(Way).Y);
            const int32 First = bUp0 != bUp1 ? (bUp0 ? 0 : 1) : FMath::Abs(Late) > 7 ? (Late < 0 ? 1 : 0) : Aside_ > 0 ? 1 : 0, Other = 1 - First;
            if (!Legs[First].bUp) Lift(Legs[First]);
            if (!Legs[Other].bUp) Phase = FMath::Frac(FMath::Clamp(Worn(Other), 0.f, 1.f) * Duty - .5f * Other + 1);
            bJumped = true;
        }
        else
        {
            Phase = FMath::Frac(Phase + Speed * Dt / Stride);
            // Развернулся, упёрся, сменил темп: ведёт та стопа, что стоит, а не часы. Если стоят обе — та, что встала позже.
            const int32 Rests = bUp0 && bUp1 ? INDEX_NONE : bUp0 ? 1 : bUp1 ? 0 : Worn(0) < Worn(1) ? 0 : 1;
            if (Rests != INDEX_NONE)
            {
                const float Real = FMath::Clamp(Worn(Rests), 0.f, 1.05f) * Duty, Off = float(FRotator::NormalizeAxis((Real - Share(Rests)) * 360)) / 360;
                bJumped = bTook || FMath::Abs(Off) > .14f;
                Phase = FMath::Frac(Phase + (bJumped ? Off : Off * (1 - FMath::Exp(-9 * Dt))) + 1);
            }
            else
            {
                // Обе в воздухе: первой встанет та, что впереди. Другая оторвалась раньше своего такта — часы переводятся, иначе ноги полетели бы вместе.
                const int32 First = bTook ? (((Legs[1].At - Legs[0].At) | Way) > 0 ? 1 : 0) : Legs[1].U > Legs[0].U ? 1 : 0;
                const float Lands = bTook ? .8f : FMath::Min(.5f + Duty, .96f);
                if (bTook || (!bFlew && Share(First) < Lands - .08f))
                {
                    Phase = FMath::Frac(Lands - .5f * First + 1);
                    bJumped = true;
                }
            }
        }
        bFlew = bUp0 && bUp1;
    }
    else bFlew = false;

    // ---- Высота земли под телом: ступени сглаживаются, на склоне таз не отстаёт
    const float Level = float(F.Feet.Z);
    if (F.bGround && Dt > 0)
    {
        const float Part = 1 - FMath::Exp(-15 * Dt), Off = Level - (Height + Climb * Dt);
        Height += Climb * Dt + Part * Off;
        Climb += Part * Part * .55f * Off / Dt;
        if (!bMoving && !bSlide) Climb *= FMath::Exp(-14 * Dt);
        Height = FMath::Clamp(Height, Level - 34, Level + 34);
        HighLag.Set(Height - Level);
    }
    else
    {
        // На толчке капсула срывается с места сразу, а таз — с той скорости, что была: сначала распрямляется нога, потом тело летит.
        if (bLeft) HighLag.Speed = Climb - float(F.Velocity.Z);
        Height = Level + HighLag.Step(0, Dt, 11);
        if (!F.bGround) Climb = 0;
    }

    // Фаза прыгает, когда шаг начинается с другой ноги или стопа сбилась с такта. Ноги идут по ней сразу, таз и руки — плавно.
    {
        float Went = Phase - ArmPhase;
        Went -= FMath::RoundToFloat(Went);
        float Leapt = !F.bGround ? 0 : Went - (bMoving ? Speed * Dt / Stride : 0); // что сверх пройденного пути — прыжок
        Leapt -= FMath::RoundToFloat(Leapt);
        // Толчок, касание и подкат останавливают или пускают фазу за один кадр. Руки и таз свою скорость за кадр не меняют: доигрывают и догоняют.
        const float Rate = Dt > 0 ? (Went - Leapt) / Dt : PhaseRate, Change = FMath::Clamp(Rate - PhaseRate, -4.f, 4.f);
        PhaseRate = Rate;
        for (FObolonEase* E : {&ArmLag, &BodyLag})
        {
            E->Speed -= Change;
            E->At -= Leapt;
            E->At -= FMath::RoundToFloat(E->At); // полный оборот ничего не меняет
            E->Step(0, Dt, E == &BodyLag ? 12 : F.bEasyArms ? 5 : 9);
        }
        if (Go.At < .05f) BodyLag.Set(0);
        ArmPhase = Phase;
    }

    // ---- Таз
    const float Beat = Phase + BodyLag.At;
    const float Cycle = FMath::Cos(UE_TWO_PI * Beat), Bearing = FMath::Cos(UE_TWO_PI * (Beat - Duty / 2)), Ground_ = 1 - Air; // 1 — касание левой; 1 — вес на левой
    const float Squat = FMath::Max(Low, .85f * FMath::Max(F.Low, 0.f)), Firm = Moving * Ground_ * (1 - .9f * Smooth(Shuffle * 2.6f)); // приставным шагом тело не качается: фаза на развороте меняется рывком
    // Стоя переносит вес с ноги на ногу раз в несколько секунд, а не качается.
    if (Clock > ShiftAt) { Shift = Shift > 0 ? -.55f - .45f * FMath::Frac(Clock * 7.31f) : .45f + .45f * FMath::Frac(Clock * 5.17f); ShiftAt = Clock + 4 + 4 * FMath::Frac(Clock * 3.7f); }
    Weight.Step(bMoving || !F.bGround ? 0 : Shift * (1 - Squat), Dt, bMoving ? 12 : 1.9f);
    Effort = Damped(Effort, FMath::Clamp((Pace - 300) / 350, 0.f, 1.f), Dt, .35f);
    Breath += Dt * (1.55f + 1.7f * Effort);
    const float Lungs = FMath::Sin(Breath) * (1 + .8f * Effort), Bob = G.Sum([&](const FGait& K) { return Around(K.Bob, 2 * Beat); }) * Firm;

    float Tall = FMath::Lerp(FMath::Lerp(Tallest, 52.f, Squat) - 10 * Kneel.At, G.Of1(&FGait::Tall), Moving * (1 - .85f * FMath::Max(F.Low, 0.f)));
    Tall -= 8.5f * Duck.At + 5 * Shuffle * Moving * (1 - Squat);
    Tall += Bob + .22f * Lungs * (1 - Moving) - .5f * FMath::Abs(Weight.At);
    const float Give = FMath::Max(Sink, -40.f) * (1 - .55f * Squat);
    Tall += Give - 9 * FMath::Abs(Steep) * (1 - Low);

    // Наклон всего тела от голеностопа: в беге вперёд, на разгоне и в вираже — в сторону ускорения, на торможении — от него.
    const FVector Push = Dt > 0 && F.bGround ? (Flat - FVector(LastVelocity.X, LastVelocity.Y, 0)) / Dt : FVector::ZeroVector;
    LastVelocity = F.Velocity;
    const FVector Own = Way * (G.Of1(&FGait::Lean) * Moving * (1 - Low) * (bBack ? -.4f : 1.f) * (1 - .7f * Shuffle)); // наклон самого шага: в клипах он уже есть
    const FVector Tip = Own + Push.GetSafeNormal() * (FMath::Min(1.f, float(Push.Size()) / 2600) * 7 * (1 - .5f * Aim)) + Way * (5 * Air * Stretch + 13 * Steep);
    // Вираж: чем быстрее бежит и круче поворачивает, тем сильнее всё тело наклонено внутрь. На прямой наклон уходит сам.
    const FVector Across = FVector::CrossProduct(FVector::UpVector, Way);
    const float Curve = F.bGround ? float(FMath::Clamp(Push | Across, -1800., 1800.)) : 0;
    const FVector Bank = Across * (FMath::RadiansToDegrees(FMath::Atan(Curve / 980)) * .34f * FMath::SmoothStep(220.f, 650.f, Pace) * Moving * (1 - Aim) * (1 - Shuffle));
    BankX.Step(float(Bank.X), Dt, 7);
    BankY.Step(float(Bank.Y), Dt, 7);
    LeanX.Step(float(Tip.X), Dt, 11);
    LeanY.Step(float(Tip.Y), Dt, 11);
    OwnX.Step(float(Own.X), Dt, 11);
    OwnY.Step(float(Own.Y), Dt, 11);

    const FQuat Pelvis = FRotator(0, LegYaw, 0).Quaternion();
    const float ChestYaw = F.Yaw + Chest.At - G.Of1(&FGait::Chest) * Cycle * Firm * (1 - .75f * Aim);
    const FVector Tilted = FRotator(0, ChestYaw, 0).UnrotateVector(FVector(LeanX.At + BankX.At, LeanY.At + BankY.At, 0)), Pushed = Tilted - FRotator(0, ChestYaw, 0).UnrotateVector(FVector(OwnX.At, OwnY.At, 0));
    // Присел и целится — спина выпрямляется: приклад у плеча, глаз у прицела. Под низким потолком выпрямиться некуда.
    const float Upright = Aim * Squat * (1 - Duck.At);
    const float Bow = FMath::Lerp(4.5f, 31.f, Squat) - 20 * Upright + G.Part[4] * 5 * Moving * (1 - Upright) + 21 * Duck.At - .55f * Give;
    FObolonRiderPose P;
    P.Tilt = G.Of1(&FGait::Tilt) * Bearing * Firm - 2.4f * Weight.At;
    P.Body = FRotator(-Bow - Tilted.X, ChestYaw, Tilted.Y * .8f + .9f * Weight.At);
    P.Twist = LegYaw + G.Of1(&FGait::Hips) * Cycle * Firm - ChestYaw;
    P.Curl = FMath::Lerp(FMath::Lerp(3.5f, 15.f, Squat), G.Of1(&FGait::Curl), Moving) - 9 * Upright + 5 * Duck.At + .9f * Lungs - .25f * Give + 3 * Air;
    P.Hips = FVector(F.Feet.X, F.Feet.Y, Height + Tall) + Pelvis.RotateVector(FVector(0, (3.1f * Weight.At - G.Of1(&FGait::Sway) * Bearing * Firm) * Ground_, 0))
        + (FVector(LeanX.At, LeanY.At, 0) * .22 + FVector(BankX.At, BankY.At, 0) * .85) * Ground_ + FRotator(0, F.Yaw, 0).RotateVector(FVector(-9 * Squat + .22f * Give, 0, 0));

    // ---- Подкат: сидит на согнутой правой, корпус откинут назад, с прицелом почти прямой
    const float Sits = FMath::Clamp(Slid.At, 0.f, 1.f);
    const FQuat Lane = FQuat::FindBetweenNormals(FVector::UpVector, F.SlideUp) * FRotator(0, LegYaw, 0).Quaternion();
    const FVector Seat(F.Feet.X, F.Feet.Y, Height);
    // Чем быстрее скользит, тем дальше откинут; тормозит — корпус идёт вперёд. Земля чуть подбрасывает и качает.
    const float Rush = FMath::Clamp((Speed - 280) / 420, 0.f, 1.2f), Shake = Sits * FMath::Clamp(Speed / 600, 0.f, 1.f);
    auto Rattle = [&](uint32 Seed, float Rate) { return Shake * Wander(Clock * Rate, Seed); };
    if (Sits > 0)
    {
        const FVector Back_ = FRotator(0, ChestYaw, 0).UnrotateVector(Lane.RotateVector(FVector(-1, .18, 0))) * (FMath::Lerp(13.f, 6.f, Aim) + Rush * FMath::Lerp(12.f, 3.f, Aim));
        const FRotator Leans(-Back_.X + 1.6f * Rattle(71, 9), ChestYaw + 2 * Rattle(72, 5), Back_.Y + 2.4f * Rattle(73, 6));
        P.Body = FQuat::Slerp(P.Body.Quaternion(), Leans.Quaternion(), Sits).Rotator();
        P.Curl = FMath::Lerp(P.Curl, FMath::Lerp(19.f, 9.f, Aim), Sits);
        P.Twist = FMath::Lerp(P.Twist, LegYaw - ChestYaw - 7, Sits);
        P.Tilt = FMath::Lerp(P.Tilt, 5.f, Sits);
        P.Hips = FMath::Lerp(P.Hips, Seat + Lane.RotateVector(SlideHips + FVector(0, 0, .5 + .9 * Rattle(74, 11))), double(Sits));
        P.KneeRight = Lane.RotateVector(FVector(.5, .86, .02)) * Sits;
        P.KneeLeft = Lane.RotateVector(FVector(.2, -.12, .97)) * Sits;
        const float Early = FMath::Min(1.f, Sits * 2.5f); // раньше, чем рука уйдёт назад: там привычная сторона локтя совпала бы с самой рукой
        P.ElbowRight = Lane.RotateVector(FVector(-.94, .33, .1)) * Early;
        P.ElbowLeft = Lane.RotateVector(FVector(-.1, -.54, -.83)) * Early;
    }
    // Место подошвы в подкате: левая — на пятке, правая — на ребре.
    const FVector Toward(FMath::Clamp(double(F.SlideAhead) - 14, 40., SlideHeel.X), SlideHeel.Y, SlideHeel.Z);
    const FVector SlideFoot[] = {Seat + Lane.RotateVector(Toward), Seat + Lane.RotateVector(SlideAnkle + SlideSole().RotateVector(FVector(9, 0, -10.6)))};

    // ---- Ноги
    const FQuat Hung = FRotator(0, LegYaw + G.Of1(&FGait::Hips) * Cycle * Firm, 0).Quaternion() * FRotator(0, 0, P.Tilt).Quaternion();
    auto Socket = [&](int32 S, const FVector& Hips) { return Hips + Hung.RotateVector(FVector(0, S ? 11.3 : -11.3, -1)); };
    const FVector Ball(3.9, 0, 3.9); // сустав пальцев относительно опоры: вокруг него пятка отрывается от земли
    auto Rolled = [&](int32 S, FQuat& Sole)
    {
        const FLeg& L = Legs[S];
        const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector, L.Normal), Even = Slope * FRotator(0, L.Yaw, 0).Quaternion();
        Sole = Slope * FRotator(L.Pitch, L.Yaw, 0).Quaternion();
        FVector At = L.At + FVector(0, 0, L.Settle);
        if (L.Pitch > 0) At.Z += 17 * FMath::Sin(FMath::DegreesToRadians(double(L.Pitch)));     // носок вверх: опора на пятке
        else At += Even.RotateVector(Ball + OverTip(-L.Pitch, Moving)) - Sole.RotateVector(Ball); // пятка вверх: опора на пальцах, на ходу — и на самом носке
        return At;
    };
    // Ступня поворачивается с той скорости, с какой её застали.
    auto Nod = [Dt](FLeg& L, float To, float Rate)
    {
        FObolonEase Tip_;
        Tip_.At = L.Pitch;
        Tip_.Speed = FMath::Clamp(L.Nods, -1500.f, 1500.f);
        L.Pitch = Tip_.Step(To, Dt, Rate);
    };
    // Насколько нога стопы S не достаёт до таза, см: меньше нуля — запас.
    auto Over = [&](int32 S, const FVector& Hips)
    {
        FQuat Sole;
        const FVector At = Rolled(S, Sole), Leg = Socket(S, Hips) - (At + Sole.RotateVector(FVector(-9, 0, 10.6)));
        return float(Leg.Z - FMath::Sqrt(FMath::Max(100., double(LegReach) * LegReach - Leg.X * Leg.X - Leg.Y * Leg.Y)));
    };
    const float Up = FMath::Clamp(float(F.Velocity.Z / 450), -1.f, 1.f);
    for (int32 S = 0; S < 2; ++S)
    {
        FLeg& L = Legs[S];
        const float Out = S ? 1 : -1;
        L.Settle = Damped(L.Settle, 0, Dt, 26);
        const FVector Even = FMath::Lerp(L.ToNormal, L.Normal, double(FMath::Exp(-16 * Dt)));
        L.Normal = Even.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
        if (!F.bGround || (F.bRoll && L.bUp))
        {
            const FVector Joint = Socket(S, P.Hips);
            // Толчок: носок ещё на земле, пока нога не выпрямится.
            if (!L.bUp && Leap > 0 && Aloft < .13f && FVector::Dist(Joint, L.At) < LegReach + 9) { Nod(L, -64, 48); continue; }
            if (!L.bUp || bLeft) { Lift(L); L.ToNormal = FVector::UpVector; L.Flow = L.Speed - F.Velocity; }
            // Подъём, верх, снижение. С места поджимает обе, на бегу одно колено впереди, другая нога позади; к земле тянется носком ведущей ноги.
            const float High = 1 - FMath::Abs(Up), Falls = FMath::Max(0.f, -Up), Ahead = S == Lead ? 1.f : 0.f, Tuck = FMath::Lerp(.3f, 1.f, Leap);
            const float X = FMath::Lerp(S ? -1.f : 7.f, FMath::Lerp(FMath::Lerp(-40.f, -20.f, Falls), FMath::Lerp(36.f, 24.f, Falls), Ahead), Stretch);
            const float Fold = Tuck * FMath::Lerp(4 + 24 * High, FMath::Lerp(FMath::Lerp(24.f, 30.f, High), FMath::Lerp(34.f, 7.f, Falls), Ahead), Stretch) + 5 * Falls;
            // Перед касанием ноги тянутся к земле. Побежит дальше — ведущая впереди, другая уже в шаге. Остановится — обе почти вместе, вынесены вперёд против хода.
            const float RunX = Ahead > 0 ? 26 : -28, StopX = (Ahead > 0 ? 12 : -5) + FMath::Min(24.f, Speed * (Ahead > 0 ? .05f : .02f));
            const float LandX = FMath::Lerp(FMath::Lerp(StopX, RunX, Stretch), StopX, Stays), LandFold = FMath::Lerp(FMath::Lerp(6.f, Ahead > 0 ? 6.f : 27.f, Stretch), 6.f, Stays);
            const float LandPitch = FMath::Lerp(FMath::Lerp(-9.f, Ahead > 0 ? 3.f : -52.f, Stretch), Ahead > 0 ? 2.f : -9.f, Stays);
            // Долгое падение: ноги полусогнуты и чуть ходят, ища опору.
            const float Tread = FMath::Sin(Clock * 4.6f + 2.4f * S);
            const float FarX = FMath::Lerp(X, (Ahead > 0 ? 17.f : -13.f) + 5 * Tread, Long), FarFold = FMath::Lerp(Fold, (Ahead > 0 ? 15.f : 23.f) + 4 * Tread, Long);
            const FVector Rel = Hung.RotateVector(FVector(FMath::Lerp(FarX, LandX, Near), Out * (10 + 3 * (1 - Stretch)), -(Tallest - 3) + FMath::Lerp(FarFold, LandFold, Near))) + FVector(0, 0, FMath::Min(0.f, Tallest - Tall) * .5f);
            FVector Now = L.At + F.Velocity * Dt - P.Hips; // едет вместе с телом, а не остаётся на месте отрыва
            Spring(Now, L.Flow, Rel, Dt, FMath::Lerp(15.f, 21.f, Near));
            L.At = P.Hips + Now;
            if (F.bGround) L.From = L.To = L.At;
            const float FarPitch = FMath::Lerp(FMath::Lerp(-38.f, -10.f, Falls), FMath::Lerp(-58.f, FMath::Lerp(-14.f, 3.f, Falls), Ahead), Stretch);
            Nod(L, FMath::Lerp(FMath::Lerp(FarPitch, -24.f, Long), LandPitch, Near), FMath::Lerp(17.f, 30.f, Near));
            L.Yaw += YawTo(L.Yaw, LegYaw + 5 * Out) * (1 - FMath::Exp(-12 * Dt));
            L.ToNormal = FVector::UpVector;
            continue;
        }

        if (bSlide)
        {
            // Стопы едут вместе с телом: каждая уходит на своё место с той скорости, с какой её застал подкат. Когда он кончится, обычный шаг подхватит их отсюда.
            if (bSlides) { Lift(L); L.Flow = L.Speed - F.Velocity; }
            L.bUp = true;
            L.U = 0;
            FVector Now = L.At + F.Velocity * Dt - Seat;
            Spring(Now, L.Flow, SlideFoot[S] - Seat, Dt, FMath::Lerp(6.f, 25.f, bSlide ? Slips : Sits)); // сначала продолжает своё, потом уходит под тело
            L.At = Seat + Now;
            Nod(L, S ? 0 : 47, FMath::Lerp(11.f, 28.f, Sits));
            L.Yaw += YawTo(L.Yaw, LegYaw + (S ? 20 : -4)) * (1 - FMath::Exp(-FMath::Lerp(5.f, 22.f, Sits) * Dt));
            L.ToNormal = F.SlideUp;
            L.From = L.To = L.At;
            L.ToYaw = L.Yaw;
            L.FromPitch = L.Pitch;
            continue;
        }

        const float U0 = L.bUp ? L.U : 0;
        float Rise = 0; // подъём подушечки над прямой From — To
        if (bDodge)
        {
            // Приставной шаг: ноги стоят по своим сторонам от тела и переступают по очереди, быстро и низко, туда, где тело сейчас окажется.
            constexpr float Swing = .17f;
            L.Span = Swing;
            const FLeg& Other = Legs[1 - S];
            const FQuat Front_ = FRotator(0, F.Yaw, 0).Quaternion();
            const FVector Right = Front_.GetRightVector();
            auto Off = [&](int32 I) { return float(FVector::Dist2D(Legs[I].At, F.Feet + Front_.RotateVector(FVector(I ? -5 : 5, I ? 16 : -16, 0)) + Flat * .05)); };
            if (!L.bUp && (!Other.bUp || Other.U > (Over(S, P.Hips) > 1 ? .4f : .7f)) && Off(S) > 15 && (Other.bUp || Off(S) >= Off(1 - S))) Lift(L);
            if (L.bUp)
            {
                FVector Normal, Place = F.Feet + Front_.RotateVector(FVector(S ? -5 : 5, Out * 16, 0)) + (Flat * ((1 - L.U) * Swing + .08f)).GetClampedToMaxSize(58);
                const float Apart = float((Place - (Other.bUp ? Other.To : Other.At)) | Right) * Out;
                Place += Right * (Out * (FMath::Clamp(Apart, 19.f, 56.f) - Apart)); // не скрещиваются и не разъезжаются
                const FVector Spot = Ground(Place, F, Floor, &Normal);
                L.To = L.U <= 0 ? Spot : FMath::Lerp(Spot, L.To, double(FMath::Exp(-30 * Dt)));
                L.ToNormal = Normal;
                L.ToYaw = F.Yaw + Hip.At * .5f + 8 * Out;
                L.U = FMath::Min(1.f, L.U + Dt / Swing);
                Rise = FMath::Sin(UE_PI * L.U) * FMath::GetMappedRangeValueClamped(FVector2f(10, 70), FVector2f(3, 8), float(FVector::Dist2D(L.From, L.To)));
                L.Pitch = FMath::Lerp(L.FromPitch, -9.f * FMath::Sin(UE_PI * L.U), Smooth(L.U / .3f));
            }
            else L.Pitch = Damped(L.Pitch, -.35f * FMath::Clamp(float((F.Feet - L.At) | Way), 0.f, 40.f), Dt, 24);
        }
        else if (bMoving)
        {
            const float Q = Share(S), Used = Worn(S), Was = L.U, Ran = Speed * Dt / Stride;
            float Stood = 0; // какую часть кадра, в котором оторвалась, нога ещё стояла
            const bool bPushes = L.bBrake && Turned > 0 && Legs[1 - S].bUp; // упёрлась на развороте: отталкивается, пока не вытянется, а не по такту
            if (!L.bUp && ((!bPushes && ((Q >= Duty && Q < Duty + .45f) || Used > 1.12f)) || Over(S, P.Hips) > (G.Part[4] > .5f ? 12 : 4.5f))) // нога вытянулась: не тянет таз вниз, а отрывается
            {
                Lift(L);
                if (Q > Duty && Q < Duty + .1f)
                {
                    L.U = (Q - Duty) / (1 - Duty); // остальную часть она уже в воздухе
                    Stood = FMath::Clamp(1 - (Q - Duty) / FMath::Max(.0001f, Ran), 0.f, 1.f);
                }
            }
            else if (L.bUp && L.U >= 0)
            {
                // Доля переноса доходит до единицы ровно к касанию, даже если шаг начался с середины цикла. Прыжок фазы шага не тратит.
                const float Q0 = bJumped ? Q - Ran : Before[S];
                if (Q < Duty * .8f && (Q0 > Duty || L.U > .6f)) L.bLate = true;
                if (L.bLate) L.U = 1;
                else if (Q > Q0) L.U = 1 - (1 - L.U) * (1 - Q) / FMath::Max(.001f, 1 - Q0);
                else if (Q < Duty) L.U = FMath::Min(1.f, L.U + Dt / .22f); // сбился с такта: встанет по времени
                // Останавливается — ставит ногу вовремя, хотя часы шага уже почти стоят. Фаза прыгнула — стопа не прыгает.
                L.U = FMath::Min(FMath::Clamp(Was + Dt * FMath::Lerp(1 / .9f, 1 / .32f, Halts), L.U, 1.f), Was + Dt / .16f);
                if (L.Pin > 0) L.U = FMath::Min(1.f, Was + Dt * L.Pin);
                if (Dt > 0) L.U = FMath::Min(1.f, Was + Dt * Hurry(L, (L.U - Was) / Dt, Dt));
            }
            if (L.bUp && L.Span <= 0) L.Span = FMath::Clamp((Q < Duty ? .3f : 1 - Q) * Stride / FMath::Max(Speed, 60.f), .1f, .45f);
            if (L.bUp)
            {
                const float Left = Q < Duty ? (1 - L.U) * .3f : FMath::Min(1 - Q, (1 - L.U) * (1 - Duty)); // опередила такт — тело проедет меньше, и стопа встаёт под него, а не дальше, чем достаёт нога
                float Wide = G.Of1(&FGait::Width) + 3 * FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Side - Aside))), Ahead = Left * Stride + Front;
                if (F.Halt < 1000)
                {
                    // Отпустил направление: к касанию тело проедет Done и поедет ещё. Стопа встаёт там, где оно остановится, но не дальше, чем достаёт нога.
                    const float Time = FMath::Min(Left * Stride / FMath::Max(Speed, 30.f), (1 - L.U) * .32f), Part = FMath::Min(1.f, Time * Speed / FMath::Max(1.f, 2 * F.Halt)), Done = F.Halt * (1 - FMath::Square(1 - Part));
                    Ahead = Done + FMath::Min(46.f, F.Halt - Done + (S ? 4 : 12));
                    Wide = FMath::Lerp(Wide, 12.f, Done / FMath::Max(1.f, F.Halt));
                }
                FVector Normal = L.ToNormal;
                const FVector Spot = L.Pin > 0 ? L.To : Ground(F.Feet + Facing.RotateVector(FVector(0, Out * Wide, 0)) + Way * Ahead, F, Floor, &Normal, FMath::Clamp(Ahead * Steep, -70.f, 70.f));
                if (L.Pin > 0) L.Tread.Set(float(Spot.Z));
                else if (L.U < .12f) { L.To = Spot; L.Tread.Set(float(Spot.Z)); }
                else { L.To = FMath::Lerp(Spot, L.To, double(FMath::Exp(-26 * Dt))); L.To.Z = L.Tread.Step(float(Spot.Z), Dt, 30); }
                L.ToNormal = Normal;
                if (L.Pin <= 0) L.ToYaw = LandYaw + (5 - 2 * G.Part[2]) * Out;
                FBlend Kind = G; // разгоняется — вид шага у ноги меняется постепенно, а не посреди отрыва
                for (int32 I = 0; I < 5; ++I) Kind.Part[I] = L.Kind[I] = L.bFresh ? G.Part[I] : Damped(L.Kind[I], G.Part[I], Dt, 8);
                Rise = Kind.Sum([&](const FGait& K) { return Along(K.Rise, L.U, .6f); }) * FMath::Clamp(float(FVector::Dist2D(L.From, L.To)) / 90, .45f, 1.f) * (1 - FMath::Clamp(float(L.From.Z - L.To.Z) / 40, 0.f, .85f)) * (1 - .5f * FMath::Max(0.f, Steep));
                // Наклон идёт по ключам, а разница с тем, как ступня оторвалась, гаснет. С места — медленнее: она ещё стояла ровно, а не толкалась носком.
                const float Tilts = Kind.Sum([&](const FGait& K) { return Along(K.Swing, L.U, .6f); });
                if (L.bFresh)
                {
                    L.Tip.Speed = FMath::Clamp(L.Nods, -900.f, 900.f);
                    L.Tip.At = L.Pitch + L.Tip.Speed * Dt * Stood - Tilts;
                    L.Raw = L.bLoose ? 0 : FMath::Clamp((L.Tip.At - 20) / 30, 0.f, 1.f);
                    L.TipRate = FMath::Lerp(26.f, 12.f, FMath::Min(1.f, FMath::Abs(L.Tip.At) / 40));
                    L.bFresh = false;
                }
                Rise *= 1 - L.Raw * (1 - Smooth(L.U / .42f));
                L.Pitch = FMath::Clamp(Tilts + L.Tip.Step(0, Dt * (1 - Stood), L.TipRate), -135.f, 45.f);
            }
            else L.Pitch = Damped(L.Pitch, G.Sum([&](const FGait& K) { return Along(K.Roll, FMath::Clamp(Used, 0.f, 1.f), 0, .8f); }), Dt, 60);
        }
        else
        {
            const FVector Want = Home(S, F) + Way * (F.Halt < 1000 ? F.Halt : 0.f); // ещё едет — стойка там, где остановится
            const float WantYaw = F.Yaw + (S ? 13 + 6 * Low : -7 - 3 * Low);
            const float Rest = S ? -36 * Low - 18 * Kneel.At : 0; // в приседе правая на носке
            if (!L.bUp)
            {
                const FLeg& Other = Legs[1 - S];
                const float Off = FVector::Dist2D(L.At, Want), Twist = FMath::Abs(YawTo(L.Yaw, WantYaw)), Theirs = FVector::Dist2D(Other.At, Home(1 - S, F));
                // Переступает по одной, первой — та, что дальше от своего места.
                const bool bHolds = Brace > 0 && Over(S, P.Hips) < 2; // гасит удар на месте, пока нога достаёт
                if (!bHolds && !Other.bUp && (Off > 14 || Twist > 32 || (Restless <= 0 && (Off > 5 || Twist > 13))) && (Off + Twist * .3f >= Theirs - 1 || Theirs < 5)) Lift(L);
                L.Pitch = Damped(L.Pitch, Rest, Dt, 14);
            }
            if (L.bUp)
            {
                FVector Normal;
                const FVector Spot = Ground(Want, F, Floor, &Normal);
                const float Far = FVector::Dist2D(L.From, Spot);
                L.To = L.U <= 0 ? Spot : FMath::Lerp(Spot, L.To, double(FMath::Exp(-20 * Dt))); // остановился посреди шага: стопа доводится, а не прыгает
                L.ToNormal = Normal;
                L.ToYaw = WantYaw;
                L.Span = FMath::GetMappedRangeValueClamped(FVector2f(10, 70), FVector2f(.32f, .26f), Far);
                L.U = FMath::Min(1.f, L.U + Dt * Hurry(L, 1 / L.Span, Dt));
                Rise = FMath::Sin(UE_PI * FMath::Pow(L.U, .8f)) * FMath::GetMappedRangeValueClamped(FVector2f(4, 50), FVector2f(3.5f, 9), Far);
                L.Pitch = FMath::Lerp(FMath::Lerp(L.FromPitch, -16.f * FMath::Sin(UE_PI * FMath::Min(1.f, L.U * 1.25f)), Smooth(L.U / .3f)), Rest, Smooth((L.U - .55f) / .45f));
            }
        }
        if (L.bUp)
        {
            const double High = L.To.Z - L.From.Z;
            const float Went = Carried(U0), Part = Went < 1 ? (Carried(L.U) - Went) / (1 - Went) : 1.f, Glide = L.Span * L.U * FMath::Square(1 - L.U);
            FVector Runs(L.Flow.X, L.Flow.Y, 0);
            const FVector Goes = Approach(FVector(L.To.X - L.At.X, L.To.Y - L.At.Y, 0), Runs, Part, Dt);
            L.Yaw += Approach(YawTo(L.Yaw, L.ToYaw), L.Spin, Part, Dt);
            // Вверх по ступеням стопа сначала поднимается, вниз — сначала выносится вперёд.
            L.At = FVector(L.At.X + Goes.X, L.At.Y + Goes.Y, L.From.Z + High * (High > 0 ? Smooth(L.U * 1.7f) : Smooth(L.U * 1.5f - .5f)) + Rise + L.Flow.Z * Glide);
            L.Flow = FVector(Runs.X, Runs.Y, L.Flow.Z);
            if (L.U >= 1)
            {
                L.At = FVector(L.To.X, L.To.Y, L.At.Z);
                L.Yaw = L.ToYaw;
                Touch(L, Floor, F);
                if (!bMoving) Restless = .12f;
            }
        }
        else if (const float Twist = YawTo(L.Yaw, LegYaw + 5 * Out); FMath::Abs(Twist) > 38)
        {
            // Тело ушло дальше, чем пускает голеностоп: стопа доворачивается на подушечке, пятка чуть приподнята.
            L.Yaw += (Twist - FMath::Sign(Twist) * 38) * (1 - FMath::Exp(-24 * Dt));
            L.Pitch = FMath::Min(L.Pitch, -FMath::Min(14.f, (FMath::Abs(Twist) - 38) * .8f));
        }
    }
    Restless -= Dt;

    // ---- Таз опускается, если нога не достаёт до опоры
    float Need = 0;
    if (F.bGround && !bSlide) for (int32 S = 0; S < 2; ++S)
    {
        const float Lack = Over(S, P.Hips), Soft = Lack < -3 ? 0 : Lack > 3 ? Lack : FMath::Square(Lack + 3) / 12; // колено подходит к прямому плавно
        // На ходу оторвавшаяся нога таз не держит: иначе он проседал бы на каждом шаге. Стопа идёт за ногой, а не наоборот.
        const float Bears = Legs[S].bUp ? FMath::Max(Legs[S].bLoose || (bMoving && !bDodge) ? 0.f : 1 - Smooth(Legs[S].U / .3f), Smooth((Legs[S].U - .6f) / .4f)) : 1.f;
        Need = FMath::Max(Need, Soft * Bears);
    }
    Need = FMath::Min(Need, FMath::Lerp(42.f, 13 + 30 * FMath::Abs(Steep), Moving)); // на резкой смене направления отрывается стопа, а не проседает таз
    // Поднимается обратно не рывком: нога, которая держала таз, только что оторвалась.
    P.Hips.Z -= FMath::Max(0.f, Drop.Step(Need, Dt, Need > Drop.At ? 84 : 24));
    // Насколько складывается колено: в беге голень почти касается бедра.
    const double Least = FMath::Lerp(40.f - 2 * G.Part[1] - 6 * G.Part[2], 30.f, Squat);

    for (int32 S = 0; S < 2; ++S)
    {
        const FLeg& L = Legs[S];
        FQuat Sole;
        FVector At = Rolled(S, Sole);
        // Дальше, чем пускает нога, стопы не бывает: у края крыши или на резком развороте.
        const FVector Joint = Socket(S, P.Hips), Heel = Sole.RotateVector(FVector(-9, 0, 10.6));
        FVector Leg = At + Heel - Joint;
        // Стопа не поднимается к самому бедру, даже если земля ушла вниз: иначе колено вывернулось бы за спину.
        if (L.bUp)
        {
            const double Top = -8 - .45 * Leg.Size2D() + 70 * Sits; // в подкате таз у самой земли, и правая ступня под ним
            Leg.Z = .5 * (Leg.Z + Top - FMath::Sqrt(FMath::Square(Leg.Z - Top) + 9));
            At = Joint + Leg - Heel;
        }
        double Far = Leg.Size();
        const bool bGoes = F.bGround && bMoving && !bDodge;
        const float Lands = Smooth((1 - L.U) / .15f), Aloft_ = (!F.bGround || bSlide ? 1 : (L.bLoose ? 1 : Smooth(L.U / .15f)) * Lands) * (1 - F.Melt); // у самой земли поправок нет: стопа встаёт точно
        // К прямому колено подходит плавно, а не упирается с ходу. На ходу — ещё до отрыва: под конец опоры и в начале переноса.
        const float Eases = L.bUp ? FMath::Max(Aloft_, bGoes ? Lands * Moving : 0.f) : !F.bGround ? Smooth(Aloft / .08f) : bGoes ? Smooth((Worn(S) - .5f) / .4f) * Moving : 0.f;
        if (constexpr double Give_ = 5, Near_ = LegReach - Give_; Far > Near_)
        {
            const double Is = FMath::Lerp(FMath::Lerp(FMath::Min(Far, double(LegReach)), Near_ + Give_ * (1 - FMath::Exp((Near_ - Far) / Give_)), double(Eases)), Far, double(F.Melt));
            Leg *= Is / Far;
            Far = Is;
            At = Joint + Leg - Heel;
        }
        if (L.bUp)
        {
            // И не складывается сильнее, чем пускает колено; в землю при этом не уходит. У самой земли этой поправки нет, поэтому колено не щёлкает.
            const double Room = Far - Least, Kept = Far - .5 * (Room - FMath::Sqrt(Room * Room + 40));
            const double Lower = .5 * (8 - Room + FMath::Sqrt(FMath::Square(8 - Room) + 16));
            const FVector Held = Joint + (Leg - FVector(0, 0, FMath::Min(Lower, 12.))).GetSafeNormal() * Kept - Heel;
            const FVector Fits(Held.X, Held.Y, F.bGround ? FMath::Max(Held.Z, FMath::Min(At.Z, FMath::Min(L.From.Z, L.To.Z))) : Held.Z);
            At = FMath::Lerp(At, Fits, bSlide ? (S ? 1. - Sits : 1.) : double(Aloft_));
        }
        P.Foot(S) = At;
        P.FootTurn(S) = Sole.Rotator();
        if (S && Sits > 0)
        {
            P.Foot(S) = FMath::Lerp(At, SlideFoot[1], double(Sits));
            P.FootTurn(S) = FQuat::Slerp(Sole, Lane * SlideSole(), Sits).Rotator();
        }
        // Пальцы остаются на земле, пока пятка поднимается; в переносе расслаблены.
        const float Down = !F.bGround && L.bUp ? .15f : L.bUp ? FMath::Lerp(1.f, .12f, Smooth(L.U / .16f)) : 1.f;
        P.Toe(S) = FMath::Clamp(-L.Pitch - Tiptoe(-L.Pitch) * Moving, 0.f, 60.f) * Legs[S].Grips.Step(Down, Dt, 36) * (1 - Sits);
        if (Dt > 0)
        {
            Legs[S].Speed = (L.At - L.Was) / Dt;
            Legs[S].Nods = (L.Pitch - L.PitchWas) / Dt;
        }
        Legs[S].Was = L.At;
        Legs[S].PitchWas = L.Pitch;
    }

    // ---- Голова: держится ровно и смотрит туда, куда поворачивается тело
    const float Glance = 3.5f * FMath::Sin(Clock * .37f) * FMath::Sin(Clock * .23f) * (1 - Moving);
    P.Head = FRotator(-2 + FMath::Clamp(F.Pitch, -45.f, 45.f) * .35f - Tilted.X * .25f - 6 * Squat * (1 - Upright) - 9 * Duck.At + .3f * Lungs, F.Yaw + Gaze.At + Glance, .15f * P.Body.Roll);
    P.Knees = FMath::Lerp(FMath::Lerp(.12f, .06f, Moving), .28f, Squat);
    P.Elbows = FMath::Lerp(.35f, .2f, Moving);

    // ---- Свободные руки: от плеча и локтя, а не от точки в воздухе. Рука идёт навстречу ноге той же стороны.
    // Руки с пистолетом раскачиваются не с первого кадра: иначе с места в бег кисть взлетает к груди за десятую секунды.
    const float Swings = FMath::Clamp(Gait.At, 0.f, 1.f);
    ArmMove = F.bEasyArms ? Damped(ArmMove, Swings, Dt, Swings > ArmMove ? 5.5f : 11) : Swings;
    const float Loose = 1 - ArmMove;
    P.Grip = FMath::Lerp(.3f, G.Of1(&FGait::Grip), Moving);
    // Живой бег не повторяется: каждая рука от шага к шагу идёт чуть шире, дальше или выше прежнего. На спокойном шаге почти незаметно.
    const FBlend Arms(ArmPace.At, Low, FMath::Clamp(Back.At, 0.f, 1.f) * FMath::Clamp(ArmPace.At / 120, 0.f, 1.f), Aim);
    const float Lively = Moving * (1 - Low) * (.3f * Arms.Part[0] + Arms.Part[1] + 1.1f * Arms.Part[2]);
    float Open_[2], Swing_[2], Bend_[2];
    for (int32 S = 0; S < 2; ++S)
    {
        Open_[S] = Lively * (4.5f * Wander(Strides * .8 + .5 * S, 11 + S) + 2 * Wander(Strides * 2, 21 + S));
        Swing_[S] = Lively * (5 * Wander(Strides * 1.1 + .5 * S, 31 + S) + 3 * Wander(Strides * 2, 41 + S));
        Bend_[S] = Lively * (8 * Wander(Strides * .9 + .5 * S, 51 + S) + 4 * Wander(Strides * 2, 61 + S));
    }
    // Обычный прыжок: руки почти там же, где были, только чуть приподняты и согнуты. Приземление: на миг расходятся и опускаются вслед за тазом.
    if (!F.bGround) Soars = Up;
    const float Hop = FMath::Clamp(Air, 0.f, 1.f), Rested = Hop * (1 - Stretch) * Smooth(Aloft / .16f), Took = -Give * (1 - .55f * Swings);
    const float HopOpen = Rested * (7 - 4 * Soars) + Hop * Stretch * (4 + 3 * (1 - FMath::Abs(Soars))) + .28f * Took;
    const float HopSwing = Rested * (15 + 5 * Soars) + .5f * Took, HopBend = Rested * (25 + 5 * Soars) + Hop * Stretch * 5 + .75f * Took;
    const FQuat Trunk = P.Body.Quaternion(), Hang = FRotator(P.Body.Pitch * .45f, ChestYaw, P.Body.Roll * .5f).Quaternion();
    for (int32 S = 0; S < 2; ++S)
    {
        const float Out = S ? 1 : -1, At = Phase + ArmLag.At + .5f * S - .03f;
        float Shoulder = ArmMove * Arms.Sum([&](const FGait& K) { return Around(K.Arm, At); }) + Loose * (3 + 1.2f * Lungs + 18 * Squat + 2 * Weight.At * Out);
        float Elbow = ArmMove * Arms.Sum([&](const FGait& K) { return Around(K.Elbow, At); }) + Loose * (17 + 1.5f * Lungs + 44 * Squat);
        float Open = ArmMove * Arms.Of1(&FGait::Open) + Loose * (9 + .8f * Lungs + 5 * Squat);
        Shoulder += Swing_[S];
        Elbow += Bend_[S];
        Open += Open_[S];
        // Долгое падение: руки в стороны для равновесия.
        Shoulder = FMath::Lerp(Shoulder + HopSwing, (S == Lead ? -14.f : 24.f) + 9 * FMath::Sin(Clock * 5 + 2 * S), Long);
        Elbow = FMath::Lerp(Elbow + HopBend, 48.f, Long);
        Open = FMath::Lerp(Open + HopOpen, 40.f + 5 * FMath::Sin(Clock * 6 + 3 * S), Long);
        const float A = FMath::DegreesToRadians(Shoulder), B = FMath::DegreesToRadians(Shoulder + Elbow), C = FMath::DegreesToRadians(Open);
        const float In = FMath::DegreesToRadians(FMath::Clamp(Elbow - 30, 0.f, 60.f) * .3f + FMath::Clamp(Shoulder, 0.f, 40.f) * .25f); // согнутая рука идёт к середине груди
        const FVector Upper(FMath::Sin(A) * FMath::Cos(C), Out * FMath::Sin(C), -FMath::Cos(A) * FMath::Cos(C));
        const FVector Fore = FVector(FMath::Sin(B) * FMath::Cos(In), Out * (FMath::Sin(C) * .55f - FMath::Sin(In)), -FMath::Cos(B)).GetSafeNormal();
        const FVector Thumb(FMath::Cos(B), -Out * .28f, FMath::Sin(B)); // висит — большой палец вперёд, согнута — вверх
        const FVector Joint = P.Hips + Trunk.RotateVector(FVector(-P.Curl * .35f, Out * 18.7f, 44));
        P.Hand(S) = Joint + Hang.RotateVector(Upper * 30.2 + Fore * 35.6);
        P.HandTurn(S) = (Hang * FRotationMatrix::MakeFromXZ(Fore, Thumb).ToQuat()).Rotator();
        if (Sits > 0)
        {
            // Правая ладонь скользит у земли позади, левая — над коленом, для равновесия.
            const FVector Spot = Seat + Lane.RotateVector(S ? FVector(-33 + 3 * Rattle(75, 4), 40 + 4 * Rattle(76, 5), 11 + 3 * Rattle(77, 9)) : FVector(18 + 12 * (1 - Rush) + 5 * Rattle(78, 4), -45 + 5 * Rattle(79, 4), 52 + 9 * Rush + 6 * Rattle(80, 5)));
            const FQuat Palm = Lane * (S ? FRotationMatrix::MakeFromXZ(FVector(-.5, .8, -.2), FVector(.8, .5, 0)) : FRotationMatrix::MakeFromXZ(FVector(.93, .12, .1), FVector(-.05, .55, .83))).ToQuat();
            P.Hand(S) = FMath::Lerp(P.Hand(S), Spot, double(Sits));
            // Кисти поворачиваются почти на пол-оборота: сторона выбирается в начале и до конца подката не меняется.
            const FQuat Runs = P.HandTurn(S).Quaternion();
            FQuat By = Palm * Runs.Inverse();
            if ((bPalms ? By | PalmBy[S] : By.W) < 0) By = By * -1.;
            PalmBy[S] = By;
            P.HandTurn(S) = (FQuat::SlerpFullPath(FQuat::Identity, By, Sits) * Runs).Rotator();
        }
    }
    bPalms = Sits > 0;
    P.Grip = FMath::Lerp(P.Grip, .16f, Sits);
    // Наклон вперёд от самого шага уже есть в клипах: сюда идёт только разгон, торможение и вираж.
    Carriage = {Phase + ArmLag.At, Clock, Arms.Part[0] / FMath::Max(.01f, 1 - Low), Arms.Part[1] / FMath::Max(.01f, 1 - Low), Arms.Part[2] / FMath::Max(.01f, 1 - Low), Arms.Part[3] / FMath::Max(.01f, 1 - Low),
        Swings, Low, Hop, Smooth(Shuffle * 1.6f), Long,
        FRotator(-Pushed.X * .8f + .4f * Give, F.Yaw + Chest.At, Pushed.Y * .8f).Quaternion(), Sits, Strides, {Open_[0], Open_[1]}, {Swing_[0], Swing_[1]}, {Bend_[0], Bend_[1]}, HopOpen, HopSwing, HopBend};
    Carriage.Chest = -G.Of1(&FGait::Chest) * Cycle * Firm * (1 - .75f * Aim);
    // Оружие в руках тяжёлое: от толчков таза отстаёт и ходит вслед за грудью.
    SwayZ = Damped(SwayZ, Bob + .5f * Give, Dt, 13);
    Sway = FVector(.5f * FMath::Abs(Cycle) * Firm, -1.1f * Cycle * Firm, (SwayZ - Bob - .5f * Give) * .55f + .25f * Lungs * Loose);
    return P;
}
