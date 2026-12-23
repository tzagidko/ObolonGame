#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "ObolonInteriorTypes.h"
#include "ObolonWorldTypes.h"
#include "ObolonExplore.generated.h"

class AObolonCharacter;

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
    /** Сколько поместилось. */
    UFUNCTION(BlueprintCallable, Category="Obolon") int32 Add(FName ItemID, int32 Count = 1);
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Remove(FName ItemID, int32 Count = 1);
    UFUNCTION(BlueprintPure, Category="Obolon") int32 Has(FName ItemID) const { return Items.FindRef(ItemID); }
    const TMap<FName, int32>& GetItems() const { return Items; }
    void SetItems(const TMap<FName, int32>& In) { Items = In; OnChanged.Broadcast(); }
private:
    TMap<FName, int32> Items;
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
    /** Транспорт, на котором игрок ехал. Пусто — пешком; в старых сохранениях поля нет, это то же самое. */
    UPROPERTY(SaveGame) FName RidingMount;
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
    /** F7. Восстанавливает мир, ждёт помещение и ставит игрока на место. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool LoadGame();

    virtual void PlayerTick(float Dt) override;
    bool ShowsInventory() const { return bInventory; }
    struct FToast { FText Head, Text; double Until = 0; };
    const TArray<FToast>& GetToasts() const { return Toasts; }
    const FToast& GetLine() const { return Line; }

private:
    UFUNCTION() void ShowDiscovery(FName Id, EObolonDiscoveryType Type, FText Title);
    TArray<FToast> Toasts;
    FToast Line;
    bool bInventory = false;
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
}
