#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/Interface.h"
#include "ObolonInteriorTypes.h"
#include "ObolonDummy.generated.h"

class UObolonStats;
class UStaticMeshComponent;
class UTextRenderComponent;

UINTERFACE(BlueprintType)
class UObolonUsable : public UInterface { GENERATED_BODY() };

/** Всё, что реагирует на кнопку «действие» (E). */
class OBOLON_API IObolonUsable
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, Category="Obolon") void OnUsed(AActor* User);
    /** Что написать у прицела: действие и имя предмета. */
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const { return EObolonPrompt::None; }
};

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
    virtual void OnUsed_Implementation(AActor* User) override;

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
