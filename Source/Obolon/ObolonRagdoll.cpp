#include "ObolonRagdoll.h"

// ---------------------------------------------------------------- Связи и столкновения

void FObolonRagdoll::Relax(int32 Passes)
{
    for (int32 Pass = 0; Pass < Passes; ++Pass)
    {
        Limit();
        for (const FGap& G : Gaps)
        {
            const FVector Line = Nodes[G.B].At - Nodes[G.A].At;
            const double D = Line.Size();
            if (D < G.Least && D > .1) Push(G.B, Line * ((G.Least - D) / D), G.A, G.A);
        }
        for (const FRod& R : Rods)
        {
            const FVector Line = Nodes[R.B].At - Nodes[R.A].At;
            const double D = Line.Size();
            if (D > .1) Push(R.B, Line * ((R.Length - D) / D * R.Stiff), R.A, R.A);
        }
    }
}

void FObolonRagdoll::Reset(FSweep Sweep, const FVector& Safe)
{
    Relax(60); // поза скачки может выходить за пределы сгибов: поправляем до начала, чтобы тело не дёрнулось
    // Рука или морда могла уже зайти за стену: возвращаем по лучу от точки, где стены точно нет.
    for (FNode& N : Nodes)
    {
        FVector Hit, Normal;
        if (Sweep(Safe, N.At, N.Size, Hit, Normal)) N.At = Hit;
        N.Was = N.At;
    }
    Time = Still = Blow = Carry = 0;
}

int32 FObolonRagdoll::Node(const FVector& At, float Size, float Light)
{
    FNode N;
    N.At = N.Was = At;
    N.Speed = FVector::ZeroVector;
    N.Size = Size;
    N.Light = Light;
    return Nodes.Add(N);
}

void FObolonRagdoll::Launch(const FVector& Velocity, const FVector& Spin, const FVector& Centre)
{
    for (FNode& N : Nodes) N.Speed = Velocity + FVector::CrossProduct(Spin, N.At - Centre);
}

float FObolonRagdoll::GetStretch() const
{
    double Worst = 0;
    for (const FRod& R : Rods) if (R.Stiff >= 1) Worst = FMath::Max(Worst, FMath::Abs((Nodes[R.A].At - Nodes[R.B].At).Size() / R.Length - 1));
    return float(Worst);
}

void FObolonRagdoll::Push(int32 A, const FVector& Way, int32 B, int32 C)
{
    const double Wa = Nodes[A].Light, Wb = Nodes[B].Light, Wc = Nodes[C].Light, Sum = Wa + (Wb + Wc) / 2;
    Nodes[A].At += Way * (Wa / Sum);
    Nodes[B].At -= Way * (Wb / Sum);
    Nodes[C].At -= Way * (Wc / Sum);
}

void FObolonRagdoll::Hinge(int32 Top, int32 Mid, int32 End, const FVector& Out, float Stiff)
{
    const FVector Line = Nodes[End].At - Nodes[Top].At, From = Nodes[Mid].At - Nodes[Top].At;
    const double T = FMath::Clamp((From | Line) / FMath::Max(1., Line | Line), 0., 1.), Off = (From - Line * T) | Out;
    if (Off < 1) Push(Mid, Out * ((1 - Off) * Stiff), Top, End);
}

void FObolonRagdoll::Swing(int32 Top, int32 End, const FVector& Axis, double Low, double High, double Length, int32 Anchor)
{
    const double Now = (Nodes[End].At - Nodes[Top].At) | Axis, Want = FMath::Clamp(Now, Low * Length, High * Length);
    if (Now != Want) Push(End, Axis * ((Want - Now) * .4), Top, Anchor);
}

void FObolonRagdoll::Step(float Dt, FSweep Sweep)
{
    if (!Nodes.Num()) return;
    constexpr double H = 1. / 120;
    Carry = FMath::Min(Carry + Dt, .1f);
    for (; Carry >= H; Carry -= float(H))
    {
        Time += float(H);
        FVector Mean = FVector::ZeroVector;
        for (const FNode& N : Nodes) Mean += N.Speed;
        Mean = Mean / Nodes.Num();
        int32 Lying = 0;
        for (const FNode& N : Nodes) Lying += N.bTouch;
        // Мышцы и суставы гасят болтанку, а когда тело уже легло — и остатки движения.
        const double Calm = Lying * 5 > Nodes.Num() ? FMath::Clamp((Time - CalmAt) * 5, 0., 9.) : 0.;
        for (FNode& N : Nodes)
        {
            N.Speed += (Mean - N.Speed) * ((1.1 + Calm) * H) - N.Speed * (Calm * .7 * H);
            N.Speed.Z -= 980 * H;
        }
        Drive(H);
        double Energy = 0;
        for (FNode& N : Nodes)
        {
            Energy += (N.Speed | N.Speed) / N.Light;
            N.Was = N.At;
            N.At += N.Speed * H;
        }
        Relax(10);
        // Чужое тело мягко выталкивает. Сначала всадник ещё сидит на лошади, поэтому шары вырастают постепенно.
        const double Grown = FMath::SmoothStep(.1f, .55f, Time);
        for (const FBall& B : Others) for (FNode& N : Nodes)
        {
            const FVector Off = N.At - B.At;
            const double D = Off.Size(), Least = (B.Size + N.Size) * Grown;
            if (D < Least && D > .1) N.At += Off * (FMath::Min(Least - D, 3.) / D);
        }
        double Mass = 0;
        for (const FNode& N : Nodes) Mass += 1 / N.Light;
        const double Share = Recoil / Mass;
        double Sum = 0;
        FVector Kick = FVector::ZeroVector; // отдача от стены достаётся всему телу, а не только тому, что её коснулось
        for (FNode& N : Nodes)
        {
            const FVector Before = N.Speed;
            const FVector Want = N.At;
            FVector Hit, Normal, Extra = FVector::ZeroVector;
            bool bHit = Sweep(N.Was, Want, N.Size, Hit, Normal);
            N.bTouch = bHit && Normal.Z > .6;
            if (bHit)
            {
                // Остаток пути — вдоль преграды, с трением; там может быть вторая, например стена у земли.
                const double Into = -(Before | Normal);
                if (Into > 90) { Extra = Normal * (Into * (Normal.Z > .6 ? GroundBounce : Bounce)); if (Normal.Z < .6) Kick += Extra * (Share / N.Light); Blow = FMath::Max(Blow, float(Into / FMath::Max(.5f, N.Light))); }
                FVector Left = Want - Hit;
                const double Press = FMath::Max(0., -(Left | Normal));
                Left = Left + Normal * Press;
                const double Slip = Left.Size();
                Left = Slip > .001 ? Left * (FMath::Max(0., Slip - Friction * Press) / Slip) : FVector::ZeroVector; // сухое трение: чем сильнее прижат, тем труднее скользит
                N.At = Hit;
                FVector Hit2, Normal2;
                if (Left.Size() > .01) N.At = Sweep(Hit, Hit + Left, N.Size, Hit2, Normal2) ? Hit2 : Hit + Left;
            }
            N.Speed = (N.At - N.Was) / H + Extra;
            const double V = N.Speed.Size();
            if (V > 2600) N.Speed = N.Speed * (2600 / V);
            Sum += (N.At - N.Was).Size() / H;
        }
        // Связи и пределы сгибов только перераспределяют движение: лишнюю энергию, которую дал бы расчёт, убираем.
        double After = 0;
        for (FNode& N : Nodes) { N.Speed += Kick; After += (N.Speed | N.Speed) / N.Light; }
        if (After > Energy) for (FNode& N : Nodes) N.Speed = N.Speed * FMath::Sqrt(Energy / After);
        Still = Sum < 22 * Nodes.Num() ? Still + float(H) : 0;
    }
}

// ---------------------------------------------------------------- Общее

// Поворот, переводящий исходные направление и сгиб в новые.
static FQuat TurnTo(const FVector& FromDir, const FVector& FromBend, const FVector& ToDir, const FVector& ToBend)
{
    return FRotationMatrix::MakeFromXZ(ToDir, ToBend).ToQuat() * FRotationMatrix::MakeFromXZ(FromDir, FromBend).ToQuat().Inverse();
}

// Куда выступает сустав Mid; у прямой руки или ноги направление почти не видно, тогда решает Usual.
static FVector BendOf(const FVector& Top, const FVector& Mid, const FVector& End, const FVector& Usual)
{
    const FVector Line = (End - Top).GetSafeNormal(), Off = Mid - Top;
    const FVector Bend = Off - Line * (Off | Line) + Usual * 2;
    return (Bend - Line * (Bend | Line)).GetSafeNormal(UE_SMALL_NUMBER, Usual);
}

// ---------------------------------------------------------------- Всадник

void FObolonRiderBody::Start(const FObolonRiderRig& Rig, const FVector& Origin, const FVector& Velocity, const FVector& Spin, const FVector& Safe, FSweep Sweep)
{
    using R = FObolonRiderRig;
    Stop();
    auto Put = [&](int32 Bone, float Size, float Light) { return Node(Origin + Rig.At[Bone], Size, Light); };
    auto Far = [&](int32 A, int32 B) { return (Rig.Rest[A] - Rig.Rest[B]).Size(); };
    Put(R::Thigh, 11, .5f);
    Put(R::Thigh + R::Side, 11, .5f);
    Put(R::Spine2, 12, .5f);
    Put(R::UpperArm, 9, .6f);
    Put(R::UpperArm + R::Side, 9, .6f);
    const FVector Crown = Rig.Rest[R::Head] + FVector(0, 0, 9);
    Node(Origin + Rig.At[R::Head] + Rig.Turn[R::Head].RotateVector(FVector(0, 0, 9)), 11, .9f);
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * R::Side;
        Put(R::LowerArm + K, 5.5f, 1.4f);
        Put(R::Hand + K, 5.5f, 1.8f);
        Put(R::Calf + K, 7, 1);
        Put(R::Foot + K, 6.5f, 1.3f);
        Node(Origin + Rig.At[R::Foot + K] + Rig.Turn[R::Foot + K].RotateVector(Rig.RestToe[S] - Rig.Rest[R::Foot + K]), 4, 2);
    }
    // Корпус: таз и плечи жёсткие, поясница гнётся.
    Rod(HipL, HipR, Far(R::Thigh, R::Thigh + R::Side));
    Rod(ShoulderL, ShoulderR, Far(R::UpperArm, R::UpperArm + R::Side));
    for (int32 S = 0; S < 2; ++S)
    {
        const double Hip = Far(R::Thigh + S * R::Side, R::Spine2), Arm_ = Far(R::UpperArm + S * R::Side, R::Spine2), Long = Far(R::Thigh + S * R::Side, R::UpperArm + S * R::Side), Cross = Far(R::Thigh + S * R::Side, R::UpperArm + (1 - S) * R::Side);
        Rod(HipL + S, Belly, Hip);
        Rod(ShoulderL + S, Belly, Arm_);
        Rod(HipL + S, ShoulderL + S, Long, .08f);
        Gap(HipL + S, ShoulderL + S, Long * .8);
        Gap(HipL + S, ShoulderR - S, Cross * .8);
        const double Nape = (Crown - Rig.Rest[R::UpperArm + S * R::Side]).Size();
        Rod(Head, ShoulderL + S, Nape, .5f);
    }
    Gap(Head, Belly, (Crown - Rig.Rest[R::Spine2]).Size() * .86);
    Thigh = Far(R::Thigh, R::Calf); Shin = Far(R::Calf, R::Foot); Upper = Far(R::UpperArm, R::LowerArm); Lower = Far(R::LowerArm, R::Hand);
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * Side;
        Rod(ShoulderL + S, ElbowL + K, Upper);
        Rod(ElbowL + K, WristL + K, Lower);
        Rod(HipL + S, KneeL + K, Thigh);
        Rod(KneeL + K, AnkleL + K, Shin);
        const FVector Toe = Rig.RestToe[S];
        Rod(AnkleL + K, ToeL + K, (Toe - Rig.Rest[R::Foot + S * R::Side]).Size());
        Rod(KneeL + K, ToeL + K, (Toe - Rig.Rest[R::Calf + S * R::Side]).Size() * 1.03, .25f);
        Gap(ShoulderL + S, WristL + K, (Upper + Lower) * .45);
        Gap(HipL + S, AnkleL + K, (Thigh + Shin) * .45);
        for (int32 Which : {ShoulderL, ShoulderR}) Gap(Which, AnkleL + K, (Thigh + Shin) * .55); // ступня не долетает до лопаток, даже если тело сложило назад
        Gap(ElbowL + K, Belly, 21);
        Gap(WristL + K, Belly, 19);
        Gap(WristL + K, HipL + S, 15);
        Gap(WristL + K, Head, 17);
    }
    Gap(KneeL, KneeR, 15);
    Gap(AnkleL, AnkleR, 14);
    Gap(WristL, WristR, 12);
    Reset(Sweep, Safe);
    Launch(Velocity, Spin, Nodes[Belly].At);
    Bounce = .62f;
    GroundBounce = .16f;
    Friction = .6f;
    Recoil = 1.3f;
}

void FObolonRiderBody::Limit()
{
    const FVector Rp = Right(false), Up_ = Up(false), Fp = FVector::CrossProduct(Rp, Up_).GetSafeNormal(), Rc = Right(true), Uc = Up(true), Fc = FVector::CrossProduct(Rc, Uc).GetSafeNormal();
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * Side;
        const double Out = S ? 1 : -1;
        Hinge(HipL + S, KneeL + K, AnkleL + K, Fp);
        Hinge(ShoulderL + S, ElbowL + K, WristL + K, (Rc * (.6 * Out) - Fc * .6 - Uc * .4).GetSafeNormal(), .25f);
        Swing(HipL + S, KneeL + K, Fp, -.3, 1, Thigh, HipR - S);
        Swing(HipL + S, KneeL + K, Up_, -1, .55, Thigh, HipR - S);
        Swing(HipL + S, KneeL + K, Rp * Out, -.25, .65, Thigh, HipR - S);
        Swing(ShoulderL + S, ElbowL + K, Fc, -.65, 1, Upper, ShoulderR - S);
        Swing(ShoulderL + S, ElbowL + K, Rc * Out, -.45, 1, Upper, ShoulderR - S);
    }
    // Голова не запрокидывается дальше плеч и не ложится на грудь.
    const FVector Neck = (Nodes[ShoulderL].At + Nodes[ShoulderR].At) / 2;
    const double Nod = (Nodes[Head].At - Neck) | Fc, Want = FMath::Clamp(Nod, -9., 15.);
    if (Nod != Want) Push(Head, Fc * ((Want - Nod) * .5), ShoulderL, ShoulderR);
}

float FObolonRiderBody::GetYaw() const
{
    const FVector Spine = (Nodes[ShoulderL].At + Nodes[ShoulderR].At) / 2 - GetPelvis(), To = IsProne() ? Spine : -Spine;
    return float(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
}

void FObolonRiderBody::Apply(FObolonRiderRig& Rig, const FVector& Origin) const
{
    using R = FObolonRiderRig;
    const FQuat Back = Rig.GetRestBody().Inverse();
    const FQuat Pelvis = FRotationMatrix::MakeFromXZ(Front(false), Up(false)).ToQuat() * Back, Chest = FRotationMatrix::MakeFromXZ(Front(true), Up(true)).ToQuat() * Back;
    Rig.Turn[R::Pelvis] = Pelvis;
    Rig.Turn[R::Spine1] = FQuat::Slerp(Pelvis, Chest, .3f);
    Rig.Turn[R::Spine2] = FQuat::Slerp(Pelvis, Chest, .7f);
    Rig.Turn[R::Spine3] = Chest;
    Rig.At[R::Pelvis] = Rig.PelvisAt = GetPelvis() - Origin + Pelvis.RotateVector(Rig.Rest[R::Pelvis] - (Rig.Rest[R::Thigh] + Rig.Rest[R::Thigh + R::Side]) / 2);
    for (int32 I = R::Spine1; I <= R::Neck; ++I) Rig.Child(I, I - 1);
    const FVector Crown = (Nodes[Head].At - Origin - Rig.At[R::Neck]).GetSafeNormal(UE_SMALL_NUMBER, Up(true)), Face = Front(true);
    Rig.Turn[R::Head] = FRotationMatrix::MakeFromXZ(FVector::CrossProduct(FVector::CrossProduct(Crown, Face), Crown), Crown).ToQuat() * Back;
    Rig.Turn[R::Neck] = FQuat::Slerp(Chest, Rig.Turn[R::Head], .5f);
    Rig.Child(R::Head, R::Neck);
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * Side, B = S * R::Side;
        const double Out = S ? 1 : -1;
        auto Place = [&](int32 N) { return Nodes[N].At - Origin; };
        auto RestBend = [&](int32 Top, int32 Mid, int32 End, const FVector& Usual) { return BendOf(Rig.Rest[Top], Rig.Rest[Mid], Rig.Rest[End], Usual); };
        Rig.Turn[R::Clavicle + B] = Chest;
        Rig.Child(R::Clavicle + B, R::Spine3);
        Rig.Child(R::UpperArm + B, R::Clavicle + B);
        // Рука. Направление локтя в исходной позе и сейчас.
        const FQuat Q0 = Rig.GetRestBody();
        const FVector Elbow0 = (Q0.GetRightVector() * (.6 * Out) - Q0.GetForwardVector() * .6 - Q0.GetUpVector() * .4).GetSafeNormal(), Elbow1 = Chest.RotateVector(Elbow0);
        const FVector A0 = RestBend(R::UpperArm + B, R::LowerArm + B, R::Hand + B, Elbow0), A1 = BendOf(Place(ShoulderL + S), Place(ElbowL + K), Place(WristL + K), Elbow1);
        const FVector Arm0 = Rig.Rest[R::LowerArm + B] - Rig.Rest[R::UpperArm + B], Fore0 = Rig.Rest[R::Hand + B] - Rig.Rest[R::LowerArm + B], Fore1 = Place(WristL + K) - Place(ElbowL + K);
        Rig.Turn[R::UpperArm + B] = TurnTo(Arm0, A0, Place(ElbowL + K) - Place(ShoulderL + S), A1);
        const FQuat Fore = TurnTo(Fore0, A0, Fore1, A1);
        const FVector Axis = Fore1.GetSafeNormal();
        Rig.Turn[R::LowerArm + B] = FQuat(Axis, Out * .75) * Fore; // ладонь развёрнута к телу, как у расслабленной руки
        Rig.Turn[R::Hand + B] = FQuat(Axis, Out * 1.35) * Fore;
        Rig.Child(R::LowerArm + B, R::UpperArm + B);
        Rig.Child(R::Hand + B, R::LowerArm + B);
        Rig.Grasp(S, .3f);
        // Нога.
        const FVector Fwd = Q0.GetForwardVector();
        const FVector L0 = RestBend(R::Thigh + B, R::Calf + B, R::Foot + B, Fwd), L1 = BendOf(Place(HipL + S), Place(KneeL + K), Place(AnkleL + K), Pelvis.RotateVector(Fwd));
        const FVector Shin1 = Place(AnkleL + K) - Place(KneeL + K);
        Rig.Child(R::Thigh + B, R::Pelvis);
        Rig.Turn[R::Thigh + B] = TurnTo(Rig.Rest[R::Calf + B] - Rig.Rest[R::Thigh + B], L0, Place(KneeL + K) - Place(HipL + S), L1);
        Rig.Turn[R::Calf + B] = TurnTo(Rig.Rest[R::Foot + B] - Rig.Rest[R::Calf + B], L0, Shin1, L1);
        Rig.Child(R::Calf + B, R::Thigh + B);
        Rig.Child(R::Foot + B, R::Calf + B);
        Rig.Turn[R::Foot + B] = TurnTo(Rig.RestToe[S] - Rig.Rest[R::Foot + B], Rig.Rest[R::Calf + B] - Rig.Rest[R::Foot + B], Place(ToeL + K) - Place(AnkleL + K), -Shin1);
        Rig.Turn[R::Toes + S] = Rig.Turn[R::Foot + B];
        Rig.Turn[R::LidTop + 2 * S] = Rig.Turn[R::LidBottom + 2 * S] = Rig.Turn[R::Head];
    }
}

// ---------------------------------------------------------------- Лошадь

namespace ObolonHorseBones
{
    /** Кость и узлы, вдоль которых она лежит. Меньше нуля — вместе с корпусом. */
    struct FBone { const TCHAR* Name; int32 From, To; };
    using B = FObolonHorseBody;
    static const FBone List[] = {
        {TEXT("Pelvis"), -1, -1}, {TEXT("Lumbar"), -1, -1}, {TEXT("Spine"), -1, -1}, {TEXT("Chest"), -1, -1},
        {TEXT("Neck_01"), -2, B::NeckMid}, {TEXT("Neck_02"), B::NeckMid, B::Poll}, {TEXT("Neck_03"), B::NeckMid, B::Poll}, {TEXT("Head"), B::Poll, B::Nose},
        {TEXT("Scapula_Front_L"), -1, -1}, {TEXT("Humerus_Front_L"), -3, B::ElbowL}, {TEXT("Radius_Front_L"), B::ElbowL, B::KneeL}, {TEXT("Cannon_Front_L"), B::KneeL, B::FetlockL}, {TEXT("Pastern_Front_L"), B::FetlockL, B::HoofL}, {TEXT("Hoof_Front_L"), B::FetlockL, B::HoofL},
        {TEXT("Femur_Back_L"), B::HipL, B::StifleL}, {TEXT("Tibia_Back_L"), B::StifleL, B::HockL}, {TEXT("Cannon_Back_L"), B::HockL, B::HeelL}, {TEXT("Pastern_Back_L"), B::HeelL, B::ToeL}, {TEXT("Hoof_Back_L"), B::HeelL, B::ToeL},
        {TEXT("Scapula_Front_R"), -1, -1}, {TEXT("Humerus_Front_R"), -4, B::ElbowR}, {TEXT("Radius_Front_R"), B::ElbowR, B::KneeR}, {TEXT("Cannon_Front_R"), B::KneeR, B::FetlockR}, {TEXT("Pastern_Front_R"), B::FetlockR, B::HoofR}, {TEXT("Hoof_Front_R"), B::FetlockR, B::HoofR},
        {TEXT("Femur_Back_R"), B::HipR, B::StifleR}, {TEXT("Tibia_Back_R"), B::StifleR, B::HockR}, {TEXT("Cannon_Back_R"), B::HockR, B::HeelR}, {TEXT("Pastern_Back_R"), B::HeelR, B::ToeR}, {TEXT("Hoof_Back_R"), B::HeelR, B::ToeR}};
    /** Кость, за которой узел едет в начале, и его размер. Плечо и живот — точки внутри корпуса. */
    struct FPoint { const TCHAR* Bone; float Size, Light; };
    static const FPoint Points[] = {
        {TEXT("Femur_Back_L"), 19, .25f}, {TEXT("Femur_Back_R"), 19, .25f}, {TEXT("Chest"), 21, .25f}, {TEXT("Chest"), 21, .25f}, {TEXT("Spine"), 28, .25f},
        {TEXT("Neck_02"), 14, .6f}, {TEXT("Head"), 13, .7f}, {TEXT("Head"), 9, 1},
        {TEXT("Radius_Front_L"), 10, .7f}, {TEXT("Cannon_Front_L"), 7, 1.2f}, {TEXT("Pastern_Front_L"), 6, 1.6f}, {TEXT("Hoof_Front_L"), 5, 1.8f},
        {TEXT("Tibia_Back_L"), 12, .6f}, {TEXT("Cannon_Back_L"), 8, 1.1f}, {TEXT("Pastern_Back_L"), 6, 1.6f}, {TEXT("Hoof_Back_L"), 5, 1.8f},
        {TEXT("Radius_Front_R"), 10, .7f}, {TEXT("Cannon_Front_R"), 7, 1.2f}, {TEXT("Pastern_Front_R"), 6, 1.6f}, {TEXT("Hoof_Front_R"), 5, 1.8f},
        {TEXT("Tibia_Back_R"), 12, .6f}, {TEXT("Cannon_Back_R"), 8, 1.1f}, {TEXT("Pastern_Back_R"), 6, 1.6f}, {TEXT("Hoof_Back_R"), 5, 1.8f}};
}

const TArray<FName>& FObolonHorseBody::Bones()
{
    static const TArray<FName> Names = [] { TArray<FName> Out; for (const auto& B : ObolonHorseBones::List) Out.Add(FName(B.Name)); return Out; }();
    return Names;
}

bool FObolonHorseBody::Init(TFunctionRef<bool(FName, FVector&)> Find)
{
    bReady = false;
    for (int32 I = 0; I < NumNodes; ++I) if (!Find(FName(ObolonHorseBones::Points[I].Bone), Root[I])) return false;
    for (int32 I = 0; I < NumNodes; ++I) Rest[I] = Root[I];
    FVector Chest = Rest[ShoulderL], Shoulders;
    if (!Find(FName(TEXT("Pelvis")), RestPelvis) || !Find(FName(TEXT("Neck_01")), RestNeck)) return false;
    if (!Find(FName(TEXT("Humerus_Front_L")), RestShoulder[0]) || !Find(FName(TEXT("Humerus_Front_R")), RestShoulder[1])) return false;
    // Вперёд, вправо и вверх — по самой модели, а не по осям.
    const FVector Fwd = FVector(Chest.X - RestPelvis.X, Chest.Y - RestPelvis.Y, 0).GetSafeNormal(), R = (Rest[HipR] - Rest[HipL]).GetSafeNormal(), U = FVector::UpVector;
    Shoulders = Chest + Fwd * 13 - U * 24;
    Rest[ShoulderL] = Shoulders - R * 15;
    Rest[ShoulderR] = Shoulders + R * 15;
    Rest[Belly] = (RestPelvis + Chest) / 2 - U * 22;
    Rest[Nose] = Rest[Poll] + Fwd * 40 - U * 36;
    for (int32 S : {0, 1}) for (int32 I : {HoofL, ToeL}) Rest[I + S * Side] += Fwd * 6.7 - U * 3; // носок копыта
    return bReady = true;
}

void FObolonHorseBody::Start(TFunctionRef<FTransform(FName)> Now, const FVector& Velocity, const FVector& Spin, const FVector& Safe, FSweep Sweep)
{
    Stop();
    for (int32 I = 0; I < NumNodes; ++I)
    {
        const auto& P = ObolonHorseBones::Points[I];
        const FTransform T = Now(FName(P.Bone));
        Node(T.GetLocation() + T.GetRotation().RotateVector(Rest[I] - Root[I]), P.Size, P.Light); // точка, жёстко связанная с костью
    }
    auto Join = [&](int32 A, int32 B, float Stiff = 1) { Rod(A, B, (Rest[A] - Rest[B]).Size(), Stiff); };
    auto Keep = [&](int32 A, int32 B, double Share) { Gap(A, B, (Rest[A] - Rest[B]).Size() * Share); };
    for (int32 A = HipL; A <= Belly; ++A) for (int32 B = A + 1; B <= Belly; ++B) Join(A, B);
    Join(NeckMid, Poll);
    Join(Poll, Nose);
    for (int32 S : {ShoulderL, ShoulderR}) { Join(NeckMid, S, .35f); Keep(NeckMid, S, .82); Keep(Poll, S, .7); }
    Join(NeckMid, Belly, .06f);
    Join(Nose, NeckMid, .05f);
    Keep(Nose, NeckMid, .75);
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * Side;
        for (int32 T : {ShoulderL, ShoulderR, Belly}) { Join(ElbowL + K, T, .4f); Join(StifleL + K, T == Belly ? T : T - ShoulderL + HipL, T == Belly ? .15f : .35f); }
        Join(HipL + S, StifleL + K);
        Join(ElbowL + K, KneeL + K);
        Join(KneeL + K, FetlockL + K);
        Join(FetlockL + K, HoofL + K);
        Join(KneeL + K, HoofL + K, .12f);
        Join(StifleL + K, HockL + K);
        Join(HockL + K, HeelL + K);
        Join(HeelL + K, ToeL + K);
        Join(HockL + K, ToeL + K, .12f);
        Keep(ElbowL + K, FetlockL + K, .62);
        Keep(StifleL + K, HeelL + K, .68);
        Keep(HipL + S, HockL + K, .6);
        Gap(KneeL + K, Belly, 40);
        Gap(FetlockL + K, Belly, 36);
        Gap(HockL + K, Belly, 44);
    }
    for (int32 I : {KneeL, FetlockL, HoofL, HockL, HeelL, ToeL}) Gap(I, I + Side, 15);
    Reset(Sweep, Safe);
    Launch(Velocity, Spin, Nodes[Belly].At);
    ToRight = (Spin | GetForward()) < 0 ? 1.f : -1.f;
    bLaid = false;
    CalmAt = 1.9f;
    Bounce = .5f;
    GroundBounce = .08f;
    Friction = .45f;
}

void FObolonHorseBody::Drive(double H)
{
    // Лошадь тяжёлая и на подогнутых ногах не сидит: заваливается на тот бок, куда начала падать.
    const FVector R = Right();
    if (!bLaid && FMath::Abs(R.Z) > .75) { bLaid = true; CalmAt = GetTime() + .15f; }
    if (bLaid || GetTime() < .12f || GetTime() > 2.3f) return;
    const FVector Way = FVector(R.X, R.Y, 0).GetSafeNormal() * (ToRight * 700 * H);
    for (int32 I = HipL; I <= ShoulderR; ++I) Nodes[I].Speed += Way;
    for (int32 I : {HoofL, FetlockL, ToeL, HeelL}) { Nodes[I].Speed -= Way * .8; Nodes[I + Side].Speed -= Way * .8; }
}

void FObolonHorseBody::Limit()
{
    const FVector F = GetForward(), R = Right(), U = FVector::CrossProduct(F, R);
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * Side;
        const double Out = S ? 1 : -1;
        Hinge(ElbowL + K, KneeL + K, FetlockL + K, F);         // запястье складывается только назад
        Hinge(StifleL + K, HockL + K, HeelL + K, -F);          // скакательный — назад
        const double Fore = (Rest[KneeL] - Rest[ElbowL]).Size(), Hind = (Rest[HockL] - Rest[StifleL]).Size();
        Swing(ElbowL + K, KneeL + K, R * Out, -.3, .35, Fore, Belly);
        Swing(KneeL + K, FetlockL + K, R * Out, -.35, .35, (Rest[FetlockL] - Rest[KneeL]).Size(), ElbowL + K);
        Swing(StifleL + K, HockL + K, R * Out, -.25, .35, Hind, Belly);
        // Ноги остаются под корпусом, а не складываются в него.
        Swing(ElbowL + K, KneeL + K, U, -1, -.3, Fore, Belly);
        Swing(StifleL + K, HockL + K, U, -1, -.25, Hind, Belly);
        Swing(KneeL + K, FetlockL + K, U, -1, .2, (Rest[FetlockL] - Rest[KneeL]).Size(), ElbowL + K);
        Swing(HockL + K, HeelL + K, U, -1, 0, (Rest[HeelL] - Rest[HockL]).Size(), StifleL + K);
        Swing(HockL + K, HeelL + K, R * Out, -.35, .35, (Rest[HeelL] - Rest[HockL]).Size(), StifleL + K);
    }
    // Шея гнётся в стороны и вниз, но не ложится на спину.
    const double Neck = (Rest[NeckMid] - (Rest[ShoulderL] + Rest[ShoulderR]) / 2).Size();
    Swing(ShoulderL, NeckMid, F, .15, 1.2, Neck, ShoulderR);
}

void FObolonHorseBody::GetBalls(TArray<FBall>& Out) const
{
    Out.Reset();
    const FVector Hip = (Nodes[HipL].At + Nodes[HipR].At) / 2, Chest = (Nodes[ShoulderL].At + Nodes[ShoulderR].At) / 2;
    Out.Add({Hip, 27});
    Out.Add({Nodes[Belly].At, 31});
    Out.Add({(Hip + Chest) / 2, 27});
    Out.Add({Chest, 27});
    Out.Add({Nodes[NeckMid].At, 15});
    Out.Add({Nodes[Poll].At, 13});
}

FQuat FObolonHorseBody::Trunk() const
{
    const FVector F0 = Rest[ShoulderL] + Rest[ShoulderR] - Rest[HipL] - Rest[HipR], R0 = Rest[HipR] - Rest[HipL];
    return TurnTo(F0, FVector::CrossProduct(F0, R0), GetForward(), FVector::CrossProduct(GetForward(), Right()));
}

FVector FObolonHorseBody::GetPelvisBone() const
{
    return (Nodes[HipL].At + Nodes[HipR].At) / 2 + Trunk().RotateVector(RestPelvis - (Rest[HipL] + Rest[HipR]) / 2);
}

void FObolonHorseBody::GetTurns(TArray<FQuat>& Out) const
{
    Out.Reset();
    const FQuat Body = Trunk();
    const FVector R0 = (Rest[HipR] - Rest[HipL]).GetSafeNormal(), Middle0 = (Rest[ShoulderL] + Rest[ShoulderR]) / 2, Middle = (Nodes[ShoulderL].At + Nodes[ShoulderR].At) / 2;
    auto Now = [&](int32 N) { return N >= 0 ? Nodes[N].At : Middle + Body.RotateVector((N == -2 ? RestNeck : RestShoulder[N == -4]) - Middle0); };
    auto Home = [&](int32 N) { return N >= 0 ? Rest[N] : N == -2 ? RestNeck : RestShoulder[N == -4]; };
    for (const auto& B : ObolonHorseBones::List)
    {
        if (B.From == -1) { Out.Add(Body); continue; }
        // Поперечная ось сустава остаётся поперечной осью корпуса: ноги сгибаются в своей плоскости.
        const FVector D0 = Home(B.To) - Home(B.From), D1 = Now(B.To) - Now(B.From), Right1 = Body.RotateVector(R0);
        Out.Add(TurnTo(D0, FVector::CrossProduct(D0, R0), D1, FVector::CrossProduct(D1, Right1)));
    }
}
