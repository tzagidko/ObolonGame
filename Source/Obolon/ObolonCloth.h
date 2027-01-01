#pragma once
#include "CoreMinimal.h"
#include "ObolonCloth.generated.h"

class UMaterialInstanceDynamic;
class UPoseableMeshComponent;

/** Насколько ткань или прядь поддаётся ветру и рывкам. */
USTRUCT()
struct OBOLON_API FObolonSwingRules
{
    GENERATED_BODY()
    /** Дальше этого край не отходит: сантиметры, у лошади градусы. */
    UPROPERTY() float Reach = 10;
    /** Поток, см/с, который относит край на половину Reach. */
    UPROPERTY() float Stream = 600;
    /** Качаний в секунду. */
    UPROPERTY() float Beat = 1;
    /** За сколько секунд затихает после рывка. */
    UPROPERTY() float Calm = 1.3f;
    /** Какая доля рывка доходит до края. */
    UPROPERTY() float Jerk = .2f;
    /** Дрожь в сильном потоке: размах в единицах Reach и раз в секунду. */
    UPROPERTY() float Flutter = 1;
    UPROPERTY() float Pace = 2;
};

/** Ветер города и всё, что он шевелит. Числа — Config/DefaultGame.ini, [/Script/Obolon.ObolonWind]; описание — Docs/World/Wind.md. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonWind : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonWind& Get() { return *GetDefault<UObolonWind>(); }

    /** Ветер под открытым небом, см/с: сила из погоды, медленно меняет сторону, раз в несколько секунд порыв. У героя и у лошади он один. */
    FVector Blow(const UWorld* World) const;
    /** Порыв 0–1 в эту секунду. Зависит только от времени. */
    float Gust(double Time) const;
    /** Сколько ветра доходит до этого места: в доме, подъезде и переходе 0, на крыше больше 1. bHero — помещение, где сейчас игрок. */
    float Open(const UWorld* World, const FVector& At, bool bHero) const;
    /** Насколько поток такой силы отклоняет край, 0–1. */
    static float Lean(float Speed, const FObolonSwingRules& R) { const float Q = FMath::Square(Speed / FMath::Max(1.f, R.Stream)); return Q / (1 + Q); }

    /** Скорость ветра при силе погоды 1, см/с. */
    UPROPERTY(Config) float Breeze = 330;
    /** Куда дует, градусы от оси X, насколько гуляет в обе стороны и за сколько секунд. */
    UPROPERTY(Config) float Heading = 20;
    UPROPERTY(Config) float Veer = 28;
    UPROPERTY(Config) float VeerSeconds = 70;
    /** Порыв: насколько сильнее ровного ветра, раз во сколько секунд и сколько длится. */
    UPROPERTY(Config) float GustPower = .9f;
    UPROPERTY(Config) float GustEvery = 6;
    UPROPERTY(Config) float GustLong = 2.4f;
    UPROPERTY(Config) float Roof = 1.5f;
    /** Секунды, за которые ветер стихает, когда герой входит в дом. */
    UPROPERTY(Config) float Shelter = .6f;

    UPROPERTY(Config) FObolonSwingRules Hair;
    UPROPERTY(Config) FObolonSwingRules Coat;
    UPROPERTY(Config) FObolonSwingRules Mane;
    UPROPERTY(Config) FObolonSwingRules Tail;
    /** Доля размаха плаща: длинный ствол за спиной, седло, кувырок с подкатом и подъёмом, накидка с капюшоном сверху. */
    UPROPERTY(Config) float CoatByGun = .6f;
    UPROPERTY(Config) float CoatInSaddle = .8f;
    UPROPERTY(Config) float CoatInStunt = .4f;
    UPROPERTY(Config) float CoatUnderCape = .12f;
    /** Доля размаха волос под шапкой, шлемом и капюшоном. */
    UPROPERTY(Config) float HairUnderHat = .1f;
    /** Толчок от попадания и от взрыва, см/с. */
    UPROPERTY(Config) float HitPush = 260;
    UPROPERTY(Config) float BlastPush = 900;
    /** Дальше этого от камеры у лошади остаются одни клипы, м. */
    UPROPERTY(Config) float HorseFar = 40;
};

/** Пружина с затуханием. Шаг точный, поэтому при 30 и 120 кадрах в секунду размах один. */
struct OBOLON_API FObolonSwing
{
    FVector At = FVector::ZeroVector, Speed = FVector::ZeroVector;
    void Step(const FVector& To, const FObolonSwingRules& R, float Dt);
    /** Не дальше Reach, и без излома на пределе. */
    static FVector Limit(const FVector& V, float Reach) { const double S = V.Size(); return S > .001 ? V * (Reach * FMath::Tanh(S / Reach) / S) : V; }
    void Reset() { At = Speed = FVector::ZeroVector; }
};

/** Грива и хвост в этом кадре, в осях модели: вектор смотрит, куда отнесло, длина — градусы на всю прядь. */
struct OBOLON_API FObolonManeNow
{
    FVector Mane[2] = {FVector::ZeroVector, FVector::ZeroVector}, Tail[2] = {FVector::ZeroVector, FVector::ZeroVector}; // корень, кончик
    float ManeShake = 0, TailShake = 0, ManePhase = 0, TailPhase = 0;
    bool IsStill() const { return ManeShake + TailShake < .02f && Mane[0].IsNearlyZero(.05) && Mane[1].IsNearlyZero(.05) && Tail[0].IsNearlyZero(.05) && Tail[1].IsNearlyZero(.05); }
};

/** Ветер погоды и рывки для гривы, чёлки и хвоста. Встречный поток уже есть в клипах аллюров, здесь его нет. */
struct OBOLON_API FObolonMane
{
    /** Share — насколько всё это сейчас видно, 0–1. Velocity — лошади, в мире. */
    void Step(const UWorld* World, const FVector& At, const FVector& Velocity, const FQuat& Model, float Share, float Dt);
    void Reset() { Skip = 2; }
    const FObolonManeNow& Get() const { return Now; }
private:
    FObolonManeNow Now;
    FObolonSwing Neck[2], Croup[2];
    FVector Was = FVector::ZeroVector;
    float Open = 1, Wait = 0;
    int32 Skip = 2;
};

/** Волосы и плащ героя: считает, куда и насколько их отнесло, и отдаёт материалу M_Rider. Вершины гнёт он сам (Tools/Mounts/UE_Rider.py). */
struct OBOLON_API FObolonCloth
{
    /** Что за тело в этом кадре. Места и повороты — у настоящих костей: волосы отвечают и на поворот головы. */
    struct FFrame
    {
        FVector Head, Pelvis;       // в мире
        FQuat HeadTurn, PelvisTurn; // от позы покоя
        float Dt = 0;
    };
    /** Насколько всё это свободно, 0–1. Ставит хозяин, переходы плавные. */
    float KeepHair = 1, KeepCoat = 1;
    /** Сколько ветра доходит сюда. */
    float Open = 1;
    /** В седле гнутся только задняя часть и края. */
    bool bSeated = false;
    /** Ветра нет, всё висит: снимки и окна. */
    bool bCalm = false;

    bool IsOn() const { return Paint.IsValid(); }
    /** Материал с нужными числами? false — у этой модели нечему шевелиться. */
    bool Begin(UPoseableMeshComponent* Body);
    void Step(const UWorld* World, const FFrame& F);
    /** Толчок, см/с в мире. */
    void Push(const FVector& Hair, const FVector& Coat) { HairSwing.Speed += Hair; CoatSwing.Speed += Coat; }
    /** С нуля: телепорт, посадка, пробуждение, загрузка. */
    void Reset() { Skip = 2; }
    /** Где сейчас кончик пряди и подол: от покоя, см в мире. */
    const FVector& GetHair() const { return HairNow; }
    const FVector& GetCoat() const { return CoatNow; }
    float GetTwist() const { return CoatTwistNow; }
    float GetFlare() const { return FlareNow; }

private:
    void Send(bool bSame);
    TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
    enum { Coat, Hair, HipTurn, HeadTurn, Shake, Rest, Count };
    int32 Index[Count][2];
    FLinearColor Now[Count], Was[Count];
    FObolonSwing HairSwing, CoatSwing, HairSpin, CoatSpin; // Spin: X — край отстаёт по кругу, Z — подол раскрывается
    FVector HeadAt = FVector::ZeroVector, PelvisAt = FVector::ZeroVector, HeadRate = FVector::ZeroVector, PelvisRate = FVector::ZeroVector;
    FVector HairNow = FVector::ZeroVector, CoatNow = FVector::ZeroVector;
    FQuat HeadWas = FQuat::Identity, PelvisWas = FQuat::Identity;
    float HeadYaw = 0, PelvisYaw = 0, CoatTwistNow = 0, FlareNow = 0;
    float HairPhase = 0, CoatPhase = 0, HairPart = 1, CoatPart = 1, Air = 0, Seated = 0;
    int32 Skip = 2; // кадров до первого рывка: 2 — с нуля, 1 — известна только прошлая точка
    float Quiet = 0; // сколько секунд после переноса рывки ещё не считаются: герой встаёт на пол
};
