#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "ObolonSling.generated.h"

class UObolonRiderFigure;
class UObolonWeaponDisplayComponent;

/** Из чего ремень. None — ремня нет. */
UENUM(BlueprintType)
enum class EObolonSlingLook : uint8 { None, Leather, Fabric, Tactical };

/**
 * Ремень оружия, от антабки до антабки. За спиной лежит на теле по пути из файла оружия (FObolonMount::Strap), в руках свисает дугой,
 * между ними переходит плавно. Физики нет: форма считается заново из рук, тела и оружия, поэтому ремень от них не отстаёт.
 */
UCLASS()
class OBOLON_API UObolonSling : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    UObolonSling(const FObjectInitializer& Init);
    static constexpr int32 Count = 26; // столько точек и у пути на теле
    /**
     * Worn — путь на теле в мире, от приклада к стволу (может быть пуст); On — 1 весь на теле, 0 весь в руках.
     * Man — чьи руки и шею обходить; nullptr — оружие лежит или висит само.
     */
    void Lay(const UObolonWeaponDisplayComponent& Gun, const UObolonRiderFigure* Man, TConstArrayView<FVector> Worn, float On, float Dt);
    /** Линия ремня в мире: для проверок. */
    const TArray<FVector>& GetLine() const { return Line; }
    EObolonSlingLook Look = EObolonSlingLook::None;

private:
    void Draw(const FTransform& Gun, const FVector& Axis);
    TArray<FVector> Line, Wide;
    TArray<FVector> Points, Normals;
    TArray<FVector2D> Uvs;
    TArray<FProcMeshTangent> Tangents;
    /** Куда ремень тянет вес, в осях мира: на рывках отстаёт. */
    FVector Down = FVector(0, 0, -1), GunWas = FVector::ZeroVector, GunRate = FVector::ZeroVector;
    bool bBuilt = false, bWas = false;
};
