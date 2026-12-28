#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonMotion.generated.h"

class AObolonCharacter;
class FObolonWalk;
class UAnimSequence;
struct FObolonBodyMix;

/** Записанные движения героя: /Game/Obolon/Motion, перенесены из ALS-Refactored 4.15 скриптом Tools/Motion/UE_Retarget.py. */
enum class EObolonMotion : uint8 { MantleHigh, MantleLowLeft, MantleLowRight, Roll, Idle, Crouch, Walk, Run, Sprint, CrouchWalk, JumpLoop, RunLeft, RunRight, SprintStart, Count };

/**
 * Хранит клипы и подмешивает их к расчётной походке. Стопы, таз и опору по-прежнему ведёт FObolonWalk: у него нет скольжения.
 * Из клипов берутся корпус и руки, пока они свободны: одна фаза на всех, поэтому рука идёт навстречу ноге при любой скорости.
 * Бег не крутит один клип: каждые несколько шагов он плавно сменяется другим вариантом, а руки ходят чуть по-разному (FObolonWalk::FCarriage).
 * С оружием в руках руки остаются за ObolonRider::Carry, а покачивание груди в шаг и на бегу берётся из тех же клипов (Sway).
 */
UCLASS(ClassGroup=(Obolon))
class OBOLON_API UObolonMotionComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    /** Насколько корпус и свободные руки берутся из клипов: 0 — только расчёт. */
    UPROPERTY(EditAnywhere, Category="Obolon", meta=(ClampMin=0, ClampMax=1)) float BodyPart = 1;
    /** Насколько шире клипов расставлены руки на бегу и на спринте, градусов у плеча. */
    UPROPERTY(EditAnywhere, Category="Obolon") float RunOpen = 11;
    UPROPERTY(EditAnywhere, Category="Obolon") float SprintOpen = 7;
    /** Насколько неровно ходят руки: 0 — каждый шаг одинаков. */
    UPROPERTY(EditAnywhere, Category="Obolon", meta=(ClampMin=0, ClampMax=2)) float Liveliness = 1;
    /** Сколько двойных шагов длится один вариант бега. */
    UPROPERTY(EditAnywhere, Category="Obolon", meta=(ClampMin=1)) float VariantLength = 3.5f;

    /** Клип или nullptr, если его нет в проекте. */
    const UAnimSequence* Get(EObolonMotion What) const { return Clips.IsValidIndex(int32(What)) ? Clips[int32(What)] : nullptr; }
    /** Один раз, когда персонажа берёт игрок: у охраны свои движения, ей клипы не нужны. */
    void Load();
    /** Доли клипов на этот кадр. Free — насколько свободны руки, 0–1. */
    void Mix(const FObolonWalk& Walk, float Free, FObolonBodyMix& Out) const;
    /** Поворот груди от её среднего положения в этой фазе шага, как в записи: для рук, занятых оружием. Part — насколько его брать, 0–1. */
    FRotator Sway(const FObolonWalk& Walk, float& Part) const;

private:
    /** Грудь клипа по фазам шага: рыскание, крен и наклон относительно середины. Пусто — клип не шаг. */
    TArray<TArray<FRotator>> Chest;
    void ReadChest(const UAnimSequence* Clip, TArray<FRotator>& Out) const;
    UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Clips;
};
