#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ObolonCloth.h"
#include "ObolonHorse.h"
#include "ObolonMountable.h"
#include "ObolonMountAnim.generated.h"

class UAnimSequence;

/** Родитель Animation Blueprint лошади: переменные уже заполнены, остаются State Machine и Blend Space. */
UCLASS(Transient, Blueprintable)
class OBOLON_API UObolonHorseAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly, Category="Horse") float Speed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Horse") float Direction = 0;
    UPROPERTY(BlueprintReadOnly, Category="Horse") float Acceleration = 0;
    UPROPERTY(BlueprintReadOnly, Category="Horse") float TurnRate = 0;
    UPROPERTY(BlueprintReadOnly, Category="Horse") float Slope = 0;
    UPROPERTY(BlueprintReadOnly, Category="Horse") EObolonHorseGait CurrentGait = EObolonHorseGait::Idle;
    UPROPERTY(BlueprintReadOnly, Category="Horse") bool bIsMounted = false;
    UPROPERTY(BlueprintReadOnly, Category="Horse") bool bIsMoving = false;
    UPROPERTY(BlueprintReadOnly, Category="Horse") bool bIsStopping = false;
    UPROPERTY(BlueprintReadOnly, Category="Horse") bool bIsFalling = false;
    virtual void NativeUpdateAnimation(float Dt) override;
};

/** Клип в смеси: секунда и доля. */
struct FObolonClipShare { const UAnimSequence* Clip = nullptr; float Time = 0, Weight = 0; };

/** Поза лошади в рабочем потоке: несколько клипов с весами и поворот шеи. */
USTRUCT()
struct OBOLON_API FObolonHorseMotionProxy : public FAnimInstanceProxy
{
    GENERATED_BODY()
    FObolonHorseMotionProxy() {}
    FObolonHorseMotionProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
    virtual bool Evaluate(FPoseContext& Output) override;

    TArray<FObolonClipShare> Parts;
    float Neck = 0; // поворот шеи, градусы, вправо плюс
    float Bow = 0, Jaw = 0; // наклон головы вниз и открытый рот, градусы
    FVector Side = FVector::RightVector; // правый бок лошади в осях модели
    /** Падение: повороты костей FObolonHorseBody::Bones() и место таза в осях модели, поверх клипов. */
    TArray<FQuat> LimpTurns;
    FVector LimpPelvis = FVector::ZeroVector;
    float LimpShare = 0;
    /** Ветер и рывки в гриве, чёлке и хвосте, поверх клипов. Ahead — куда смотрит лошадь, в осях модели. */
    FObolonManeNow Hair;
    FVector Ahead = FVector::ForwardVector;
private:
    void BlowHair(FPoseContext& Output);
    /** Какая кость — какая прядь. Считается один раз на набор костей. */
    struct FLock { int32 Bone; FVector Along; float Share, Late, Phase; int8 Side; bool bTail; };
    TArray<FLock> Locks;
    uint16 LocksOf = MAX_uint16;
    void TurnNeck(FPoseContext& Output) const;
    void GoLimp(FPoseContext& Output) const;
};

/**
 * Готовая анимация лошади без Animation Blueprint. Клипы A_Horse_* берёт из папки модели: шаг, рысь, кентер и галоп идут по общей фазе
 * со скоростью земли под копытами, прыжок — по вертикальной скорости. Своя анимация: назначьте компоненту Mesh другой Anim Class.
 */
UCLASS(Transient, NotBlueprintable)
class OBOLON_API UObolonHorseMotion : public UObolonHorseAnimInstance
{
    GENERATED_BODY()
public:
    enum EClip { Walk, Trot, Canter, Gallop, Trample, Idle, Rest, Jump, CrashR, CrashL, Count };
    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float Dt) override;
    const FObolonManeNow& GetHair() const { return Hair.Get(); }
    /** Сколько клипов найдено из Count. */
    int32 GetClipCount() const;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FObolonHorseMotionProxy(this); }

private:
    UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Clips;
    float Move = 0, Turn = 0, Relax = 0, Neck = 0;             // доли: идёт, переступает, отдыхает; поворот шеи
    float Air = 0, Leap = 0, Gaits[4] = {1, 0, 0, 0};          // переход в прыжок и обратно, кадр прыжка, доли аллюров
    float Crash = 0, CrashTime = 0;                            // доля падения и его секунда
    bool bCrashLeft = false;
    FObolonMane Hair;
    FVector HairAt = FVector::ZeroVector;
    float HairShare = 0;
    float TurnTime = 0, IdleTime = 0, RestTime = -1, Wait = 8; // секунды; RestTime меньше нуля — не отдыхает
};

/** Родитель Animation Blueprint персонажа: состояние посадки, вид транспорта и цели IK для рук и ног. Работает и пешком. */
UCLASS(Transient, Blueprintable)
class OBOLON_API UObolonRiderAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly, Category="Rider") EObolonMountState State = EObolonMountState::OnFoot;
    UPROPERTY(BlueprintReadOnly, Category="Rider") EObolonMountKind Kind = EObolonMountKind::Other;
    /** true — цели Pose действуют, можно включать IK. */
    UPROPERTY(BlueprintReadOnly, Category="Rider") bool bRiding = false;
    UPROPERTY(BlueprintReadOnly, Category="Rider") FObolonRiderPose Pose;
    /** Скорость и аллюр того, на чём едет: анимации всадника идут в такт. */
    UPROPERTY(BlueprintReadOnly, Category="Rider") float MountSpeed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Rider") FObolonHorseAnim Horse;
    virtual void NativeUpdateAnimation(float Dt) override;
};
