#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "ObolonDummy.h"
#include "ObolonWorldTypes.h"
#include "ObolonWeapon.generated.h"

class UStaticMeshComponent;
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

    /** Собирает модель под Parent. Прежние детали удаляет. */
    static void Build(USceneComponent* Parent, const TArray<FObolonPart>& Parts);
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
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> FireSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ReloadSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> EmptySound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> EquipSound;

    float GetInterval() const { return 60 / RoundsPerMinute; }
};

USTRUCT()
struct FObolonSlot
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UObolonWeapon> Weapon;
    UPROPERTY() int32 Ammo = 0;
    UPROPERTY() int32 Reserve = 0;
};

/** Что известно о последнем попадании по живой цели. Из этого HUD рисует отметку. */
struct FObolonHitMark
{
    double Time = -100;
    bool bHead = false, bKill = false;
};

/** Арсенал: слоты, огонь, перезарядка, разброс и отдача. Вешается на любого Pawn, врагам подойдёт тот же. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonArsenal : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonArsenal();

    UPROPERTY(EditAnywhere, Category="Obolon") TArray<TSoftObjectPtr<UObolonWeapon>> StartWeapons;
    /** Откуда летит трассер. Без него — из точки рядом с глазами. */
    UPROPERTY() TObjectPtr<USceneComponent> MuzzlePoint;

    void SetTrigger(bool bDown);
    void SetAim(bool bDown) { bAim = bDown; }
    /** true, если перезарядка идёт или началась. */
    bool Reload();
    void Equip(int32 Index);
    void Cycle(int32 Step);
    /** Новое оружие или патроны к уже имеющемуся. false, если брать нечего. */
    bool Give(UObolonWeapon* Weapon, int32 Rounds);

    UObolonWeapon* GetWeapon() const { return Slots.IsValidIndex(Current) ? Slots[Current].Weapon : nullptr; }
    const TArray<FObolonSlot>& GetSlots() const { return Slots; }
    int32 GetCurrent() const { return Current; }
    int32 GetAmmo() const { return Slots.IsValidIndex(Current) ? Slots[Current].Ammo : 0; }
    int32 GetReserve() const { return Slots.IsValidIndex(Current) ? Slots[Current].Reserve : 0; }
    /**
     * Куда попадёт пуля: направление и дальность задаёт луч взгляда Dir, а летит она из ствола, поэтому ближнее укрытие её ловит.
     * false — ни во что. bFromMuzzle false — ствол уже за преградой или цель ближе его конца: путь мерился от груди.
     */
    bool TraceShot(const FVector& Dir, FHitResult& Hit, FVector& End, bool& bFromMuzzle) const;
    bool IsTriggerDown() const { return bTrigger; }
    bool WantsAim() const { return bAim; }
    bool IsAiming() const { return bAim && GetWeapon() && ReloadLeft <= 0 && EquipLeft <= 0; }
    float GetAimAlpha() const { return AimAlpha; }
    /** Прицел смотрит на лошадь: огонь запрещён. */
    bool IsFireBarred() const;
    bool IsReloading() const { return ReloadLeft > 0; }
    /** 0..1, вне перезарядки 0. */
    float GetReloadProgress() const { return ReloadLeft > 0 ? 1 - ReloadLeft / GetWeapon()->ReloadTime : 0; }
    /** 1 сразу после переключения, 0 — готово к стрельбе. */
    float GetEquipLeft() const { return EquipLeft > 0 ? EquipLeft / GetWeapon()->EquipTime : 0; }
    /** Текущий разброс, градусы. */
    float GetSpread() const;
    float GetTimeSinceShot() const;
    const FObolonHitMark& GetHitMark() const { return HitMark; }
    int32 GetShotCount() const { return ShotCount; }

    FSimpleMulticastDelegate OnShot, OnEquipped;

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;

private:
    void StartFire();
    void Fire();
    void Shoot();
    void UpdateRecoil(float Dt);
    void Play(USoundBase* Sound, float Volume = 1) const;

    UPROPERTY() TArray<FObolonSlot> Slots;
    UPROPERTY() TObjectPtr<USoundBase> HitSound;
    UPROPERTY() TObjectPtr<USoundBase> HeadSound;
    int32 Current = INDEX_NONE, ShotCount = 0;
    bool bTrigger = false, bAim = false;
    float ReloadLeft = 0, EquipLeft = 0, AimAlpha = 0, ShotSpread = 0, BodySpread = 0;
    float KickUp = 0, KickSide = 0, KickDebt = 0, LastPitch = 0;
    double NextShot = 0, LastShot = -100;
    FObolonHitMark HitMark;
    FTimerHandle FireTimer;
};

/** Оружие на земле. Подбирается касанием: если такое уже есть, даёт патроны. */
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
    UPROPERTY() TObjectPtr<USphereComponent> Trigger;
    UPROPERTY() TObjectPtr<USceneComponent> Model;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Thing;
    int32 First = 1;
};
