#include "ObolonWorldRegistrySubsystem.h"
#include "Obolon.h"
#include "ObolonPreload.h"
#include "ObolonRegionDataAsset.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonWorld, Log, All);

UObolonWorldRegistrySubsystem* UObolonWorldRegistrySubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UObolonWorldRegistrySubsystem>() : nullptr;
}

bool UObolonWorldRegistrySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UObolonWorldRegistrySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    RegisterRegionsFromAssetManager();
}

void UObolonWorldRegistrySubsystem::Deinitialize()
{
    bDespawning = true; // мир закрывается: акторы уходят не по воле игры
    Super::Deinitialize();
}

// ---------------------------------------------------------------- Регионы

int32 UObolonWorldRegistrySubsystem::RegisterRegionsFromAssetManager()
{
    UAssetManager* Manager = UAssetManager::GetIfInitialized();
    if (!Manager)
    {
        UE_LOG(LogObolonWorld, Warning, TEXT("Asset Manager не готов, регионы не зарегистрированы"));
        return 0;
    }
    TArray<FPrimaryAssetId> Ids;
    Manager->GetPrimaryAssetIdList(UObolonRegionDataAsset::AssetType, Ids);
    int32 Added = 0, Other = 0;
    for (const FPrimaryAssetId& Id : Ids)
    {
        const FSoftObjectPath Path = Manager->GetPrimaryAssetPath(Id);
        UObolonRegionDataAsset* Region = Cast<UObolonRegionDataAsset>(Path.TryLoad());
        if (!Region)
        {
            UE_LOG(LogObolonWorld, Warning, TEXT("Регион %s не загрузился (%s)"), *Id.ToString(), *Path.ToString());
            continue;
        }
        if (!Region->AppliesTo(GetWorld())) { ++Other; continue; }
        Added += RegisterRegion(Region) ? 1 : 0;
    }
    UE_LOG(LogObolonWorld, Log, TEXT("Регионов зарегистрировано %d, для других карт %d, всего найдено %d"), Added, Other, Ids.Num());
    return Added;
}

bool UObolonWorldRegistrySubsystem::RegisterRegion(UObolonRegionDataAsset* Region)
{
    if (!Region)
    {
        UE_LOG(LogObolonWorld, Error, TEXT("RegisterRegion: пустой ассет"));
        return false;
    }
    if (Region->RegionId.IsNone())
    {
        UE_LOG(LogObolonWorld, Error, TEXT("%s: не задан RegionId"), *Region->GetPathName());
        return false;
    }
    if (const TObjectPtr<UObolonRegionDataAsset>* Old = Regions.Find(Region->RegionId))
    {
        UE_LOG(LogObolonWorld, Warning, TEXT("Регион %s уже зарегистрирован (%s), повтор отклонён (%s)"),
            *Region->RegionId.ToString(), *GetPathNameSafe(*Old), *Region->GetPathName());
        return false;
    }
    if (!Region->Bounds.IsSet())
        UE_LOG(LogObolonWorld, Warning, TEXT("Регион %s без границы: по месту он не найдётся"), *Region->RegionId.ToString());
    TSet<FName> Seen;
    for (const FObolonRegionPoint& Point : Region->GetAllPoints())
    {
        bool bAgain = false;
        Seen.Add(Point.Id, &bAgain);
        if (Point.Id.IsNone() || bAgain)
            UE_LOG(LogObolonWorld, Warning, TEXT("Регион %s: точка «%s» без ID или с повторным ID %s"),
                *Region->RegionId.ToString(), *Point.DisplayName.ToString(), *Point.Id.ToString());
    }
    Regions.Add(Region->RegionId, Region);
    // Ячейки есть только у города. На других картах без явного списка их нет.
    RegionCells.Add(Region->RegionId, Region->CellIds.Num() || !AObolonCity::Get(this) ? Region->CellIds : CellsInBounds(Region->Bounds));
    UE_LOG(LogObolonWorld, Log, TEXT("Регион %s «%s»: точек %d, ячеек %d"), *Region->RegionId.ToString(), *Region->DisplayName.ToString(),
        Region->GetAllPoints().Num(), RegionCells[Region->RegionId].Num());
    return true;
}

UObolonRegionDataAsset* UObolonWorldRegistrySubsystem::GetRegionById(FName RegionId) const
{
    const TObjectPtr<UObolonRegionDataAsset>* Found = Regions.Find(RegionId);
    return Found ? Found->Get() : nullptr;
}

bool UObolonWorldRegistrySubsystem::IsRegionRegistered(FName RegionId) const
{
    return Regions.Contains(RegionId);
}

UObolonRegionDataAsset* UObolonWorldRegistrySubsystem::GetRegionAtLocation(FVector WorldLocation) const
{
    const FVector2D P(WorldLocation);
    UObolonRegionDataAsset* Best = nullptr;
    double BestArea = TNumericLimits<double>::Max();
    for (const auto& Pair : Regions)
    {
        UObolonRegionDataAsset* Region = Pair.Value;
        if (!Region || !Region->Bounds.Contains(P)) continue;
        const double Area = Region->Bounds.GetBox().GetArea();
        if (Area < BestArea) { Best = Region; BestArea = Area; }
    }
    return Best;
}

TArray<FObolonRegionPoint> UObolonWorldRegistrySubsystem::GetRegionPointsOfInterest(FName RegionId) const
{
    const UObolonRegionDataAsset* Region = GetRegionById(RegionId);
    return Region ? Region->PointsOfInterest : TArray<FObolonRegionPoint>();
}

TArray<FIntPoint> UObolonWorldRegistrySubsystem::GetRegionCellIds(FName RegionId) const
{
    const TArray<FIntPoint>* Cells = RegionCells.Find(RegionId);
    return Cells ? *Cells : TArray<FIntPoint>();
}

TArray<FIntPoint> UObolonWorldRegistrySubsystem::CellsInBounds(const FObolonRegionBounds& Bounds)
{
    TArray<FIntPoint> Out;
    if (!Bounds.IsSet()) return Out;
    FVector2D Corner;
    double Side;
    int32 Count;
    AObolonCity::GetCells(Corner, Side, Count);
    for (int32 X = 0; X < Count; ++X) for (int32 Y = 0; Y < Count; ++Y)
    {
        const FVector2D Min = (Corner + FVector2D(X, Y) * Side) * 100;
        if (Bounds.Intersects(FBox2D(Min, Min + FVector2D(Side * 100))) && AObolonCity::HasCell(X, Y)) Out.Emplace(X, Y);
    }
    return Out;
}

FIntPoint UObolonWorldRegistrySubsystem::CellAt(const FVector& WorldLocation)
{
    FVector2D Corner;
    double Side;
    int32 Count;
    AObolonCity::GetCells(Corner, Side, Count);
    const int32 X = FMath::FloorToInt32((WorldLocation.X / 100 - Corner.X) / Side);
    const int32 Y = FMath::FloorToInt32((WorldLocation.Y / 100 - Corner.Y) / Side);
    return X >= 0 && Y >= 0 && X < Count && Y < Count ? FIntPoint(X, Y) : FIntPoint(-1, -1);
}

// ---------------------------------------------------------------- Объекты ячеек

bool UObolonWorldRegistrySubsystem::RegisterCellObject(const FObolonCellObject& Object)
{
    if (Object.ObjectId.IsNone() || Object.ActorClass.IsNull())
    {
        UE_LOG(LogObolonWorld, Error, TEXT("RegisterCellObject: нужны ObjectId и ActorClass (%s)"), *Object.ObjectId.ToString());
        return false;
    }
    if (Objects.Contains(Object.ObjectId))
    {
        UE_LOG(LogObolonWorld, Warning, TEXT("Объект %s уже зарегистрирован, повтор отклонён"), *Object.ObjectId.ToString());
        return false;
    }
    FObolonCellObject Record = Object;
    Record.Cell = CellAt(Object.Transform.GetLocation());
    if (Record.Cell.X < 0)
    {
        UE_LOG(LogObolonWorld, Error, TEXT("Объект %s вне сетки ячеек города: %s"), *Object.ObjectId.ToString(), *Object.Transform.GetLocation().ToString());
        return false;
    }
    Objects.Add(Record.ObjectId, Record);
    ByCell.FindOrAdd(Record.Cell).AddUnique(Record.ObjectId);
    if (!Record.InteriorId.IsNone()) ByInterior.FindOrAdd(Record.InteriorId).AddUnique(Record.ObjectId);
    if (const FString* Source = Record.Params.Find(TEXT("Power"))) ByPower.FindOrAdd(FName(**Source)).AddUnique(Record.ObjectId);
    ByCategory.FindOrAdd(Record.Category).AddUnique(Record.ObjectId);
    FObolonCellObjectState& State = States.FindOrAdd(Record.ObjectId);
    State.ObjectId = Record.ObjectId;
    if (State.bMoved) // сохранение загружено раньше, чем объект зарегистрирован
    {
        Rebind(Record.ObjectId, State.Transform);
        Record = Objects[Record.ObjectId];
    }
    if (CanStand(Record) && !State.bRemoved) Spawn(Record);
    return true;
}

bool UObolonWorldRegistrySubsystem::UnregisterCellObject(FName ObjectId)
{
    const FObolonCellObject* Record = Objects.Find(ObjectId);
    if (!Record) return false;
    Despawn(ObjectId, false);
    if (TArray<FName>* List = ByCell.Find(Record->Cell)) List->Remove(ObjectId);
    if (TArray<FName>* List = ByInterior.Find(Record->InteriorId)) List->Remove(ObjectId);
    if (const FString* Source = Record->Params.Find(TEXT("Power"))) if (TArray<FName>* List = ByPower.Find(FName(**Source))) List->Remove(ObjectId);
    if (TArray<FName>* List = ByCategory.Find(Record->Category)) List->Remove(ObjectId);
    Objects.Remove(ObjectId);
    Homes.Remove(ObjectId);
    States.Remove(ObjectId);
    return true;
}

AActor* UObolonWorldRegistrySubsystem::GetCellObjectActor(FName ObjectId) const
{
    const TWeakObjectPtr<AActor>* Actor = Live.Find(ObjectId);
    return Actor ? Actor->Get() : nullptr;
}

bool UObolonWorldRegistrySubsystem::GetObjectPlace(FName ObjectId, FTransform& Out) const
{
    const FObolonCellObject* Record = Objects.Find(ObjectId);
    const FObolonCellObjectState* State = States.Find(ObjectId);
    if (!Record || (State && State->bRemoved)) return false;
    const AActor* Actor = GetCellObjectActor(ObjectId);
    Out = Actor ? Actor->GetActorTransform() : Record->Transform;
    return true;
}

bool UObolonWorldRegistrySubsystem::GetCellObjectState(FName ObjectId, FObolonCellObjectState& State)
{
    if (!States.Contains(ObjectId)) return false;
    Collect(ObjectId);
    State = States[ObjectId];
    return true;
}

bool UObolonWorldRegistrySubsystem::NotifyCellLoaded(FIntPoint Cell, double Deadline)
{
    LoadedCells.Add(Cell);
    const TArray<FName>* List = ByCell.Find(Cell);
    if (!List) return true;
    if (UObolonPreload::IsOld(TEXT("spawn"))) Deadline = MAX_dbl;
    bool bAny = false;
    for (const FName Id : TArray<FName>(*List)) // Spawn может вызвать BeginPlay чужого кода
    {
        const FObolonCellObjectState* State = States.Find(Id);
        if (State && State->bRemoved) continue;
        if (GetCellObjectActor(Id)) continue; // уже стоит: второй не нужен
        const FObolonCellObject* Record = Objects.Find(Id);
        if (!Record || !CanStand(*Record)) continue;
        if (const TSet<FName>* Done = Tried.Find(Cell); Done && Done->Contains(Id)) continue; // не вышло поставить: второй раз за эту загрузку не пробует
        if (bAny && FPlatformTime::Seconds() >= Deadline) return false; // хотя бы один за раз, иначе ячейка не достроится никогда
        Tried.FindOrAdd(Cell).Add(Id);
        Spawn(*Record);
        bAny = true;
    }
    Tried.Remove(Cell);
    return true;
}

TArray<FName> UObolonWorldRegistrySubsystem::GetInteriorObjects(FName InteriorId) const
{
    const TArray<FName>* List = ByInterior.Find(InteriorId);
    return List ? *List : TArray<FName>();
}

void UObolonWorldRegistrySubsystem::SpawnObject(FName ObjectId)
{
    const FObolonCellObject* Record = Objects.Find(ObjectId);
    const FObolonCellObjectState* State = States.Find(ObjectId);
    if (Record && CanStand(*Record) && !GetCellObjectActor(ObjectId) && !(State && State->bRemoved)) Spawn(*Record);
}

void UObolonWorldRegistrySubsystem::CloseInterior(FName InteriorId)
{
    LoadedInteriors.Remove(InteriorId);
    for (const FName Id : GetInteriorObjects(InteriorId)) Despawn(Id, true);
}

void UObolonWorldRegistrySubsystem::SetCellObjectState(const FObolonCellObjectState& State)
{
    States.Add(State.ObjectId, State);
    AActor* Actor = GetCellObjectActor(State.ObjectId);
    if (State.bRemoved) Despawn(State.ObjectId, false);
    else if (IObolonCellActor* Owner = Cast<IObolonCellActor>(Actor)) Owner->LoadCellState(State);
}

void UObolonWorldRegistrySubsystem::GetAllStates(TArray<FObolonCellObjectState>& Out)
{
    TArray<FName> Ids;
    States.GetKeys(Ids);
    for (const FName Id : Ids) Collect(Id);
    States.GenerateValueArray(Out);
}

void UObolonWorldRegistrySubsystem::NotifyCellUnloaded(FIntPoint Cell)
{
    LoadedCells.Remove(Cell);
    Tried.Remove(Cell);
    if (const TArray<FName>* List = ByCell.Find(Cell))
        for (const FName Id : TArray<FName>(*List))
        {
            Collect(Id); // объект мог переехать: тогда он уже привязан к другой ячейке
            const FObolonCellObject* Record = Objects.Find(Id);
            if (Record && (Record->Cell == Cell || !CanStand(*Record))) Despawn(Id, true);
        }
}

void UObolonWorldRegistrySubsystem::Rebind(FName ObjectId, const FTransform& To)
{
    FObolonCellObject* Record = Objects.Find(ObjectId);
    const FIntPoint Cell = CellAt(To.GetLocation());
    if (!Record || Cell.X < 0) return;
    if (!Homes.Contains(ObjectId)) Homes.Add(ObjectId, Record->Transform);
    Record->Transform = To;
    if (Record->Cell == Cell) return;
    if (TArray<FName>* List = ByCell.Find(Record->Cell)) List->Remove(ObjectId);
    Record->Cell = Cell;
    ByCell.FindOrAdd(Cell).AddUnique(ObjectId);
}

void UObolonWorldRegistrySubsystem::Spawn(const FObolonCellObject& Object)
{
    UWorld* World = GetWorld();
    UClass* Class = Object.ActorClass.LoadSynchronous();
    if (!World || !Class)
    {
        UE_LOG(LogObolonWorld, Error, TEXT("Объект %s: класс %s не загрузился"), *Object.ObjectId.ToString(), *Object.ActorClass.ToString());
        return;
    }
    AActor* Actor = World->SpawnActorDeferred<AActor>(Class, Object.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Actor) return;
    Actor->Tags.AddUnique(Object.ObjectId);
    if (IObolonCellActor* Owner = Cast<IObolonCellActor>(Actor))
    {
        Owner->Setup(Object);
        Owner->LoadCellState(States.FindOrAdd(Object.ObjectId));
    }
    Actor->OnDestroyed.AddDynamic(this, &UObolonWorldRegistrySubsystem::OnObjectDestroyed);
    Live.Add(Object.ObjectId, Actor);
    Actor->FinishSpawning(Object.Transform);
}

void UObolonWorldRegistrySubsystem::Despawn(FName ObjectId, bool bKeepState)
{
    AActor* Actor = GetCellObjectActor(ObjectId);
    if (bKeepState) Collect(ObjectId);
    Live.Remove(ObjectId);
    if (!Actor) return;
    TGuardValue<bool> Guard(bDespawning, true);
    Actor->Destroy();
}

void UObolonWorldRegistrySubsystem::Collect(FName ObjectId)
{
    const IObolonCellActor* Owner = Cast<IObolonCellActor>(GetCellObjectActor(ObjectId));
    if (!Owner) return;
    FObolonCellObjectState& State = States.FindOrAdd(ObjectId);
    State.ObjectId = ObjectId;
    Owner->SaveCellState(State);
    if (State.bMoved) Rebind(ObjectId, State.Transform);
}

void UObolonWorldRegistrySubsystem::OnObjectDestroyed(AActor* Actor)
{
    if (bDespawning) return;
    for (auto It = Live.CreateIterator(); It; ++It)
    {
        if (It->Value.Get() != Actor) continue;
        // Уничтожен в игре (подобран, сломан): запоминаем и больше не создаём.
        Collect(It->Key);
        States.FindOrAdd(It->Key).bRemoved = true;
        It.RemoveCurrent();
        return;
    }
}

bool UObolonWorldRegistrySubsystem::SaveCellStates(TArray<uint8>& Bytes)
{
    UObolonWorldSave* Save = NewObject<UObolonWorldSave>(this);
    GetAllStates(Save->CellObjects);
    return UGameplayStatics::SaveGameToMemory(Save, Bytes);
}

bool UObolonWorldRegistrySubsystem::LoadCellStates(const TArray<uint8>& Bytes)
{
    const UObolonWorldSave* Save = Cast<UObolonWorldSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!Save)
    {
        UE_LOG(LogObolonWorld, Error, TEXT("LoadCellStates: это не сохранение мира Obolon"));
        return false;
    }
    SetAllStates(Save->CellObjects);
    return true;
}

void UObolonWorldRegistrySubsystem::SetAllStates(const TArray<FObolonCellObjectState>& In)
{
    // Объекты, которых в сохранении нет, возвращаются в начальное состояние.
    TMap<FName, FObolonCellObjectState> Loaded;
    for (const FObolonCellObjectState& State : In) Loaded.Add(State.ObjectId, State);
    for (const auto& Pair : Objects) if (!Loaded.Contains(Pair.Key)) Loaded.Add(Pair.Key).ObjectId = Pair.Key;
    // Кто изменился после сохранения, а в нём записан нетронутым: такого проще поставить заново, чем откатывать.
    for (const auto& Pair : Live) Collect(Pair.Key);
    TSet<FName> Fresh;
    for (const auto& Pair : Loaded) if (Pair.Value.Values.IsEmpty() && !Pair.Value.bRemoved) if (const FObolonCellObjectState* Was = States.Find(Pair.Key); Was && Was->Values.Num()) Fresh.Add(Pair.Key);
    for (const auto& Pair : Live) if (const auto* Owner = Cast<IObolonCellActor>(GetCellObjectActor(Pair.Key))) if (const FObolonCellObjectState* To = Loaded.Find(Pair.Key); To && Owner->NeedsRespawn(*To)) Fresh.Add(Pair.Key);
    States = MoveTemp(Loaded);

    for (const auto& Pair : Objects)
    {
        if (Fresh.Contains(Pair.Key)) Despawn(Pair.Key, false);
        const FObolonCellObjectState& State = States[Pair.Key];
        AActor* Actor = GetCellObjectActor(Pair.Key);
        // Переезжавший объект — на сохранённое место или домой; если там ячейка не загружена, появится вместе с ней.
        if (State.bMoved || Homes.Contains(Pair.Key))
        {
            const FTransform To = State.bMoved ? State.Transform : Homes[Pair.Key];
            Rebind(Pair.Key, To);
            if (Actor && !CanStand(Pair.Value)) { Despawn(Pair.Key, false); continue; }
            if (Actor) Actor->SetActorTransform(To, false, nullptr, ETeleportType::TeleportPhysics);
        }
        if (State.bRemoved) { Despawn(Pair.Key, false); continue; }
        if (!Actor) { if (CanStand(Pair.Value)) Spawn(Pair.Value); continue; }
        if (IObolonCellActor* Owner = Cast<IObolonCellActor>(Actor)) Owner->LoadCellState(State);
    }
}
