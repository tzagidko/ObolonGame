#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "Engine/HitResult.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonCombat.generated.h"

class AController;
class UDamageType;
class UObolonEquipmentComponent;
class UObolonRiderFigure;
class UObolonStats;
class UObolonStatusEffectComponent;

/**
 * Урон. Путь один и тот же для пули, ножа, кулака, взрыва и кровотечения:
 *   оружие -> ObolonCombat::Deliver -> AActor::TakeDamage -> UObolonCombatComponent -> броня -> UObolonStats.
 * Оружие передаёт только базовый урон. Зону, множители и броню считает цель, поэтому дважды их применить негде.
 * Описание: Docs/Combat/DamageSystem.md, Docs/Combat/HitZones.md.
 */
UENUM(BlueprintType)
enum class EObolonHitZone : uint8 { Head, Neck, Chest, Abdomen, Pelvis, LeftArm, RightArm, LeftLeg, RightLeg, Hands, Feet, Unknown };

/** Вид игрового урона: от него зависит, сколько удержит броня и что останется после попадания. */
UENUM(BlueprintType)
enum class EObolonDamageKind : uint8 { Bullet, Pellet, Blade, Blunt, Blast, Fall, Bleeding, Other,
    /** Ровно столько, сколько задано: ни броня, ни зона, ни блок, ни последствия. Сигарета. */
    Fixed };

/** Капсула тела для моделей без Physics Asset: от кости Bone до кости Next или до точки Tip. Смещения — в осях исходной позы, см. */
USTRUCT(BlueprintType)
struct FObolonHitBody
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Bone;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Next;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector Shift = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector Tip = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Radius = 8;
    /** Насколько круглый конец выступает за Next, см. Меньше радиуса — конец срезан плоскостью: иначе грудь закрывала бы шею до подбородка. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Cap = 1000;
};

/**
 * Зоны попадания одной модели: кость -> зона, тег компонента -> зона, множители урона.
 * Без файла работают значения по умолчанию — они под SK_Rider. Для другой модели: новый Data Asset этого класса в UObolonCombatComponent::Zones.
 */
UCLASS(BlueprintType)
class OBOLON_API UObolonHitZones : public UDataAsset
{
    GENERATED_BODY()
public:
    UObolonHitZones();
    /** Имя кости, как его отдаёт Physics Asset. Не нашлась — берётся ближайшая по имени из таблицы: hand_l_extra -> hand_l. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TMap<FName, EObolonHitZone> Bones;
    /** Тег компонента: простая мишень помечает голову тегом Head. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TMap<FName, EObolonHitZone> Tags;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TMap<EObolonHitZone, float> Multipliers;
    /** Чем проверяется попадание в модель без Physics Asset. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TArray<FObolonHitBody> Bodies;

    EObolonHitZone Find(const FHitResult& Hit) const;
    EObolonHitZone FindBone(FName Bone) const;
    float GetMultiplier(EObolonHitZone Zone) const { const float* M = Multipliers.Find(Zone); return M ? *M : 1; }
    /** Луч или шар против тела фигуры в её нынешней позе. */
    bool Trace(const UObolonRiderFigure& Figure, const FVector& A, const FVector& B, float Radius, FHitResult& Hit) const;
    /** /Game/Weapons/Data/DA_HitZones_Rider, а если файла нет — значения по умолчанию. */
    static const UObolonHitZones* GetDefaultZones();
};

/** Одно событие урона: то, что знает нападающий. */
USTRUCT(BlueprintType)
struct FObolonStrike
{
    GENERATED_BODY()
    /** Базовый урон: без зон и брони. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float Damage = 0;
    UPROPERTY(BlueprintReadWrite, Category="Obolon") EObolonDamageKind Kind = EObolonDamageKind::Other;
    /** Множитель головы у этого оружия. 0 — из таблицы зон. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float HeadMultiplier = 0;
    /** Unknown — определить по Hit. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") EObolonHitZone Zone = EObolonHitZone::Unknown;
    UPROPERTY(BlueprintReadWrite, Category="Obolon") FHitResult Hit;
    UPROPERTY(BlueprintReadWrite, Category="Obolon") FVector Direction = FVector::ZeroVector;
    /** WeaponID или другое имя источника. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") FName SourceID;
    /** Вероятность кровотечения. Меньше нуля — по виду урона. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float Bleed = -1;
    /** Оглушение, секунд. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float Stun = 0;
    /** Насколько цель качнёт, 1 — обычное попадание. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float Push = 1;
};

/** Что из этого вышло: читают интерфейс, анимация, звук и ИИ. */
USTRUCT(BlueprintType)
struct FObolonDamageReport
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonHitZone Zone = EObolonHitZone::Unknown;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonDamageKind Kind = EObolonDamageKind::Other;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Base = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Multiplier = 1;
    /** Сколько забрала броня. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Absorbed = 0;
    /** Сколько дошло до здоровья. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Final = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bKill = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bBlocked = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector Direction = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FName SourceID;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") TWeakObjectPtr<AActor> By;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") double Time = -100;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FObolonDamaged, const FObolonDamageReport&, Report);

/** Единственное место, где считается полученный урон. Вешается рядом с UObolonStats; без него UObolonStats принимает урон сам, как раньше. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonCombatComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonCombatComponent();
    static UObolonCombatComponent* Of(const AActor* Actor) { return Actor ? Actor->FindComponentByClass<UObolonCombatComponent>() : nullptr; }

    /** Зоны этой модели. Пусто — SK_Rider. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zones") TObjectPtr<UObolonHitZones> Zones;
    /** Вероятность кровотечения по виду урона, когда оружие своей не задало. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effects") TMap<EObolonDamageKind, float> BleedChance;
    /** С такого урона за одно попадание кровотечение сильное. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effects") float HeavyBleedDamage = 40;
    /** Попадание в ногу замедляет, в руку — сбивает прицел, секунд. 0 — без последствий. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effects") float LimbPenaltyTime = 4;
    /** Мишень, которой кровь и оглушение не нужны, выключает последствия. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effects") bool bEffects = true;

    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonDamaged OnDamaged;
    /** Смерть, ровно один раз. */
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonDamaged OnKilled;
    /** Меняет урон до зон и брони: блок в ближнем бою. true — удар погашен полностью. */
    TFunction<bool(FObolonStrike&, float& Scale)> Guard;
    /** Точная проверка тела вместо капсулы. Пусто — цель находит обычная трассировка. */
    TFunction<bool(const FVector& A, const FVector& B, float Radius, FHitResult& Hit)> Body;

    const FObolonDamageReport& GetLast() const { return Last; }
    /** Последние попадания: стрелки направления в интерфейсе. */
    const TArray<FObolonDamageReport>& GetRecent() const { return Recent; }
    /** Куда качнуло тело от последних попаданий, в мире; длина 0–1. */
    FVector GetFlinch() const;
    /** Куда пришлось последнее попадание: рука отдёргивается, нога подгибается. */
    EObolonHitZone GetFlinchZone() const { return FlinchZone; }
    const UObolonHitZones* GetZones() const { return Zones ? Zones.Get() : UObolonHitZones::GetDefaultZones(); }
    int32 GetHits() const { return Hits; }
    int32 GetDeaths() const { return Deaths; }
    bool IsDead() const;
    /** Внутреннее: чем бить через TakeDamage. Вызывает ObolonCombat::Deliver. */
    void Expect(const FObolonStrike& Strike, AActor* By);
    float TakeExpected();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UFUNCTION() void HandleDamage(AActor* Damaged, float Amount, const UDamageType* Type, AController* By, AActor* Causer);
    void Receive(FObolonStrike Strike, AActor* By);
    UPROPERTY(Transient) TObjectPtr<UObolonStats> Stats;
    UPROPERTY(Transient) TObjectPtr<UObolonEquipmentComponent> Gear;
    UPROPERTY(Transient) TObjectPtr<UObolonStatusEffectComponent> Effects;
    FObolonDamageReport Last;
    TArray<FObolonDamageReport> Recent;
    TOptional<FObolonStrike> Expected;
    float Dealt = 0;
    FVector Flinch = FVector::ZeroVector;
    double FlinchAt = -100;
    EObolonHitZone FlinchZone = EObolonHitZone::Unknown;
    int32 Hits = 0, Deaths = 0;
};

/** Живые тела уровня: по ним пули и удары проверяются отдельно от сетки столкновений. */
UCLASS()
class OBOLON_API UObolonCombatSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    TArray<TWeakObjectPtr<UObolonCombatComponent>> Bodies;
    /** Дымовые завесы: через них не видно. */
    struct FCloud { FVector At; float Radius = 0; double Until = 0; };
    TArray<FCloud> Clouds;
};

namespace ObolonCombat
{
    /** Ближайшее на пути: стены и предметы (ECC_Visibility) или чьё-то тело. Radius больше нуля — шаром: клинок, кулак. */
    OBOLON_API bool Trace(const UWorld* World, FHitResult& Hit, const FVector& A, const FVector& B, const AActor* Ignore, float Radius = 0);
    /** Передаёт удар цели. Возвращает, сколько здоровья она потеряла. */
    OBOLON_API float Deliver(AActor* Target, const FObolonStrike& Strike, AActor* By);
    /** Взрыв: урон падает от середины к краю, стены и укрытия закрывают. Возвращает число задетых. */
    OBOLON_API int32 Blast(UWorld* World, const FVector& At, float Damage, float Radius, FName SourceID, AActor* By, float Stun = 0);
    /** Видно ли точку To из From: ни стены, ни дыма между ними. */
    OBOLON_API bool IsClear(const UWorld* World, const FVector& From, const FVector& To, const AActor* A, const AActor* B = nullptr);
    OBOLON_API FText ZoneName(EObolonHitZone Zone);
}
