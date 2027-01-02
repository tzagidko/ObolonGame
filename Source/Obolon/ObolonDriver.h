#pragma once
#include "CoreMinimal.h"
#include "ObolonMountable.h"

/**
 * Поза водителя «Буханки» и посадка в кабину. Всё — в осях машины: начало на земле под серединой, X вперёд, Y вправо, сантиметры.
 * Числа сняты с модели (Tools/Mounts/van_build.py).
 */
namespace ObolonDriver
{
    /** Как водитель сидит в этом кадре. */
    struct FCab
    {
        FTransform Car;                 // начало машины на земле, с клевком и креном кузова
        float Steer = 0;                // руль, градусов, вправо плюс
        float Gas = 0, Brake = 0, Clutch = 0; // педали, 0–1
        float Shift = 0;                // правая рука на рычаге, 0–1
        float Side = 0, Push = 0;       // боковое ускорение вправо и разгон, м/с²
        float Look = 0;                 // куда смотрит голова, градусов от курса
        float Back = 0;                 // задний ход: смотрит через плечо, 0–1
        float Shake = 0, Time = 0;
    };
    /** За рулём. */
    OBOLON_API FObolonRiderPose AtWheel(const FCab& C);

    /** Посадка длится столько секунд от двери до рук на руле; через правую дверь дольше: герой перебирается на своё место. */
    constexpr float Boards = 3, Crosses = .9f, Leaves = 2.5f;
    OBOLON_API float Length(bool bRight, bool bOut);
    /** Где встать у двери (ступни) и куда лицом. */
    OBOLON_API FTransform Spot(bool bRight);
    /** Секунда посадки T от 0 до Length(bRight, false). На высадке время идёт назад от Leaves. Foot — как стоял рядом, Ride — за рулём. */
    OBOLON_API FObolonRiderPose Board(const FObolonRiderPose& Foot, const FObolonRiderPose& Ride, const FTransform& Car, bool bRight, float T);
    /** Дверь в эту секунду посадки, градусов: 0 закрыта, 62 настежь. */
    OBOLON_API float Door(float T, bool bRight);
    /** Ручка двери, открытой на Angle: снаружи или изнутри. */
    OBOLON_API FVector Handle(bool bRight, float Angle, bool bInside);
    /** Когда рука берётся за ручку, когда дверь хлопает, когда поворачивается ключ. */
    constexpr float TakesAt = .3f, OpensAt = .38f, ShutsAt = 2.32f, KeyAt = 2.5f;
    /** Когда снимает с плеча автомат и когда тот уже стоит у пассажирского сиденья; перед ним — рюкзак. */
    constexpr float LaysAt = 1.05f, LaidAt = 2, PackAt = .78f, PackedAt = 1.5f;
}
