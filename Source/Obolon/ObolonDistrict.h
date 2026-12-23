#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NavigationSystem.h"
#include "ObolonDistrict.generated.h"

class ALandscapeProxy;

/**
 * Навигация района: сетка для ИИ строится сразу на весь район.
 * В городе она строится только вокруг игрока и машины (Navigation Invokers, см. DefaultEngine.ini),
 * а район маленький, и врагам сетка нужна везде. Карта выбирает этот класс в World Settings → Navigation System Config.
 */
UCLASS()
class OBOLON_API UObolonNavigation : public UNavigationSystemV1
{
    GENERATED_BODY()
public:
    UObolonNavigation();
    virtual void PostInitProperties() override;
};

/** То, чего не умеет Python редактора. Нужны Tools/UE_District.py; работают только в редакторе. */
UCLASS()
class OBOLON_API UObolonDistrictTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Подгрузка частей карты по расстоянию (World Partition → Enable Streaming). */
    UFUNCTION(BlueprintCallable, Category="Obolon|District")
    static bool SetStreaming(UObject* WorldContext, bool bEnable);

    /**
     * Высоты ландшафта по сетке. Heights — Size×Size высот в сантиметрах, индекс [i * Size + j]:
     * точка X = Origin.X + i·Step, Y = Origin.Y + j·Step. Между точками высота плавная.
     * Слои правки (Edit Layers) выключаются: высоты пишутся прямо в ландшафт. Возвращает число вершин.
     */
    UFUNCTION(BlueprintCallable, Category="Obolon|District")
    static int32 SetLandscapeHeights(ALandscapeProxy* Landscape, const TArray<float>& Heights, int32 Size, FVector2D Origin, float Step);

    /** Строит сетку навигации сразу (как Build → Build Paths) и возвращает число плиток. */
    UFUNCTION(BlueprintCallable, Category="Obolon|District")
    static int32 BuildNavigation(UObject* WorldContext);
};
