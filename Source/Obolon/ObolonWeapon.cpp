#include "ObolonWeapon.h"
#include "ObolonCharge.h"
#include "ObolonExplore.h"
#include "ObolonCharacter.h"
#include "ObolonFx.h"
#include "ObolonGear.h"
#include "ObolonInteract.h"
#include "ObolonMountable.h"
#include "ObolonStats.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void FObolonPart::Build(USceneComponent* Parent, const TArray<FObolonPart>& Parts, bool bKeep, const FVector& At)
{
    TArray<USceneComponent*> Old;
    if (!bKeep) Parent->GetChildrenComponents(false, Old);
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
        C->SetRelativeTransform(FTransform(P.Rotation, At + P.Center, P.Size / 100));
        if (Tint)
        {
            UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Tint, C);
            M->SetVectorParameterValue(TEXT("Tint"), FLinearColor::FromSRGBColor(P.Color));
            C->SetMaterial(0, M);
        }
        C->RegisterComponent();
    }
}

void UObolonWeapon::Show(USceneComponent* Parent, const FObolonSlot* Slot) const
{
    FObolonPart::Build(Parent, Model ? TArray<FObolonPart>() : Parts);
    if (Model)
    {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Parent->GetOwner(), NAME_None, RF_Transient);
        C->SetupAttachment(Parent);
        C->SetStaticMesh(Model);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision); // своё оружие пулю не ловит
        C->SetCanEverAffectNavigation(false);
        C->SetRelativeTransform(ModelAt);
        C->RegisterComponent();
    }
    const UObolonGear* G = Slot && Slot->Mods.Num() ? UObolonGear::Get() : nullptr;
    if (!G) return;
    for (const auto& M : Slot->Mods)
        if (const FObolonMod* Mod = G->FindMod(M.Value))
        {
            const FVector At = Mod->Place == EObolonModSlot::Muzzle ? Muzzle : Mod->Place == EObolonModSlot::Sight ? SightPoint : Mod->Place == EObolonModSlot::Magazine ? LoadPoint : FVector::ZeroVector;
            FObolonPart::Build(Parent, Mod->Parts, true, At);
        }
}

// ---------------------------------------------------------------- Арсенал

UObolonArsenal::UObolonArsenal()
{
    PrimaryComponentTick.bCanEverTick = true;
    StartWeapons.Add(TSoftObjectPtr<UObolonWeapon>(FSoftObjectPath(TEXT("/Game/Weapons/DA_Rifle.DA_Rifle"))));
    FistsWeapon = TSoftObjectPtr<UObolonWeapon>(FSoftObjectPath(TEXT("/Game/Weapons/DA_Fists.DA_Fists")));
}

void UObolonArsenal::BeginPlay()
{
    Super::BeginPlay();
    HitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Hit.S_Hit"));
    HeadSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Head.S_Head"));
    Gear = UObolonGear::Get(); // читается сейчас, а не при первом выстреле
    if (FPackageName::DoesPackageExist(FistsWeapon.ToSoftObjectPath().GetLongPackageName())) Fists = FObolonSlot::Make(FistsWeapon.LoadSynchronous(), 0);
    for (const TSoftObjectPtr<UObolonWeapon>& Soft : StartWeapons)
    {
        if (UObolonWeapon* W = Soft.LoadSynchronous()) Slots.Add(FObolonSlot::Make(W, W->StartReserve));
        else UE_LOG(LogTemp, Error, TEXT("Weapon settings %s are missing. Run Tools/UE_Weapons.py."), *Soft.ToString());
    }
    Equip(0);
}

void UObolonArsenal::EndPlay(const EEndPlayReason::Type Reason)
{
    Halt();
    Super::EndPlay(Reason);
}

UAudioComponent* UObolonArsenal::Play(USoundBase* Sound, float Volume) const
{
    return Sound ? AObolonFx::Get(this)->Play(Sound, GetOwner()->GetActorLocation(), Volume) : nullptr;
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
        if (W->bAutomatic || Wait < 0.15f) Timers.SetTimer(FireTimer, this, &UObolonArsenal::Fire, Now.GetInterval(), W->bAutomatic, Wait);
        return;
    }
    if (W->bAutomatic) Timers.SetTimer(FireTimer, this, &UObolonArsenal::Fire, Now.GetInterval(), true);
    Fire();
}

void UObolonArsenal::Halt()
{
    bTrigger = false;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(FireTimer);
    bAim = false;
    RaiseWait = -1;
    CancelReload();
    SwingLeft = 0; // непущенная граната остаётся в запасе
    CycleAt = 1;
    Struck.Reset();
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

static FVector ChestOf(const APawn* Pawn)
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn);
    return Who ? Who->GetChest() : Pawn->GetPawnViewLocation();
}

bool UObolonArsenal::TraceShot(const FVector& Dir, FHitResult& Hit, FVector& End, bool& bFromMuzzle) const
{
    const APawn* Pawn = GetOwner<APawn>();
    const float Range = Now.Range;
    FCollisionQueryParams Q(TEXT("ObolonShot"), true, Pawn);
    Q.bReturnPhysicalMaterial = true;
    auto Trace = [&](const FVector& A, const FVector& B) { return GetWorld()->LineTraceSingleByChannel(Hit, A, B, ECC_Visibility, Q); };
    FVector Eye, Centre;
    LookOf(Pawn, Eye, Centre);
    // 1. Точка цели: куда смотрит игрок.
    const FVector Goal = Trace(Eye, Eye + Dir * Range) ? Hit.ImpactPoint : Eye + Dir * Range;
    // 2. Не за преградой ли уже конец ствола.
    const FVector Chest = Cast<AObolonCharacter>(Pawn) ? ChestOf(Pawn) : Eye, Muzzle = MuzzlePoint ? MuzzlePoint->GetComponentLocation() : Chest;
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
    const EObolonAttack Attack = GetWeapon()->Attack;
    // Граната летит недалеко, заряд ставят под ноги, рукой достают на шаг. Дальняя лошадь им не мешает.
    const float Reach = Attack == EObolonAttack::Shot ? Now.Range : Attack == EObolonAttack::Melee ? Now.Range + 60 : GetWeapon()->BlastRadius + (Attack == EObolonAttack::Throw ? 900 : 0);
    // Лошадь под прицелом или на пути пули.
    if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * Reach, ECC_Visibility, FCollisionQueryParams(TEXT("ObolonFireBar"), true, Pawn)) && IsHorse(Hit.GetActor())) return true;
    if (Attack != EObolonAttack::Shot) return false;
    bool bFromMuzzle;
    return TraceShot(Dir, Hit, End, bFromMuzzle) && IsHorse(Hit.GetActor());
}

void UObolonArsenal::Fire()
{
    const UObolonWeapon* W = GetWeapon();
    if (!W || EquipLeft > 0 || ReloadLeft > 0 || SwingLeft > 0) return;
    if (IsFireBarred()) return; // очередь продолжится, когда прицел уйдёт с лошади
    if (!W->UsesAmmo()) { StartSwing(); return; }
    if (GetAmmo() > 0)
    {
        if (W->Attack != EObolonAttack::Shot) StartSwing();
        else if (RaiseWait >= 0) return;
        else if (MustRaise()) RaiseWait = 0; // выстрелит TickComponent, когда ствол поднимется
        else Shoot();
        return;
    }
    if (Reload()) return;
    Play(W->EmptySound);
    GetWorld()->GetTimerManager().ClearTimer(FireTimer);
}

// Пистолет опущен к бедру: рука сначала поднимает его. Длинное оружие стреляет сразу: поза на время расчёта встаёт к плечу, а видимый подъём догоняет её за 0,1 с.
bool UObolonArsenal::MustRaise() const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetOwner());
    return Who && GetWeapon()->Hold != EObolonHold::Shoulder && Who->GetGunReady() < .6f;
}

float UObolonArsenal::GetCycle() const
{
    const UObolonWeapon* W = GetWeapon();
    return W && CycleAt < 1 && W->Attack == EObolonAttack::Shot ? CycleAt : -1;
}

// Износ — один раз за атаку, сколько бы дробин ни вылетело.
void UObolonArsenal::Wear()
{
    FObolonSlot* S = Slot();
    if (!S || S->Weapon->WearPerAttack <= 0) return;
    S->Condition = FMath::Max(0.f, S->Condition - S->Weapon->WearPerAttack);
    Now = FObolonGunStats::Of(*S);
}

// Отметка на прицеле и щелчок: из ответа Combat, а не из догадок оружия.
void UObolonArsenal::Mark(const FObolonWound& W, bool bNew)
{
    if (!W.bAlive) return;
    const bool bHead = W.Zone == EObolonZone::Head;
    HitMark = {GetWorld()->GetTimeSeconds(), bHead || (!bNew && HitMark.bHead), W.bKill || (!bNew && HitMark.bKill)};
}

void UObolonArsenal::Shoot()
{
    const UObolonWeapon* W = GetWeapon();
    APawn* Pawn = GetOwner<APawn>();
    if (!Pawn) return;
    const double Time = GetWorld()->GetTimeSeconds();
    --Slot()->Ammo;
    ++ShotCount;
    NextShot = Time + Now.GetInterval();
    LastShot = Time;
    CycleAt = 0;

    AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn);
    const float Ready = Who ? Who->GetGunReady() : 1;
    if (Who) Who->RaiseGun();
    FVector From, Aim;
    LookOf(Pawn, From, Aim);
    const FVector Muzzle = MuzzlePoint ? MuzzlePoint->GetComponentLocation() : From + Aim.Rotation().RotateVector(FVector(45, 14, -16));
    const float Cone = FMath::DegreesToRadians(GetSpread());
    AObolonFx* Fx = AObolonFx::Get(this);
    bool bHit = false, bImpact = false;
    for (int32 I = 0; I < W->Pellets; ++I)
    {
        // Разброс — один раз, вокруг взгляда. Дальше пуля летит точно.
        const FVector Look = FMath::VRandCone(Aim, Cone);
        FHitResult Hit;
        FVector End;
        bool bFromMuzzle = false;
        const bool bBlocked = TraceShot(Look, Hit, End, bFromMuzzle);
        if (bFromMuzzle && !(Now.bSilenced && I)) Fx->Tracer(Muzzle, End, W->TracerColor);
        if (!bBlocked || !Hit.GetActor() || IsHorse(Hit.GetActor())) continue; // дробь по краю разброса лошадь не трогает

        Fx->Impact(Hit, Hit.GetActor()->FindComponentByClass<UObolonStats>() != nullptr, !bImpact);
        bImpact = true;
        FObolonStrike S;
        S.Base = Now.Damage;
        S.HeadMultiplier = Now.HeadMultiplier;
        S.Harm = W->Harm;
        S.Dir = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
        S.Hit = Hit;
        S.Bleed = W->Bleed;
        const FObolonWound Wound = UObolonCombatComponent::Strike(Hit.GetActor(), S, Pawn->GetController(), Pawn);
        Mark(Wound, !bHit);
        bHit |= Wound.bAlive;
    }
    if (bHit && Pawn->IsPlayerControlled()) UGameplayStatics::PlaySound2D(this, HitMark.bHead ? HeadSound : HitSound, 0.7f);
    USoundBase* Sound = W->FireSound;
    if (const int32 N = W->FireSounds.Num())
    {
        LastFire = N > 1 && LastFire >= 0 ? (LastFire + FMath::RandRange(1, N - 1)) % N : FMath::RandHelper(N);
        Sound = W->FireSounds[LastFire];
    }
    if (Sound) Fx->Play(Sound, Muzzle, W->FireVolume * Now.Loudness, false, Now.bSilenced ? .82f : 1);

    ShotSpread = FMath::Min(ShotSpread + Now.SpreadPerShot, Now.MaxShotSpread);
    const float Kick = FMath::Lerp(1.f, W->AimRecoilMultiplier, AimAlpha);
    KickUp += Now.RecoilUp * Kick;
    KickSide += FMath::FRandRange(-1.f, 1.f) * Now.RecoilSide * Kick;
    OnShot.Broadcast();
    if (Who) Who->EaseGun(Ready);
    Wear();
}

// ---------------------------------------------------------------- Удар, бросок, закладка

void UObolonArsenal::StartSwing()
{
    const UObolonWeapon* W = GetWeapon();
    const double Time = GetWorld()->GetTimeSeconds();
    SwingLeft = Now.GetInterval();
    NextShot = Time + SwingLeft;
    LastShot = Time;
    ++SwingCount;
    ++ShotCount;
    bReleased = bWallHit = false;
    Struck.Reset();
    if (W->FireSound) Play(W->FireSound, W->FireVolume);
}

void UObolonArsenal::RunSwing(float Dt)
{
    const UObolonWeapon* W = GetWeapon();
    const float Was = GetSwing();
    SwingLeft = FMath::Max(0.f, SwingLeft - Dt);
    const float At = SwingLeft > 0 ? GetSwing() : 1;
    LastShot = GetWorld()->GetTimeSeconds(); // оружие поднято, пока рука работает
    if (W->Attack == EObolonAttack::Melee)
    {
        // Кадр мог перешагнуть всю активную фазу: один замер в ней будет обязательно.
        if (At >= W->HitFrom && Was <= W->HitTo) Cut();
    }
    else if (!bReleased && At >= W->HitFrom)
    {
        bReleased = true;
        if (Release()) { --Slot()->Ammo; Wear(); }
    }
    if (SwingLeft <= 0 && W->UsesAmmo() && GetAmmo() <= 0) Reload(); // следующая граната — в руку
}

// Объём от груди вдоль взгляда. Одна цель — один раз за взмах, укрытие между ней и героем удар держит.
void UObolonArsenal::Cut()
{
    const UObolonWeapon* W = GetWeapon();
    APawn* Pawn = GetOwner<APawn>();
    FVector From, Dir;
    LookOf(Pawn, From, Dir);
    const FVector Chest = ChestOf(Pawn);
    const FVector Way = (From + Dir * (Now.Range + 40) - Chest).GetSafeNormal(UE_SMALL_NUMBER, Dir), End = Chest + Way * Now.Range;
    FCollisionQueryParams Q(TEXT("ObolonCut"), true, Pawn);
    Q.bReturnPhysicalMaterial = true;
    TArray<FHitResult> Hits;
    // Точный луч первым: он и назовёт зону, в которую смотрит игрок.
    FHitResult Straight;
    if (GetWorld()->LineTraceSingleByChannel(Straight, Chest, End, ECC_Visibility, Q)) Hits.Add(Straight);
    TArray<FHitResult> Wide;
    GetWorld()->SweepMultiByObjectType(Wide, Chest, End, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(W->HitRadius), Q);
    Hits.Append(Wide);
    bool bHit = false;
    for (FHitResult& Hit : Hits)
    {
        AActor* A = Hit.GetActor();
        if (!A || A == Pawn || Struck.Contains(A) || IsHorse(A) || !A->FindComponentByClass<UObolonStats>()) continue;
        const FVector Point = Hit.bStartPenetrating || Hit.ImpactPoint.IsZero() ? Hit.GetComponent()->Bounds.Origin : FVector(Hit.ImpactPoint);
        FHitResult Wall;
        // Не луч, а тонкий шар: точный луч проскакивает стену ровно по ребру между её треугольниками.
        if (GetWorld()->SweepSingleByChannel(Wall, Chest, Point, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(2), Q) && Wall.GetActor() != A) continue; // за укрытием
        Struck.Add(A);
        FObolonStrike S;
        S.Base = Now.Damage;
        S.HeadMultiplier = Now.HeadMultiplier;
        S.Harm = W->Harm;
        S.Dir = Way;
        S.Hit = Hit;
        S.Hit.ImpactPoint = Point;
        S.Bleed = W->Bleed;
        const FObolonWound Wound = UObolonCombatComponent::Strike(A, S, Pawn->GetController(), Pawn);
        AObolonFx::Get(this)->Impact(S.Hit, true, true, false);
        Mark(Wound, !bHit);
        bHit |= Wound.bAlive;
    }
    if (bHit)
    {
        if (Pawn->IsPlayerControlled()) UGameplayStatics::PlaySound2D(this, HitMark.bHead ? HeadSound : HitSound, .7f);
        if (Struck.Num() == 1 && !bWallHit) Wear();
        bWallHit = true; // стену этот взмах уже не ищет
    }
    else if (!bWallHit && Struck.IsEmpty() && Straight.bBlockingHit && !IsHorse(Straight.GetActor()))
    {
        bWallHit = true;
        AObolonFx::Get(this)->Impact(Straight, false, true, W->Harm == EObolonHarm::Blade);
        Wear();
    }
}

// Граната летит из руки, заряд ложится на поверхность. false — места нет, предмет цел.
bool UObolonArsenal::Release()
{
    APawn* Pawn = GetOwner<APawn>();
    FVector From, Dir;
    LookOf(Pawn, From, Dir);
    const FVector Hand = MuzzlePoint ? MuzzlePoint->GetComponentLocation() : ChestOf(Pawn);
    return AObolonCharge::Launch(Pawn, *GetWeapon(), Now.Damage, ChestOf(Pawn), Hand, Dir) != nullptr;
}

// ---------------------------------------------------------------- Перезарядка и смена

bool UObolonArsenal::Reload()
{
    if (ReloadLeft > 0) return true;
    const UObolonWeapon* W = GetWeapon();
    if (!W || !W->UsesAmmo() || EquipLeft > 0 || SwingLeft > 0 || GetAmmo() >= Now.MagazineSize || GetReserve() <= 0) return false;
    ReloadLeft = Now.ReloadTime;
    RaiseWait = -1;
    CycleAt = 1;
    if (W->ReloadCues.IsEmpty()) ReloadVoices.Add(Play(W->ReloadSound));
    else RunCues(W->ReloadCues, -1, 0);
    return true;
}

void UObolonArsenal::RunCues(const TArray<FObolonCue>& Cues, float From, float To)
{
    for (const FObolonCue& C : Cues) if (C.At > From && C.At <= To && C.Sound) ReloadVoices.Add(Play(C.Sound, C.Volume));
}

void UObolonArsenal::CancelReload()
{
    ReloadLeft = 0;
    for (UAudioComponent* V : ReloadVoices) if (IsValid(V) && V->IsPlaying()) V->FadeOut(.08f, 0);
    ReloadVoices.Reset();
}

void UObolonArsenal::Equip(int32 Index)
{
    if (!Slots.IsValidIndex(Index) || (Index == Current && !bBare)) return;
    Current = Index;
    bBare = false;
    Take();
}

void UObolonArsenal::SetBare(bool bOn)
{
    if (bOn == bBare || (bOn ? !Fists.Weapon : !Slots.IsValidIndex(Current))) return;
    bBare = bOn;
    Take();
}

// В руках другое: незаконченное пропадает, числа пересчитываются.
void UObolonArsenal::Take()
{
    CancelReload();
    RaiseWait = -1;
    ++TakeCount;
    ShotSpread = AimAlpha = SwingLeft = 0;
    CycleAt = 1;
    const FObolonSlot* S = GetSlot();
    Now = S ? FObolonGunStats::Of(*S) : FObolonGunStats();
    EquipLeft = Now.EquipTime;
    NextShot = 0;
    if (S)
    {
        Play(S->Weapon->EquipSound);
        // Зажатый спуск продолжит стрелять только из автоматического.
        if (bTrigger) { GetWorld()->GetTimerManager().ClearTimer(FireTimer); if (S->Weapon->bAutomatic) StartFire(); }
    }
    OnEquipped.Broadcast();
}

void UObolonArsenal::Cycle(int32 Step)
{
    if (bBare) { SetBare(false); return; }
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
    return AddInstance(FObolonSlot::Make(Weapon, Weapon->StartReserve));
}

bool UObolonArsenal::AddInstance(const FObolonSlot& New, bool bEquip)
{
    if (!New.Weapon || !New.Id.IsValid() || FindInstance(New.Id) != INDEX_NONE) return false;
    const int32 I = Slots.Add(New);
    if (bEquip || Current == INDEX_NONE) Equip(I);
    return true;
}

bool UObolonArsenal::RemoveInstance(const FGuid& Id, FObolonSlot& Out)
{
    const int32 I = FindInstance(Id);
    if (I == INDEX_NONE) return false;
    Out = Slots[I];
    const bool bHeld = I == Current;
    Slots.RemoveAt(I);
    if (I < Current || Current >= Slots.Num()) --Current;
    if (Slots.IsEmpty()) { Current = INDEX_NONE; bBare = Fists.Weapon != nullptr; }
    if (bHeld) Take();
    return true;
}

int32 UObolonArsenal::AddAmmo(FName Type, int32 Count)
{
    FObolonSlot* S = Slot();
    if (!S || Type.IsNone() || S->Weapon->AmmoType != Type) return 0;
    const int32 N = FMath::Clamp(S->Weapon->MaxReserve - S->Reserve, 0, FMath::Max(0, Count));
    S->Reserve += N;
    return N;
}

bool UObolonArsenal::SetMod(EObolonModSlot Place, FName Mod, int32 MaxSpill, FName& Old, int32& Spill, FString& Why)
{
    FObolonSlot* S = Slot();
    const UObolonGear* G = UObolonGear::Get();
    Old = NAME_None;
    Spill = 0;
    if (!S || !G || bBare) { Why = TEXT("Возьмите оружие в руки"); return false; }
    if (!Mod.IsNone())
    {
        const FObolonMod* M = G->FindMod(Mod);
        if (!M || M->Place != Place || !S->Weapon->ModSlots.Contains(Place) || !M->Fits.Contains(S->Weapon->Category)) { Why = TEXT("К этому оружию не подходит"); return false; }
    }
    FObolonSlot Next = *S;
    Next.Mods.RemoveAndCopyValue(Place, Old);
    if (Mod.IsNone() && Old.IsNone()) { Why = TEXT("Здесь ничего не стоит"); return false; }
    if (!Mod.IsNone()) Next.Mods.Add(Place, Mod);
    // Магазин стал меньше: лишнее — в запас, чему и там нет места — тому, кто зовёт.
    const int32 Extra = FMath::Max(0, Next.Ammo - FObolonGunStats::Of(Next).MagazineSize), Fits = FMath::Min(Extra, FMath::Max(0, Next.Weapon->MaxReserve - Next.Reserve));
    if (Extra - Fits > MaxSpill) { Old = NAME_None; Why = TEXT("Некуда деть патроны из магазина"); return false; }
    Next.Ammo -= Extra;
    Next.Reserve += Fits;
    Spill = Extra - Fits;
    CancelReload();
    *S = Next;
    Now = FObolonGunStats::Of(*S);
    OnEquipped.Broadcast(); // новый вид
    return true;
}

void UObolonArsenal::SetSlots(const TArray<FObolonSlot>& In, int32 Index, bool bInBare)
{
    Halt();
    Slots.Reset();
    TSet<FGuid> Seen;
    for (const FObolonSlot& S : In)
    {
        bool bTwice = false;
        if (!S.Weapon || !S.Id.IsValid()) continue;
        Seen.Add(S.Id, &bTwice);
        if (!bTwice) Slots.Add(S);
    }
    Current = Slots.IsEmpty() ? INDEX_NONE : FMath::Clamp(Index, 0, Slots.Num() - 1);
    bBare = Fists.Weapon && (bInBare || Slots.IsEmpty());
    Take();
}

float UObolonArsenal::GetSpread() const
{
    const UObolonWeapon* W = GetWeapon();
    if (!W) return 0;
    const ACharacter* C = GetOwner<ACharacter>();
    return (Now.BaseSpread + ShotSpread + BodySpread) * (C && C->bIsCrouched ? W->CrouchMultiplier : 1.f) * FMath::Lerp(1.f, Now.AimMultiplier, AimAlpha);
}

float UObolonArsenal::GetTimeSinceShot() const { return GetWorld()->GetTimeSeconds() - LastShot; }

void UObolonArsenal::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const UObolonWeapon* W = GetWeapon();
    if (!W) return;
    EquipLeft = FMath::Max(0.f, EquipLeft - Dt);
    if (ReloadLeft > 0)
    {
        const float Was = GetReloadProgress();
        ReloadLeft -= Dt;
        RunCues(W->ReloadCues, Was, ReloadLeft > 0 ? GetReloadProgress() : 1);
        if (ReloadLeft <= 0)
        {
            FObolonSlot& S = *Slot();
            const int32 N = FMath::Max(0, FMath::Min(Now.MagazineSize - S.Ammo, S.Reserve));
            S.Ammo += N;
            S.Reserve -= N;
            ReloadLeft = 0;
            ReloadVoices.Reset();
        }
    }
    if (SwingLeft > 0) RunSwing(Dt);
    if (RaiseWait >= 0 && ((RaiseWait += Dt) > .1f || !MustRaise()))
    {
        RaiseWait = -1;
        if (GetAmmo() > 0 && !IsFireBarred())
        {
            Shoot();
            if (bTrigger && W->bAutomatic) GetWorld()->GetTimerManager().SetTimer(FireTimer, this, &UObolonArsenal::Fire, Now.GetInterval(), true);
        }
    }
    if (CycleAt < 1 && W->Attack == EObolonAttack::Shot)
    {
        const float Was = CycleAt;
        CycleAt = FMath::Min(1.f, CycleAt + Dt / Now.GetInterval());
        if (W->CycleCues.Num()) RunCues(W->CycleCues, Was, CycleAt);
    }
    AimAlpha = FMath::FInterpConstantTo(AimAlpha, IsAiming() ? 1.f : 0.f, Dt, 1 / Now.AimTime);

    // Во время очереди разброс только растёт, потом быстро уходит.
    if (GetTimeSinceShot() > Now.GetInterval() * 1.25f) ShotSpread = FMath::Max(0.f, ShotSpread - W->SpreadRecovery * Dt);
    const ACharacter* C = GetOwner<ACharacter>();
    const float Speed = GetOwner()->GetVelocity().Size2D() / 450; // доля от обычной ходьбы
    const bool bAir = C && C->GetCharacterMovement()->IsFalling();
    BodySpread = FMath::FInterpTo(BodySpread, Now.MoveSpread * Speed + (bAir ? Now.AirSpread : 0.f), Dt, 12);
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
    if (GetTimeSinceShot() > Now.GetInterval() * 1.25f)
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
    if (bInstance)
    {
        D.DisplayName = Instance.Weapon->DisplayName;
        D.Details = FText::FromString(ObolonText::Weapon(Instance));
        D.MaxDistance = UObolonInteractionSettings::Get().ItemDistance;
        D.Priority = UObolonInteractionSettings::Get().PriorityItem;
        ObolonUse::Fill(D, TEXT("Weapon.Take"), EObolonInteractionType::Pickup, FText::FromString(TEXT("Подобрать")));
        return;
    }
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

void AObolonPickup::GetHighlightParts(TArray<UMeshComponent*>& Parts) const
{
    if (!bInstance) { Parts.Add(Thing); return; }
    TArray<USceneComponent*> All;
    Model->GetChildrenComponents(false, All);
    for (USceneComponent* C : All) if (UMeshComponent* M = Cast<UMeshComponent>(C)) Parts.Add(M);
}
FVector AObolonPickup::GetInteractionPoint(const FVector& Hit) const { return Thing->GetStaticMesh() ? Thing->Bounds.Origin : Hit; }

void AObolonPickup::SetInstance(const FObolonSlot& Slot, bool bInDropped)
{
    Instance = Slot;
    bInstance = Slot.Weapon != nullptr;
    bDropped = bInDropped;
    Weapon = Slot.Weapon;
    RespawnTime = 0;
}

AObolonPickup* AObolonPickup::Put(UWorld* World, const FObolonSlot& Slot, const FTransform& At)
{
    AObolonPickup* P = World->SpawnActorDeferred<AObolonPickup>(StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!P) return nullptr;
    P->SetInstance(Slot, true);
    P->FinishSpawning(At);
    return P;
}

// Касание и кнопка могут прийти в одном кадре: отдаёт первый, второму уже нечего.
bool AObolonPickup::TakeInstance(AActor* User)
{
    UObolonArsenal* Arsenal = User ? User->FindComponentByClass<UObolonArsenal>() : nullptr;
    if (!bInstance || bTaken || !Arsenal || !Arsenal->AddInstance(Instance)) return false;
    bTaken = true;
    AObolonFx::Get(this)->Play(LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Pickup.S_Pickup")), GetActorLocation(), 0.8f);
    Destroy();
    return true;
}

// Брошенное лежит на боку, выданное парит и вращается. Невидимая коробка ловит луч «действие».
void AObolonPickup::ShowModel()
{
    if (!Weapon) { FObolonPart::Build(Model, {}); return; }
    Weapon->Show(Model, bInstance ? &Instance : nullptr);
    if (!bInstance) return;
    if (bDropped) Model->SetRelativeRotation(FRotator(0, 0, 90));
    const FBoxSphereBounds B = Model->CalcBounds(Model->GetComponentTransform());
    FBox Box(ForceInit);
    TArray<USceneComponent*> All;
    Model->GetChildrenComponents(false, All);
    for (const USceneComponent* C : All) Box += C->Bounds.GetBox();
    if (!Box.IsValid) Box = B.GetBox();
    Thing->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Thing->SetHiddenInGame(true);
    Thing->SetWorldTransform(FTransform(FQuat::Identity, Box.GetCenter(), (Box.GetSize() + FVector(8)) / 100));
    SetActorTickEnabled(!bDropped);
}

void AObolonPickup::OnUsed_Implementation(AActor* User)
{
    if (bInstance) { TakeInstance(User); return; }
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
    ShowModel();
}

void AObolonPickup::BeginPlay()
{
    Super::BeginPlay();
    if (!ItemId.IsNone()) { SetActorTickEnabled(false); return; }
    ShowModel();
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
    if (bInstance) { if (!bDropped) TakeInstance(Other); return; }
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
