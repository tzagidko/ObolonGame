#pragma once
#include "CoreMinimal.h"
#include "ObolonRider.h"
#include "ObolonInspect.generated.h"

class UObolonWeapon;
class UObolonWeaponDisplayComponent;
class UStaticMesh;

/** Как герой рассматривает то, что в руках. Движения — таблицы в ObolonInspect.cpp, по одной на устройство, а не на модель. */
enum class EObolonInspect : uint8 { None, Revolver, Pistol, Mauser, Rifle, Bullpup, Bolt, Break, Knife, Fists, Count };

/** Мелочь, по которой видно, что заряжено: патрон в окне, пробитый капсюль, пустой подаватель. Появляется только на время осмотра. */
USTRUCT()
struct OBOLON_API FObolonShownRound
{
    GENERATED_BODY()
    UPROPERTY() FName Weapon;
    UPROPERTY() TSoftObjectPtr<UStaticMesh> Mesh;
    /** Body — на корпусе, Action — на затворе, барабане или стволах, Magazine — на магазине. */
    UPROPERTY() FName On = TEXT("Body");
    UPROPERTY() FVector At = FVector::ZeroVector;
    UPROPERTY() FVector Size = FVector::OneVector;
    /** Chamber — патрон в патроннике, Stack — патрон номер Index сверху, Spent — стреляная гильза номер Index, Drained — в магазине пусто. */
    UPROPERTY() FName When = TEXT("Chamber");
    UPROPERTY() int32 Index = 0;
    /** Ammo из Size заряжено, Open — насколько открыт затвор или барабан. */
    bool IsSeen(int32 Ammo, int32 Full, float Open) const;
};

/** Осмотр оружия по клавише I. Числа — Config/DefaultGame.ini, [/Script/Obolon.ObolonInspectSettings]; описание — Docs/Weapons/Inspect.md. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonInspectSettings : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonInspectSettings& Get() { return *GetDefault<UObolonInspectSettings>(); }
    /** За сколько секунд камера приходит к глазам и возвращается. Cut — то же, когда осмотр прервали. */
    UPROPERTY(Config) float Enter = .4f;
    UPROPERTY(Config) float Cut = .18f;
    /** Глаза от ступней, см: вперёд, вправо, вверх. Это 13 см перед лицом. */
    UPROPERTY(Config) FVector Eye = FVector(25, 0, 165.3);
    /** Наклон взгляда и угол обзора. */
    UPROPERTY(Config) float Pitch = -17;
    UPROPERTY(Config) float FOV = 60;
    /** На сколько градусов от оружия пускает мышь. */
    UPROPERTY(Config) float Look = 20;
    /** Какую долю покачивания груди повторяет камера. */
    UPROPERTY(Config) float Sway = .12f;
    /** Во сколько раз движения идут быстрее своих таблиц. */
    UPROPERTY(Config) float Pace = 1.04f;
    /** Громкость звуков перезарядки. */
    UPROPERTY(Config) float Volume = .55f;
    /** Сколько места нужно перед лицом, см, и сколько секунд он ждёт, пока оружие опустится. */
    UPROPERTY(Config) float Room = 75;
    UPROPERTY(Config) float Wait = 1.6f;
    UPROPERTY(Config) TArray<FObolonShownRound> Rounds;
};

/**
 * Один осмотр: руки, оружие и его части идут по ключам перед глазами. Точки на оружии берутся с самой модели — затвор, барабан, магазин, клинок, —
 * поэтому одна таблица подходит всем моделям с таким устройством. Место глаз считается от ступней, а не от головы: она качается, а кадр нет.
 */
class OBOLON_API FObolonInspect
{
public:
    enum class ECue : uint8 { Start, Out, In, End, Click };
    /** Части оружия в этот кадр. Magazine — в осях оружия. */
    struct FShown { float Cycle = 0, Open = 0, Spin = 0; FTransform Magazine; };

    static EObolonInspect KindOf(const UObolonWeapon* W);
    /** Место глаз и взгляд для того, кто стоит в Feet лицом по Yaw. */
    static FTransform Eyes(const FVector& Feet, float Yaw);

    void Begin(EObolonInspect In);
    void Stop() { Kind = EObolonInspect::None; }
    /** Cue вызывается, когда рука касается очередной детали. */
    void Step(float Dt, TFunctionRef<void(ECue)> Cue);
    bool IsOn() const { return Kind != EObolonInspect::None; }
    bool IsOver() const { return Time >= GetLong(); }
    EObolonInspect GetKind() const { return Kind; }
    /** Секунда таблицы, а не часов: Pace их различает. */
    float GetTime() const { return Time; }
    float GetLong() const;
    void Pose(FObolonRiderPose& P, ObolonRider::FHeld& Held, const FVector& Feet, float Yaw, const UObolonWeaponDisplayComponent& Gun, const ObolonRider::FCarry& C, const FObolonRiderRig& Rig);
    const FShown& GetShown() const { return Shown; }

private:
    EObolonInspect Kind = EObolonInspect::None;
    float Time = 0;
    FShown Shown;
    TArray<FVector> Pads[2]; // где подушечки пальцев у каждого ключа, от ладони
};
