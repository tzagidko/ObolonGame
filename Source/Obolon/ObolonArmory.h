#pragma once
#include "CoreMinimal.h"
#include "ObolonEquipment.h"
#include "ObolonInteract.h"
#include "ObolonWeaponInstance.h"
#include "ObolonArmory.generated.h"

class UObolonWeaponDisplayComponent;

/** Как оружие лежит на своём месте. */
UENUM(BlueprintType)
enum class EObolonRackAlign : uint8
{
    /** Висит: середина модели в точке. */
    Hang,
    /** Стоит вертикально: приклад в точке, ствол вверх. */
    Stand,
    /** Лежит на боку: нижняя сторона в точке. */
    Lay,
    /** Экипировка на манекене. */
    Body
};

UENUM(BlueprintType)
enum class EObolonRackSlotState : uint8 { Free, Occupied, Choosing };

/** Место хранения. */
USTRUCT(BlueprintType)
struct FObolonWeaponRackSlot
{
    GENERATED_BODY()
    /** Постоянный ID: MKT.Armory.Panel1.03. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FName SlotID;
    /** Точка и поворот относительно стойки: X — вдоль ствола, Z — верх оружия. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FTransform At;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonRackAlign Align = EObolonRackAlign::Hang;
    /** Какое оружие сюда помещается. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") TArray<EObolonWeaponCategory> Allowed;
    /** Предельная длина, см. 0 — любая. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Length = 0;
    /** Место для экипировки: только такая. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bGear = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonGearSlot GearSlot = EObolonGearSlot::Torso;

    /** Что лежит: сам экземпляр целиком. Пока он здесь, в инвентаре его нет. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FObolonWeaponInstance Weapon;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FObolonGearItem Gear;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonRackSlotState State = EObolonRackSlotState::Free;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonWeaponDisplayComponent> Display;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> GearParts;

    bool IsOccupied() const { return Weapon.IsValid() || Gear.IsValid(); }
    FGuid GetInstance() const { return Weapon.IsValid() ? Weapon.InstanceID : Gear.InstanceID; }
};

USTRUCT()
struct FObolonRackSlotSave
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName SlotID;
    UPROPERTY(SaveGame) FObolonWeaponInstance Weapon;
    UPROPERTY(SaveGame) FObolonGearItem Gear;
};

USTRUCT()
struct OBOLON_API FObolonRackSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName RackID;
    /** Только занятые места. */
    UPROPERTY(SaveGame) TArray<FObolonRackSlotSave> Slots;
};

/**
 * Стойка, шкаф, панель, витрина, стол или манекен: физическое хранение. На каждом месте видна модель именно того экземпляра, который туда положили.
 * Место выбирает взгляд: свободное — «Положить оружие» и список, занятое — «Забрать» и вторым действием «Заменить».
 * Один класс на все виды: вид задают модель и список мест. Params:
 *   Mesh, Name; Slots — «x y z pitch yaw roll|Hang|ASRPM|длина» через «;», для экипировки «0 0 0 0 0 0|Body|g:Torso»;
 *   Items — что лежит с самого начала: «номер=AK47:72:30:Collimator+PaintSand» через «;»; Mark — размер рамки пустого места «x y z».
 * Tick нет, у моделей нет физики и столкновений. Описание: Docs/Weapons/WeaponStorage.md.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonWeaponRack : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonWeaponRack();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void InteractAlternate(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    virtual FVector GetInteractionPoint(const FVector& Hit) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override;

    const TArray<FObolonWeaponRackSlot>& GetSlots() const { return Slots; }
    /** Место под взглядом. */
    int32 FindSlot(const AActor* User) const;
    int32 CountOccupied() const;
    /** Помещается ли. Why — почему нет. */
    bool Fits(int32 Index, const FObolonWeaponInstance& Item, FText* Why = nullptr) const;
    /** Кладёт экземпляр из инвентаря игрока. Занятое место — обмен. false — ничего не изменилось. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Put(int32 Index, FGuid Instance, AActor* User);
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Take(int32 Index, AActor* User);

protected:
    virtual void BeginPlay() override;

private:
    void ShowSlot(int32 Index);
    void ShowAll() { for (int32 I = 0; I < Slots.Num(); ++I) ShowSlot(I); }
    FVector PointOf(int32 Index) const;
    bool HasAnything(const AActor* User, int32 Index) const;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    /** Рамка на свободном месте: видна только под прицелом. */
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mark;
    UPROPERTY(Transient) TArray<FObolonWeaponRackSlot> Slots;
    FName RackID;
    FText Title;
    FVector MarkSize = FVector(80, 1.5, 14);
    int32 Active = INDEX_NONE;
    mutable int32 Looked = INDEX_NONE;
    bool bTouched = false;
};

/**
 * Верстак: выбранное оружие лежит на нём настоящей моделью, справа — что с ним можно сделать: починить, поставить или снять модификацию.
 * Модификации — предметы инвентаря с тем же ID, что у UObolonWeaponAttachment. Params: Mesh, Name, At (куда ложится оружие), Repair (сколько процентов даёт один металл).
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonWorkbench : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonWorkbench();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override;
    /** Что лежит на верстаке. */
    FGuid GetChosen() const { return Chosen; }
    const UObolonWeaponDisplayComponent* GetDisplay() const { return Display; }

private:
    void Choose(const FGuid& Id);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(Transient) TObjectPtr<UObolonWeaponDisplayComponent> Display;
    TWeakObjectPtr<AObolonCharacter> Worker;
    FName BenchID;
    FText Title;
    FTransform At;
    FGuid Chosen;
    float RepairPoints = 25;
};
