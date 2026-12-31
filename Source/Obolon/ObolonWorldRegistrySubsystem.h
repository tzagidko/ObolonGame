#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonWorldTypes.h"
#include "ObolonWorldRegistrySubsystem.generated.h"

class UObolonRegionDataAsset;

/** Состояния объектов ячеек в сохранении. Сейчас пишется в память; слот сохранений — следующий этап. */
UCLASS()
class OBOLON_API UObolonWorldSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) TArray<FObolonCellObjectState> CellObjects;
};

/**
 * Реестр мира одной карты: регионы и объекты игрового слоя, привязанные к ячейкам города.
 *
 * Подсистема мира (UWorldSubsystem), потому что всё в ней относится к открытой карте: координаты регионов,
 * загруженные ячейки, живые акторы. Новая карта — новый реестр, ничего не переносится между картами по ошибке.
 * Создаётся только в игре и PIE, не в мире редактора.
 *
 * Регионы: при старте игры берёт из Asset Manager все ассеты типа ObolonRegion (/Game/Data/Regions)
 * и регистрирует те, у которых поле Level совпадает с открытой картой.
 *
 * Объекты ячеек: AObolonCell сообщает о загрузке (BeginPlay) и выгрузке (EndPlay). Реестр создаёт актор
 * объекта, когда его ячейка загружена, и убирает при выгрузке, сохраняя состояние. Один ID — не больше одного актора.
 */
UCLASS()
class OBOLON_API UObolonWorldRegistrySubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static UObolonWorldRegistrySubsystem* Get(const UObject* WorldContext);

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    // ---------------------------------------------------------------- Регионы

    /** false: пустой ассет, нет RegionId или такой ID уже есть. Ошибки пишутся в лог LogObolonWorld. */
    UFUNCTION(BlueprintCallable, Category="Obolon|World") bool RegisterRegion(UObolonRegionDataAsset* Region);
    UFUNCTION(BlueprintPure, Category="Obolon|World") UObolonRegionDataAsset* GetRegionById(FName RegionId) const;
    /** Регион, внутри границы которого точка (сантиметры мира). Из нескольких — самый маленький. nullptr — ни одного. */
    UFUNCTION(BlueprintPure, Category="Obolon|World") UObolonRegionDataAsset* GetRegionAtLocation(FVector WorldLocation) const;
    UFUNCTION(BlueprintPure, Category="Obolon|World") TArray<FObolonRegionPoint> GetRegionPointsOfInterest(FName RegionId) const;
    /** Ячейки из ассета, а если там пусто — вычисленные по границе. */
    UFUNCTION(BlueprintPure, Category="Obolon|World") TArray<FIntPoint> GetRegionCellIds(FName RegionId) const;
    UFUNCTION(BlueprintPure, Category="Obolon|World") bool IsRegionRegistered(FName RegionId) const;
    UFUNCTION(BlueprintPure, Category="Obolon|World") int32 GetRegionCount() const { return Regions.Num(); }

    /** Регистрирует найденные Asset Manager регионы этой карты. Возвращает, сколько добавлено. */
    int32 RegisterRegionsFromAssetManager();
    /** Ячейки города, которые задевает граница и у которых есть файл. */
    static TArray<FIntPoint> CellsInBounds(const FObolonRegionBounds& Bounds);
    /** Ячейка города под точкой (сантиметры мира); (-1, -1) вне сетки. */
    static FIntPoint CellAt(const FVector& WorldLocation);

    // ---------------------------------------------------------------- Объекты ячеек

    /** false: нет ID или класса, точка вне сетки ячеек, такой ID уже есть. Если ячейка загружена, актор появляется сразу. */
    UFUNCTION(BlueprintCallable, Category="Obolon|World") bool RegisterCellObject(const FObolonCellObject& Object);
    /** Убирает объект, его актор и состояние. */
    UFUNCTION(BlueprintCallable, Category="Obolon|World") bool UnregisterCellObject(FName ObjectId);
    UFUNCTION(BlueprintPure, Category="Obolon|World") AActor* GetCellObjectActor(FName ObjectId) const;
    /** Текущее состояние: у живого актора спрашивает его самого. */
    UFUNCTION(BlueprintCallable, Category="Obolon|World") bool GetCellObjectState(FName ObjectId, FObolonCellObjectState& State);
    UFUNCTION(BlueprintPure, Category="Obolon|World") bool IsCellLoaded(FIntPoint Cell) const { return LoadedCells.Contains(Cell); }

    /** Объект с bMoved переехал: реестр спрашивает его место и привязывает к новой ячейке. */
    void NotifyObjectMoved(FName ObjectId) { if (Objects.Contains(ObjectId)) Collect(ObjectId); }

    /** ID объектов категории в порядке регистрации. */
    const TArray<FName>& GetObjects(FName Category) const { static const TArray<FName> None; const TArray<FName>* L = ByCategory.Find(Category); return L ? *L : None; }
    /** Где объект сейчас: живой — по актору, выгруженный — где его оставили. false — такого нет или он уничтожен. */
    bool GetObjectPlace(FName ObjectId, FTransform& Out) const;

    const FObolonCellObject* FindObject(FName ObjectId) const { return Objects.Find(ObjectId); }
    int32 GetObjectCount() const { return Objects.Num(); }

    /** Кого питает источник: объекты, у которых Params["Power"] = Source. */
    TArray<FName> GetPowered(FName Source) const { const TArray<FName>* List = ByPower.Find(Source); return List ? *List : TArray<FName>(); }
    void GetPowerSources(TArray<FName>& Out) const { ByPower.GetKeys(Out); }

    // Помещения (UObolonInteriorSubsystem). Объект с InteriorId стоит, только пока загружены и ячейка, и помещение.
    /** ID объектов помещения в постоянном порядке. */
    TArray<FName> GetInteriorObjects(FName InteriorId) const;
    /** Помещение начинает загружаться: объекты создаёт SpawnObject по одному, чтобы не занять весь кадр. */
    void OpenInterior(FName InteriorId) { LoadedInteriors.Add(InteriorId); }
    void SpawnObject(FName ObjectId);
    /** Помещение уходит: все его объекты убраны, состояния сохранены. */
    void CloseInterior(FName InteriorId);
    /** Состояние объекта без актора: прочитать или записать. */
    const FObolonCellObjectState* PeekState(FName ObjectId) const { return States.Find(ObjectId); }
    void SetCellObjectState(const FObolonCellObjectState& State);
    /** Все состояния; у живых акторов спрашивает их самих. */
    void GetAllStates(TArray<FObolonCellObjectState>& Out);
    void SetAllStates(const TArray<FObolonCellObjectState>& In);

    /** Зовёт AObolonCell. Повторный вызов для той же ячейки ничего не дублирует. false — до срока Deadline поставлены не все объекты: позвать ещё раз. */
    bool NotifyCellLoaded(FIntPoint Cell, double Deadline = MAX_dbl);
    void NotifyCellUnloaded(FIntPoint Cell);

    /** Состояния всех объектов в байты (USaveGame). */
    UFUNCTION(BlueprintCallable, Category="Obolon|World") bool SaveCellStates(TArray<uint8>& Bytes);
    /** Возвращает состояния из байтов: убранные объекты исчезают, остальные получают свои значения или появляются снова. */
    UFUNCTION(BlueprintCallable, Category="Obolon|World") bool LoadCellStates(const TArray<uint8>& Bytes);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UFUNCTION() void OnObjectDestroyed(AActor* Actor);
    void Spawn(const FObolonCellObject& Object);
    void Despawn(FName ObjectId, bool bKeepState);
    void Collect(FName ObjectId);
    /** Место записи и ячейка, вместе с которой она загружается. */
    void Rebind(FName ObjectId, const FTransform& To);
    bool CanStand(const FObolonCellObject& Object) const { return LoadedCells.Contains(Object.Cell) && (Object.InteriorId.IsNone() || LoadedInteriors.Contains(Object.InteriorId)); }

    UPROPERTY() TMap<FName, TObjectPtr<UObolonRegionDataAsset>> Regions;
    TMap<FName, TArray<FIntPoint>> RegionCells;

    UPROPERTY() TMap<FName, FObolonCellObject> Objects;
    UPROPERTY() TMap<FName, FObolonCellObjectState> States;
    TMap<FIntPoint, TArray<FName>> ByCell;
    TMap<FName, TArray<FName>> ByCategory;
    /** Исходные места объектов, которые переезжали. */
    TMap<FName, FTransform> Homes;
    TMap<FName, TWeakObjectPtr<AActor>> Live;
    TSet<FIntPoint> LoadedCells;
    /** Ячейки, где объекты ещё ставятся: кого уже пробовали. */
    TMap<FIntPoint, TSet<FName>> Tried;
    TSet<FName> LoadedInteriors;
    TMap<FName, TArray<FName>> ByInterior;
    TMap<FName, TArray<FName>> ByPower;
    /** Акторы убирает сам реестр: это не «объект уничтожен в игре». */
    bool bDespawning = false;
};
