#include "ObolonRoll.h"
#include "ObolonCharacter.h"
#include "ObolonMotion.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonWeapon.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
constexpr float RollFree = 1.f, RollEnd = 1.5f; // секунды клипа: ноги снова на земле, можно бежать; клип кончился
/** На сколько таз в клипе уходит вперёд от начала, см, каждые 0,1 с. Капсула едет вместе с ним. */
constexpr float RollPath[] = {-11, -2, 20, 63, 106, 141, 164, 175, 190, 208, 225, 239, 248, 252, 254, 255};
float RollPathAt(float T)
{
    const float X = FMath::Clamp(T, 0.f, 1.499f) * 10;
    const int32 I = FMath::FloorToInt(X);
    return FMath::CubicInterp(RollPath[I], (RollPath[I + 1] - RollPath[FMath::Max(0, I - 1)]) / 2, RollPath[I + 1], (RollPath[FMath::Min(15, I + 2)] - RollPath[I]) / 2, X - I);
}
}

UObolonRollComponent::UObolonRollComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

AObolonCharacter* UObolonRollComponent::Me() const { return CastChecked<AObolonCharacter>(GetOwner()); }

void UObolonRollComponent::BeginPlay()
{
    Super::BeginPlay();
    // Направление и скорость — до того, как CharacterMovement сдвинет капсулу в этом же кадре.
    Me()->GetCharacterMovement()->AddTickPrerequisiteComponent(this);
}

bool UObolonRollComponent::TryStart(const FVector& Velocity)
{
    AObolonCharacter* Man = Me();
    if (bActive || !IsAsked()) return false;
    Forget(); // одна просьба — одно приземление
    if (Velocity.Z > -MinFall) return Refuse(TEXT("невысоко"));
    if (!Man->Mount->IsOnFoot() || !Man->GetFigure() || !Man->GetFigure()->IsSkinned() || !Man->Motion->Get(EObolonMotion::Roll)) return Refuse(TEXT("сейчас нельзя"));
    const FVector Flat(Velocity.X, Velocity.Y, 0), Wish = Man->GetWish();
    Way = Flat.Size() > 120 ? Flat.GetSafeNormal() : !Wish.IsNearlyZero() ? Wish : Man->GetActorForwardVector().GetSafeNormal2D();
    // Впереди свободно на высоту свёрнутого тела. Наклон и ступенька — не помеха.
    const UCapsuleComponent* Body = Man->GetCapsuleComponent();
    const float Half = Man->GetCharacterMovement()->GetCrouchedHalfHeight() - 14, Wide = Body->GetScaledCapsuleRadius();
    const FVector Start = Man->GetActorLocation() + FVector(0, 0, Half + 32 - Body->GetScaledCapsuleHalfHeight());
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Way * Room, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(FMath::Min(Wide - 4, Half), Half), FCollisionQueryParams(TEXT("ObolonRoll"), false, Man))
        && Hit.ImpactNormal.Z < Man->GetCharacterMovement()->GetWalkableFloorZ()) return Refuse(TEXT("впереди стена"));
    Refusal = TEXT("");
    Man->ReleaseFire();
    Man->Arsenal->CancelReload();
    Man->Arsenal->SetBlocked(TEXT("Roll"), true);
    Entry = Speed = FMath::Clamp(float(Flat.Size()), MinSpeed, MaxSpeed);
    Slope = FVector::UpVector;
    Time = Stuck = Fade = 0;
    bActive = true;
    // В приседе герой у края останавливается, а с разгона в кувырке — падает.
    bOverEdge = Man->GetCharacterMovement()->bCanWalkOffLedgesWhenCrouching;
    Man->GetCharacterMovement()->bCanWalkOffLedgesWhenCrouching = true;
    Man->Crouch();
    SetComponentTickEnabled(true);
    return true;
}

void UObolonRollComponent::Release()
{
    AObolonCharacter* Man = Me();
    bActive = false;
    Fade = 1;
    Man->Arsenal->SetBlocked(TEXT("Roll"), false);
    Man->GetCharacterMovement()->bCanWalkOffLedgesWhenCrouching = bOverEdge;
    if (!Man->WantsLow() || Man->GetCharacterMovement()->IsFalling()) Man->UnCrouch(); // под низким потолком CharacterMovement сам встанет позже
    Man->TakeFeet();
    Man->EndAction();
}

void UObolonRollComponent::Stop()
{
    if (!bActive && Fade <= 0) return;
    if (bActive) Release();
    Fade = 0;
    SetComponentTickEnabled(false);
    if (UObolonRiderFigure* F = Me()->GetFigure()) F->Clip = FObolonBodyClip();
}

void UObolonRollComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* Man = Me();
    UCharacterMovementComponent* M = Man->GetCharacterMovement();
    if (!Man->Mount->IsOnFoot()) { Stop(); return; }
    const float Before = Time;
    Time = FMath::Min(Time + Dt * Rate, RollEnd);
    if (const FVector Floor = M->CurrentFloor.HitResult.ImpactNormal; M->IsMovingOnGround() && Floor.Z > .5) Slope = FMath::Lerp(Floor, Slope, double(FMath::Exp(-14 * Dt))).GetSafeNormal();
    if (!bActive)
    {
        Fade -= Dt / FMath::Max(.02f, FadeTime);
        if (Fade <= 0) { Fade = .001f; Stop(); return; }
        Pose(FMath::SmoothStep(0.f, 1.f, Fade));
        return;
    }
    // Спина и плечо касаются земли, потом встают ступни.
    const FVector Under = Man->GetActorLocation() - FVector(0, 0, Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (Before < .5f && Time >= .5f) Man->PlayStep(.25f, &Under);
    if (Before < .94f && Time >= .94f) Man->PlayStep(.35f, &Under);
    // Упёрся — не толкается в стену до конца клипа, а поднимается.
    Stuck = Man->GetVelocity().Size2D() < Speed * .3f ? Stuck + Dt : 0;
    if (Time >= RollFree || !M->IsMovingOnGround() && Time > .05f * Rate || Stuck > .1f)
    {
        if (Stuck > .1f) Refusal = TEXT("упёрся");
        else if (!M->IsMovingOnGround()) Refusal = TEXT("земля кончилась"); // дальше летит с той же скоростью
        Release();
        Man->AddMovementInput(Man->GetWish(), 1, true); // нажатое в этом кадре кувырок уже отклонил
        Pose(1);
        return;
    }
    // На спине чуть медленнее, к выходу скорость возвращается: импульс один, от приземления.
    Speed = Entry * (1 - .34f * FMath::Square(FMath::Sin(UE_PI * FMath::Clamp(Time / RollFree, 0.f, 1.f))));
    M->MaxWalkSpeed = M->MaxWalkSpeedCrouched = Speed;
    M->Velocity = FVector(Way.X * Speed, Way.Y * Speed, M->Velocity.Z);
    Man->AddMovementInput(Way, 1, true);
    Man->TurnBody(FMath::FindDeltaAngleDegrees(float(Man->GetActorRotation().Yaw), float(Way.Rotation().Yaw)) * (1 - FMath::Exp(-20 * Dt)));
    Pose(FMath::SmoothStep(0.f, .12f, Time));
}

void UObolonRollComponent::Pose(float Weight)
{
    const AObolonCharacter* Man = Me();
    const float Half = Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FObolonBodyClip& C = Man->GetFigure()->Clip;
    C.Motion = Man->Motion->Get(EObolonMotion::Roll);
    C.Time = Time;
    C.bArmed = Man->HoldsThing();
    C.Weight = Weight;
    C.bSteps = !bActive;
    const FVector Feet = Man->GetActorLocation() - FVector(0, 0, Half);
    const FQuat Lie = FQuat::FindBetweenNormals(FVector::UpVector, Slope);
    C.At = FTransform(Lie * FRotator(0, Way.Rotation().Yaw - 90, 0).Quaternion(), Feet - Lie.RotateVector(Way * RollPathAt(Time)));
    C.Pull[0] = C.Pull[1] = 0;
    C.Floor = FPlane(Feet, Slope);
}
