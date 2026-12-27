#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonEquipment.h"
#include "ObolonWeaponInstance.h"
#include "ObolonInventory.generated.h"

class AObolonCharacter;
class UObolonStats;
struct FObolonItemDefinition;
struct FObolonPanelPage;
struct FObolonPanelRow;

/** Стопка вещей в одном месте. */
USTRUCT(BlueprintType)
struct FObolonStack
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") int32 Count = 0;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonPocket Pocket = EObolonPocket::None;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObolonInventoryChanged);

/**
 * Что герой несёт. Место считается ячейками: брюки — 4, куртка — 2, рюкзак — 6, 10 или 14, разгрузка — 4 особые.
 * Вещь занимает ItemSize ячеек своей стопкой, патроны лежат в тех же ячейках. Деньги, ключи и фонарик ячеек не занимают.
 * Оружие носят на креплениях: одно на спине, одно в кобуре, нож на поясе. Разгрузка добавляет второй ремень и вторую кобуру.
 * Описание: Docs/Inventory/Inventory.md.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonInventory : public UActorComponent
{
    GENERATED_BODY()
public:
    static constexpr int32 Pockets = 4;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 TrouserCells = 4;
    /** Карманы обычной одежды: действуют, пока поверх не надета куртка со своими. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 JacketCells = 2;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonInventoryChanged OnChanged;

    /** Сколько ещё поместится. */
    UFUNCTION(BlueprintPure, Category="Obolon") int32 Room(FName ItemID) const;
    /** Сколько поместилось. */
    UFUNCTION(BlueprintCallable, Category="Obolon") int32 Add(FName ItemID, int32 Count = 1);
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Remove(FName ItemID, int32 Count = 1);
    /** Вещей всего; о патронах — GetRounds. */
    UFUNCTION(BlueprintPure, Category="Obolon") int32 Has(FName ItemID) const { return Items.FindRef(ItemID); }
    /** Почему не помещается: нет места или нужен рюкзак. */
    FText WhyNot(FName ItemID) const;
    /** Итоги по видам, без патронов. */
    const TMap<FName, int32>& GetItems() const { return Items; }
    /** Заменяет все вещи, кроме патронов. Лишнее не помещается и пропадает, сколько — ответ. */
    int32 SetItems(const TMap<FName, int32>& In);

    // ---- Ячейки
    const TArray<FObolonStack>& GetStacks() const { return Stacks; }
    /** Ячеек в этом месте. */
    int32 GetCells(EObolonPocket P) const { return P == EObolonPocket::None ? 0 : bUnlimited ? 999 : Cells[int32(P)]; }
    /** Занято вещами, экипировкой и оружием. */
    int32 GetUsed(EObolonPocket P) const;
    int32 GetFree(EObolonPocket P) const { return FMath::Max(0, GetCells(P) - GetUsed(P)); }
    /** Карманы и рюкзак вместе, без разгрузки: не больше 20. */
    int32 GetSlotCount() const { return GetCells(EObolonPocket::Trousers) + GetCells(EObolonPocket::Jacket) + GetCells(EObolonPocket::Pack); }
    int32 GetSlotsUsed() const { return GetUsed(EObolonPocket::Trousers) + GetUsed(EObolonPocket::Jacket) + GetUsed(EObolonPocket::Pack); }
    /** Рюкзак, куртку или разгрузку надели либо сняли. Лежащее не пропадает, даже если ячеек стало меньше. */
    void SetCells(EObolonPocket P, int32 Count);
    /** Вынимает всё из этого места: оно уходит вместе со снятой вещью. */
    void PackUp(EObolonPocket P, TArray<FObolonPacked>& Out);
    /** Раскладывает содержимое надетой вещи обратно. */
    void Unpack(EObolonPocket P, const TArray<FObolonPacked>& In);
    /** Есть ли что-то в этом месте. */
    bool IsEmpty(EObolonPocket P) const;
    /** Перекладывает стопку, снятую экипировку или оружие в другое место. */
    bool Move(const FObolonStack& What, EObolonPocket To);
    bool MoveInstance(const FGuid& Id, EObolonPocket To);
    /** Куда ещё эту вещь можно переложить: первое место после нынешнего. None — некуда. */
    EObolonPocket NextPocket(FName ItemID, const FGuid& Id, EObolonPocket Now) const;
    static const FObolonItemDefinition* Define(FName ItemID);
    static int32 SizeOf(FName ItemID);
    static int32 StackOf(FName ItemID);
    /** Лежит в отдельном разделе и места не занимает: деньги, ключи, фонарик. */
    static bool IsLoose(FName ItemID) { return SizeOf(ItemID) <= 0; }
    static bool IsAmmo(FName ItemID);
    static bool Fits(FName ItemID, EObolonPocket P);
    static int32 SizeOf(const UObolonWeapon* Weapon);
    static FText PocketName(EObolonPocket P);

    /** Масса всего, что здесь, кг: вещи, патроны, оружие и снятая экипировка. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetWeight() const;

    // ---- Оружие. Два одинаковых АК-47 — две записи со своими патронами, износом и модификациями.
    const TArray<FObolonSlot>& GetWeapons() const { return Weapons; }
    int32 IndexOf(const FGuid& Id) const { return Weapons.IndexOfByPredicate([&](const FObolonSlot& S) { return S.Item.InstanceID == Id; }); }
    FObolonSlot* FindWeapon(const FGuid& Id) { const int32 I = Id.IsValid() ? IndexOf(Id) : INDEX_NONE; return I == INDEX_NONE ? nullptr : &Weapons[I]; }
    const FObolonSlot* FindAt(EObolonWeaponPlace Place) const { return Weapons.FindByPredicate([=](const FObolonSlot& S) { return S.Place == Place; }); }
    /** Найдётся ли крепление, а для пистолета и ножа — ещё и ячейки. */
    bool HasWeaponRoom(const UObolonWeapon* Weapon) const { EObolonPocket P; return FindPlaceFor(Weapon, P) >= 0; }
    /** Есть ли такое крепление: второй ремень и вторую кобуру даёт разгрузка. */
    bool HasMount(EObolonWeaponPlace Place) const;
    /** Номер ячейки или INDEX_NONE: нет места, нет такой модели или этот экземпляр уже здесь. */
    int32 AddWeapon(const FObolonWeaponInstance& Item);
    bool RemoveWeapon(const FGuid& Id, FObolonWeaponInstance& Out);
    /** Из рюкзака на тело: свободное подходящее место, а если его нет — меняется с тем, что там висит. */
    void PlaceWeapon(const FGuid& Id);
    /** Где носят такое оружие. Пусто — нигде: гранаты и кулаки. */
    static TArray<EObolonWeaponPlace> PlacesFor(const UObolonWeapon* Weapon);

    /** Запас патронов по типу. */
    int32 GetRounds(FName Type) const { return Rounds.FindRef(Type); }
    /** Max — сколько таких патронов нести можно всего; место в ячейках проверяется отдельно. */
    int32 AddRounds(FName Type, int32 Count, int32 Max = MAX_int32);
    int32 TakeRounds(FName Type, int32 Count);
    const TMap<FName, int32>& GetAllRounds() const { return Rounds; }

    /** Снятая экипировка. Надетая — в UObolonEquipmentComponent. */
    const TArray<FObolonGearItem>& GetGear() const { return Gear; }
    /** Рюкзак с вещами в другой рюкзак не кладут. */
    bool AddGear(const FObolonGearItem& Item);
    bool RemoveGear(const FGuid& Id, FObolonGearItem& Out);

    void SetArms(const TArray<FObolonSlot>& InWeapons, const TArray<FObolonGearItem>& InGear);
    void SetStacks(const TArray<FObolonStack>& In);
    /** Запись до этапа 7: всё раскладывается заново, а что не поместилось — в Left. */
    void Adopt(const TMap<FName, int32>& OldItems, const TMap<FName, int32>& OldRounds, const TArray<FObolonSlot>& OldWeapons, const TArray<FObolonGearItem>& OldGear, TArray<FObolonPacked>& Left);
    void Clear();
    /** Стартовое оружие выдано: второй раз после смерти его не дают. */
    bool bArmed = false;
    /** Только для проверок и съёмок оружия: места не кончаются. */
    bool bUnlimited = false;
    /** Список оружия, патроны или место на теле изменились. */
    FSimpleMulticastDelegate OnArms;

private:
    int32 Put(FName Id, int32 Count);
    int32 Pull(FName Id, int32 Count);
    /** Первое место, где есть Size ячеек. Большие вещи сначала в рюкзак, мелкие — в карманы. */
    EObolonPocket FindPocket(int32 Size, bool bBulky, bool bRig) const;
    int32 FindPlaceFor(const UObolonWeapon* W, EObolonPocket& Pocket) const;
    void Recount();
    UPROPERTY(Transient) TArray<FObolonStack> Stacks;
    TMap<FName, int32> Items, Rounds;
    UPROPERTY(Transient) TArray<FObolonSlot> Weapons;
    UPROPERTY(Transient) TArray<FObolonGearItem> Gear;
    int32 Cells[Pockets] = {4, 2, 0, 0};
    bool bSecondMounts = false;
};

/** Содержимое сумки в окнах: у героя, у домашнего шкафа и у торговца один и тот же вид (ObolonBag.cpp). */
namespace ObolonGoods
{
    /** Строка стопки: ID вещи, у второй такой же стопки — «ID#1». Seen считает повторы. */
    OBOLON_API FObolonPanelRow Row(const FObolonStack& Stack, TMap<FName, int32>& Seen);
    OBOLON_API FObolonPanelRow Row(const FObolonGearItem& Gear, const UObolonArmor& Armor);
    OBOLON_API FText About(const FObolonGearItem& Gear, const UObolonArmor& Armor);
    OBOLON_API const FObolonStack* Find(const UObolonInventory& Bag, FName Row);
    /** «Ячеек занято 9 из 12 · Вес 11,2 кг из 30: …» */
    OBOLON_API FText Load(const UObolonInventory& Bag, const UObolonStats& Stats);
    /** Разделы: карманы, рюкзак, разгрузка, деньги с ключами. */
    OBOLON_API void Fill(const UObolonInventory& Bag, FObolonPanelPage& Page, int32 Column);
    /** Раздел «На себе»: крепления и надетое. bEmpty — и пустые места. */
    OBOLON_API void Body(const UObolonInventory& Bag, const AObolonCharacter& Who, FObolonPanelPage& Page, int32 Column, bool bEmpty);
}
