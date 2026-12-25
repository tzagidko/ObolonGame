#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "ObolonInteraction.h"
#include "ObolonThrow.generated.h"

class UInstancedStaticMeshComponent;
class UObolonArsenal;
class UObolonWeapon;
class UObolonWeaponDisplayComponent;
class USphereComponent;

/** Летящая граната, дымовая шашка, вспышка или заряд. Путь считает та же функция, что и линию прицеливания. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonThrown : public AActor, public IObolonUsable
{
    GENERATED_BODY()
public:
    AObolonThrown();
    static AObolonThrown* Launch(UObolonWeapon* Weapon, AActor* By, const FVector& At, const FVector& Velocity);
    /** Один шаг полёта: сила тяжести, препятствия, отскок. true — остановился. */
    static bool Step(const UWorld* World, FVector& At, FVector& Velocity, float Dt, float Bounce, const AActor* Ignore, FHitResult* Hit = nullptr);
    void Detonate();
    UObolonWeapon* GetWeapon() const { return Weapon; }
    bool IsResting() const { return bRest; }
    bool IsSpent() const { return bSpent; }
    AActor* GetBy() const { return By.Get(); }
    /** Опасна ли она сейчас для того, кто рядом: ИИ отбегает. */
    bool IsDanger() const;
    float GetRadius() const;

    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void Tick(float Dt) override;

private:
    UPROPERTY() TObjectPtr<UObolonWeapon> Weapon;
    UPROPERTY() TObjectPtr<USphereComponent> Zone;
    UPROPERTY() TObjectPtr<UObolonWeaponDisplayComponent> Model;
    TWeakObjectPtr<AActor> By;
    FVector Velocity = FVector::ZeroVector;
    float Age = 0;
    int32 Knocks = 0;
    bool bRest = false, bSpent = false;
};

/** Метательное в руках: замах, линия полёта, бросок, отмена. Предмет тратится в момент, когда рука его отпустила. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonThrowComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonThrowComponent();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float TossTime = .62f;
    /** Сколько зарядов может лежать одновременно. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") int32 MaxCharges = 3;

    void Press();
    void Release();
    void Cancel();
    /** Подрывает установленные заряды. Возвращает, сколько их было. */
    UFUNCTION(BlueprintCallable, Category="Obolon") int32 Detonate();
    bool IsAiming() const { return bAim; }
    bool IsTossing() const { return Toss > 0; }
    float GetToss() const { return Toss; }
    /** Сколько таких осталось в инвентаре. */
    int32 GetCount(const UObolonWeapon* Weapon) const;
    int32 CountCharges() const;
    const TArray<FVector>& GetPath() const { return Path; }
    int32 GetThrows() const { return Throws; }

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    /** Откуда и с какой скоростью: true — перед рукой свободно. */
    bool Aim(FVector& From, FVector& Velocity) const;
    void ShowPath();
    void HidePath();
    void Let();
    UPROPERTY(Transient) TObjectPtr<UObolonArsenal> Arsenal;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Dots;
    UPROPERTY(Transient) TArray<TWeakObjectPtr<AObolonThrown>> Charges;
    TArray<FVector> Path;
    bool bAim = false, bLet = false;
    float Toss = 0;
    int32 Throws = 0;
};
