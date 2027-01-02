#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ObolonDummy.h"
#include "ObolonMountable.h"
#include "ObolonRagdoll.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWorldTypes.h"
#include "ObolonHorse.generated.h"

class UObolonReins;
class UBoxComponent;
class UCameraComponent;
class UAudioComponent;
class UObolonMountArm;
class UObolonHorseMind;
class UObolonScabbard;
class USkeletalMesh;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

/** Всё, что нужно Animation Blueprint лошади (UObolonHorseAnimInstance) и всадника. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonHorseAnim
{
    GENERATED_BODY()
    /** см/с, всегда больше нуля. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Speed = 0;
    /** Куда движется относительно головы, градусы: 0 вперёд, 180 назад. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Direction = 0;
    /** см/с², торможение меньше нуля. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Acceleration = 0;
    /** Градусов в секунду, вправо плюс. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float TurnRate = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonHorseGait CurrentGait = EObolonHorseGait::Idle;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsMounted = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsMoving = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsStopping = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsFalling = false;
    /** Наклон тела по склону, градусы. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Slope = 0;
};

/** Аллюр: скорость, разгон до неё и поворот на ней. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonGait
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0, ForceUnits="cm/s")) float Speed = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=1)) float Acceleration = 200;
    /** Градусов в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=1)) float TurnRate = 60;
    /** Длина цикла шага, см: темп ног и покачивание. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=10)) float Stride = 160;
    /** Качание седла, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float Bob = 2;
};

/**
 * Лошадь. Капсулу по земле ведёт обычный UCharacterMovementComponent (склоны, ступени, падение), а темп, аллюры, повороты
 * и осмотр пути впереди — этот класс. Модель и анимации — HorseMesh и UObolonHorseMotion; пока их нет, лошадь собирается из примитивов.
 */
UCLASS()
class OBOLON_API AObolonHorseCharacter : public ACharacter, public IObolonUsable, public IObolonMountable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonHorseCharacter();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UBoxComponent> Hull;
    /** Шея с головой и ноги: только для луча прицела и «действия». */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UBoxComponent> AimNeck;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UBoxComponent> AimLegs;
    /** Временная модель. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Model;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountSeat> Seat;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonHorseMind> Mind;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountArm> Arm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> Camera;

    /** Модель. Клипы A_Horse_* лежат в той же папке. Своя модель с другим скелетом — в компоненте Mesh вместе с Anim Class. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Model") TSoftObjectPtr<USkeletalMesh> HorseMesh;
    /** Сокеты или кости скелетной модели: седло, поводья, стремена. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Model") FName SaddleSocket = TEXT("Saddle");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Model") FName HandSocketL = TEXT("ReinL");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Model") FName HandSocketR = TEXT("ReinR");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Model") FName FootSocketL = TEXT("StirrupL");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Model") FName FootSocketR = TEXT("StirrupR");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait") FObolonGait Walk;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait") FObolonGait Trot;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait") FObolonGait Gallop;
    /** Поворот на месте, градусов в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=0)) float TurnInPlace = 70;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=0)) float BackSpeed = 70;
    /** Отпустили W. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=1)) float Deceleration = 260;
    /** S. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=1)) float SlowDeceleration = 420;
    /** Ctrl и преграда впереди. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=1)) float StopDeceleration = 750;
    /** Доля скорости, которую съедает полный поворот на галопе. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=0, ClampMax=1)) float TurnSlowdown = .35f;
    /** Как быстро поворот доходит до нажатого, 1/с. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gait", meta=(ClampMin=0.1)) float TurnResponse = 4;

    /** Высота прыжка, см. Больше MaxDrop: откуда спустилась, туда и запрыгнет. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Jump", meta=(ClampMin=5, ClampMax=300)) float JumpHeight = 120;
    /** С нажатой W прыжок не медленнее этого, см/с: хватает, чтобы запрыгнуть с места. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Jump", meta=(ClampMin=0)) float JumpPush = 420;

    /** Круче не идёт, градусов: по высоте под передними и задними ногами, поэтому лестница тоже считается. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Ground", meta=(ClampMin=0, ClampMax=60)) float MaxSlopeAngle = 24;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Ground", meta=(ClampMin=0)) float MaxStepHeight = 38;
    /** С обрыва выше этого не сойдёт, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Ground", meta=(ClampMin=1)) float MaxDrop = 70;
    /** Под потолок ниже этого всадник не пройдёт, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Ground") float RiddenHeight = 255;
    /** С этой скорости лошадь с нажатой W не тормозит перед преградой, а врезается и падает вместе с всадником, см/с. 0 — никогда. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Crash", meta=(ClampMin=0)) float ThrowThreshold = 850;
    /** Прыжок на преграду, которую не перелететь, быстрее этого — тоже падение, см/с. 0 — никогда. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Crash", meta=(ClampMin=0)) float JumpCrashSpeed = 550;

    /** Рост: 1 — обычная лошадь. Вся лошадь, её столкновения, шаг, седло и верёвка пересчитываются от него; всадник — нет. */
    float GetSize() const { return Size; }
    FName GetCoat() const { return Coat; }
    /** Белое на морде, передних и задних ногах, доли от 0 до 1. */
    FVector GetMarks() const { return Marks; }

    /** Громкость копыт и голоса. Звуки S_Horse_* лежат рядом с моделью. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound", meta=(ClampMin=0, ClampMax=2)) float HoofVolume = .8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound", meta=(ClampMin=0, ClampMax=2)) float VoiceVolume = .85f;
    /** Пауза между голосом, секунды: от и до. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound") FVector2D VoicePause = FVector2D(14, 34);

    UFUNCTION(BlueprintPure, Category="Obolon") FObolonHorseAnim GetAnim() const { return Anim; }
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonHorseGait GetGait() const { return Anim.CurrentGait; }

    /** Доли клипов шага, рыси, кентера и галопа на скорости V; возвращает длину шага, см. */
    float MixGaits(float V, float (&Share)[4]) const;
    /** Клип с наибольшей долей на скорости V: 0 шаг, 1 рысь, 2 кентер, 3 галоп. */
    int32 TopGait(float V) const;
    /** Фаза шага 0–1: общая для ног, покачивания и камеры. */
    float GetPhase() const { return Phase / UE_TWO_PI; }
    /** Прыжок: 0 — толчок, 0,5 — верх, 1 — земля. */
    float GetLeap() const { return LeapAt; }
    /** Секунд с начала падения; меньше нуля — не падала. */
    float GetCrash() const { return CrashAt; }
    /** Упала на левый бок. */
    bool IsCrashLeft() const { return bCrashLeft; }
    /** Падением управляет физика: доля, повороты костей FObolonHorseBody::Bones() и место таза в осях модели. false — работают клипы. */
    bool GetLimp(float& Share, TArray<FQuat>& Turns, FVector& Pelvis) const;
    /** Шары лежащего тела: всадник от них отскакивает. */
    void GetFallBalls(TArray<FObolonRagdoll::FBall>& Out) const;
    const FObolonHorseBody& GetFall() const { return Limp; }
    const UObolonReins* GetReins() const { return Reins; }
    /** Чехол у седла. nullptr — модель лошади ещё не импортирована. */
    UObolonScabbard* GetCase() const { return Case; }
    /** Кличка, доверие, ласка и ход без всадника. */
    UObolonHorseMind* GetMind() const { return Mind; }
    /** Фыркает в ответ. */
    void Answer();
    /** Ржёт с испугу; на привязи дёргается. */
    void Startle();
    /** Будит уснувшую: дальше кадр нужен. */
    void WakeUp() { Wake(true); }
    int32 GetSoundCount() const { return SoftHooves.Num() + HardHooves.Num() + (Snort != nullptr) + (Neigh != nullptr); }

    virtual void Tick(float Dt) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillCard(const AActor* User, FObolonCard& Card) const override;
    virtual void PickAction(AActor* User, FName Id) override;
    virtual bool WantsFacing(const AActor* User, FName Action) const override;
    /** «Отвязать лошадь» на второй клавише. */
    virtual void InteractAlternate(AActor* User) override;
    /** Кольцо недоуздка: конец верёвки. Идёт за головой в любой анимации. */
    FVector GetHalterRing() const;

    virtual UObolonMountSeat* GetSeat() const override { return Seat; }
    virtual EObolonMountKind GetKind() const override { return EObolonMountKind::Horse; }
    virtual float GetMountSpeed() const override { return Pace; }
    virtual bool IsMountAirborne() const override;
    virtual bool IsMountDown() const override { return CrashAt >= 0; }
    virtual void DriveMount(const FObolonMountInput& In) override;
    virtual void HaltMount() override;
    virtual FText GetMountStatus() const override;
    virtual FObolonRiderPose GetRiderPose() const override;
    virtual float GetGripRadius() const override { return .6f; }
    virtual void OnRiderChanged(AObolonCharacter* Rider) override;

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;

protected:
    virtual void BeginPlay() override;

private:
    const FObolonGait& Of(EObolonHorseGait G) const { return G == EObolonHorseGait::Gallop ? Gallop : G == EObolonHorseGait::Trot ? Trot : Walk; }
    void Drive(float H);
    /** Твёрдое впереди: сколько до касания, насколько в лоб (0–1), найдено ли. */
    struct FAhead { float Left = 0, Into = 0; bool bSolid = false; };
    /** Наибольшая скорость, с которой ещё можно остановиться перед тем, что впереди (Sign = -1 — сзади). bBold — перед твёрдым не тормозит. */
    float SafePace(float Sign, bool bBold, float Dt, FAhead& Ahead);
    /** То же в воздухе: преграды по высоте полёта и земля не дальше прыжка от прежней. bBold — перед тем, что не перелететь, не тормозит. */
    float AirPace(float Sign, bool bBold, float Dt, FAhead& Ahead);
    /** Врезалась: лошадь падает, всадник вылетает из седла. */
    void Crash(float Impact);
    void TickCrash(float Dt);
    /** Тело улеглось: ставит лошадь туда, где она лежит, и передаёт подъём клипу. */
    void EndLimp();
    /** Поместится ли лошадь стоя. Ground — земля под серединой. */
    bool Fits(const FVector& Ground, float Yaw) const;
    void Leap();
    bool HeadFits(float Yaw) const;
    void UpdateGait();
    void Pose(float Dt);
    void Wake(bool bOn);
    /** Кадр, когда лошадь ведут к коновязи или она переступает у неё. */
    void Walked(float Dt);
    /** На привязи время от времени переступает. */
    void Shuffle();
    void ShowHalter(bool bOn);
    /** Масть и отметины: свои цвета у общего материала. */
    void Paint();
    void LoadSounds();
    /** Удар копыта: мягкий на шаге, звонкий на рыси и галопе. */
    void Hoof(bool bHard, float Volume);
    /** Глухой удар тела о землю. */
    void Thud(float Volume);
    /** Удары, через которые прошла фаза шага за кадр. */
    void HoofBeats(float From, float Cycles, int32 Clip);
    void Say(USoundBase* Sound);
    /** Время от времени фыркает, без всадника иногда ржёт. */
    void Speak();

    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> SoftHooves;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> HardHooves;
    UPROPERTY(Transient) TObjectPtr<USoundBase> Snort;
    UPROPERTY(Transient) TObjectPtr<USoundBase> Neigh;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> HoofFalloff;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> VoiceFalloff;
    TWeakObjectPtr<UAudioComponent> Voice;
    FTimerHandle VoiceTimer;
    double NeighAt = 0; // раньше этого не ржёт
    float LeapAt = 0, Echo = 0, Turned = 0; // кадр прыжка; второй удар после приземления; поворот на месте с последнего удара
    int32 LastHoof = -1;
    bool bWasFast = false;
    float CrashAt = -1;
    FObolonHorseBody Limp;
    TArray<FQuat> RestTurns;      // повороты костей в исходной позе, в осях модели
    float LimpShare = 0;          // доля физики в позе
    bool bLimp = false;
    UPROPERTY(Transient) TObjectPtr<UObolonReins> Reins;
    UPROPERTY(Transient) TObjectPtr<UObolonScabbard> Case;
    /** Что лежало в чехле по записи: чехол появится в BeginPlay. */
    FObolonWeaponInstance Stored;
    bool bCrashLeft = false;

    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Legs;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Neck;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Halter;
    FTimerHandle ShuffleTimer;
    FObolonHorseAnim Anim;
    FObolonMountInput Input;
    EObolonHorseGait Wanted = EObolonHorseGait::Idle;
    float Size = 1;
    FName Coat;
    FVector Marks = FVector::ZeroVector;
    float Pace = 0, Steer = 0, Phase = 0, SaddleZ = 0, HoldBack = 0, Rest = 0;
    float JumpWish = 0, FlyPace = 0, FallSpeed = 0, AirLean = 0, Dip = 0;
    FQuat SaddleTurn = FQuat::Identity; // от осей кости седла к осям лошади
    float MeshYaw = 0;
    float RideGaits[4] = {1, 0, 0, 0}, RideAir = 0, RideTurn = 0; // то же, что в анимации лошади, но для всадника: сглажено
    double FloorAhead = 0; // земля впереди, над которой летит
    bool bSkinned = false, bPushed = false, bFlying = false;
    bool bAlone = false; // идёт сама: на свист, от выстрела, побродить
};
