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
    /** Хват. Порядок тот же, что у EObolonHold. */
    enum class EGrasp : uint8 { Long, Pistol, Knife, Fists, Throw };
    /** Что делает левая рука при перезарядке. Порядок тот же, что у EObolonReload. */
    enum class ELoad : uint8 { Magazine, PistolMagazine, Revolver, Clip, Shells, None };
    /** Как держат оружие: всё, что верхней части тела нужно знать о стрельбе. Заполняет AObolonCharacter из UObolonArsenal. */
    struct FCarry
    {
        EGrasp Grasp = EGrasp::Long;
        ELoad Load = ELoad::Magazine;
        FRotator Aim = FRotator::ZeroRotator; // куда смотрит ствол, в мире
        float Yaw = 0;                        // курс тела
        float Ready = 0;                      // 0 — ствол опущен, 1 — приклад у плеча или пистолет на вытянутых руках
        float Move = 0;                       // 0 стоит, 1 идёт: рука с коротким оружием машет меньше
        float Low = 0;                        // бег: длинное оружие поперёк груди
        float Loading = -1;                   // перезарядка 0..1, меньше нуля — её нет
        float Stow = 0;                       // смена: 1 — рука у кобуры, оружия ещё или уже не видно
        float Kick = 0;                       // откат, см
        float Lift = 0;                       // пистолет вскинут: рука проскакивает цель вверх и оседает на неё, 0..1
        int32 Trick = 0;                      // редкое движение с опущенным пистолетом: 1 — подбросил и поймал, 2 — осмотрел, 3 — крутит на пальце
        float Time = 0;                       // сколько секунд оно идёт
        float Swing = -1;                     // удар или бросок 0..1, меньше нуля — его нет
        int32 Blow = 0;                       // который по счёту: удары чередуются
        float Bolt = -1, Pump = 0;            // продольный затвор 0..1; цевьё помпы отведено назад 0..1
        bool bOne = false;                    // целится с одной руки, левая свободна: револьвер, маузер
        bool bFore = false;                   // короткое, но с цевьём: обрез
        bool bPlace = false;                  // не бросают, а ставят
        FVector Fore = FVector(30, 0, 1);     // за что держится левая рука, от рукояти
        FVector LoadAt = FVector(12, 0, -13); // горловина магазина, барабан, окно обоймы
        FVector Rack = FVector(8, 0, 6);      // затвор
        FVector Sway = FVector::ZeroVector;   // качание от шага: вперёд, вправо, вверх, см
        float Stock = 30;                     // от рукояти до затылка приклада, см
    };
    struct FHeld
    {
        bool bFree = false; // правая кисть сошла с рукояти: оружие стоит там, где вернул Carry
        bool bItem = false; // в левой ладони магазин, обойма или патроны
    };
    /** Кладёт в руки оружие: разворачивает грудь, ставит обе кисти. Возвращает место рукояти и поворот оружия в мире. */
    OBOLON_API FTransform Carry(FObolonRiderPose& P, const FCarry& C, FHeld* Held = nullptr);
    /** Кулаки не заходят в грудь: переход идёт по прямой, а рука — вокруг тела. */
    OBOLON_API void Clear(FObolonRiderPose& P, float Yaw, double Trunk = 19);
    /** Сколько длится редкое движение, с. */
    inline float TrickSeconds(int32 Trick) { return Trick == 1 ? 2.12f : Trick == 2 ? 1.9f : 2.45f; }
    /** Левая ладонь на рукояти пистолета, от рукояти. */
    inline FVector PistolCup() { return FVector(2.1, -2.2, -2.6); }
    /** Кисть правой руки относительно оружия. */
    OBOLON_API FQuat GripTurn();
    OBOLON_API FObolonRiderPose Mix(const FObolonRiderPose& A, const FObolonRiderPose& B, float Part);
}

/**
 * Переход между действиями рук. Прервали перезарядку, сменили оружие, ударили посреди подъёма — разница с прежней позой тает за доли секунды.
 * Всё считается от таза и курса тела, поэтому ходьба и поворот рук не отрывают.
 */
struct OBOLON_API FObolonSettle
{
    void Reset() { bReady = false; }
    /** bCalm — пока меняет оружие и пока тает разница, кисть не быстрее живой: лучше отстанет, чем дёрнется. */
    /** Key — чем заняты руки. Сменился — переход начинается от того, что было видно в прошлом кадре. */
    void Apply(FObolonRiderPose& P, float Yaw, uint32 Key, float Dt, float Seconds, bool bCalm);
    float GetLeft() const { return Left; }
private:
    struct FState { FVector At[2]; FQuat Turn[2], Body, Head; float Twist = 0, Elbows = 0, Plumb = 0, Grip[2] = {0, 0}, Index = 0; };
    FState Last, Off;
    uint32 Was = 0;
    float Left = 0, Time = 1;
    bool bReady = false, bLate[2] = {false, false};
};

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
    void Grasp(int32 S, float Grip, float Index = 0);
    /** От запястья до середины кулака. */
    FVector Hold[2];
    /** Кулак там, где он оказался: место — середина ладони, поворот — как HandTurn. В пространстве компонента. */
    FTransform GetPalm(int32 S) const;
    /** На сколько кисть довёрнута в хвате: поворот ладони * Slack — тот HandTurn, который просила поза. */
    FQuat Slack[2] = {FQuat::Identity, FQuat::Identity};

private:
    void Arm(const FObolonRiderPose& P, int32 S, const FVector& Origin);
    void Leg(const FObolonRiderPose& P, int32 S, const FVector& Origin);

    FQuat RestBody = FQuat::Identity, RestHand[2], RestFoot[2];
    FVector Palm[2], Along[2], Lean[2] = {FVector::ZeroVector, FVector::ZeroVector}; // куда кисть уже довёрнута
    bool bReady = false;
};
