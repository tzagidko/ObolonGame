#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonStats.generated.h"

class AController;
class UDamageType;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonStatChanged, float, Value, float, Max);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObolonDied);

/**
 * Здоровье и выносливость. Вешается на любого актора: игрок, мишень, враг.
 * Урон приносит UObolonCombatComponent. Если его у актора нет, Stats сам слушает обычный ApplyDamage.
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
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stamina") float StaminaRegenDelay = 1;

    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonStatChanged OnHealthChanged;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonStatChanged OnStaminaChanged;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonDied OnDied;

    UFUNCTION(BlueprintPure, Category="Obolon") float GetHealth() const { return Health; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetStamina() const { return Stamina; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsDead() const { return Health <= 0; }

    /** Отнимает здоровье. Возвращает, сколько убыло на самом деле. */
    UFUNCTION(BlueprintCallable, Category="Obolon") float Damage(float Amount);
    /** Служебное: ровно столько здоровья, из сохранения. Не ранение, реакции нет. */
    void Restore(float Value);
    UFUNCTION(BlueprintCallable, Category="Obolon") void Heal(float Amount);
    /** Возвращает выносливость. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Recover(float Amount);
    /** Тратит выносливость. Возвращает false, когда она закончилась. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool SpendStamina(float Amount);
    /** Полностью восстанавливает обе величины, в том числе после смерти. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Refill();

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
    float SinceSpent = 0;
};
