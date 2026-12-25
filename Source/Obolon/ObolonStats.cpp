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
    GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UObolonStats::HandleDamage);
}

void UObolonStats::HandleDamage(AActor*, float Amount, const UDamageType*, AController*, AActor*)
{
    // С Combat урон приходит уже посчитанным, второй раз его не отнимаем.
    if (!GetOwner()->FindComponentByClass<UObolonCombatComponent>()) Damage(Amount);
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
    Value = FMath::Clamp(Value, 0.f, MaxStamina);
    if (Value == Stamina) return;
    Stamina = Value;
    OnStaminaChanged.Broadcast(Stamina, MaxStamina);
}

float UObolonStats::Damage(float Amount)
{
    if (Amount <= 0 || IsDead()) return 0;
    const float Before = Health;
    SetHealth(Health - Amount);
    const float Lost = Before - Health;
    if (IsDead()) OnDied.Broadcast();
    return Lost;
}

void UObolonStats::Restore(float Value) { SetHealth(FMath::Max(1.f, Value)); }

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
    SetStamina(Stamina - Amount);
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
    if (SinceSpent >= StaminaRegenDelay && !IsDead()) SetStamina(Stamina + StaminaRegen * Dt);
}
