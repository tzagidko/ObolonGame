#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "ObolonReins.generated.h"

class USkeletalMeshComponent;

/**
 * Поводья: ремень от колец удил вдоль шеи к рукам всадника и петля между ними. Без всадника лежат на холке.
 * Строятся в конце кадра по костям лошади, поэтому идут за головой, шеей и руками.
 */
UCLASS()
class OBOLON_API UObolonReins : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    UObolonReins(const FObjectInitializer& Init);
    /** false — у модели нет нужных костей: BitL, BitR, ReinL, ReinR, Neck_01–03, Chest. */
    bool Bind(USkeletalMeshComponent* Horse);
    /** Поводья в руках или на холке; переход плавный. */
    void Hold(bool bOn) { bHeld = bOn; }
    /** Длина ремня в этом кадре, см. */
    float GetLength() const { return Length; }
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    void Lay();
    /** Точка исходной позы, едущая за костью, в мире. */
    FVector On(int32 Bone, const FVector& Rest) const;

    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Body;
    FName Names[6];
    FTransform Back[6];     // от исходной позы к кости
    FVector Fwd = FVector::ForwardVector, Right = FVector::RightVector; // в осях модели
    TArray<FVector> Points, Normals;
    TArray<FVector2D> Uvs;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Faces;
    float Held = 0, Length = 0;
    bool bHeld = false, bBuilt = false;
};
