#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/EngineSubsystem.h"
#include "ObolonWeaponInstance.generated.h"

class UObolonArmor;
class UObolonWeapon;
class USoundBase;
class UStaticMesh;
class UTexture2D;

/**
 * Конкретный экземпляр оружия и то, что на него ставится. Шаблон (UObolonWeapon) у одинакового оружия общий и никогда не меняется;
 * всё, чем один АК-47 отличается от другого, лежит здесь: состояние, патроны, модификации, вид. Редкости и уровней нет.
 * Описание: Docs/Weapons/WeaponInstances.md, Docs/Weapons/WeaponAttachments.md.
 */

/** Строка окна для предмета с номером и обратно. */
namespace ObolonRow
{
    inline FName Of(const FGuid& Id) { return FName(*Id.ToString(EGuidFormats::Digits)); }
    inline FGuid Id(FName Row) { FGuid Out; FGuid::Parse(Row.ToString(), Out); return Out; }
}

/** Порядок совпадает с секторами кругового меню, по часовой стрелке от верха. */
UENUM(BlueprintType)
enum class EObolonWeaponCategory : uint8 { Pistol, Automatic, Shotgun, Rifle, Throwable, Device, Melee, Fists };

/** Где оружие, когда оно не в руках. Pack — в рюкзаке: на теле его не видно. */
UENUM(BlueprintType)
enum class EObolonWeaponPlace : uint8 { Pack, Primary, Secondary, HolsterRight, HolsterLeft, Melee };

/** Где лежит вещь. Разгрузка — особые ячейки: только патроны, гранаты и перевязка. None — в отдельном разделе: деньги и ключи. */
UENUM(BlueprintType)
enum class EObolonPocket : uint8 { Trousers, Jacket, Pack, Rig, None };

UENUM(BlueprintType)
enum class EObolonAttachmentType : uint8 { Sight, Muzzle, Magazine, Grip, Barrel, Stock, Device, Look };

/** Состояние по шкале износа: 100–76, 75–46, 45–21, 20–0 %. */
UENUM(BlueprintType)
enum class EObolonWearLevel : uint8 { Fine, Used, Worn, Damaged };

USTRUCT(BlueprintType)
struct OBOLON_API FObolonWeaponInstance
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FGuid InstanceID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName WeaponID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") int32 CurrentAmmo = 0;
    /** Проценты: 100 — новое. */
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") float Durability = 100.f;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FName> InstalledAttachments;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName SkinID;

    /** Новый экземпляр со своим ID и полным магазином. */
    static FObolonWeaponInstance Make(const UObolonWeapon* Weapon, float Durability = 100);
    bool IsValid() const { return InstanceID.IsValid() && !WeaponID.IsNone(); }
    UObolonWeapon* GetWeapon() const;
    EObolonWearLevel GetWear() const { return Durability > 75 ? EObolonWearLevel::Fine : Durability > 45 ? EObolonWearLevel::Used : Durability > 20 ? EObolonWearLevel::Worn : EObolonWearLevel::Damaged; }
    /** Установленная модификация этого вида или nullptr. */
    class UObolonWeaponAttachment* GetAttachment(EObolonAttachmentType Type) const;
    /** Одна строка и обратно: так экземпляр лежит в состоянии стоек и предметов мира. */
    FString Pack() const;
    static bool Unpack(const FString& Line, FObolonWeaponInstance& Out);
    /** Всё, от чего зависит внешний вид: по этой строке кэшируются изображения. */
    FString GetLookKey() const;
    bool operator==(const FObolonWeaponInstance& O) const { return InstanceID == O.InstanceID && WeaponID == O.WeaponID && CurrentAmmo == O.CurrentAmmo && Durability == O.Durability && InstalledAttachments == O.InstalledAttachments && SkinID == O.SkinID; }
};

/** Место для модификации на модели: какой вид и к какому сокету. */
USTRUCT(BlueprintType)
struct FObolonAttachmentSlot
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonAttachmentType Type = EObolonAttachmentType::Sight;
    /** Сокет WeaponMesh: Sight, Muzzle, Magazine, Rail, Device, Stock. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Point;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform Offset;
    /** Что подходит именно этому оружию. Пусто — всё, что подходит по UObolonWeaponAttachment. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FName> Allowed;
};

/** Модификация. Новая модификация — новый файл этого типа в /Game/Weapons/Attachments, код не нужен. */
UCLASS(BlueprintType)
class OBOLON_API UObolonWeaponAttachment : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") FName AttachmentID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") EObolonAttachmentType Type = EObolonAttachmentType::Sight;
    /** Модель. У увеличенного магазина своя на каждое оружие — в MeshFor. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") TSoftObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") TMap<FName, TSoftObjectPtr<UStaticMesh>> MeshFor;
    /** Каким видам и каким моделям подходит. Пустые списки — всем. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") TArray<EObolonWeaponCategory> Categories;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment") TArray<FName> Weapons;

    // Влияние на игровые числа: множители, 1 — без изменений.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float DamageScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float RangeScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float SpreadScale = 1;
    /** Только с прицелом. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float AimSpreadScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float RecoilScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float MagazineScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float ReloadScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float EquipScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float AimTimeScale = 1;
    /** Угол обзора с прицелом: 0,5 — вдвое ближе. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float AimFOVScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float NoiseScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float FlashScale = 1;
    /** Килограммы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float Weight = 0;

    // Что делает и как выглядит
    /** На сколько дальше становится конец ствола, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float MuzzleShift = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bLight = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bLaser = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bSuppressed = false;
    /** Оптика: сетка на экране вместо точки. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bScope = false;
    /** Краска: оттенок поверхностей и его сила. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FLinearColor Paint = FLinearColor(1, 1, 1, 0);

    bool Fits(const UObolonWeapon* Weapon) const;
    UStaticMesh* GetMesh(FName WeaponID) const;
};

/** Итоговые числа экземпляра: шаблон, модификации и износ вместе. Считается заново при каждом изменении и нигде не хранится. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonWeaponRuntimeStats
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Damage = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float HeadMultiplier = 1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Range = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") int32 MagazineSize = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float ReloadTime = 1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float EquipTime = .4f;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float SpreadScale = 1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float AimMultiplier = 1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float RecoilUp = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float RecoilSide = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float AimFOV = 60;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float AimTime = .2f;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float AimSpeed = 300;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Weight = 0;
    /** Громкость выстрела для ИИ, 0–150. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Noise = 100;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float FlashSize = 1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bSuppressed = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bScope = false;
    static FObolonWeaponRuntimeStats Compute(const UObolonWeapon* Weapon, const FObolonWeaponInstance& Item);
};

/** Ячейка арсенала: шаблон, экземпляр и место на теле. */
USTRUCT(BlueprintType)
struct FObolonSlot
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonWeapon> Weapon;
    UPROPERTY(SaveGame, BlueprintReadOnly, Category="Obolon") FObolonWeaponInstance Item;
    UPROPERTY(SaveGame, BlueprintReadOnly, Category="Obolon") EObolonWeaponPlace Place = EObolonWeaponPlace::Pack;
    /** Где лежит, пока Place — Pack. */
    UPROPERTY(SaveGame, BlueprintReadOnly, Category="Obolon") EObolonPocket Pocket = EObolonPocket::None;
};

/** Что-то одно внутри снятого рюкзака, куртки, разгрузки или домашнего шкафа: стопка вещей, оружие или экипировка. */
USTRUCT(BlueprintType)
struct FObolonPacked
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") int32 Count = 0;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FObolonWeaponInstance Weapon;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName GearID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FGuid GearInstance;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") float Durability = 0;
};

/** Все файлы оружия, модификаций и брони из /Game/Weapons по их ID. Читает папку сам: новый файл регистрировать не нужно. */
UCLASS()
class OBOLON_API UObolonGearLibrary : public UEngineSubsystem
{
    GENERATED_BODY()
public:
    static UObolonGearLibrary* Get();
    UObolonWeapon* FindWeapon(FName WeaponID);
    UObolonWeaponAttachment* FindAttachment(FName AttachmentID);
    UObolonArmor* FindArmor(FName GearID);
    const TMap<FName, TObjectPtr<UObolonWeapon>>& GetWeapons() { Read(); return Weapons; }
    const TMap<FName, TObjectPtr<UObolonWeaponAttachment>>& GetAttachments() { Read(); return Attachments; }
    const TMap<FName, TObjectPtr<UObolonArmor>>& GetArmors() { Read(); return Armors; }
    /** Что можно поставить на это оружие. */
    TArray<UObolonWeaponAttachment*> GetFitting(const UObolonWeapon* Weapon, EObolonAttachmentType Type);
private:
    void Read();
    bool bRead = false;
    UPROPERTY() TMap<FName, TObjectPtr<UObolonWeapon>> Weapons;
    UPROPERTY() TMap<FName, TObjectPtr<UObolonWeaponAttachment>> Attachments;
    UPROPERTY() TMap<FName, TObjectPtr<UObolonArmor>> Armors;
};

namespace ObolonWeaponText
{
    OBOLON_API FText Category(EObolonWeaponCategory C);
    OBOLON_API FText Wear(EObolonWearLevel W);
    /** «Автоматные патроны» по типу из UObolonWeapon::AmmoType. */
    OBOLON_API FText Ammo(FName Type);
    OBOLON_API FText Attachment(EObolonAttachmentType T);
    /** Цвет вида оружия в круговом меню. К качеству и силе не относится. */
    OBOLON_API FLinearColor CategoryColor(EObolonWeaponCategory C);
    /** Цвет технического состояния. */
    OBOLON_API FLinearColor WearColor(EObolonWearLevel W);
}
