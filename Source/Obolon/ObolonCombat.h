#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "ObolonCombat.generated.h"

class AController;
class UDamageType;
class UObolonStats;

/** Куда пришёлся удар. None — зоны нет: взрывная волна, падение, яд. */
UENUM(BlueprintType)
enum class EObolonZone : uint8 { None, Torso, Head, Arm, Leg };

/** Чем ранят. Броня защищает от каждого вида по-своему. */
UENUM(BlueprintType)
enum class EObolonHarm : uint8 { Plain, Bullet, Blade, Blunt, Blast };

/** Кровотечение: шанс после раны, раз в сколько секунд, сколько за раз и как долго. */
USTRUCT(BlueprintType)
struct FObolonBleed
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bleed", meta=(ClampMin=0, ClampMax=1)) float Chance = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bleed", meta=(ClampMin=0.1)) float Period = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bleed", meta=(ClampMin=0)) float Damage = 2;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bleed", meta=(ClampMin=0)) float Duration = 10;
    int32 GetTicks() const { return FMath::Max(0, FMath::FloorToInt32(Duration / FMath::Max(.1f, Period) + .001f)); }
};

/** Один удар: всё, что о нём знает оружие. Передаётся явно, поэтому смена оружия в полёте ничего не меняет. */
struct FObolonStrike
{
    float Base = 0, HeadMultiplier = 1;
    EObolonHarm Harm = EObolonHarm::Plain;
    /** false — у удара нет зоны. */
    bool bZoned = true;
    FVector Dir = FVector::ForwardVector;
    FHitResult Hit;
    FObolonBleed Bleed;
};

/** Чем удар кончился. Один ответ на всех: HUD, звук, реакция, проверки. */
struct FObolonWound
{
    EObolonZone Zone = EObolonZone::None;
    EObolonHarm Harm = EObolonHarm::Plain;
    float Base = 0, Absorbed = 0;
    /** На сколько на самом деле убыло здоровье. */
    float Lost = 0;
    /** Цель была жива; этот удар её убил; началось кровотечение. */
    bool bAlive = false, bKill = false, bBled = false;
    FVector Dir = FVector::ForwardVector, Point = FVector::ZeroVector;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FObolonWounded, const FObolonWound&);

/**
 * Единственный вход урона: зона, защита, итог — и один раз в UObolonStats.
 * Слушает обычные события UE (ApplyDamage, ApplyPointDamage, ApplyRadialDamage), поэтому работает на любом акторе со Stats.
 * Урон = Base × зона × (1 − защита). Спад взрыва считает тот, кто взрывает, или сам UE — второй раз его здесь нет.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonCombatComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonCombatComponent();

    /** Имена костей без учёта регистра. Сначала кость, потом тег компонента, иначе туловище. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TMap<FName, EObolonZone> Bones;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TMap<FName, EObolonZone> Tags;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones", meta=(ClampMin=0)) float ArmMultiplier = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones", meta=(ClampMin=0)) float LegMultiplier = .75f;
    /** Для чужого ApplyPointDamage: множителя головы он не передаёт. Наше оружие передаёт свой. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones", meta=(ClampMin=1)) float HeadMultiplier = 2;

    /** Бьёт цель. Работает и по актору, у которого есть только Stats. */
    static FObolonWound Strike(AActor* Target, const FObolonStrike& S, AController* By, AActor* Causer);
    EObolonZone ZoneOf(FName Bone, const UPrimitiveComponent* Part) const;
    static float ZoneMultiplier(const UObolonCombatComponent& Table, EObolonZone Zone, float Head);
    /** Потеря здоровья мимо зон и брони: кровь, падение, консоль. Реакции на попадание нет. Возвращает, сколько убыло. */
    float Drain(float Amount);

    const FObolonWound& GetLast() const { return Last; }
    /** Секунда мира последнего удара. */
    double GetLastTime() const { return LastTime; }
    FObolonWounded OnWounded;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION() void OnPoint(AActor* Damaged, float Damage, AController* By, FVector Location, UPrimitiveComponent* Part, FName Bone, FVector From, const UDamageType* Type, AActor* Causer);
    UFUNCTION() void OnRadial(AActor* Damaged, float Damage, const UDamageType* Type, FVector Origin, const FHitResult& Hit, AController* By, AActor* Causer);
    UFUNCTION() void OnAny(AActor* Damaged, float Damage, const UDamageType* Type, AController* By, AActor* Causer);
    void Apply(const FObolonStrike& S);

    TOptional<FObolonStrike> Next; // удар, о котором уже известно всё, кроме итога
    bool bOwn = false;             // его прислало наше оружие
    FObolonWound Last;
    double LastTime = -100;
};

UENUM(BlueprintType)
enum class EObolonWear : uint8 { Vest, Helmet };

/** Броня: предмет, место на теле, что закрывает и какую долю урона каждого вида гасит. */
USTRUCT(BlueprintType)
struct FObolonArmor
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor") EObolonWear Place = EObolonWear::Vest;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor") TArray<EObolonZone> Covers;
    /** 0 — не держит, 1 — держит всё. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor") TMap<EObolonHarm, float> Protection;
    /** Доля обычной скорости. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor", meta=(ClampMin=0.3, ClampMax=1)) float Speed = 1;
};

/** Что надето. На одном месте — одна вещь, поэтому защита не складывается сама с собой. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonEquipmentComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonEquipmentComponent();
    /** Надевает. Возвращает предмет, который был на этом месте. */
    FName Wear(const FObolonArmor& Armor);
    /** Снимает. Возвращает предмет или None. */
    FName TakeOff(EObolonWear Place);
    void Clear() { Worn.Reset(); }
    const TMap<EObolonWear, FObolonArmor>& GetWorn() const { return Worn; }
    TArray<FName> GetItems() const;
    /** 0..1. Волна взрыва без зоны бьёт в туловище. */
    float GetProtection(EObolonZone Zone, EObolonHarm Harm) const;
    float GetSpeed() const;
private:
    UPROPERTY() TMap<EObolonWear, FObolonArmor> Worn;
};

/** Кровотечение по таймеру. Второе ранение продлевает то же самое, а не добавляет новое. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonStatusEffectComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonStatusEffectComponent();
    void Bleed(const FObolonBleed& How);
    /** Из сохранения: сколько раз ещё капнет. */
    void Resume(const FObolonBleed& How, int32 Ticks);
    /** Бинт. false — кровь и не шла. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Stop();
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsBleeding() const { return Left > 0; }
    int32 GetTicksLeft() const { return Left; }
    /** Секунд до конца. */
    float GetTimeLeft() const;
    const FObolonBleed& GetBleed() const { return Now; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UFUNCTION() void HandleDeath() { Stop(); }
    void Drip();
    FObolonBleed Now;
    int32 Left = 0;
    FTimerHandle Timer;
};

namespace ObolonText
{
    OBOLON_API FString Zone(EObolonZone Z);
}
