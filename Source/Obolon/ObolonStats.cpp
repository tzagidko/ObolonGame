#include "ObolonStats.h"
#include "ObolonCombat.h"
#include "GameFramework/Actor.h"

UObolonStats::UObolonStats()
{
    PrimaryComponentTick.bCanEverTick = true;
    bWantsInitializeComponent = true;
}

void UObolonStats::InitializeComponent()
{
    Super::InitializeComponent();
    Health = MaxHealth;
    Stamina = MaxStamina;
}

void UObolonStats::BeginPlay()
{
    Super::BeginPlay();
    // Путь урона один: с боевым компонентом принимает он.
    if (!UObolonCombatComponent::Of(GetOwner())) GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UObolonStats::HandleDamage);
}

void UObolonStats::HandleDamage(AActor*, float Amount, const UDamageType*, AController*, AActor*)
{
    Damage(Amount);
}

void UObolonStats::SetHealth(float Value)
{
    Value = FMath::Clamp(Value, 0.f, MaxHealth);
    if (Value == Health) return;
    Health = Value;
    OnHealthChanged.Broadcast(Health, MaxHealth);
}

void UObolonStats::SetStamina(float Value)
{
    Value = FMath::Clamp(Value, 0.f, GetStaminaLimit());
    if (Value == Stamina) return;
    Stamina = Value;
    OnStaminaChanged.Broadcast(Stamina, MaxStamina);
}

void UObolonStats::Damage(float Amount)
{
    if (Amount <= 0 || IsDead()) return;
    SetHealth(Health - Amount);
    if (IsDead()) OnDied.Broadcast();
}

void UObolonStats::Heal(float Amount)
{
    if (Amount > 0 && !IsDead()) SetHealth(Health + Amount);
}

void UObolonStats::Recover(float Amount)
{
    if (Amount > 0 && !IsDead()) SetStamina(Stamina + Amount);
}

bool UObolonStats::SpendStamina(float Amount)
{
    SinceSpent = 0;
    SetStamina(Stamina - Amount * CostScale);
    return Stamina > 0;
}

void UObolonStats::Refill()
{
    SetHealth(MaxHealth);
    SetStamina(MaxStamina);
}

void UObolonStats::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    SinceSpent += Dt;
    RegenBlock = FMath::Max(0.f, RegenBlock - Dt);
    if (IsDead() || RegenBlock > 0) return;
    if (SinceSpent >= StaminaRegenDelay) SetStamina(Stamina + StaminaRegen * RegenScale * Dt);
    if (HealthRegen > 0) SetHealth(Health + HealthRegen * Dt);
}

void UObolonStats::SetMaxHealth(float Max, bool bKeepShare)
{
    Max = FMath::Max(1.f, Max);
    if (Max == MaxHealth) return;
    const float Now = bKeepShare ? Health / MaxHealth * Max : FMath::Min(Health, Max);
    MaxHealth = Max;
    Health = Now;
    OnHealthChanged.Broadcast(Health, MaxHealth);
}

void UObolonStats::SetStaminaLimit(float Share)
{
    Share = FMath::Clamp(Share, .1f, 1.f);
    if (Share == StaminaShare) return;
    StaminaShare = Share;
    if (Stamina > GetStaminaLimit()) SetStamina(GetStaminaLimit());
    else OnStaminaChanged.Broadcast(Stamina, MaxStamina);
}

void UObolonStats::SetCostScale(FName Source, float Scale)
{
    if (Scale == 1) Costs.Remove(Source);
    else Costs.Add(Source, FMath::Max(0.f, Scale));
    CostScale = 1;
    for (const auto& P : Costs) CostScale *= P.Value;
}

void UObolonStats::SetCarryWeight(float Kg)
{
    CurrentCarryWeight = FMath::Max(0.f, Kg);
    CarryStep = INDEX_NONE;
    EncumbranceMultiplier = CarrySpeed = 1;
    for (int32 I = 0; I < CarrySteps.Num(); ++I)
    {
        const float From = I == 0 ? ComfortableCarryWeight : I == CarrySteps.Num() - 1 ? MaximumCarryWeight : CarrySteps[I].From;
        if (CurrentCarryWeight <= From) break;
        CarryStep = I;
        EncumbranceMultiplier = CarrySteps[I].StaminaCost;
        CarrySpeed = CarrySteps[I].Speed;
    }
    SetCostScale(TEXT("Carry"), EncumbranceMultiplier);
}

FText UObolonStats::GetCarryText() const
{
    if (!CanSprint()) return FText::FromString(TEXT("слишком тяжело, бежать нельзя"));
    if (CarrySpeed < 1) return FText::FromString(TEXT("тяжело, шаг медленнее"));
    return FText::FromString(EncumbranceMultiplier > 1.25f ? TEXT("силы уходят быстрее") : EncumbranceMultiplier > 1 ? TEXT("силы уходят чуть быстрее") : TEXT("идти легко"));
}

void UObolonStats::BlockRegen(float Seconds) { RegenBlock = FMath::Max(RegenBlock, Seconds); }

void UObolonStats::SetState(const FObolonStatsState& S)
{
    MaxHealth = FMath::Max(1.f, S.MaxHealth);
    MaxStamina = FMath::Max(1.f, S.MaxStamina);
    Health = FMath::Clamp(S.Health, 1.f, MaxHealth);
    Stamina = FMath::Clamp(S.Stamina, 0.f, GetStaminaLimit());
    OnHealthChanged.Broadcast(Health, MaxHealth);
    OnStaminaChanged.Broadcast(Stamina, MaxStamina);
}
