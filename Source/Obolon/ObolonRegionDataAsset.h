#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObolonWorldTypes.h"
#include "ObolonRegionDataAsset.generated.h"

/**
 * Регион мира: граница, точки и связанные ячейки города. Ассеты DA_Region_* лежат в /Game/Data/Regions,
 * Asset Manager находит их как тип ObolonRegion (Config/DefaultGame.ini), реестр мира регистрирует те,
 * что относятся к открытой карте. Заполняйте только проверенными данными: пустой список честнее выдуманного.
 */
UCLASS(BlueprintType)
class OBOLON_API UObolonRegionDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    /** Тип для Asset Manager. */
    static const FPrimaryAssetType AssetType;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") FName RegionId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") FText DisplayName;
    /** Карта, к которой относятся координаты. Пусто — любая карта. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") TSoftObjectPtr<UWorld> Level;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") FObolonRegionBounds Bounds;
    /** Ячейки города (TileX, TileY). Пусто — реестр вычислит их по границе и сетке города. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") TArray<FIntPoint> CellIds;

    /** Пока сторон нет: поле для будущих фракций. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") FName ControllingFactionId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") TArray<FObolonRegionPoint> PointsOfInterest;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") TArray<FObolonRegionPoint> NPCSpawnPoints;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") TArray<FObolonRegionPoint> EnemyPosts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") TArray<FObolonRegionPoint> Shops;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") TArray<FObolonRegionPoint> Safehouses;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") TArray<FObolonInteriorRef> Interiors;
    /** Какие типы событий здесь допустимы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region|Future") TArray<FName> WorldEvents;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    /** Относится ли регион к этой карте (по Level). */
    bool AppliesTo(const UWorld* World) const;
    /** Все точки: места, посты, магазины, убежища, входы в интерьеры. */
    TArray<FObolonRegionPoint> GetAllPoints() const;
};
