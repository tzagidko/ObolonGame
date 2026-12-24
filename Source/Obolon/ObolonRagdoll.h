#pragma once
#include "CoreMinimal.h"
#include "ObolonRider.h"

/**
 * Физика падения без Physics Asset: суставы — шары, кости — жёсткие связи, анатомия — пределы сгибов.
 * Каждый шар каждый шаг проходит путь проверкой столкновения, поэтому сквозь стену или землю не попадает при любой скорости.
 * Только математика: столкновения приходят функцией FSweep, поэтому проверяется отдельно от движка.
 */
class OBOLON_API FObolonRagdoll
{
public:
    /** Путь шара From → To. true — упёрся: Hit — где остановился его центр, Normal — от преграды. */
    using FSweep = TFunctionRef<bool(const FVector& From, const FVector& To, float Size, FVector& Hit, FVector& Normal)>;
    virtual ~FObolonRagdoll() {}

    void Step(float Dt, FSweep Sweep);
    bool IsActive() const { return Nodes.Num() > 0; }
    void Stop() { Nodes.Reset(); Rods.Reset(); Gaps.Reset(); }
    /** Сколько секунд падает и сколько уже почти не движется. */
    float GetTime() const { return Time; }
    float GetStill() const { return Still; }
    /** Самый сильный удар о преграду с прошлого вызова, см/с. */
    float TakeHit() { const float V = Blow; Blow = 0; return V; }
    int32 Num() const { return Nodes.Num(); }
    FVector GetNode(int32 I) const { return Nodes[I].At; }
    float GetSize(int32 I) const { return Nodes[I].Size; }
    /** Насколько растянута самая растянутая связь, доля длины. */
    float GetStretch() const;

    /** Отскок от стен и от земли, трение, доля отдачи от стены, которую получает всё тело. */
    float Bounce = .5f, GroundBounce = .15f, Friction = .35f, Recoil = .6f;
    /** Чужое тело: середина и радиус. Узлы его обходят. */
    struct FBall { FVector At; double Size; };
    TArray<FBall> Others;
    /** Шары этого тела: корпус, шея, голова. */
    virtual void GetBalls(TArray<FBall>& Out) const { Out.Reset(); }

protected:
    struct FNode { FVector At, Was, Speed; float Size = 5, Light = 1; bool bTouch = false; }; // Light — обратная масса
    struct FRod { int32 A, B; double Length; float Stiff; };
    struct FGap { int32 A, B; double Least; };
    TArray<FNode> Nodes;
    TArray<FRod> Rods;
    TArray<FGap> Gaps; // не ближе

    /** Связи, промежутки и пределы сгибов. */
    void Relax(int32 Passes);
    void Reset(FSweep Sweep, const FVector& Safe);
    /** С этой секунды тело успокаивается, если уже лежит. */
    float CalmAt = .8f;
    int32 Node(const FVector& At, float Size, float Light);
    void Rod(int32 A, int32 B, double Length, float Stiff = 1) { Rods.Add({A, B, Length, Stiff}); }
    void Gap(int32 A, int32 B, double Least) { Gaps.Add({A, B, Least}); }
    /** Сдвигает узел A на Way, а B и C — навстречу, по массам. */
    void Push(int32 A, const FVector& Way, int32 B, int32 C);
    /** Середина Mid должна выступать от линии Top — End в сторону Out: колено не гнётся назад. */
    void Hinge(int32 Top, int32 Mid, int32 End, const FVector& Out, float Stiff = .5f);
    /** Проекция кости Top → End на Axis держится в пределах Low — High, доли длины. */
    void Swing(int32 Top, int32 End, const FVector& Axis, double Low, double High, double Length, int32 Anchor);
    /** Пределы сгибов: зовётся на каждом проходе. */
    virtual void Limit() = 0;
    /** Свои силы тела: добавка к скоростям за шаг. */
    virtual void Drive(double H) {}
    /** Разгоняет узлы: общая скорость и вращение вокруг Centre, радианы в секунду. */
    void Launch(const FVector& Velocity, const FVector& Spin, const FVector& Centre);

private:
    float Time = 0, Still = 0, Blow = 0, Carry = 0;
};

/** Всадник. */
class OBOLON_API FObolonRiderBody : public FObolonRagdoll
{
public:
    enum ENode { HipL, HipR, Belly, ShoulderL, ShoulderR, Head, ElbowL, WristL, KneeL, AnkleL, ToeL, ElbowR, WristR, KneeR, AnkleR, ToeR };
    static constexpr int32 Side = ElbowR - ElbowL;
    /** Начинает с позы, в которой сейчас скелет. Origin — начало его компонента в мире, Safe — точка, где стены точно нет. */
    void Start(const FObolonRiderRig& Rig, const FVector& Origin, const FVector& Velocity, const FVector& Spin, const FVector& Safe, FSweep Sweep);
    /** Ставит скелет по телу. */
    void Apply(FObolonRiderRig& Rig, const FVector& Origin) const;
    /** Лежит лицом вниз; куда смотрит голова или, на спине, ноги — туда он и встанет лицом. */
    bool IsProne() const { return Front(false).Z < 0; }
    float GetYaw() const;
    FVector GetPelvis() const { return (Nodes[HipL].At + Nodes[HipR].At) / 2; }
protected:
    virtual void Limit() override;
private:
    FVector Right(bool bChest) const { return ((bChest ? Nodes[ShoulderR].At - Nodes[ShoulderL].At : Nodes[HipR].At - Nodes[HipL].At)).GetSafeNormal(); }
    FVector Up(bool bChest) const { return (bChest ? (Nodes[ShoulderL].At + Nodes[ShoulderR].At) / 2 - Nodes[Belly].At : Nodes[Belly].At - GetPelvis()).GetSafeNormal(); }
    FVector Front(bool bChest) const { return FVector::CrossProduct(Right(bChest), Up(bChest)).GetSafeNormal(); }
    double Thigh = 42, Shin = 40, Upper = 30, Lower = 28;
};

/** Лошадь. Скелет Ruska: имена костей — в ObolonRagdoll.cpp. */
class OBOLON_API FObolonHorseBody : public FObolonRagdoll
{
public:
    enum ENode { HipL, HipR, ShoulderL, ShoulderR, Belly, NeckMid, Poll, Nose, ElbowL, KneeL, FetlockL, HoofL, StifleL, HockL, HeelL, ToeL, ElbowR, KneeR, FetlockR, HoofR, StifleR, HockR, HeelR, ToeR, NumNodes };
    static constexpr int32 Side = ElbowR - ElbowL;
    /** Кости, которыми управляет тело. */
    static const TArray<FName>& Bones();

    /** Исходная поза: место кости в пространстве компонента. */
    bool Init(TFunctionRef<bool(FName, FVector&)> Find);
    bool IsReady() const { return bReady; }
    /** Now — где кость сейчас в мире и как повёрнута от исходной позы. */
    void Start(TFunctionRef<FTransform(FName)> Now, const FVector& Velocity, const FVector& Spin, const FVector& Safe, FSweep Sweep);
    /** Повороты костей от исходной позы, в мире, по порядку Bones(). */
    void GetTurns(TArray<FQuat>& Out) const;
    /** Место кости Pelvis в мире. */
    FVector GetPelvisBone() const;
    /** Середина корпуса, куда смотрит грудь, на каком боку лежит. */
    FVector GetTrunk() const { return (Nodes[HipL].At + Nodes[HipR].At + Nodes[ShoulderL].At + Nodes[ShoulderR].At) / 4; }
    FVector GetForward() const { return (Nodes[ShoulderL].At + Nodes[ShoulderR].At - Nodes[HipL].At - Nodes[HipR].At).GetSafeNormal(); }
    virtual void GetBalls(TArray<FBall>& Out) const override;
    bool IsOnLeft() const { return Nodes[ShoulderL].At.Z < Nodes[ShoulderR].At.Z; }
protected:
    virtual void Limit() override;
    virtual void Drive(double H) override;
private:
    FVector Right() const { return (Nodes[HipR].At + Nodes[ShoulderR].At - Nodes[HipL].At - Nodes[ShoulderL].At).GetSafeNormal(); }
    FQuat Trunk() const;
    FVector Rest[NumNodes], Root[NumNodes], RestPelvis = FVector::ZeroVector, RestNeck = FVector::ZeroVector, RestShoulder[2];
    float ToRight = 1; // на какой бок падает
    bool bLaid = false; // уже лёг
    bool bReady = false;
};
