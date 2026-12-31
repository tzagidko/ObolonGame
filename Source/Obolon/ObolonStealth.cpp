#include "ObolonStealth.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonFx.h"
#include "ObolonInterior.h"
#include "ObolonMelee.h"
#include "ObolonMount.h"
#include "ObolonWeapon.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Perception/AISense_Hearing.h"
#include "UObject/UObjectIterator.h"

float ObolonNoise::RangeOf(float Loudness) { return FMath::Pow(FMath::Max(0.f, Loudness), 1.35f) * 10; } // 35 — 12 м, 85 — 40 м, 100 — 50 м, 150 — 87 м

float ObolonNoise::SurfaceScale(FName Surface)
{
    static const TMap<FName, float> Table = {{TEXT("Carpet"), .55f}, {TEXT("Linoleum"), .85f}, {TEXT("Wood"), 1.1f}, {TEXT("Metal"), 1.35f}, {TEXT("Glass"), 1.6f}, {TEXT("Debris"), 1.4f}, {TEXT("Tile"), 1.1f}};
    const float* S = Table.Find(Surface);
    return S ? *S : 1;
}

void ObolonNoise::Make(AActor* By, const FVector& At, float Loudness, FName Tag)
{
    UWorld* World = By ? By->GetWorld() : nullptr;
    if (!World || Loudness < 1) return;
    if (auto* All = World->GetSubsystem<UObolonStealthSubsystem>()) All->Add({At, Loudness, Tag, World->GetTimeSeconds(), By});
    // Дальность слуха у наблюдателей — 100 м; громкость ужимает её до дальности этого шума.
    UAISense_Hearing::ReportNoiseEvent(World, At, RangeOf(Loudness) / 10000, By, 0, Tag);
}

// ---------------------------------------------------------------- Уровень

void UObolonStealthSubsystem::Report(const AActor* Watcher, float Awareness, EObolonAlert Alert) { Watchers.Add(Watcher, {Awareness, Alert}); }

float UObolonStealthSubsystem::GetDetection() const
{
    float Most = 0;
    for (const auto& W : Watchers) if (W.Key.IsValid()) Most = FMath::Max(Most, W.Value.Awareness);
    return Most;
}

EObolonAlert UObolonStealthSubsystem::GetAlert() const
{
    EObolonAlert Most = EObolonAlert::Calm;
    for (const auto& W : Watchers) if (W.Key.IsValid() && W.Value.Alert > Most) Most = W.Value.Alert;
    return Most;
}

bool UObolonStealthSubsystem::IsFight(const FVector& At, float Radius) const
{
    for (const auto& W : Watchers) if (W.Key.IsValid() && W.Value.Alert == EObolonAlert::Alarmed && FVector::DistSquared(W.Key->GetActorLocation(), At) < FMath::Square(Radius)) return true;
    return false;
}

const AActor* UObolonStealthSubsystem::GetNoticer() const
{
    const AActor* Best = nullptr;
    float Most = 1;
    for (const auto& W : Watchers) if (W.Key.IsValid() && W.Value.Awareness > Most) { Most = W.Value.Awareness; Best = W.Key.Get(); }
    return Best;
}

const TArray<TWeakObjectPtr<ULightComponent>>& UObolonStealthSubsystem::GetLamps(const FVector& At)
{
    const double Now = GetWorld()->GetTimeSeconds();
    // Список живёт секунду, но только рядом с местом, для которого собран: в другом дворе другие лампы.
    if (Now - LampsAt < 1 && FVector::DistSquared(At, LampsFor) < FMath::Square(400)) return Lamps;
    LampsAt = Now;
    LampsFor = At;
    Lamps.Reset();
    for (TObjectIterator<ULocalLightComponent> It; It; ++It)
        if (It->GetWorld() == GetWorld() && It->IsRegistered() && FVector::DistSquared(It->GetComponentLocation(), At) < FMath::Square(It->AttenuationRadius + 600)) Lamps.Add(*It);
    return Lamps;
}

// ---------------------------------------------------------------- Персонаж

UObolonStealthComponent::UObolonStealthComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = .1f;
}

void UObolonStealthComponent::BeginPlay()
{
    Super::BeginPlay();
    Who = Cast<AObolonCharacter>(GetOwner());
    Arsenal = GetOwner()->FindComponentByClass<UObolonArsenal>();
    if (Arsenal) Arsenal->OnShot.AddUObject(this, &UObolonStealthComponent::OnShot);
}

void UObolonStealthComponent::OnShot() { ObolonNoise::Make(GetOwner(), GetOwner()->GetActorLocation(), Arsenal->GetRuntime().Noise, TEXT("Shot")); }

float UObolonStealthComponent::NoiseOfSpeed(float Speed, bool bCrouched)
{
    if (Speed < 20) return 0;
    if (bCrouched) return 10;
    return Speed < 260 ? 20 : Speed < 500 ? 35 : Speed < 620 ? 60 : 85;
}

void UObolonStealthComponent::Step(FName Surface)
{
    const float Loud = NoiseOfSpeed(float(GetOwner()->GetVelocity().Size2D()), Who && Who->bIsCrouched);
    ObolonNoise::Make(GetOwner(), GetOwner()->GetActorLocation() - FVector(0, 0, 80), Loud * ObolonNoise::SurfaceScale(Surface), TEXT("Step"));
}

float UObolonStealthComponent::GetNoise() const
{
    const auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    if (!All || All->GetLast().By != GetOwner()) return 0;
    return All->GetLast().Loudness * FMath::Max(0.f, 1 - float(GetWorld()->GetTimeSeconds() - All->GetLast().Time) / 1.2f);
}

EObolonArmsState UObolonStealthComponent::GetArms() const
{
    if (!Arsenal) return EObolonArmsState::Away;
    if (Arsenal->GetTimeSinceShot() < 2) return EObolonArmsState::Firing;
    if (Who && Who->Melee->IsStriking()) return EObolonArmsState::Melee;
    if (Arsenal->IsAiming()) return EObolonArmsState::Aiming;
    const UObolonWeapon* W = Arsenal->GetHandWeapon();
    if (W && W->WeaponCategory != EObolonWeaponCategory::Fists) return EObolonArmsState::InHands;
    for (const FObolonSlot& S : Arsenal->GetSlots()) if (S.Place != EObolonWeaponPlace::Pack) return EObolonArmsState::OnBody;
    return EObolonArmsState::Away;
}

void UObolonStealthComponent::GetPoints(TArray<FVector, TInlineAllocator<5>>& Out) const
{
    const UObolonRiderFigure* F = Who ? Who->Equipment->GetFigure() : nullptr;
    FTransform T;
    if (F && F->IsShown())
        for (const TCHAR* Bone : {TEXT("head"), TEXT("spine_03"), TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r")})
            if (F->FindBone(Bone, T)) Out.Add(T.GetLocation() + (Out.IsEmpty() ? FVector(0, 0, 8) : FVector::ZeroVector));
    if (Out.Num() == 5) return;
    Out.Reset();
    const AActor* A = GetOwner();
    const FVector L = A->GetActorLocation(), R = A->GetActorRightVector();
    Out.Append({L + FVector(0, 0, 70), L + FVector(0, 0, 42), L, L + R * 19 + FVector(0, 0, 45), L - R * 19 + FVector(0, 0, 45)});
}

float UObolonStealthComponent::SeenFrom(const FVector& Eye, const AActor* Watcher, FVector& Seen, int32& Traces) const
{
    TArray<FVector, TInlineAllocator<5>> Points;
    GetPoints(Points);
    // Голова и грудь выдают больше, чем край плеча.
    static const float Weight[] = {.3f, .3f, .16f, .12f, .12f};
    float Share = 0;
    for (int32 I = 0; I < Points.Num(); ++I)
    {
        ++Traces;
        if (!ObolonCombat::IsClear(GetWorld(), Eye, Points[I], GetOwner(), Watcher)) continue;
        if (Share == 0) Seen = Points[I];
        Share += Weight[FMath::Min(I, 4)];
    }
    return Share;
}

float UObolonStealthComponent::MeasureLight() const
{
    const FVector Chest = GetOwner()->GetActorLocation() + FVector(0, 0, 30);
    const UWorld* World = GetWorld();
    float Day = 1;
    FVector Sun(0, 0, 1);
    if (const AObolonCity* City = AObolonCity::Get(this)) Day = City->GetDaylight(Sun);
    FCollisionQueryParams Q(TEXT("ObolonLight"), false, GetOwner());
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    const bool bRoom = Rooms && !Rooms->InteriorAt(Chest).IsNone();
    FHitResult Hit;
    // Под крышей днём сумрак, в тени дома — чуть темнее, чем на солнце.
    const bool bRoof = bRoom || World->LineTraceSingleByChannel(Hit, Chest, Chest + FVector(0, 0, 1500), ECC_Visibility, Q);
    float L = Day * (bRoof ? (bRoom ? .32f : .5f) : 1);
    if (!bRoof && Day > .1f && World->LineTraceSingleByChannel(Hit, Chest, Chest + Sun * 6000, ECC_Visibility, Q)) L *= .72f;
    for (const auto& Weak : World->GetSubsystem<UObolonStealthSubsystem>()->GetLamps(Chest))
    {
        const auto* Lamp = Cast<ULocalLightComponent>(Weak.Get());
        if (!Lamp || !Lamp->IsVisible() || Lamp->Intensity <= 0 || Lamp->GetOwner() == GetOwner()) continue;
        const FVector From = Lamp->GetComponentLocation();
        const float Near = 1 - float(FVector::Dist(From, Chest)) / FMath::Max(1.f, Lamp->AttenuationRadius);
        // У прожектора, фары и уличного фонаря светло только в луче.
        float Beam = 1;
        if (const auto* Spot = Cast<USpotLightComponent>(Lamp))
        {
            const float Off = FMath::RadiansToDegrees(FMath::Acos(float(FMath::Clamp(Spot->GetForwardVector() | (Chest - From).GetSafeNormal(), -1., 1.))));
            Beam = 1 - FMath::SmoothStep(Spot->InnerConeAngle, FMath::Max(Spot->OuterConeAngle, Spot->InnerConeAngle + 1), Off);
        }
        if (Near <= 0 || Beam < .02f || World->LineTraceTestByChannel(Chest, From + (Chest - From).GetSafeNormal() * 25, ECC_Visibility, Q)) continue;
        L += FMath::Min(1.f, Near * 1.6f) * .75f * Beam;
    }
    if (Who && (Who->HasTorchOn() || Who->IsFlashing())) L = 1; // свой фонарик выдаёт сразу
    return FMath::Clamp(L, DarkLight, 1.f);
}

void UObolonStealthComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    // Глаз привыкает не сразу: переход из света в тень — около полусекунды.
    Light = FMath::FInterpTo(Light, MeasureLight(), Dt, 6);
    const float Speed = float(GetOwner()->GetVelocity().Size2D());
    const float Move = Speed < 20 ? StillScale : FMath::GetMappedRangeValueClamped(FVector2f(100, 700), FVector2f(.95f, RunScale), Speed);
    const EObolonArmsState Arms = GetArms();
    const float Gun = Arms == EObolonArmsState::Firing ? 1.5f : Arms >= EObolonArmsState::InHands ? 1.08f : 1;
    const float Gear = Who ? Who->Equipment->GetVisibilityScale() : 1;
    Visibility = FMath::Clamp(100 * Light * Move * (Who && Who->bIsCrouched ? CrouchScale : 1) * Gun * Gear, 2.f, 100.f);
}
