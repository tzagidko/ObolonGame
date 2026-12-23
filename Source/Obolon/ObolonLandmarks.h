#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

namespace ObolonEnv { struct FCell; }

/**
 * Здания из Obolon Ink 0.6 отдельным слоем поверх города: храм с каплицей и оградой, дома рядом, кессон в «Наталке», двор с аптекой.
 * Файлы Content/Obolon/Sites пишет Tools/Landmarks/bake.py. Ячейки города, сетка высот и слой окружения на диске не меняются.
 *   Cells/sXX_YY.bin  какие треугольники и предметы ячейки скрыть, где убрать предметы и растения, новая геометрия
 *   Ground.bin        дополнение к сетке: стены ограды, открытые навесы
 * Описание: Docs/Art/Landmarks06.md. Ключ -ObolonNoSites выключает слой целиком.
 */
namespace ObolonSites
{
    struct FPart { int32 Section = 0; FProcMeshSection Mesh; };

    /** Данные одной ячейки. Собираются в фоновой задаче, объектов движка здесь нет. */
    struct FCell
    {
        /** Слот -> [первый, последний) треугольник старых коробок, по возрастанию. */
        TMap<uint32, TArray<FIntPoint>> Tris;
        TArray<uint32> Instances;
        /** Контуры в метрах, внутри которых предметы и растения слоя окружения не ставятся. */
        TArray<TArray<FVector2D>> Free;
        TArray<FPart> Parts;
    };

    bool IsOn();
    /** nullptr, если для ячейки ничего нет или файл собран для другой её версии. Origin — центр ячейки, см. */
    TSharedPtr<FCell> LoadCell(int32 X, int32 Y, const TArray<uint8>& BaseCell, const FVector& Origin);
    /** Убирает из прочитанного слоя окружения то, что попало внутрь контуров, и закрывает их для растений. */
    void Clear(const FCell& Site, ObolonEnv::FCell& Layer, FIntPoint Tile);
    /** Дополняет прочитанную сетку Runtime/Ground.bin в памяти. */
    void PatchGround(TArray<uint8>& Grid);
}
