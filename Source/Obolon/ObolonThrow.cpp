#include "ObolonThrow.h"
#include "ObolonFace.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonInteract.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace { constexpr float BallRadius = 4, Slice = 1.f / 60; }

AObolonThrown::AObolonThrown()
{
    PrimaryActorTick.bCanEverTick = true;
    Zone = CreateDefaultSubobject<USphereComponent>(TEXT("Zone"));
    SetRootComponent(Zone);
    Zone->SetSphereRadius(16);
    Zone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Zone->SetCollisionResponseToAllChannels(ECR_Ignore);
    Zone->SetCanEverAffectNavigation(false);
    ObolonUse::Mark(Zone, false);
    Model = CreateDefaultSubobject<UObolonWeaponDisplayComponent>(TEXT("Model"));
    Model->SetupAttachment(Zone);
}

AObolonThrown* AObolonThrown::Launch(UObolonWeapon* Weapon, AActor* By, const FVector& At, const FVector& Velocity)
{
    UWorld* World = By ? By->GetWorld() : nullptr;
    if (!World || !Weapon) return nullptr;
    AObolonThrown* T = World->SpawnActorDeferred<AObolonThrown>(StaticClass(), FTransform(At), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    T->Weapon = Weapon;
    T->By = By;
    T->Velocity = Velocity;
    T->FinishSpawning(FTransform(FRotator(0, By->GetActorRotation().Yaw, 0), At), true);
    FObolonWeaponInstance I;
    I.WeaponID = Weapon->GetWeaponID();
    I.InstanceID = FGuid::NewGuid();
    T->Model->Show(I);
    return T;
}

bool AObolonThrown::Step(const UWorld* World, FVector& At, FVector& Velocity, float Dt, float Bounce, const AActor* Ignore, FHitResult* Out)
{
    Velocity.Z -= 980 * Dt;
    FCollisionQueryParams Q(TEXT("ObolonThrown"), false, Ignore);
    Q.bReturnPhysicalMaterial = Out != nullptr;
    FHitResult Hit;
    const FVector To = At + Velocity * Dt;
    if (!World->SweepSingleByChannel(Hit, At, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(BallRadius), Q)) { At = To; return false; }
    if (Out) *Out = Hit;
    if (Hit.bStartPenetrating) { At += Hit.Normal * (Hit.PenetrationDepth + .5f); Velocity *= .3; return Velocity.Size() < 30; }
    At = Hit.Location + Hit.ImpactNormal * .3f;
    // Отскок: поперёк гасится, вдоль трётся.
    const FVector N = Hit.ImpactNormal, Across = N * (Velocity | N), Along = Velocity - Across;
    Velocity = Along * .72 - Across * Bounce;
    return N.Z > .6 && Velocity.Size() < 55;
}

float AObolonThrown::GetRadius() const { return Weapon ? Weapon->Throw.Radius : 0; }
bool AObolonThrown::IsDanger() const { return !bSpent && Weapon && (Weapon->Throw.Effect == EObolonThrowEffect::Blast || Weapon->Throw.Effect == EObolonThrowEffect::Flash); }

void AObolonThrown::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!Weapon || bSpent) return;
    Age += Dt;
    if (!bRest)
    {
        FVector At = GetActorLocation();
        const bool bSticky = Weapon->Throw.Effect == EObolonThrowEffect::Remote;
        for (float Left = FMath::Min(Dt, .1f); Left > 0 && !bRest; Left -= Slice)
        {
            FHitResult Hit;
            const double Fast = Velocity.Size();
            bRest = Step(GetWorld(), At, Velocity, FMath::Min(Left, Slice), Weapon->Throw.Bounce, By.Get(), &Hit);
            if (!Hit.bBlockingHit) continue;
            if (bSticky)
            {
                // Заряд прилипает там, где коснулся.
                bRest = true;
                At = Hit.ImpactPoint;
                SetActorRotation(FRotationMatrix::MakeFromZX(Hit.ImpactNormal, GetActorForwardVector()).ToQuat());
            }
            if (Weapon->Throw.bBreaks && Fast > 260)
            {
                // Стекло: один громкий звон и осколки. Подбирать нечего.
                bSpent = bRest = true;
                AObolonFx* Fx = AObolonFx::Get(this);
                Fx->Knock(EObolonSurface::Glass, At, .8f);
                Fx->Play(ObolonState::Sound(TEXT("BottleSmash")), At, 1);
                ObolonNoise::Make(By.Get(), At, Weapon->Noise, TEXT("Glass"));
                SetActorLocation(At);
                SetActorHiddenInGame(true);
                SetLifeSpan(.5f);
                return;
            }
            if (Fast > 120 && Knocks++ < 6)
            {
                AObolonFx::Get(this)->Knock(AObolonFx::SurfaceOf(Hit), At, FMath::Clamp(float(Fast) / 900, .15f, .8f));
                // Банка гремит нарочно: ею отвлекают. Стекло слышно дальше всего.
                const bool bGlass = AObolonFx::SurfaceOf(Hit) == EObolonSurface::Glass;
                ObolonNoise::Make(By.Get(), At, bGlass ? 80 : Weapon->Throw.Effect == EObolonThrowEffect::None ? Weapon->Noise : 25, bGlass ? TEXT("Glass") : TEXT("Thrown"));
                if (Weapon->Throw.Effect == EObolonThrowEffect::None && Weapon->SoundSet) AObolonFx::Get(this)->Play(Weapon->SoundSet->Shot, At, FMath::Clamp(float(Fast) / 900, .3f, 1.f));
            }
        }
        SetActorLocation(At);
        if (!bRest) AddActorLocalRotation(FRotator(-520 * Dt, 0, 160 * Dt));
        if (At.Z < -100000) { Destroy(); return; }
    }
    // Банка никуда не срабатывает: полежит, и её можно забрать.
    if (Weapon->Throw.Effect == EObolonThrowEffect::None) { if (bRest && GetLifeSpan() <= 0) SetLifeSpan(180); return; }
    if (Weapon->Throw.Effect != EObolonThrowEffect::Remote && Age >= Weapon->Throw.Delay) Detonate();
}

void AObolonThrown::Detonate()
{
    if (bSpent || !Weapon) return;
    bSpent = true;
    const FObolonThrowStats& T = Weapon->Throw;
    const FVector At = GetActorLocation() + FVector(0, 0, 6);
    AObolonFx* Fx = AObolonFx::Get(this);
    if (Weapon->SoundSet) Fx->Play(Weapon->SoundSet->Shot, At, 1);
    ObolonNoise::Make(By.Get(), At, Weapon->Noise);
    switch (T.Effect)
    {
    case EObolonThrowEffect::Blast:
    case EObolonThrowEffect::Remote:
        Fx->Blast(At, T.Radius);
        UObolonFaceComponent::Startle(GetWorld(), At);
        ObolonCombat::Blast(GetWorld(), At, Weapon->Damage, T.Radius, Weapon->GetWeaponID(), By.Get(), T.Stun);
        break;
    case EObolonThrowEffect::Smoke:
        Fx->Cloud(At, T.Radius, T.Duration);
        if (auto* All = GetWorld()->GetSubsystem<UObolonCombatSubsystem>()) All->Clouds.Add({At + FVector(0, 0, 90), T.Radius, GetWorld()->GetTimeSeconds() + T.Duration});
        break;
    case EObolonThrowEffect::Flash:
        UObolonFaceComponent::Startle(GetWorld(), At);
        Fx->Flare(At, T.Radius);
        // Слепит того, кто её видит; чем дальше и чем больше отвернулся, тем меньше.
        if (const auto* All = GetWorld()->GetSubsystem<UObolonCombatSubsystem>())
        {
            for (const auto& Weak : All->Bodies)
            {
                const UObolonCombatComponent* C = Weak.Get();
                APawn* Who = C ? Cast<APawn>(C->GetOwner()) : nullptr;
                auto* E = Who ? Who->FindComponentByClass<UObolonStatusEffectComponent>() : nullptr;
                if (!E || C->IsDead()) continue;
                const FVector Eye = Who->GetPawnViewLocation(), To = At + FVector(0, 0, 15) - Eye;
                const double Off = To.Size();
                if (Off > T.Radius || !ObolonCombat::IsClear(GetWorld(), Eye, At + FVector(0, 0, 15), Who, this)) continue;
                const double Seen = FMath::Clamp(.35 + .65 * (Who->GetViewRotation().Vector() | (To / FMath::Max(1., Off))), .15, 1.);
                E->Add(ObolonEffect::Stun, TEXT("Flash"), float(T.Stun * Seen * (1 - .6 * Off / T.Radius)));
            }
        }
        break;
    default: break;
    }
    SetActorHiddenInGame(true);
    SetLifeSpan(.5f);
}

void AObolonThrown::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    // Забрать можно только установленный заряд и брошенную банку.
    if (!Weapon || bSpent || !bRest || (Weapon->Throw.Effect != EObolonThrowEffect::Remote && Weapon->Throw.Effect != EObolonThrowEffect::None)) return;
    D.DisplayName = Weapon->DisplayName;
    D.MaxDistance = UObolonInteractionSettings::Get().ItemDistance;
    ObolonUse::Fill(D, TEXT("Item.Take"), EObolonInteractionType::Pickup, FText::FromString(TEXT("Забрать")));
}

void AObolonThrown::OnUsed_Implementation(AActor*)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P || !Weapon || bSpent || P->Inventory->Add(Weapon->Throw.ItemID) <= 0) return;
    bSpent = true;
    ObolonState::Play(this, TEXT("Take"), .6f);
    Destroy();
}

// ---------------------------------------------------------------- Бросок

UObolonThrowComponent::UObolonThrowComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UObolonThrowComponent::BeginPlay()
{
    Super::BeginPlay();
    Arsenal = GetOwner()->FindComponentByClass<UObolonArsenal>();
}

void UObolonThrowComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    HidePath();
    Super::EndPlay(Reason);
}

int32 UObolonThrowComponent::GetCount(const UObolonWeapon* W) const
{
    const UObolonInventory* Bag = Arsenal ? Arsenal->GetBag() : nullptr;
    return Bag && W && W->IsThrown() ? Bag->Has(W->Throw.ItemID) : 0;
}

int32 UObolonThrowComponent::CountCharges() const
{
    int32 N = 0;
    for (const auto& C : Charges) N += C.IsValid() && !C->IsSpent();
    return N;
}

void UObolonThrowComponent::Press()
{
    if (!Arsenal || !Arsenal->IsThrown() || Arsenal->IsBlocked() || Arsenal->GetEquipLeft() > 0 || IsTossing()) return;
    const UObolonWeapon* W = Arsenal->GetWeapon();
    AObolonPlayer* Player = AObolonPlayer::Get(this);
    if (GetCount(W) <= 0) { if (Player) Player->Say(FText::FromString(TEXT("Больше нет: ") + W->DisplayName.ToString())); return; }
    if (W->Throw.Effect == EObolonThrowEffect::Remote && CountCharges() >= MaxCharges) { if (Player) Player->Say(FText::FromString(TEXT("Сначала подорвите установленные заряды: R"))); return; }
    bAim = true;
    if (W->SoundSet) AObolonFx::Get(this)->Play(W->SoundSet->Action, GetOwner()->GetActorLocation(), .5f, true);
    SetComponentTickEnabled(true);
}

void UObolonThrowComponent::Release()
{
    if (!bAim) return;
    bAim = false;
    HidePath();
    Toss = .001f;
    bLet = false;
    SetComponentTickEnabled(true);
}

void UObolonThrowComponent::Cancel()
{
    bAim = false;
    Toss = 0;
    HidePath();
}

bool UObolonThrowComponent::Aim(FVector& From, FVector& Velocity) const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetOwner());
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const UObolonWeapon* W = Arsenal ? Arsenal->GetWeapon() : nullptr;
    if (!Pawn || !W || !W->IsThrown()) return false;
    FRotator View = Pawn->GetViewRotation();
    const FRotator Flat(0, View.Yaw, 0);
    const FVector Chest = Who ? Who->GetChest() : Pawn->GetPawnViewLocation();
    // Рука выпускает её выше плеча и впереди. Стена перед лицом: отпускается у груди и катится под ноги.
    From = Chest + Flat.RotateVector(FVector(44, 16, 42));
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonThrowRoom"), false, Pawn);
    const bool bFree = !Pawn->GetWorld()->SweepSingleByChannel(Hit, Chest, From, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(BallRadius + 2), Q);
    if (!bFree) From = Hit.bStartPenetrating ? Chest : Hit.Location;
    View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + 13, -70, 80);
    // Приземлиться должна там, куда смотрит середина экрана, если добросить туда можно.
    Velocity = View.Vector() * W->Throw.Speed + Pawn->GetVelocity() * .4;
    if (!bFree) Velocity *= .3;
    return bFree;
}

void UObolonThrowComponent::ShowPath()
{
    FVector At, Velocity;
    Aim(At, Velocity);
    const UObolonWeapon* W = Arsenal->GetWeapon();
    Path.Reset();
    Path.Add(At);
    const bool bSticky = W->Throw.Effect == EObolonThrowEffect::Remote;
    for (float T = 0; T < FMath::Min(3.f, bSticky ? 3.f : W->Throw.Delay); T += Slice * 2)
    {
        FHitResult Hit;
        const bool bStop = AObolonThrown::Step(GetWorld(), At, Velocity, Slice, W->Throw.Bounce, GetOwner(), &Hit) || AObolonThrown::Step(GetWorld(), At, Velocity, Slice, W->Throw.Bounce, GetOwner());
        Path.Add(At);
        if (bStop || (bSticky && Hit.bBlockingHit)) break;
    }
    if (!Dots)
    {
        Dots = NewObject<UInstancedStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        Dots->SetUsingAbsoluteLocation(true);
        Dots->SetUsingAbsoluteRotation(true);
        Dots->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        Dots->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/M_Fx.M_Fx")));
        Dots->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Dots->SetCastShadow(false);
        Dots->NumCustomDataFloats = 3;
        Dots->RegisterComponent();
    }
    TArray<FTransform> Where;
    for (int32 I = 2; I < Path.Num(); I += 2) Where.Emplace(FQuat::Identity, Path[I], FVector(.018 + .012 * I / Path.Num()));
    Where.Emplace(FQuat::Identity, Path.Last(), FVector(.22, .22, .03)); // куда ляжет
    Dots->ClearInstances();
    Dots->AddInstances(Where, false, true, false);
    for (int32 I = 0; I < Where.Num(); ++I)
    {
        const float RGB[] = {I == Where.Num() - 1 ? 3.f : 1.8f, I == Where.Num() - 1 ? 1.2f : 1.7f, I == Where.Num() - 1 ? .3f : 1.4f};
        Dots->SetCustomData(I, MakeArrayView(RGB, 3), I == Where.Num() - 1);
    }
}

void UObolonThrowComponent::HidePath()
{
    if (Dots) Dots->ClearInstances();
    Path.Reset();
}

void UObolonThrowComponent::Let()
{
    bLet = true;
    UObolonWeapon* W = Arsenal ? Arsenal->GetWeapon() : nullptr;
    UObolonInventory* Bag = Arsenal ? Arsenal->GetBag() : nullptr;
    FVector From, Velocity;
    if (!W || !W->IsThrown() || !Bag) return;
    Aim(From, Velocity);
    if (!Bag->Remove(W->Throw.ItemID)) return;
    AObolonThrown* T = AObolonThrown::Launch(W, GetOwner(), From, Velocity);
    ++Throws;
    if (W->Throw.Effect != EObolonThrowEffect::Remote) return;
    Charges.RemoveAll([](const TWeakObjectPtr<AObolonThrown>& C) { return !C.IsValid() || C->IsSpent(); });
    Charges.Add(T);
}

int32 UObolonThrowComponent::Detonate()
{
    int32 N = 0;
    for (const auto& C : TArray<TWeakObjectPtr<AObolonThrown>>(Charges)) if (C.IsValid() && !C->IsSpent()) { C->Detonate(); ++N; }
    Charges.Reset();
    return N;
}

void UObolonThrowComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if ((bAim || IsTossing()) && (!Arsenal || !Arsenal->IsThrown() || Arsenal->IsBlocked())) Cancel();
    if (bAim) ShowPath();
    if (IsTossing())
    {
        Toss += Dt / TossTime;
        if (!bLet && Toss >= .32f) Let();
        if (Toss >= 1)
        {
            Toss = 0;
            // Последняя брошена: руки возвращаются к прежнему оружию. Пульт остаётся, пока заряды не подорваны.
            const UObolonWeapon* W = Arsenal->GetWeapon();
            if (GetCount(W) <= 0 && !(W->Throw.Effect == EObolonThrowEffect::Remote && CountCharges())) Arsenal->SwapLast();
        }
    }
    if (!bAim && !IsTossing()) SetComponentTickEnabled(false);
}
