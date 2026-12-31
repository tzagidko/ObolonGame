#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "ObolonCombat.h"
#include "ObolonDummy.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWorldTypes.h"
#include "ObolonSling.h"
#include "ObolonWeapon.generated.h"

class UObolonInventory;
struct FObolonGearItem;
class UObolonStatusEffectComponent;
class UObolonWeaponDisplayComponent;
class UStaticMeshComponent;
class USoundBase;
class USphereComponent;
class UTexture2D;

UENUM(BlueprintType)
enum class EObolonShape : uint8 { Cube, Cylinder, Sphere };

/** Деталь модели из простой фигуры. Ось X смотрит вперёд, Z вверх, ноль — рукоять. Размеры в сантиметрах. */
USTRUCT(BlueprintType)
struct FObolonPart
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Part") EObolonShape Shape = EObolonShape::Cube;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Part") FVector Center = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Part") FVector Size = FVector(10);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Part") FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Part") FColor Color = FColor(60, 62, 70);

    /** Собирает модель под Parent. Прежние детали удаляет. */
    static void Build(USceneComponent* Parent, const TArray<FObolonPart>& Parts);
};

/** Как оружие держат и носят в руках. */
UENUM(BlueprintType)
enum class EObolonHold : uint8 { Long, Bullpup, Short, Pistol, Knife, Fists, Throw };

/** Что делают руки при перезарядке. */
UENUM(BlueprintType)
enum class EObolonReloadStyle : uint8
{
    Magazine, // магазин вниз, новый вверх
    Rock,     // АК: магазин качается вперёд
    Rear,     // буллпап: магазин за рукоятью
    Cylinder, // револьвер: барабан в сторону
    Break,    // обрез: стволы вниз
    Clip,     // Kar98k: затвор назад, обойма сверху
    Slide     // пистолет, как в записи: затвор назад и на задержку, магазин, затвор вперёд
};

/**
 * Набор движений. Клипов нет: позу рук и корпуса каждый кадр считает ObolonRider::Carry по этим числам,
 * поэтому новое оружие получает все анимации сразу. Описание: Docs/Weapons/WeaponAnimations.md.
 */
UCLASS(BlueprintType)
class OBOLON_API UObolonWeaponAnimSet : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") EObolonHold Hold = EObolonHold::Long;
    /** От рукояти до затылка приклада, см. У пистолета — насколько вытянута рука. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") float Stock = 30;
    /** Сдвиг рукояти от обычного места: с прицелом и опущенным, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") FVector ReadyOffset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") FVector LowOffset = FVector::ZeroVector;
    /** Как модель повёрнута в кулаке: у пистолета ствол идёт за костяшками, у ножа клинок смотрит вверх. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") FRotator HandTurn = FRotator::ZeroRotator;
    /** Поворот корпуса боком к цели, градусы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") float Blade = 30;
    /** Целится с одной руки, левая свободна. Корпус тогда идёт правым плечом вперёд: Blade меньше нуля. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold") bool bOneHand = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") EObolonReloadStyle Reload = EObolonReloadStyle::Magazine;
    /** Работа затвора после выстрела, секунд. У Kar98k его передёргивает правая рука. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") float CycleTime = .08f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") bool bHandCycle = false;
    /** Сколько секунд оружие убирают на место. Достают — EquipTime оружия. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draw") float HolsterTime = .3f;
};

/** Звуки одной модели. Пустое поле — звука нет. */
UCLASS(BlueprintType)
class OBOLON_API UObolonWeaponSounds : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TObjectPtr<USoundBase> Shot;
    /** Другие записи того же выстрела: две одинаковые подряд не звучат. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TArray<TObjectPtr<USoundBase>> MoreShots;
    /** Отзвук поверх выстрела: в помещении и на улице. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TObjectPtr<USoundBase> TailInside;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TObjectPtr<USoundBase> TailOutside;
    /** Тот же выстрел издалека: глухой удар и раскат вместо треска. Слышен за сотни метров. Пусто — ближний просто затихает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TObjectPtr<USoundBase> Far;
    /** С глушителем: вместо выстрела и отзвука. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TObjectPtr<USoundBase> Quiet;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot") TObjectPtr<USoundBase> Empty;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> ReloadStart;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> MagazineOut;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> MagazineIn;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> ReloadEnd;
    /** Вся перезарядка одной записью. Если есть, звучит один раз с её начала, а четыре звука выше молчат. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> ReloadFull;
    /** Сколько секунд этой записи идёт движение: от начала до руки, вернувшейся на место. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload", meta=(ClampMin=0)) float ReloadLength = 0;
    /** Движение под запись: X — секунда записи, Y — ход движения 0–1, который в этот миг виден. По возрастанию. Пусто — движение идёт ровно. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TArray<FVector2D> ReloadMarks;
    /** Перезарядка медленнее записи больше чем на 5 %: те же звуки по частям, четыре поля выше. X — с какой секунды полной записи начинается часть, Y — её главный удар от начала части. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TArray<FVector2D> ReloadParts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload", meta=(ClampMin=0, ClampMax=4)) float ReloadVolume = 1;
    /** Ход движения при такой доле времени перезарядки: плавно через отметки, назад не возвращается. */
    float GetReloadMotion(float Share) const;
    /** Ещё один патрон вошёл в барабан: первый и пятый звучат как MagazineOut и MagazineIn. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> Round;
    /** Затвор вручную, взмах ножа, чека гранаты. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reload") TObjectPtr<USoundBase> Action;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draw") TObjectPtr<USoundBase> Draw;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draw") TObjectPtr<USoundBase> Holster;
    /** Удар ножом или кулаком по телу. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") TObjectPtr<USoundBase> Strike;
};

/** Числа ближнего боя. */
USTRUCT(BlueprintType)
struct FObolonMeleeStats
{
    GENERATED_BODY()
    /** Насколько клинок достаёт от кулака, см, и его толщина для проверки. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float Reach = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float Radius = 7;
    /** Полный удар, секунд: лёгкий и тяжёлый. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float LightTime = .45f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float HeavyTime = .85f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float HeavyScale = 2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float LightStamina = 7;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float HeavyStamina = 18;
    /** Доля урона, которую держит блок. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float Block = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") float Bleed = 0;
    /** Ударов в серии: 0 — серии нет. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") int32 Combo = 3;
    /** Колющий, а не рубящий. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") bool bThrust = false;
};

UENUM(BlueprintType)
enum class EObolonThrowEffect : uint8 { None, Blast, Smoke, Flash, Remote };

/** Метательное и устройства: только игровые числа. */
USTRUCT(BlueprintType)
struct FObolonThrowStats
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") EObolonThrowEffect Effect = EObolonThrowEffect::None;
    /** Предмет инвентаря, который тратится. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") FName ItemID;
    /** Секунд от броска до срабатывания. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float Delay = 3;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float Radius = 700;
    /** Сколько действует: дым, ослепление. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float Duration = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float Speed = 1300;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float Bounce = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float Stun = 0;
    /** Разбивается о первое же твёрдое: стеклянная бутылка. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") bool bBreaks = false;
};

/** Место оружия на теле. */
USTRUCT(BlueprintType)
struct FObolonMount
{
    GENERATED_BODY()
    /** Рукоять и поворот в осях стоящего человека: X вперёд, Y вправо, Z от земли, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform At;
    /** Где ремень лежит на теле, от приклада к стволу, в тех же осях. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FVector> Strap;
};

/**
 * Файл настроек оружия. Новая пушка — новый файл этого типа, код для неё не нужен:
 * Content Browser, правая кнопка, Miscellaneous, Data Asset, ObolonWeapon. Готовые лежат в /Game/Weapons.
 */
UCLASS(BlueprintType)
class OBOLON_API UObolonWeapon : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") FText DisplayName;
    /** Постоянное имя: по нему оружие находят сохранения. Пусто — имя файла без DA_. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") FName WeaponID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") EObolonWeaponCategory WeaponCategory = EObolonWeaponCategory::Automatic;
    /** Килограммы: тяжёлое медленнее наводится (AimSpeed) и мешает бежать. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=0)) float Weight = 3;

    /** Прочность: сколько процентов уходит за выстрел или удар. DurabilityMax — предел ремонта. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Durability", meta=(ClampMin=1, ClampMax=100)) float DurabilityMax = 100;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Durability", meta=(ClampMin=0)) float DurabilityCost = .05f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") TArray<FObolonAttachmentSlot> AttachmentSlots;
    /** Какие модификации вообще допускаются. Пусто — все, что подходят по виду и месту. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") TArray<FName> AllowedAttachments;
    /** Стандартные части, которые модификация заменяет: приклад, мушка. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") TMap<EObolonAttachmentType, TSoftObjectPtr<UStaticMesh>> StandardParts;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") FObolonMeleeStats Melee;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") FObolonThrowStats Throw;

    // Урон
    /** За одну пулю или дробину. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0)) float Damage = 20;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=1)) float HeadMultiplier = 2;
    /** Дробин в одном выстреле. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=1, ClampMax=32)) int32 Pellets = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=100)) float Range = 20000;

    // Стрельба
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(ClampMin=1)) float RoundsPerMinute = 600;
    /** Стреляет, пока нажата кнопка. Иначе один выстрел на нажатие. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire") bool bAutomatic = true;

    // Патроны
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=1)) int32 MagazineSize = 30;
    /** Общий запас у всего оружия с этим типом. Пусто — свой у каждой модели. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo") FName AmmoType;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0)) int32 StartReserve = 120;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0)) int32 MaxReserve = 240;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0.1)) float ReloadTime = 1.8f;
    /** Сколько секунд достаётся после переключения. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0)) float EquipTime = 0.4f;

    // Разброс: половина угла конуса, градусы.
    /** Точность 0–100: множитель всего разброса от 1,5 до 0,5. 50 — числа ниже как записаны. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread", meta=(ClampMin=0, ClampMax=100)) float Accuracy = 50;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float BaseSpread = 0.9f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float SpreadPerShot = 0.25f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float MaxShotSpread = 3;
    /** Как быстро уходит разброс от стрельбы, градусов в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float SpreadRecovery = 7;
    /** Прибавка на скорости ходьбы. При беге растёт вместе со скоростью. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float MoveSpread = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float AirSpread = 3.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float CrouchMultiplier = 0.6f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spread") float AimMultiplier = 0.12f;

    // Отдача, градусы за выстрел.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recoil") float RecoilUp = 0.45f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recoil") float RecoilSide = 0.22f;
    /** Какая доля подброса возвращается сама. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recoil", meta=(ClampMin=0, ClampMax=1)) float RecoilReturn = 0.7f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recoil") float AimRecoilMultiplier = 0.65f;

    // Прицеливание
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aim") float AimFOV = 60;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aim") float AimSpeed = 300;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aim", meta=(ClampMin=0.01)) float AimTime = 0.18f;

    // Вид
    /** Модель. Её сокеты — точки: Grip_Left, Magazine, Action, Muzzle, Sight, Stock, ShellEject, Rail, Device. Ноль модели — правая ладонь. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> WeaponMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> MagazineMesh;
    /** Пустая обойма, если она остаётся в направляющих и падает, когда закрывают затвор. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> EmptyMesh;
    /** Подвижная часть: затвор, кожух, барабан. Ход и поворот — в осях модели. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> ActionMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector ActionTravel = FVector(-4, 0, 0);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FRotator ActionTurn = FRotator::ZeroRotator;
    /** Для перезарядки деталь откидывается вокруг ActionPivot (от точки Action): барабан — вбок, стволы обреза — вниз. Ноль — отходит так же, как от выстрела. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FRotator ActionOpen = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector ActionPivot = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UTexture2D> WeaponIcon;
    /** Сдвиг в кобуре, в осях модели. На спине — только если для этого способа нет места в Mounts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FTransform BodyOffset;
    /**
     * Где висит на теле, для каждого способа своё: Back, Vest, Heavy, Pack (налегке, поверх жилета, поверх тяжёлого, сбоку от рюкзака) + _First или _Second,
     * Hip — поперёк поясницы. Расчёт: Tools/Weapons/mounts.py; править можно прямо здесь.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TMap<FName, FObolonMount> Mounts;
    /** Кобура под этот пистолет. Пусто — общая, UObolonEquipmentComponent::HolsterMesh. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> HolsterMesh;
    /** Ремень между антабками Sling_Front и Sling_Rear. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") EObolonSlingLook Sling = EObolonSlingLook::None;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TObjectPtr<UObolonWeaponAnimSet> AnimationSet;
    /** Прежний способ: модель из простых фигур. Читается, если WeaponMesh пуст. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<FObolonPart> Parts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector Muzzle = FVector(58, 0, 3);
    // Три следующих числа остались от вида из глаз и сейчас не читаются: оружие лежит в руках (ObolonRider::Carry). Файлы их хранят.
    /** Где держится у бедра, относительно камеры. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector HipOffset = FVector(30, 13, -15);
    /** Высота прицельной линии над рукоятью и расстояние до глаз при прицеливании. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float SightHeight = 9;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float AimDistance = 24;
    /** Откат модели назад, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float KickBack = 4;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float FlashSize = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FLinearColor TracerColor = FLinearColor(30, 17, 5);

    // Звук
    /** Полный набор звуков модели. Пусто — четыре поля ниже. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<UObolonWeaponSounds> SoundSet;
    /** Громкость выстрела или удара для ИИ, 0–150. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") float Noise = 100;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> FireSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ReloadSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> EmptySound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> EquipSound;

    float GetInterval() const { return 60 / RoundsPerMinute; }
    FName GetWeaponID() const;
    /** Не указан (старые DA_Rifle и DA_Shotgun) — обычный для этого вида: патроны должны лежать в сумке патронами. */
    FName GetAmmoType() const;
    /** Стреляет патронами: пистолет, автомат, дробовик, винтовка. */
    bool IsGun() const { return WeaponCategory <= EObolonWeaponCategory::Rifle; }
    bool IsMelee() const { return WeaponCategory == EObolonWeaponCategory::Melee || WeaponCategory == EObolonWeaponCategory::Fists; }
    bool IsThrown() const { return WeaponCategory == EObolonWeaponCategory::Throwable || WeaponCategory == EObolonWeaponCategory::Device; }
    const UObolonWeaponAnimSet& GetAnim() const { return AnimationSet ? *AnimationSet : *GetDefault<UObolonWeaponAnimSet>(); }
};

/** Что известно о последнем попадании по живой цели. Из этого HUD рисует отметку. */
struct FObolonHitMark
{
    double Time = -100;
    bool bHead = false, bKill = false;
};

/**
 * Арсенал: что в руках, огонь, перезарядка, разброс и отдача. Вешается на любого Pawn, врагам подойдёт тот же.
 * Сами экземпляры и запас патронов лежат в UObolonInventory: у игрока — в инвентаре контроллера, он переживает смерть персонажа; у остальных — в своём.
 * Кулаки есть всегда: это не слот, а то, что остаётся в руках без оружия.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonArsenal : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonArsenal();

    UPROPERTY(EditAnywhere, Category="Obolon") TArray<TSoftObjectPtr<UObolonWeapon>> StartWeapons;
    UPROPERTY(EditAnywhere, Category="Obolon") TSoftObjectPtr<UObolonWeapon> Fists;
    /** Откуда летит трассер. Без него — из точки рядом с глазами. */
    UPROPERTY() TObjectPtr<USceneComponent> MuzzlePoint;

    void SetTrigger(bool bDown);
    void SetAim(bool bDown) { bAim = bDown; }
    /** true, если перезарядка идёт или началась. */
    bool Reload();
    void CancelReload();
    /** Достаёт оружие из ячейки. INDEX_NONE — убирает всё: остаются кулаки. */
    void Equip(int32 Index);
    bool EquipInstance(const FGuid& Id);
    bool EquipPlace(EObolonWeaponPlace Place);
    /** Граната, заряд — то, что не лежит в ячейках. nullptr — кулаки. */
    void EquipSpecial(UObolonWeapon* Weapon);
    void Cycle(int32 Step);
    /** Назад к тому, что было в руках до этого. */
    void SwapLast();
    /** Новое оружие или патроны к уже имеющемуся. false, если брать нечего. */
    bool Give(UObolonWeapon* Weapon, int32 Rounds);
    /** Кладёт экземпляр игроку. bTake — сразу в руки. */
    bool AddInstance(const FObolonWeaponInstance& Item, bool bTake);
    /** Забирает экземпляр: на стойку, на землю. Если он был в руках, остаются кулаки. */
    bool TakeInstance(const FGuid& Id, FObolonWeaponInstance& Out);
    /** Модификация на экземпляр: старая того же вида возвращается в Old. NAME_None в New — снять. */
    bool FitAttachment(const FGuid& Id, EObolonAttachmentType Type, FName New, FName* Old = nullptr);
    bool Repair(const FGuid& Id, float Points);

    UObolonInventory* GetBag() const { return Bag; }
    /** Выдаёт стартовое оружие, если его ещё не выдавали. bAgain — выдаёт в любом случае. */
    void Arm(bool bAgain = false);
    /** Инвентарь игрока вместо своего. Если он пуст, стартовое оружие переезжает в него. */
    void UseBag(UObolonInventory* To);

    UObolonWeapon* GetWeapon() const;
    /** Экземпляр в руках. У кулаков и гранат его нет. */
    const FObolonWeaponInstance* GetItem() const;
    FGuid GetItemId() const { const FObolonWeaponInstance* I = GetItem(); return I ? I->InstanceID : FGuid(); }
    /** Что видно в кисти: пока прежнее оружие убирают, это ещё оно. */
    const FObolonWeaponInstance& GetHandItem() const { return Hand; }
    UObolonWeapon* GetHandWeapon() const { return HandWeapon; }
    bool IsGun() const { const UObolonWeapon* W = GetWeapon(); return W && W->IsGun(); }
    bool IsMelee() const { const UObolonWeapon* W = GetWeapon(); return W && W->IsMelee(); }
    bool IsThrown() const { const UObolonWeapon* W = GetWeapon(); return W && W->IsThrown(); }
    const FObolonWeaponRuntimeStats& GetRuntime() const { return Runtime; }
    const TArray<FObolonSlot>& GetSlots() const;
    int32 GetCurrent() const { return Current; }
    int32 GetAmmo() const { const FObolonWeaponInstance* I = GetItem(); return I ? I->CurrentAmmo : 0; }
    int32 GetReserve() const { return GetReserveOf(GetWeapon()); }
    int32 GetReserveOf(const UObolonWeapon* Weapon) const;
    /**
     * Куда попадёт пуля: направление и дальность задаёт луч взгляда Dir, а летит она из ствола, поэтому ближнее укрытие её ловит.
     * false — ни во что. bFromMuzzle false — ствол уже за преградой или цель ближе его конца: путь мерился от груди.
     */
    bool TraceShot(const FVector& Dir, FHitResult& Hit, FVector& End, bool& bFromMuzzle) const;
    bool IsTriggerDown() const { return bTrigger; }
    bool WantsAim() const { return bAim; }
    bool IsAiming() const { return bAim && IsGun() && ReloadLeft <= 0 && EquipLeft <= 0; }
    float GetAimAlpha() const { return AimAlpha; }
    /** Прицел смотрит на лошадь: огонь запрещён. */
    bool IsFireBarred() const;
    /** Доля урона: у охраны меньше единицы. */
    float DamageScale = 1;
    /** Меню, верхом, оглушён: стрелять нельзя, пока не снимут. */
    void SetBlocked(FName Why, bool bOn);
    /** Убирает оружие на тело, пока руки нужны другому: лечение, седло, меню стойки. Unstow возвращает то же самое. bNow — без движения руки. */
    void Stow(FName Why, bool bNow = false, float Within = 0);
    void Unstow(FName Why);
    /** Убирание и доставание, которое уже идёт, займёт не меньше Seconds: рука тянется к чехлу у седла. */
    void Slow(float Seconds);
    /** Рука донесла оружие до места и отпускает его: чехол забирает экземпляр в этом же кадре. */
    TFunction<void(const FGuid&)> OnPutAway;
    /** Рука ещё занята (несёт сигарету к губам): доставание начнётся через Seconds. */
    void DelayDraw(float Seconds) { if (EquipLeft > 0) EquipWait = FMath::Max(EquipWait, Seconds); }
    bool IsStowed() const { return Stows.Num() > 0; }
    bool IsBlocked() const { return Blocks.Num() > 0; }
    bool IsReloading() const { return ReloadLeft > 0; }
    /** Выстрел из пистолета уже нажат, но рука ещё поднимает ствол. */
    bool IsRaising() const { return RaiseWait >= 0; }
    /** 0..1, вне перезарядки 0. */
    float GetReloadProgress() const { return ReloadLeft > 0 ? 1 - ReloadLeft / FMath::Max(.01f, ReloadFull) : 0; }
    /** Ход движения рук: у оружия с записью всей перезарядки он идёт под неё. */
    float GetReloadMotion() const;
    /** Во сколько раз ускорена запись перезарядки, 0 — её нет или она звучит по частям. */
    float GetReloadPitch() const { return bWholeLoad ? LoadPitch : 0; }
    /** Сколько звуков перезарядки ещё звучит. */
    int32 NumReloadVoices() const;
    /** 1 сразу после переключения, 0 — готово к стрельбе. */
    float GetEquipLeft() const { return EquipLeft > 0 ? EquipLeft / FMath::Max(.01f, EquipFull) : 0; }
    /** Прежнее оружие ещё в руке и едет на место: 0–1; доставание нового: 0–1. */
    bool IsStowing() const { return EquipLeft > DrawFull; }
    float GetStow() const { return IsStowing() ? 1 - (EquipLeft - DrawFull) / FMath::Max(.01f, EquipFull - DrawFull) : 0; }
    float GetDrawTime() const { return DrawFull; }
    /** Во сколько раз быстрее достаёт и убирает: зажат огонь или прицел. */
    float GetHaste() const
    {
        // Короткое движение и так быстрое: ускоренное вровень с длинным, оно рвало бы руку с места.
        const float Long = IsStowing() ? EquipFull - DrawFull : DrawFull;
        return bAim || bTrigger ? FMath::GetMappedRangeValueClamped(FVector2f(.4f, .7f), FVector2f(1.3f, 1.6f), Long) : 1;
    }
    float GetDraw() const { return IsStowing() ? 0 : DrawFull > 0 ? 1 - FMath::Clamp(EquipLeft / DrawFull, 0.f, 1.f) : 1; }
    /** Откуда достают то, что сейчас в кисти, и куда его уберут. Pack — из рюкзака. */
    EObolonWeaponPlace GetHandPlace() const { return HandPlace; }
    /** Затвор после выстрела: 0 — закрыт, 1 — в крайнем заднем положении. */
    float GetCycle() const;
    /** 0–1 от начала ручной перезарядки затвора, 0 — не идёт. */
    float GetHandCycle() const;
    /** Текущий разброс, градусы. */
    float GetSpread() const;
    float GetTimeSinceShot() const;
    const FObolonHitMark& GetHitMark() const { return HitMark; }
    /** Отметка попадания от ножа, кулака и гранаты. */
    void MarkHit(bool bHead, bool bKill);
    int32 GetShotCount() const { return ShotCount; }
    /** Износ того, что в руках. */
    void SpendDurability(float Points);
    /** Для сохранения: что было в руках. */
    void Refresh();

    FSimpleMulticastDelegate OnShot, OnEquipped, OnChanged;

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;

private:
    void StartFire();
    void Fire();
    void Shoot();
    bool MustRaise() const;
    void UpdateRecoil(float Dt);
    void UpdateReload(float Before);
    void Play(USoundBase* Sound, float Volume = 1) const;
    void Swap(int32 Index, UObolonWeapon* Special);
    void ShowHand();
    void BagChanged();
    FObolonWeaponInstance* Item();

    UPROPERTY() TObjectPtr<UObolonInventory> Bag;
    UPROPERTY() TObjectPtr<UObolonInventory> Own;
    UPROPERTY() TObjectPtr<UObolonWeapon> Special;
    UPROPERTY() TObjectPtr<UObolonWeapon> HandWeapon;
    UPROPERTY() TObjectPtr<UObolonStatusEffectComponent> Effects;
    UPROPERTY() TObjectPtr<USoundBase> HitSound;
    UPROPERTY() TObjectPtr<USoundBase> HeadSound;
    FObolonWeaponRuntimeStats Runtime;
    FObolonWeaponInstance Hand;
    EObolonWeaponPlace HandPlace = EObolonWeaponPlace::Pack;
    FGuid InHand, Before;
    FDelegateHandle BagHandle;
    TSet<FName> Blocks, Stows;
    FGuid Stowed;
    UPROPERTY() TObjectPtr<UObolonWeapon> StowedSpecial;
    int32 Current = INDEX_NONE, ShotCount = 0, LastRecord = 0;
    bool bTrigger = false, bAim = false, bInBag = false;
    float ReloadLeft = 0, ReloadFull = 1, EquipLeft = 0, EquipFull = 1, DrawFull = 1, EquipWait = 0, AimAlpha = 0, ShotSpread = 0, BodySpread = 0;
    float RaiseWait = -1; // сколько выстрел ждёт поднятый ствол, меньше нуля — не ждёт
    float KickUp = 0, KickSide = 0, KickDebt = 0, LastPitch = 0;
    double NextShot = 0, LastShot = -100;
    /** Звуки перезарядки: их можно оборвать. */
    void Voice(USoundBase* Sound, float Volume = 1, float Pitch = 0);
    void Hush();
    UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> Voices;
    float LoadPitch = 0;
    bool bWholeLoad = false;
    FObolonHitMark HitMark;
    FTimerHandle FireTimer;
};

/**
 * Оружие или предмет на земле. Новое оружие (Weapon) подбирается касанием: если такое уже есть, даёт патроны.
 * Чей-то экземпляр (Item) — выброшенный или найденный — берётся кнопкой E со всеми патронами, модификациями и износом.
 */
UCLASS()
class OBOLON_API AObolonPickup : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonPickup();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonWeapon> Weapon;
    /** Патронов тому, у кого это оружие уже есть. 0 — один магазин. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 Rounds = 0;
    /** Через сколько секунд появится снова. 0 — больше не появится. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) float RespawnTime = 20;
    /** Конкретный экземпляр. Важнее Weapon. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FObolonWeaponInstance Item;
    /** Предмет экипировки: GearID из /Game/Weapons/Gear. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName GearID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float GearShare = 1;
    /** Содержимое брошенного рюкзака, куртки или разгрузки: подбирается вместе с ними. */
    UPROPERTY(Transient) TArray<FObolonPacked> Inside;
    /** Выброшен игроком: сохраняется вместе с игрой, а не с ячейкой. */
    bool bDropped = false;
    /** Кладёт экземпляр на землю перед Who. */
    static AObolonPickup* Drop(const AActor* Who, const FObolonWeaponInstance& Item);
    static AObolonPickup* DropGear(const AActor* Who, const FObolonGearItem& Gear);
    static AObolonPickup* DropItem(const AActor* Who, FName ItemID, int32 Count);
    /** Кладёт точно сюда: загрузка игры. */
    static AObolonPickup* Lay(UWorld* World, const FTransform& At, const FObolonPacked& What, const TArray<FObolonPacked>& Inside);
    /** Что здесь лежит, для сохранения. */
    FObolonPacked Describe() const;
    /** Предмет из DA_Items вместо оружия: лежит на месте, берётся кнопкой E, больше не появляется. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=1)) int32 Count = 1;

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    virtual FVector GetInteractionPoint(const FVector& Hit) const override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float Dt) override;
    virtual void NotifyActorBeginOverlap(AActor* Other) override;

protected:
    virtual void BeginPlay() override;

private:
    void Return();
    void Lay();
    void ShowThing(UStaticMesh* Mesh);
    FGuid GearInstance;
    bool IsHandTaken() const { return !ItemId.IsNone() || Item.IsValid() || !GearID.IsNone(); }
    UPROPERTY() TObjectPtr<USphereComponent> Trigger;
    UPROPERTY() TObjectPtr<UObolonWeaponDisplayComponent> Model;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Thing;
    int32 First = 1;
};
