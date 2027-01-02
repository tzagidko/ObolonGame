#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonCare.generated.h"

class AObolonCharacter;
struct FObolonRiderPose;

/** Дело, которым заняты руки героя: лошадь, машина. Пока оно идёт, герой спрашивает его каждый кадр (AObolonCharacter::SetCaring). */
UCLASS(Abstract)
class OBOLON_API UObolonCare : public UActorComponent
{
    GENERATED_BODY()
public:
    /** Кадр героя: подходит, поворачивается, работает. */
    virtual void TickHero(AObolonCharacter* Who, float Dt) {}
    virtual void Pose(FObolonRiderPose& P, float Yaw) {}
    virtual void StopCare() {}
    /** Ход дела, 0–1, для кольца у прицела; меньше нуля — кольца нет. */
    virtual float GetShare() const { return -1; }
};
