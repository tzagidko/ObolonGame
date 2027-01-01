#include "ObolonWeapon.h"
#include "ObolonHome.h"
#include "ObolonExplore.h"
#include "ObolonStatusEffects.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonCharacter.h"
#include "ObolonFx.h"
#include "ObolonMarks.h"
#include "ObolonInteract.h"
#include "ObolonMountable.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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

FName UObolonWeapon::GetWeaponID() const
{
    if (!WeaponID.IsNone()) return WeaponID;
    FString Name = GetName();
    Name.RemoveFromStart(TEXT("DA_"));
    return FName(*Name);
}

// ---------------------------------------------------------------- Арсенал

UObolonArsenal::UObolonArsenal()
{
    PrimaryComponentTick.bCanEverTick = true;
    StartWeapons.Add(TSoftObjectPtr<UObolonWeapon>(FSoftObjectPath(TEXT("/Game/Weapons/DA_AK47.DA_AK47"))));
    Fists = TSoftObjectPtr<UObolonWeapon>(FSoftObjectPath(TEXT("/Game/Weapons/DA_Fists.DA_Fists")));
}

void UObolonArsenal::BeginPlay()
{
    Super::BeginPlay();
    HitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Hit.S_Hit"));
    HeadSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Head.S_Head"));
    Effects = GetOwner()->FindComponentByClass<UObolonStatusEffectComponent>();
    Fists.LoadSynchronous();
    Own = NewObject<UObolonInventory>(GetOwner(), NAME_None, RF_Transient);
    Own->bUnlimited = true; // ячейки считаются только у игрока
    Own->RegisterComponent();
    const APawn* Pawn = GetOwner<APawn>();
    AObolonPlayer* Player = Pawn ? Cast<AObolonPlayer>(Pawn->GetController()) : nullptr;
    UseBag(Player ? Player->Inventory.Get() : Own.Get());
}

void UObolonArsenal::UseBag(UObolonInventory* To)
{
    if (!Own || !To || To == Bag) return; // до BeginPlay рано: сумку выберет он сам
    if (Bag) Bag->OnArms.Remove(BagHandle);
    Bag = To;
    Arm();
    BagHandle = Bag->OnArms.AddUObject(this, &UObolonArsenal::BagChanged);
    Current = INDEX_NONE;
    InHand = Before = FGuid();
    Special = HandWeapon = nullptr;
    Hand = FObolonWeaponInstance();
    const FObolonSlot* First = Bag->FindAt(EObolonWeaponPlace::Primary);
    Swap(First ? Bag->IndexOf(First->Item.InstanceID) : Bag->GetWeapons().Num() ? 0 : INDEX_NONE, nullptr);
}

void UObolonArsenal::Arm(bool bAgain)
{
    if (!Bag || (Bag->bArmed && !bAgain)) return;
    Bag->bArmed = true;
    // Новая игра начинается дома: оружие стоит на стойке, вещи лежат в шкафу. Охраны это не касается.
    if (Bag->GetOwner() && Bag->GetOwner()->IsA<APlayerController>() && UObolonHomeSettings::StartsHere(this)) return;
    for (const TSoftObjectPtr<UObolonWeapon>& Soft : StartWeapons)
    {
        const UObolonWeapon* W = Soft.LoadSynchronous();
        if (!W) { UE_LOG(LogTemp, Error, TEXT("Weapon settings %s are missing. Run Tools/Weapons/Import.ps1."), *Soft.ToString()); continue; }
        Bag->AddWeapon(FObolonWeaponInstance::Make(W));
        Bag->AddRounds(W->GetAmmoType(), W->StartReserve, W->MaxReserve);
    }
}

// Список изменился: номер ячейки мог сдвинуться, а оружие в руках — исчезнуть.
void UObolonArsenal::BagChanged()
{
    if (bInBag) return;
    const int32 Now = InHand.IsValid() ? Bag->IndexOf(InHand) : INDEX_NONE;
    if (InHand.IsValid() && Now == INDEX_NONE)
    {
        // Отдано или выброшено: убирать на место уже нечего.
        InHand = FGuid();
        Current = INDEX_NONE;
        Hand = FObolonWeaponInstance();
        HandWeapon = nullptr;
        Swap(INDEX_NONE, nullptr);
    }
    else Current = Now;
    Refresh();
}

void UObolonArsenal::Refresh()
{
    if (const FObolonWeaponInstance* I = GetItem())
    {
        Runtime = FObolonWeaponRuntimeStats::Compute(GetWeapon(), *I);
        if (Hand.InstanceID == I->InstanceID)
        {
            const bool bLook = Hand.GetLookKey() != I->GetLookKey();
            Hand = *I;
            if (const FObolonSlot* S = Bag->FindWeapon(I->InstanceID)) HandPlace = S->Place;
            if (bLook) OnEquipped.Broadcast();
        }
    }
    OnChanged.Broadcast();
}

UObolonWeapon* UObolonArsenal::GetWeapon() const
{
    const TArray<FObolonSlot>& S = GetSlots();
    return S.IsValidIndex(Current) ? S[Current].Weapon.Get() : Special ? Special.Get() : Fists.Get();
}

const TArray<FObolonSlot>& UObolonArsenal::GetSlots() const
{
    static const TArray<FObolonSlot> None;
    return Bag ? Bag->GetWeapons() : None;
}

const FObolonWeaponInstance* UObolonArsenal::GetItem() const
{
    const TArray<FObolonSlot>& S = GetSlots();
    return S.IsValidIndex(Current) ? &S[Current].Item : nullptr;
}

FObolonWeaponInstance* UObolonArsenal::Item()
{
    FObolonSlot* S = Bag && InHand.IsValid() ? Bag->FindWeapon(InHand) : nullptr;
    return S ? &S->Item : nullptr;
}

FName UObolonWeapon::GetAmmoType() const
{
    if (!AmmoType.IsNone()) return AmmoType;
    switch (WeaponCategory)
    {
    case EObolonWeaponCategory::Pistol: return TEXT("AmmoPistol");
    case EObolonWeaponCategory::Automatic: return TEXT("AmmoRifle");
    case EObolonWeaponCategory::Shotgun: return TEXT("AmmoShell");
    case EObolonWeaponCategory::Rifle: return TEXT("AmmoHeavy");
    default: return GetWeaponID();
    }
}

int32 UObolonArsenal::GetReserveOf(const UObolonWeapon* W) const { return Bag && W && W->IsGun() ? Bag->GetRounds(W->GetAmmoType()) : 0; }

void UObolonArsenal::SetBlocked(FName Why, bool bOn)
{
    if (!bOn) { Blocks.Remove(Why); return; }
    Blocks.Add(Why);
    SetTrigger(false);
    RaiseWait = -1;
    bAim = false;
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
    if (!W || !W->IsGun() || IsBlocked()) return; // удар и бросок ведут UObolonMeleeComponent и UObolonThrowComponent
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
    const float Range = Runtime.Range;
    auto Trace = [&](const FVector& A, const FVector& B) { return ObolonCombat::Trace(GetWorld(), Hit, A, B, Pawn); };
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
    if (!IsGun() || !Pawn) return false;
    FVector From, Dir, End;
    LookOf(Pawn, From, Dir);
    FHitResult Hit;
    // Лошадь под прицелом или на пути пули.
    if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * Runtime.Range, ECC_Visibility, FCollisionQueryParams(TEXT("ObolonFireBar"), true, Pawn)) && IsHorse(Hit.GetActor())) return true;
    bool bFromMuzzle;
    return TraceShot(Dir, Hit, End, bFromMuzzle) && IsHorse(Hit.GetActor());
}

void UObolonArsenal::Fire()
{
    const UObolonWeapon* W = GetWeapon();
    if (!W || !W->IsGun() || EquipLeft > 0 || ReloadLeft > 0 || IsBlocked() || (Effects && Effects->IsStunned())) return;
    if (IsFireBarred()) return; // очередь продолжится, когда прицел уйдёт с лошади
    if (GetAmmo() > 0)
    {
        if (RaiseWait >= 0) return;
        if (MustRaise()) RaiseWait = 0; // выстрелит TickComponent, когда ствол поднимется
        else Shoot();
        return;
    }
    if (Reload()) return;
    Play(W->SoundSet && W->SoundSet->Empty ? W->SoundSet->Empty.Get() : W->EmptySound.Get());
    GetWorld()->GetTimerManager().ClearTimer(FireTimer);
}

// Пистолет опущен к бедру: рука сначала поднимает его, не дольше десятой доли секунды. Остальное оружие стреляет сразу, приклад встаёт к плечу в этом же кадре.
bool UObolonArsenal::MustRaise() const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetOwner());
    return Who && GetWeapon()->GetAnim().Hold == EObolonHold::Pistol && Who->GetGunReady() < .6f;
}

void UObolonArsenal::Shoot()
{
    const UObolonWeapon* W = GetWeapon();
    APawn* Pawn = GetOwner<APawn>();
    FObolonWeaponInstance* Mine = Item();
    if (!Pawn || !Mine) return;
    const double Now = GetWorld()->GetTimeSeconds();
    --Mine->CurrentAmmo;
    ++ShotCount;
    NextShot = Now + W->GetInterval();
    LastShot = Now;

    AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn);
    const float Ready = Who ? Who->GetGunReady() : 1;
    if (Who) Who->RaiseGun();
    FVector From, Aim;
    LookOf(Pawn, From, Aim);
    const FVector Muzzle = MuzzlePoint ? MuzzlePoint->GetComponentLocation() : From + Aim.Rotation().RotateVector(FVector(45, 14, -16));
    const float Cone = FMath::DegreesToRadians(GetSpread());
    AObolonFx* Fx = AObolonFx::Get(this);
    bool bHit = false, bHead = false, bKill = false, bImpact = false;
    FObolonStrike Strike;
    Strike.Damage = Runtime.Damage * DamageScale; // базовый: зону, голову и броню считает цель
    Strike.Kind = W->Pellets > 1 ? EObolonDamageKind::Pellet : EObolonDamageKind::Bullet;
    Strike.HeadMultiplier = Runtime.HeadMultiplier;
    Strike.SourceID = W->GetWeaponID();
    Strike.Push = W->Pellets > 1 ? .35f : 1;
    FObolonBlow Blow{Strike.Kind, AObolonFx::CaseOf(W)};
    FVector Torn = FVector::ZeroVector; // дыра от дроби в упор: одна на выстрел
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
        Blow.Way = Strike.Direction = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
        Blow.Range = float(FVector::Dist(Muzzle, Hit.ImpactPoint));
        Blow.bMark = Torn.IsZero() || FVector::DistSquared(Torn, Hit.ImpactPoint) > FMath::Square(UObolonMarkSettings::Get().TornSpan);
        if (!Target && Fx->Impact(Hit, Blow, false, !bImpact) == EObolonMark::Torn && Torn.IsZero()) Torn = Hit.ImpactPoint;
        if (!bImpact && !Target && AObolonFx::SurfaceOf(Hit) == EObolonSurface::Glass) ObolonNoise::Make(Pawn, Hit.ImpactPoint, 80, TEXT("Glass")); // даже тихий выстрел: стекло слышно
        Strike.Hit = Hit;
        ObolonCombat::Deliver(Hit.GetActor(), Strike, Pawn);
        const UObolonCombatComponent* Body = UObolonCombatComponent::Of(Hit.GetActor());
        if (Target) Fx->Impact(Hit, Blow, true, !bImpact, bAlive && Body && Body->GetLast().Absorbed > 0); // сначала урон: только он знает, приняла ли удар броня
        bImpact = true;
        if (!bAlive) continue;
        bHit = true;
        bHead |= Body ? Body->GetLast().Zone == EObolonHitZone::Head : Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
        bKill |= Target->IsDead();
    }
    if (bHit) MarkHit(bHead, bKill);
    if (const UObolonWeaponSounds* Set = W->SoundSet)
    {
        USoundBase* Shot = Runtime.bSuppressed && Set->Quiet ? Set->Quiet.Get() : Set->Shot.Get();
        if (const int32 N = Set->MoreShots.Num(); N && Shot == Set->Shot)
        {
            LastRecord = (LastRecord + FMath::RandRange(1, N)) % (N + 1);
            if (LastRecord && Set->MoreShots[LastRecord - 1]) Shot = Set->MoreShots[LastRecord - 1];
        }
        // Дальний и ближний на границе звучат вместе: перехода не слышно.
        const float Gone = Set->Far && !Runtime.bSuppressed ? Fx->GetListenerOff(Muzzle) : 0;
        if (Shot && Gone < 7500) Fx->Play(Shot, Muzzle, 1);
        if (Gone > 3500) Fx->PlayFar(Set->Far, Muzzle, FMath::GetMappedRangeValueClamped(FVector2f(3500, 7000), FVector2f(.15f, 1), Gone));
        if (!Runtime.bSuppressed) if (USoundBase* Tail = Fx->IsInside(Muzzle) ? Set->TailInside.Get() : Set->TailOutside.Get()) Fx->Play(Tail, Muzzle, .8f);
    }
    else if (W->FireSound) Fx->Play(W->FireSound, Muzzle, 1);

    ShotSpread = FMath::Min(ShotSpread + W->SpreadPerShot, W->MaxShotSpread);
    const float Kick = FMath::Lerp(1.f, W->AimRecoilMultiplier, AimAlpha);
    KickUp += Runtime.RecoilUp * Kick;
    KickSide += FMath::FRandRange(-1.f, 1.f) * Runtime.RecoilSide * Kick;
    SpendDurability(W->DurabilityCost);
    OnShot.Broadcast();
    if (Who && W->GetAnim().Hold == EObolonHold::Pistol) Who->EaseGun(Ready);
}

void UObolonArsenal::MarkHit(bool bHead, bool bKill)
{
    HitMark = {GetWorld()->GetTimeSeconds(), bHead, bKill};
    const APawn* Pawn = GetOwner<APawn>();
    if (Pawn && Pawn->IsPlayerControlled()) UGameplayStatics::PlaySound2D(this, bHead ? HeadSound : HitSound, 0.7f);
}

void UObolonArsenal::SpendDurability(float Points)
{
    FObolonWeaponInstance* I = Item();
    if (!I || Points <= 0) return;
    I->Durability = FMath::Max(0.f, I->Durability - Points);
    Hand.Durability = I->Durability;
    Hand.CurrentAmmo = I->CurrentAmmo;
    Runtime = FObolonWeaponRuntimeStats::Compute(GetWeapon(), *I);
}

/** Насколько можно менять высоту записи перезарядки. */
namespace ObolonReload { constexpr float Bend = .05f; }

bool UObolonArsenal::Reload()
{
    if (ReloadLeft > 0) return true;
    const UObolonWeapon* W = GetWeapon();
    if (!W || !W->IsGun() || EquipLeft > 0 || IsBlocked() || GetAmmo() >= Runtime.MagazineSize || GetReserve() <= 0) return false;
    ReloadLeft = ReloadFull = Runtime.ReloadTime;
    const UObolonWeaponSounds* S = W->SoundSet;
    const bool bRecord = S && S->ReloadFull && S->ReloadLength > 0;
    LoadPitch = bRecord ? S->ReloadLength / FMath::Max(.1f, ReloadFull) : 0;
    bWholeLoad = bRecord && FMath::Abs(LoadPitch - 1) <= ObolonReload::Bend + .002f;
    if (!S) Voice(W->ReloadSound);
    else if (bWholeLoad) Voice(S->ReloadFull, S->ReloadVolume, LoadPitch);
    else if (!bRecord && W->GetAnim().Hold != EObolonHold::Pistol) Voice(S->ReloadStart);
    return true;
}

// Незаконченная перезарядка пропадает вместе со звуком, патроны остаются в запасе.
void UObolonArsenal::CancelReload()
{
    if (ReloadLeft > 0) Hush();
    ReloadLeft = 0;
}

void UObolonArsenal::Voice(USoundBase* Sound, float Volume, float Pitch)
{
    Voices.RemoveAll([](const UAudioComponent* C) { return !IsValid(C) || !C->IsPlaying(); });
    AObolonFx* Fx = Sound ? AObolonFx::Get(this) : nullptr;
    if (UAudioComponent* C = Fx ? Fx->Voice(Sound, GetOwner(), Volume, Pitch > 0 ? Pitch : FMath::FRandRange(.95f, 1.05f)) : nullptr) Voices.Add(C);
}

void UObolonArsenal::Hush()
{
    for (UAudioComponent* C : Voices) if (IsValid(C) && C->IsPlaying()) C->FadeOut(.05f, 0);
    Voices.Empty();
}

int32 UObolonArsenal::NumReloadVoices() const
{
    int32 N = 0;
    for (const UAudioComponent* C : Voices) N += IsValid(C) && C->IsPlaying();
    return N;
}

float UObolonArsenal::GetReloadMotion() const
{
    const UObolonWeapon* W = ReloadLeft > 0 ? GetWeapon() : nullptr;
    return !W ? 0 : W->SoundSet ? W->SoundSet->GetReloadMotion(GetReloadProgress()) : GetReloadProgress();
}

float UObolonWeaponSounds::GetReloadMotion(float Share) const
{
    const int32 N = ReloadMarks.Num();
    if (!ReloadFull || ReloadLength <= 0 || N == 0) return Share;
    const double X = double(Share) * ReloadLength;
    auto Mark = [&](int32 I) { return I < 0 ? FVector2D::ZeroVector : I < N ? ReloadMarks[I] : FVector2D(ReloadLength, 1); };
    auto Rise = [&](int32 I) { const FVector2D A = Mark(I), B = Mark(I + 1); return FMath::Max(0., B.Y - A.Y) / FMath::Max(1e-3, B.X - A.X); };
    // Наклон у отметки — среднее гармоническое соседних: кривая гладкая и нигде не идёт назад.
    auto Slope = [&](int32 I) { const double A = Rise(FMath::Max(-1, I - 1)), B = Rise(FMath::Min(N - 1, I)); return A + B > 0 ? 2 * A * B / (A + B) : 0.; };
    int32 I = 0;
    while (I < N && X > Mark(I).X) ++I;
    const FVector2D A = Mark(I - 1), B = Mark(I);
    const double H = FMath::Max(1e-3, B.X - A.X);
    return float(FMath::Clamp(FMath::CubicInterp(A.Y, Slope(I - 1) * H, B.Y, Slope(I) * H, FMath::Clamp((X - A.X) / H, 0., 1.)), 0., 1.));
}

// Звук каждой детали — в тот же момент, когда её касается рука: время даёт тот же путь руки.
void UObolonArsenal::UpdateReload(float Before_)
{
    const UObolonWeapon* W = GetWeapon();
    const UObolonWeaponSounds* S = W ? W->SoundSet.Get() : nullptr;
    if (!S || bWholeLoad) return;
    const float Now = ReloadLeft > 0 ? GetReloadProgress() : 1;
    if (LoadPitch > 0)
    {
        // По частям: главный удар каждой — точно в свой миг, высота — насколько можно ближе к замедлению.
        const float Pitch = FMath::Clamp(LoadPitch, 1 - ObolonReload::Bend, 1 + ObolonReload::Bend);
        USoundBase* const Parts[] = {S->ReloadStart, S->MagazineOut, S->MagazineIn, S->ReloadEnd};
        for (int32 I = 0; I < FMath::Min(4, S->ReloadParts.Num()); ++I)
        {
            const FVector2D& P = S->ReloadParts[I];
            const float T = FMath::Max(1e-4f, float((P.X + P.Y) / LoadPitch - P.Y / Pitch) / FMath::Max(.1f, ReloadFull));
            if (Before_ < T && Now >= T) Voice(Parts[I], S->ReloadVolume, Pitch);
        }
        return;
    }
    auto At = [&](float T, USoundBase* Sound) { if (Before_ < T && Now >= T) Voice(Sound); };
    const ObolonRider::FLoadCues When = ObolonRider::CuesOf(ObolonRider::EReload(W->GetAnim().Reload), ObolonRider::EHold(W->GetAnim().Hold));
    At(When.Start, S->ReloadStart);
    At(When.Out, S->MagazineOut);
    At(When.In, S->MagazineIn);
    At(When.End, S->ReloadEnd);
    if (When.Next > 0) for (int32 I : {1, 2, 3, 5}) At(When.First + I * When.Next, S->Round);
}

void UObolonArsenal::Swap(int32 Index, UObolonWeapon* NewSpecial)
{
    if (!Bag) return;
    const TArray<FObolonSlot>& S = Bag->GetWeapons();
    const FGuid Id = S.IsValidIndex(Index) ? S[Index].Item.InstanceID : FGuid();
    if (HandWeapon && Id == InHand && (Id.IsValid() || NewSpecial == Special)) return;
    if (InHand.IsValid() && InHand != Id) Before = InHand;
    if (Stows.Num() && (Id.IsValid() || NewSpecial)) { Stowed = Id; StowedSpecial = NewSpecial; return; } // руки заняты: достанет, когда освободятся
    CancelReload();
    ShotSpread = AimAlpha = 0;
    RaiseWait = -1;
    if (Id.IsValid())
    {
        TGuardValue<bool> Guard(bInBag, true);
        Bag->PlaceWeapon(Id);
    }
    // Прежнее ещё в руке: сначала рука несёт его на место, потом тянется за новым.
    const bool bStow = HandWeapon && HandWeapon->WeaponCategory != EObolonWeaponCategory::Fists && !IsStowing();
    const float Stowing = IsStowing() ? EquipLeft - DrawFull : 0;
    InHand = Id;
    Current = Id.IsValid() ? Bag->IndexOf(Id) : INDEX_NONE;
    Special = Id.IsValid() ? nullptr : NewSpecial;
    const UObolonWeapon* W = GetWeapon();
    if (!W) { HandWeapon = nullptr; Hand = FObolonWeaponInstance(); OnEquipped.Broadcast(); OnChanged.Broadcast(); return; }
    const FObolonWeaponInstance* I = GetItem();
    Runtime = FObolonWeaponRuntimeStats::Compute(W, I ? *I : FObolonWeaponInstance());
    DrawFull = Runtime.EquipTime;
    const float Away = bStow ? HandWeapon->GetAnim().HolsterTime : Stowing;
    // Из-за спины к бедру рука идёт дольше, чем от груди.
    if (Away > 0 && HandWeapon && HandWeapon->IsGun() && W->IsGun())
    {
        const bool bWasPistol = HandWeapon->GetAnim().Hold == EObolonHold::Pistol, bPistol = W->GetAnim().Hold == EObolonHold::Pistol;
        if (bPistol && !bWasPistol) DrawFull += .16f;
        else if (bWasPistol && !bPistol) DrawFull += .08f; // от кобуры за спину — тоже не ближний путь
    }
    EquipFull = EquipLeft = DrawFull + Away;
    EquipWait = 0;
    NextShot = 0;
    if (Away <= 0) ShowHand();
    else if (bStow && HandWeapon->SoundSet) Play(HandWeapon->SoundSet->Holster);
    // Зажатый спуск продолжит стрелять только из автоматического.
    if (bTrigger) { GetWorld()->GetTimerManager().ClearTimer(FireTimer); if (W->IsGun() && W->bAutomatic) StartFire(); }
    OnChanged.Broadcast();
}

// Рука дошла до места: теперь в ней новое оружие, а прежнее висит на теле.
void UObolonArsenal::ShowHand()
{
    if (OnPutAway && Hand.IsValid() && Hand.InstanceID != InHand)
    {
        const auto Tell = MoveTemp(OnPutAway);
        OnPutAway = nullptr;
        Tell(FGuid(Hand.InstanceID));
    }
    HandWeapon = GetWeapon();
    if (const FObolonWeaponInstance* I = GetItem())
    {
        Hand = *I;
        const FObolonSlot* S = Bag->FindWeapon(I->InstanceID);
        HandPlace = S ? S->Place : EObolonWeaponPlace::Pack;
    }
    else
    {
        Hand = FObolonWeaponInstance();
        HandPlace = EObolonWeaponPlace::Pack;
        if (HandWeapon && HandWeapon->WeaponCategory != EObolonWeaponCategory::Fists)
        {
            Hand.WeaponID = HandWeapon->GetWeaponID();
            Hand.InstanceID = FGuid(0x0B010, 1, 1, GetTypeHash(Hand.WeaponID.ToString())); // не экземпляр: в списках и сохранении его нет
        }
    }
    if (HandWeapon) Play(HandWeapon->SoundSet ? HandWeapon->SoundSet->Draw.Get() : HandWeapon->EquipSound.Get());
    OnEquipped.Broadcast();
    OnChanged.Broadcast();
}

void UObolonArsenal::Stow(FName Why, bool bNow, float Within)
{
    SetBlocked(Why, true);
    if (Stows.IsEmpty())
    {
        Stowed = InHand;
        StowedSpecial = Special;
        Swap(INDEX_NONE, nullptr);
    }
    Stows.Add(Why);
    if (Within > 0 && EquipLeft - DrawFull > Within) EquipFull = EquipLeft = DrawFull + Within;
    if (bNow && EquipLeft > 0) { EquipLeft = 0; ShowHand(); }
}

void UObolonArsenal::Unstow(FName Why)
{
    SetBlocked(Why, false);
    if (!Stows.Remove(Why) || Stows.Num()) return;
    if (Stowed.IsValid()) EquipInstance(FGuid(Stowed));
    else if (StowedSpecial) EquipSpecial(StowedSpecial);
    Stowed = FGuid();
    StowedSpecial = nullptr;
}

void UObolonArsenal::Slow(float Seconds)
{
    if (EquipLeft <= 0) return;
    if (IsStowing())
    {
        const float Part = EquipFull - DrawFull, K = FMath::Max(1.f, Seconds / FMath::Max(.01f, Part));
        EquipLeft += (EquipLeft - DrawFull) * (K - 1);
        EquipFull += Part * (K - 1);
        return;
    }
    const float K = FMath::Max(1.f, Seconds / FMath::Max(.01f, DrawFull));
    EquipLeft *= K;
    EquipFull *= K;
    DrawFull *= K;
}

void UObolonArsenal::Equip(int32 Index) { if (Index == INDEX_NONE || GetSlots().IsValidIndex(Index)) Swap(Index, nullptr); }
void UObolonArsenal::EquipSpecial(UObolonWeapon* W) { Swap(INDEX_NONE, W && W != Fists.Get() ? W : nullptr); }

bool UObolonArsenal::EquipInstance(const FGuid& Id)
{
    const int32 I = Bag ? Bag->IndexOf(Id) : INDEX_NONE;
    if (I == INDEX_NONE) return false;
    Swap(I, nullptr);
    return true;
}

bool UObolonArsenal::EquipPlace(EObolonWeaponPlace Place)
{
    const FObolonSlot* S = Bag ? Bag->FindAt(Place) : nullptr;
    return S && EquipInstance(S->Item.InstanceID);
}

// Колесо мыши перебирает только то, что на теле: до рюкзака так не дотянуться.
void UObolonArsenal::Cycle(int32 Step)
{
    TArray<int32> Ready;
    for (int32 I = 0; I < GetSlots().Num(); ++I) if (GetSlots()[I].Place != EObolonWeaponPlace::Pack || I == Current) Ready.Add(I);
    if (Ready.IsEmpty()) return;
    const int32 At = Ready.Find(Current);
    if (At == INDEX_NONE) Equip(Step > 0 ? Ready[0] : Ready.Last());
    else if (Ready.Num() > 1) Equip(Ready[(At + Step + Ready.Num()) % Ready.Num()]);
}

void UObolonArsenal::SwapLast()
{
    if (Before.IsValid() && Bag && Bag->IndexOf(Before) != INDEX_NONE) { EquipInstance(FGuid(Before)); return; }
    Cycle(1);
}

bool UObolonArsenal::AddInstance(const FObolonWeaponInstance& In, bool bTake)
{
    if (!Bag || Bag->AddWeapon(In) == INDEX_NONE) return false;
    if (bTake) EquipInstance(In.InstanceID);
    return true;
}

bool UObolonArsenal::TakeInstance(const FGuid& Id, FObolonWeaponInstance& Out) { return Bag && Bag->RemoveWeapon(Id, Out); }

bool UObolonArsenal::Give(UObolonWeapon* Weapon, int32 Rounds)
{
    if (!Weapon || !Bag) return false;
    const FName Type = Weapon->GetAmmoType();
    if (Bag->GetWeapons().ContainsByPredicate([=](const FObolonSlot& S) { return S.Weapon == Weapon; })) return Bag->AddRounds(Type, Rounds > 0 ? Rounds : Weapon->MagazineSize, Weapon->MaxReserve) > 0;
    if (!AddInstance(FObolonWeaponInstance::Make(Weapon), true)) return false;
    if (Weapon->IsGun()) Bag->AddRounds(Type, Weapon->StartReserve, Weapon->MaxReserve);
    return true;
}

bool UObolonArsenal::FitAttachment(const FGuid& Id, EObolonAttachmentType Type, FName New, FName* Old)
{
    FObolonSlot* S = Bag ? Bag->FindWeapon(Id) : nullptr;
    if (!S) return false;
    const UObolonWeaponAttachment* A = New.IsNone() ? nullptr : UObolonGearLibrary::Get()->FindAttachment(New);
    if (!New.IsNone() && (!A || A->Type != Type || !A->Fits(S->Weapon))) return false;
    if (const UObolonWeaponAttachment* Was = S->Item.GetAttachment(Type))
    {
        if (Old) *Old = Was->AttachmentID;
        S->Item.InstalledAttachments.Remove(Was->AttachmentID);
    }
    if (A) S->Item.InstalledAttachments.Add(New);
    // Магазин стал меньше: лишние патроны возвращаются в запас.
    const int32 Fits = FObolonWeaponRuntimeStats::Compute(S->Weapon, S->Item).MagazineSize, Extra = S->Item.CurrentAmmo - Fits;
    if (Id == InHand) CancelReload();
    if (Extra > 0)
    {
        S->Item.CurrentAmmo = Fits;
        const int32 Fit = Bag->AddRounds(S->Weapon->GetAmmoType(), Extra, MAX_int32);
        if (AObolonPlayer* P = AObolonPlayer::Get(this); P && P->Inventory == Bag) P->Spill(S->Weapon->GetAmmoType(), Extra - Fit);
    }
    Bag->OnArms.Broadcast();
    return true;
}

bool UObolonArsenal::Repair(const FGuid& Id, float Points)
{
    FObolonSlot* S = Bag ? Bag->FindWeapon(Id) : nullptr;
    if (!S || S->Item.Durability >= S->Weapon->DurabilityMax) return false;
    S->Item.Durability = FMath::Min(S->Weapon->DurabilityMax, S->Item.Durability + Points);
    Bag->OnArms.Broadcast();
    return true;
}

float UObolonArsenal::GetCycle() const
{
    const UObolonWeapon* W = GetWeapon();
    if (!W || !W->IsGun()) return 0;
    if (W->GetAnim().bHandCycle) { const float T = GetHandCycle(); return T > .3f && T < .8f ? FMath::Sin((T - .3f) * 2 * PI) : 0; }
    const float T = GetTimeSinceShot() / FMath::Max(.02f, W->GetAnim().CycleTime);
    if (!W->ActionTurn.IsNearlyZero()) return T < 1 ? FMath::SmoothStep(0.f, 1.f, T) : 0; // барабан проворачивается на одну камору и дальше выглядит так же
    return T < 1 ? FMath::Sin(T * PI) : 0;
}

float UObolonArsenal::GetHandCycle() const
{
    const UObolonWeapon* W = GetWeapon();
    if (!W || !W->IsGun() || !W->GetAnim().bHandCycle || GetAmmo() <= 0) return 0;
    const float T = (GetTimeSinceShot() - .18f) / FMath::Max(.1f, W->GetInterval() - .3f);
    return T > 0 && T < 1 ? T : 0;
}

float UObolonArsenal::GetSpread() const
{
    const UObolonWeapon* W = GetWeapon();
    if (!W) return 0;
    const ACharacter* C = GetOwner<ACharacter>();
    return (W->BaseSpread + ShotSpread + BodySpread) * (C && C->bIsCrouched ? W->CrouchMultiplier : 1.f) * FMath::Lerp(1.f, Runtime.AimMultiplier, AimAlpha) * Runtime.SpreadScale * (Effects ? Effects->GetSpreadScale() : 1.f);
}

float UObolonArsenal::GetTimeSinceShot() const { return GetWorld()->GetTimeSeconds() - LastShot; }

void UObolonArsenal::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const UObolonWeapon* W = GetWeapon();
    if (!W) return;
    if (EquipLeft > 0 && EquipWait > 0) EquipWait -= Dt;
    else if (EquipLeft > 0)
    {
        EquipWait = 0;
        const bool bWas = IsStowing();
        EquipLeft = FMath::Max(0.f, EquipLeft - Dt * GetHaste());
        if (bWas && !IsStowing()) ShowHand();
    }
    if (ReloadLeft > 0)
    {
        const float Was = GetReloadProgress();
        ReloadLeft = FMath::Max(0.f, ReloadLeft - Dt);
        UpdateReload(Was);
        if (ReloadLeft <= 0) if (FObolonWeaponInstance* I = Item())
        {
            I->CurrentAmmo += Bag->TakeRounds(W->GetAmmoType(), Runtime.MagazineSize - I->CurrentAmmo);
            Hand.CurrentAmmo = I->CurrentAmmo;
        }
    }
    if (RaiseWait >= 0 && ((RaiseWait += Dt) > .1f || !MustRaise()))
    {
        RaiseWait = -1;
        if (GetAmmo() > 0 && !IsFireBarred() && !(Effects && Effects->IsStunned())) Shoot();
    }
    AimAlpha = FMath::FInterpConstantTo(AimAlpha, IsAiming() ? 1.f : 0.f, Dt, 1 / FMath::Max(.02f, Runtime.AimTime));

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
    Model = CreateDefaultSubobject<UObolonWeaponDisplayComponent>(TEXT("Model"));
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
    // Чей-то экземпляр: имя объекта мира даёт один и тот же ID при каждой загрузке ячейки.
    if (const FString Arm = O.Param(TEXT("Weapon")); !Arm.IsEmpty())
    {
        Item = FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(FName(*Arm)), O.Number(TEXT("Durability"), 80));
        Item.InstanceID = FGuid::NewDeterministicGuid(O.ObjectId.ToString());
        TArray<FString> Mods;
        O.Param(TEXT("Mods")).ParseIntoArray(Mods, TEXT(","));
        for (const FString& M : Mods) Item.InstalledAttachments.Add(FName(*M));
    }
    GearID = FName(*O.Param(TEXT("Gear")));
    GearShare = O.Number(TEXT("Share"), 1);
    if (Item.IsValid() || !GearID.IsNone()) { RespawnTime = 0; Lay(); return; }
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

// Лежит на боку и ждёт кнопки: ни покачивания, ни касания.
void AObolonPickup::Lay()
{
    SetActorTickEnabled(false);
    Trigger->SetSphereRadius(24);
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    ObolonUse::Mark(Trigger, false);
    Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (Item.IsValid())
    {
        Model->Show(Item);
        const FBox Box = Model->GetBox();
        // На левый бок: ствол вдоль X, середина оружия — над точкой, где оно лежит.
        const FQuat Side = FRotator(0, 0, -86).Quaternion();
        const FBox Lies = Box.TransformBy(FTransform(Side));
        Model->SetRelativeLocationAndRotation(FVector(-Lies.GetCenter().X, -Lies.GetCenter().Y, -Lies.Min.Z), Side);
    }
    else if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(GearID))
    {
        UStaticMesh* Mesh = A->ShelfMesh.LoadSynchronous();
        if (!Mesh && A->Parts.Num()) Mesh = A->Parts[0].Mesh.LoadSynchronous();
        ShowThing(Mesh);
    }
    else if (const FObolonItemDefinition* D = UObolonInventory::Define(ItemId)) ShowThing(D->Mesh.LoadSynchronous());
}

void AObolonPickup::ShowThing(UStaticMesh* Mesh)
{
    Thing->SetStaticMesh(Mesh);
    if (Mesh) Thing->SetRelativeLocation(FVector(-Mesh->GetBoundingBox().GetCenter().X, -Mesh->GetBoundingBox().GetCenter().Y, -Mesh->GetBoundingBox().Min.Z));
}

FObolonPacked AObolonPickup::Describe() const
{
    FObolonPacked P;
    P.ItemID = ItemId;
    P.Count = ItemId.IsNone() ? 0 : Count;
    P.Weapon = Item;
    if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(GearID)) { P.GearID = GearID; P.GearInstance = GearInstance; P.Durability = A->MaxDurability * GearShare; }
    return P;
}

AObolonPickup* AObolonPickup::Lay(UWorld* World, const FTransform& At, const FObolonPacked& What, const TArray<FObolonPacked>& In)
{
    if (!World || (!What.Weapon.IsValid() && What.GearID.IsNone() && What.ItemID.IsNone())) return nullptr;
    AObolonPickup* P = World->SpawnActorDeferred<AObolonPickup>(StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    P->Item = What.Weapon;
    P->GearID = What.GearID;
    P->GearInstance = What.GearInstance.IsValid() ? What.GearInstance : FGuid::NewGuid();
    if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(What.GearID)) P->GearShare = A->MaxDurability > 0 ? FMath::Clamp(What.Durability / A->MaxDurability, 0.f, 1.f) : 1;
    P->ItemId = What.ItemID;
    P->Count = P->First = FMath::Max(1, What.Count);
    P->Inside = In;
    P->RespawnTime = 0;
    P->bDropped = true;
    P->FinishSpawning(At, true);
    return P;
}

// Перед ногами, но не за стеной и не на весу.
static FTransform Before(const AActor* Who)
{
    const UWorld* World = Who->GetWorld();
    const FVector From = Who->GetActorLocation(), Way = Who->GetActorForwardVector();
    FCollisionQueryParams Q(TEXT("ObolonDrop"), false, Who);
    FHitResult Hit;
    FVector At = From + Way * 80;
    if (World->LineTraceSingleByChannel(Hit, From, At, ECC_Visibility, Q)) At = Hit.ImpactPoint - Way * 25;
    if (World->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 20), At - FVector(0, 0, 400), ECC_Pawn, Q)) At = Hit.ImpactPoint;
    // Второе ложится рядом с первым, а не в него.
    int32 Here = 0;
    for (TActorIterator<AObolonPickup> It(Who->GetWorld()); It; ++It) Here += It->bDropped && !It->IsActorBeingDestroyed() && FVector::DistSquared(It->GetActorLocation(), At) < FMath::Square(60);
    if (Here) At += FRotator(0, Who->GetActorRotation().Yaw + 90 + Here * 137, 0).Vector() * FMath::Min(24.f + Here * 6, 55.f);
    return FTransform(FRotator(0, Who->GetActorRotation().Yaw + 70 + Here * 40, 0), At);
}

AObolonPickup* AObolonPickup::Drop(const AActor* Who, const FObolonWeaponInstance& What) 
{
    FObolonPacked P;
    P.Weapon = What;
    return Who ? Lay(Who->GetWorld(), Before(Who), P, {}) : nullptr;
}

AObolonPickup* AObolonPickup::DropGear(const AActor* Who, const FObolonGearItem& G)
{
    FObolonPacked P;
    P.GearID = G.GearID;
    P.GearInstance = G.InstanceID;
    P.Durability = G.Durability;
    return Who ? Lay(Who->GetWorld(), Before(Who), P, G.Inside) : nullptr;
}

AObolonPickup* AObolonPickup::DropItem(const AActor* Who, FName Id, int32 N)
{
    FObolonPacked P;
    P.ItemID = Id;
    P.Count = N;
    return Who && N > 0 ? Lay(Who->GetWorld(), Before(Who), P, {}) : nullptr;
}

void AObolonPickup::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    if (!IsHandTaken()) return; // новое оружие берётся само, на ходу
    const auto& S = UObolonInteractionSettings::Get();
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    D.MaxDistance = S.ItemDistance;
    D.Priority = S.PriorityItem;
    ObolonUse::Fill(D, TEXT("Item.Take"), EObolonInteractionType::Pickup, FText::FromString(TEXT("Подобрать")));
    if (Item.IsValid())
    {
        const UObolonWeapon* W = Item.GetWeapon();
        D.DisplayName = W ? W->DisplayName : FText::FromName(Item.WeaponID);
        FString Info = FString::Printf(TEXT("%s, %.0f %%"), *ObolonWeaponText::Wear(Item.GetWear()).ToString(), Item.Durability);
        if (W && W->IsGun()) Info += FString::Printf(TEXT(" · патроны %d"), Item.CurrentAmmo);
        if (Item.InstalledAttachments.Num()) Info += FString::Printf(TEXT(" · модификаций %d"), Item.InstalledAttachments.Num());
        D.Details = FText::FromString(Info);
        if (P && !P->Inventory->HasWeaponRoom(W)) ObolonUse::Deny(D, FText::FromString(UObolonInventory::SizeOf(W) ? TEXT("Нет места") : TEXT("Нет свободного крепления")));
        return;
    }
    if (!GearID.IsNone())
    {
        if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(GearID))
        {
            D.DisplayName = A->DisplayName;
            D.Details = FText::FromString(A->MaxDurability > 0 ? FString::Printf(TEXT("Защита %.0f %%, прочность %.0f"), A->Protection * 100, A->MaxDurability * GearShare)
                : A->ExtraSlots > 0 ? FString::Printf(TEXT("Ячеек %d, внутри вещей %d"), A->ExtraSlots, Inside.Num()) : TEXT("Без защиты"));
        }
        return;
    }
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* Def = Set ? Set->Find(ItemId) : nullptr;
    D.DisplayName = ObolonText::Item(ItemId, Count);
    if (Def) { D.Icon = Def->Icon; D.Details = Def->Description; }
    if (P && !P->Inventory->Room(ItemId)) ObolonUse::Deny(D, P->Inventory->WhyNot(ItemId));
}

void AObolonPickup::GetHighlightParts(TArray<UMeshComponent*>& Parts) const
{
    if (Item.IsValid()) Parts.Append(Model->GetParts());
    else Parts.Add(Thing);
}

FVector AObolonPickup::GetInteractionPoint(const FVector& Hit) const { return Item.IsValid() ? GetActorLocation() + FVector(0, 0, 5) : Thing->GetStaticMesh() ? Thing->Bounds.Origin : Hit; }

void AObolonPickup::OnUsed_Implementation(AActor* Who)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!IsHandTaken() || !P || IsActorBeingDestroyed()) return;
    if (Item.IsValid())
    {
        UObolonArsenal* Arsenal = Who ? Who->FindComponentByClass<UObolonArsenal>() : nullptr;
        if (!Arsenal || !Arsenal->AddInstance(Item, !Arsenal->GetItem())) { P->Say(FText::FromString(TEXT("Нет места"))); return; }
        AObolonFx::Get(this)->Play(LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Pickup.S_Pickup")), GetActorLocation(), .8f);
        Item = FObolonWeaponInstance();
        Destroy();
        return;
    }
    if (!GearID.IsNone())
    {
        const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(GearID);
        FObolonGearItem G = FObolonGearItem::Make(A);
        G.Durability *= GearShare;
        G.Inside = Inside;
        if (GearInstance.IsValid()) G.InstanceID = GearInstance;
        auto* Gear = Who ? Who->FindComponentByClass<UObolonEquipmentComponent>() : nullptr;
        // Пустое место на теле — сразу надеть, занятое — в сумку.
        const bool bPut = A && Gear && !Gear->GetWorn(A->Slot) ? Gear->Wear(G) : P->Inventory->AddGear(G);
        if (!bPut) { P->Say(FText::FromString(Inside.Num() ? TEXT("С вещами внутри в рюкзак не кладётся") : TEXT("Нет места"))); return; }
        ObolonState::Play(this, TEXT("Take"), .7f);
        Destroy();
        return;
    }
    const int32 N = P->Inventory->Add(ItemId, Count); // сначала в сумку, потом с полки
    if (N <= 0) { P->Say(P->Inventory->WhyNot(ItemId)); return; }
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
    if (!ItemId.IsNone()) { SetActorTickEnabled(false); if (bDropped) Lay(); return; }
    if (IsHandTaken()) { Lay(); return; }
    if (Weapon) Model->Show(FObolonWeaponInstance::Make(Weapon));
}

void AObolonPickup::BeginPlay()
{
    Super::BeginPlay();
    if (!ItemId.IsNone()) { SetActorTickEnabled(false); if (bDropped) Lay(); return; }
    if (IsHandTaken()) { Lay(); return; }
    if (Weapon) Model->Show(FObolonWeaponInstance::Make(Weapon));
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
    if (IsHidden() || IsHandTaken() || !Pawn || !Pawn->IsPlayerControlled()) return;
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
