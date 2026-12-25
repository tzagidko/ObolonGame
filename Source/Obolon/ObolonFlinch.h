#pragma once
#include "CoreMinimal.h"

struct FObolonWound;

/**
 * Реакция тела на попадание: наклон, разворот плеча и шаг назад. Только математика, поэтому подходит мишени, игроку и будущим NPC:
 * Hit() из UObolonCombatComponent::OnWounded, Step() каждый кадр, значения — в позу или в поворот фигуры.
 * Каждая величина — пружина. Она решается точно, поэтому при 30 и 120 кадрах в секунду движение одинаковое.
 */
class OBOLON_API FObolonFlinch
{
public:
    enum EKind { None, Twitch, Shoulder, Stagger };
    /** Body — место и курс тела: направление и место удара переводятся в его оси. */
    void Hit(const FObolonWound& Wound, const FTransform& Body);
    /** true — ещё движется. */
    bool Step(float Dt);
    void Reset() { *this = FObolonFlinch(); }
    /** Градусы: X — вперёд, Y — вправо. */
    FVector2D GetLean() const { return FVector2D(Lean[0].X, Lean[1].X); }
    /** Разворот плеч вокруг вертикали, градусы, вправо плюс. */
    float GetTwist() const { return float(Twist.X); }
    /** Голова: вперёд и вбок, градусы. */
    FVector2D GetNod() const { return FVector2D(Nod[0].X, Nod[1].X); }
    /** Сдвиг, см, в осях тела. */
    FVector GetShift() const { return FVector(Shift[0].X, Shift[1].X, 0); }
    EKind GetKind() const { return Kind; }

private:
    /** Пружина с небольшим перелётом. */
    struct FSpring { double X = 0, V = 0; void Step(double H, double Rate, double Damp); };
    FSpring Lean[2], Nod[2], Shift[2], Twist;
    EKind Kind = None;
};
