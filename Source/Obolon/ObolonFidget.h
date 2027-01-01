#pragma once
#include "CoreMinimal.h"
#include "ObolonFidget.generated.h"

class FObolonRiderRig;
struct FObolonFaceNow;
struct FObolonRiderPose;

/** Что герой делает, когда долго стоит без дела. Порядок — как в таблице движений (ObolonFidget.cpp) и в команде ObolonFidget 1–9. */
enum class EObolonFidget : uint8 { None, Chin, Warm, Face, Pockets, Dust, Hair, Nape, Knuckles, Nose, Count };

/** Насколько часто выпадает движение. Обычный вес Weight, остальные числа умножают его, когда для движения есть повод. */
USTRUCT()
struct OBOLON_API FObolonFidgetOdds
{
    GENERATED_BODY()
    /** Chin, Warm, Face, Pockets, Dust, Hair, Nape, Knuckles, Nose. */
    UPROPERTY() FName Move;
    UPROPERTY() float Weight = 1;
    /** Ночь или дождь. */
    UPROPERTY() float Cold = 1;
    /** Недавний бой или дождь. */
    UPROPERTY() float Sweat = 1;
    /** Недавний кувырок, подкат или подъём на уступ. */
    UPROPERTY() float Dusty = 1;
    /** Сильный ветер. */
    UPROPERTY() float Windy = 1;
};

/** Действия в покое. Числа — Config/DefaultGame.ini, [/Script/Obolon.ObolonIdle]; описание — Docs/Characters/IdleActions.md. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonIdle : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonIdle& Get() { return *GetDefault<UObolonIdle>(); }
    /** Что сейчас вокруг. */
    struct FMoment { bool bCold = false, bSweat = false, bDusty = false, bWindy = false; };
    /** Случайное движение из тех, что Can разрешает. То, что было последним, не повторяется. */
    EObolonFidget Pick(const FMoment& Now, EObolonFidget Last, TFunctionRef<bool(EObolonFidget)> Can) const;
    const FObolonFidgetOdds* Find(EObolonFidget Move) const;

    /** Через сколько секунд покоя первое движение и сколько между следующими. */
    UPROPERTY(Config) float First = 20;
    UPROPERTY(Config) float EveryMin = 15;
    UPROPERTY(Config) float EveryMax = 35;
    /** Сколько секунд держит руки в карманах. */
    UPROPERTY(Config) float PocketsMin = 7;
    UPROPERTY(Config) float PocketsMax = 20;
    /** С опущенным пистолетом: как часто вместо движения с оружием — нос или затылок, 0–1. */
    UPROPERTY(Config) float WithPistol = .35f;
    /** Сколько секунд после боя и после кувырка он об этом помнит. */
    UPROPERTY(Config) float Recent = 90;
    /** С какой силы ветра (сила погоды) поправляет волосы чаще. */
    UPROPERTY(Config) float StrongWind = 1.2f;
    /** С какой доли темноты считается ночь, 0–1. */
    UPROPERTY(Config) float Night = .6f;
    /** Сколько последних стадий опьянения обходятся без этих движений. */
    UPROPERTY(Config) int32 DrunkStages = 2;
    /** За сколько секунд руки опускаются, если движение прервали. */
    UPROPERTY(Config) float Drop = .28f;
    /** Что на голове закрывает лицо, хотя надето не на рот: сварочная маска. */
    UPROPERTY(Config) TArray<FName> FaceGear;
    /** На сколько сантиметров рука отводит пряди, когда поправляет волосы. */
    UPROPERTY(Config) float HairPush = 3;
    UPROPERTY(Config) TArray<FObolonFidgetOdds> Odds;
};

/**
 * Одно движение в покое: руки идут по ключам от точки тела к точке, голова и лицо — по своим. Точки привязаны к телу в этой самой позе,
 * поэтому ладонь ложится на лицо, как бы герой ни наклонил голову. Прервали — всё возвращается оттуда, где было.
 */
class OBOLON_API FObolonFidget
{
public:
    static const TCHAR* NameOf(EObolonFidget Move);
    /** По имени или по номеру 1–9. */
    static EObolonFidget Find(const FString& Name);
    /** Трогает волосы: под шапкой нельзя. */
    static bool TouchesHair(EObolonFidget Move) { return Move == EObolonFidget::Hair; }
    /** Трогает лицо или дует: под маской нельзя. */
    static bool TouchesFace(EObolonFidget Move) { return Move == EObolonFidget::Chin || Move == EObolonFidget::Warm || Move == EObolonFidget::Face || Move == EObolonFidget::Nose; }
    /** Одной левой рукой: можно и с пистолетом в правой. */
    static bool IsLeftOnly(EObolonFidget Move) { return Move == EObolonFidget::Nape || Move == EObolonFidget::Nose; }

    /** Seconds — сколько держать руки в карманах; 0 — как в таблице. */
    void Begin(EObolonFidget In, float Seconds = 0);
    /** Прервали: руки идут к обычной позе оттуда, где они сейчас. */
    void Stop();
    void Step(float Dt);
    bool IsOn() const { return Move != EObolonFidget::None; }
    /** Ещё видно: идёт или гаснет. */
    bool IsShown() const { return IsOn() || Left > 0; }
    EObolonFidget GetMove() const { return Move; }
    float GetTime() const { return Time; }
    float GetLong() const { return Long; }
    /** Rig — скелет, который встанет в эту позу: по нему видно, где будут голова и грудь. */
    void Pose(FObolonRiderPose& P, float Yaw, const FObolonRiderRig& Rig);
    /** Глаза, прищур и губы поверх мимики. */
    void Mimic(FObolonFaceNow& Face) const;
    /** Куда рука сейчас ведёт пряди: вперёд, вправо, вверх от тела, длина 0–1. */
    FVector Comb() const;

private:
    /** Всё, что движение добавляет к позе, от таза и курса тела: с этого и начинается возврат. */
    struct FNow
    {
        FRotator Head = FRotator::ZeroRotator;
        float Look = 0, Curl = 0, Arm[2] = {0, 0}, Grip[2] = {0, 0}, Face[3] = {0, 0, 0};
        FVector Hand[2] = {FVector::ZeroVector, FVector::ZeroVector}, Elbow[2] = {FVector::ZeroVector, FVector::ZeroVector};
        FQuat Turn[2] = {FQuat::Identity, FQuat::Identity};
        // Через какую точку перед собой рука опускается, если прервали: от затылка и волос напрямик она прошла бы сквозь шею.
        bool bMid[2] = {false, false};
        FVector Mid[2] = {FVector::ZeroVector, FVector::ZeroVector};
        FQuat MidTurn[2] = {FQuat::Identity, FQuat::Identity};
    };
    struct FLook { float T, Pitch, Yaw, Roll; };
    void Put(FObolonRiderPose& P, float Yaw, float Part) const;
    FNow Now;
    EObolonFidget Move = EObolonFidget::None;
    float Time = 0, Long = 0, Left = 0, Extra = 0;
    TArray<FLook> Looks;        // голова: у карманов путь каждый раз свой
    TArray<FVector> Pads[2];    // где подушечки пальцев у каждого ключа, от ладони
};
