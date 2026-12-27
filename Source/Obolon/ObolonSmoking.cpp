#include "ObolonSmoking.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonMedicine.h"
#include "ObolonMelee.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountable.h"
#include "ObolonSlide.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponWheel.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/GameplayStaticsTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace ObolonSmoke
{
    constexpr float Long = 8.3f;      // сигарета от фильтра до огня, см
    constexpr float Pinched = 2.7f;   // пальцы держат её на столько от фильтра
    constexpr float ToLipsTime = .24f, ToHandTime = .34f, CockTime = .13f, FlickTime = .17f, LetAt = .5f;
    // Закуривание, секунды: пачка, сигарета из пачки, к губам, зажигалка, огонь, первая тяга, конец.
    constexpr float PackAt = .22f, PullAt = .62f, MouthAt = 1.12f, LighterAt = 1.3f, FlameAt = 1.62f, LitAt = 2.02f, FlameOff = 2.3f, LightEnd = 2.75f;
    constexpr float FlameLight = 14, EmberLight = 6; // свет у самого лица: чуть больше — и оно белое
    /** Губы на стоящем человеке (SK_Rider): фильтр уходит в них на сантиметр, сигарета смотрит вперёд, чуть вбок и вниз. */
    const FTransform Lips(FRotator(-9, 13, 0), FVector(9.7, 1.5, 157.1));

    static float Ease(float A, float B, float V) { return FMath::SmoothStep(A, B, V); }
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(); }
    /** Левая рука — зеркало правой. */
    static FVector Mirror(FVector V, int32 S) { if (!S) V.Y = -V.Y; return V; }
    static FQuat Hand(const FVector& Forward, const FVector& Up, int32 S) { return Frame(Mirror(Forward, S), Mirror(Up, S)); }
}

// ---------------------------------------------------------------- Настройка

UObolonSmokingComponent::UObolonSmokingComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // только пока есть сигарета
    auto Add = [this](const TCHAR* Id, const TCHAR* Model, FColor Color, float Burn)
    {
        FObolonCigaretteBrand& B = Brands.AddDefaulted_GetRef();
        B.ItemID = Id;
        B.Pack = Model;
        B.Color = Color;
        B.Burn = Burn;
    };
    Add(TEXT("CigObrii"), TEXT("SM_Cig_Pack_Obrii"), FColor(0xb8, 0x45, 0x2f), 1.15f);
    Add(TEXT("CigKashtan"), TEXT("SM_Cig_Pack_Kashtan"), FColor(0x49, 0x71, 0x5f), 1);
    Add(TEXT("CigTuman"), TEXT("SM_Cig_Pack_Tuman"), FColor(0x38, 0x47, 0x55), .85f);
}

AObolonCharacter* UObolonSmokingComponent::Who() const { return Cast<AObolonCharacter>(GetOwner()); }

void UObolonSmokingComponent::BeginPlay() { Super::BeginPlay(); }

void UObolonSmokingComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Breathing) Breathing->Stop();
    Super::EndPlay(Reason);
}

UStaticMeshComponent* UObolonSmokingComponent::Part(const TCHAR* Name) const
{
    UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
    C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Smoking/%s.%s"), Name, Name)));
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->SetCastShadow(false);
    C->SetHiddenInGame(true, true);
    C->SetupAttachment(GetOwner()->GetRootComponent());
    C->RegisterComponent();
    return C;
}

// Модели появляются с первой сигаретой: у охранников их нет вовсе.
void UObolonSmokingComponent::Build()
{
    using namespace ObolonSmoke;
    if (Cigarette) return;
    Cigarette = Part(TEXT("SM_Cigarette"));
    Coal = Part(TEXT("SM_Cig_Ember"));
    Coal->AttachToComponent(Cigarette, FAttachmentTransformRules::KeepRelativeTransform);
    Coal->SetRelativeLocation(FVector(Long - .25, 0, 0));
    if (UMaterialInterface* M = Coal->GetMaterial(0)) Embers = Coal->CreateDynamicMaterialInstance(0, M);
    Pack = Part(*Brands[0].Pack);
    Lighter = Part(TEXT("SM_Lighter"));
    Flame = Part(TEXT("SM_Cig_Ember"));
    Flame->AttachToComponent(Lighter, FAttachmentTransformRules::KeepRelativeTransform);
    Flame->SetRelativeLocation(FVector(0, 0, 6.6));
    if (UMaterialInterface* M = Flame->GetMaterial(0)) if (auto* D = Flame->CreateDynamicMaterialInstance(0, M)) D->SetScalarParameterValue(TEXT("Glow"), 14);
    // Тонкая струйка с кончика: та же, что у брошенной.
    if (UNiagaraSystem* Smoke = Tune().Smoke.LoadSynchronous())
    {
        Wisp = NewObject<UNiagaraComponent>(GetOwner(), NAME_None, RF_Transient);
        Wisp->SetupAttachment(Coal);
        Wisp->SetUsingAbsoluteRotation(true);
        Wisp->SetUsingAbsoluteScale(true);
        Wisp->SetAutoActivate(false);
        Wisp->SetAsset(Smoke);
        Wisp->RegisterComponent();
    }
    Shine = NewObject<UPointLightComponent>(GetOwner(), NAME_None, RF_Transient);
    Shine->SetupAttachment(Coal);
    Shine->SetLightColor(FLinearColor(1, .46f, .16f));
    Shine->SetAttenuationRadius(95);
    Shine->SetCastShadows(false);
    Shine->SetIntensity(0);
    Shine->SetVisibility(false);
    Shine->RegisterComponent();
    // Всё для броска грузится сейчас, а не посреди боя.
    const auto& T = Tune();
    T.Smoke.LoadSynchronous();
    T.Projectile.LoadSynchronous();
}

void UObolonSmokingComponent::Show(UStaticMeshComponent* What, bool bOn) const { if (What && What->bHiddenInGame == bOn) What->SetHiddenInGame(!bOn, What != Cigarette && What != Lighter); }

// ---------------------------------------------------------------- Состояние

void UObolonSmokingComponent::Put(EObolonCigaretteLocation To)
{
    using L = EObolonCigaretteLocation;
    Location = To;
    bCigaretteInMouth = To == L::InMouth;
    bCigaretteInHand = To == L::InRightHand || To == L::InLeftHand;
    Show(Cigarette, HasCigarette());
    Show(Coal, HasCigarette() && bLit);
    if (bCigaretteInHand) Side = To == L::InRightHand ? 1 : 0;
}

void UObolonSmokingComponent::Begin(EObolonSmokeMove To)
{
    Move = To;
    At = 0;
    Calm = 0;
    if (To == EObolonSmokeMove::Throw) { Cock = Flick = 0; }
}

void UObolonSmokingComponent::Finish()
{
    const bool bThrew = Move == EObolonSmokeMove::Throw;
    Move = EObolonSmokeMove::None;
    At = Calm = 0;
    bIsAimingCigaretteThrow = bIsThrowingCigarette = false;
    if (bThrew) { bThrowKey = false; Path.Reset(); }
}

void UObolonSmokingComponent::Clear()
{
    if (bIsTakingPuff) EndPuffNow(false);
    bIsSmoking = bLit = bCigaretteAlreadyConsumed = false;
    bPuffKey = false;
    CigaretteBurnProgress = Glow = LitTime = 0;
    Brand = NAME_None;
    WallGap = Idle = 0;
    Show(Cigarette, false);
    Show(Coal, false);
    Show(Pack, false);
    Show(Lighter, false);
    Show(Flame, false);
    bFlame = false;
    if (Shine) Shine->SetVisibility(false);
    bCigaretteInMouth = bCigaretteInHand = false;
}

/** Руки нужны другому: оружию, лестнице, двери. Тогда сигарета в зубах. */
bool UObolonSmokingComponent::NeedsHands() const
{
    const AObolonCharacter* P = Who();
    if (!P) return true;
    const UObolonWeapon* W = P->Arsenal->GetWeapon();
    const bool bArmed = W && W->WeaponCategory != EObolonWeaponCategory::Fists;
    return bArmed || P->HoldsThing() || !P->Mount->IsOnFoot() || P->IsSprinting() || P->GetVelocity().SizeSquared2D() > FMath::Square(HandSpeed) || P->GetCharacterMovement()->IsFalling()
        || P->IsActing() || P->Slide->IsActive() || P->Medicine->IsBusy() || P->Medicine->GetWeight() > 0 || P->Interaction->IsInteracting() || P->IsReaching()
        || P->Melee->IsStriking() || P->Melee->IsBlocking() || P->Melee->IsReady() || P->Arsenal->WantsAim() || P->Effects->IsStunned() || P->Mount->GetRecover() > 0;
}

/** Фигура, которую сейчас видно: пешая или та, что в седле. */
UObolonRiderFigure* UObolonSmokingComponent::Body() const
{
    const AObolonCharacter* P = Who();
    if (!P) return nullptr;
    if (P->GetFigure() && (P->GetFigure()->IsShown() || P->GetFigure()->IsFalling())) return P->GetFigure();
    if (const IObolonMountable* Ride = Cast<IObolonMountable>(P->Mount->GetMount())) return Ride->GetSeat()->GetFigure();
    return P->GetFigure();
}

bool UObolonSmokingComponent::FindMouth(FTransform& Out) const
{
    const UObolonRiderFigure* F = Body();
    return F && F->FindBodyPoint(TEXT("head"), ObolonSmoke::Lips, Out);
}

// ---------------------------------------------------------------- Закуривание

bool UObolonSmokingComponent::LightUp(FName InBrand)
{
    AObolonCharacter* P = Who();
    AObolonPlayer* Player = AObolonPlayer::Get(this);
    const FObolonCigaretteBrand* B = FindBrand(InBrand);
    if (!P || !Player || !B || HasCigarette() || Move != EObolonSmokeMove::None || P->Stats->IsDead() || P->Effects->IsStunned() || !P->Mount->IsOnFoot() || P->IsActing()) return false;
    if (Player->Inventory->Has(InBrand) <= 0) { Player->Say(FText::FromString(TEXT("Нет: ") + ObolonText::Item(InBrand).ToString())); return false; }
    if (Player->Inventory->Has(TEXT("Lighter")) <= 0) { Player->Say(FText::FromString(TEXT("Нечем прикурить: нужна зажигалка"))); return false; }
    if (P->Equipment->CoversMouth()) { Player->Say(FText::FromString(TEXT("Маска закрывает рот"))); return false; }
    Build();
    Clear();
    Brand = InBrand;
    Pack->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Smoking/%s.%s"), *B->Pack, *B->Pack)));
    P->Medicine->Cancel();
    P->Arsenal->Stow(TEXT("Smoking"));
    bStowed = true;
    ToLips = 0;
    Put(EObolonCigaretteLocation::InPack);
    Begin(EObolonSmokeMove::LightUp);
    SetComponentTickEnabled(true);
    return true;
}

void UObolonSmokingComponent::Unstow()
{
    if (!bStowed) return;
    bStowed = false;
    if (AObolonCharacter* P = Who()) P->Arsenal->Unstow(TEXT("Smoking"));
}

void UObolonSmokingComponent::TickLight(float Dt)
{
    using namespace ObolonSmoke;
    AObolonCharacter* P = Who();
    AObolonPlayer* Player = AObolonPlayer::Get(this);
    // Помешали: упал, полез, сел на лошадь, побежал к двери.
    if (!Player || !P->Mount->IsOnFoot() || P->Stats->IsDead() || P->Effects->IsStunned() || P->IsActing() || P->Slide->IsActive() || P->Interaction->IsInteracting()) { Interrupt(); return; }
    if (P->Arsenal->GetEquipLeft() > 0) return; // сначала руки освобождаются от оружия
    const float Was = At;
    At += Dt;
    auto On = [&](float T) { return Was < T && At >= T; };
    if (On(PackAt)) { Show(Pack, true); ObolonState::Play(P, TEXT("SmokePack"), .5f); }
    if (On(PullAt))
    {
        // Из пачки сигарета списывается один раз, в тот миг, когда её вынули.
        if (!Player->Inventory->Remove(Brand)) { Interrupt(); return; }
        bCigaretteAlreadyConsumed = true;
        Put(EObolonCigaretteLocation::InRightHand);
    }
    if (On(MouthAt)) Put(EObolonCigaretteLocation::InMouth);
    if (On(MouthAt + .06f)) Show(Pack, false);
    if (On(LighterAt)) Show(Lighter, true);
    if (On(FlameAt)) { bFlame = true; Show(Flame, true); ObolonState::Play(P, TEXT("SmokeLighter"), .6f); }
    if (On(LitAt)) { bLit = bIsSmoking = true; Show(Coal, true); PuffDuration = 0; bIsTakingPuff = true; StartBreath(); }
    if (On(FlameOff)) { bFlame = false; Show(Flame, false); EndPuffNow(true); }
    if (On(LightEnd - .12f)) Show(Lighter, false);
    if (At < LightEnd) return;
    Finish();
    Unstow();
}

void UObolonSmokingComponent::Interrupt()
{
    if (Move != EObolonSmokeMove::LightUp) return;
    const FName Was = Brand;
    const bool bBack = bCigaretteAlreadyConsumed && !bLit;
    if (bLit) { bFlame = false; Show(Pack, false); Show(Lighter, false); Show(Flame, false); if (bIsTakingPuff) EndPuffNow(true); }
    else
    {
        // Не успел прикурить: сигарета возвращается в пачку.
        Put(EObolonCigaretteLocation::None);
        Clear();
        if (AObolonPlayer* Player = AObolonPlayer::Get(this); Player && bBack) Player->Inventory->Add(Was);
    }
    Finish();
    Unstow();
}

void UObolonSmokingComponent::Restore(FName InBrand, float Burnt)
{
    if (Move == EObolonSmokeMove::LightUp) { Move = EObolonSmokeMove::None; Unstow(); }
    Put(EObolonCigaretteLocation::None);
    Finish();
    if (Cigarette) Clear();
    Arm[0] = Arm[1] = ToLips = 0;
    if (InBrand.IsNone() || !FindBrand(InBrand)) return;
    Build();
    Brand = InBrand;
    CigaretteBurnProgress = FMath::Clamp(Burnt, 0.f, .95f);
    bIsSmoking = bLit = bCigaretteAlreadyConsumed = true;
    Put(EObolonCigaretteLocation::InMouth);
    SetComponentTickEnabled(true);
}

// ---------------------------------------------------------------- Рука и зубы

void UObolonSmokingComponent::MoveCigaretteToMouth()
{
    if (!bCigaretteInHand || Move == EObolonSmokeMove::HandToMouth || Move == EObolonSmokeMove::Throw || Move == EObolonSmokeMove::LightUp) return;
    if (bIsTakingPuff) EndPuffNow(true);
    Begin(EObolonSmokeMove::HandToMouth);
}

void UObolonSmokingComponent::MoveCigaretteToHand()
{
    if (!bCigaretteInMouth || Move != EObolonSmokeMove::None || !bLit || NeedsHands()) return;
    Side = 1;
    ToLips = 1;
    Begin(EObolonSmokeMove::MouthToHand);
}

float UObolonSmokingComponent::FreeHand()
{
    using namespace ObolonSmoke;
    if (Move == EObolonSmokeMove::LightUp) return 0; // оружие и так ждёт за спиной
    if (Move == EObolonSmokeMove::Throw && !HasLetGo()) CancelCigaretteThrow();
    if (bCigaretteInHand) MoveCigaretteToMouth();
    return Move == EObolonSmokeMove::HandToMouth ? FMath::Max(0.f, ToLipsTime * (1 - ToLips)) + .06f : 0;
}

// ---------------------------------------------------------------- Затяжка

bool UObolonSmokingComponent::StartPuff()
{
    if (!bIsSmoking || !HasCigarette() || bIsTakingPuff || Move == EObolonSmokeMove::Throw || Move == EObolonSmokeMove::LightUp || Move == EObolonSmokeMove::PutOut) return false;
    bPuffKey = true;
    bPuffed = false;
    PuffDuration = 0;
    if (bCigaretteInHand) { if (Move != EObolonSmokeMove::HandToMouth) Begin(EObolonSmokeMove::Puff); return true; } // сначала рука идёт к губам
    if (Move == EObolonSmokeMove::MouthToHand) Finish(); // рука ещё только шла за ней
    bIsTakingPuff = true;
    StartBreath();
    return true;
}

void UObolonSmokingComponent::EndPuff() { bPuffKey = false; } // короче PuffMin не бывает: дотянет в TickSmoke

void UObolonSmokingComponent::StartBreath()
{
    AObolonCharacter* P = Who();
    if (Breathing) Breathing->Stop();
    USoundBase* S = ObolonState::Sound(TEXT("SmokeInhale"));
    AObolonFx* Fx = AObolonFx::Get(this);
    Breathing = S && Fx ? UGameplayStatics::SpawnSoundAttached(S, P->GetRootComponent(), NAME_None, FVector(12, 0, 70), EAttachLocation::KeepRelativeOffset, true, .5f, 1, 0, Fx->GetNear()) : nullptr;
}

void UObolonSmokingComponent::EndPuffNow(bool bBreathe)
{
    bIsTakingPuff = false;
    bPuffKey = false;
    if (Breathing) Breathing->FadeOut(.12f, 0);
    Breathing = nullptr;
    ++Puffs;
    if (!bBreathe) return;
    // Выдох тем длиннее и гуще, чем дольше тянул.
    Breath = SmokeOf(PuffDuration);
    Exhale = ExhaleFull = .35f + 1.5f * Breath;
    ExhaleWait = .22f;
    BreathWait = 0;
    if (Breath > .1f) ObolonState::Play(Who(), TEXT("SmokeExhale"), .22f + .4f * Breath);
}

// ---------------------------------------------------------------- Бросок

EObolonCigaretteLocation UObolonSmokingComponent::GetLocation() const
{
    if (Location != EObolonCigaretteLocation::InFlight && Location != EObolonCigaretteLocation::OnGround && Location != EObolonCigaretteLocation::Extinguished) return Location;
    return LastThrown.IsValid() ? LastThrown->Location : EObolonCigaretteLocation::None;
}

bool UObolonSmokingComponent::StartThrowAim()
{
    AObolonCharacter* P = Who();
    if (!P || !bIsSmoking || !HasCigarette() || Move == EObolonSmokeMove::Throw || Move == EObolonSmokeMove::LightUp || Move == EObolonSmokeMove::PutOut) return false;
    if (!P->Mount->IsOnFoot() || P->IsActing() || P->Slide->IsActive() || P->Stats->IsDead() || P->Effects->IsStunned() || P->Medicine->IsBusy() || P->Interaction->IsInteracting() || P->Wheel->IsOpen()
        || P->Throwing->IsAiming() || P->Throwing->IsTossing() || P->Melee->IsStriking()) return false;
    // Левая рука занята магазином или ещё тянется к оружию.
    if (P->Arsenal->IsReloading() || P->Arsenal->GetEquipLeft() > 0) return false;
    if (bIsTakingPuff) EndPuffNow(true);
    const UObolonWeapon* W = P->Arsenal->GetWeapon();
    const bool bArmed = W && W->WeaponCategory != EObolonWeaponCategory::Fists;
    if (bCigaretteInMouth) { Side = bArmed ? 0 : 1; ToLips = 1; }
    Begin(EObolonSmokeMove::Throw);
    bThrowKey = true;
    bQuickThrow = bSpot = false;
    bLongGun = bArmed && !W->GetAnim().bOneHand && W->WeaponCategory != EObolonWeaponCategory::Pistol && W->IsGun();
    Held = 0;
    bIsThrowingCigarette = true;
    P->HoldFireForThrow(bLongGun);
    return true;
}

void UObolonSmokingComponent::ReleaseCigaretteThrow()
{
    if (Move != EObolonSmokeMove::Throw || !bThrowKey) return;
    bThrowKey = false;
    bQuickThrow = Held < Tune().HoldTime;
    bIsAimingCigaretteThrow = false;
    Path.Reset();
}

void UObolonSmokingComponent::CancelCigaretteThrow()
{
    if (Move != EObolonSmokeMove::Throw || HasLetGo()) return;
    const bool bInHand = bCigaretteInHand;
    Finish();
    // Остаётся в зубах: из пальцев рука вернёт её обратно.
    if (bInHand) { ToLips = 0; Begin(EObolonSmokeMove::HandToMouth); }
}

FVector UObolonSmokingComponent::FindSpot(const FVector& From, bool bQuick) const
{
    const AObolonCharacter* P = Who();
    const UWorld* World = GetWorld();
    const auto& T = Tune();
    FVector Eye, Dir;
    P->GetLookRay(Eye, Dir);
    FHitResult Hit;
    const FVector Far = Eye + Dir * 6000;
    FVector To = ObolonCombat::Trace(World, Hit, Eye, Far, P) ? Hit.ImpactPoint : Far;
    // Дальше предела рука не добросит: точка на пределе, а с неё — вниз до первой опоры. Вниз с балкона падает сколько угодно.
    const float Most = bQuick ? T.QuickFar : T.MaxThrowDistance, Usual = bQuick ? T.QuickUsual : T.MaxThrowDistance;
    const FVector Off = To - From;
    if (Off.Z < 0 ? Off.SizeSquared2D() > FMath::Square(Most) : Off.SizeSquared() > FMath::Square(Most))
    {
        const double K = Usual / FMath::Max(1., Off.Z < 0 ? Off.Size2D() : Off.Size());
        // Точка на луче взгляда, а не на прямой от руки: иначе на балконе она ушла бы в перила.
        To = From + Off * K;
        FCollisionQueryParams Q(TEXT("ObolonCigarette"), false, P);
        FHitResult Down;
        if (World->LineTraceSingleByChannel(Down, To, To - FVector(0, 0, 20000), ECC_Visibility, Q) && !Down.bStartPenetrating) To = Down.ImpactPoint;
    }
    return To;
}

FVector UObolonSmokingComponent::Toss(const FVector& From, const FVector& To, bool bQuick)
{
    const auto& T = Tune();
    const FVector Way = To - From;
    const double Gravity = FMath::Max(100., -double(GetWorld()->GetGravityZ())), Drop = FMath::Max(0., -Way.Z);
    double Time = FMath::Max(.09, Way.Size() / (bQuick ? T.QuickSpeed : T.ThrowSpeed));
    if (Drop > 1) Time = FMath::Clamp(FMath::Sqrt(2 * Drop / Gravity), .09, Time); // вниз — не навесом
    ThrowStrength = FMath::Clamp(float(Way.Size2D()) / T.MaxThrowDistance, 0.f, 1.f);
    return FVector(Way.X / Time, Way.Y / Time, Way.Z / Time + Gravity * Time / 2);
}

void UObolonSmokingComponent::Predict(const FVector& From, const FVector& Velocity)
{
    const AObolonCharacter* P = Who();
    FPredictProjectilePathParams Q(1.f, From, Velocity, 5.f);
    Q.bTraceWithCollision = true;
    Q.bTraceWithChannel = true;
    Q.TraceChannel = ECC_WorldDynamic; // тем же, чем летит сама сигарета
    Q.SimFrequency = 30;
    Q.ActorsToIgnore.Add(GetOwner());
    if (const auto* All = GetWorld()->GetSubsystem<UObolonCombatSubsystem>()) for (const auto& C : All->Bodies) if (C.IsValid() && C->Body) Q.ActorsToIgnore.Add(C->GetOwner()); // тела — точно, ниже
    FPredictProjectilePathResult R;
    UGameplayStatics::PredictProjectilePath(this, Q, R);
    Path.Reset();
    Target = R.HitResult;
    bOnEnemy = false;
    for (int32 I = 0; I < R.PathData.Num(); ++I)
    {
        if (I)
        {
            FHitResult Man;
            if (HitsMan(GetWorld(), Path.Last(), R.PathData[I].Location, P, Man))
            {
                Path.Add(Man.ImpactPoint);
                Target = Man;
                bOnEnemy = true;
                return;
            }
        }
        Path.Add(R.PathData[I].Location);
    }
    if (AActor* A = Target.GetActor()) bOnEnemy = UObolonCombatComponent::Of(A) != nullptr;
}

bool UObolonSmokingComponent::HitsMan(const UWorld* World, const FVector& A, const FVector& B, const AActor* Ignore, FHitResult& Out)
{
    const auto* All = World->GetSubsystem<UObolonCombatSubsystem>();
    double Best = MAX_dbl;
    if (All) for (const auto& Weak : All->Bodies)
    {
        const UObolonCombatComponent* C = Weak.Get();
        FHitResult Man;
        if (!C || !C->Body || C->GetOwner() == Ignore || C->IsDead() || !C->Body(A, B, .6f, Man) || Man.Distance >= Best) continue;
        Best = Man.Distance;
        Out = Man;
        Out.HitObjectHandle = FActorInstanceHandle(C->GetOwner());
        Out.Component = Cast<UPrimitiveComponent>(C->GetOwner()->GetRootComponent());
    }
    return Best < MAX_dbl;
}

void UObolonSmokingComponent::Let()
{
    AObolonCharacter* P = Who();
    const FTransform Now = InFingers(Side);
    const FVector Velocity = Toss(Now.GetLocation(), !bQuickThrow && bSpot ? Spot : FindSpot(Now.GetLocation(), bQuickThrow), bQuickThrow);
    // Рука за стеной: выпускает у груди, сквозь стену сигарета не пролетит.
    FTransform From = Now;
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonCigarette"), false, P);
    if (GetWorld()->SweepSingleByChannel(Hit, P->GetChest(), Now.GetLocation(), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(2), Q)) From.SetLocation(Hit.bStartPenetrating ? P->GetChest() : Hit.Location);
    AObolonCigaretteProjectile* C = AObolonCigaretteProjectile::Launch(P, From, Velocity, CigaretteBurnProgress, true);
    LastThrown = C;
    ++Throws;
    ObolonState::Play(P, TEXT("SmokeFlick"), .4f);
    Put(EObolonCigaretteLocation::InFlight);
    Clear();
}

void UObolonSmokingComponent::TickThrow(float Dt)
{
    using namespace ObolonSmoke;
    AObolonCharacter* P = Who();
    // Дело важнее броска: сигарета возвращается в зубы.
    if (!HasLetGo() && (P->IsActing() || P->Slide->IsActive() || !P->Mount->IsOnFoot() || P->Effects->IsStunned() || P->Medicine->IsBusy() || P->Interaction->IsInteracting() || P->Wheel->IsOpen() || P->Arsenal->IsReloading()))
    {
        CancelCigaretteThrow();
        return;
    }
    At += Dt;
    if (bThrowKey) Held += Dt;
    if (bCigaretteInMouth)
    {
        // Два пальца берут её из зубов.
        if (Arm[Side] >= 1 && At > ToLipsTime) Put(Side ? EObolonCigaretteLocation::InRightHand : EObolonCigaretteLocation::InLeftHand);
        return;
    }
    if (HasLetGo())
    {
        Flick = FMath::Min(1.f, Flick + Dt / FlickTime);
        if (Flick >= 1) Finish();
        return;
    }
    ToLips = FMath::Max(0.f, ToLips - Dt / CockTime);
    Cock = FMath::Min(1.f, Cock + Dt / CockTime);
    if (Cock < 1) return;
    if (bThrowKey)
    {
        bIsAimingCigaretteThrow = Held >= Tune().HoldTime;
        if (!bIsAimingCigaretteThrow) return;
        const FVector From = InFingers(Side).GetLocation();
        Spot = FindSpot(From, false);
        bSpot = true;
        Predict(From, Toss(From, Spot, false));
        return;
    }
    Flick += Dt / FlickTime;
    if (Flick >= LetAt) { Flick = FMath::Max(Flick, LetAt); Let(); }
}

void UObolonSmokingComponent::DropCigarette()
{
    if (!HasCigarette()) { if (Move == EObolonSmokeMove::LightUp) Interrupt(); return; }
    const AObolonCharacter* P = Who();
    const bool bBurns = bLit;
    const FTransform Now = Cigarette->GetComponentTransform();
    const float Burnt = CigaretteBurnProgress;
    if (Move == EObolonSmokeMove::LightUp) { Move = EObolonSmokeMove::None; Unstow(); }
    Finish();
    LastThrown = AObolonCigaretteProjectile::Launch(const_cast<AObolonCharacter*>(P), FTransform(Now.GetRotation(), Now.GetLocation()), P->GetVelocity() * .5 + P->GetActorForwardVector() * 35, Burnt, bBurns);
    if (LastThrown.IsValid()) LastThrown->bHasDealtDamage = true; // выпала сама, а не брошена
    Put(EObolonCigaretteLocation::OnGround);
    Clear();
}

void UObolonSmokingComponent::ExtinguishCigarette()
{
    if (!HasCigarette() || Move == EObolonSmokeMove::Throw || Move == EObolonSmokeMove::PutOut) return;
    if (Move == EObolonSmokeMove::LightUp) { Interrupt(); if (!HasCigarette()) return; }
    if (bIsTakingPuff) EndPuffNow(true);
    if (bCigaretteInMouth) { Side = NeedsHands() ? 0 : 1; ToLips = 1; }
    Begin(EObolonSmokeMove::PutOut);
}

// ---------------------------------------------------------------- Кадр

void UObolonSmokingComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    using namespace ObolonSmoke;
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* P = Who();
    if (!P) return;
    // Упал с лошади или погиб: зубы разжались.
    if (const UObolonRiderFigure* F = Body(); HasCigarette() && F && F->IsFalling()) DropCigarette();
    if (HasCigarette() && P->Equipment->CoversMouth()) ExtinguishCigarette();

    using M = EObolonSmokeMove;
    const bool bNeeds = NeedsHands();
    switch (Move)
    {
    case M::LightUp: TickLight(Dt); break;
    case M::Throw: TickThrow(Dt); break;
    case M::HandToMouth:
        At += Dt;
        ToLips = FMath::Min(1.f, ToLips + Dt / ToLipsTime);
        Cock = FMath::Max(0.f, Cock - Dt / ToLipsTime);
        if (ToLips >= 1)
        {
            Put(EObolonCigaretteLocation::InMouth);
            Finish();
            if (bPuffKey) { PuffDuration = 0; bIsTakingPuff = true; StartBreath(); }
        }
        break;
    case M::MouthToHand:
        At += Dt;
        if (bNeeds && bCigaretteInMouth) { Finish(); break; }
        if (bCigaretteInMouth) { if (Arm[1] >= 1) Put(EObolonCigaretteLocation::InRightHand); break; }
        ToLips = FMath::Max(0.f, ToLips - Dt / ToHandTime);
        if (ToLips <= 0) Finish();
        break;
    case M::Puff:
        At += Dt;
        if (bNeeds && bIsTakingPuff) { Put(EObolonCigaretteLocation::InMouth); Finish(); break; } // уже в губах: дотянет без рук
        if (bNeeds) { MoveCigaretteToMouth(); break; }
        if (bIsTakingPuff || !bPuffed)
        {
            ToLips = FMath::Min(1.f, ToLips + Dt / ToLipsTime);
            if (ToLips >= 1 && !bIsTakingPuff && !bPuffed) { bPuffed = true; PuffDuration = 0; bIsTakingPuff = true; StartBreath(); }
        }
        else
        {
            ToLips = FMath::Max(0.f, ToLips - Dt / ToHandTime);
            if (ToLips <= 0) Finish();
        }
        break;
    case M::PutOut:
        At += Dt;
        if (bCigaretteInMouth) { if (Arm[Side] >= 1) Put(Side ? EObolonCigaretteLocation::InRightHand : EObolonCigaretteLocation::InLeftHand); break; }
        ToLips = FMath::Max(0.f, ToLips - Dt / ToHandTime);
        if (ToLips > 0) break;
        {
            const FTransform Now = InFingers(Side);
            LastThrown = AObolonCigaretteProjectile::Launch(P, Now, FVector(0, 0, -60) + P->GetVelocity() * .4, CigaretteBurnProgress, false);
            if (LastThrown.IsValid()) LastThrown->bHasDealtDamage = true;
            Put(EObolonCigaretteLocation::Extinguished);
            Clear();
            Finish();
        }
        break;
    default:
        if (!HasCigarette()) break;
        if (bCigaretteInHand) { Calm = 0; if (bNeeds) MoveCigaretteToMouth(); }
        else
        {
            Calm = bNeeds || bIsTakingPuff ? 0 : Calm + Dt;
            if (Calm >= CalmTime) MoveCigaretteToHand();
        }
        break;
    }
    if (Move != M::Puff) bPuffed = false;

    // Насколько рука отдана сигарете. Свободной от неё руке поза достаётся от ходьбы и оружия.
    const bool bLight = Move == M::LightUp && P->Arsenal->GetEquipLeft() <= 0;
    for (int32 S = 0; S < 2; ++S)
    {
        const bool bMine = Side == S;
        const bool bOn = bLight ? At < LightEnd - (S ? .05f : .2f)
            : (Move == M::Throw || Move == M::PutOut || Move == M::MouthToHand) ? bMine && !(Move == M::Throw && Flick >= 1)
            : bCigaretteInHand && bMine;
        Arm[S] = FMath::FInterpConstantTo(Arm[S], bOn ? 1.f : 0.f, Dt, bOn ? 5.2f : 5.5f);
    }
    if (Arm[0] <= 0) bLongGun = bLongGun && Move == M::Throw;
    TickSmoke(Dt);
    TickWall(Dt);
    HoldInMouth();
    if (!HasCigarette() && Move == M::None && Arm[0] <= 0 && Arm[1] <= 0 && Exhale <= 0 && WallIn <= 0) SetComponentTickEnabled(false);
}

// Тлеет само по себе: ни прицел, ни бег, ни перезарядка на это не влияют.
void UObolonSmokingComponent::TickSmoke(float Dt)
{
    AObolonCharacter* P = Who();
    AObolonFx* Fx = AObolonFx::Get(this);
    const UObolonRiderFigure* F = Body();
    const bool bSeen = Fx && F && F->IsShown() && !P->IsHidden();
    if (bLit && HasCigarette())
    {
        const FObolonCigaretteBrand* B = FindBrand(Brand);
        LitTime += Dt;
        CigaretteBurnProgress += Dt / BurnTime * (B ? B->Burn : 1);
        if (bIsTakingPuff)
        {
            PuffDuration += Dt;
            CigaretteBurnProgress += BurnOf(Dt);
            if ((!bPuffKey && PuffDuration >= PuffMin) || PuffDuration >= PuffMax)
                if (Move != EObolonSmokeMove::LightUp) EndPuffNow(true);
        }
        Glow = bIsTakingPuff ? FMath::Max(Glow, GlowOf(PuffDuration)) : FMath::FInterpTo(Glow, .12f, Dt, 2.4f);
        const double Rest = 1 - .52 * CigaretteBurnProgress; // короче с каждой минутой
        Cigarette->SetRelativeScale3D(FVector(Rest, 1, 1));
        Coal->SetRelativeScale3D(FVector((1 + .5 * Glow) / Rest, 1 + .35 * Glow, 1 + .35 * Glow));
        if (Embers) Embers->SetScalarParameterValue(TEXT("Glow"), 2.5f + 26 * Glow);
        const bool bShine = bSeen && (Glow > .2f || bFlame);
        if (Shine->IsVisible() != bShine) Shine->SetVisibility(bShine);
        if (bShine) Shine->SetIntensity(bFlame ? ObolonSmoke::FlameLight : ObolonSmoke::EmberLight * Glow);
        // Догорела до фильтра.
        if (CigaretteBurnProgress >= 1 && Move != EObolonSmokeMove::Throw) DropCigarette();
    }
    else if (Shine && bFlame) { if (!Shine->IsVisible()) Shine->SetVisibility(true); Shine->SetIntensity(ObolonSmoke::FlameLight); }

    if (const bool bWisp = bSeen && bLit && HasCigarette(); Wisp && Wisp->IsActive() != bWisp) { if (bWisp) Wisp->Activate(); else Wisp->Deactivate(); }

    bIsExhaling = Exhale > 0;
    if (Exhale <= 0) return;
    if (ExhaleWait > 0) { ExhaleWait -= Dt; return; }
    Exhale = FMath::Max(0.f, Exhale - Dt);
    FTransform Mouth;
    if (!bSeen || (BreathWait -= Dt) > 0 || !FindMouth(Mouth)) return;
    BreathWait = .032f;
    const float Part = Exhale / FMath::Max(.01f, ExhaleFull);
    const FVector Out = Mouth.GetRotation().RotateVector(FVector(1, -.12, .1)).GetSafeNormal();
    Fx->Haze(Mouth.GetLocation() + Out * 3, Out * FMath::Lerp(35.f, 85.f, Part) * (.6f + .6f * Breath) + P->GetVelocity() * .55 + FMath::VRand() * 9, FMath::FRandRange(6.f, 12.f) * (.5f + .7f * Breath), FMath::FRandRange(1.f, 1.8f), 11, .8f);
}

// Стоит спокойно спиной к стене — прислоняется. Стронулся — сразу отходит.
void UObolonSmokingComponent::TickWall(float Dt)
{
    const AObolonCharacter* P = Who();
    const bool bStill = HasCigarette() && bLit && Move != EObolonSmokeMove::Throw && Move != EObolonSmokeMove::LightUp && !P->WantsMove() && P->IsFreeLook() && !P->bIsCrouched && !P->IsLeaning() && P->GetLean() <= 0 && !NeedsHands()
        && P->GetVelocity().SizeSquared2D() < 25;
    if (!bStill) { Idle = 0; WallIn = FMath::FInterpConstantTo(WallIn, 0.f, Dt, 4); return; }
    Idle += Dt;
    if (WallIn <= 0 && Idle > 1.6f && int32((Idle - Dt) * 2) != int32(Idle * 2))
    {
        // Ровная стена от пояса до плеч сразу за спиной.
        const FVector Back = -P->GetActorForwardVector(), Side_ = P->GetActorRightVector(), Feet = P->GetActorLocation() - FVector(0, 0, P->GetDefaultHalfHeight());
        FCollisionQueryParams Q(TEXT("ObolonWall"), false, P);
        double Near = MAX_dbl, Far = 0;
        bool bAll = true;
        for (const double Z : {92., 138.})
            for (const double Y : {-16., 16.})
            {
                FHitResult Hit;
                const FVector From = Feet + Side_ * Y + FVector(0, 0, Z);
                bAll = bAll && GetWorld()->LineTraceSingleByChannel(Hit, From, From + Back * 62, ECC_Visibility, Q) && !Hit.bStartPenetrating && FMath::Abs(Hit.ImpactNormal.Z) < .15 && (Hit.ImpactNormal | Back) < -.94;
                if (!bAll) break;
                Near = FMath::Min(Near, double(Hit.Distance));
                Far = FMath::Max(Far, double(Hit.Distance));
            }
        WallGap = bAll && Far - Near < 9 ? float(Near) : 0;
    }
    if (WallGap > 0 && Idle > 1.6f) WallIn = FMath::FInterpConstantTo(WallIn, 1.f, Dt, 1.6f);
}

// ---------------------------------------------------------------- Поза

FTransform UObolonSmokingComponent::InFingers(int32 S) const
{
    using namespace ObolonSmoke;
    const UObolonRiderFigure* F = Who()->GetFigure();
    const FTransform Palm = F->GetPalm(S);
    // Между указательным и средним; горит со стороны тыла ладони.
    const FVector Gap = Palm.TransformPositionNoScale(Tip[S]);
    const FVector Dir = Palm.GetRotation().RotateVector(FVector(.1, S ? 1 : -1, .06)).GetSafeNormal();
    return FTransform(FRotationMatrix::MakeFromXZ(Dir, FVector::UpVector).ToQuat(), Gap - Dir * Pinched);
}

FVector UObolonSmokingComponent::GetFire() const { return Cigarette ? Cigarette->GetComponentTransform().TransformPosition(FVector(ObolonSmoke::Long, 0, 0)) : FVector::ZeroVector; }

void UObolonSmokingComponent::Pose(FObolonRiderPose& P, float Yaw, float Dt)
{
    using namespace ObolonSmoke;
    const AObolonCharacter* Man = Who();
    const UObolonRiderFigure* F = Man->GetFigure();
    if (bIsTakingPuff) P.Blink = FMath::Max(P.Blink, .42f); // щурится от дыма
    if (WallIn > 0) ObolonRider::LeanBack(P, Yaw, WallGap, GetWorld()->GetTimeSeconds(), WallIn);
    if (!F || (Arm[0] <= 0 && Arm[1] <= 0)) return;
    const FQuat Course = FRotator(0, Yaw, 0).Quaternion();
    const float Time = GetWorld()->GetTimeSeconds();

    // Губы прошлого кадра от таза: голова за кадр почти не сдвигается.
    if (FTransform M; Dt > 0 && F->FindBodyPoint(TEXT("head"), Lips, M))
    {
        const FVector Now = Course.UnrotateVector(M.GetLocation() - F->GetPose().Hips);
        LipsAt = LipsAt.IsZero() ? Now : FMath::Lerp(LipsAt, Now, FMath::Min(1., Dt * 25.));
        LipsWay = Course.UnrotateVector(M.GetRotation().GetForwardVector());
    }
    const FVector Mouth = LipsAt.IsZero() ? FVector(11, 1.5, 63) : LipsAt;
    const FVector Way = LipsWay.IsZero() ? FVector(.97, .2, -.15) : LipsWay;
    const float Lean = FMath::SmoothStep(0.f, 1.f, Man->GetLean());

    auto Mix = [](const FKey& A, const FKey& B, float W) { return FKey{FMath::Lerp(A.At, B.At, double(W)), FQuat::Slerp(A.Turn, B.Turn, W), FMath::Lerp(A.Grip, B.Grip, W)}; };
    auto AtLips = [&](int32 S, double Along) // пальцы держат сигарету, фильтр которой в губах
    {
        FKey K;
        K.Turn = Hand(FVector(-.04, -.66, .75), FVector(0, .75, .66), S);
        K.At = Mouth + Way * Along - K.Turn.RotateVector(Tip[S]);
        K.Grip = .16f;
        return K;
    };
    auto Hold = [&](int32 S) // спокойно держит перед собой, локоть согнут
    {
        FKey K;
        K.At = Mirror(FVector(27 + .5 * FMath::Sin(Time * 1.1), 17, 15 + .7 * FMath::Sin(Time * 1.7)), S);
        K.Turn = Hand(FVector(.5, -.52, .69), FVector(-.12, .76, .64), S);
        K.Grip = .34f;
        if (Lean > 0 && S)
        {
            // На подоконнике предплечье лежит, кисть с сигаретой свисает наружу.
            const FVector There = Course.UnrotateVector(P.HandRight - P.Hips) + FVector(5, 3, 7);
            K.At = FMath::Lerp(K.At, There, double(Lean));
            K.Turn = FQuat::Slerp(K.Turn, Hand(FVector(.88, -.3, .36), FVector(-.2, .62, .75), S), Lean);
        }
        return K;
    };
    auto Ready = [&](int32 S) { return FKey{Mirror(FVector(25, 22, 47), S), Hand(FVector(.34, -.16, .93), FVector(-.62, .7, .35), S), .18f}; };
    auto Gone = [&](int32 S) { return FKey{Mirror(FVector(50, 10, 45), S), Hand(FVector(.95, -.18, .06), FVector(-.05, .5, .86), S), .05f}; };

    FKey Key[2] = {Hold(0), Hold(1)};
    float Nod = 0;
    if (Move == EObolonSmokeMove::LightUp)
    {
        // Левая: пачка перед животом, карман, зажигалка у огня, карман. Правая: сигарета из пачки, к губам, ладонь от ветра.
        const FKey PackHere{FVector(26, -5, 17), Frame(FVector(.55, .82, .12), FVector(.2, -.05, .98)), .55f};
        const FKey Pocket{FVector(7, -19, -4), Frame(FVector(.35, .1, -.93), FVector(.9, .1, .35)), .5f};
        const FVector Fire = Mouth + Way * (Long - .3);
        FKey Burner;
        Burner.Turn = Frame(FVector(.12, .98, .1), FVector(.05, -.1, .99));
        Burner.At = Fire - FVector(0, 0, 3.2);
        Burner.Grip = .7f;
        const float T = At;
        Key[0] = Mix(Mix(PackHere, Pocket, Ease(MouthAt - .35f, MouthAt, T)), Burner, Ease(MouthAt + .1f, FlameAt - .06f, T));
        Key[0] = Mix(Key[0], Pocket, Ease(FlameOff, LightEnd - .1f, T));
        const FKey Pull{PackHere.At + FVector(-2, 10, 5.5 + 6 * Ease(PullAt - .08f, PullAt + .16f, T)), Frame(FVector(.35, -.88, -.3), FVector(-.1, .3, .95)), .3f};
        const FKey Palm{Fire + FVector(4, 7.5, .5), Frame(FVector(.05, -.55, .83), FVector(-.75, .55, .36)), .22f};
        Key[1] = Mix(Pull, AtLips(1, Pinched), Ease(PullAt + .12f, MouthAt - .03f, T));
        Key[1] = Mix(Key[1], Palm, Ease(MouthAt + .05f, FlameAt - .08f, T));
        Key[1] = Mix(Key[1], Hold(1), Ease(FlameOff, LightEnd, T));
        Nod = .8f * Ease(PackAt, PullAt, T) * (1 - Ease(FlameOff, LightEnd, T));
    }
    else
    {
        const int32 S = Side;
        FKey K = Mix(Hold(S), AtLips(S, Pinched), Ease(0, 1, ToLips));
        if (Cock > 0) K = Mix(K, Ready(S), Ease(0, 1, Cock));
        if (Flick > 0) K = Mix(K, Gone(S), Ease(0, 1, Flick));
        Key[S] = K;
        Nod = .45f * ToLips;
    }
    P.Head = FQuat::Slerp(P.Head.Quaternion(), FRotator(-14, Yaw, 0).Quaternion(), Nod * FMath::SmoothStep(0.f, 1.f, GetHands())).Rotator();
    for (int32 S = 0; S < 2; ++S)
    {
        const float W = FMath::SmoothStep(0.f, 1.f, Arm[S]);
        if (W <= 0) continue;
        ObolonRider::Take(P, S, P.Hips + Course.RotateVector(Key[S].At), Course * Key[S].Turn, Key[S].Grip, W);
    }
}

void UObolonSmokingComponent::Place()
{
    using namespace ObolonSmoke;
    const AObolonCharacter* P = Who();
    const UObolonRiderFigure* F = P->GetFigure();
    if (!Cigarette || !F || (!HasCigarette() && Move != EObolonSmokeMove::LightUp)) return;
    for (int32 S = 0; S < 2; ++S)
    {
        if (Arm[S] < .6f) continue;
        const FTransform Palm = F->GetPalm(S);
        const FVector Gap = Palm.InverseTransformPositionNoScale((F->GetTip(S, 1) + F->GetTip(S, 2)) / 2) * FVector(.86, 1, 1);
        Tip[S] = FMath::Lerp(Tip[S], Gap, .25);
    }
    auto Follow = [&](UStaticMeshComponent* C) { if (F->GetBody() && C->GetAttachParent() != F->GetBody()) C->AttachToComponent(F->GetBody(), FAttachmentTransformRules::KeepWorldTransform); };
    auto Seen = [&](UStaticMeshComponent* C) { if (C->IsVisible() != F->IsShown()) C->SetVisibility(F->IsShown(), true); };
    if (bCigaretteInHand)
    {
        Follow(Cigarette);
        const FVector Size = Cigarette->GetRelativeScale3D();
        const FTransform Now = InFingers(Side);
        Cigarette->SetWorldLocationAndRotation(Now.GetLocation(), Now.GetRotation());
        Cigarette->SetRelativeScale3D(Size);
        Seen(Cigarette);
    }
    if (Move != EObolonSmokeMove::LightUp) return;
    const FTransform Palm = F->GetPalm(0);
    if (!Pack->bHiddenInGame)
    {
        // Пачка стоит в пальцах левой, лицом наружу.
        Follow(Pack);
        const FQuat Q = Palm.GetRotation() * Frame(FVector(0, 1, 0), FVector(.1, 0, 1));
        Pack->SetWorldLocationAndRotation(Palm.GetLocation() + Palm.GetRotation().RotateVector(FVector(.5, 0, -3.2)), Q);
        Seen(Pack);
    }
    if (!Lighter->bHiddenInGame)
    {
        Follow(Lighter);
        Lighter->SetWorldLocationAndRotation(Palm.GetLocation() + Palm.GetRotation().RotateVector(FVector(.4, 0, -2.4)), Palm.GetRotation());
        Seen(Lighter);
        if (bFlame) Flame->SetRelativeScale3D(FVector(2.2 + .3 * FMath::Sin(GetWorld()->GetTimeSeconds() * 31), .9, 1.5 + .25 * FMath::Sin(GetWorld()->GetTimeSeconds() * 23)) * FVector(.55, 1.2, 1.9));
    }
}

void UObolonSmokingComponent::HoldInMouth()
{
    using namespace ObolonSmoke;
    if (!bCigaretteInMouth || !Cigarette) return;
    const UObolonRiderFigure* F = Body();
    if (!F) return;
    // Тянет — кончик поднимается, губы сжались: лицевых костей у модели нет.
    const float Lift = bIsTakingPuff ? 7 * GlowOf(PuffDuration) : 0;
    FTransform Rest = Lips;
    Rest.SetRotation((FRotator(-9 + Lift, 13, 0)).Quaternion());
    Rest.AddToTranslation(FVector(-.5 * Lift / 7, 0, 0));
    const FVector Size = Cigarette->GetRelativeScale3D();
    F->Carry(Cigarette, TEXT("head"), Rest);
    Cigarette->SetRelativeScale3D(Size);
}
