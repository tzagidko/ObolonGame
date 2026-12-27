#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObolonInteriorTypes.generated.h"

class UStaticMesh;
class UTexture2D;
class UWorld;

/**
 * Общие типы этапа 2: доступность зданий, интерьеры, двери, обнаружения, предметы, сохранение.
 * Координаты — сантиметры мира, X восток, Y юг. Описание: Docs/Interiors/BuildingAccess.md.
 */

/** Можно ли войти в здание. */
UENUM(BlueprintType)
enum class EObolonBuildingAccess : uint8
{
    Closed,  // закрыто, за окнами только имитация
    Partial, // открыта часть: подъезд, лестница, магазин, крыша
    Full,    // связанная система помещений
    Special  // уникальная локация
};

/** Во что превратилось здание (часть D3 задания). */
UENUM(BlueprintType)
enum class EObolonDamageState : uint8 { Preserved, Abandoned, Burned, Collapsed, Fortified, Improvised };

UENUM(BlueprintType)
enum class EObolonInteriorState : uint8 { Unloaded, Preloading, Loading, Ready, Occupied, Unloading, Failed };

/** Physical — помещение внутри городской геометрии; Streamed — крупное, грузится зонами; Modular — типовое, собрано по правилам с постоянным Seed. */
UENUM(BlueprintType)
enum class EObolonInteriorKind : uint8 { Physical, Streamed, Modular };

UENUM(BlueprintType)
enum class EObolonDoorState : uint8 { Closed, Opening, Open, Closing, Locked, Blocked, Broken };

UENUM(BlueprintType)
enum class EObolonContainerState : uint8 { Closed, Opening, Open, Locked, Empty, Searched, Blocked };

UENUM(BlueprintType)
enum class EObolonGeneratorState : uint8 { Off, Starting, Running, Damaged, NoFuel, Unavailable };

UENUM(BlueprintType)
enum class EObolonDiscoveryType : uint8 { Landmark, Interior, Rooftop, HiddenRoom, HiddenRoute, LootCache, Container, SpecialLocation };

/** Что написать рядом с прицелом. */
UENUM(BlueprintType)
enum class EObolonPrompt : uint8 { None, Enter, Exit, Open, Close, Inspect, Take, Locked, Blocked, NeedKey, NoPower, Loading, SwitchOn, SwitchOff, Climb, Descend };

/** Здание: что это, откуда взялось и что в нём доступно. Список: Content/Obolon/Interiors/Data/Runtime/Buildings.json. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonBuildingDefinition
{
    GENERATED_BODY()
    /** Постоянный: код места и номер OSM, например RES.w1221945662. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName BuildingID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName SourceOSMID;
    /** Секции того же дома в OSM (building:part) и дома, вошедшие в комплекс. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FName> SectionOSMIDs;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName RegionID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FIntPoint CellID = FIntPoint(-1, -1);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonBuildingAccess AccessType = EObolonBuildingAccess::Closed;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName BuildingType;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") int32 FloorCount = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<int32> AccessibleFloors;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FName> EntranceIDs;
    /** ID помещений из Interiors.json. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FName> InteriorData;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bRoofAccessible = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bHasBasement = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonDamageState DamageState = EObolonDamageState::Abandoned;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName DiscoveryID;
    /** Середина основания и радиус, в котором здание считается увиденным. 0 — не ориентир. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector Location = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float DiscoveryRadius = 0;
};

/** Прямоугольная область помещения. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonZoneBox
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector Center = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector Half = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Yaw = 0;
    /** Точка в этой коробке, расширенной на Margin. */
    bool Contains(const FVector& P, double Margin = 0) const;
    double Distance(const FVector& P) const;
};

/** Место, вход в которое засчитывается как обнаружение. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonDiscoveryZone
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName DiscoveryID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonDiscoveryType Type = EObolonDiscoveryType::Interior;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText Title;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FObolonZoneBox Box;
};

/** Помещение или группа помещений, которая грузится целиком. Предметы лежат в Data/<InteriorID>.bin. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonInteriorDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName InteriorID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName BuildingID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonInteriorKind Kind = EObolonInteriorKind::Physical;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FIntPoint CellID = FIntPoint(-1, -1);
    /** Объём, внутри которого игрок считается вошедшим. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonZoneBox> Bounds;
    /** Метры от границы. 0 — взять из настроек подсистемы по виду помещения. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float PreloadDistance = 0;
    /** Метры до мелких вещей и света; 0 — из настроек. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float DetailDistance = 0;
    /** Акустика: Room, Hall, Stairwell, Basement, Open. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Acoustics;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonDiscoveryZone> Discoveries;
    /** Щиты за открытыми окнами: видны, пока помещение не загружено. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonZoneBox> Covers;
};

/** Предмет. Список: /Game/Obolon/Interiors/Data/DA_Items. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonItemDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Category;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=1)) int32 MaxStack = 99;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(MultiLine=true)) FText Description;
    /** ItemWeight: килограммы одной штуки. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0, DisplayName="Item Weight")) float Weight = .1f;
    /** Сколько ячеек занимает одна стопка. 0 — лежит в отдельном разделе и места не занимает: деньги, ключи. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 ItemSize = 1;
    /** В карман не лезет, только в рюкзак. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bBulky = false;
    /** Подходит в особые ячейки разгрузки: патроны, гранаты, перевязка. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bRig = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UTexture2D> Icon;
    /** Имя звука подбора: Take, TakeBottle, TakeMetal, TakeKey, TakeSoft. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Sound = TEXT("Take");
    /** Обычная цена в талонах: от неё торговец считает свою. 0 — не продаётся. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 Price = 0;
    /** Редкий предмет: подбор считается находкой. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bUnique = false;
};

UCLASS(BlueprintType)
class OBOLON_API UObolonItemSet : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TArray<FObolonItemDefinition> Items;
    const FObolonItemDefinition* Find(FName Id) const { return Items.FindByPredicate([Id](const FObolonItemDefinition& D) { return D.ItemID == Id; }); }
    static const UObolonItemSet* Get();
};

USTRUCT(BlueprintType)
struct OBOLON_API FObolonLootRow
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float Weight = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=1)) int32 Min = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=1)) int32 Max = 1;
};

/** Что бывает в контейнерах одного места: квартира, аптека, склад… Лежат в /Game/Obolon/Interiors/Data/LT_*. */
UCLASS(BlueprintType)
class OBOLON_API UObolonLootTable : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TArray<FObolonLootRow> Rows;
    /** Сколько разных предметов достаётся. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) int32 MinRolls = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) int32 MaxRolls = 3;
    /** Один и тот же Seed всегда даёт один и тот же набор. */
    TMap<FName, int32> Roll(int32 Seed) const;
    static const UObolonLootTable* Get(FName Name);
};

// ---------------------------------------------------------------- Сохранение: только постоянные ID, без ссылок на акторы

USTRUCT(BlueprintType)
struct OBOLON_API FObolonInteriorSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName InteriorID;
    UPROPERTY(SaveGame) int32 Visits = 0;
};

USTRUCT(BlueprintType)
struct OBOLON_API FObolonDoorSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName DoorID;
    UPROPERTY(SaveGame) EObolonDoorState State = EObolonDoorState::Closed;
    /** Куда распахнута: +1 или -1. */
    UPROPERTY(SaveGame) int32 Side = 1;
    UPROPERTY(SaveGame) bool bUnlocked = false;
};

USTRUCT(BlueprintType)
struct OBOLON_API FObolonContainerSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName ContainerID;
    UPROPERTY(SaveGame) EObolonContainerState State = EObolonContainerState::Closed;
    UPROPERTY(SaveGame) bool bUnlocked = false;
    /** Что осталось внутри. Пусто и State = Closed — ещё не открывали. */
    UPROPERTY(SaveGame) TMap<FName, int32> Items;
};

/** Хранилище и торговая точка: что лежит внутри. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonStoreSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName StoreID;
    UPROPERTY(SaveGame) bool bAvailable = true;
    UPROPERTY(SaveGame) TMap<FName, int32> Items;
};

USTRUCT(BlueprintType)
struct OBOLON_API FObolonGeneratorSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName GeneratorID;
    UPROPERTY(SaveGame) EObolonGeneratorState State = EObolonGeneratorState::Off;
};

USTRUCT(BlueprintType)
struct OBOLON_API FObolonDiscoverySaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName DiscoveryID;
    UPROPERTY(SaveGame) EObolonDiscoveryType Type = EObolonDiscoveryType::Landmark;
    UPROPERTY(SaveGame) int32 Order = 0;
};
// Подобранный предмет: FObolonCellObjectState.bRemoved, отдельная структура ему не нужна.
