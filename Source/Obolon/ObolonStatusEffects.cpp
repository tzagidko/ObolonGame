#include "ObolonStatusEffects.h"
#include "ObolonCombat.h"
#include "ObolonDrunk.h"
#include "ObolonStats.h"
#include "Engine/World.h"

namespace ObolonEffect
{
    const FName Bleeding(TEXT("Bleeding")), HeavyBleeding(TEXT("HeavyBleeding")), Stun(TEXT("Stun")), Slow(TEXT("Slow")), Exhaustion(TEXT("Exhaustion")),
        Unsteady(TEXT("Unsteady")), Regeneration(TEXT("Regeneration")), Weakness(TEXT("Weakness")), Painkiller(TEXT("Painkiller")), Drunk(TEXT("Drunk")), Rush(TEXT("Rush"));
}

UObolonStatusEffectComponent::UObolonStatusEffectComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    auto Put = [this](FName Id, float Seconds, float Interval, float Strength, int32 Stacks, bool bCure = true)
    {
        FObolonStatusEffect& E = Table.AddDefaulted_GetRef();
        E.EffectID = Id;
        E.Duration = Seconds;
        E.TickInterval = Interval;
        E.Magnitude = Strength;
        E.MaxStacks = Stacks;
        E.bCanBeRemoved = bCure;
    };
    using namespace ObolonEffect;
    Put(Bleeding, 40, 1, .5f, 2);
    Put(HeavyBleeding, 0, 1, 2, 1);
    Put(Stun, 1.5f, 0, 1, 1, false);
    Put(Slow, 4, 0, .3f, 1);
    Put(Exhaustion, 20, 0, .5f, 1);
    Put(Unsteady, 6, 0, .6f, 1);
    Put(Regeneration, 5, .5f, 4, 1, false);
    Put(Weakness, 60, 0, .25f, 1);
    Put(Painkiller, 120, 0, .6f, 1, false); // две минуты, как сказано в описании предмета
    Put(Drunk, 0, 0, 1, 4, false);
    Put(Rush, 60, 0, 1, 1, false);
}

void UObolonStatusEffectComponent::BeginPlay()
{
    Super::BeginPlay();
    Stats = GetOwner()->FindComponentByClass<UObolonStats>();
}

void UObolonStatusEffectComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    for (auto& P : Active) { GetWorld()->GetTimerManager().ClearTimer(P.Value.Pulse); GetWorld()->GetTimerManager().ClearTimer(P.Value.End); }
    Active.Reset();
    Super::EndPlay(Reason);
}

bool UObolonStatusEffectComponent::Add(FName Id, FName Source, float Seconds, float Strength)
{
    const FObolonStatusEffect* Base = Row(Id);
    if (!Base || (Stats && Stats->IsDead())) return false;
    // Кулаками подряд без сознания не держат: опомнился — какое-то время стоит крепко.
    if (Id == ObolonEffect::Stun && StunRest > 0 && Seconds > 0 && Seconds <= 1)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        if (Now < StunFree) return false;
        StunFree = Now + Seconds + StunRest;
    }
    // Сильное кровотечение вбирает обычное: два сразу не идут.
    if (Id == ObolonEffect::Bleeding && Has(ObolonEffect::HeavyBleeding)) return false;
    if (Id == ObolonEffect::HeavyBleeding) Remove(ObolonEffect::Bleeding);
    FObolonStatusEffect E = *Base;
    if (Seconds > 0) E.Duration = Seconds;
    if (Strength > 0) E.Magnitude = Strength;
    E.SourceID = Source;
    float Left = E.Duration;
    if (const FRun* Old = Active.Find(Id))
    {
        E.StackCount = FMath::Min(Old->Effect.StackCount + 1, FMath::Max(1, E.MaxStacks));
        E.Magnitude = FMath::Max(E.Magnitude, Old->Effect.Magnitude);
        if (E.Duration > 0) Left = FMath::Max(Left, GetWorld()->GetTimerManager().GetTimerRemaining(Old->End));
    }
    Start(E, Left);
    Recount();
    return true;
}

void UObolonStatusEffectComponent::Start(const FObolonStatusEffect& E, float Left)
{
    FTimerManager& T = GetWorld()->GetTimerManager();
    FRun& R = Active.FindOrAdd(E.EffectID);
    R.Effect = E;
    // Повторное попадание не сбивает ход срабатываний, иначе частые удары остановили бы кровь.
    if (E.TickInterval > 0 && !T.IsTimerActive(R.Pulse)) T.SetTimer(R.Pulse, FTimerDelegate::CreateUObject(this, &UObolonStatusEffectComponent::Pulse, E.EffectID), E.TickInterval, true);
    if (E.Duration > 0 && Left > 0) T.SetTimer(R.End, FTimerDelegate::CreateUObject(this, &UObolonStatusEffectComponent::Expire, E.EffectID), Left, false);
    else T.ClearTimer(R.End);
}

bool UObolonStatusEffectComponent::Remove(FName Id, bool bCure)
{
    FRun* R = Active.Find(Id);
    if (!R || (bCure && !R->Effect.bCanBeRemoved)) return false;
    GetWorld()->GetTimerManager().ClearTimer(R->Pulse);
    GetWorld()->GetTimerManager().ClearTimer(R->End);
    Active.Remove(Id);
    Recount();
    return true;
}

void UObolonStatusEffectComponent::SetStrength(FName Id, float Strength, int32 Stacks)
{
    if (Strength <= 0) { Remove(Id); return; }
    FRun* R = Active.Find(Id);
    if (!R) { if (!Add(Id)) return; R = Active.Find(Id); }
    const bool bStep = R->Effect.StackCount != Stacks;
    R->Effect.Magnitude = Strength;
    R->Effect.StackCount = Stacks;
    if (bStep) Recount(); // между ступенями меняется только число
}

float UObolonStatusEffectComponent::GetSpreadScale() const
{
    const UObolonDrunkComponent* Drunk = UObolonDrunkComponent::Of(GetOwner());
    return SpreadScale * (Drunk ? Drunk->GetWander() : 1);
}

void UObolonStatusEffectComponent::Clear()
{
    TArray<FName> Ids;
    Active.GetKeys(Ids);
    for (const FName& Id : Ids) Remove(Id);
}

TArray<FObolonStatusEffect> UObolonStatusEffectComponent::GetEffects() const
{
    TArray<FObolonStatusEffect> Out;
    for (const auto& P : Active)
    {
        FObolonStatusEffect& E = Out.Add_GetRef(P.Value.Effect);
        E.RemainingDuration = E.Duration > 0 ? FMath::Max(0.f, GetWorld()->GetTimerManager().GetTimerRemaining(P.Value.End)) : 0;
    }
    return Out;
}

void UObolonStatusEffectComponent::SetEffects(const TArray<FObolonStatusEffect>& In)
{
    Clear();
    for (const FObolonStatusEffect& E : In) if (Row(E.EffectID) && (E.Duration <= 0 || E.RemainingDuration > 0)) Start(E, E.RemainingDuration);
    Recount();
}

float UObolonStatusEffectComponent::GetBleedRate() const
{
    float Rate = 0;
    for (const FName& Id : {ObolonEffect::Bleeding, ObolonEffect::HeavyBleeding}) if (const FRun* R = Active.Find(Id)) Rate += R->Effect.Magnitude * R->Effect.StackCount;
    return Rate;
}

void UObolonStatusEffectComponent::Pulse(FName Id)
{
    const FRun* R = Active.Find(Id);
    if (!R || !Stats) return;
    if (Stats->IsDead()) { Clear(); return; }
    const FObolonStatusEffect E = R->Effect; // смерть от этого же удара очистит список
    const float Amount = E.Magnitude * E.StackCount * E.TickInterval;
    if (Id == ObolonEffect::Regeneration) Stats->Heal(Amount);
    else if (Id == ObolonEffect::Bleeding || Id == ObolonEffect::HeavyBleeding)
    {
        FObolonStrike S;
        S.Damage = Amount;
        S.Kind = EObolonDamageKind::Bleeding;
        S.SourceID = E.SourceID;
        ObolonCombat::Deliver(GetOwner(), S, nullptr); // тем же путём, что и любой урон
    }
}

void UObolonStatusEffectComponent::Recount()
{
    const FRun* Pill = Active.Find(ObolonEffect::Painkiller);
    const UObolonDrunkComponent* Drunk = UObolonDrunkComponent::Of(GetOwner());
    const FObolonDrunkStage* Tipsy = Drunk ? Drunk->GetRow() : nullptr;
    const float Keep = FMath::Min(Pill ? 1 - Pill->Effect.Magnitude : 1, Tipsy ? 1 - Tipsy->Pain : 1); // какая доля штрафов остаётся
    auto Of = [&](FName Id) { const FRun* R = Active.Find(Id); return R ? R->Effect.Magnitude * R->Effect.StackCount : 0.f; };
    bStunned = Active.Contains(ObolonEffect::Stun);
    MoveScale = FMath::Clamp(1 - Of(ObolonEffect::Slow) * Keep, .3f, 1.f) * (bStunned ? .35f : 1) * (GetBleedRate() >= 2 ? 1 - .1f * Keep : 1);
    SpreadScale = 1 + Of(ObolonEffect::Unsteady) * Keep + (bStunned ? 1.5f : 0);
    if (Tipsy) SpreadScale *= Tipsy->Spread;
    if (Stats)
    {
        Stats->SetRegenScale(Drunk && Has(ObolonEffect::Rush) ? Drunk->RushRegen : 1);
        Stats->SetCostScale(TEXT("Effects"), 1 + Of(ObolonEffect::Exhaustion) * Keep);
        Stats->SetStaminaLimit(1 - Of(ObolonEffect::Weakness) * Keep);
    }
    OnChanged.Broadcast();
}

FText UObolonStatusEffectComponent::NameOf(FName Id)
{
    static const TMap<FName, const TCHAR*> Names = {{ObolonEffect::Bleeding, TEXT("Кровотечение")}, {ObolonEffect::HeavyBleeding, TEXT("Сильное кровотечение")}, {ObolonEffect::Stun, TEXT("Оглушение")},
        {ObolonEffect::Slow, TEXT("Замедление")}, {ObolonEffect::Exhaustion, TEXT("Истощение")}, {ObolonEffect::Unsteady, TEXT("Дрожат руки")}, {ObolonEffect::Regeneration, TEXT("Лечение")},
        {ObolonEffect::Weakness, TEXT("Слабость")}, {ObolonEffect::Painkiller, TEXT("Обезболивающее")},
        {ObolonEffect::Drunk, TEXT("Навеселе")}, {ObolonEffect::Rush, TEXT("«Ривок»")}};
    const TCHAR* const* N = Names.Find(Id);
    return FText::FromString(N ? FString(*N) : Id.ToString());
}
