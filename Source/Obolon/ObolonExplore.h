#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "ObolonEquipment.h"
#include "ObolonInteract.h"
#include "ObolonInventory.h"
#include "ObolonSky.h"
#include "ObolonGuide.h"
#include "ObolonStatusEffects.h"
#include "ObolonWeaponInstance.h"
#include "ObolonInteriorTypes.h"
#include "ObolonWorldTypes.h"
#include "ObolonVan.h"
#include "ObolonExplore.generated.h"

class AObolonCharacter;
class UObolonPanelWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FObolonDiscovered, FName, DiscoveryID, EObolonDiscoveryType, Type, FText, Title);

/** Что игрок уже нашёл. Каждое место засчитывается один раз, в том числе после загрузки сохранения. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonDiscoveryComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonDiscovered OnDiscovered;
    /** true, если место новое. Пустой Title — без надписи на экране. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Discover(FName Id, EObolonDiscoveryType Type, const FText& Title);
    UFUNCTION(BlueprintPure, Category="Obolon") bool Knows(FName Id) const { return Known.Contains(Id); }
    UFUNCTION(BlueprintPure, Category="Obolon") int32 Count(EObolonDiscoveryType Type) const;
    int32 Num() const { return Known.Num(); }
    void Save(TArray<FObolonDiscoverySaveState>& Out) const;
    void Load(const TArray<FObolonDiscoverySaveState>& In);
private:
    TMap<FName, FObolonDiscoverySaveState> Known;
};

/** Выброшенное: оружие или броня на земле. */
USTRUCT()
struct FObolonDropSave
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FTransform At;
    UPROPERTY(SaveGame) FObolonPacked What;
    /** Что лежит внутри брошенного рюкзака, куртки или разгрузки. */
    UPROPERTY(SaveGame) TArray<FObolonPacked> Inside;
    /** Записи до этапа 7. */
    UPROPERTY(SaveGame) FObolonWeaponInstance Weapon;
    UPROPERTY(SaveGame) FName GearID;
    UPROPERTY(SaveGame) float GearShare = 1;
};

/** Сохранение игры. Только постоянные ID: ни одной ссылки на актор. Версия растёт при смене состава. */
UCLASS()
class OBOLON_API UObolonSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 Version = 1;
    /** Двери, контейнеры, предметы, выключатели: FObolonDoorSaveState и другие лежат внутри Values (см. ObolonInteract.h). */
    UPROPERTY(SaveGame) TArray<FObolonCellObjectState> Objects;
    UPROPERTY(SaveGame) TArray<FObolonInteriorSaveState> Interiors;
    UPROPERTY(SaveGame) TArray<FObolonDiscoverySaveState> Discoveries;
    UPROPERTY(SaveGame) TMap<FName, int32> Items;
    /** Ступни игрока, куда он смотрит, и последний безопасный выход. */
    UPROPERTY(SaveGame) FVector Feet = FVector::ZeroVector;
    UPROPERTY(SaveGame) FRotator View = FRotator::ZeroRotator;
    UPROPERTY(SaveGame) FVector ExitFeet = FVector::ZeroVector;
    UPROPERTY(SaveGame) float ExitYaw = 0;
    UPROPERTY(SaveGame) float Health = 100;
    /** Машина и время суток. Ноль в CarYaw вместе с нулевой точкой — в старом сохранении их нет. */
    UPROPERTY(SaveGame) FVector2D CarAt = FVector2D::ZeroVector;
    /** Высота машины: под путепроводом две дороги. В старых сохранениях поля нет — берётся верхняя. */
    UPROPERTY(SaveGame) double CarLevel = 1e9;
    UPROPERTY(SaveGame) float CarYaw = 0;
    UPROPERTY(SaveGame) FObolonVanState Van;
    UPROPERTY(SaveGame) float Hours = -1;
    /** Шло ли время: 1 или 0. В старых сохранениях поля нет (-1) — часы остаются как есть. */
    UPROPERTY(SaveGame) int32 Clock = -1;
    /** Погода, облака, фаза луны и зерно неба. В старых сохранениях поля нет (зерно ноль) — небо остаётся как есть. */
    UPROPERTY(SaveGame) FObolonSkyState Sky;
    /** Цель на карте, узнанные места и фильтры. */
    UPROPERTY(SaveGame) FObolonGuideState Guide;
    /** Транспорт, на котором игрок ехал. Пусто — пешком; в старых сохранениях поля нет, это то же самое. */
    UPROPERTY(SaveGame) FName RidingMount;
    /** Для какого рельефа записаны высоты. В сохранениях до этапа 4 поля нет — ноль. */
    UPROPERTY(SaveGame) int32 Relief = 0;

    // ---- Этап 5. Каждый экземпляр оружия и брони лежит в файле ровно один раз: у игрока, на стойке (Objects) или на земле.
    /** false — запись старше этапа 5: оружия в ней нет. */
    UPROPERTY(SaveGame) bool bArms = false;
    UPROPERTY(SaveGame) TArray<FObolonSlot> Weapons;
    UPROPERTY(SaveGame) TMap<FName, int32> Rounds;
    /** Снятая и надетая экипировка. */
    UPROPERTY(SaveGame) TArray<FObolonGearItem> Gear;
    UPROPERTY(SaveGame) TArray<FObolonGearItem> Worn;
    UPROPERTY(SaveGame) FGuid InHand;
    UPROPERTY(SaveGame) float Stamina = 100;
    UPROPERTY(SaveGame) TArray<FObolonStatusEffect> Effects;
    UPROPERTY(SaveGame) TArray<FObolonDropSave> Dropped;

    // ---- Этап 7. Вещи и патроны лежат по ячейкам; Items и Rounds выше остались ради старых записей.
    /** false — запись старше этапа 7: она раскладывается заново, лишнее уходит в домашний шкаф. */
    UPROPERTY(SaveGame) bool bCells = false;
    UPROPERTY(SaveGame) TArray<FObolonStack> Stacks;

    /** Сигарета, с которой игрок сохранился, и сколько её сгорело. Меньше нуля — ещё не зажжена: вернётся в пачку. */
    UPROPERTY(SaveGame) FName Cigarette;
    UPROPERTY(SaveGame) float CigaretteBurnt = 0;

    /** Контрольная точка, если это она. */
    UPROPERTY(SaveGame) FName Checkpoint;
    UPROPERTY(SaveGame) FString CheckpointName;
};

/**
 * Перенос сохранения на новый рельеф. Насколько поднялась или опустилась земля, говорит Runtime/ReliefShift_<номер>.bin
 * (Tools/Terrain/relief_shift.py). Дом стоит на своей площадке и сдвинулся вместе с ней, поэтому поправка одна и та же
 * на улице, в квартире, на крыше и в переходе: никого не выносит из помещения на землю.
 */
struct OBOLON_API FObolonRelief
{
    static constexpr int32 Now = 1;
    /** Сантиметры, на которые точка сместилась с рельефа From до нынешнего. */
    static double Shift(int32 From, const FVector& At);
    /** Правит высоты игрока, выхода, машины, транспорта и сдвинутых предметов. Возвращает, сколько их. */
    static int32 Migrate(UObolonSave& Save);
};

/** Игрок города: инвентарь, обнаружения, сообщения и сохранение. Живёт дольше персонажа: смерть их не стирает. */
UCLASS()
class OBOLON_API AObolonPlayer : public APlayerController, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonPlayer();
    static AObolonPlayer* Get(const UObject* Context);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonDiscoveryComponent> Discovery;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonInventory> Inventory;
    /** Карта: места, замеченные люди, цель и путь. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonGuide> Guide;

    /** Строка внизу экрана на несколько секунд. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Say(const FText& Text);
    /** F6. Во время смерти и переноса не сохраняет. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool SaveGame();
    /** F7. Восстанавливает мир, ждёт помещение и ставит игрока на место. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool LoadGame();
    /** То же в любую ячейку: контрольная точка — такое же полное сохранение. bQuiet — файл пишется в фоне. */
    bool SaveTo(const FString& Slot, FName Checkpoint = NAME_None, const FText& Name = FText(), bool bQuiet = false);
    bool LoadFrom(const FString& Slot);
    static FString GetSlot();
    /** Снятая вещь: в сумку, а если она полная или места нет — на землю перед героем, со всем содержимым. */
    void Stow(const FObolonGearItem& Gear);
    /** То, что не поместилось: ложится на землю. */
    void Spill(FName ItemID, int32 Count);
    /** Новый персонаж вместо погибшего, со всем, что на нём было. */
    void Revive();

    /** Окно хранилища, прилавка, отдыха… Source — актор с IObolonPanelSource. Персонаж стоит, пока оно открыто. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void OpenPanel(AActor* Source);
    UFUNCTION(BlueprintCallable, Category="Obolon") void ClosePanel();
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsPanelOpen() const { return bPanel; }
    /** Содержимое изменилось не через выбор строки. */
    void RefreshPanel();
    AActor* GetPanelSource() const { return PanelSource.Get(); }
    const UObolonPanelWidget* GetPanel() const { return Panel; }
    /** Последним нажимали кнопку геймпада: подсказки показывают его кнопки. */
    UFUNCTION(BlueprintPure, Category="Obolon") bool UsesGamepad() const { return bGamepad; }
    virtual bool InputKey(const FInputKeyParams& Params) override;

    virtual void PlayerTick(float Dt) override;
    /** Окно «Сумка и снаряжение» (ObolonBag.cpp). */
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void Shift(int32 Column, FName Row, AActor* User) override;
    /** В седле и за рулём вместо окна — список вещей. */
    bool ShowsInventory() const { return bInventory; }
    void ToggleInventory();
    struct FToast { FText Head, Text; double Until = 0; };
    const TArray<FToast>& GetToasts() const { return Toasts; }
    const FToast& GetLine() const { return Line; }

private:
    UFUNCTION() void ShowDiscovery(FName Id, EObolonDiscoveryType Type, FText Title);
    TArray<FToast> Toasts;
    void RunPanel();
    void LoadArms(const UObolonSave& Save, AObolonCharacter& Who);
    void PickRow(bool bAll);
    UPROPERTY(Transient) TObjectPtr<UObolonPanelWidget> Panel;
    TWeakObjectPtr<AActor> PanelSource;
    TWeakObjectPtr<APawn> PanelPawn;
    uint64 PanelFrame = 0;
    FToast Line;
    bool bInventory = false, bPanel = false, bGamepad = false;
    /** После загрузки: вернуть игрока в седло, когда построятся ячейка и транспорт. */
    void ReturnToSaddle();
    FName Saddle;
    double SaddleUntil = 0;
};

namespace ObolonText
{
    OBOLON_API FText Prompt(EObolonPrompt P);
    OBOLON_API FText Discovery(EObolonDiscoveryType T);
    OBOLON_API FText Item(FName Id, int32 Count = 1);
    /** Звук подбора этого предмета. */
    OBOLON_API FString ItemSound(FName Id);
}
