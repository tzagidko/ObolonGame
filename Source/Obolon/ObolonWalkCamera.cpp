#include "ObolonWalkCamera.h"
#include "ObolonCharacter.h"
#include "ObolonMountComponent.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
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
    const FVector Middle = P ? P->GetActorLocation() : GetComponentLocation();
    return Middle + FVector(0, 0, Up) + FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, Aside, 0));
}

FCollisionQueryParams UObolonWalkArm::Query() const
{
    FCollisionQueryParams Q(TEXT("ObolonWalkCamera"), false, GetOwner());
    const AObolonCharacter* P = Cast<AObolonCharacter>(GetOwner());
    if (P && P->Mount->GetMount()) Q.AddIgnoredActor(P->Mount->GetMount());
    return Q;
}

float UObolonWalkArm::Reach(const FVector& From, const FVector& To, ECollisionChannel Channel) const
{
    const float Long = FVector::Dist(From, To);
    if (Long < 1) return Long;
    FHitResult Hit;
    const FCollisionQueryParams Q = Query();
    return GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Channel, FCollisionShape::MakeSphere(ProbeSize), Q) ? Long * Hit.Time : Long;
}

float UObolonWalkArm::Retreat(const FVector& From, const FRotator& Look, float Want) const
{
    const FVector Way = -Look.Vector(), Right = FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, 1, 0));
    const float Walls = Reach(From, From + Way * Want, ProbeChannel);
    // Двери, мебель и стволы канал камеры не видит: он настроен для машины. Пешком большие из них тоже закрывают кадр.
    const float Things = Reach(From, From + Way * Walls, ECC_Visibility);
    if (Things > Walls - 1) return Walls;
    const FCollisionQueryParams Q = Query();
    const FVector Eye = From + Way * Walls;
    int32 Closed = 0;
    for (float S : {-.5f, .5f}) Closed += GetWorld()->LineTraceTestByChannel(From + Right * (S * ThinObstacle * .5f), Eye + Right * (S * ThinObstacle), ECC_Visibility, Q);
    const bool bInside = GetWorld()->OverlapBlockingTestByChannel(Eye, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(ProbeSize), Q);
    return Closed == 2 || bInside ? Things : Walls;
}

float UObolonWalkArm::Ease(float& Cut, float Want, float Free, float Dt, bool bNow) const
{
    const float Need = FMath::Max(0.f, Want - Free);
    Cut = bNow || Need > Cut ? Need : Glide(Cut, Need, Dt, RecoverSpeed);
    return FMath::Max(0.f, Want - Cut);
}

void UObolonWalkArm::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    const AObolonCharacter* P = Cast<AObolonCharacter>(GetOwner());
    if (!P || !GetWorld()->IsGameWorld()) { Super::TickComponent(Dt, Type, Fn); return; }
    // Кадр показывает камера транспорта. Эта замирает там, где была, поэтому переход к той начинается без скачка.
    if (!P->Mount->UsesFootCamera()) { bSnap = true; return; }

    const FVector At = P->GetActorLocation();
    const UCapsuleComponent* Capsule = P->GetCapsuleComponent();
    const float Half = Capsule->GetScaledCapsuleHalfHeight(), Radius = Capsule->GetScaledCapsuleRadius(), Feet = float(At.Z) - Half;
    const bool bNow = bSnap || FVector::DistSquared(At, LastAt) > FMath::Square(FMath::Max(150., P->GetVelocity().Size() * Dt * 2 + 60));
    bSnap = false;
    LastAt = At;

    // Ступени и присед сдвигают капсулу за один кадр, камера догоняет плавно. От ступней, поэтому присед высоту опоры не дёргает.
    Level = bNow ? Feet : FMath::Clamp(Glide(Level, Feet, Dt, P->GetCharacterMovement()->IsFalling() ? 26 : StepSpeed), Feet - 40, Feet + 40);
    Low = bNow ? float(P->bIsCrouched) : Glide(Low, P->bIsCrouched ? 1 : 0, Dt, StepSpeed);
    const float Want = FMath::SmoothStep(0.f, 1.f, P->Arsenal->GetAimAlpha());
    Aim = bNow ? Want : Glide(Aim, Want, Dt, BlendSpeed);
    if (FMath::Abs(Aim - Want) < .002f) Aim = Want;

    const FRotator Look = P->GetViewRotation();
    const float SideWant = FMath::Lerp(SideOffset, AimSideOffset, Aim), Wide = FMath::Abs(SideWant);
    const FVector Right = FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, FMath::Sign(SideWant), 0));
    // У стены справа плечо недоступно: опора поднимается над головой, иначе голова закрыла бы прицел. Место у плеча меряется всегда
    // на одной высоте, а не там, где опора сейчас, поэтому камера не прыгает вверх и вниз.
    const float Shoulder = FMath::Lerp(AimHeight, AimCrouchHeight, Low);
    float Tight = 0;
    if (Aim > .01f && Wide > 1) { const FVector Side(At.X, At.Y, Level + Shoulder); Tight = 1 - Reach(Side, Side + Right * Wide, ECC_Visibility) / Wide; }
    Shut = bNow ? Tight : Glide(Shut, Tight, Dt, RecoverSpeed);
    // Вверх: начало всегда внутри капсулы, там свободно.
    const float High = FMath::Lerp(FMath::Lerp(Height, CrouchHeight, Low), Shoulder, Aim * (1 - Shut)) + P->GetCameraShift().Z;
    const float Top = Level + High, Base = FMath::Min(float(At.Z) + Half - Radius, Top);
    const FVector Start(At.X, At.Y, Base);
    const float Rise = Ease(UpCut, Top - Base, Reach(Start, FVector(At.X, At.Y, Top), ECC_Visibility), Dt, bNow);
    Up = Base + Rise - float(At.Z);

    const FVector Crown(At.X, At.Y, Base + Rise);
    Aside = Ease(SideCut, Wide, Reach(Crown, Crown + Right * Wide, ECC_Visibility), Dt, bNow) * FMath::Sign(SideWant);

    const FVector Pivot = GetPivot(Look);
    const float Long = FMath::Lerp(Distance, AimDistance, Aim);
    Back = Ease(BackCut, Long, Retreat(Pivot, Look, Long), Dt, bNow);

    TargetArmLength = Back;
    SetWorldLocationAndRotation(Pivot, Look);
    Super::TickComponent(Dt, Type, Fn);
}
