#pragma once
#include "CoreMinimal.h"
#include "Algo/Count.h"
#include "GameFramework/Actor.h"
#include "ObolonFx.generated.h"

class UDecalComponent;
class UInstancedStaticMeshComponent;
class USoundAttenuation;
class USoundBase;

/** Во что попали: от этого зависят крошка, след и звук. */
UENUM(BlueprintType)
enum class EObolonSurface : uint8 { Concrete, Asphalt, Metal, Wood, Glass, Ground, Sand, Water, Armor, Flesh, Cloth };

/** Вид гильзы: пистолетная, автоматная, винтовочная, дробовая. */
enum class EObolonCase : uint8 { Pistol, Auto, Rifle, Shot };

enum class EObolonDamageKind : uint8;
enum class EObolonMark : uint8;

/** Удар по поверхности: чем, насколько сильно и в какую сторону. По нему выбираются след, крошка и звук (ObolonMarks.h). */
struct FObolonBlow
{
    EObolonDamageKind Kind;
    EObolonCase Case = EObolonCase::Auto;
    /** Тяжёлый удар кулаком или прикладом. */
    bool bHeavy = false;
    /** Оставить ли след. */
    bool bMark = true;
    /** Куда летела пуля или шла рука. */
    FVector Way = FVector::ZeroVector;
    /** От ствола до преграды, см. */
    float Range = 1e6;
};

/** Что летит от удара: осколок стены, щепка, осколок стекла, ком земли, капля, искра. Модели SM_Fx* из Tools/Weapons/m_parts.py. */
enum class EObolonBit : uint8 { Chip, Splinter, Shard, Clod, Drop, Spark, Num };

/** Рисованные кадры листа T_FxPuff: Tools/Weapons/fx.py. Клубов четыре разных, поэтому следующий ряд — четвёртый. */
enum class EObolonCard : uint8 { Puff, Dust = 4, Splash, Star, Fire };

/** Эффекты на весь уровень: трассеры, искры, дым, следы и звук. Создаётся сам при первом обращении. */
UCLASS(NotPlaceable, Transient)
class OBOLON_API AObolonFx : public AActor
{
    GENERATED_BODY()
public:
    AObolonFx();
    static AObolonFx* Get(const UObject* Context);
    /** 0 днём, 1 ночью: ночью кадр светлее снятого, и нарисованному огню нужно меньше яркости, чтобы не выцвести. */
    float GetDark() const;

    void Tracer(FVector From, FVector To, FLinearColor Color);
    /** Крошка, искры, след и (по желанию) звук удара. bTarget — попали в цель, а не в стену; bArmor — удар приняла её броня. Возвращает, какой это удар. */
    EObolonMark Impact(const FHitResult& Hit, const FObolonBlow& Blow, bool bTarget, bool bSound, bool bArmor = false);
    /** Покрытие в точке попадания: физический материал, а если его нет — имя материала. */
    static EObolonSurface SurfaceOf(const FHitResult& Hit);
    /** Звук удара о покрытие: пули, ножа, упавшей гранаты. */
    void Knock(EObolonSurface Surface, FVector At, float Volume);
    /** Кулак или приклад по стене, двери, стеклу: глухо, без пулевого щелчка. */
    void Thump(EObolonSurface Surface, FVector At, float Volume);
    /** Гильза: вылетает, стукается о землю At + Floor и лежит несколько секунд. */
    void Shell(FVector At, FVector Velocity, const FQuat& Gun, EObolonCase Kind);
    /** Какая гильза у патронов этого оружия. */
    static EObolonCase CaseOf(const class UObolonWeapon* W);
    /** Пустой магазин: выпал из рукояти оттуда, где был, стукнулся о землю, полежал на боку и пропал. Of — магазин в оружии. */
    void DropMagazine(const class UStaticMeshComponent* Of, FVector Velocity);
    /** Взрыв: вспышка, осколки, столб дыма и след на земле. */
    void Blast(FVector At, float Radius);
    /** Ослепляющая вспышка. */
    void Flare(FVector At, float Radius);
    /** Дымовая завеса: клубы держатся Seconds секунд. Сама ничего не заслоняет: это делает AObolonThrown. */
    void Cloud(FVector At, float Radius, float Seconds);
    /** Дымок из ствола. Heat от 0 до 1 — насколько он нагрелся очередью: от этого клуб больше и держится дольше. */
    void Wisp(FVector At, FVector Dir, float Heat = 0);
    /** Табачный дым: клубок плывёт по Drift, поднимается и тает. Tone — светлее или темнее. */
    void Haze(FVector At, FVector Drift, float Size, float Life, float Rise, float Tone);
    /** Кровь: несколько тёмных капель. Без луж и следов. */
    void Drops(FVector At, int32 Count);
    /** Помещение или навес над точкой: выстрел звучит иначе. */
    bool IsInside(FVector At) const;
    /** Сноп искр: из точки At по направлению Dir (его длина — скорость, см/с). */
    void Sparks(FVector At, FVector Dir, int32 Count);
    /** Клуб дыма: медленно поднимается и тает. Size — поперечник, см. */
    void Smoke(FVector At, FVector Drift, float Size);
    /** Звук в точке мира. Затихает с расстоянием, высота тона чуть меняется. */
    void Play(USoundBase* Sound, FVector At, float Volume, bool bNear = false);
    /** Звук, который идёт вместе с человеком и который можно оборвать. */
    class UAudioComponent* Voice(USoundBase* Sound, AActor* On, float Volume, float Pitch);
    /** Дальний выстрел: доходит со скоростью звука, чем дальше, тем глуше. */
    void PlayFar(USoundBase* Sound, FVector At, float Volume);
    /** Сколько до слушателя, см. */
    float GetListenerOff(FVector At) const;
    /** Затухание звуков от предметов: слышно метров на двадцать. */
    USoundAttenuation* GetNear() const { return Near; }

    int32 NumBits() const { return Bits.Num(); }
    int32 NumMarks() const { return Alive(Marks); }
    int32 NumPocks() const { return Alive(Pocks); }
    static int32 Alive(const TArray<TWeakObjectPtr<UDecalComponent>>& Ring) { return int32(Algo::CountIf(Ring, [](const TWeakObjectPtr<UDecalComponent>& M) { return M.IsValid(); })); }
    /** Последний след; пусто, если удар его не оставил. */
    const UDecalComponent* GetLastMark() const { return LastMark.Get(); }
    int32 NumShells() const { return Casings.Num(); }
    int32 NumFar() const { return Fars; }
    int32 NumPuffs() const { return Puffs.Num(); }
    int32 NumDrops() const { return Fallen.Num(); }
    EObolonSurface GetLastSurface() const { return LastSurface; }

    virtual void Tick(float Dt) override;

protected:
    virtual void BeginPlay() override;

private:
    struct FBit
    {
        FVector Pos, Velocity;
        FRotator Rotation;
        FLinearColor Color;
        float Size = 1, Age = 0, Life = 1;
        float Distance = 0; // больше нуля только у трассера
        float Weight = 1;   // доля силы тяжести; у дыма меньше нуля
        float Stretch = 1;  // длина вдоль полёта
        EObolonBit Kind = EObolonBit::Chip;
    };

    struct FCasing
    {
        FVector Pos, Velocity;
        FRotator Rotation, Spin;
        EObolonCase Kind = EObolonCase::Auto;
        float Age = 0, Floor = 0;
        int32 On = 0; // на что упала: ShellSounds
        bool bRest = false;
    };
    struct FPuff
    {
        FVector Pos;
        float Size, Age, Life, Phase;
        FLinearColor Color;
        float Rise;
        FVector Drift = FVector::ZeroVector;
        EObolonCard Card = EObolonCard::Puff;
        /** Куда растёт пыль или всплеск: от стены. У клубов ноль. */
        FVector Up = FVector::ZeroVector;
    };
    struct FDrop
    {
        FTransform At;
        FVector Velocity, Axis, Normal = FVector::UpVector;
        float Age = 0, Floor = 0, Half = 1, Spin = 0;
        bool bHit = false, bRest = false;
        int32 Part = 0;
    };
    void TickDrops(float Dt);
    void TickShells(float Dt);
    void TickPuffs(float Dt);
    void Light(FVector At, FLinearColor Color, float Power, float Reach, float Seconds);
    TArray<FCasing> Casings;
    int32 Laid[4] = {}; // сколько гильз каждого вида разложено сейчас
    TArray<FPuff> Puffs;
    TArray<FDrop> Fallen;
    /** Плоский рисунок в точке удара: пыль, всплеск, звезда искр. */
    void Draw(EObolonCard Card, FVector At, FVector Up, float Size, float Life, FLinearColor Color);
    /** Модели лежащих магазинов. Их немного, и они служат по кругу. */
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Magazines;
    /** По одному на каждый вид гильзы: SM_Case_*, модели из Tools/Weapons/m_parts.py. */
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Shells;
    /** Клубы, пыль и огонь: по карточке на каждый, всегда лицом к камере. */
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Cards;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Glow;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Knocks;
    UPROPERTY() TObjectPtr<UMaterialInterface> Scorch;
    /** Звон гильзы: бетон, металл, дерево, земля; дальше то же для пластиковой гильзы дробовика. */
    UPROPERTY() TArray<TObjectPtr<USoundBase>> ShellSounds;
    float GlowLeft = 0, GlowFull = 1, GlowPower = 0;
    EObolonSurface LastSurface = EObolonSurface::Concrete;
    /** По одному на каждый вид крошки: EObolonBit. */
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Forms;
    /** Один материал на все следы: M_HitMark. */
    UPROPERTY() TObjectPtr<UMaterialInterface> Sheet;
    /** Кулак: бетон, металл, дерево, стекло. */
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Thumps;
    UPROPERTY() TObjectPtr<USoundBase> ImpactSound;
    UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
    UPROPERTY() TObjectPtr<USoundAttenuation> Near;
    UPROPERTY() TObjectPtr<USoundAttenuation> Away;
    int32 Fars = 0;
    TArray<FBit> Bits;
    void Stamp(const FHitResult& Hit, const FObolonBlow& Blow, EObolonMark By);
    TArray<TWeakObjectPtr<UDecalComponent>> Marks, Pocks; // Pocks — следы дроби
    TWeakObjectPtr<UDecalComponent> LastMark;
};
