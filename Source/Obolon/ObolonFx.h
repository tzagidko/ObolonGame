#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonFx.generated.h"

class UAudioComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;

/** Во что попали: от этого зависят искры, крошка, след и звук. */
enum class EObolonSurface : uint8 { Concrete, Metal, Wood, Living, Count };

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
    void Impact(const FHitResult& Hit, bool bTarget, bool bSound, bool bMark = true);
    /** Живая цель, тег компонента, физический материал, имя материала; по умолчанию — камень. */
    static EObolonSurface SurfaceOf(const FHitResult& Hit, bool bTarget);
    /** Гильза: вылетает, звякает о пол и пропадает. Size — длина, см. */
    void Casing(FVector At, FVector Velocity, float Size);
    /** Пустой магазин: выпал из рукояти, ударился о пол, полежал и пропал. */
    void DropMagazine(FVector At, FRotator Turn, FVector Velocity);
    /** Взрыв: вспышка, искры, дым, копоть, звук. */
    void Blast(FVector At, float Radius, USoundBase* Sound);
    /** Сноп искр: из точки At по направлению Dir (его длина — скорость, см/с). */
    void Sparks(FVector At, FVector Dir, int32 Count);
    /** Клуб дыма: медленно поднимается и тает. Size — поперечник, см. */
    void Smoke(FVector At, FVector Drift, float Size);
    /** Звук в точке мира. Затихает с расстоянием, высота тона чуть меняется. */
    UAudioComponent* Play(USoundBase* Sound, FVector At, float Volume, bool bNear = false, float Pitch = 1);
    /** Затухание звуков от предметов: слышно метров на двадцать. */
    USoundAttenuation* GetNear() const { return Near; }

    int32 NumBits() const { return Bits.Num(); }
    /** Последняя поверхность, в которую попали: для проверок. */
    EObolonSurface GetLastSurface() const { return LastSurface; }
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
        double Floor = -1e9;  // гильза: где пол
        FRotator Spin = FRotator::ZeroRotator;
    };

    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Mesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> Hole;
    UPROPERTY() TObjectPtr<USoundBase> ImpactSound;
    /** По три на поверхность, подряд: камень, металл, дерево, живое. */
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Hits;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Clinks;
    /** Дробь не должна звучать десятком голосов сразу. */
    UPROPERTY() TObjectPtr<USoundConcurrency> Few;
    UPROPERTY() TObjectPtr<UPointLightComponent> Glare;
    UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
    UPROPERTY() TObjectPtr<USoundAttenuation> Near;
    TArray<FBit> Bits;
    EObolonSurface LastSurface = EObolonSurface::Concrete;
    float GlareLeft = 0;
    TArray<TWeakObjectPtr<UDecalComponent>> Marks;
};
