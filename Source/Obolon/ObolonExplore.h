#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "ObolonInteriorTypes.h"
#include "ObolonWeapon.h"
#include "ObolonWorldTypes.h"
#include "ObolonExplore.generated.h"

class AObolonCharacter;
class UTexture2D;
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

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObolonInventoryChanged);

/** Минимальный инвентарь: предмет и количество, ограничены число видов и размер стопки. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonInventory : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=1)) int32 Slots = 24;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonInventoryChanged OnChanged;
    /** Сколько ещё поместится. */
    UFUNCTION(BlueprintPure, Category="Obolon") int32 Room(FName ItemID) const;
    /** Сколько поместилось. */
    UFUNCTION(BlueprintCallable, Category="Obolon") int32 Add(FName ItemID, int32 Count = 1);
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Remove(FName ItemID, int32 Count = 1);
    UFUNCTION(BlueprintPure, Category="Obolon") int32 Has(FName ItemID) const { return Items.FindRef(ItemID); }
    const TMap<FName, int32>& GetItems() const { return Items; }
    void SetItems(const TMap<FName, int32>& In) { Items = In; OnChanged.Broadcast(); }
private:
    TMap<FName, int32> Items;
};

/** Экземпляр оружия в файле: путь к настройкам вместо указателя. */
USTRUCT()
struct FObolonGunSave
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FSoftObjectPath Weapon;
    UPROPERTY(SaveGame) FGuid Id;
    UPROPERTY(SaveGame) int32 Ammo = 0;
    UPROPERTY(SaveGame) int32 Reserve = 0;
    UPROPERTY(SaveGame) float Condition = 1;
    UPROPERTY(SaveGame) TMap<EObolonModSlot, FName> Mods;
    UPROPERTY(SaveGame) FObolonTweak Tweak;
    /** Только у брошенного на землю. */
    UPROPERTY(SaveGame) FTransform At;

    static FObolonGunSave From(const FObolonSlot& S);
    /** false — такого оружия в игре больше нет. */
    bool To(FObolonSlot& Out) const;
};

/** Где игрок проснулся после отдыха: здесь он встанет после смерти. */
USTRUCT()
struct FObolonCheckpoint
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) bool bSet = false;
    UPROPERTY(SaveGame) FName Map;
    UPROPERTY(SaveGame) FVector Feet = FVector::ZeroVector;
    UPROPERTY(SaveGame) FRotator View = FRotator::ZeroRotator;
};

/** Сохранение игры. Только постоянные ID: ни одной ссылки на актор. Версия растёт при смене состава. */
UCLASS()
class OBOLON_API UObolonSave : public USaveGame
{
    GENERATED_BODY()
public:
    /** 1 — до этапа 5: без оружия, брони, чекпоинта и ран. Такие файлы читаются, недостающее берётся стандартным. */
    static constexpr int32 Latest = 2;
    UPROPERTY(SaveGame) int32 Version = 1;
    UPROPERTY(SaveGame) TArray<FObolonGunSave> Guns;
    UPROPERTY(SaveGame) TArray<FObolonGunSave> Dropped;
    UPROPERTY(SaveGame) FGuid Held;
    UPROPERTY(SaveGame) bool bBare = false;
    UPROPERTY(SaveGame) TArray<FName> Worn;
    UPROPERTY(SaveGame) FObolonCheckpoint Checkpoint;
    UPROPERTY(SaveGame) FObolonBleed Bleed;
    UPROPERTY(SaveGame) int32 BleedTicks = 0;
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
    UPROPERTY(SaveGame) float Hours = -1;
    /** Транспорт, на котором игрок ехал. Пусто — пешком; в старых сохранениях поля нет, это то же самое. */
    UPROPERTY(SaveGame) FName RidingMount;
    /** Для какого рельефа записаны высоты. В сохранениях до этапа 4 поля нет — ноль. */
    UPROPERTY(SaveGame) int32 Relief = 0;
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
class OBOLON_API AObolonPlayer : public APlayerController
{
    GENERATED_BODY()
public:
    AObolonPlayer();
    static AObolonPlayer* Get(const UObject* Context);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonDiscoveryComponent> Discovery;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonInventory> Inventory;

    /** Строка внизу экрана на несколько секунд. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Say(const FText& Text);
    /** F6. Во время смерти и переноса не сохраняет. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool SaveGame();
    /** Место отдыха стало точкой возрождения. */
    void SetCheckpoint(const AObolonCharacter& Who);
    void ClearCheckpoint() { Checkpoint = FObolonCheckpoint(); }
    /** nullptr — точки нет или она на другой карте. */
    const FObolonCheckpoint* GetCheckpoint() const;
    /** Оружие, броня, чекпоинт и рана: в файл и обратно. Город для этого не нужен. */
    void StoreGear(UObolonSave& Save) const;
    void RestoreGear(const UObolonSave& Save);
    void HideInventory() { bInventory = false; }
    /** F7. Восстанавливает мир, ждёт помещение и ставит игрока на место. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool LoadGame();

    /** Окно хранилища, прилавка, отдыха… Source — актор с IObolonPanelSource. Персонаж стоит, пока оно открыто. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void OpenPanel(AActor* Source);
    UFUNCTION(BlueprintCallable, Category="Obolon") void ClosePanel();
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsPanelOpen() const { return bPanel; }
    AActor* GetPanelSource() const { return PanelSource.Get(); }
    const UObolonPanelWidget* GetPanel() const { return Panel; }
    /** Последним нажимали кнопку геймпада: подсказки показывают его кнопки. */
    UFUNCTION(BlueprintPure, Category="Obolon") bool UsesGamepad() const { return bGamepad; }
    virtual bool InputKey(const FInputKeyParams& Params) override;

    virtual void PlayerTick(float Dt) override;
    bool ShowsInventory() const { return bInventory; }
    struct FToast { FText Head, Text; double Until = 0; };
    const TArray<FToast>& GetToasts() const { return Toasts; }
    const FToast& GetLine() const { return Line; }

private:
    UFUNCTION() void ShowDiscovery(FName Id, EObolonDiscoveryType Type, FText Title);
    TArray<FToast> Toasts;
    void RunPanel();
    void PickRow(bool bAll);
    UPROPERTY(Transient) TObjectPtr<UObolonPanelWidget> Panel;
    TWeakObjectPtr<AActor> PanelSource;
    TWeakObjectPtr<APawn> PanelPawn;
    uint64 PanelFrame = 0;
    FToast Line;
    UPROPERTY(Transient) FObolonCheckpoint Checkpoint;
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
    OBOLON_API UTexture2D* Picture(FName Id);
}
