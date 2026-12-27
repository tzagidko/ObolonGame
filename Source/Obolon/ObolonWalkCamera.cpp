#include "ObolonWalkCamera.h"
#include "ObolonCharacter.h"
#include "ObolonMountComponent.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    float Glide(float Now, float To, float Dt, float Rate) { return FMath::Lerp(To, Now, FMath::Exp(-Rate * Dt)); }
}

UObolonWalkArm::UObolonWalkArm()
{
    TargetArmLength = Distance;
    ProbeSize = 12;
    bDoCollisionTest = false;
    bUsePawnControlRotation = false; // поворот ставит TickComponent, второй раз его применять нельзя
    bEnableCameraLag = bEnableCameraRotationLag = false;
    SetUsingAbsoluteLocation(true);
    SetUsingAbsoluteRotation(true);
}

FVector UObolonWalkArm::GetPivot(const FRotator& Look) const
{
    const AActor* P = GetOwner();
    const FVector Middle = P ? P->GetActorLocation() + Drift + Trail * (1 - Aim) : GetComponentLocation();
    return Middle + FVector(0, 0, Up) + FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, Aside, 0));
}

FCollisionQueryParams UObolonWalkArm::Query() const
{
    FCollisionQueryParams Q(TEXT("ObolonWalkCamera"), false, GetOwner());
    const AObolonCharacter* P = Cast<AObolonCharacter>(GetOwner());
    if (P && P->Mount->GetMount()) Q.AddIgnoredActor(P->Mount->GetMount());
    return Q;
}

float UObolonWalkArm::Reach(const FVector& From, const FVector& To, ECollisionChannel Channel, FCollisionQueryParams& Q, bool bBeasts) const
{
    const float Long = FVector::Dist(From, To);
    if (Long < 1) return Long;
    for (int32 Try = 0; Try < 8; ++Try)
    {
        FHitResult Hit;
        if (!GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Channel, FCollisionShape::MakeSphere(ProbeSize), Q)) return Long;
        // Сквозь что герой проходит, то и камеру не держит: зоны, предметы на земле, трава. Иначе внутри такой зоны она оказалась бы в голове.
        const UPrimitiveComponent* Thing = Hit.GetComponent();
        if (Thing && !Cast<APawn>(Hit.GetActor()) && Thing->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) { Q.AddIgnoredComponent(Thing); continue; }
        if ((bBeasts && !Hit.bStartPenetrating) || !Cast<APawn>(Hit.GetActor())) return Long * Hit.Time;
        Q.AddIgnoredActor(Hit.GetActor());
    }
    return Long;
}

FVector UObolonWalkArm::OffWall(const FVector& From, float Higher) const
{
    FVector Off = FVector::ZeroVector;
    for (const float Z : {0.f, Higher})
        for (const ECollisionChannel Channel : {ECollisionChannel(ProbeChannel), ECC_Visibility})
        {
            FCollisionQueryParams Q = Query();
            for (int32 Try = 0; Try < 4; ++Try)
            {
                FHitResult Hit;
                const FVector At = From + Off + FVector(0, 0, Z);
                if (!GetWorld()->SweepSingleByChannel(Hit, At, At + FVector(0, 0, .1), FQuat::Identity, Channel, FCollisionShape::MakeSphere(WallGap), Q) || !Hit.bStartPenetrating) break;
                const UPrimitiveComponent* Thing = Hit.GetComponent();
                // Пол и потолок камеру не держат: только то, что сбоку.
                if (Cast<APawn>(Hit.GetActor()) || !Thing || Thing->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || Hit.Normal.Size2D() < .5) { if (Thing) Q.AddIgnoredComponent(Thing); else break; continue; }
                Off += FVector(Hit.Normal.X, Hit.Normal.Y, 0) * (Hit.PenetrationDepth + .2);
            }
        }
    return Off.GetClampedToMaxSize(WallGap);
}

float UObolonWalkArm::Retreat(const FVector& From, const FRotator& Look, float Want, bool bBeasts) const
{
    FCollisionQueryParams Q = Query();
    const FVector Way = -Look.Vector(), Right = FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, 1, 0));
    const float Walls = Reach(From, From + Way * Want, ProbeChannel, Q, bBeasts);
    // Двери, мебель и стволы канал камеры не видит: он настроен для машины. Пешком большие из них тоже закрывают кадр.
    const float Things = Reach(From, From + Way * Walls, ECC_Visibility, Q, bBeasts);
    if (Things > Walls - 1) return Walls;
    const FVector Eye = From + Way * Walls;
    int32 Closed = 0;
    for (float S : {-.5f, .5f}) Closed += GetWorld()->LineTraceTestByChannel(From + Right * (S * ThinObstacle * .5f), Eye + Right * (S * ThinObstacle), ECC_Visibility, Q);
    const bool bInside = GetWorld()->OverlapBlockingTestByChannel(Eye, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(ProbeSize), Q);
    return Closed == 2 || bInside ? Things : Walls;
}

float UObolonWalkArm::Ease(float& Cut, float Want, float Free, float Dt, bool bNow, float Soon) const
{
    // Стена уже здесь — сразу к герою, сквозь неё камера не проходит. Скоро будет — подъезжает плавно.
    const float Need = FMath::Max(0.f, Want - Free), Ahead = FMath::Max(Need, Soon);
    Cut = bNow || Need > Cut ? Need : Glide(Cut, Ahead, Dt, Ahead > Cut ? 7 : RecoverSpeed);
    return FMath::Max(0.f, Want - Cut);
}

void UObolonWalkArm::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    const AObolonCharacter* P = Cast<AObolonCharacter>(GetOwner());
    if (!P || !GetWorld()->IsGameWorld()) { Super::TickComponent(Dt, Type, Fn); return; }
    // Кадр показывает камера транспорта. Эта замирает там, где была, поэтому переход к той начинается без скачка.
    if (!P->Mount->UsesFootCamera()) { bSnap = true; return; }
    Update(Dt);
    Super::TickComponent(Dt, Type, Fn);
}

void UObolonWalkArm::Place()
{
    if (!Cast<AObolonCharacter>(GetOwner()) || !GetWorld() || !GetWorld()->IsGameWorld()) return;
    bSnap = true;
    Update(0);
    UpdateDesiredArmLocation(false, false, false, 0); // камера на конце штанги — тоже сейчас
}

void UObolonWalkArm::Update(float Dt)
{
    const AObolonCharacter* P = CastChecked<AObolonCharacter>(GetOwner());
    const FVector Is = P->GetActorLocation();
    const bool bFar = !bSlide && FVector::DistSquared(Is, LastAt) > FMath::Square(FMath::Max(150., P->GetVelocity().Size() * Dt * 2 + 60));
    if (bSnap || bFar) Drift = FVector::ZeroVector;
    else if (bSlide) Drift += LastAt - Is;
    else Drift *= FMath::Exp(-4.5f * Dt);
    const bool bWasSlide = bSlide;
    bSlide = false;
    FCollisionQueryParams Q = Query();
    if (const double Long_ = Drift.Size(); Long_ > .5) Drift *= Reach(Is, Is + Drift, ECC_Visibility, Q) / Long_; // не сквозь стену
    const UCapsuleComponent* Capsule = P->GetCapsuleComponent();
    const float Half = Capsule->GetScaledCapsuleHalfHeight(), Radius = Capsule->GetScaledCapsuleRadius();
    // Идущего держит от стены капсула, а упавшее тело прижимается к ней вплотную.
    if (!P->GetActorEnableCollision()) Drift += OffWall(Is + Drift, Half - Radius);
    // На бегу камера чуть отстаёт, на месте догоняет. Стена между героем и этой точкой отставание укорачивает.
    if (bSnap || bFar || bWasSlide) Trail = FVector::ZeroVector;
    else
    {
        // Только вдоль взгляда: вбок камера идёт вровень, и герой всегда посередине кадра.
        const FVector Ahead = FRotator(0, P->GetViewRotation().Yaw, 0).Vector();
        const double Lag = (Trail - FVector(Is.X - LastAt.X, Is.Y - LastAt.Y, 0)) | Ahead;
        Trail = Ahead * (FMath::Sign(Lag) * FMath::Min(FMath::Abs(Lag) * FMath::Exp(-LagSpeed * Dt), double(LagDistance)));
        if (const double Far = Trail.Size() * (1 - Aim); Far > .5) Trail *= Reach(Is + Drift, Is + Drift + Trail * (1 - Aim), ECC_Visibility, Q) / Far;
    }
    const FVector At = Is + Drift + Trail * (1 - Aim);
    const float Feet = float(At.Z) - Half;
    const bool bNow = bSnap || bFar;
    bSnap = false;
    LastAt = Is;

    // Ступени и присед сдвигают капсулу за один кадр, камера догоняет плавно. От ступней, поэтому присед высоту опоры не дёргает.
    Level = bNow ? Feet : FMath::Clamp(Glide(Level, Feet, Dt, P->GetCharacterMovement()->IsFalling() ? 26 : StepSpeed), Feet - 40, Feet + 40);
    Low = bNow ? float(P->bIsCrouched) : Glide(Low, P->bIsCrouched ? 1 : 0, Dt, StepSpeed);
    const float Want = FMath::SmoothStep(0.f, 1.f, P->Arsenal->GetAimAlpha());
    Aim = bNow ? Want : Glide(Aim, Want, Dt, BlendSpeed);
    if (FMath::Abs(Aim - Want) < .002f) Aim = Want;

    const FRotator Look = P->GetViewRotation();
    Hand = bNow ? Shoulder : Glide(Hand, Shoulder, Dt, 9);
    const float SideWant = FMath::Lerp(SideOffset, AimSideOffset, Aim) * Hand, Wide = FMath::Abs(SideWant);
    const FVector Right = FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, FMath::Sign(SideWant), 0));
    // У стены справа плечо недоступно: опора поднимается над головой, иначе голова закрыла бы прицел. Место у плеча меряется всегда
    // на одной высоте, а не там, где опора сейчас, поэтому камера не прыгает вверх и вниз.
    const float AimUp = FMath::Lerp(AimHeight, AimCrouchHeight, Low);
    float Tight = 0;
    if (Aim > .01f && Wide > 1) { const FVector Side(At.X, At.Y, Level + AimUp); Tight = 1 - Reach(Side, Side + Right * Wide, ECC_Visibility, Q) / Wide; }
    Shut = bNow ? Tight : Glide(Shut, Tight, Dt, RecoverSpeed);
    // Вверх: начало всегда внутри капсулы, там свободно.
    const float High = FMath::Lerp(FMath::Lerp(Height, CrouchHeight, Low), AimUp, Aim * (1 - Shut)) + P->GetCameraShift().Z;
    // Лошадь за спиной. Стена приближает камеру, а существо — нет: иначе оно прижало бы её к затылку, и герой пропал бы из кадра.
    // Камера поднимается над ним. Если и сверху не обойти (взгляд снизу вверх, низкий потолок), приближается, как у стены.
    const float Long = FMath::Lerp(Distance, AimDistance, Aim);
    const FVector Plain(At.X, At.Y, Level + High);
    float WantOver = 0;
    bool bHemmed = false;
    if (Aim < .5f && Retreat(Plain, Look, Long, true) < Retreat(Plain, Look, Long, false) - 5)
    {
        bHemmed = true;
        for (float Lift : {30.f, 55.f, 80.f, 105.f})
        {
            const FVector Raised = Plain + FVector(0, 0, Lift);
            FCollisionQueryParams Up_ = Query();
            if (Reach(Plain, Raised, ECC_Visibility, Up_) < Lift - 1 || Retreat(Raised, Look, Long, true) < Retreat(Raised, Look, Long, false) - 5) continue;
            WantOver = Lift;
            bHemmed = false;
            break;
        }
    }
    Over = bNow ? WantOver : Glide(Over, WantOver, Dt, 7);
    const float Top = Level + High + Over, Base = FMath::Min(float(At.Z) + Half - Radius, Top);
    const FVector Start(At.X, At.Y, Base);
    const float Rise = Ease(UpCut, Top - Base, Reach(Start, FVector(At.X, At.Y, Top), ECC_Visibility, Q), Dt, bNow);
    Up = Base + Rise - float(At.Z);

    const FVector Crown(At.X, At.Y, Base + Rise);
    Aside = Ease(SideCut, Wide, Reach(Crown, Crown + Right * Wide, ECC_Visibility, Q), Dt, bNow) * FMath::Sign(SideWant);

    const FVector Pivot = GetPivot(Look);
    // Где камера окажется через Foresee секунд: лист арки или стена впереди приближают её заранее.
    float Soon = 0;
    if (const FVector Run = FVector(P->GetVelocity().X, P->GetVelocity().Y, 0) * Foresee; Aim < .5f && !bHemmed && Run.SizeSquared() > 40 * 40)
    {
        FCollisionQueryParams Way = Query();
        const FVector Next = Pivot + Run * (Reach(Pivot, Pivot + Run, ECC_Visibility, Way) / Run.Size());
        Soon = Long - Retreat(Next, Look, Long, false);
    }
    Back = Ease(BackCut, Long, Retreat(Pivot, Look, Long, bHemmed || Aim >= .5f), Dt, bNow, Soon);

    TargetArmLength = Back;
    SetWorldLocationAndRotation(Pivot, Look);
}
