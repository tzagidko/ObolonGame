#include "ObolonCombat.h"
#include "ObolonStats.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- Урон

UObolonCombatComponent::UObolonCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    // Кости SK_Rider и любого скелета с именами UE. FName не различает head и Head.
    for (const TCHAR* Name : {TEXT("head"), TEXT("neck_01")}) Bones.Add(Name, EObolonZone::Head);
    for (const TCHAR* Name : {TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("clavicle_l"), TEXT("clavicle_r")}) Bones.Add(Name, EObolonZone::Torso);
    for (const TCHAR* Name : {TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r")}) Bones.Add(Name, EObolonZone::Arm);
    for (const TCHAR* Name : {TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r")}) Bones.Add(Name, EObolonZone::Leg);
    Tags.Add(TEXT("Head"), EObolonZone::Head);
    Tags.Add(TEXT("Torso"), EObolonZone::Torso);
    Tags.Add(TEXT("Arm"), EObolonZone::Arm);
    Tags.Add(TEXT("Leg"), EObolonZone::Leg);
}

void UObolonCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    AActor* A = GetOwner();
    A->OnTakePointDamage.AddDynamic(this, &UObolonCombatComponent::OnPoint);
    A->OnTakeRadialDamage.AddDynamic(this, &UObolonCombatComponent::OnRadial);
    A->OnTakeAnyDamage.AddDynamic(this, &UObolonCombatComponent::OnAny);
}

EObolonZone UObolonCombatComponent::ZoneOf(FName Bone, const UPrimitiveComponent* Part) const
{
    if (const EObolonZone* Z = Bone.IsNone() ? nullptr : Bones.Find(Bone)) return *Z;
    if (Part) for (const auto& T : Tags) if (Part->ComponentHasTag(T.Key)) return T.Value;
    return EObolonZone::Torso;
}

float UObolonCombatComponent::ZoneMultiplier(const UObolonCombatComponent& Table, EObolonZone Zone, float Head)
{
    switch (Zone)
    {
    case EObolonZone::Head: return Head;
    case EObolonZone::Arm: return Table.ArmMultiplier;
    case EObolonZone::Leg: return Table.LegMultiplier;
    default: return 1;
    }
}

FObolonWound UObolonCombatComponent::Strike(AActor* Target, const FObolonStrike& S, AController* By, AActor* Causer)
{
    FObolonWound W;
    if (!Target || S.Base <= 0) return W;
    const FPointDamageEvent Point(S.Base, S.Hit, S.Dir, UDamageType::StaticClass());
    const FDamageEvent Plain(UDamageType::StaticClass());
    auto Send = [&](float Amount) { Target->TakeDamage(Amount, S.bZoned ? static_cast<const FDamageEvent&>(Point) : Plain, By, Causer); };
    if (auto* Combat = Target->FindComponentByClass<UObolonCombatComponent>())
    {
        Combat->Next = S;
        Combat->bOwn = true;
        Combat->Last = W;
        Send(S.Base);
        Combat->Next.Reset(); // урон мог не дойти: у цели он запрещён
        Combat->bOwn = false;
        return Combat->Last;
    }
    // Старый актор только со Stats: зоны по умолчанию, списывает он сам через OnTakeAnyDamage.
    const auto* Table = GetDefault<UObolonCombatComponent>();
    const UObolonStats* Stats = Target->FindComponentByClass<UObolonStats>();
    const float Before = Stats ? Stats->GetHealth() : 0;
    W.Zone = S.bZoned ? Table->ZoneOf(S.Hit.BoneName, S.Hit.GetComponent()) : EObolonZone::None;
    W.Harm = S.Harm;
    W.Base = S.Base;
    W.Dir = S.Dir;
    W.Point = S.Hit.ImpactPoint;
    W.bAlive = Before > 0;
    Send(S.Base * ZoneMultiplier(*Table, W.Zone, S.HeadMultiplier));
    if (Stats) W.Lost = Before - Stats->GetHealth();
    W.bKill = W.bAlive && Stats->IsDead();
    return W;
}

// UE сообщает о точечном и радиальном уроне перед общим событием. Здесь запоминаются подробности, а считает всё OnAny.
void UObolonCombatComponent::OnPoint(AActor*, float, AController*, FVector Location, UPrimitiveComponent* Part, FName Bone, FVector From, const UDamageType*, AActor*)
{
    if (bOwn) return;
    FObolonStrike S;
    S.HeadMultiplier = HeadMultiplier;
    S.Harm = EObolonHarm::Bullet;
    S.Dir = From;
    S.Hit.BoneName = Bone;
    S.Hit.ImpactPoint = S.Hit.Location = Location;
    S.Hit.Component = Part;
    Next = S;
}

void UObolonCombatComponent::OnRadial(AActor* Damaged, float, const UDamageType*, FVector Origin, const FHitResult& Hit, AController*, AActor*)
{
    if (bOwn) return;
    FObolonStrike S;
    S.Harm = EObolonHarm::Blast;
    S.bZoned = false;
    S.Dir = (Damaged->GetActorLocation() - Origin).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    S.Hit = Hit;
    Next = S;
}

void UObolonCombatComponent::OnAny(AActor*, float Damage, const UDamageType*, AController*, AActor*)
{
    FObolonStrike S;
    if (Next) S = *Next;
    else S.bZoned = false;
    Next.Reset();
    S.Base = Damage; // после правил UE: спад взрыва уже внутри
    Apply(S);
}

void UObolonCombatComponent::Apply(const FObolonStrike& S)
{
    UObolonStats* Stats = GetOwner()->FindComponentByClass<UObolonStats>();
    FObolonWound W;
    W.Harm = S.Harm;
    W.Base = FMath::Max(0.f, S.Base);
    W.Zone = S.bZoned ? ZoneOf(S.Hit.BoneName, S.Hit.GetComponent()) : EObolonZone::None;
    W.Dir = S.Dir;
    W.Point = S.Hit.ImpactPoint;
    W.bAlive = Stats && !Stats->IsDead();
    if (W.bAlive)
    {
        const auto* Wear = GetOwner()->FindComponentByClass<UObolonEquipmentComponent>();
        const float Raw = W.Base * ZoneMultiplier(*this, W.Zone, S.HeadMultiplier);
        W.Absorbed = Raw * (Wear ? FMath::Clamp(Wear->GetProtection(W.Zone, W.Harm), 0.f, 1.f) : 0.f);
        W.Lost = Stats->Damage(Raw - W.Absorbed);
        W.bKill = Stats->IsDead();
        auto* Status = GetOwner()->FindComponentByClass<UObolonStatusEffectComponent>();
        // Кровь идёт только от раны, которая дошла до тела.
        if (Status && W.Lost > 0 && !W.bKill && S.Bleed.Chance > 0 && FMath::FRand() < S.Bleed.Chance) { Status->Bleed(S.Bleed); W.bBled = true; }
    }
    Last = W;
    LastTime = GetWorld()->GetTimeSeconds();
    if (W.bAlive) OnWounded.Broadcast(W);
}

float UObolonCombatComponent::Drain(float Amount)
{
    UObolonStats* Stats = GetOwner()->FindComponentByClass<UObolonStats>();
    return Stats ? Stats->Damage(Amount) : 0;
}

FString ObolonText::Zone(EObolonZone Z)
{
    static const TCHAR* Names[] = {TEXT("без зоны"), TEXT("корпус"), TEXT("голова"), TEXT("рука"), TEXT("нога")};
    return Names[FMath::Min(int32(Z), int32(UE_ARRAY_COUNT(Names)) - 1)];
}

// ---------------------------------------------------------------- Броня

UObolonEquipmentComponent::UObolonEquipmentComponent() { PrimaryComponentTick.bCanEverTick = false; }

FName UObolonEquipmentComponent::Wear(const FObolonArmor& Armor)
{
    const FName Old = TakeOff(Armor.Place);
    Worn.Add(Armor.Place, Armor);
    return Old;
}

FName UObolonEquipmentComponent::TakeOff(EObolonWear Place)
{
    FObolonArmor Old;
    return Worn.RemoveAndCopyValue(Place, Old) ? Old.ItemID : NAME_None;
}

TArray<FName> UObolonEquipmentComponent::GetItems() const
{
    TArray<FName> Out;
    for (const auto& W : Worn) Out.Add(W.Value.ItemID);
    return Out;
}

float UObolonEquipmentComponent::GetProtection(EObolonZone Zone, EObolonHarm Harm) const
{
    if (Zone == EObolonZone::None)
    {
        if (Harm != EObolonHarm::Blast) return 0;
        Zone = EObolonZone::Torso;
    }
    float Best = 0; // две вещи на одной зоне не складываются: держит лучшая
    for (const auto& W : Worn) if (W.Value.Covers.Contains(Zone)) Best = FMath::Max(Best, W.Value.Protection.FindRef(Harm));
    return FMath::Clamp(Best, 0.f, 1.f);
}

float UObolonEquipmentComponent::GetSpeed() const
{
    float Speed = 1;
    for (const auto& W : Worn) Speed *= W.Value.Speed;
    return FMath::Clamp(Speed, .3f, 1.f);
}

// ---------------------------------------------------------------- Кровотечение

UObolonStatusEffectComponent::UObolonStatusEffectComponent() { PrimaryComponentTick.bCanEverTick = false; }

void UObolonStatusEffectComponent::BeginPlay()
{
    Super::BeginPlay();
    if (UObolonStats* Stats = GetOwner()->FindComponentByClass<UObolonStats>()) Stats->OnDied.AddDynamic(this, &UObolonStatusEffectComponent::HandleDeath);
}

void UObolonStatusEffectComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Stop();
    Super::EndPlay(Reason);
}

void UObolonStatusEffectComponent::Bleed(const FObolonBleed& How) { Resume(How, How.GetTicks()); }

void UObolonStatusEffectComponent::Resume(const FObolonBleed& How, int32 Ticks)
{
    const UObolonStats* Stats = GetOwner()->FindComponentByClass<UObolonStats>();
    if (Ticks <= 0 || How.Damage <= 0 || !Stats || Stats->IsDead()) return;
    const bool bGoes = IsBleeding();
    // Та же рана продлевается, а сильная не становится слабее от лёгкой царапины. Ритм капель не сбивается.
    const float Period = FMath::Max(.1f, bGoes ? FMath::Min(Now.Period, How.Period) : How.Period), Was = Now.Period;
    const float Damage = bGoes ? FMath::Max(Now.Damage, How.Damage) : How.Damage;
    Now = How;
    Now.Period = Period;
    Now.Damage = Damage;
    Left = FMath::Max(Left, Ticks);
    if (!bGoes || Period != Was) GetWorld()->GetTimerManager().SetTimer(Timer, this, &UObolonStatusEffectComponent::Drip, Period, true);
}

bool UObolonStatusEffectComponent::Stop()
{
    const bool bWas = IsBleeding();
    Left = 0;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(Timer);
    return bWas;
}

float UObolonStatusEffectComponent::GetTimeLeft() const
{
    if (!IsBleeding()) return 0;
    return (Left - 1) * Now.Period + FMath::Max(0.f, GetWorld()->GetTimerManager().GetTimerRemaining(Timer));
}

void UObolonStatusEffectComponent::Drip()
{
    if (--Left <= 0) GetWorld()->GetTimerManager().ClearTimer(Timer);
    if (auto* Combat = GetOwner()->FindComponentByClass<UObolonCombatComponent>()) Combat->Drain(Now.Damage);
    else if (auto* Stats = GetOwner()->FindComponentByClass<UObolonStats>()) Stats->Damage(Now.Damage);
}
