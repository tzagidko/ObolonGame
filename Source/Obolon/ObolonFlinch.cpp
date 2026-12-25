#include "ObolonFlinch.h"
#include "ObolonCombat.h"

// Точное решение x'' = −ω²x − 2ζωx': шаг любой длины даёт одно и то же.
void FObolonFlinch::FSpring::Step(double H, double Rate, double Damp)
{
    const double D = Rate * FMath::Sqrt(1 - Damp * Damp), E = FMath::Exp(-Damp * Rate * H), C = FMath::Cos(D * H), S = FMath::Sin(D * H);
    const double B = (V + Damp * Rate * X) / D, X1 = E * (X * C + B * S), V1 = E * (V * C - (Rate * X + Damp * V) * Rate / D * S);
    X = X1;
    V = V1;
}

void FObolonFlinch::Hit(const FObolonWound& W, const FTransform& Body)
{
    if (W.Lost <= 0) return;
    const FVector Way = Body.InverseTransformVectorNoScale(W.Dir.GetSafeNormal2D());
    // Сила растёт с потерей здоровья, но не бесконечно: повторные попадания тело не закручивают.
    const double Force = FMath::Clamp(double(W.Lost) / 25, .25, 1.6);
    Kind = Force > 1.1 || W.Harm == EObolonHarm::Blast ? Stagger : W.Zone == EObolonZone::Arm ? Shoulder : Twitch;
    const double Push = Kind == Stagger ? 230 : 95;
    Lean[0].V += Way.X * Push * Force;
    Lean[1].V += Way.Y * Push * Force;
    if (W.Zone == EObolonZone::Head) { Nod[0].V += Way.X * 420 * Force; Nod[1].V += Way.Y * 420 * Force; }
    if (W.Zone == EObolonZone::Leg) Lean[1].V += (Way.Y >= 0 ? 1 : -1) * 90 * Force;
    // Плечо уходит туда, куда толкнули руку: спереди в правую — корпус вправо.
    if (W.Zone == EObolonZone::Arm) Twist.V += FMath::Sign(Body.InverseTransformPositionNoScale(W.Point).Y) * -Way.X * 330 * Force;
    if (Kind == Stagger) { Shift[0].V += Way.X * 170 * Force; Shift[1].V += Way.Y * 170 * Force; }
    for (FSpring* S : {&Lean[0], &Lean[1]}) S->V = FMath::Clamp(S->V, -420., 420.);
    for (FSpring* S : {&Nod[0], &Nod[1], &Twist}) S->V = FMath::Clamp(S->V, -560., 560.);
    for (FSpring* S : {&Shift[0], &Shift[1]}) S->V = FMath::Clamp(S->V, -260., 260.);
}

bool FObolonFlinch::Step(float Dt)
{
    double Most = 0;
    auto Run = [&](FSpring& S, double Rate, double Damp) { S.Step(Dt, Rate, Damp); Most = FMath::Max3(Most, FMath::Abs(S.X), FMath::Abs(S.V) * .05); };
    const bool bHard = Kind == Stagger;
    for (FSpring& S : Lean) Run(S, bHard ? 8 : 15, .62);
    for (FSpring& S : Nod) Run(S, 17, .7);
    for (FSpring& S : Shift) Run(S, 6, .85);
    Run(Twist, 11, .7);
    if (Most > .05) return true;
    Reset();
    return false;
}
