#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonMantle.generated.h"

class AObolonCharacter;
class UPrimitiveComponent;

/** Как залезает: одной рукой, двумя, с подскоком и подтягиванием; прыгает, виснет на краю и подтягивается. */
UENUM(BlueprintType)
enum class EObolonClimb : uint8 { None, Low, Middle, High, Leap };

/**
 * Подъём на препятствие. Тело ведёт записанный клип, капсулу — код, запястья доводятся до настоящего края под каждой ладонью.
 * Винтовка, автомат или дробовик на это время уходят за спину и сами возвращаются в руки; пистолет остаётся в руке.
 * Держит игрок направление — управление возвращается ещё на последнем шаге клипа, и герой бежит дальше. Не держит — встаёт спокойно.
 * Obolon.Mantle 0 выключает подъёмы: тогда действуют только пределы прыжка. Подробности: Docs/Movement.md, «Подъёмы».
 */
UCLASS(ClassGroup=(Obolon))
class OBOLON_API UObolonMantleComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonMantleComponent();
    // ---- Высота края над подошвами, см
    /** Ниже — ступенька или обычный прыжок. */
    UPROPERTY(EditAnywhere, Category="Obolon") float MinHeight = 50;
    /** До этой высоты — опора одной рукой, примерно до пояса. */
    UPROPERTY(EditAnywhere, Category="Obolon") float WaistHeight = 95;
    /** До этой — двумя руками, примерно до груди. Выше — подскок и подтягивание. */
    UPROPERTY(EditAnywhere, Category="Obolon") float ChestHeight = 125;
    /** До этой края достают руки, стоит привстать. Выше — прыжок к нему, вис и подтягивание. */
    UPROPERTY(EditAnywhere, Category="Obolon") float StretchHeight = 205;
    /** Выше не достать ни с земли, ни в прыжке: считается от места, где герой оторвался от земли. По этому пределу строятся заборы. */
    UPROPERTY(EditAnywhere, Category="Obolon") float MaxHeight = 245;
    // ---- Откуда, см
    /** От капсулы до стены, стоя; на ходу прибавляется путь за ReachTime секунд. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Reach = 45;
    UPROPERTY(EditAnywhere, Category="Obolon") float ReachTime = .13f;
    /** То же в полёте: хватается, только когда до края рукой подать. */
    UPROPERTY(EditAnywhere, Category="Obolon") float AirReach = 32;
    /** Какой глубины должна быть площадка наверху. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Depth = 36;
    // ---- Скорость клипов
    UPROPERTY(EditAnywhere, Category="Obolon") float LowRate = 1.25f;
    UPROPERTY(EditAnywhere, Category="Obolon") float HighRate = 1.35f;
    /** За сколько секунд клип растворяется в обычном движении. */
    UPROPERTY(EditAnywhere, Category="Obolon") float FadeTime = .26f;
    /** Через сколько секунд после подъёма достаёт убранное оружие. Снова лезет или летит — достанет позже. */
    UPROPERTY(EditAnywhere, Category="Obolon") float DrawDelay = .15f;

    /** Начинает, если впереди по Way есть край, на который можно встать. false — ничего не изменилось, можно прыгать. bMoved — капсулу в этом кадре уже сдвинули. */
    bool TryStart(const FVector& Way, bool bMoved = false);
    /** То же в полёте: край ловится сам, пока игрок держит направление на него. */
    bool TryCatch(const FVector& Way);
    bool IsActive() const { return bActive; }
    /** Пойман в полёте и ещё не перенёс вес на край: ноги висят, а не ищут землю под собой. */
    bool IsHanging() const { return bActive && (Started > 0 ? Time < Started + .3f : Kind == EObolonClimb::Leap && Real > Jumps.At[2] && Real < Jumps.At[4] + .25f); }
    /** Прерывает. Капсула остаётся там, где для неё точно есть место. */
    void Stop();
    /** Время клипа, с. */
    float GetTime() const { return Time; }
    EObolonClimb GetKind() const { return Kind; }
    /** Край под ладонью S в мире: сюда приходит запястье. */
    FVector GetWrist(int32 S) const { return Wrist[S]; }
    /** Насколько рука S держится за край: 0 — свободна, 1 — на нём. */
    float GetHold(int32 S) const;
    /** Возвращает убранное оружие прямо сейчас: игрок нажал огонь или прицел. */
    void GiveBack();
    /** Оружие ждёт за спиной. */
    bool HasPut() const { return bPut; }
    /** Почему в последний раз не полез: для Obolon.MoveDebug и проверок. */
    const TCHAR* GetRefusal() const { return Refusal; }
    /** Герой оторвался от земли на этой высоте подошв. */
    void SetTakeoff(double Z) { Takeoff = Z; }
    /** Проверки геометрии, цель и конечная капсула: Obolon.MoveDebug 2. */
    void Draw() const;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    bool Refuse(const TCHAR* Why) { Refusal = Why; return false; }
    /** Край, место для рук, путь капсулы и место встать. Least и Most — высота края над подошвами. */
    bool FindEdge(const FVector& Way, float Far, float Least, float Most);
    bool HasRoom() const;
    void Begin(const FVector& Way, bool bAir, bool bMoved);
    /** Один кадр подъёма: капсула, поворот, клип. */
    void Advance(float Dt);
    /** Управление игроку: дальше обычное движение, клип тает. */
    void Release(bool bRuns);
    void Pose(float Weight) const;
    AObolonCharacter* Me() const;
    /** Подтягивается на руках: край выше груди. */
    bool IsTall() const { return Kind >= EObolonClimb::High; }
    /** Прыжок к краю: сколько присесть и с какой скоростью оттолкнуться, чтобы повиснуть на нём в верхней точке. */
    void PlanLeap(const UAnimSequence* Clip);
    /** Где сейчас клип прыжка; на какой высоте над землёй таз, если в самом клипе он на Own; насколько стопы оторвались. */
    float LeapClip() const;
    float LeapHips(float Own) const;
    float LeapLift(float Hips) const;
    /** Два шага к стене: каждая ступня приходит на место, с которого оттолкнётся. */
    void PlanSteps(const UAnimSequence* Clip);
    FVector GetStep(int32 S) const;

    /** Подошвы в начале и в конце, край стены. In — по горизонтали от героя в стену. */
    FVector From = FVector::ZeroVector, To = FVector::ZeroVector, Edge = FVector::ZeroVector, In = FVector::ForwardVector;
    /** Место у самой стены, куда капсула приходит с разбега. */
    FVector Near = FVector::ZeroVector;
    FVector Wrist[2] = {FVector::ZeroVector, FVector::ZeroVector};
    /** Куда капсулу поставил сам: сдвинул кто-то другой (загрузка, телепорт) — подъём кончился. */
    FVector Put = FVector::ZeroVector;
    /** Начало клипа в мире; пока тает, едет вместе с героем. */
    FVector Origin = FVector::ZeroVector;
    /** Пойман в полёте: на столько начало клипа ещё сдвинуто к телу, и скорость сдвига. */
    FVector Lag = FVector::ZeroVector, LagSpeed = FVector::ZeroVector;
    /** На сколько ступни в стороне от своих мест в клипе: пока их держит земля. */
    FVector Soles[2] = {FVector::ZeroVector, FVector::ZeroVector};
    /** Прыжок к высокому краю. At — на какой секунде кончаются присед (1), толчок (2), полёт (3), вис (4) и подтягивание (5). Высоты таза — над землёй, см. */
    struct FLeap
    {
        float At[6] = {0, 0, 0, 0, 0, 0};
        float Dip = 0, Low = 0, LowSpeed = 0; // на сколько присел глубже клипа; нижняя точка и скорость в ней
        float Off = 0, Kick = 0;              // отрыв
        float Top = 0, TopSpeed = 0;          // где тело подхватывает клип
        float Heavy = 0;                      // ускорение падения, см/с²
    } Jumps;
    /** Ступня идёт к стене: откуда (от своего места в клипе), с какой скоростью, на каких секундах и как высоко. */
    struct FStep { FVector Off = FVector::ZeroVector, Speed = FVector::ZeroVector; float From = 0, To = 0, High = 0; };
    FStep Steps[2];
    /** На чём стоит край: уехало или исчезло — подъём прерывается. */
    TWeakObjectPtr<const UPrimitiveComponent> Ledge;
    FTransform LedgeAt;
    const TCHAR* Refusal = TEXT("");
    double Takeoff = -1e9;
    EObolonClimb Kind = EObolonClimb::None;
    float Time = 0, Real = 0, Started = 0, Pushed = 0, Fade = 0, Drive = 0; // Time — место в клипе, Real — секунд от начала
    int32 Hand = 1; // какая рука опирается в низком подъёме
    uint64 Begun = 0; // кадр начала: в нём капсула уже сдвинута обычным движением
    /** Правая рука ещё занята убираемым оружием, 0–1. Сколько секунд прошло после подъёма. */
    float Busy = 0, Since = 0;
    bool bActive = false, bChecked = false, bPut = false;
    bool bGrips = false, bStands = false; // ладони уже легли на край, нога уже наверху: каждое касание звучит один раз
};
