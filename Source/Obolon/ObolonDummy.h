#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonFlinch.h"
#include "ObolonInteraction.h"
#include "ObolonDummy.generated.h"

class UObolonStats;
class UObolonCombatComponent;
class UObolonStatusEffectComponent;
struct FObolonWound;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Мишень с теми же компонентами боя, что у игрока. Зоны заданы тегами деталей: Head, Torso, Arm, Leg.
 * От попадания вздрагивает, разворачивает плечо или шатается (FObolonFlinch), при нуле здоровья падает, встаёт через 3 с. E чинит её сразу.
 */
UCLASS()
class OBOLON_API AObolonDummy : public AActor, public IObolonUsable
{
    GENERATED_BODY()
public:
    AObolonDummy();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UTextRenderComponent> Label;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStats> Stats;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonCombatComponent> Combat;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStatusEffectComponent> Status;
    /** Руки и ноги: левая рука, правая, левая нога, правая. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TArray<TObjectPtr<UStaticMeshComponent>> Limbs;
    const FObolonFlinch& GetFlinch() const { return Flinch; }
    virtual void Tick(float Dt) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;

protected:
    virtual void BeginPlay() override;

private:
    /** Тело и голова вместе, чтобы падали целиком. */
    UPROPERTY() TObjectPtr<USceneComponent> Figure;
    UFUNCTION() void ShowHealth(float Value, float Max);
    UFUNCTION() void Fall();
    void React(const FObolonWound& Wound);
    void Solid(bool bOn);
    FObolonFlinch Flinch;
    void Restore();
    FTimerHandle Timer;
};
