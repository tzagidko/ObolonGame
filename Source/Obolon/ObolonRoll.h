#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonRoll.generated.h"

class AObolonCharacter;

/**
 * Кувырок через плечо на приземлении. Его просит игрок: C или Ctrl в любой миг полёта.
 * Без просьбы — обычное мягкое приземление, от высоты кувырок не зависит. Капсулу ведёт CharacterMovement со скоростью отсюда, root motion нет.
 * После кувырка — то, что игрок держит сейчас: бег, спринт, присед или стоит. Подробности: Docs/Movement.md, «Кувырок».
 */
UCLASS(ClassGroup=(Obolon))
class OBOLON_API UObolonRollComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonRollComponent();
    /** Приземлился медленнее — это сход со ступеньки, а не прыжок: кувырка нет, см/с. */
    UPROPERTY(EditAnywhere, Category="Obolon") float MinFall = 250;
    /** Скорость клипа: до возврата управления 1,0 с клипа. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Rate = 1.2f;
    /** С места кувыркается с этой скоростью, быстрее второй не бывает, см/с. */
    UPROPERTY(EditAnywhere, Category="Obolon") float MinSpeed = 360;
    UPROPERTY(EditAnywhere, Category="Obolon") float MaxSpeed = 700;
    /** Сколько свободного места нужно впереди, см. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Room = 150;
    /** За сколько секунд клип растворяется в обычном движении. */
    UPROPERTY(EditAnywhere, Category="Obolon") float FadeTime = .3f;

    /** Просьба ждёт касания земли. */
    void Ask() { bAsked = true; }
    void Forget() { bAsked = false; }
    bool IsAsked() const { return bAsked; }
    /** Приземлился со скоростью Velocity. true — кувырок начался. */
    bool TryStart(const FVector& Velocity);
    bool IsActive() const { return bActive; }
    /** Только что кончился, а капсула ещё не выпрямилась: скорость приседа пока не действует. */
    bool IsRising() const { return !bActive && Fade > .7f; }
    /** С какой скоростью капсула движется сейчас. */
    float GetSpeed() const { return Speed; }
    float GetTime() const { return Time; }
    const FVector& GetWay() const { return Way; }
    const TCHAR* GetRefusal() const { return Refusal; }
    void Stop();
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    bool Refuse(const TCHAR* Why) { Refusal = Why; return false; }
    void Release();
    void Pose(float Weight);
    AObolonCharacter* Me() const;

    FVector Way = FVector::ForwardVector, Slope = FVector::UpVector;
    const TCHAR* Refusal = TEXT("");
    float Time = 0, Speed = 0, Entry = 0, Fade = 0, Stuck = 0;
    bool bActive = false, bOverEdge = false, bAsked = false;
};
