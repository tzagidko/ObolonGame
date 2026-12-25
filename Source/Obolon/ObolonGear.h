#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObolonWeapon.h"
#include "ObolonGear.generated.h"

/** Модификация оружия. Множители: 1 — без изменений. */
USTRUCT(BlueprintType)
struct FObolonMod
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") EObolonModSlot Place = EObolonModSlot::Sight;
    /** Каким видам оружия подходит. Место должно быть и в ModSlots оружия. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") TArray<EObolonWeaponClass> Fits;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Damage = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Range = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Rate = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Spread = 1;
    /** Ещё и с прицелом. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float AimSpread = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Recoil = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float ReloadTime = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float AimTime = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Magazine = 1;
    /** Угол обзора с прицелом: меньше — крупнее. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float AimFOV = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") bool bSilencer = false;
    /** Вид: детали от места установки. Дульная насадка удлиняет ствол на Length. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") TArray<FObolonPart> Parts;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod") float Length = 0;
};

/** Лечение: предмет, сколько здоровья, останавливает ли кровь. */
USTRUCT(BlueprintType)
struct FObolonTreatment
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treatment") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treatment", meta=(ClampMin=0)) float Heal = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Treatment") bool bStopsBleeding = false;
};

/** Что добавить на прилавок или в хранилище с этим ObjectId. Test.Armory — сундук на тестовой карте. */
USTRUCT(BlueprintType)
struct FObolonSupply
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Supply") FName ObjectId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Supply") TMap<FName, int32> Items;
};

/**
 * Снаряжение: броня, модификации, лечение, список оружия и где его взять. Один файл /Game/Weapons/DA_Gear.
 * Название, цена и картинка предмета лежат в DA_Items под тем же ItemID.
 */
UCLASS(BlueprintType)
class OBOLON_API UObolonGear : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gear") TArray<FObolonArmor> Armor;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gear") TArray<FObolonMod> Mods;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gear") TArray<FObolonTreatment> Treatments;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gear") TArray<TObjectPtr<UObolonWeapon>> Weapons;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gear") TArray<FObolonSupply> Supplies;

    static const UObolonGear* Get();
    const FObolonArmor* FindArmor(FName Id) const { return Armor.FindByPredicate([Id](const FObolonArmor& A) { return A.ItemID == Id; }); }
    const FObolonMod* FindMod(FName Id) const { return Mods.FindByPredicate([Id](const FObolonMod& M) { return M.ItemID == Id; }); }
    const FObolonTreatment* FindTreatment(FName Id) const { return Treatments.FindByPredicate([Id](const FObolonTreatment& T) { return T.ItemID == Id; }); }
    UObolonWeapon* FindWeapon(FName Id) const;
    /** Это патроны хотя бы к одному оружию. */
    bool IsAmmo(FName Id) const;
    /** Добавляет к товару или хранилищу то, что положено ему в Supplies. */
    static void Supply(FName ObjectId, TMap<FName, int32>& Items);
};

namespace ObolonText
{
    OBOLON_API FString ModSlot(EObolonModSlot S);
    OBOLON_API FString Harm(EObolonHarm H);
    /** «Макаров: урон 24, магазин 8, состояние 97 %» */
    OBOLON_API FString Weapon(const FObolonSlot& Slot);
    OBOLON_API FString Armor(const FObolonArmor& A);
}
