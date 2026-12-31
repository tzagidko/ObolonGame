#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonStats.generated.h"

class AController;
class UDamageType;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonStatChanged, float, Value, float, Max);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObolonDied);

/** Насколько всё плохо: по этому меняются интерфейс, звук и походка. */
UENUM(BlueprintType)
enum class EObolonHealthState : uint8 { Fine, Low, Critical, Dead };

/** Состояние для сохранения. */
USTRUCT(BlueprintType)
struct FObolonStatsState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) float Health = 100;
    UPROPERTY(SaveGame) float MaxHealth = 100;
    UPROPERTY(SaveGame) float Stamina = 100;
    UPROPERTY(SaveGame) float MaxStamina = 100;
};

/** Ступень нагрузки. */
USTRUCT(BlueprintType)
struct FObolonCarryStep
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry") float From = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry") float StaminaCost = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry") float Speed = 1;
};

/**
 * Здоровье и выносливость. Вешается на любого актора: игрок, мишень, враг.
 * Урон считает UObolonCombatComponent и присылает сюда итог. Если его на акторе нет, принимает обычный ApplyDamage сам.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonStats : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonStats();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health", meta=(ClampMin=1)) float MaxHealth = 100;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stamina", meta=(ClampMin=1)) float MaxStamina = 100;
    /** Восстановление, единиц в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stamina") float StaminaRegen = 25;
    /** Пауза после последней траты, секунд. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stamina") float StaminaRegenDelay = 2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health") float LowHealth = 30;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health") float CriticalHealth = 15;
    /** Само здоровье не возвращается: 0. Больше нуля — единиц в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health") float HealthRegen = 0;

    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonStatChanged OnHealthChanged;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonStatChanged OnStaminaChanged;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonDied OnDied;

    UFUNCTION(BlueprintPure, Category="Obolon") float GetHealth() const { return Health; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetStamina() const { return Stamina; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsDead() const { return Health <= 0; }

    UFUNCTION(BlueprintCallable, Category="Obolon") void Damage(float Amount);
    UFUNCTION(BlueprintCallable, Category="Obolon") void Heal(float Amount);
    /** Возвращает выносливость. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Recover(float Amount);
    /** Тратит выносливость. Возвращает false, когда она закончилась. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool SpendStamina(float Amount);
    /** Полностью восстанавливает обе величины, в том числе после смерти. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Refill();

    /** Новый предел здоровья. bKeepShare — здоровье меняется в той же доле, иначе только обрезается сверху. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetMaxHealth(float Max, bool bKeepShare = false);
    /** Доля предела выносливости, доступная сейчас: 1 — весь. Временное ослабление, MaxStamina не меняет. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetStaminaLimit(float Share);
    /** Нынешний предел с учётом ослабления. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetStaminaLimit() const { return MaxStamina * StaminaShare; }
    /** Множитель расхода выносливости от одного источника (броня, эффекты). 1 убирает его. Источники перемножаются. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetCostScale(FName Source, float Scale);
    UFUNCTION(BlueprintPure, Category="Obolon") float GetCostScale() const { return CostScale; }
    /** Во сколько раз быстрее возвращается выносливость: «Ривок». */
    void SetRegenScale(float Scale) { RegenScale = FMath::Max(0.f, Scale); }
    // ---- Вес: сколько герой несёт. Считает UObolonInventory вместе с надетым, здесь — что из этого следует.
    /** До этого веса, кг, движение обычное. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry") float ComfortableCarryWeight = 10;
    /** Тяжелее — бежать нельзя. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry") float MaximumCarryWeight = 30;
    /** Ступени по порядку: с какого веса, во сколько раз больше расход выносливости и насколько медленнее шаг. Первая начинается с ComfortableCarryWeight, последняя — с MaximumCarryWeight. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry") TArray<FObolonCarryStep> CarrySteps = {{0, 1.12f, 1}, {18, 1.35f, 1}, {25, 1.5f, .86f}, {0, 1.7f, .72f}};
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetCarryWeight(float Kilograms);
    /** CurrentCarryWeight. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetCarryWeight() const { return CurrentCarryWeight; }
    /** Во сколько раз больше тратится выносливость из-за веса. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetEncumbranceMultiplier() const { return EncumbranceMultiplier; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetCarrySpeed() const { return CarrySpeed; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool CanSprint() const { return CurrentCarryWeight <= MaximumCarryWeight; }
    FText GetCarryText() const;

    /** Ни выносливость, ни здоровье столько секунд сами не растут. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void BlockRegen(float Seconds);
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsRegenBlocked() const { return RegenBlock > 0; }
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonHealthState GetHealthState() const { return IsDead() ? EObolonHealthState::Dead : Health <= CriticalHealth ? EObolonHealthState::Critical : Health <= LowHealth ? EObolonHealthState::Low : EObolonHealthState::Fine; }
    FObolonStatsState GetState() const { return {Health, MaxHealth, Stamina, MaxStamina}; }
    /** Из сохранения. Мёртвым не делает. */
    void SetState(const FObolonStatsState& S);

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void InitializeComponent() override;
    virtual void BeginPlay() override;

private:
    UFUNCTION() void HandleDamage(AActor* Damaged, float Amount, const UDamageType* Type, AController* By, AActor* Causer);
    void SetHealth(float Value);
    void SetStamina(float Value);

    UPROPERTY(VisibleInstanceOnly, Category="Obolon") float Health = 100;
    UPROPERTY(VisibleInstanceOnly, Category="Obolon") float Stamina = 100;
    float SinceSpent = 0, RegenBlock = 0, StaminaShare = 1, CostScale = 1, RegenScale = 1;
    float CurrentCarryWeight = 0, EncumbranceMultiplier = 1, CarrySpeed = 1;
    int32 CarryStep = INDEX_NONE;
    TMap<FName, float> Costs;
};
