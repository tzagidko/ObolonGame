#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ObolonDummy.h"
#include "ObolonPawn.generated.h"

class AObolonCharacter;
class UBoxComponent;
class UCameraComponent;
class USpotLightComponent;
class USpringArmComponent;

/**
 * Legacy: машина до этапа 9.1. В игре её нет: ни один файл вне этой папки на неё не ссылается, сама она не появляется.
 * Поставить перед игроком для сравнения: консоль Obolon.LegacyCar (не в Shipping). Новый транспорт — AObolonScooterPawn и AObolonHorseCharacter.
 *
 * Стоит в городе, E рядом с ней — сесть, E внутри — выйти. Едет по сетке высот, без физики.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonPawn : public APawn, public IObolonUsable
{
    GENERATED_BODY()
public:
    AObolonPawn();
    virtual void Tick(float Dt) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    void SetAt(FVector2D P, float NewYaw);
    void Enter(AObolonCharacter* Who);
    /** false, если выйти некуда. */
    bool Leave();
    FVector2D GetXY() const { return XY; }
    float GetYaw() const { return Yaw; }
    float GetSpeed() const { return Speed; }
    void SetHeadlamps(float Intensity);
    /** Скорость и курс для HUD и миникарты: им не нужно знать про этот класс. */
    virtual FVector GetVelocity() const override { return GetActorForwardVector() * Speed * 100; }

protected:
    virtual void BeginPlay() override;

private:
    void Reposition();
    UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<USceneComponent> Vehicle;
    UPROPERTY() TObjectPtr<UBoxComponent> Hull;
    UPROPERTY() TObjectPtr<USpotLightComponent> Headlamps;
    UPROPERTY() TObjectPtr<AObolonCharacter> Driver;
    FVector2D XY = FVector2D::ZeroVector;
    float Speed = 0, Yaw = -89, Look = 0;
    double EnterTime = 0;
};
