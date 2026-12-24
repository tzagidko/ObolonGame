#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PCGPoint.h"
#include "PCGSettings.h"
#include "Tasks/Task.h"
#include "ObolonEnvironment.generated.h"

class AObolonCity;
class UPCGComponent;
class ULightComponent;
class UPCGObolonPointsSettings;
class UPCGPointData;
struct FObolonGround;
enum class EObolonPointSource : uint8;

/**
 * Слой окружения города. Отдельные файлы Content/Obolon/Environment, базовые ячейки Content/Obolon/Cells не меняются.
 *   Cells/eXX_YY.bin  предметы, свет, декали и карта поверхностей ячейки; список схематичных предметов, которые он заменяет
 *   Openings.txt      проёмы спусков: где вырезать землю и тротуар
 * Пишет Tools/Env/bake.py. Описание: Docs/Art/EnvironmentPCG.md, Docs/Art/Minska_Station_Benchmark.md.
 * Ключ -ObolonNoEnv выключает слой целиком (сравнение «до/после», откат без правки файлов).
 * Ключ -ObolonEnvSkip=trees,plants,litter,props,lights,decals выключает части.
 */
namespace ObolonEnv
{
    /** Тип поверхности, младшие 4 бита карты. Порядок как в Tools/Env/surfaces.py. */
    enum ESurface : uint8 { None, Ground, Lawn, Wood, Path, Road, Paved, Building, Water, Sand, Play, Flower, Blocked, Yard };
    /** Тип территории, старшие 4 бита карты. */
    enum EZone : uint8 { Street, Court, Commercial, Industrial, Park, Quay, Metro, Market };

    enum EItemFlags : uint16 { Near = 1, NoCollision = 2, NoShadow = 4, Under = 8, Large = 16 };

    struct FItem { uint16 Mesh = 0, Flags = 0; FVector3f P, R, S; };
    struct FLight { FVector3f P; FLinearColor Color; float Power = 0, Radius = 0, Yaw = 0, Pitch = 0, Cone = 0; uint32 Flags = 0; };
    struct FDecal { FVector3f P, R, S; uint32 Tile = 0; float Bright = .5f, Alpha = 1; };
    struct FPlant { FVector P; FName Species; float Height = 0; bool bOsm = false; int32 Id = 0; };

    /** Данные одной ячейки. Координаты — сантиметры мира. */
    struct FCell
    {
        TSet<uint32> Skip;
        TArray<FString> Meshes;
        TArray<FItem> Items;
        TArray<FLight> Lights;
        TArray<FDecal> Decals;
        /** 224 x 224 клеток по 0,75 м, два байта: поверхность | территория << 4; до стены | до проезжей части << 4 (шаг 0,5 м). */
        TArray<uint8> Raster;
        static constexpr int32 Side = 224;
        uint16 At(int32 I, int32 J) const { const int32 K = 2 * (J * Side + I); return Raster[K] | uint16(Raster[K + 1]) << 8; }
    };

    /** Выпуклый проём в земле: контур в метрах, высоты в метрах. bSigns — не проём, а место, где убраны вывески схематичного навеса. */
    struct FOpening { FString Id; TArray<FVector2D> Ring; FBox2D Box = FBox2D(ForceInit); double Low = 0, High = 0; bool bSigns = false; };

    /** Включён ли слой и его часть (nullptr — слой в целом). */
    OBOLON_API bool IsOn(const TCHAR* Part = nullptr);
    /** Читает файл ячейки. nullptr, если слоя для неё нет или он собран для другой версии ячейки. */
    OBOLON_API TSharedPtr<FCell> LoadCell(int32 X, int32 Y, const TArray<uint8>& BaseCell);
    OBOLON_API const TArray<FOpening>& Openings();
    /** Точка в метрах внутри проёма (с запасом в метрах). */
    OBOLON_API bool InOpening(FVector2D P, double Margin = 0);
    /** Вырезает проёмы из секции ячейки. Вершины в сантиметрах относительно Origin, Tris — тройки. Возвращает число разрезанных треугольников. */
    OBOLON_API int32 Cut(const FVector& Origin, TArray<FVector>& P, TArray<FVector2D>& UV, TArray<FColor>& C, TArray<int32>& Tris, bool bSigns = false);
    /** Все меши и графы слоя: город держит их в памяти, чтобы ячейки не читали диск во время игры. */
    OBOLON_API TArray<UObject*> LoadAssets();
    /** Высота земли в сантиметрах: между узлами сетки сглажена, на бортах и стенках берётся ближайший узел. */
    OBOLON_API double GroundZ(const FObolonGround& City, FVector2D P);
    /** Очищает кэш PCG и отдаёт список промежуточных точек, которые больше никому не нужны. Вызывать, только когда ни один граф не работает. */
    OBOLON_API void DropCache(UWorld* World, TArray<TWeakObjectPtr<UPCGPointData>>& Spent);
    /** Возвращает память таких точек, не дожидаясь сборки мусора: на ячейку их набирается десятки мегабайт. */
    OBOLON_API void Release(UPCGPointData& Points);
    /** Деревья и кусты ячейки из Geo/Vegetation.csv (копия в Environment/Plants.txt). */
    OBOLON_API const TArray<FPlant>& Plants(int32 X, int32 Y);

    /** Настройки узла Obolon Cell Points, от которых зависят точки. */
    struct FPointQuery
    {
        EObolonPointSource Source;
        float Spacing = 1, Lift = 0, NominalHeight = 1;
        int32 Salt = 0;
        TArray<int32> Surfaces;
        bool bOffRoad = true;
        explicit FPointQuery(const UPCGObolonPointsSettings& S);
        bool operator==(const FPointQuery& O) const { return Source == O.Source && Spacing == O.Spacing && Lift == O.Lift && NominalHeight == O.NominalHeight && Salt == O.Salt && bOffRoad == O.bOffRoad && Surfaces == O.Surfaces; }
    };
    /** Точки одного узла. Считаются в фоне, узел только перекладывает их в данные PCG, по столбцу за раз. */
    struct FPointSet
    {
        TArray<FPCGPoint> Good, Bad;
        TArray<int32> Id, Surface, Zone, Osm, BadId;
        TArray<float> Wall, Road, Pick, Height;
        TArray<FString> Species;
        TArray<FName> Why;
        TArray<int64> Keys;
        int32 Stage = 0;
    };
    OBOLON_API TSharedPtr<FPointSet> MakePoints(const FPointQuery& Query, const FCell& Data, FIntPoint Tile, const FObolonGround& City);
}

/**
 * Предметы, свет, декали и PCG-графы одной ячейки. Живёт и умирает вместе с AObolonCell, отдельных акторов не создаёт.
 * Ступени: 0 — крупное (станция, навесы, деревья), грузится вместе с ячейкой; 1 — предметы улицы и кусты; 2 — мелочь, трава, свет, декали.
 */
UCLASS()
class OBOLON_API UObolonCellEnvironment : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonCellEnvironment();
    /** Вызывает ячейка сразу после своей геометрии: ступень 0 с коллизией встаёт в очередь. */
    void Begin(TSharedPtr<ObolonEnv::FCell> InData, FIntPoint InTile);
    /** Distance — от игрока до края ячейки, см. Ставит или убирает не больше одной ступени за вызов; true, если что-то изменилось. */
    bool Refresh(double Distance);
    /** Выполняет очередь до Deadline, но не меньше одного дела. true, если она пуста. */
    bool Work(double Deadline);
    /** Убирает весь слой ячейки частями. true, когда всё убрано. */
    bool Leave(double Deadline);
    /** Точки, посчитанные заранее для узла с такими настройками. */
    TSharedPtr<ObolonEnv::FPointSet> FindPoints(const ObolonEnv::FPointQuery& Query) const;
    void DropPoints(const ObolonEnv::FPointQuery& Query);
    bool IsBusy() const;
    FString Describe() const;
    /** Все три ступени слоя поставлены. */
    bool IsComplete() const { return bOn[0] && bOn[1] && bOn[2] && !IsBusy(); }
    const TSharedPtr<ObolonEnv::FCell>& GetData() const { return Data; }
    FIntPoint GetTile() const { return Tile; }
    /** Точек, которые источники PCG отбросили, по причинам. */
    TMap<FName, int32> Rejected;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function) override;
private:
    void Place(int32 Step);
    void Remove(int32 Step);
    void Grow(int32 Step);
    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Mid;
    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Small;
    UPROPERTY(Transient) TArray<TObjectPtr<UPCGComponent>> Graphs;
    UPROPERTY(Transient) TArray<TObjectPtr<ULightComponent>> Flicker;
    TArray<float> FlickerPower;
    using FPoints = TArray<TPair<ObolonEnv::FPointQuery, TSharedPtr<ObolonEnv::FPointSet>>>;
    /** Граф ждёт своих точек из фоновой задачи. */
    struct FSeed { int32 Row = 0, Step = 0; UE::Tasks::TTask<FPoints> Task; };
    void Sow(const FSeed& Seed);
    TArray<FSeed> Seeds;
    FPoints Points;
    TArray<TUniqueFunction<void()>> Jobs;
    int32 NextJob = 0;
    TSharedPtr<ObolonEnv::FCell> Data;
    FIntPoint Tile = FIntPoint::ZeroValue;
    bool bOn[3] = {false, false, false};
    bool bLeaving = false;
};

UENUM(BlueprintType)
enum class EObolonPointSource : uint8
{
    /** Деревья и кусты из Geo/Vegetation.csv: координаты, порода и высота берутся как есть. */
    Vegetation,
    /** Точки по карте поверхностей ячейки: постоянная сетка со сдвигом от хеша клетки. */
    Surface
};

/**
 * Источник точек для PCG-графов города. Точки зависят только от данных ячейки и настроек узла,
 * поэтому повторная генерация даёт тот же набор. Высота берётся из сетки земли, а не лучом вниз:
 * точка не может попасть на пол перехода или на навес.
 * Атрибуты Surface: Surface, Zone (int), WallDist, RoadDist (м), Pick (0..1), PointId (int). Vegetation: Species (строка), Height, Osm, PointId; плотность — случайное число 0..1 от номера растения.
 */
UCLASS(BlueprintType, ClassGroup = (Procedural))
class OBOLON_API UPCGObolonPointsSettings : public UPCGSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = Settings) EObolonPointSource Source = EObolonPointSource::Surface;
    /** Шаг сетки точек, м. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = Settings, meta = (ClampMin = "0.4")) float Spacing = 1.5f;
    /** Соль хеша: разные графы получают разные точки. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = Settings) int32 Salt = 1;
    /** Сдвиг по высоте над сеткой земли, см. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = Settings) float Lift = 0;
    /** Высота меша при масштабе 1, м: масштаб точки = Height / NominalHeight. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = Settings) float NominalHeight = 10;
    /** Только эти поверхности (числа ObolonEnv::ESurface). Пусто — все, кроме домов, воды и закрытых зон. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = Settings) TArray<int32> Surfaces;
    /** Маска дорог (бит ROAD сетки Ground.bin, она снята с полигонов асфальта): пока все три флага выключены, на проезжей части точек нет.
     *  Разрешить этому виду предметов стоять на дороге. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings|Road") bool bAllowRoadPlacement = false;
    /** Это намеренное препятствие: баррикада, блокпост. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings|Road") bool bIntentionalRoadObstacle = false;
    /** Не читать маску вовсе. */
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Settings|Road") bool bIgnoreRoadExclusion = false;

#if WITH_EDITOR
    virtual FName GetDefaultNodeName() const override { return FName(TEXT("ObolonCellPoints")); }
    virtual FText GetDefaultNodeTitle() const override { return NSLOCTEXT("Obolon", "PCGPoints", "Obolon Cell Points"); }
    virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Sampler; }
#endif
protected:
    virtual TArray<FPCGPinProperties> InputPinProperties() const override { return {}; }
    virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
    virtual FPCGElementPtr CreateElement() const override;
};

class FPCGObolonPointsElement : public IPCGElement
{
public:
    virtual bool CanExecuteOnlyOnMainThread(FPCGContext* Context) const override { return true; }
    virtual bool IsCacheable(const UPCGSettings* InSettings) const override { return false; }
protected:
    virtual bool ExecuteInternal(FPCGContext* Context) const override;
};

/** Помощник сборочных скриптов: Python в 5.5 не видит скрытые выходы материала (например, World Position Offset). */
UCLASS()
class OBOLON_API UObolonEnvTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category = "Obolon")
    static bool ConnectOffset(class UMaterial* Material, class UMaterialExpression* From);
    /** Положение и подпись узла в редакторе графа. */
    UFUNCTION(BlueprintCallable, Category = "Obolon")
    static void MoveNode(class UPCGNode* Node, int32 X, int32 Y, FName Title);
    /** Узел Attribute Filter Range: пропускает точки, у которых Min <= Attribute <= Max. Целые атрибуты (Surface, Zone) сравниваются как целые. */
    UFUNCTION(BlueprintCallable, Category = "Obolon")
    static bool SetRange(class UPCGSettings* Filter, FName Attribute, float Min, float Max, bool bInteger);
    /**
     * Добавляет меш в узел Static Mesh Spawner. Category пустая — выбор по весу; иначе по строковому атрибуту CategoryAttribute.
     * CullEnd — дальность в метрах (0 — без ограничения). Material — замена всех слотов листвы, может быть пустой.
     */
    UFUNCTION(BlueprintCallable, Category = "Obolon")
    static bool AddMesh(class UPCGSettings* Spawner, FName CategoryAttribute, const FString& Category, class UStaticMesh* Mesh, int32 Weight, float CullEnd, bool bShadow, bool bCollision, class UMaterialInterface* Material);
};
