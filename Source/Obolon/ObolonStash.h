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
};

/**
 * Домашний шкаф: сюда разгружают рюкзак. Берёт всё: вещи, патроны, оружие, одежду и полные рюкзаки.
 * Параметры: Mesh, Lid, LidAt, LidMove, LidTurn, Name, Slots — сколько ячеек, Items «Water:2», Gear «Jacket BackpackSmall». Описание: Docs/Inventory/Inventory.md.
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
    int32 GetFree() const { return FMath::Max(0, Slots - Inside.CountCells()); }

private:
    bool Put(FName Row, bool bAll, AActor* User);
    bool Take(FName Row, AActor* User);
    void SetOpen(bool bOpen);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
    FName StashID;
    FText Title;
    FString SoundName;
    FVector LidAt = FVector::ZeroVector, LidMove = FVector::ZeroVector;
    FRotator LidTurn = FRotator::ZeroRotator;
    UPROPERTY(Transient) FObolonStashState Inside;
    int32 Slots = 160;
    bool bTouched = false;
};
