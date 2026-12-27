// Брошенная сигарета: полёт, ровно один пункт урона, отскоки и окурок (этап 7.15). Описание: Docs/Smoking/Smoking.md.
#include "ObolonSmoking.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonInteract.h"
#include "ObolonWeapon.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectIterator.h"

// ---------------------------------------------------------------- Настройка

UObolonCigaretteThrowSettings::UObolonCigaretteThrowSettings()
{
    using S = EObolonSurface;
    auto Row = [this](S Kind, float Bounce, float Smoulder, int32 Ash)
    {
        FObolonCigaretteSurface& R = Surfaces.Add(Kind);
        R.Bounce = Bounce;
        R.Smoulder = Smoulder;
        R.Ash = Ash;
    };
    Row(S::Concrete, .3f, 14, 3);
    Row(S::Asphalt, .32f, 16, 3);
    Row(S::Metal, .22f, 11, 2);
    Row(S::Wood, .26f, 13, 2);
    Row(S::Glass, .3f, 12, 2);
    Row(S::Ground, .04f, 9, 7);
    Row(S::Sand, 0, 5, 6);
    Row(S::Water, 0, 0, 0);
    Row(S::Cloth, .08f, 10, 2);
    Row(S::Flesh, .12f, 12, 4);
    Row(S::Armor, .2f, 12, 4);
    Snow.Bounce = 0;
    Snow.Smoulder = 1.2f;
    Snow.Ash = 1;
}

const UObolonCigaretteThrowSettings& UObolonCigaretteThrowSettings::Get()
{
    static TWeakObjectPtr<UObolonCigaretteThrowSettings> Found;
    static bool bAsked = false;
    if (!Found.IsValid() && !bAsked)
    {
        bAsked = true;
        Found = LoadObject<UObolonCigaretteThrowSettings>(nullptr, TEXT("/Game/Obolon/Smoking/DA_CigaretteThrowSettings.DA_CigaretteThrowSettings"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (Found.IsValid()) Found->AddToRoot(); // один на игру
    }
    return Found.IsValid() ? *Found.Get() : *GetDefault<UObolonCigaretteThrowSettings>();
}

const FObolonCigaretteSurface& UObolonCigaretteThrowSettings::Of(EObolonSurface Surface) const
{
    static const FObolonCigaretteSurface Usual;
    const FObolonCigaretteSurface* S = Surfaces.Find(Surface);
    return S ? *S : Usual;
}

// ---------------------------------------------------------------- Сигарета

AObolonCigaretteProjectile::AObolonCigaretteProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetSphereRadius(1.2f);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    // Летит как взгляд и пули: всё, что их держит, держит и её. Тела людей проверяются точно, по костям, а не капсулой.
    Body->SetCollisionObjectType(ECC_Visibility);
    Body->SetCollisionResponseToAllChannels(ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Body->SetGenerateOverlapEvents(false);
    Body->SetCanEverAffectNavigation(false);
    ObolonUse::Mark(Body, false);
    Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Model"));
    Ember = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ember"));
    Model->SetupAttachment(Body);
    Ember->SetupAttachment(Model);
    for (UStaticMeshComponent* C : {Model.Get(), Ember.Get()})
    {
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(false);
    }
    Smoke = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Smoke"));
    Smoke->SetupAttachment(Ember);
    Smoke->SetAutoActivate(false);
    Smoke->SetUsingAbsoluteRotation(true); // дым идёт вверх, как бы сигарета ни лежала
    Smoke->SetUsingAbsoluteScale(true);
    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
    Movement->UpdatedComponent = Body;
    Movement->bInitialVelocityInLocalSpace = false;
    Movement->bShouldBounce = true;
    Movement->bRotationFollowsVelocity = false;
    Movement->BounceVelocityStopSimulatingThreshold = 1;
    Movement->ProjectileGravityScale = 1;
}

AObolonCigaretteProjectile* AObolonCigaretteProjectile::Launch(AObolonCharacter* By, const FTransform& At, const FVector& Velocity, float Burnt, bool bBurning)
{
    UWorld* World = By ? By->GetWorld() : nullptr;
    if (!World) return nullptr;
    const auto& Set = UObolonCigaretteThrowSettings::Get();
    // Старые окурки уступают место новым.
    TArray<AObolonCigaretteProjectile*> Old;
    for (TActorIterator<AObolonCigaretteProjectile> It(World); It; ++It) Old.Add(*It);
    Old.Sort([](const AObolonCigaretteProjectile& A, const AObolonCigaretteProjectile& B) { return A.Age > B.Age; });
    for (int32 I = 0; I <= Old.Num() - Set.MaxButts; ++I) Old[I]->Destroy();

    UClass* Class = Set.Projectile.LoadSynchronous();
    const FTransform Place(At.GetRotation(), At.GetLocation());
    auto* C = World->SpawnActorDeferred<AObolonCigaretteProjectile>(Class ? Class : StaticClass(), Place, By, By, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    C->By = By;
    C->Damage = Set.Damage;
    C->bIsBurning = bBurning;
    C->Smoked = Burnt;
    C->Movement->Velocity = Velocity;
    C->FinishSpawning(Place, true);
    return C;
}

void AObolonCigaretteProjectile::BeginPlay()
{
    Super::BeginPlay();
    const TCHAR* Folder = TEXT("/Game/Obolon/Interiors/Smoking/");
    auto Mesh = [Folder](const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), Folder, Name, Name)); };
    const bool bButt = Smoked > .55f;
    Model->SetStaticMesh(Mesh(bButt ? TEXT("SM_Cig_Butt") : TEXT("SM_Cigarette")));
    Ember->SetStaticMesh(Mesh(TEXT("SM_Cig_Ember")));
    Model->SetRelativeScale3D(FVector(bButt ? 1.3 - .45 * Smoked : 1 - .52 * Smoked, 1, 1));
    Ember->SetRelativeLocation(FVector(bButt ? 4.3 : 8.1, 0, bButt ? .5 : 0));
    Ember->SetVisibility(bIsBurning);
    if (UNiagaraSystem* S = UObolonCigaretteThrowSettings::Get().Smoke.LoadSynchronous())
    {
        Smoke->SetAsset(S);
        if (bIsBurning) Smoke->Activate(true);
    }
    // У руки она никого не бьёт: бросивший и то, что на нём висит, для неё не существует.
    if (AObolonCharacter* P = By.Get()) Body->IgnoreActorWhenMoving(P, true);
    Body->OnComponentHit.AddDynamic(this, &AObolonCigaretteProjectile::HitThing);
    Movement->OnProjectileBounce.AddDynamic(this, &AObolonCigaretteProjectile::Bounced);
    Movement->OnProjectileStop.AddDynamic(this, &AObolonCigaretteProjectile::Stopped);
    Was = Start = GetActorLocation();
    Spin = FMath::FRandRange(500.f, 900.f) * (FMath::RandBool() ? 1 : -1);
    SetLifeSpan(UObolonCigaretteThrowSettings::Get().ButtLifeMax + 20); // не долетела никуда
}

FHitResult AObolonCigaretteProjectile::Look(const FHitResult& Hit) const
{
    // Покрытие видно только точному лучу: сдвиг шара не говорит, какой это треугольник.
    FCollisionQueryParams Q(TEXT("ObolonCigaretteLook"), true, this);
    Q.bReturnPhysicalMaterial = true;
    Q.bReturnFaceIndex = true;
    if (By.IsValid()) Q.AddIgnoredActor(By.Get());
    FHitResult Fine;
    const FVector N = Hit.ImpactNormal * 5;
    return GetWorld()->LineTraceSingleByChannel(Fine, Hit.ImpactPoint + N, Hit.ImpactPoint - N, ECC_Visibility, Q) ? Fine : Hit;
}

FString AObolonCigaretteProjectile::NameOf(const FHitResult& Hit)
{
    const auto* C = Cast<UStaticMeshComponent>(Hit.GetComponent());
    return C && C->GetStaticMesh() ? C->GetStaticMesh()->GetName() : FString();
}

bool AObolonCigaretteProjectile::FindAshtray(const FHitResult& Hit, FVector& Out)
{
    // Пепельница столкновений не имеет и стоит в общем списке мелочей квартала: ищется по модели. Бросок бывает редко.
    const UWorld* World = Hit.GetComponent() ? Hit.GetComponent()->GetWorld() : nullptr;
    if (!World || Hit.ImpactNormal.Z < .5) return false;
    for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
    {
        const UStaticMeshComponent* C = *It;
        if (C->GetWorld() != World || !C->GetStaticMesh() || !C->IsRegistered() || !C->GetStaticMesh()->GetName().Contains(TEXT("Ashtray"))) continue;
        const auto* Many = Cast<UInstancedStaticMeshComponent>(C);
        for (int32 I = 0; I < (Many ? Many->GetInstanceCount() : 1); ++I)
        {
            FTransform T = C->GetComponentTransform();
            if (Many) Many->GetInstanceTransform(I, T, true);
            const FVector Off = Hit.ImpactPoint - T.GetLocation();
            if (Off.SizeSquared2D() > 81 || FMath::Abs(Off.Z) > 7) continue;
            Out = T.GetLocation() + FVector(Off.X * .3, Off.Y * .3, 1.4);
            return true;
        }
    }
    return false;
}

void AObolonCigaretteProjectile::HitThing(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult& Hit)
{
    if (bRest) return;
    const FVector Velocity = Movement->Velocity.IsNearlyZero() ? GetActorLocation() - Was : Movement->Velocity;
    if (!bHasDealtDamage && Other && Other != By.Get() && UObolonCombatComponent::Of(Other)) { Strike(Other, Hit, Velocity); return; }
    bHasDealtDamage = true; // первое столкновение позади: рикошетом она уже никого не ранит
    const FHitResult Fine = Look(Hit);
    const auto& Set = UObolonCigaretteThrowSettings::Get();
    Surface = AObolonFx::SurfaceOf(Fine);
    const UPrimitiveComponent* C = Fine.GetComponent();
    const UMaterialInterface* M = C ? C->GetMaterial(0) : nullptr;
    const bool bSnow = M && M->GetName().Contains(TEXT("Snow"));
    const FObolonCigaretteSurface& Kind = bSnow ? Set.Snow : Set.Of(Surface);
    Bounce = Kind.Bounce;
    if (!Knocks) First = Hit.ImpactPoint;
    if (++Knocks == 1) Fire = FMath::Min(Fire, Age + Kind.Smoulder * FMath::FRandRange(.85f, 1.15f));
    AObolonFx* Fx = AObolonFx::Get(this);
    const FVector At = Hit.ImpactPoint;
    if (Surface == EObolonSurface::Water)
    {
        // Вода гасит сразу: тихое шипение и клуб пара.
        if (bIsBurning) { ObolonState::Play(this, TEXT("SmokeHiss"), .5f); for (int32 I = 0; I < 3; ++I) Fx->Haze(At, FMath::VRand() * 8, 6, .7f, 30, .5f); }
        Extinguish();
        Settle(At, FVector::UpVector);
        return;
    }
    if (Knocks <= 3)
    {
        ObolonState::Play(this, TEXT("SmokeTap"), FMath::Clamp(float(Velocity.Size()) / 900, .12f, .45f));
        if (bIsBurning) Fx->Sparks(At + Hit.ImpactNormal, Hit.ImpactNormal * 90, Kind.Ash);
    }
    // Пепельница и урна: внутри и остаётся.
    const FString Name = NameOf(Fine);
    if (FVector Bowl; FindAshtray(Hit, Bowl)) { bInside = true; Fire = FMath::Min(Fire, Age + 6); Settle(Bowl, FVector::UpVector); }
    else if (Hit.ImpactNormal.Z > .6 && (Name.Contains(TEXT("Bin_")) || Name.Contains(TEXT("Dumpster")) || Name.Contains(TEXT("WasteArea")))) { bInside = true; Settle(At, FVector::UpVector); Extinguish(); SetActorHiddenInGame(true); }
}

void AObolonCigaretteProjectile::Bounced(const FHitResult& Hit, const FVector& Before)
{
    if (bRest) return;
    const FVector N = Hit.ImpactNormal, Across = N * (Before | N), Along = Before - Across;
    Movement->Velocity = Along * (N.Z > .6 ? .26 : .5) - Across * Bounce;
    // Лёгкая: по земле почти не катится и за предел броска не выезжает.
    const double Most = UObolonCigaretteThrowSettings::Get().MaxThrowDistance, Far = FVector::Dist2D(Hit.ImpactPoint, Start);
    if (N.Z > .6 && FVector::Dist2D(First, Start) <= Most + 5 && Far + Movement->Velocity.Size2D() * .16 > Most) Movement->Velocity *= FVector(.1, .1, .6);
    Spin *= .5f;
    if (N.Z > .6 && (Movement->Velocity.Size() < 60 || Knocks > 6)) Settle(Hit.ImpactPoint, N);
}

void AObolonCigaretteProjectile::Stopped(const FHitResult& Hit) { if (!bRest) Settle(Hit.ImpactPoint, Hit.ImpactNormal.IsNearlyZero() ? FVector::UpVector : FVector(Hit.ImpactNormal)); }

// Ровно Damage, один раз: вид урона Fixed не знает ни брони, ни зон, ни блока.
void AObolonCigaretteProjectile::Strike(AActor* Target, const FHitResult& Hit, const FVector& Velocity)
{
    if (bHasDealtDamage) return;
    bHasDealtDamage = true;
    Struck = Target;
    FObolonStrike S;
    S.Damage = Damage;
    S.Kind = EObolonDamageKind::Fixed;
    S.Hit = Hit;
    S.Direction = Velocity.GetSafeNormal();
    S.SourceID = TEXT("Cigarette");
    S.Bleed = 0;
    AObolonCharacter* P = By.Get();
    First = Hit.ImpactPoint;
    Dealt = ObolonCombat::Deliver(Target, S, P);
    const UObolonCombatComponent* C = UObolonCombatComponent::Of(Target);
    if (P && Dealt > 0) P->Arsenal->MarkHit(false, C && C->IsDead());
    Surface = EObolonSurface::Flesh;
    Fire = FMath::Min(Fire, Age + UObolonCigaretteThrowSettings::Get().Of(Surface).Smoulder);
    if (bIsBurning) AObolonFx::Get(this)->Sparks(Hit.ImpactPoint, Hit.ImpactNormal * 110, 7);
    ObolonState::Play(this, TEXT("SmokeTap"), .4f);
    ++Knocks;
    Bounce = .12f;
    Spin *= .5f;
    // Отскочила и падает под ноги.
    Movement->Velocity = Hit.ImpactNormal * 45 + FVector(0, 0, 30);
    Body->IgnoreActorWhenMoving(Target, true);
}

void AObolonCigaretteProjectile::Settle(const FVector& At, const FVector& Normal)
{
    if (bRest) return;
    bRest = true;
    Location = bIsBurning ? EObolonCigaretteLocation::OnGround : EObolonCigaretteLocation::Extinguished;
    Movement->StopMovementImmediately();
    Movement->Deactivate();
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const bool bButt = Smoked > .55f;
    const FVector Along = FVector::VectorPlaneProject(Model->GetForwardVector(), Normal).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    SetActorLocationAndRotation(At, FRotationMatrix::MakeFromZX(Normal, Along).ToQuat());
    Model->SetRelativeLocationAndRotation(FVector(0, 0, bButt ? 0 : .42), FQuat::Identity);
    const auto& Set = UObolonCigaretteThrowSettings::Get();
    Life = FMath::FRandRange(Set.ButtLifeMin, Set.ButtLifeMax);
    SetLifeSpan(Life);
}

void AObolonCigaretteProjectile::Extinguish()
{
    if (!bIsBurning) return;
    bIsBurning = false;
    Ember->SetVisibility(false);
    Smoke->Deactivate();
    if (bRest) Location = EObolonCigaretteLocation::Extinguished;
}

void AObolonCigaretteProjectile::Tick(float Dt)
{
    Super::Tick(Dt);
    Age += Dt;
    const FVector Now = GetActorLocation();
    if (!bRest)
    {
        Model->AddLocalRotation(FRotator(Spin * Dt, Spin * .35f * Dt, 0));
        // Люди — по костям, на том отрезке, который она пролетела за кадр.
        if (FHitResult Man; !bHasDealtDamage && !Now.Equals(Was, .01) && UObolonSmokingComponent::HitsMan(GetWorld(), Was, Now, By.Get(), Man))
        {
            SetActorLocation(Man.Location + Man.ImpactNormal * 2);
            Strike(Man.GetActor(), Man, Now - Was);
        }
        if (Now.Z < -100000) { Destroy(); return; }
    }
    Was = GetActorLocation();
    if (!bIsBurning) return;
    if (Age >= Fire) { Extinguish(); return; }
    // Уголёк гаснет постепенно.
    const float Left = Fire < 900 ? FMath::Clamp((Fire - Age) / 6, 0.f, 1.f) : 1;
    Ember->SetRelativeScale3D(FVector(1, .4 + .6 * Left, .4 + .6 * Left));
}
