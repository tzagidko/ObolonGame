#pragma once
#include "CoreMinimal.h"
#include "ObolonMountable.h"

/** Плавная величина: догоняет цель без рывка в начале и без перелёта, одинаково при любой частоте кадров. */
struct OBOLON_API FObolonEase
{
    float At = 0, Speed = 0;
    void Set(float To) { At = To; Speed = 0; }
    float Step(float To, float Dt, float Rate);
};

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
    enum class EReload : uint8 { Magazine, Rock, Rear, Cylinder, Break, Clip, Slide };
    enum class EBlow : uint8 { None, SlashRight, SlashLeft, Thrust, Heavy, PunchRight, PunchLeft, PunchHeavy, Butt };
    /** Как держат оружие: всё, что верхней части тела нужно знать о стрельбе. Заполняет AObolonCharacter из UObolonArsenal. */
    struct FCarry
    {
        EHold Hold = EHold::Long;
        EReload Style = EReload::Magazine;
        FRotator Aim = FRotator::ZeroRotator; // куда смотрит ствол, в мире
        float Yaw = 0;                        // курс тела
        float Ready = 0;                      // 0 — ствол опущен, 1 — приклад у плеча или пистолет на вытянутых руках
        float Move = 0;                       // 0 стоит, 1 идёт: рука с пистолетом машет меньше
        float Low = 0;                        // бег: длинное оружие поперёк груди
        float Reload = 0, Raise = 0;          // середина перезарядки; 1 — ещё не достал из рюкзака
        float ReloadAt = 0;                   // ход перезарядки 0–1, 0 — не идёт
        float Kick = 0;                       // откат, см
        float Lift = 0;                       // пистолет вскинут: рука проскакивает цель вверх и оседает на неё, 0–1
        int32 Trick = 0;                      // редкое движение с опущенным пистолетом: 1 — подбросил и поймал, 2 — осмотрел, 3 — крутит на пальце
        float Time = 0;                       // сколько секунд оно идёт
        float Bolt = 0;                       // ход ручного затвора после выстрела 0–1, 0 — не идёт
        bool bOne = false;                    // целится с одной руки, левая свободна: револьвер, маузер
        FVector Fore = FVector(30, 0, 1);     // за что держится левая рука, от рукояти
        FVector Sway = FVector::ZeroVector;   // качание от шага: вперёд, вправо, вверх, см
        float Stock = 30;                     // от рукояти до затылка приклада, см
        float Blade = 30;                     // насколько корпус боком к цели; меньше нуля — вперёд правым плечом
        FTransform Well;                      // место магазина, патронов или обоймы у открытого оружия, от рукояти
        float MagazineLow = -16;              // где у магазина низ, от его места
        FVector Knob[3] = {FVector(12, 4, 5), FVector(12, 4, 5), FVector(6, 4, 5)}; // рукоять затвора: закрыт, повёрнут, отведён
        FVector Hinge = FVector::ZeroVector;  // ось, на которой падают стволы, и насколько
        FRotator Swing = FRotator::ZeroRotator;
        FVector ReadyOffset = FVector::ZeroVector, LowOffset = FVector::ZeroVector;
        FVector Magazine = FVector(12, 0, -4), Action = FVector(2, 0, 5), Rack = FVector(4, 0, 6); // от рукояти: горловина магазина или барабан, затвор, место ладони на затворе
        FVector Ring = FVector(5.5, 0, .8);   // середина спусковой скобы пистолета
        FVector Seat = FVector::ZeroVector;  // где на рукояти стоит середина ладони, в осях оружия
        // Достаёт и убирает: 1 — оружие ещё (уже) на своём месте на теле, 0 — в рабочем положении.
        bool bPlace = false;
        FTransform Place;
        bool bLeft = false;                   // висит у левого бока: снимает и вешает левая рука
        bool bBack = false;                   // место за спиной, а не на поясе: разные движения, ObolonDraw.cpp
        bool bStows = false;                  // убирает, а не достаёт
        bool bCase = false;                   // место — чехол у седла, герой стоит рядом с лошадью
        bool bClimbs = false;                 // убирает, чтобы залезть: левая рука ждёт края перед грудью, а не уходит к бедру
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
        bool bFree = false;                   // оружие не в кулаке: летит, крутится на пальце
        bool bSpins = false;                  // крутится на указательном
        float Toss = 0;                       // насколько оно уже вышло из кулака: 1 — летит или висит на пальце
        bool bPath = false;                   // достаёт или убирает: оружие идёт своим путём, а кисти поставлены на него
        float HandOff = 0;                    // правая рука занята затвором: оружие держит левая
        FVector MagazineShift = FVector::ZeroVector; // на сколько магазин уехал вместе с левой рукой, в осях оружия
        bool bItem = false;                   // у пистолета он в ладони и поворачивается вместе с ней
        FTransform Grab;                      // где ладонь, когда он на своём месте, в осях оружия
        FVector Slide = FVector(0, 0, -1);    // куда он выходит из гнезда, в своих осях
        float Sink = 0;                       // на сколько он уходит внутрь дальше своего места: патроны из обоймы
        float Near = 6;                       // ладонь дальше этого в стороне от гнезда — он целиком в ней
        float Deep = 3;                       // и сколько сантиметров идёт прямо, прежде чем его можно повернуть
        bool bFixed = false;                  // длинное оружие: предмет у гнезда идёт по Item, а в руке — с ладонью, Loose 0–1
        FTransform Item;
        float Loose = 0;
        bool bRight = false;                  // он в правой руке: обойма Kar98k
        bool bSpent = false;                  // в направляющих стоит пустая обойма
        bool bMagazineGone = false;           // прежний выпал, новый ещё не достал
        float Open = 0;                       // затвор, барабан, стволы: 0 закрыто, 1 открыто
    };
    /** Кладёт в руки оружие: разворачивает грудь, ставит обе кисти. */
    OBOLON_API FHeld Carry(FObolonRiderPose& P, const FCarry& C);
    /** То же для пистолета: свои прицеливание, перезарядка и редкие движения (ObolonCarry.cpp). */
    OBOLON_API FHeld Pistol(FObolonRiderPose& P, const FCarry& C);
    /** Где на подъёме левая рука ждёт края: перед грудью. */
    inline FVector EdgeWait(const FObolonRiderPose& P, const FQuat& Way) { return P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, -17, 44)) + Way.RotateVector(FVector(31, 5, -9)); }
    /** Длинное оружие со спины и на спину. Fore — где на нём левая ладонь, Free — руки без оружия (ObolonDraw.cpp). */
    OBOLON_API void FromBack(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Fore, const FObolonRiderPose& Free);
    /** Пистолет, нож и всё, что висит на поясе. */
    OBOLON_API void FromBelt(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FQuat& Way, const FObolonRiderPose& Free);
    /** Чехол у седла, стоя рядом с лошадью. */
    OBOLON_API void FromCase(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Fore, const FObolonRiderPose& Free);
    /** Из седла: со спины в чехол или из него. Worn — место на теле, Case — в чехле, всё в мире. */
    struct FSaddleMove { FTransform Worn, Case; FVector Fore = FVector(28, 0, 1); float At = 0; bool bIn = true, bLeft = false; };
    /** Ставит руки и корпус всадника, возвращает рукоять оружия. */
    OBOLON_API FTransform AtSaddle(FObolonRiderPose& P, const FSaddleMove& M);
    /** Когда рука берётся за детали, доля перезарядки: открыл, вынул, вставил, закрыл. По ней же играют звуки. Spill — выпал пустой магазин или гильзы; First и Next — патроны по одному, 0 — не по одному. */
    struct FLoadCues { float Start, Out, In, End, Spill = 0, First = 0, Next = 0; };
    OBOLON_API FLoadCues CuesOf(EReload Style, EHold Hold);
    /** Насколько длинное оружие в рабочем положении для перезарядки, 0–1; само положение; руки на магазине и затворе; редкие движения (ObolonLoad.cpp). */
    OBOLON_API float LoadWork(const FCarry& C);
    void LoadPose(FObolonRiderPose& P, const FCarry& C, const FVector& Shoulder, const FQuat& Way, float Up, FVector& Grip, FQuat& Turn);
    void LoadLong(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Left, const FVector& Right, const FQuat& Way, const FVector& Fore);
    void IdleLong(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Left, const FVector& Right, const FQuat& Way, const FVector& Fore);
    FLoadCues LongCues(EReload Style);
    /** Какую часть хода затвора занимает поворот рукояти, если он её поворачивает. */
    constexpr float LiftPart = .28f;
    /** Место магазина в осях оружия. Home — его гнездо, Palm — левая ладонь сейчас: из гнезда он выходит прямо и только потом поворачивается вместе с рукой. */
    OBOLON_API FTransform ItemAt(const FHeld& H, const FTransform& Home, const FTransform& Palm);
    /** Сколько длится редкое движение, с. */
    inline float TrickSeconds(int32 Trick) { return Trick == 1 ? 2.12f : Trick == 2 ? 1.9f : 2.45f; }
    /** Левая ладонь на рукояти пистолета, от рукояти. */
    inline FVector PistolCup() { return FVector(2.1, -2.2, -2.6); }
    /** Кулаки не заходят в грудь: переход идёт по прямой, а рука — вокруг тела. */
    OBOLON_API void Clear(FObolonRiderPose& P, float Yaw, double Trunk = 19);
    /** Рукой к точке мира, Weight 0–1: подбор, стойка, верстак. Дальше длины руки не тянется. bLeft — левой: в правой оружие. */
    OBOLON_API void Reach(FObolonRiderPose& P, const FVector& Point, float Yaw, float Weight, bool bLeft = false);
    /** Перевязка и укол: левое предплечье перед грудью, правая рука работает над ним. */
    OBOLON_API void Treat(FObolonRiderPose& P, float Yaw, float Time, float Weight);
    /** Облокотился на край: Edge — верх подоконника, X наружу. Ступни стоят, таз отходит назад, предплечья ложатся на край. */
    OBOLON_API void LeanOver(FObolonRiderPose& P, const FTransform& Edge, float Time, float Weight);
    /** Сидит на краю лавки: Edge — передний верхний край сиденья, X — куда смотрит сидящий. */
    OBOLON_API void SitDown(FObolonRiderPose& P, const FTransform& Edge, float Time, float Weight);
    /** Прислонился спиной: Room — сколько от спины до стены, см. */
    OBOLON_API void LeanBack(FObolonRiderPose& P, float Yaw, float Room, float Time, float Weight);
    /** Одна рука в заданное место мира: кулак, его поворот и насколько сжаты пальцы. */
    OBOLON_API void Take(FObolonRiderPose& P, int32 S, const FVector& At, const FQuat& Turn, float Grip, float Weight);
    /** Тело качнуло попаданием: Push — в мире, длина 0–1. */
    OBOLON_API void Flinch(FObolonRiderPose& P, const FVector& Push);
    /** Реакция по месту попадания: Limb 0 и 1 — левая и правая рука, 2 и 3 — ноги, 4 — голова. Size — сила толчка, 0–1. */
    OBOLON_API void Wince(FObolonRiderPose& P, int32 Limb, float Yaw, float Size);
    /** Хромает: на раненую ногу S опирается коротко и мягко. Phase — фаза шага (0 — касание левой), Going — насколько идёт, 0–1. */
    OBOLON_API void Favour(FObolonRiderPose& P, int32 S, float Yaw, float Phase, float Going, float Weight);
    /** Жест левой рукой: что показывает и куда. */
    enum class ESign : uint8 { There, Stop, Come };
    OBOLON_API void Signal(FObolonRiderPose& P, ESign Sign, const FVector& To, float Yaw, float Time, float Weight);
    /** Отдых: сидит, спит на спине, греет руки, курит. Ground — земля под ним, Seat — высота сиденья, см. */
    enum class ERest : uint8 { None, Sit, Sleep, Warm, Smoke };
    OBOLON_API void Rest(FObolonRiderPose& P, ERest Kind, const FVector& Ground, float Seat, float Yaw, float Time, float Weight);
    /** Кисть правой руки относительно оружия. */
    OBOLON_API FQuat GripTurn();
    /** Крутится на указательном. Hold — где рукоять стояла бы в кулаке, Ring — середина скобы, On — насколько оружие уже на пальце. */
    FTransform Spun(const FTransform& Hold, const FVector& Ring, float On, double Angle);
    OBOLON_API FObolonRiderPose Mix(const FObolonRiderPose& A, const FObolonRiderPose& B, float Part);
}

/**
 * Переход между действиями рук. Прервали перезарядку, сменили оружие, начали движение посреди другого — разница с прежней позой тает, а не пропадает рывком.
 * Всё считается от таза и курса тела, поэтому ходьба и поворот рук не отрывают.
 */
struct OBOLON_API FObolonSettle
{
    void Reset() { bReady = false; Left = 0; }
    /** Key — чем заняты руки. Сменился — переход начинается от того, что было видно в прошлом кадре. bClear — кулаки обходят тело; у места оружия на теле это не нужно. */
    /** Gun — оружие, которое в этот момент идёт своим путём: сдвигается вместе с руками. bNew — это уже другое оружие, оно стоит на своём месте. */
    /** bSwap — меняет оружие: кисть идёт прямо от прежнего места к новому, а не добавкой к новому движению. */
    void Apply(FObolonRiderPose& P, float Yaw, uint32 Key, float Dt, float Seconds, bool bClear, FTransform* Gun = nullptr, bool bNew = false, bool bSwap = false);
    float GetLeft() const { return Left; }
    /** 1 — ещё прежняя поза, 0 — перешёл. */
    float GetWeight() const { return FMath::SmoothStep(0.f, 1.f, Left / FMath::Max(.01f, Time)); }
private:
    struct FState { FVector At[2], From[2], Gun = FVector::ZeroVector; FQuat Turn[2], Body, Head, GunTurn = FQuat::Identity; float Twist = 0, Elbows = 0, Plumb = 0, Wrist = 0, Loose = 0, Grip[2] = {0, 0}, Index = 0; };
    FState Last, Off;
    uint32 Was = 0;
    float Left = 0, Time = 1;
    bool bReady = false;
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
    /** Origin — где в мире начало компонента. Dt — сколько прошло с прошлой позы; 0 — та же секунда, поза уточнилась. */
    void Solve(const FObolonRiderPose& P, const FVector& Origin, float Dt = 0);
    /** Где в этой позе окажется кость от Pelvis до Head, ещё до Solve: в мире, место — начало координат стоящего человека (вперёд, вправо, вверх от земли под ним). Точка тела — TransformPositionNoScale её места на стоящем. */
    FTransform Ahead(const FObolonRiderPose& P, int32 Bone) const;
    /** Подушечки указательного и среднего пальца от середины ладони, в осях HandTurn: чем рука касается, когда она сжата на Grip. */
    FVector GetPads(int32 S, float Grip) const;
    /** Следующая поза ничего не продолжает: другой хозяин, встал после падения. */
    void Forget() { Past[0] = Past[1] = FPast(); Digits[0] = Digits[1] = FDigits(); }

    /** Переход к этой позе от From: 0 — From, 1 — своя. Shift — на сколько начало компонента From выше, в мире. */
    void BlendFrom(const FObolonRiderRig& From, const FVector& Shift, float Part);

    /** Ведёт запястье S к To (в пространстве компонента): плечо и локоть подстраиваются, поворот кисти прежний. Nudge — куда при этом отвести локоть, см. */
    void Pull(int32 S, const FVector& To, float Part, const FVector& Nudge = FVector::ZeroVector);

    /** Отводит всю руку S вбок от плеча вокруг оси Around на Angle радиан: кисть, локоть и пальцы поворачиваются вместе. */
    void Spread(int32 S, const FVector& Around, float Angle);

    /** Ставит ступню S опорой в Sole: бедро и голень подстраиваются, колено смотрит туда же, поворот ступни прежний. Soft — за сколько сантиметров до прямой ноги она начинает отставать от цели: колено не щёлкает. */
    void Stand(int32 S, const FVector& Sole, float Soft = 0);
    /** Опора ступни S и её поворот — как FObolonRiderPose::Foot и FootTurn. В пространстве компонента. */
    FTransform GetSole(int32 S) const;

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
    /**
     * Пальцы: 0 — раскрыты, 1 — кулак. Fit — каждый палец сам по себе; понимает его только модель, у которой известны свои оси пальцев.
     * Dt — сколько прошло: средний, безымянный и мизинец закрываются один за другим. Меньше нуля — сразу.
     */
    void Grasp(int32 S, float Grip, float Index = 0, float Pinch = 0, const FObolonFingers* Fit = nullptr, float Dt = -1);
    /** Оси суставов пальцев в исходной позе, по 15 на руку, по порядку EBone: X — сгиб, Z — в сторону, Y — вокруг пальца. */
    void SetHinges(TConstArrayView<FQuat> In);
    bool HasHinges() const { return bHinges; }
    /** От запястья до середины кулака. */
    FVector Hold[2];
    /** Кулак там, где он оказался: место — середина ладони, поворот — как HandTurn. В пространстве компонента. */
    FTransform GetPalm(int32 S) const;
    /** Кончик пальца: 0 — большой, 1 — указательный и дальше по порядку. В пространстве компонента. */
    FVector GetTip(int32 S, int32 Finger) const;
    /** На сколько кисть довёрнута в хвате: поворот ладони * Slack — тот HandTurn, который просила поза. */
    FQuat Slack[2] = {FQuat::Identity, FQuat::Identity};

private:
    void Arm(const FObolonRiderPose& P, int32 S, const FVector& Origin);
    void Trunk(const FObolonRiderPose& P, const FVector& Origin, FQuat* Turns, FVector* Places) const;
    void Leg(const FObolonRiderPose& P, int32 S, const FVector& Origin);
    void Nip(int32 S, float Pinch);

    FQuat RestBody = FQuat::Identity, RestHand[2], RestFoot[2];
    FVector RestElbow[2]; // куда смотрит локоть в исходной позе: туда рука и гнётся
    /** Рука в прошлом кадре, в осях груди: линия от плеча к кисти, куда отвес тянул локоть, как быстро он шёл вокруг линии, насколько скручен рукав. Off и Roll — сколько от прежнего ещё осталось. */
    struct FPast { FVector Line = FVector::ZeroVector, Bend = FVector::ZeroVector; FQuat Local = FQuat::Identity, Went = FQuat::Identity; FVector Around = FVector::UpVector; float Seen = 0; double Twist = 0; FObolonEase Off, Roll, Fist; bool bKnown = false; } Past[2];
    float Passed = 0;
    FQuat JointAxes[30];
    bool bHinges = false;
    struct FDigits { float By[5][FObolonFingers::Parts] = {}; bool bKnown = false; } Digits[2];
    FVector Palm[2], Along[2], Lean[2] = {FVector::ZeroVector, FVector::ZeroVector}; // куда кисть уже довёрнута
    bool bReady = false;
};
