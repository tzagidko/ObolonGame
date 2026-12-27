#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonSlide.generated.h"

class AObolonCharacter;

/**
 * Подкат: на полном спринте C или Ctrl. Герой садится на согнутую правую ногу, вытягивает левую и скользит, пока трение не съест скорость.
 * Нажал коротко — скользит Length секунд и бежит дальше; держит — до остановки, а потом остаётся в приседе. Под гору скользит дальше, в гору — ближе.
 * Прицел и огонь работают. Капсулу ведёт CharacterMovement со скоростью отсюда, позу — FObolonWalk. Подробности: Docs/Movement.md, «Подкат».
 */
UCLASS(ClassGroup=(Obolon))
class OBOLON_API UObolonSlideComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonSlideComponent();
    /** Какую часть полной скорости спринта нужно набрать. Раны, броня и тяжёлое оружие полную скорость уменьшают. */
    UPROPERTY(EditAnywhere, Category="Obolon", meta=(ClampMin=0.5, ClampMax=1)) float FullSpeed = .88f;
    /** Толчок в начале, см/с. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Push = 60;
    /** Быстрее не скользит даже под гору, см/с. */
    UPROPERTY(EditAnywhere, Category="Obolon") float MaxSpeed = 950;
    /** Трение, см/с². Тянет назад (S) — тормозит сильнее. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Friction = 430;
    UPROPERTY(EditAnywhere, Category="Obolon") float Braking = 700;
    /** Сколько скользит от короткого нажатия, с. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Length = .8f;
    /** Медленнее — встаёт или остаётся в приседе, см/с. */
    UPROPERTY(EditAnywhere, Category="Obolon") float StopSpeed = 250;
    /** Насколько быстро поворачивает вслед за нажатым направлением, градусов в секунду. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Steer = 55;
    /** Сколько свободного места нужно впереди, см. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Room = 170;

    /** true — скользит. false — ничего не изменилось, можно просто присесть. */
    bool TryStart();
    bool IsActive() const { return bActive; }
    /** Только что кончился, а капсула ещё не выпрямилась: скорость приседа пока не действует. */
    bool IsRising() const { return !bActive && Rise > 0; }
    float GetTime() const { return Time; }
    float GetSpeed() const { return Speed; }
    const FVector& GetWay() const { return Way; }
    /** Наклон земли под телом, сглаженный. */
    const FVector& GetSlope() const { return Slope; }
    /** Сколько свободно впереди на высоте стопы, см: у стены нога подгибается. */
    float GetAhead() const { return Ahead; }
    const TCHAR* GetRefusal() const { return Refusal; }
    void Stop();
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    bool Refuse(const TCHAR* Why) { Refusal = Why; return false; }
    bool CanStand() const;
    void Release(bool bJump = false);
    void Drive();
    AObolonCharacter* Me() const;

    FVector Way = FVector::ForwardVector, Slope = FVector::UpVector;
    const TCHAR* Refusal = TEXT("");
    float Time = 0, Speed = 0, Rise = 0, Stuck = 0, Ahead = 1000;
    bool bActive = false, bOverEdge = false;
};
