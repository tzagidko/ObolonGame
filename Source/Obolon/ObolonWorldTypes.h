#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ObolonWorldTypes.generated.h"

class UWorld;

/**
 * Общие типы игрового мира: точки регионов, границы и записи игрового слоя ячеек.
 * Координаты везде в сантиметрах мира UE. В городе X — восток, Y — юг; файлы Content/Obolon/Runtime
 * хранят те же оси в метрах (умножайте на 100). См. Docs/Architecture/WorldRegistry.md.
 */

/** Точка региона: место, точка маршрута, будущая точка появления, пост, магазин, убежище. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonRegionPoint
{
    GENERATED_BODY()

    /** Уникален внутри региона, например Place.1. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName Id;
    /** Вид точки: Place, RouteStop, NPCSpawn, EnemyPost, Shop, Safehouse. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName Category;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FText DisplayName;
    /** Сантиметры мира. Z = 0 — «на земле», высоту берёт тот, кто ставит объект. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FVector Location = FVector::ZeroVector;
    /** Куда смотреть, градусы. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") float Yaw = 0;
};

/** Вход в интерьер. Сам интерьер — отдельный уровень или ячейка, его пока нет ни одного. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonInteriorRef
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName InteriorId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FObolonRegionPoint Entrance;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TSoftObjectPtr<UWorld> Level;
};

/**
 * Граница региона на плоскости XY, сантиметры мира. Если задан многоугольник — проверка по нему
 * (чётно-нечётное правило), иначе по прямоугольнику Box.
 */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonRegionBounds
{
    GENERATED_BODY()

    /** Вершины по порядку, без повтора первой в конце. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TArray<FVector2D> Polygon;
    /** Используется, когда многоугольник пуст. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FBox2D Box = FBox2D(ForceInit);

    bool IsSet() const { return Polygon.Num() >= 3 || Box.bIsValid; }
    /** Описанный прямоугольник: у многоугольника — по вершинам. */
    FBox2D GetBox() const;
    bool Contains(const FVector2D& P) const;
    /** Пересекает ли граница прямоугольник (например, ячейку города). */
    bool Intersects(const FBox2D& Rect) const;
};

/** Объект игрового слоя, привязанный к ячейке города. Создаётся при загрузке ячейки, убирается при выгрузке. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonCellObject
{
    GENERATED_BODY()

    /** Постоянный ID: по нему ищутся дубликаты и сохраняется состояние. Например Shop.Obolon.001. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName ObjectId;
    /** Interactable, Loot, Shop, Safehouse, NPCSpawn, WorldEvent… */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName Category;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TSoftClassPtr<AActor> ActorClass;
    /** Сантиметры мира. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FTransform Transform;
    /** Ячейка города. Реестр вычисляет её из Transform при регистрации. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") FIntPoint Cell = FIntPoint(-1, -1);
    /** Помещение, вместе с которым объект появляется и уходит. Пусто — вместе с ячейкой. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName InteriorId;
    /** Настройки класса: модель, ключ, таблица предметов. Актор получает их до BeginPlay (IObolonCellActor::Setup). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TMap<FName, FString> Params;

    FString Param(FName Key, const FString& Default = FString()) const { const FString* V = Params.Find(Key); return V ? *V : Default; }
    float Number(FName Key, float Default = 0) const { const FString* V = Params.Find(Key); return V ? FCString::Atof(**V) : Default; }
};

/** Что объект помнит между выгрузками ячейки и между сохранениями. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonCellObjectState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", SaveGame) FName ObjectId;
    /** Объект уничтожен в игре (подобран, сломан): больше не создаётся. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", SaveGame) bool bRemoved = false;
    /** Свои значения объекта: открыт, заперт, сколько осталось. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", SaveGame) TMap<FName, FString> Values;
    /** Объект увели с исходного места (транспорт): дальше он живёт в Transform и в ячейке под ним. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", SaveGame) bool bMoved = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", SaveGame) FTransform Transform;
};

UINTERFACE(meta=(CannotImplementInterfaceInBlueprint))
class UObolonCellActor : public UInterface { GENERATED_BODY() };

/**
 * Необязательный интерфейс актора игрового слоя: свои данные в FObolonCellObjectState.
 * Без него реестр помнит только, уничтожен ли объект.
 */
class OBOLON_API IObolonCellActor
{
    GENERATED_BODY()
public:
    /** Запись реестра, по которой создан актор. До LoadCellState и BeginPlay. */
    virtual void Setup(const FObolonCellObject& Object) {}
    /** Сразу после создания, до BeginPlay; ещё раз — при загрузке сохранения. */
    virtual void LoadCellState(const FObolonCellObjectState& State) {}
    /** Загрузка игры: из нынешнего состояния в записанное не вернуться (мёртвый записан живым) — поставить объект заново. */
    virtual bool NeedsRespawn(const FObolonCellObjectState& State) const { return false; }
    /** Перед выгрузкой ячейки и при сохранении. */
    virtual void SaveCellState(FObolonCellObjectState& State) const {}
};
