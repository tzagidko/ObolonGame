#include "ObolonSlide.h"
#include "ObolonCharacter.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

UObolonSlideComponent::UObolonSlideComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

AObolonCharacter* UObolonSlideComponent::Me() const { return CastChecked<AObolonCharacter>(GetOwner()); }

void UObolonSlideComponent::BeginPlay()
{
    Super::BeginPlay();
    // Направление и скорость — до того, как CharacterMovement сдвинет капсулу в этом же кадре.
    Me()->GetCharacterMovement()->AddTickPrerequisiteComponent(this);
}

bool UObolonSlideComponent::CanStand() const
{
    const AObolonCharacter* Man = Me();
    const UCapsuleComponent* Body = Man->GetCapsuleComponent();
    const float Half = Man->GetDefaultHalfHeight();
    const FVector Feet = Man->GetActorLocation() - FVector(0, 0, Body->GetScaledCapsuleHalfHeight());
    return !GetWorld()->OverlapBlockingTestByChannel(Feet + FVector(0, 0, Half + 3), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Body->GetUnscaledCapsuleRadius() - 2, Half), FCollisionQueryParams(TEXT("ObolonSlide"), false, Man));
}

bool UObolonSlideComponent::TryStart()
{
    AObolonCharacter* Man = Me();
    UCharacterMovementComponent* M = Man->GetCharacterMovement();
    if (bActive) return true;
    if (!Man->Mount->IsOnFoot() || !M->IsMovingOnGround() || Man->bIsCrouched || Man->IsActing()) return Refuse(TEXT("сейчас нельзя"));
    const FVector Flat(M->Velocity.X, M->Velocity.Y, 0);
    if (!Man->IsSprinting() || Flat.Size() < M->MaxWalkSpeed * FullSpeed) return Refuse(TEXT("не на полном спринте"));
    Way = Flat.GetSafeNormal();
    Slope = M->CurrentFloor.HitResult.ImpactNormal.Z > .5 ? FVector(M->CurrentFloor.HitResult.ImpactNormal) : FVector::UpVector;
    if ((Slope | Way) < -.38) return Refuse(TEXT("слишком круто в гору"));
    // Впереди свободно на высоту сидящего. Наклон и ступенька — не помеха.
    const UCapsuleComponent* Body = Man->GetCapsuleComponent();
    const float Half = M->GetCrouchedHalfHeight() - 14, Wide = Body->GetScaledCapsuleRadius();
    const FVector Start = Man->GetActorLocation() + FVector(0, 0, Half + 32 - Body->GetScaledCapsuleHalfHeight());
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Way * Room, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(FMath::Min(Wide - 4, Half), Half), FCollisionQueryParams(TEXT("ObolonSlide"), false, Man))
        && Hit.ImpactNormal.Z < M->GetWalkableFloorZ()) return Refuse(TEXT("впереди стена"));
    Refusal = TEXT("");
    Speed = FMath::Min(float(Flat.Size()) + Push, MaxSpeed);
    Time = Stuck = Rise = 0;
    Ahead = 1000;
    bActive = true;
    // В приседе герой у края останавливается, а с разгона — съезжает с него.
    bOverEdge = M->bCanWalkOffLedgesWhenCrouching;
    M->bCanWalkOffLedgesWhenCrouching = true;
    Man->Crouch();
    Drive(); // компонент включится со следующего кадра, а капсула сдвинется уже в этом
    SetComponentTickEnabled(true);
    return true;
}

void UObolonSlideComponent::Drive()
{
    AObolonCharacter* Man = Me();
    UCharacterMovementComponent* M = Man->GetCharacterMovement();
    M->MaxWalkSpeed = M->MaxWalkSpeedCrouched = Speed;
    M->Velocity = FVector(Way.X * Speed, Way.Y * Speed, M->Velocity.Z);
    Man->AddMovementInput(Way, 1, true);
}

void UObolonSlideComponent::Release(bool bJump)
{
    AObolonCharacter* Man = Me();
    bActive = false;
    Rise = .2f;
    Man->GetCharacterMovement()->bCanWalkOffLedgesWhenCrouching = bOverEdge;
    if (bJump || !Man->WantsLow() || Man->GetCharacterMovement()->IsFalling()) Man->UnCrouch(); // под низким потолком CharacterMovement сам встанет позже
    Man->EndAction();
}

void UObolonSlideComponent::Stop()
{
    if (bActive) Release();
    Rise = 0;
    SetComponentTickEnabled(false);
}

void UObolonSlideComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* Man = Me();
    UCharacterMovementComponent* M = Man->GetCharacterMovement();
    if (!Man->Mount->IsOnFoot()) { Stop(); return; }
    if (!bActive)
    {
        if ((Rise -= Dt) <= 0) Stop();
        return;
    }
    Time += Dt;
    if (const FVector Floor = M->CurrentFloor.HitResult.ImpactNormal; M->IsMovingOnGround() && Floor.Z > .5) Slope = FMath::Lerp(Floor, Slope, double(FMath::Exp(-14 * Dt))).GetSafeNormal();
    const FVector Wish = Man->GetWish();
    // Чуть подруливает; назад — тормозит.
    if (!Wish.IsNearlyZero() && (Wish | Way) > .1)
    {
        const float Off = FMath::FindDeltaAngleDegrees(float(Way.Rotation().Yaw), float(Wish.Rotation().Yaw));
        Way = FRotator(0, FMath::Clamp(Off, -Steer * Dt, Steer * Dt), 0).RotateVector(Way);
    }
    const float Pull = -M->GetGravityZ() * float(Slope | Way); // под гору вес разгоняет, в гору держит
    Speed = FMath::Min(Speed + (Pull - Friction - ((Wish | Way) < -.3 ? Braking : 0)) * Dt, MaxSpeed);

    Stuck = Man->GetVelocity().Size2D() < Speed * .35f ? Stuck + Dt : 0;
    const bool bFalls = !M->IsMovingOnGround() && Time > .05f, bJump = Man->AsksJump() && Time > .15f;
    // Время вышло или просят прыжок, но над головой низко — скользит дальше, пока есть скорость.
    const bool bOver = (bJump || (Time >= Length && !Man->WantsLow())) && CanStand();
    if (bFalls || Stuck > .08f || Speed <= StopSpeed || bOver)
    {
        if (bFalls) Refusal = TEXT("земля кончилась"); // дальше летит с той же скоростью
        else if (Stuck > .08f) Refusal = TEXT("упёрся");
        Release(bJump && bOver);
        Man->AddMovementInput(Man->GetWish(), 1, true); // нажатое в этом кадре подкат уже отклонил
        return;
    }
    FHitResult Wall;
    const FVector Low = Man->GetActorLocation() - FVector(0, 0, Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 24);
    const FVector Along = FVector::VectorPlaneProject(Way, Slope).GetSafeNormal();
    Ahead = GetWorld()->LineTraceSingleByChannel(Wall, Low, Low + Along * 130, ECC_Pawn, FCollisionQueryParams(TEXT("ObolonSlide"), false, Man)) ? float(Wall.Distance) : 1000;
    Drive();
}
