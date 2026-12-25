#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonCharge.generated.h"

class UObolonWeapon;
class UProjectileMovementComponent;
class USphereComponent;

/** Граната в полёте или установленный заряд. Взрывается один раз по таймеру; урон — через UObolonCombatComponent. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonCharge : public AActor
{
    GENERATED_BODY()
public:
    AObolonCharge();
    /** Бросает из руки или ставит на поверхность перед героем. nullptr — места нет, предмет не тратится. */
    static AObolonCharge* Launch(APawn* By, const UObolonWeapon& Weapon, float Damage, const FVector& Chest, const FVector& Hand, const FVector& Dir);
    /** Взрыв сейчас. Второй раз не взорвётся. */
    void Explode();
    bool HasExploded() const { return bDone; }
    float GetFuseLeft() const;
    /** Урон с расстояния: внутри Inner полный, у края ноль. */
    static float Falloff(float Damage, float Distance, float Inner, float Outer);
    /** Сколько целей ранил взрыв. */
    int32 GetHurt() const { return Hurt; }

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY() TObjectPtr<USphereComponent> Ball;
    UPROPERTY() TObjectPtr<USceneComponent> Model;
    UPROPERTY() TObjectPtr<UProjectileMovementComponent> Flight;
    UPROPERTY() TObjectPtr<const UObolonWeapon> Weapon;
    float Damage = 0;
    int32 Hurt = 0;
    bool bDone = false;
    FTimerHandle Timer;
};
