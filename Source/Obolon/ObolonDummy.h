#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonInteraction.h"
#include "ObolonDummy.generated.h"

class UObolonCombatComponent;
class UObolonStats;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Мишень с тем же компонентом статов, что у игрока. Голова помечена тегом Head: по ней урон умножается. Падает при нуле здоровья, встаёт через 3 с. E чинит её сразу. */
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
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;

protected:
    virtual void BeginPlay() override;

private:
    /** Тело и голова вместе, чтобы падали целиком. */
    UPROPERTY() TObjectPtr<USceneComponent> Figure;
    UFUNCTION() void ShowHealth(float Value, float Max);
    UFUNCTION() void Fall();
    void Restore();
    FTimerHandle Timer;
};
