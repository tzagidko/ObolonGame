#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tasks/Task.h"
#include "ObolonInteriorTypes.h"
#include "ObolonInterior.generated.h"

class AObolonCharacter;
class AObolonInteriorEntrance;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class ULightComponent;
class USoundBase;
struct FStreamableHandle;

/**
 * Помещения города. Стоят на своих настоящих местах внутри зданий, поэтому вход непрерывный, без экрана загрузки.
 *   Content/Obolon/Interiors/Data/Runtime/Buildings.json  здания и их доступность
 *   Content/Obolon/Interiors/Data/Runtime/Interiors.json  помещения: объём, вид, обнаружения
 *   Content/Obolon/Interiors/Data/Runtime/Objects.json    двери, контейнеры, предметы, выключатели, входы
 *   Content/Obolon/Interiors/Data/Runtime/<ID>.bin        стены, мебель, свет, декали, звуки
 * Пишет Tools/Interiors/bake.py. Описание: Docs/Interiors/InteriorStreaming.md.
 */
namespace ObolonInt
{
    enum EFlags : uint16 { Detail = 1, NoCollision = 2, NoShadow = 4 }; // биты 8–11 — поверхность под ногами
    /** Custom: масштаб UV (2), цвет (3), слой текстуры + 1. Ноль — «как в модели», см. M_Int. */
    struct FItem { uint16 Mesh = 0, Flags = 0; FVector3f P, R, S; float Custom[6]; };
    struct FLight { FVector3f P; FLinearColor Color; float Power = 0, Radius = 0, Yaw = 0, Pitch = 0, Cone = 0; uint32 Flags = 0; }; // 1 тень, 2 мерцание, биты 8–15 группа питания
    struct FDecal { FVector3f P, R, S; uint32 Tile = 0; float Bright = .5f, Alpha = 1; };
    struct FSound { FVector3f P; float Radius = 0, Volume = 1; uint32 Name = 0; };
    struct FData
    {
        TArray<FString> Names; // модели и звуки
        TArray<FString> Power; // ID выключателей групп света
        TArray<FItem> Items;
        TArray<FLight> Lights;
        TArray<FDecal> Decals;
        TArray<FSound> Sounds;
    };
    OBOLON_API TSharedPtr<FData> Load(const FString& File);
    OBOLON_API FString DataPath(const FString& Name);
    /** false с ключом -ObolonNoInt: прежний город без зданий и помещений этапа 2. */
    OBOLON_API bool IsOn();
    /** Поверхности для шагов: номера SurfaceType из DefaultEngine.ini. */
    OBOLON_API UPhysicalMaterial* Surface(int32 Code);
}

/** Собранное помещение: один актор на помещение, предметы — экземпляры. Создаёт и убирает его подсистема. */
UCLASS(NotPlaceable, Transient)
class OBOLON_API AObolonInterior : public AActor
{
    GENERATED_BODY()
public:
    AObolonInterior();
    virtual void Tick(float Dt) override;

    void Plan(TSharedPtr<ObolonInt::FData> InData, FName InInterior);
    /** Мелочь, свет, декали и звуки. */
    void ShowDetail(bool bOn);
    bool HasDetail() const { return bDetail; }
    /** Выполняет очередь до Deadline, но не меньше одного дела. true, если она пуста. */
    bool Work(double Deadline);
    bool IsBusy() const { return Next < Jobs.Num(); }
    void Strip();
    void AddJob(TUniqueFunction<void()> Job) { Jobs.Add(MoveTemp(Job)); }
    void SetPower(const FString& Switch, bool bOn);
    TArray<FString> GetPowerGroups() const { return Data ? Data->Power : TArray<FString>(); }
    /** Все коллизии созданы. */
    bool HasCollision() const;
    int32 CountInstances() const;
    FName GetInterior() const { return Interior; }

private:
    void Queue(bool bDetailPart);
    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Shell;
    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Small;
    UPROPERTY(Transient) TArray<TObjectPtr<ULightComponent>> Lamps;
    struct FLamp { float Power = 0; int32 Group = 0; bool bFlicker = false; };
    TArray<FLamp> LampInfo;
    TSet<FString> Dark; // выключенные группы
    TSharedPtr<ObolonInt::FData> Data;
    TArray<TUniqueFunction<void()>> Jobs;
    int32 Next = 0;
    bool bDetail = false;
    FName Interior;
};

/** Регистрация, поиск, загрузка и выгрузка помещений; вход, выход и безопасное место для игрока. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonInteriorSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static UObolonInteriorSubsystem* Get(const UObject* Context);

    // Настройки: Config/DefaultGame.ini, [/Script/Obolon.ObolonInteriorSubsystem]. Метры и секунды.
    UPROPERTY(Config) float PreloadSmall = 35;
    UPROPERTY(Config) float PreloadLarge = 60;
    /** Помещение остаётся загруженным, пока игрок не дальше порога загрузки плюс этот запас. */
    UPROPERTY(Config) float KeepExtra = 25;
    UPROPERTY(Config) float UnloadDelay = 15;
    UPROPERTY(Config) float DetailDistance = 26;
    /** Доля кадра на сборку и потолок в миллисекундах. Когда игрок ждёт у двери — RushMs. */
    UPROPERTY(Config) float BuildMs = 1.2f;
    UPROPERTY(Config) float RushMs = 5;
    UPROPERTY(Config) float LoadTimeout = 12;

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual void Tick(float Dt) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UObolonInteriorSubsystem, STATGROUP_Tickables); }

    UFUNCTION(BlueprintPure, Category="Obolon|Interior") EObolonInteriorState GetState(FName InteriorID) const;
    UFUNCTION(BlueprintPure, Category="Obolon|Interior") bool IsReady(FName InteriorID) const;
    /** Загрузить без очереди (E у двери, восстановление сохранения). false — такого помещения нет. Повторный вызов ничего не дублирует. */
    UFUNCTION(BlueprintCallable, Category="Obolon|Interior") bool Request(FName InteriorID);
    /** Помещение, внутри которого точка; None — снаружи. */
    UFUNCTION(BlueprintPure, Category="Obolon|Interior") FName InteriorAt(FVector Location) const;
    UFUNCTION(BlueprintPure, Category="Obolon|Interior") FName GetOccupied() const { return Occupied; }
    /** Ничего не читается и не собирается. */
    bool IsQuiet() const;
    const FObolonInteriorDefinition* Find(FName InteriorID) const;
    const FObolonBuildingDefinition* FindBuilding(FName BuildingID) const;
    const TArray<FObolonBuildingDefinition>& GetBuildings() const { return Buildings; }
    const TArray<FObolonInteriorDefinition>& GetInteriors() const { return Interiors; }
    AObolonInterior* GetActor(FName InteriorID) const;

    // Входы.
    void AddEntrance(AObolonInteriorEntrance* Entrance);
    void RemoveEntrance(AObolonInteriorEntrance* Entrance);
    AObolonInteriorEntrance* FindEntrance(FName EntranceID) const;
    /** Последний вход, через который игрок вышел или вошёл: куда вернуть, если что-то пошло не так. */
    const FTransform& GetLastExit() const { return LastExit; }
    void SetLastExit(const FTransform& At) { LastExit = At; }
    void RecordVisit(FName InteriorID) { ++Visits.FindOrAdd(InteriorID); }
    const TMap<FName, int32>& GetVisits() const { return Visits; }
    void SetVisits(const TMap<FName, int32>& In) { Visits = In; }

    /** Свободное место для капсулы у точки (ступни): есть пол, потолок, капсула ни с чем не пересекается. Out — центр капсулы. */
    bool FindStand(const FVector& Feet, const AObolonCharacter* Who, FVector& Out) const;
    /** Всё нужное вокруг точки готово: ячейка построена, помещение (если точка внутри) собрано. */
    bool IsPlaceReady(const FVector& Feet) const;

    // Питание: генератор -> щит -> выключатель -> лампы, ворота, вентиляторы. Связь — параметр Power, состояние хранит реестр.
    /** Источник переключился: лампы его группы и всё, что питается через него, по цепочке. */
    void NotifyPower(FName SwitchId);
    bool HasPower(FName SwitchId) const;
    /** После загрузки сохранения: лампы всех собранных помещений — по сохранённым рубильникам. */
    void RefreshPower();

    /** Ячейки, которые город не должен убирать: активное помещение и его выходы. */
    const TSet<FIntPoint>& GetHeldCells() const { return Held; }
    /** Для проверок: сколько помещений в каждом состоянии, экземпляров, время сборки. */
    FString Describe() const;
    int32 GetLoads() const { return Loads; }

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    struct FEntry
    {
        EObolonInteriorState State = EObolonInteriorState::Unloaded;
        UE::Tasks::TTask<TSharedPtr<ObolonInt::FData>> Task;
        TSharedPtr<ObolonInt::FData> Data;
        TSharedPtr<FStreamableHandle> Assets;
        TWeakObjectPtr<AObolonInterior> Actor;
        TWeakObjectPtr<AActor> Cover;
        double Since = 0, LeftAt = 0, WantedUntil = 0;
        double Distance = MAX_dbl;
        int32 Tries = 0;
    };
    void ReadDefinitions();
    void Survey(const FVector& Eye);
    void Step(int32 Index, double Deadline);
    void Enter(int32 Index);
    void Drop(int32 Index);
    void ShowCover(int32 Index, bool bOn);
    void Listen(const FVector& Eye, float Dt);
    bool IsLarge(const FObolonInteriorDefinition& D) const { return D.Kind == EObolonInteriorKind::Streamed; }
    float PreloadOf(const FObolonInteriorDefinition& D) const { return D.PreloadDistance > 0 ? D.PreloadDistance : IsLarge(D) ? PreloadLarge : PreloadSmall; }

    TArray<FObolonBuildingDefinition> Buildings;
    TArray<FObolonInteriorDefinition> Interiors;
    TMap<FName, int32> ById, BuildingById;
    TArray<FEntry> Entries;
    TMap<FName, TWeakObjectPtr<AObolonInteriorEntrance>> Entrances;
    TMap<FName, int32> Visits;
    TSet<FIntPoint> Held;
    FTransform LastExit;
    FName Occupied, Acoustics;
    float SurveyLeft = 0;
    int32 Loads = 0;
    UPROPERTY(Transient) TArray<TObjectPtr<AObolonInterior>> Actors;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;
};
