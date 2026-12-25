#include "ObolonWeapon.h"
#include "ObolonExplore.h"
#include "ObolonCharacter.h"
#include "ObolonFx.h"
#include "ObolonInteract.h"
#include "ObolonMountable.h"
#include "ObolonStats.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void FObolonPart::Build(USceneComponent* Parent, const TArray<FObolonPart>& Parts)
{
    TArray<USceneComponent*> Old;
    Parent->GetChildrenComponents(false, Old);
    for (USceneComponent* C : Old) if (C->IsA<UStaticMeshComponent>()) C->DestroyComponent();

    static const TCHAR* Names[] = {TEXT("Cube"), TEXT("Cylinder"), TEXT("Sphere")};
    UMaterialInterface* Tint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/M_Weapon.M_Weapon"));
    for (const FObolonPart& P : Parts)
    {
        const TCHAR* Name = Names[int32(P.Shape)];
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Parent->GetOwner(), NAME_None, RF_Transient);
        C->SetupAttachment(Parent);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name)));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetRelativeTransform(FTransform(P.Rotation, P.Center, P.Size / 100));
        if (Tint)
        {
            UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Tint, C);
            M->SetVectorParameterValue(TEXT("Tint"), FLinearColor::FromSRGBColor(P.Color));
            C->SetMaterial(0, M);
        }
        C->RegisterComponent();
    }
}

// ---------------------------------------------------------------- Арсенал

UObolonArsenal::UObolonArsenal()
{
    PrimaryComponentTick.bCanEverTick = true;
    StartWeapons.Add(TSoftObjectPtr<UObolonWeapon>(FSoftObjectPath(TEXT("/Game/Weapons/DA_Rifle.DA_Rifle"))));
}

void UObolonArsenal::BeginPlay()
{
    Super::BeginPlay();
    HitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Hit.S_Hit"));
    HeadSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Head.S_Head"));
    for (const TSoftObjectPtr<UObolonWeapon>& Soft : StartWeapons)
    {
        if (UObolonWeapon* W = Soft.LoadSynchronous()) Slots.Add({W, W->MagazineSize, W->StartReserve});
        else UE_LOG(LogTemp, Error, TEXT("Weapon settings %s are missing. Run Tools/UE_Weapons.py."), *Soft.ToString());
    }
    Equip(0);
}

void UObolonArsenal::Play(USoundBase* Sound, float Volume) const
{
    if (Sound) AObolonFx::Get(this)->Play(Sound, GetOwner()->GetActorLocation(), Volume);
}

// Автоматический огонь ведёт таймер. Он не зависит от частоты кадров.
void UObolonArsenal::SetTrigger(bool bDown)
{
    bTrigger = bDown;
    GetWorld()->GetTimerManager().ClearTimer(FireTimer);
    if (bDown) StartFire();
}

void UObolonArsenal::StartFire()
{
    const UObolonWeapon* W = GetWeapon();
    if (!W) return;
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    // Частые щелчки не дают стрелять быстрее настройки.
    const float Wait = NextShot - GetWorld()->GetTimeSeconds();
    if (Wait > 0.001f)
    {
        // Одиночное нажатие чуть раньше времени не теряется.
        if (W->bAutomatic || Wait < 0.15f) Timers.SetTimer(FireTimer, this, &UObolonArsenal::Fire, W->GetInterval(), W->bAutomatic, Wait);
        return;
    }
    if (W->bAutomatic) Timers.SetTimer(FireTimer, this, &UObolonArsenal::Fire, W->GetInterval(), true);
    Fire();
}

namespace
{
    bool IsHorse(const AActor* A)
    {
        const IObolonMountable* M = Cast<IObolonMountable>(A);
        return M && M->GetKind() == EObolonMountKind::Horse;
    }
}

// Взгляд игрока: у персонажа — луч центра экрана, у любого другого Pawn — глаза и ControlRotation.
static void LookOf(const APawn* Pawn, FVector& From, FVector& Dir)
{
    if (const AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn)) { Who->GetLookRay(From, Dir); return; }
    From = Pawn->GetPawnViewLocation();
    Dir = Pawn->GetControlRotation().Vector();
}

bool UObolonArsenal::TraceShot(const FVector& Dir, FHitResult& Hit, FVector& End, bool& bFromMuzzle) const
{
    const APawn* Pawn = GetOwner<APawn>();
    const float Range = GetWeapon()->Range;
    const FCollisionQueryParams Q(TEXT("ObolonShot"), true, Pawn);
    auto Trace = [&](const FVector& A, const FVector& B) { return GetWorld()->LineTraceSingleByChannel(Hit, A, B, ECC_Visibility, Q); };
    FVector Eye, Centre;
    LookOf(Pawn, Eye, Centre);
    // 1. Точка цели: куда смотрит игрок.
    const FVector Goal = Trace(Eye, Eye + Dir * Range) ? Hit.ImpactPoint : Eye + Dir * Range;
    // 2. Не за преградой ли уже конец ствола.
    const AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn);
    const FVector Chest = Who ? Who->GetChest() : Eye, Muzzle = MuzzlePoint ? MuzzlePoint->GetComponentLocation() : Chest;
    bFromMuzzle = false;
    if (Trace(Chest, Muzzle)) { End = Hit.ImpactPoint; return true; }
    // 3. Настоящий путь — от ствола к цели и дальше. Цель вплотную, ближе конца ствола, — от груди.
    bFromMuzzle = ((Goal - Muzzle) | Dir) > 5;
    const FVector Start = bFromMuzzle ? Muzzle : Chest;
    End = Start + (Goal - Start).GetSafeNormal(UE_SMALL_NUMBER, Dir) * Range;
    if (!Trace(Start, End)) return false;
    End = Hit.ImpactPoint;
    return true;
}

bool UObolonArsenal::IsFireBarred() const
{
    const APawn* Pawn = GetOwner<APawn>();
    if (!GetWeapon() || !Pawn) return false;
    FVector From, Dir, End;
    LookOf(Pawn, From, Dir);
    FHitResult Hit;
    // Лошадь под прицелом или на пути пули.
    if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * GetWeapon()->Range, ECC_Visibility, FCollisionQueryParams(TEXT("ObolonFireBar"), true, Pawn)) && IsHorse(Hit.GetActor())) return true;
    bool bFromMuzzle;
    return TraceShot(Dir, Hit, End, bFromMuzzle) && IsHorse(Hit.GetActor());
}

void UObolonArsenal::Fire()
{
    const UObolonWeapon* W = GetWeapon();
    if (!W || EquipLeft > 0 || ReloadLeft > 0) return;
    if (IsFireBarred()) return; // очередь продолжится, когда прицел уйдёт с лошади
    if (GetAmmo() > 0) { Shoot(); return; }
    if (Reload()) return;
    Play(W->EmptySound);
    GetWorld()->GetTimerManager().ClearTimer(FireTimer);
}

void UObolonArsenal::Shoot()
{
    const UObolonWeapon* W = GetWeapon();
    APawn* Pawn = GetOwner<APawn>();
    if (!Pawn) return;
    const double Now = GetWorld()->GetTimeSeconds();
    --Slots[Current].Ammo;
    ++ShotCount;
    NextShot = Now + W->GetInterval();
    LastShot = Now;

    if (AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn)) Who->RaiseGun();
    FVector From, Aim;
    LookOf(Pawn, From, Aim);
    const FVector Muzzle = MuzzlePoint ? MuzzlePoint->GetComponentLocation() : From + Aim.Rotation().RotateVector(FVector(45, 14, -16));
    const float Cone = FMath::DegreesToRadians(GetSpread());
    AObolonFx* Fx = AObolonFx::Get(this);
    bool bHit = false, bHead = false, bKill = false, bImpact = false;
    for (int32 I = 0; I < W->Pellets; ++I)
    {
        // Разброс — один раз, вокруг взгляда. Дальше пуля летит точно.
        const FVector Look = FMath::VRandCone(Aim, Cone);
        FHitResult Hit;
        FVector End;
        bool bFromMuzzle = false;
        const bool bBlocked = TraceShot(Look, Hit, End, bFromMuzzle);
        if (bFromMuzzle) Fx->Tracer(Muzzle, End, W->TracerColor);
        if (!bBlocked || !Hit.GetActor() || IsHorse(Hit.GetActor())) continue; // дробь по краю разброса лошадь не трогает

        const UObolonStats* Target = Hit.GetActor()->FindComponentByClass<UObolonStats>();
        const bool bAlive = Target && !Target->IsDead();
        // Мишень помечает голову тегом, у будущих врагов со скелетом сработает имя кости.
        const bool bThisHead = Hit.GetComponent()->ComponentHasTag(TEXT("Head")) || Hit.BoneName == TEXT("head");
        Fx->Impact(Hit, Target != nullptr, !bImpact);
        bImpact = true;
        UGameplayStatics::ApplyPointDamage(Hit.GetActor(), W->Damage * (bThisHead ? W->HeadMultiplier : 1.f), (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal(), Hit, Pawn->GetController(), Pawn, nullptr);
        if (!bAlive) continue;
        bHit = true;
        bHead |= bThisHead;
        bKill |= Target->IsDead();
    }
    if (bHit)
    {
        HitMark = {Now, bHead, bKill};
        if (Pawn->IsPlayerControlled()) UGameplayStatics::PlaySound2D(this, bHead ? HeadSound : HitSound, 0.7f);
    }
    if (W->FireSound) Fx->Play(W->FireSound, Muzzle, 1);

    ShotSpread = FMath::Min(ShotSpread + W->SpreadPerShot, W->MaxShotSpread);
    const float Kick = FMath::Lerp(1.f, W->AimRecoilMultiplier, AimAlpha);
    KickUp += W->RecoilUp * Kick;
    KickSide += FMath::FRandRange(-1.f, 1.f) * W->RecoilSide * Kick;
    OnShot.Broadcast();
}

bool UObolonArsenal::Reload()
{
    if (ReloadLeft > 0) return true;
    const UObolonWeapon* W = GetWeapon();
    if (!W || EquipLeft > 0 || GetAmmo() >= W->MagazineSize || GetReserve() <= 0) return false;
    ReloadLeft = W->ReloadTime;
    Play(W->ReloadSound);
    return true;
}

void UObolonArsenal::Equip(int32 Index)
{
    if (!Slots.IsValidIndex(Index) || Index == Current) return;
    Current = Index;
    ReloadLeft = ShotSpread = AimAlpha = 0; // незаконченная перезарядка пропадает
    EquipLeft = GetWeapon()->EquipTime;
    NextShot = 0;
    Play(GetWeapon()->EquipSound);
    // Зажатый спуск продолжит стрелять только из автоматического.
    if (bTrigger) { GetWorld()->GetTimerManager().ClearTimer(FireTimer); if (GetWeapon()->bAutomatic) StartFire(); }
    OnEquipped.Broadcast();
}

void UObolonArsenal::Cycle(int32 Step)
{
    if (Slots.Num() > 1) Equip((Current + Step + Slots.Num()) % Slots.Num());
}

bool UObolonArsenal::Give(UObolonWeapon* Weapon, int32 Rounds)
{
    if (!Weapon) return false;
    for (FObolonSlot& S : Slots)
    {
        if (S.Weapon != Weapon) continue;
        if (S.Reserve >= Weapon->MaxReserve) return false;
        S.Reserve = FMath::Min(S.Reserve + (Rounds > 0 ? Rounds : Weapon->MagazineSize), Weapon->MaxReserve);
        return true;
    }
    Slots.Add({Weapon, Weapon->MagazineSize, Weapon->StartReserve});
    Equip(Slots.Num() - 1);
    return true;
}

float UObolonArsenal::GetSpread() const
{
    const UObolonWeapon* W = GetWeapon();
    if (!W) return 0;
    const ACharacter* C = GetOwner<ACharacter>();
    return (W->BaseSpread + ShotSpread + BodySpread) * (C && C->bIsCrouched ? W->CrouchMultiplier : 1.f) * FMath::Lerp(1.f, W->AimMultiplier, AimAlpha);
}

float UObolonArsenal::GetTimeSinceShot() const { return GetWorld()->GetTimeSeconds() - LastShot; }

void UObolonArsenal::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const UObolonWeapon* W = GetWeapon();
    if (!W) return;
    EquipLeft = FMath::Max(0.f, EquipLeft - Dt);
    if (ReloadLeft > 0 && (ReloadLeft -= Dt) <= 0)
    {
        FObolonSlot& S = Slots[Current];
        const int32 N = FMath::Min(W->MagazineSize - S.Ammo, S.Reserve);
        S.Ammo += N;
        S.Reserve -= N;
        ReloadLeft = 0;
    }
    AimAlpha = FMath::FInterpConstantTo(AimAlpha, IsAiming() ? 1.f : 0.f, Dt, 1 / W->AimTime);

    // Во время очереди разброс только растёт, потом быстро уходит.
    if (GetTimeSinceShot() > W->GetInterval() * 1.25f) ShotSpread = FMath::Max(0.f, ShotSpread - W->SpreadRecovery * Dt);
    const ACharacter* C = GetOwner<ACharacter>();
    const float Speed = GetOwner()->GetVelocity().Size2D() / 450; // доля от обычной ходьбы
    const bool bAir = C && C->GetCharacterMovement()->IsFalling();
    BodySpread = FMath::FInterpTo(BodySpread, W->MoveSpread * Speed + (bAir ? W->AirSpread : 0.f), Dt, 12);
    UpdateRecoil(Dt);
}

// Подброс уходит в поворот камеры за пару кадров, потом часть его плавно возвращается.
void UObolonArsenal::UpdateRecoil(float Dt)
{
    APawn* Pawn = GetOwner<APawn>();
    APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (!PC) { KickUp = KickSide = KickDebt = 0; return; }
    FRotator R = PC->GetControlRotation();
    float Pitch = FRotator::NormalizeAxis(R.Pitch);
    // Если игрок сам увёл прицел вниз, возвращать уже нечего.
    KickDebt = FMath::Max(0.f, KickDebt + FMath::Min(0.f, Pitch - LastPitch));

    const float Part = FMath::Min(1.f, Dt * 25), Up = KickUp * Part, Side = KickSide * Part;
    KickUp -= Up;
    KickSide -= Side;
    KickDebt += Up * GetWeapon()->RecoilReturn;
    float Back = 0;
    if (GetTimeSinceShot() > GetWeapon()->GetInterval() * 1.25f)
    {
        Back = KickDebt * FMath::Min(1.f, Dt * 7);
        KickDebt -= Back;
    }
    Pitch = FMath::Clamp(Pitch + Up - Back, -89.f, 89.f);
    LastPitch = Pitch;
    R.Pitch = Pitch;
    R.Yaw += Side;
    if (Up != 0 || Side != 0 || Back != 0) PC->SetControlRotation(R);
}

// ---------------------------------------------------------------- Подбор

AObolonPickup::AObolonPickup()
{
    PrimaryActorTick.bCanEverTick = true;
    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
    SetRootComponent(Trigger);
    Trigger->SetSphereRadius(90);
    // Только касание. У профиля OverlapOnlyPawn лучи видимости упираются в зону: внутри неё камера прижалась бы к голове, а выстрел — к пустоте.
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionObjectType(ECC_WorldDynamic);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Trigger->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
    Trigger->SetCanEverAffectNavigation(false);
    Model = CreateDefaultSubobject<USceneComponent>(TEXT("Model"));
    Model->SetupAttachment(Trigger);
    Thing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Thing"));
    Thing->SetupAttachment(Trigger);
    Thing->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Thing->SetCollisionResponseToAllChannels(ECR_Ignore);
    Thing->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // луч «действие» видит, ноги не цепляются
    ObolonUse::Mark(Thing);
}

void AObolonPickup::Setup(const FObolonCellObject& O)
{
    ItemId = FName(*O.Param(TEXT("Item")));
    First = Count = FMath::Max(1, FMath::RoundToInt32(O.Number(TEXT("Count"), 1)));
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(ItemId) : nullptr;
    if (D) Thing->SetStaticMesh(D->Mesh.LoadSynchronous());
    // Луч целится в маленький предмет, поэтому вокруг него есть запас.
    Trigger->SetSphereRadius(14);
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    ObolonUse::Mark(Trigger, false); // запас помогает прицелу, но сам ничего не заслоняет
    SetActorTickEnabled(false);
    RespawnTime = 0;
}

void AObolonPickup::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    if (ItemId.IsNone()) return; // оружие берётся само, на ходу
    const auto& S = UObolonInteractionSettings::Get();
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* Def = Set ? Set->Find(ItemId) : nullptr;
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    D.DisplayName = ObolonText::Item(ItemId, Count);
    D.MaxDistance = S.ItemDistance;
    D.Priority = S.PriorityItem;
    ObolonUse::Fill(D, TEXT("Item.Take"), EObolonInteractionType::Pickup, FText::FromString(TEXT("Подобрать")));
    if (Def) { D.Icon = Def->Icon; D.Details = Def->Description; }
    if (P && !P->Inventory->Room(ItemId)) ObolonUse::Deny(D, FText::FromString(TEXT("Нет места")));
}

void AObolonPickup::GetHighlightParts(TArray<UMeshComponent*>& Parts) const { Parts.Add(Thing); }
FVector AObolonPickup::GetInteractionPoint(const FVector& Hit) const { return Thing->GetStaticMesh() ? Thing->Bounds.Origin : Hit; }

void AObolonPickup::OnUsed_Implementation(AActor*)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (ItemId.IsNone() || !P || IsActorBeingDestroyed()) return;
    const int32 N = P->Inventory->Add(ItemId, Count); // сначала в сумку, потом с полки
    if (N <= 0) { P->Say(FText::FromString(TEXT("Нет места"))); return; }
    ObolonState::Play(this, ObolonText::ItemSound(ItemId), .7f);
    if ((Count -= N) <= 0) Destroy(); // реестр запоминает: подобран
}

void AObolonPickup::LoadCellState(const FObolonCellObjectState& Saved)
{
    if (const FString* Left = Saved.Values.Find(TEXT("Count"))) Count = FMath::Max(1, FCString::Atoi(**Left));
}

void AObolonPickup::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (Count != First && Count > 0) Saved.Values.Add(TEXT("Count"), FString::FromInt(Count));
}

void AObolonPickup::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (!ItemId.IsNone()) { SetActorTickEnabled(false); return; }
    FObolonPart::Build(Model, Weapon ? Weapon->Parts : TArray<FObolonPart>());
}

void AObolonPickup::BeginPlay()
{
    Super::BeginPlay();
    if (!ItemId.IsNone()) { SetActorTickEnabled(false); return; }
    FObolonPart::Build(Model, Weapon ? Weapon->Parts : TArray<FObolonPart>());
}

void AObolonPickup::Tick(float Dt)
{
    Super::Tick(Dt);
    const float T = GetWorld()->GetTimeSeconds();
    Model->SetRelativeLocationAndRotation(FVector(0, 0, FMath::Sin(T * 2.2f) * 6), FRotator(0, T * 70, 0));
}

void AObolonPickup::NotifyActorBeginOverlap(AActor* Other)
{
    Super::NotifyActorBeginOverlap(Other);
    const APawn* Pawn = Cast<APawn>(Other);
    if (IsHidden() || !ItemId.IsNone() || !Pawn || !Pawn->IsPlayerControlled()) return;
    UObolonArsenal* Arsenal = Pawn->FindComponentByClass<UObolonArsenal>();
    if (!Arsenal || !Arsenal->Give(Weapon, Rounds)) return;
    AObolonFx::Get(this)->Play(LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Pickup.S_Pickup")), GetActorLocation(), 0.8f);
    if (RespawnTime <= 0) { Destroy(); return; }
    SetActorHiddenInGame(true);
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonPickup::Return, RespawnTime);
}

void AObolonPickup::Return()
{
    SetActorHiddenInGame(false);
    TArray<AActor*> Near;
    GetOverlappingActors(Near, APawn::StaticClass());
    for (AActor* A : Near) NotifyActorBeginOverlap(A);
}
