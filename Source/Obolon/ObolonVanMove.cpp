#include "ObolonVanMove.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonGuard.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonVanMove, Log, All);

namespace ObolonVan
{
    constexpr float MaxStep = 1.f / 60, Base = 2 * float(UObolonVanMovementComponent::Axle);
    float Ease(float Rate, float H) { return 1 - FMath::Exp(-Rate * H); }
    float Toward(float Value, float To, float By) { return Value < To ? FMath::Min(To, Value + By) : FMath::Max(To, Value - By); }
    float Cm(float Kmh) { return Kmh / .036f; }
    /** Тяга с места, см/с²: такая, чтобы 60 км/ч набирались за SecondsTo60 вместе с тремя сменами передач. */
    float Push(const UObolonVanSettings& S)
    {
        const float Share = FMath::Min(.97f, 60 / S.RoadKmh);
        return Cm(S.RoadKmh) * .5f * FMath::Loge((1 + Share) / (1 - Share)) / FMath::Max(1.f, S.SecondsTo60 - 3 * S.ShiftTime - .25f);
    }
}

TConstArrayView<UObolonVanMovementComponent::FBox> UObolonVanMovementComponent::Boxes()
{
    static const FBox All[] = {
        {{0, 0, 100.7}, {215.5, 93.5, 47.7}},         // низ кузова
        {{-10.5, 0, 181.5}, {192.15, 86.55, 33.1}},   // верх
        {{-16.7, 0, 231.6}, {172.4, 84.55, 17}},      // багажник на крыше
        {{230.2, 0, 90.9}, {14.65, 88.15, 31.6}},     // кенгурятник
        {{-234.9, -40.3, 116}, {17.15, 39.1, 39.25}}, // запаска на левой створке
    };
    return All;
}

float UObolonVanMovementComponent::GetSteer() const
{
    const auto& S = UObolonVanSettings::Get();
    return Wheel / FMath::Max(1.f, S.WheelAngle) * S.SteerAngle;
}

UObolonMountSeat* UObolonVanMovementComponent::Seat() const
{
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    return M ? M->GetSeat() : nullptr;
}

FTransform UObolonVanMovementComponent::Ground() const { return FTransform(FRotator(Slope.Pitch, UpdatedComponent->GetComponentRotation().Yaw, Slope.Roll), UpdatedComponent->GetComponentLocation()); }

bool UObolonVanMovementComponent::IsAtRest() const
{
    if (Speed != 0) return false;
    for (int32 I = 0; I < 4; ++I) if (FMath::Abs(Corner[I]) > .06f || FMath::Abs(Rate[I]) > .6f) return false;
    return true;
}

void UObolonVanMovementComponent::Halt()
{
    Input = FObolonMountInput();
    Speed = Throttle = Brake = Wheel = YawRate = Gain = HoldBack = Miss = Jolt = 0;
    Rpm = 0;
    Shifting = 9;
    Gear = 0;
    for (int32 I = 0; I < 4; ++I) Corner[I] = Rate[I] = Travel[I] = 0;
    Sway = Velocity = FVector::ZeroVector;
    Slope = FRotator::ZeroRotator;
    Spared.Reset();
    bWheels = false;
}

void UObolonVanMovementComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    UObolonMountSeat* Place = Seat();
    if (!UpdatedComponent || !Place || ShouldSkipUpdate(Dt) || !Place->Settle()) return;
    Dt = FMath::Min(Dt, .25f);
    const float Before = Speed;
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Dt / ObolonVan::MaxStep - .01f));
    for (int32 I = 0; I < Steps; ++I) Step(Dt / Steps);
    Gain = FMath::Lerp(Gain, FMath::Clamp((Speed - Before) / Dt, -1400.f, 1400.f), ObolonVan::Ease(9, Dt));
    Velocity = UpdatedComponent->GetForwardVector() * Speed;
    UpdateComponentVelocity();
}

// ---------------------------------------------------------------- Земля и преграды

bool UObolonVanMovementComponent::FindGround(const FTransform& At, const double* From, float Up, float Down, double* Out) const
{
    const UObolonMountSeat* Place = Seat();
    const FTransform Flat(FRotator(0, At.Rotator().Yaw, 0), At.GetLocation());
    for (int32 I = 0; I < 4; ++I)
    {
        FVector P = Flat.TransformPosition(FVector(WheelAt(I), 0));
        P.Z = From[I];
        if (!Place->FindFloor(P, Up, Down, Out[I])) return false;
    }
    return true;
}

bool UObolonVanMovementComponent::Fits(const FTransform& At, float Shrink, AActor* But) const
{
    FCollisionQueryParams Q = Seat()->Query(TEXT("ObolonVanFits"));
    if (But) Q.AddIgnoredActor(But);
    for (const FBox& B : Boxes())
        if (GetWorld()->OverlapBlockingTestByChannel(At.TransformPosition(B.At), At.GetRotation(), ECC_Pawn, FCollisionShape::MakeBox(B.Half - FVector(Shrink)), Q)) return false;
    return true;
}

/** Здание в сетке — клетки по 0,75 м без нормали: складываем направления, где свободно. */
FVector UObolonVanMovementComponent::GridNormal(const FVector2D& P, const FVector2D& Way, double Z) const
{
    FVector2D Sum = FVector2D::ZeroVector;
    for (int32 K = 0; K < 12; ++K)
    {
        const FVector2D D(FMath::Cos(K * UE_PI / 6), FMath::Sin(K * UE_PI / 6));
        if (Seat()->CheckPlace(P + D * 160, Z) != EObolonMountBar::Wall) Sum += D;
    }
    Sum = Sum.GetSafeNormal();
    return FVector(Sum.IsNearlyZero() || (Sum | Way) > 0 ? -Way : Sum, 0);
}

UObolonVanMovementComponent::EBar UObolonVanMovementComponent::Blocked(const FTransform& From, const FTransform& To, FVector& Normal, FVector& At, AActor*& Who)
{
    const UObolonMountSeat& Place = *Seat();
    const FVector Shift = To.GetLocation() - From.GetLocation();
    const FVector2D Way = Shift.SizeSquared2D() > 1e-6 ? FVector2D(Shift).GetSafeNormal() : FVector2D(To.GetUnitAxis(EAxis::X)) * (Speed < 0 ? -1 : 1);
    Normal = FVector(-Way, 0);
    Who = nullptr;

    // Здания, помещения, вода, край района. Стены у зданий есть и настоящие, поэтому по сетке проверяется только середина кузова.
    for (const FVector2D& P : {FVector2D(228, -74), FVector2D(228, 74), FVector2D(0, -74), FVector2D(0, 74), FVector2D(-228, -74), FVector2D(-228, 74)})
    {
        const FVector New = To.TransformPosition(FVector(P, 0)), Old = From.TransformPosition(FVector(P, 0));
        const EObolonMountBar Bar = Place.CheckPlace(FVector2D(New), To.GetLocation().Z);
        if (Bar == EObolonMountBar::None || Place.CheckPlace(FVector2D(Old), From.GetLocation().Z) != EObolonMountBar::None) continue;
        At = New + FVector(0, 0, 90);
        if (Bar != EObolonMountBar::Wall) return EBar::Soft;
        Normal = GridNormal(FVector2D(New), Way, To.GetLocation().Z);
        return EBar::Hard;
    }

    FCollisionQueryParams Q = Place.Query(TEXT("ObolonVanMove"));
    for (int32 I = Spared.Num() - 1; I >= 0; --I)
    {
        // Сбитый остаётся сбоку или под машиной: пока он рядом, колёса его не замечают.
        if (!Spared[I].IsValid() || FVector::Dist2D(Spared[I]->GetActorLocation(), To.GetLocation()) > 420) Spared.RemoveAtSwap(I);
        else Q.AddIgnoredActor(Spared[I].Get());
    }

    auto Test = [&](const FBox& B, ECollisionChannel Channel) -> EBar
    {
        const FCollisionShape Full = FCollisionShape::MakeBox(B.Half), Less = FCollisionShape::MakeBox(B.Half - FVector(6));
        const FVector A = From.TransformPosition(B.At), C = To.TransformPosition(B.At);
        TArray<FOverlapResult> Near;
        GetWorld()->OverlapMultiByChannel(Near, C, To.GetRotation(), Channel, Full, Q);
        if (!Near.ContainsByPredicate([](const FOverlapResult& O) { return O.bBlockingHit; })) return EBar::None;
        // Уже касается: вдоль и наружу можно, глубже — нет.
        const bool bWas = GetWorld()->OverlapBlockingTestByChannel(A, From.GetRotation(), Channel, Full, Q);
        if (bWas && !GetWorld()->OverlapBlockingTestByChannel(C, To.GetRotation(), Channel, Less, Q)) return EBar::None;
        FHitResult Hit;
        const bool bHit = GetWorld()->SweepSingleByChannel(Hit, A, C + FVector(Way, 0) * .5, To.GetRotation(), Channel, Full, Q);
        AActor* Other = bHit ? Hit.GetActor() : nullptr;
        if (!Other) for (const FOverlapResult& O : Near) if (O.bBlockingHit) { Other = O.GetActor(); break; }
        At = bHit && !Hit.bStartPenetrating ? FVector(Hit.ImpactPoint) : C + FVector(Way, 0) * B.Half.X;
        if (bHit)
        {
            const FVector N = Hit.bStartPenetrating ? FVector(Hit.Normal) : FVector(Hit.ImpactNormal), Flat = N.GetSafeNormal2D();
            if (N.Z > .7) return EBar::None; // пологий пол: его проверят колёса
            if (!Flat.IsNearlyZero())
            {
                if (bWas && (Flat | FVector(Way, 0)) > .02) return EBar::None; // отъезжает от того, во что упёрся
                if ((Flat | FVector(Way, 0)) < 0) Normal = Flat;
            }
        }
        Who = Other;
        if (Cast<ACharacter>(Other))
        {
            AObolonGuard* Man = Cast<AObolonGuard>(Other);
            if (Man && FMath::Abs(Speed) > ObolonVan::Cm(UObolonVanSettings::Get().KnockKmh))
            {
                Spare(Man);
                Q.AddIgnoredActor(Man);
                OnKnock.Broadcast(Man, FVector(Way, 0) * FMath::Abs(Speed));
                return EBar::None;
            }
            return EBar::Soft; // человек и лошадь: машина встаёт
        }
        return EBar::Hard;
    };
    for (const FBox& B : Boxes()) if (const EBar Bar = Test(B, ECC_Pawn); Bar != EBar::None) return Bar;
    // Бампер: низкие тумбы и ограждения, которые ниже коробок, но выше бордюра.
    const FBox Low{FVector((FVector2D(To.GetUnitAxis(EAxis::X)) | Way) < 0 ? -205 : 220, 0, 44), FVector(14, 80, 10)};
    if (const EBar Bar = Test(Low, ECC_Pawn); Bar != EBar::None) return Bar;
    // Ворота и шлагбаумы бывают открыты и закрыты: их видит отдельный канал.
    const FBox Gate{FVector(0, 0, 90), FVector(240, 92, 50)};
    return Test(Gate, ObolonUse::Drive);
}

UObolonVanMovementComponent::EBar UObolonVanMovementComponent::TryMove(const FVector2D& Delta, float Turn, FVector& Normal, FVector& At, AActor*& Who)
{
    const auto& S = UObolonVanSettings::Get();
    const FTransform Now = Ground();
    const FVector Here = Now.GetLocation();
    const FRotator Yaw(0, UpdatedComponent->GetComponentRotation().Yaw + Turn, 0);
    FTransform Next(FRotator(Slope.Pitch, Yaw.Yaw, Slope.Roll), Here + FVector(Delta, 0));
    double New[4];
    if (!FindGround(Next, Floor, S.StepUp + 1, S.StepDown, New))
    {
        // Выше ступени — стенка, в неё бьётся колесо. Пола нет совсем — мягкая остановка.
        double High[4];
        Normal = FVector(-Delta.GetSafeNormal(), 0);
        At = Next.TransformPosition(FVector(Speed < 0 ? -170 : 170, 0, 30));
        Who = nullptr;
        return FindGround(Next, Floor, 130, S.StepDown, High) ? EBar::Hard : EBar::Soft;
    }
    const double Nose = (New[0] + New[1]) / 2, Tail = (New[2] + New[3]) / 2, Left = (New[0] + New[2]) / 2, Right = (New[1] + New[3]) / 2;
    const FRotator Tilt(FMath::RadiansToDegrees(FMath::Atan2(Nose - Tail, 2 * Axle)), 0, FMath::RadiansToDegrees(FMath::Atan2(Left - Right, 2 * Track)));
    if (FMath::Abs(Tilt.Pitch) > S.MaxSlope && FMath::Abs(Tilt.Pitch) > FMath::Abs(Slope.Pitch) + .01) return EBar::Soft; // круто или лестница; назад можно
    Next = FTransform(FRotator(Tilt.Pitch, Yaw.Yaw, Tilt.Roll), FVector(FVector2D(Next.GetLocation()), (Nose + Tail) / 2));
    if (const EBar Bar = Blocked(Now, Next, Normal, At, Who); Bar != EBar::None) return Bar;

    // Кузов остаётся на своей высоте, земля под ним меняется: остальное сделают пружины.
    for (int32 I = 0; I < 4; ++I)
    {
        const double Rise = New[I] - Floor[I];
        Corner[I] -= float(Rise);
        // Пружины и амортизаторы ведут кузов относительно земли, поэтому на ровном склоне он не отстаёт.
        Rate[I] += float(Rise) * 2 * S.Damping * 2 * UE_PI * S.Bounce;
        const double Plain = (Delta | FVector2D(Next.GetUnitAxis(EAxis::X))) * FMath::Tan(FMath::DegreesToRadians(Tilt.Pitch));
        Jolt = FMath::Max(Jolt, float(FMath::Abs(Rise - Plain)));
        Floor[I] = New[I];
    }
    Slope = Tilt;
    UpdatedComponent->SetWorldLocationAndRotation(Next.GetLocation() + FVector(0, 0, Seat()->FootOffset), Yaw, false, nullptr, ETeleportType::TeleportPhysics);
    return EBar::None;
}

// ---------------------------------------------------------------- Шаг расчёта

void UObolonVanMovementComponent::Step(float H)
{
    if (!bWheels)
    {
        const double Z = UpdatedComponent->GetComponentLocation().Z;
        const double From[4] = {Z, Z, Z, Z};
        if (!FindGround(Ground(), From, 60, 110, Floor))
        {
            const AObolonCity* City = AObolonCity::Get(this);
            if (!City) return;
            for (int32 I = 0; I < 4; ++I) Floor[I] = City->GroundZ(FVector2D(Ground().TransformPosition(FVector(WheelAt(I), 0))) / 100, Z);
        }
        bWheels = true;
        Slope = FRotator(FMath::RadiansToDegrees(FMath::Atan2((Floor[0] + Floor[1] - Floor[2] - Floor[3]) / 2, 2 * Axle)), 0, FMath::RadiansToDegrees(FMath::Atan2((Floor[0] + Floor[2] - Floor[1] - Floor[3]) / 2, 2 * Track)));
        FVector At = UpdatedComponent->GetComponentLocation();
        At.Z = (Floor[0] + Floor[1] + Floor[2] + Floor[3]) / 4 + Seat()->FootOffset;
        UpdatedComponent->SetWorldLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
    }
    Jolt *= FMath::Exp(-10 * H);
    Drive(H);
    Settle(H);
}

void UObolonVanMovementComponent::Drive(float H)
{
    using namespace ObolonVan;
    const auto& S = UObolonVanSettings::Get();
    const AObolonCity* City = AObolonCity::Get(this);
    const bool bRider = Seat()->GetRider() != nullptr;
    const float Gas = bRider ? Input.Throttle : 0;
    bRoad = !City || (City->ReadGrid(FVector2D(UpdatedComponent->GetComponentLocation()) / 100) & 4096) != 0;
    Miss = FMath::Max(0.f, Miss - H);
    Shifting += H;

    // Скорость.
    const float Road = Cm(S.RoadKmh) * FMath::Max(.05f, TopShare), Limit = bRoad ? Road : FMath::Min(Road, Cm(S.OffroadKmh)), Stop = FMath::Square(Cm(60)) / (200 * S.BrakeWay60);
    const bool bBrakes = !bRider || Input.bBrake || (Gas < 0 && Speed > 0) || (Gas > 0 && Speed < 0), bPulls = bMotor && Miss <= 0;
    Throttle = FMath::Lerp(Throttle, bBrakes && !(Input.bBrake && Gas > 0) ? 0.f : FMath::Abs(Gas), Ease(8, H));
    Brake = FMath::Lerp(Brake, bBrakes && (bRider || Speed != 0) ? 1.f : 0.f, Ease(14, H));
    if (bBrakes) { Speed = Toward(Speed, 0, Stop * H); HoldBack = Speed == 0 && Gas < 0 ? HoldBack : 0; }
    else if (Gas < 0) { if (bPulls && (HoldBack += H) > .35f) Speed = Toward(Speed, -Cm(S.ReverseKmh), 130 * PullShare * H); }
    else if (Speed > Limit) Speed = Toward(Speed, Limit, 100 * S.Drag * H);
    else if (Gas > 0 && bPulls) { if (Shifting >= S.ShiftTime) Speed = FMath::Min(Limit, Speed + Push(S) * PullShare * Throttle * (1 - FMath::Square(Speed / Road)) * H); }
    else Speed = Toward(Speed, 0, 100 * S.Coast * H);
    if (bRider && !bBrakes && FMath::Abs(Speed) > 20) Speed -= FMath::Sin(FMath::DegreesToRadians(float(Slope.Pitch))) * 980 * S.SlopeEffect * H;
    if (FMath::Abs(Speed) < .5f && Gas == 0) Speed = 0;

    // Передачи и обороты.
    const float Kmh = FMath::Abs(Speed) * .036f;
    const float Tops[] = {float(S.Shifts.X), float(S.Shifts.Y), float(S.Shifts.Z), S.RoadKmh};
    const int32 Was = Gear;
    if (Speed < -1 || (Gas < 0 && HoldBack > 0)) Gear = -1;
    else if (Kmh < 1.5f && Gas <= 0) Gear = 0;
    else
    {
        Gear = FMath::Max(1, Gear);
        while (Gear < 4 && Kmh >= Tops[Gear - 1]) ++Gear;
        while (Gear > 1 && Kmh < Tops[Gear - 2] - 4) --Gear;
    }
    if (Gear != Was && bRider && bMotor && (Gear > 1 || Was > 1 || (Gear != 0 && Was <= 0)))
    {
        if (Gear > 1 || Was > 1) Shifting = 0;
        OnShift.Broadcast(Gear);
    }
    const float Spin = Gear > 0 ? 3400 * Kmh / Tops[Gear - 1] : Gear < 0 ? 2600 * Kmh / S.ReverseKmh : 0;
    // На месте и в начале первой сцепление проскальзывает: обороты держит газ.
    const float Slip = 800 + Throttle * (Input.bBrake && Speed == 0 ? 2300 : 650);
    Rpm = FMath::Lerp(Rpm, bMotor ? FMath::Max(Spin, Slip) : 0.f, Ease(Shifting < S.ShiftTime ? 12 : 8, H));

    // Руль: на скорости круче, чем держат шины, не повернуть.
    const float V = FMath::Abs(Speed), Most = V < 50 ? S.WheelAngle : FMath::Min(S.WheelAngle, FMath::RadiansToDegrees(FMath::Atan(Base * 100 * S.Lateral / (V * V))));
    const float Want = (bRider ? Input.Steer : 0.f) * Most;
    Wheel = Toward(Wheel, Want, 2 * S.WheelAngle / S.SteerTime * (FMath::Abs(Want) < FMath::Abs(Wheel) ? 1.5f : 1.f) * H);
    YawRate = FMath::RadiansToDegrees(Speed * FMath::Tan(FMath::DegreesToRadians(Wheel)) / Base);
    // Жмёт газ, а с места не сдвинулась: сколько это длится.
    const FVector2D Here(UpdatedComponent->GetComponentLocation());
    if (Gas == 0 || FVector2D::DistSquared(Here, JamAt) > 900) { Jam = 0; JamAt = Here; } else Jam += H;
    if (Speed == 0) return;

    // Задняя ось едет туда, куда смотрит кузов; передняя — куда повёрнуты колёса.
    const float Yaw = UpdatedComponent->GetComponentRotation().Yaw, Turn = YawRate * H;
    auto Dir = [](float A) { return FVector2D(FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A))); };
    const FVector2D Delta = Dir(Yaw) * -Axle + Dir(Yaw + Turn / 2) * (Speed * H) + Dir(Yaw + Turn) * Axle;
    const FVector2D Way = Dir(Yaw) * (Speed < 0 ? -1 : 1);
    FVector N, At;
    AActor* Who = nullptr;
    EBar Bar = TryMove(Delta, Turn, N, At, Who);
    if (Bar == EBar::None) return;
    if (Bar == EBar::Soft)
    {
        if (FMath::Abs(Speed) > 100) UE_LOG(LogObolonVanMove, Verbose, TEXT("Soft stop at %s: %s"), *UpdatedComponent->GetComponentLocation().ToCompactString(), Who ? *Who->GetName() : TEXT("edge, interior, slope or no floor"));
        Speed = YawRate = 0;
        return;
    }
    // Задел боком или кормой на повороте, а прямо свободно: проезжает прямо.
    FVector N2, At2;
    AActor* Who2;
    if (FMath::Abs(Turn) > .001f && TryMove(Way * (V * H), 0, N2, At2, Who2) == EBar::None) { Speed = Toward(Speed, 0, 200 * H); YawRate = 0; return; }

    const float Into = float(FMath::Max(0., -(FVector(Way, 0) | N))), Impact = Into * FMath::Abs(Speed);
    if (Impact > 60) OnHit.Broadcast(Impact * .036f, N, At, Who);
    if (Into > .55f)
    {
        Speed = Impact > 220 ? -Speed * .08f : 0; // откатывается от удара
        YawRate = 0;
        // Зажата с обеих сторон: колёса скребут, и за вывернутым рулём кузов понемногу разворачивает.
        if (Jam > 1.2f && Input.Steer != 0) for (const float Side : {1.f, -1.f})
        {
            if (TryMove(FVector2D(N) * .25, Input.Steer * Side * 16 * H, N2, At2, Who2) == EBar::None) break;
        }
        return;
    }
    // Вскользь: теряет скорость в стену, доворачивает вдоль неё и скользит.
    const FVector2D Along = (Way - FVector2D(N) * (Way | FVector2D(N))).GetSafeNormal();
    Speed = Toward(Speed * FMath::Sqrt(1 - Into * Into), 0, 350 * H);
    const float Aim = FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)) + (Speed < 0 ? 180 : 0), Slide = FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, Aim), -70 * H, 70 * H);
    const FVector2D Go = Along * (FMath::Abs(Speed) * H) + FVector2D(N) * .3;
    if (TryMove(Go, Slide, N, At, Who) != EBar::None && TryMove(Go, 0, N, At, Who) != EBar::None) Speed = Toward(Speed, 0, 1500 * H);
    YawRate = 0;
}

void UObolonVanMovementComponent::Settle(float H)
{
    const auto& S = UObolonVanSettings::Get();
    const float W = 2 * UE_PI * S.Bounce;
    // Разгон приподнимает нос, торможение опускает; в повороте кузов валится наружу.
    const float Pull = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Gain / 100 * S.PitchPer, -5.f, 3.f)));
    const float Side = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(-Speed * FMath::DegreesToRadians(YawRate) / 100 * S.RollPer, -6.f, 6.f)));
    for (int32 I = 0; I < 4; ++I)
    {
        const FVector2D At = WheelAt(I);
        const float Load = float(At.X) * Pull - float(At.Y) * Side;
        Rate[I] += (-W * W * (Corner[I] - Load) - 2 * S.Damping * W * Rate[I]) * H;
        Corner[I] += Rate[I] * H;
        if (FMath::Abs(Corner[I]) > 15) { Corner[I] = FMath::Clamp(Corner[I], -15.f, 15.f); Rate[I] = 0; } // отбойник
    }
    Sway = FVector((Corner[0] + Corner[1] + Corner[2] + Corner[3]) / 4, FMath::RadiansToDegrees(FMath::Atan2((Corner[0] + Corner[1] - Corner[2] - Corner[3]) / 2., 2 * Axle)),
        FMath::RadiansToDegrees(FMath::Atan2((Corner[0] + Corner[2] - Corner[1] - Corner[3]) / 2., 2 * Track)));
    const double Mean = (Floor[0] + Floor[1] + Floor[2] + Floor[3]) / 4;
    for (int32 I = 0; I < 4; ++I)
    {
        const FVector2D At = WheelAt(I);
        const double Plane = Mean + At.X * FMath::Tan(FMath::DegreesToRadians(Slope.Pitch)) - At.Y * FMath::Tan(FMath::DegreesToRadians(Slope.Roll));
        const double Body = Sway.X + At.X * FMath::Tan(FMath::DegreesToRadians(Sway.Y)) - At.Y * FMath::Tan(FMath::DegreesToRadians(Sway.Z));
        Travel[I] = FMath::Clamp(float(Floor[I] - Plane - Body), -16.f, 14.f);
    }
}
