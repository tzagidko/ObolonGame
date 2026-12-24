#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonFx.generated.h"

class UDecalComponent;
class UInstancedStaticMeshComponent;
class USoundAttenuation;
class USoundBase;

/** Эффекты на весь уровень: трассеры, искры, дым, следы и звук. Создаётся сам при первом обращении. */
UCLASS(NotPlaceable, Transient)
class OBOLON_API AObolonFx : public AActor
{
    GENERATED_BODY()
public:
    AObolonFx();
    static AObolonFx* Get(const UObject* Context);

    void Tracer(FVector From, FVector To, FLinearColor Color);
    /** Искры, след и (по желанию) звук удара. bTarget — попали в цель, а не в стену. */
    void Impact(const FHitResult& Hit, bool bTarget, bool bSound);
    /** Сноп искр: из точки At по направлению Dir (его длина — скорость, см/с). */
    void Sparks(FVector At, FVector Dir, int32 Count);
    /** Клуб дыма: медленно поднимается и тает. Size — поперечник, см. */
    void Smoke(FVector At, FVector Drift, float Size);
    /** Звук в точке мира. Затихает с расстоянием, высота тона чуть меняется. */
    void Play(USoundBase* Sound, FVector At, float Volume, bool bNear = false);
    /** Затухание звуков от предметов: слышно метров на двадцать. */
    USoundAttenuation* GetNear() const { return Near; }

    int32 NumBits() const { return Bits.Num(); }
    int32 NumMarks() const { return Marks.Num(); }

    virtual void Tick(float Dt) override;

protected:
    virtual void BeginPlay() override;

private:
    struct FBit
    {
        FVector Pos, Velocity;
        FRotator Rotation;
        FLinearColor Color;
        float Size = 1, Age = 0, Life = 1;
        float Distance = 0; // больше нуля только у трассера
        float Weight = 1;   // доля силы тяжести; у дыма меньше нуля
        float Stretch = 1;  // длина вдоль полёта
    };

    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Mesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> Hole;
    UPROPERTY() TObjectPtr<USoundBase> ImpactSound;
    UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
    UPROPERTY() TObjectPtr<USoundAttenuation> Near;
    TArray<FBit> Bits;
    TArray<TWeakObjectPtr<UDecalComponent>> Marks;
};
