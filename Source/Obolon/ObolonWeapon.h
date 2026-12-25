#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "ObolonCombat.h"
#include "ObolonDummy.h"
#include "ObolonWorldTypes.h"
#include "ObolonWeapon.generated.h"

class UAudioComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class USoundBase;
class USphereComponent;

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

    /** Собирает модель под Parent. Прежние детали удаляет, если не bKeep. */
    static void Build(USceneComponent* Parent, const TArray<FObolonPart>& Parts, bool bKeep = false, const FVector& At = FVector::ZeroVector);
};

/** Вид оружия: общие значения, совместимость модификаций, хват. */
UENUM(BlueprintType)
enum class EObolonWeaponClass : uint8 { Automatic, Pistol, Shotgun, Rifle, Explosive, Melee };

/** Что делает кнопка огня. */
UENUM(BlueprintType)
enum class EObolonAttack : uint8 { Shot, Melee, Throw, Place };

/** Как держат: поза рук в ObolonRider. */
UENUM(BlueprintType)
enum class EObolonHold : uint8 { Shoulder, Pistol, Knife, Fists, Throw };

/** Чем занята левая рука при перезарядке. */
UENUM(BlueprintType)
enum class EObolonReload : uint8 { Magazine, PistolMagazine, Revolver, Clip, Shells, None };

UENUM(BlueprintType)
enum class EObolonRarity : uint8 { Common, Uncommon, Rare, Unique };

/** Место модификации на оружии. */
UENUM(BlueprintType)
enum class EObolonModSlot : uint8 { Sight, Muzzle, Magazine, Grip, Barrel, Tuning };

/** Звук в свою секунду действия: доля от 0 до 1. */
USTRUCT(BlueprintType)
struct FObolonCue
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue", meta=(ClampMin=0, ClampMax=1)) float At = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue") TObjectPtr<USoundBase> Sound;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue") float Volume = 1;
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
    /** Предмет из DA_Items: так оружие лежит в сумке, в хранилище и у торговца. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") EObolonWeaponClass Category = EObolonWeaponClass::Automatic;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") EObolonAttack Attack = EObolonAttack::Shot;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") EObolonRarity Rarity = EObolonRarity::Common;
    /** Килограммы и длина в сантиметрах. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=0)) float Mass = 3.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=1)) float Length = 85;
    /** Какие модификации сюда встают. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") TArray<EObolonModSlot> ModSlots;
    /** Насколько экземпляры отличаются друг от друга: 0,05 — разброс и отдача ±5 %. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=0, ClampMax=0.3)) float Variance = 0;
    /** Износ за одну атаку: 0,001 — тысяча атак до нуля. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=0, ClampMax=1)) float WearPerAttack = 0;
    /** Во сколько раз прибавится разброс и какая доля урона уйдёт у полностью изношенного. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=0)) float WearSpread = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin=0, ClampMax=0.9)) float WearDamage = 0;

    // Урон
    /** За одну пулю или дробину. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0)) float Damage = 20;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=1)) float HeadMultiplier = 2;
    /** Дробин в одном выстреле. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=1, ClampMax=32)) int32 Pellets = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=50)) float Range = 20000;
    /** Кровотечение после раны. Шанс 0 — не бывает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage") FObolonBleed Bleed;

    // Ближний бой: Range — докуда достаёт, RoundsPerMinute — взмахов в минуту.
    /** Доли взмаха, между которыми удар ранит. У гранаты HitFrom — миг броска. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee", meta=(ClampMin=0, ClampMax=1)) float HitFrom = .3f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee", meta=(ClampMin=0, ClampMax=1)) float HitTo = .55f;
    /** Радиус удара, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee", meta=(ClampMin=1)) float HitRadius = 14;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee") EObolonHarm Harm = EObolonHarm::Bullet;

    // Гранаты и заряды: Damage — в середине взрыва.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Blast", meta=(ClampMin=0.1)) float Fuse = 3;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Blast", meta=(ClampMin=0)) float BlastInner = 150;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Blast", meta=(ClampMin=1)) float BlastRadius = 600;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Blast", meta=(ClampMin=0)) float ThrowSpeed = 1300;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Blast") TObjectPtr<USoundBase> BlastSound;

    // Стрельба
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(ClampMin=1)) float RoundsPerMinute = 600;
    /** Стреляет, пока нажата кнопка. Иначе один выстрел на нажатие. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire") bool bAutomatic = true;

    // Патроны
    /** Предмет-патрон из DA_Items. Подходит только оружию с тем же именем. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo") FName AmmoType;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=1)) int32 MagazineSize = 30;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0)) int32 StartReserve = 120;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0)) int32 MaxReserve = 240;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0.1)) float ReloadTime = 1.8f;
    /** Сколько секунд достаётся после переключения. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ammo", meta=(ClampMin=0)) float EquipTime = 0.4f;

    // Разброс: половина угла конуса, градусы.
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
    /** Готовая модель. Если задана, фигуры Parts не строятся. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TObjectPtr<UStaticMesh> Model;
    /** Место модели относительно ладони: X вдоль ствола, Z вверх, ноль — середина рукояти. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FTransform ModelAt;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") EObolonHold Hold = EObolonHold::Shoulder;
    /** За что держится левая рука, от рукояти. Ноль — середина ствола. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector ForePoint = FVector::ZeroVector;
    /** Короткое оружие держат и наводят одной рукой, левая нужна только для перезарядки. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bOneHanded = false;
    /** Точка левой руки при перезарядке: горловина магазина, барабан, окно обоймы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector LoadPoint = FVector(12, 0, -13);
    /** Прицельная линия над рукоятью. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector SightPoint = FVector(0, 0, 9);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") EObolonReload ReloadKind = EObolonReload::Magazine;
    /** Гильза вылетает из затвора при выстреле. Длина в см, 0 — не вылетает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin=0)) float CasingSize = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector CasingPoint = FVector(8, 2, 5);
    /** Дым у дула, см. 0 — без дыма. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin=0)) float SmokeSize = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<FObolonPart> Parts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector Muzzle = FVector(58, 0, 3);
    // Три следующих числа остались от вида из глаз и сейчас не читаются: оружие лежит в руках (ObolonRider::Carry), линию прицела задаёт SightPoint. Файлы их хранят.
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
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> FireSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ReloadSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> EmptySound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> EquipSound;
    /** Вариации выстрела вместо FireSound: каждый раз одна, не та же самую подряд. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TArray<TObjectPtr<USoundBase>> FireSounds;
    /** Громкость выстрела: выравнивает записи между собой. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0)) float FireVolume = 1;
    /** Звуки фаз перезарядки. Если заданы, ReloadSound не играет: щелчки не дублируются. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TArray<FObolonCue> ReloadCues;
    /** Звуки между выстрелами: затвор, помпа. Доля от паузы между выстрелами. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TArray<FObolonCue> CycleCues;

    /** Какие новые поля генератор уже заполнил. Настройки, сделанные руками, он не трогает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", AdvancedDisplay) int32 DataVersion = 0;

    float GetInterval() const { return 60 / RoundsPerMinute; }
    bool UsesAmmo() const { return Attack != EObolonAttack::Melee; }
    /** Собирает модель под Parent. */
    void Show(USceneComponent* Parent, const struct FObolonSlot* Slot = nullptr) const;
};

/** Поправки одного экземпляра. Единица — как в файле настроек. */
USTRUCT(BlueprintType)
struct FObolonTweak
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Tweak") float Spread = 1;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Tweak") float Recoil = 1;
};

/** Экземпляр оружия. Файл настроек у одинаковых моделей общий, всё остальное — своё. */
USTRUCT()
struct OBOLON_API FObolonSlot
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UObolonWeapon> Weapon;
    UPROPERTY() int32 Ammo = 0;
    UPROPERTY() int32 Reserve = 0;
    /** Постоянный номер: переживает смену, смерть и сохранение. */
    UPROPERTY() FGuid Id;
    /** 1 — новое, 0 — изношено. */
    UPROPERTY() float Condition = 1;
    UPROPERTY() TMap<EObolonModSlot, FName> Mods;
    UPROPERTY() FObolonTweak Tweak;

    /** Новый экземпляр с полным магазином и своими поправками. */
    static FObolonSlot Make(UObolonWeapon* Weapon, int32 Reserve);
};

/** Итоговые числа: файл → поправки экземпляра → модификации → износ → пределы. Их видят и стрельба, и HUD, и камера, и анимация. */
struct OBOLON_API FObolonGunStats
{
    float Damage = 0, HeadMultiplier = 1, Range = 100, RoundsPerMinute = 60, ReloadTime = 1, EquipTime = 0;
    float BaseSpread = 0, SpreadPerShot = 0, MaxShotSpread = 0, MoveSpread = 0, AirSpread = 0, AimMultiplier = 1;
    float RecoilUp = 0, RecoilSide = 0, AimFOV = 60, AimSpeed = 300, AimTime = .2f, KickBack = 0, FlashSize = 1, Loudness = 1, ExtraLength = 0;
    int32 MagazineSize = 1;
    bool bSilenced = false;
    float GetInterval() const { return 60 / RoundsPerMinute; }
    static FObolonGunStats Of(const FObolonSlot& Slot);
};

/** Что известно о последнем попадании по живой цели. Из этого HUD рисует отметку. */
struct FObolonHitMark
{
    double Time = -100;
    bool bHead = false, bKill = false;
};

/** Арсенал: экземпляры оружия, огонь, удары, броски, перезарядка, разброс и отдача. Вешается на любого Pawn, врагам подойдёт тот же. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonArsenal : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonArsenal();

    UPROPERTY(EditAnywhere, Category="Obolon") TArray<TSoftObjectPtr<UObolonWeapon>> StartWeapons;
    /** Кулаки: есть всегда, места в списке не занимают. */
    UPROPERTY(EditAnywhere, Category="Obolon") TSoftObjectPtr<UObolonWeapon> FistsWeapon;
    /** Откуда летит трассер. Без него — из точки рядом с глазами. */
    UPROPERTY() TObjectPtr<USceneComponent> MuzzlePoint;

    void SetTrigger(bool bDown);
    void SetAim(bool bDown) { bAim = bDown; }
    /** true, если перезарядка идёт или началась. */
    bool Reload();
    void Equip(int32 Index);
    void Cycle(int32 Step);
    /** Убрать оружие и драться руками; ещё раз — вернуть оружие. */
    void SetBare(bool bOn);
    bool IsBare() const { return bBare; }
    /** Новое оружие или патроны к уже имеющемуся. false, если брать нечего. */
    bool Give(UObolonWeapon* Weapon, int32 Rounds);
    /** Именно этот экземпляр, даже если такая модель уже есть. false — он уже здесь. */
    bool AddInstance(const FObolonSlot& Slot, bool bEquip = true);
    /** Убирает экземпляр из рук. */
    bool RemoveInstance(const FGuid& Id, FObolonSlot& Out);
    int32 FindInstance(const FGuid& Id) const { return Slots.IndexOfByPredicate([&Id](const FObolonSlot& S) { return S.Id == Id; }); }
    /** Патроны этого типа к оружию в руках. Возвращает, сколько взято: чужой калибр — ноль. */
    int32 AddAmmo(FName Type, int32 Count);
    /**
     * Ставит модификацию (None — снимает) в оружие в руках. Old — что стояло. Spill — патроны, которым не нашлось места в запасе.
     * MaxSpill — сколько таких патронов готов принять тот, кто зовёт. false — ничего не изменилось, Why говорит почему.
     */
    bool SetMod(EObolonModSlot Place, FName Mod, int32 MaxSpill, FName& Old, int32& Spill, FString& Why);
    /** Остановить всё: спуск, прицел, перезарядку, взмах. Смерть и пересадка. */
    void Halt();
    /** Все экземпляры разом: возрождение и загрузка. */
    void SetSlots(const TArray<FObolonSlot>& In, int32 Index, bool bInBare);

    UObolonWeapon* GetWeapon() const { return GetSlot() ? GetSlot()->Weapon : nullptr; }
    const TArray<FObolonSlot>& GetSlots() const { return Slots; }
    /** Экземпляр в руках, в том числе кулаки. */
    const FObolonSlot* GetSlot() const { return bBare ? (Fists.Weapon ? &Fists : nullptr) : Slots.IsValidIndex(Current) ? &Slots[Current] : nullptr; }
    /** Итоговые числа оружия в руках. */
    const FObolonGunStats& GetStats() const { return Now; }
    int32 GetCurrent() const { return Current; }
    int32 GetAmmo() const { return GetSlot() ? GetSlot()->Ammo : 0; }
    int32 GetReserve() const { return GetSlot() ? GetSlot()->Reserve : 0; }
    /**
     * Куда попадёт пуля: направление и дальность задаёт луч взгляда Dir, а летит она из ствола, поэтому ближнее укрытие её ловит.
     * false — ни во что. bFromMuzzle false — ствол уже за преградой или цель ближе его конца: путь мерился от груди.
     */
    bool TraceShot(const FVector& Dir, FHitResult& Hit, FVector& End, bool& bFromMuzzle) const;
    bool IsTriggerDown() const { return bTrigger; }
    bool WantsAim() const { return bAim; }
    bool IsAiming() const { return bAim && GetWeapon() && GetWeapon()->Attack == EObolonAttack::Shot && ReloadLeft <= 0 && EquipLeft <= 0; }
    float GetAimAlpha() const { return AimAlpha; }
    /** Прицел смотрит на лошадь: огонь запрещён. */
    bool IsFireBarred() const;
    bool IsReloading() const { return ReloadLeft > 0; }
    /** 0..1, вне перезарядки 0. */
    float GetReloadProgress() const { return ReloadLeft > 0 ? 1 - ReloadLeft / Now.ReloadTime : 0; }
    /** 1 сразу после переключения, 0 — готово к стрельбе. */
    float GetEquipLeft() const { return EquipLeft > 0 && Now.EquipTime > 0 ? EquipLeft / Now.EquipTime : 0; }
    /** Удар или бросок: 0..1, вне его меньше нуля. */
    float GetSwing() const { return SwingLeft > 0 ? 1 - SwingLeft / Now.GetInterval() : -1; }
    /** Пауза между выстрелами, пока работает затвор или помпа: 0..1. Вне её и у остального оружия меньше нуля. */
    float GetCycle() const;
    /** Сколько раз менялось то, что в руках. */
    int32 GetTakeCount() const { return TakeCount; }
    /** Выстрел уже решён и ждёт пару кадров, пока ствол поднимется. */
    bool IsRaising() const { return RaiseWait >= 0; }
    /** Который по счёту взмах: удары чередуются. */
    int32 GetSwingCount() const { return SwingCount; }
    /** Текущий разброс, градусы. */
    float GetSpread() const;
    float GetTimeSinceShot() const;
    const FObolonHitMark& GetHitMark() const { return HitMark; }
    int32 GetShotCount() const { return ShotCount; }

    FSimpleMulticastDelegate OnShot, OnEquipped;

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    FObolonSlot* Slot() { return const_cast<FObolonSlot*>(GetSlot()); }
    void StartFire();
    void Fire();
    void Shoot();
    bool MustRaise() const;
    void StartSwing();
    void RunSwing(float Dt);
    void Cut();
    bool Release();
    void Wear();
    void Take();
    void CancelReload();
    void RunCues(const TArray<FObolonCue>& Cues, float From, float To);
    void Mark(const FObolonWound& Wound, bool bNew);
    void UpdateRecoil(float Dt);
    UAudioComponent* Play(USoundBase* Sound, float Volume = 1) const;

    UPROPERTY() TArray<FObolonSlot> Slots;
    UPROPERTY() FObolonSlot Fists;
    UPROPERTY() TObjectPtr<const UDataAsset> Gear; // держит DA_Gear в памяти
    UPROPERTY() TObjectPtr<USoundBase> HitSound;
    UPROPERTY() TObjectPtr<USoundBase> HeadSound;
    /** Звуки начатой перезарядки: при отмене замолкают. */
    UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> ReloadVoices;
    FObolonGunStats Now;
    int32 Current = INDEX_NONE, ShotCount = 0, SwingCount = 0, TakeCount = 0, LastFire = -1;
    bool bTrigger = false, bAim = false, bBare = false, bReleased = false, bWallHit = false;
    float ReloadLeft = 0, EquipLeft = 0, SwingLeft = 0, CycleAt = 1, AimAlpha = 0, ShotSpread = 0, BodySpread = 0;
    float RaiseWait = -1; // сколько выстрел ждёт поднятый ствол
    float KickUp = 0, KickSide = 0, KickDebt = 0, LastPitch = 0;
    double NextShot = 0, LastShot = -100;
    TSet<TWeakObjectPtr<AActor>> Struck; // кого этот взмах уже задел
    FObolonHitMark HitMark;
    FTimerHandle FireTimer;
};

/** Оружие на земле. Подбирается касанием: если такое уже есть, даёт патроны. С экземпляром (SetInstance) отдаёт именно его и ровно один раз. */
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
    /** Предмет из DA_Items вместо оружия: лежит на месте, берётся кнопкой E, больше не появляется. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=1)) int32 Count = 1;

    /** Кладёт сюда экземпляр. bInDropped — его бросил игрок: на ходу не прилипает, берётся кнопкой. */
    void SetInstance(const FObolonSlot& Slot, bool bInDropped);
    /** Кладёт брошенный экземпляр в мир. */
    static AObolonPickup* Put(UWorld* World, const FObolonSlot& Slot, const FTransform& At);
    const FObolonSlot* GetInstance() const { return bInstance ? &Instance : nullptr; }
    bool IsDropped() const { return bDropped; }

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
    void ShowModel();
    bool TakeInstance(AActor* User);
    UPROPERTY() FObolonSlot Instance;
    bool bInstance = false, bDropped = false, bTaken = false;
    UPROPERTY() TObjectPtr<USphereComponent> Trigger;
    UPROPERTY() TObjectPtr<USceneComponent> Model;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Thing;
    int32 First = 1;
};
