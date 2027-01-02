#pragma once
#include "CoreMinimal.h"
#include "ObolonCare.h"
#include "ObolonMountable.h"
#include "ObolonWays.h"
#include "Tasks/Task.h"
#include "ObolonHorseMind.generated.h"

class AObolonCharacter;
class AObolonHorseCharacter;
class UObolonInventory;
class UStaticMeshComponent;
struct FObolonCard;
struct FObolonCellObject;
struct FObolonMountSaveState;

/** Что герой сейчас делает с лошадью. */
enum class EObolonHorseCare : uint8 { None, Pat, Feed };

/** Поворот головы поверх клипов, градусы: вправо, вниз, насколько открыт рот. */
struct FObolonHorseHead { float Yaw = 0, Pitch = 0, Jaw = 0; };

/**
 * Характер лошади: кличка, порода, доверие, ласка, корм и свой ход без всадника. Docs/Architecture/HorseTrust.md.
 * Доверие 0–3. С 1 лошадь не уходит, когда её оставили; со 2 идёт на свист; с 3 не пугается стрельбы рядом.
 * Ход считает сама лошадь (AObolonHorseCharacter::Drive), отсюда берутся только аллюр и поворот.
 */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonHorseMind : public UObolonCare
{
    GENERATED_BODY()
public:
    UObolonHorseMind();
    static constexpr int32 MaxTrust = 3;

    /** Чем кормят: ID вещей, по порядку. */
    UPROPERTY(Config) TArray<FName> Foods;
    /** Клички и породы лошадей, которых нет в списке мест: кличка по ID, порода по росту — малая, средняя, крупная. */
    UPROPERTY(Config) TArray<FString> Names;
    UPROPERTY(Config) TArray<FString> Breeds;
    /** Откуда слышит свист, м. */
    UPROPERTY(Config) float CallRange = 150;
    /** Недоверчивая: как далеко отходит и сколько секунд между переходами. */
    UPROPERTY(Config) float RoamRadius = 12;
    UPROPERTY(Config) FVector2D RoamPause = FVector2D(18, 45);
    /** Выстрел ближе этого пугает, м; столько она пробегает. */
    UPROPERTY(Config) float FearRange = 15;
    UPROPERTY(Config) float FearRun = 18;
    /** Шум громче этого — уже испуг: шаги и голос тише. */
    UPROPERTY(Config) float FearLoudness = 60;

    void Setup(const FObolonCellObject& Object);
    void Save(FObolonMountSaveState& Own) const;
    void Load(const FObolonMountSaveState& Own);
    static FString NameFor(FName Id);
    static FString BreedFor(float Size);

    const FText& GetName() const { return Name; }
    const FText& GetBreed() const { return Breed; }
    int32 GetTrust() const { return Trust; }
    void SetTrust(int32 To);
    /** Сама ходит, пугается и уходит. В проверках и съёмках выключено, чтобы лошади стояли на местах. */
    bool bFree = true;

    // ---------------------------------------------------------------- Панель
    void FillCard(const AObolonCharacter* Who, FObolonCard& Card) const;
    bool Pick(AObolonCharacter* Who, FName Id);
    /** Первый корм, который есть в сумке. */
    static FName FindFood(const UObolonInventory* Bag);

    // ---------------------------------------------------------------- Ласка и корм
    bool StartCare(AObolonCharacter* Who, EObolonHorseCare To, FName What = NAME_None);
    virtual void StopCare() override;
    EObolonHorseCare GetCare() const { return Care; }
    /** Герой дошёл и движение началось. */
    bool IsTouching() const { return Care != EObolonHorseCare::None && Time >= 0; }
    /** Кадр героя: подходит, поворачивается, ведёт руку. Зовёт AObolonCharacter. */
    virtual void TickHero(AObolonCharacter* Who, float Dt) override;
    virtual void Pose(FObolonRiderPose& P, float Yaw) override;
    /** Где губы лошади, где ладонь героя и куда ладонь тянулась в этом кадре. */
    FVector GetMuzzle() const;
    FVector GetPalm() const { return Palm; }
    /** Точка на шее, заданная в исходной позе: вперёд, вправо, вверх, см. */
    FVector OnBody(FName Bone, const FVector& Rest) const;
    FObolonHorseHead GetHead() const { return Head; }

    // ---------------------------------------------------------------- Свой ход
    enum class EGoing : uint8 { None, Come, Flee, Roam, Carry };
    EGoing GetGoing() const { return Going; }
    bool IsGoing() const { return Going != EGoing::None && bReady; }
    bool IsBusy() const { return Going != EGoing::None || Care != EObolonHorseCare::None; }
    /** Кадр хода: аллюр и поворот от −1 до 1. */
    EObolonHorseGait Lead(float Dt, float& Steer);
    bool Come(AObolonCharacter* To);
    void Flee(const FVector& From);
    bool Roam();
    /** Везёт седока сама, шагом, к этому месту, см. Повод она при этом не слушает. */
    void Carry(const FVector2D& To);
    bool IsCarrying() const { return Going == EGoing::Carry; }
    void Halt();
    /** Всадник сел или сошёл. */
    void RiderChanged(bool bRider);
    /** Герой свистит: идёт ближайшая лошадь, которая доверяет. */
    static UObolonHorseMind* Whistle(AObolonCharacter* Who);

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    AObolonHorseCharacter* Horse() const;
    void Heard(const struct FObolonNoiseEvent& N);
    /** Прибавляет доверие. Не чаще раза в сутки за каждое: LastDay — когда было в прошлый раз. */
    void Warm(int32& LastDay);
    int32 Today() const;
    void Follow(TArray<FVector2D>&& Line, EGoing Why);
    void Route(const FVector2D& To);
    bool IsClear(const FVector2D& From, const FVector2D& To) const;
    void Plan(float Seconds);
    void Stroll();
    /** Место для героя у морды: перед ней или сбоку, если впереди коновязь. */
    bool FindFront(const AObolonCharacter* Who, FVector& Out, float& Yaw) const;
    static void Bear(struct FObolonRiderPose& P, int32 S, float Yaw, float Part);
    void Aim(float Dt);
    void Watch(bool bOn);
    void Quiet();
    /** Жевание стихает за столько секунд. */
    void Hush(float Seconds);
    void PlayAt(const TCHAR* Sound, const FVector& At, float Volume) const;

    FText Name, Breed;
    int32 Trust = 0, PatDay = -1, FedDay = -1;

    EObolonHorseCare Care = EObolonHorseCare::None;
    TWeakObjectPtr<AObolonCharacter> Hero;
    TArray<FVector> Steps;      // куда герою подойти, по порядку, мир
    float StandYaw = 0, Time = -1, Walked = 0, Weight = 0, Eaten = -1;
    float Side = 1;             // герой справа — 1, слева — −1
    bool bHeldMove = false;
    int32 Beat = 0;
    FName Food;
    FVector Palm = FVector::ZeroVector;
    /** Дело прервано: рука уходит с последнего места за долю секунды. */
    float Let = 0;
    int32 LastHand = 1;
    bool bPatted = false;
    FTransform LastPalm; // в осях героя
    FObolonHorseHead Head;
    TWeakObjectPtr<const AActor> Glance;
    double GlanceTill = 0;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Morsel;
    TWeakObjectPtr<class UAudioComponent> Chewing;

    EGoing Going = EGoing::None;
    bool bReady = false;
    TWeakObjectPtr<AObolonCharacter> Caller;
    TArray<FVector2D> Way;      // см
    int32 Leg = 0, Stuck = 0;
    float Slow = 0, Spent = 0;
    FVector2D Goal = FVector2D::ZeroVector, Home = FVector2D::ZeroVector;
    UE::Tasks::TTask<FObolonRoute> Search;
    FTimerHandle RoamTimer;
    FDelegateHandle Ear;
};
