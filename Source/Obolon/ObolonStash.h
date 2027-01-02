#pragma once
#include "CoreMinimal.h"
#include "ObolonInteract.h"
#include "ObolonInventory.h"
#include "ObolonStash.generated.h"

class AObolonPlayer;
class UStaticMeshComponent;

/** Содержимое шкафа: вещи с патронами, оружие и экипировка, в том числе рюкзаки со всем, что в них. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonStashState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName StashID;
    /** false — игрок шкаф ещё не открывал: к вещам из Objects.json добавляется то, что здесь. */
    UPROPERTY(SaveGame) bool bWhole = false;
    UPROPERTY(SaveGame) TArray<FObolonStack> Stacks;
    UPROPERTY(SaveGame) TArray<FObolonWeaponInstance> Weapons;
    UPROPERTY(SaveGame) TArray<FObolonGearItem> Gear;
    void Add(FName Item, int32 Count);
    void Add(const FObolonPacked& Thing);
    int32 CountCells() const;
    int32 Has(FName Item) const { int32 N = 0; for (const FObolonStack& S : Stacks) if (S.ItemID == Item) N += S.Count; return N; }
    /** Всё или ничего. */
    bool Remove(FName Item, int32 Count = 1);
};

/** Окно хранилища: список и перекладывание. Одно у шкафа и багажника; где лежит содержимое, решает хозяин. */
struct OBOLON_API FObolonStashWindow
{
    FText Title;
    /** «В шкафу», «В багажнике»; «Шкаф полон», «Багажник полон». */
    FText Inside, Full;
    int32 Slots = 160;
    int32 GetFree(const FObolonStashState& S) const { return FMath::Max(0, Slots - S.CountCells()); }
    void Fill(const AActor* At, const FObolonStashState& S, FObolonPanelPage& Page) const;
    /** Выбрана строка: Column 0 — убрать в хранилище, 1 — взять. true — что-то переложено. */
    bool Pick(const AActor* At, FObolonStashState& S, int32 Column, FName Row, bool bAll, AActor* User) const;

private:
    bool Put(const AActor* At, FObolonStashState& S, FName Row, bool bAll, AActor* User) const;
    bool Take(const AActor* At, FObolonStashState& S, FName Row, AActor* User) const;
};

/**
 * Домашний шкаф: сюда разгружают рюкзак. Берёт всё: вещи, патроны, оружие, одежду и полные рюкзаки.
 * Параметры: Mesh, Lid, LidAt, LidMove, LidTurn, Name, Slots — сколько ячеек, Items «Water:2», Gear «Jacket BackpackSmall», Inside «В шкафу», Full «Шкаф полон». Описание: Docs/Inventory/Inventory.md.
 */
UCLASS()
class OBOLON_API AObolonStash : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonStash();
    /** Шкаф в квартире героя: сюда уходит то, что не поместилось при загрузке старой записи. */
    static const FName Home;
    /** Кладёт вещи в домашний шкаф, где бы игрок ни был. Шкафа нет (учебная карта) — вещи ложатся рядом с героем. */
    static void Send(AObolonPlayer* Who, const TArray<FObolonPacked>& Things);

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override { SetOpen(false); }
    const FObolonStashState& GetInside() const { return Inside; }
    int32 GetFree() const { return Window.GetFree(Inside); }

private:
    void SetOpen(bool bOpen);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
    FName StashID;
    FObolonStashWindow Window;
    FString SoundName;
    FVector LidAt = FVector::ZeroVector, LidMove = FVector::ZeroVector;
    FRotator LidTurn = FRotator::ZeroRotator;
    UPROPERTY(Transient) FObolonStashState Inside;
    bool bTouched = false;
};
