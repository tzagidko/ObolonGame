#include "ObolonCharge.h"
#include "ObolonCombat.h"
#include "ObolonFx.h"
#include "ObolonMountable.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Components/SphereComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "TimerManager.h"

AObolonCharge::AObolonCharge()
{
    PrimaryActorTick.bCanEverTick = false;
    Ball = CreateDefaultSubobject<USphereComponent>(TEXT("Ball"));
    SetRootComponent(Ball);
    Ball->SetSphereRadius(5);
    // Отскакивает от мира, но пули, камеру и ноги не держит.
    Ball->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Ball->SetCollisionObjectType(ECC_WorldDynamic);
    Ball->SetCollisionResponseToAllChannels(ECR_Ignore);
    Ball->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Ball->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
    Ball->SetCanEverAffectNavigation(false);
    Model = CreateDefaultSubobject<USceneComponent>(TEXT("Model"));
    Model->SetupAttachment(Ball);
    Flight = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Flight"));
    Flight->bShouldBounce = true;
    Flight->Bounciness = .32f;
    Flight->Friction = .45f;
    Flight->BounceVelocityStopSimulatingThreshold = 35;
    Flight->bAutoActivate = false;
}

AObolonCharge* AObolonCharge::Launch(APawn* By, const UObolonWeapon& W, float InDamage, const FVector& Chest, const FVector& Hand, const FVector& Dir)
{
    UWorld* World = By->GetWorld();
    FCollisionQueryParams Q(TEXT("ObolonCharge"), true, By);
    FTransform At;
    FHitResult Hit;
    const bool bPlace = W.Attack == EObolonAttack::Place;
    if (bPlace)
    {
        // На стену или пол, куда смотрит герой; иначе — под ноги перед собой.
        const FVector Ahead = Chest + Dir * 170;
        const bool bSurface = World->LineTraceSingleByChannel(Hit, Chest, Ahead, ECC_Visibility, Q) || World->LineTraceSingleByChannel(Hit, Ahead, Ahead - FVector(0, 0, 260), ECC_Visibility, Q);
        if (!bSurface || Hit.bStartPenetrating || !Hit.GetActor() || Hit.GetActor()->FindComponentByClass<UObolonStats>() || Cast<IObolonMountable>(Hit.GetActor())) return nullptr;
        At = FTransform(FRotationMatrix::MakeFromZX(Hit.ImpactNormal, FMath::Abs(Hit.ImpactNormal.Z) > .9f ? Dir : FVector::UpVector).ToQuat(), Hit.ImpactPoint + Hit.ImpactNormal * 3);
    }
    else
    {
        // Рука могла оказаться за тонкой стеной: тогда граната вылетает перед ней.
        const FVector From = World->SweepSingleByChannel(Hit, Chest, Hand, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6), Q) ? FVector(Hit.Location) : Hand;
        At = FTransform(Dir.Rotation(), From);
    }
    AObolonCharge* C = World->SpawnActorDeferred<AObolonCharge>(StaticClass(), At, By, By, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!C) return nullptr;
    C->Weapon = &W;
    C->Damage = InDamage;
    C->Ball->IgnoreActorWhenMoving(By, true);
    C->FinishSpawning(At);
    W.Show(C->Model);
    if (!bPlace)
    {
        C->Flight->SetUpdatedComponent(C->Ball);
        C->Flight->Velocity = (Dir + FVector(0, 0, .22f)).GetSafeNormal() * W.ThrowSpeed + By->GetVelocity() * .5f;
        C->Flight->Activate();
    }
    World->GetTimerManager().SetTimer(C->Timer, C, &AObolonCharge::Explode, W.Fuse, false);
    return C;
}

float AObolonCharge::GetFuseLeft() const { return FMath::Max(0.f, GetWorldTimerManager().GetTimerRemaining(Timer)); }

float AObolonCharge::Falloff(float Damage, float Distance, float Inner, float Outer)
{
    if (Distance <= Inner) return Damage;
    return Distance >= Outer ? 0 : Damage * (1 - (Distance - Inner) / FMath::Max(1.f, Outer - Inner));
}

void AObolonCharge::Explode()
{
    if (bDone || !Weapon) return;
    bDone = true;
    GetWorldTimerManager().ClearTimer(Timer);
    const FVector At = GetActorLocation() + GetActorUpVector() * 6;
    TArray<FOverlapResult> Near;
    GetWorld()->OverlapMultiByObjectType(Near, At, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(Weapon->BlastRadius));
    TSet<AActor*> Done;
    for (const FOverlapResult& O : Near)
    {
        AActor* A = O.GetActor();
        if (!A || Done.Contains(A) || !A->FindComponentByClass<UObolonStats>()) continue;
        Done.Add(A);
        const IObolonMountable* M = Cast<IObolonMountable>(A);
        if (M && M->GetKind() == EObolonMountKind::Horse) continue;
        // До тела — ближайшая видимая точка. Всё закрыто укрытием — урона нет.
        FCollisionQueryParams Q(TEXT("ObolonBlast"), true, this);
        Q.AddIgnoredActor(A);
        FVector Middle, Extent;
        A->GetActorBounds(true, Middle, Extent);
        float Best = UE_MAX_FLT;
        FVector Point = Middle;
        for (float Up : {0.f, .8f, -.7f})
        {
            const FVector To = Middle + FVector(0, 0, Extent.Z * Up);
            if (GetWorld()->SweepTestByChannel(At, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(2), Q)) continue;
            const FBox Body(Middle - Extent, Middle + Extent);
            const float D = FMath::Sqrt(Body.ComputeSquaredDistanceToPoint(At));
            if (D < Best) { Best = D; Point = To; }
        }
        FObolonStrike S;
        S.Base = Best < UE_MAX_FLT ? Falloff(Damage, Best, Weapon->BlastInner, Weapon->BlastRadius) : 0;
        if (S.Base <= 0) continue;
        S.Harm = EObolonHarm::Blast;
        S.bZoned = false;
        S.Dir = (Middle - At).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
        S.Hit.ImpactPoint = Point;
        S.Bleed = Weapon->Bleed;
        Hurt += UObolonCombatComponent::Strike(A, S, GetInstigatorController(), GetInstigator()).Lost > 0;
    }
    AObolonFx::Get(this)->Blast(At, Weapon->BlastRadius, Weapon->BlastSound);
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    Flight->StopMovementImmediately();
    SetLifeSpan(.2f);
}

void AObolonCharge::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(Timer);
    Super::EndPlay(Reason);
}
