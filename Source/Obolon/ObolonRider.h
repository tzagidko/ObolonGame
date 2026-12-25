#pragma once
#include "CoreMinimal.h"
#include "ObolonMountable.h"

/**
 * Поза человека без готовых клипов. Первая часть решает, что он делает на лошади, на самокате, при посадке и падении (ходьба — в ObolonWalk.h),
 * вторая ставит скелет: корпус, шея, руки и ноги по IK, пальцы. Только математика: без мира и компонентов, поэтому проверяется отдельно.
 * Скелет узнаётся по именам костей (pelvis, spine_01, upperarm_l…), их собственные оси не важны.
 */
namespace ObolonRider
{
    /** Что лошадь сообщает о себе в этот кадр. */
    struct FHorse
    {
        FTransform Saddle;                    // X — вперёд, Z — вверх, в мире
        FVector Rein[2], Stirrup[2];          // лево, право
        float Gaits[4] = {1, 0, 0, 0};        // доли шага, рыси, кентера, галопа
        float Move = 0, Phase = 0;            // 0 стоит — 1 идёт; фаза шага 0–1
        float Acceleration = 0, TurnRate = 0, Slope = 0, Yaw = 0;
        float Air = 0, Leap = 0;              // доля прыжка и его кадр: 0 толчок, 0,5 верх, 1 касание
        float Time = 0;
    };
    struct FScooter
    {
        FTransform Board;                     // начало на земле, с наклоном и тангажом
        FVector Grip[2], Foot[2];
        float Share = 0, Push = 0, Lean = 0, Squat = 0, Steer = 0, Time = 0;
        float Shake = 0;                      // дрожь от покрытия и износа, 0–1
    };
    OBOLON_API FObolonRiderPose OnHorse(const FHorse& H);
    OBOLON_API FObolonRiderPose OnScooter(const FScooter& S);
    /** Стоит на земле лицом по Yaw. */
    OBOLON_API FObolonRiderPose Stand(const FVector& Ground, float Yaw);
    /** Летит, падает плашмя, лежит и встаёт. Flat — насколько лежит, Drop — коснулся земли, Up — встаёт, Flail — машет руками. Flat меньше нуля — лежит на спине, ногами по Yaw. */
    OBOLON_API FObolonRiderPose Tumble(const FVector& Middle, const FVector& Ground, float Yaw, float Time, float Flat, float Drop, float Up, float Flail);
    /** Посадка: Part от 0 (стоит рядом) до 1 (в седле). Высадка — то же в обратную сторону. */
    OBOLON_API FObolonRiderPose Climb(const FObolonRiderPose& Foot, const FObolonRiderPose& Ride, const FTransform& Seat, bool bHorse, float Part);
    /** Как держат. Порядок — как в EObolonHold: файл оружия хранит то же число. */
    enum class EHold : uint8 { Long, Bullpup, Short, Pistol, Knife, Fists, Throw };
    /** Что делают руки при перезарядке. Порядок — как в EObolonReloadStyle. */
    enum class EReload : uint8 { Magazine, Rock, Rear, Cylinder, Break, Clip };
    enum class EBlow : uint8 { None, SlashRight, SlashLeft, Thrust, Heavy, PunchRight, PunchLeft, PunchHeavy };
    /** Как держат оружие: всё, что верхней части тела нужно знать о стрельбе. Заполняет AObolonCharacter из UObolonArsenal. */
    struct FCarry
    {
        FRotator Aim = FRotator::ZeroRotator; // куда смотрит ствол, в мире
        float Yaw = 0;                        // курс тела
        float Ready = 0;                      // 0 — ствол опущен, 1 — приклад у плеча
        float Low = 0;                        // бег: оружие поперёк груди
        float Reload = 0, Raise = 0;          // середина перезарядки; 1 — ещё не достал
        float Kick = 0;                       // откат, см
        FVector Fore = FVector(30, 0, 1);     // за что держится левая рука, от рукояти
        FVector Sway = FVector::ZeroVector;   // качание от шага: вперёд, вправо, вверх, см
        float Stock = 30;                     // от рукояти до затылка приклада, см
        EHold Hold = EHold::Long;
        float Blade = 30;                     // насколько корпус боком к цели
        FVector ReadyOffset = FVector::ZeroVector, LowOffset = FVector::ZeroVector;
        EReload Style = EReload::Magazine;
        float ReloadAt = 0;                   // ход перезарядки 0–1, 0 — не идёт
        float Bolt = 0;                       // ход ручного затвора после выстрела 0–1, 0 — не идёт
        FVector Magazine = FVector(12, -2, -13), Action = FVector(2, 3, 7); // точки оружия, от рукояти
        // Достаёт и убирает: 1 — оружие ещё (уже) на своём месте на теле, 0 — в рабочем положении.
        bool bPlace = false;
        FTransform Place;
        float Away = 0;
        // Ближний бой и бросок
        EBlow Blow = EBlow::None;
        float BlowAt = 0;
        float Toss = 0;                       // 0 — замах, до 1 — бросил и рука опустилась
        bool bTossing = false;
        float Guard = 0;                      // блок: руки закрывают голову и грудь
    };
    /** Что получилось, кроме позы. */
    struct FHeld
    {
        FTransform Gun;                       // рукоять и поворот оружия в мире
        float HandOff = 0;                    // правая рука занята затвором: оружие держит левая
        FVector MagazineShift = FVector::ZeroVector; // на сколько магазин уехал вместе с левой рукой, в осях оружия
        bool bMagazineGone = false;           // прежний уже в подсумке, новый ещё не достал
        float Open = 0;                       // затвор, барабан, стволы: 0 закрыто, 1 открыто
    };
    /** Кладёт в руки оружие: разворачивает грудь, ставит обе кисти. */
    OBOLON_API FHeld Carry(FObolonRiderPose& P, const FCarry& C);
    /** Рукой к точке мира, Weight 0–1: подбор, стойка, верстак. Дальше длины руки не тянется. bLeft — левой: в правой оружие. */
    OBOLON_API void Reach(FObolonRiderPose& P, const FVector& Point, float Yaw, float Weight, bool bLeft = false);
    /** Перевязка и укол: левое предплечье перед грудью, правая рука работает над ним. */
    OBOLON_API void Treat(FObolonRiderPose& P, float Yaw, float Time, float Weight);
    /** Тело качнуло попаданием: Push — в мире, длина 0–1. */
    OBOLON_API void Flinch(FObolonRiderPose& P, const FVector& Push);
    /** Кисть правой руки относительно оружия. */
    OBOLON_API FQuat GripTurn();
    OBOLON_API FObolonRiderPose Mix(const FObolonRiderPose& A, const FObolonRiderPose& B, float Part);
}

/** Ставит скелет в позу. Повороты и места — в пространстве компонента. */
class OBOLON_API FObolonRiderRig
{
public:
    enum EBone
    {
        Pelvis, Spine1, Spine2, Spine3, Neck, Head,
        Clavicle, UpperArm, LowerArm, Hand, Thigh, Calf, Foot,       // левые; правые — следом, через Side
        ClavicleR, UpperArmR, LowerArmR, HandR, ThighR, CalfR, FootR,
        LidTop, LidBottom, LidTopR, LidBottomR,
        Fingers,                                                     // по три сустава: большой, указательный, средний, безымянный, мизинец; левая и правая
        Toes = Fingers + 30, ToesR,                                  // пальцы ног, если они в скелете есть
        Count
    };
    static constexpr int32 Side = ClavicleR - Clavicle;
    static FName NameOf(int32 Bone);

    /** Места суставов в исходной позе. false — скелет не подходит. */
    bool Init(TFunctionRef<bool(FName, FVector&)> Find);
    bool IsReady() const { return bReady; }
    /** Origin — где в мире начало компонента. */
    void Solve(const FObolonRiderPose& P, const FVector& Origin);

    /** Переход к этой позе от From: 0 — From, 1 — своя. Shift — на сколько начало компонента From выше, в мире. */
    void BlendFrom(const FObolonRiderRig& From, const FVector& Shift, float Part);

    /** Поворот кости от исходной позы. */
    FQuat Turn[Count];
    FVector PelvisAt = FVector::ZeroVector;
    /** Где оказались суставы. */
    FVector At[Count];
    FVector Rest[Count];
    /** Подушечки ступней в исходной позе. */
    FVector RestToe[2];
    const FQuat& GetRestBody() const { return RestBody; }
    /** Ставит сустав Bone туда, где он держится за Parent. */
    void Child(int32 Bone, int32 Parent) { At[Bone] = At[Parent] + Turn[Parent].RotateVector(Rest[Bone] - Rest[Parent]); }
    /** Пальцы: 0 — раскрыты, 1 — кулак. */
    void Grasp(int32 S, float Grip);
    /** От запястья до середины кулака. */
    FVector Hold[2];
    /** Кулак там, где он оказался: место — середина ладони, поворот — как HandTurn. В пространстве компонента. */
    FTransform GetPalm(int32 S) const;

private:
    void Arm(const FObolonRiderPose& P, int32 S, const FVector& Origin);
    void Leg(const FObolonRiderPose& P, int32 S, const FVector& Origin);

    FQuat RestBody = FQuat::Identity, RestHand[2], RestFoot[2];
    FVector Palm[2], Along[2];
    bool bReady = false;
};
