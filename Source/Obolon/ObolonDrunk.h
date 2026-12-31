#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Components/ActorComponent.h"
#include "ObolonDrunk.generated.h"

class AObolonCharacter;
class UStaticMeshComponent;
struct FObolonMountInput;
struct FObolonRiderPose;

/** Стадия опьянения. Числа — Config/DefaultGame.ini, [/Script/Obolon.ObolonDrunkComponent]. */
USTRUCT()
struct FObolonDrunkStage
{
    GENERATED_BODY()
    UPROPERTY() FString Name;
    /** До скольких бутылок в крови она длится. */
    UPROPERTY() float Upto = 0;
    /** Какая доля боли не чувствуется: штрафы ран слабее. */
    UPROPERTY() float Pain = 0;
    /** Во сколько раз больше разброс, и насколько он при этом ещё плывёт. */
    UPROPERTY() float Spread = 1;
    UPROPERTY() float Wander = 0;
    /** Волна по линиям туши, точек при высоте 1080, и сила второго контура, 0–1. */
    UPROPERTY() float Wave = 0;
    UPROPERTY() float Double = 0;
    /** Наклон кадра, градусы. Середина экрана остаётся на месте, поэтому прицел не сбивается. */
    UPROPERTY() float Sway = 0;
    /** Насколько ведёт вбок, доля шага. Самокат на столько же виляет. */
    UPROPERTY() float Drift = 0;
    /** Шаткость тела, градусы. */
    UPROPERTY() float Gait = 0;
    /** Раз во сколько секунд бега спотыкается. 0 — не спотыкается. */
    UPROPERTY() float Trip = 0;
    /** Что герой думает, когда стадия наступила. */
    UPROPERTY() FString Says;
};

/** Кадр пьяного: наклон и лёгкое дыхание угла обзора. Взгляд и точка прицела те же. */
UCLASS()
class OBOLON_API UObolonSwayModifier : public UCameraModifier
{
    GENERATED_BODY()
public:
    float Amount = 0;
    virtual bool ModifyCamera(float Dt, struct FMinimalViewInfo& View) override;
};

/**
 * Опьянение героя. Сколько бутылок в крови, хранит эффект Drunk (ObolonStatusEffects), поэтому оно сохраняется вместе с игрой.
 * Здесь всё, что из этого следует: кадр, тушь, походка, движение «пить», лошадь и самокат, отключка и утро на лавке.
 * Описание: Docs/Combat/Drunk.md.
 */
UCLASS(Config=Game, DefaultConfig, ClassGroup=(Obolon))
class OBOLON_API UObolonDrunkComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonDrunkComponent();
    static UObolonDrunkComponent* Of(const AActor* Who);

    /** По порядку: навеселе, пьян, сильно пьян, отключка. */
    UPROPERTY(Config) TArray<FObolonDrunkStage> Stages;
    /** За сколько секунд проходит одна бутылка. */
    UPROPERTY(Config) float BottleSeconds = 60;
    /** Во сколько раз быстрее силы возвращаются под «Ривком». Сколько он длится — в таблице эффектов. */
    UPROPERTY(Config) float RushRegen = 2.5f;
    /** Ночь на лавке: наибольшая доля пропавших талонов и час, когда герой приходит в себя. */
    UPROPERTY(Config) float MostLost = .33f;
    UPROPERTY(Config) float WakeHour = 7;
    /** Враг, который дерётся с героем ближе этого, м: пить нельзя, а вместо отключки герой падает. */
    UPROPERTY(Config) float FightRange = 35;
    UPROPERTY(Config) float FallSeconds = 2;
    /** Лошадь привезла: до коновязи осталось не больше, м. */
    UPROPERTY(Config) float PostRange = 9;
    /** Что говорит охрана тому, кто едва стоит. */
    UPROPERTY(Config) TArray<FString> GuardLines;

    /** Бутылок в крови. */
    float GetLevel() const;
    /** 0 — трезв, 1–4 — по таблице. */
    int32 GetStage() const { return StageOf(GetLevel()); }
    /** То же, но под «Ривком» — ноль: опьянения не видно ни на экране, ни со стороны. */
    int32 GetShown() const;
    const FObolonDrunkStage* GetRow() const { const int32 S = GetShown(); return Stages.IsValidIndex(S - 1) ? &Stages[S - 1] : nullptr; }
    int32 StageOf(float Level) const;
    FText NameOf(int32 Stage) const;
    /** Выпил (плюс) или запил водой (минус). */
    void Drink(float Bottles);
    void Rush();
    /** Поспал: снимает всё. */
    void Sleep();
    bool IsFight() const;

    // ---------------------------------------------------------------- Тело и кадр
    /** Насколько ведёт вбок сейчас, доля шага со знаком. */
    float GetDrift() const;
    /** Множитель разброса, который плывёт сам: прицел гуляет. */
    float GetWander() const;
    /** Скорость: спотыкается. */
    float GetMoveScale() const;
    /** Движение «пить»: Drink — что в руке, Seconds — сколько длится, W — насколько руки заняты. */
    void PoseDrink(FObolonRiderPose& P, float Yaw, FName Item, float Time, float Seconds, float W, float Dt);
    /** Шаткость, спотыкание, сидит на лавке. */
    void Pose(FObolonRiderPose& P, float Yaw);
    /** Встаёт с земли: поза целиком. */
    bool PoseDown(FObolonRiderPose& P) const;
    /** Бутылка ложится в ладонь. */
    void Place();
    /** Герой лежит, спит или встаёт: управлять им нельзя. */
    bool IsOut() const { return Out != EOut::None; }
    bool IsSeated() const { return Seated > .02f; }
    bool IsTripping() const { return Trip > 0; }
    float GetWave() const { return Wave; }
    float GetSway() const { return Sway; }
    float GetDouble() const { return Double; }

    // ---------------------------------------------------------------- Верхом
    /** Правит нажатое: самокат виляет, лошадь везёт к коновязи сама. */
    void Drive(FObolonMountInput& Input, AActor* Ride, float Dt);

    // ---------------------------------------------------------------- Отключка
    void Faint();
    /** Загрузка посреди отключки: герой сразу на ногах, утро не наступает. */
    void Abort();
    /** Лавки города: место, куда смотрит, высота земли. Content/Obolon/Runtime/Benches.txt. */
    struct FBench { FVector At = FVector::ZeroVector; float Yaw = 0; };
    static const TArray<FBench>& Benches();
    const FBench* FindBench(const FVector& Near) const;
    int32 GetLost() const { return Lost; }
    /** От горлышка до губ, см; −1 — сейчас не пьёт. */
    float GetLipsGap() const { return LipsGap; }

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    enum class EOut : uint8 { None, Falls, Dark, Wakes, Lies, Rises };
    AObolonCharacter* Who() const;
    class APlayerController* Player() const;
    UFUNCTION() void Changed();
    void SetLevel(float To);
    void Hold(bool bOn);
    void Drop();
    void GetUp();
    void Morning();
    void TickOut(float Dt);
    void Show(float Dt);
    void Say(const FString& Text) const;

    float Wave = 0, Double = 0, Sway = 0, Drift = 0, Gait = 0;
    float Since = 0, Hiccup = 14, Trip = 0, TripIn = 3, Clock = 0, Seated = 0, SeatTime = 0, DownYaw = 0;
    int32 Told = 0, Lost = 0, Gulps = 0;
    bool bRushed = false, bProne = true, bHeld = false, bOpened = false;
    EOut Out = EOut::None;
    FVector StoodAt = FVector::ZeroVector;
    FBench Bed;
    double PostAt = 0;
    FName Holding;
    float Tilt = 0, LipsGap = -1;
    FVector LipsAt = FVector::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bottle;
    UPROPERTY(Transient) TObjectPtr<UObolonSwayModifier> Camera;
};
