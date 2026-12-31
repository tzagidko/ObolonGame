#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "ObolonDummy.h"
#include "ObolonMountable.h"
#include "ObolonWorldTypes.h"
#include "ObolonScooter.generated.h"

class UAudioComponent;
class UBoxComponent;
class UCameraComponent;
class UObolonMountArm;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** Удар: составляющая скорости в преграду (см/с) и её нормаль. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FObolonScooterCrash, float, const FVector&);
/** Толчок без падения: скорость, см/с. */
DECLARE_MULTICAST_DELEGATE_OneParam(FObolonScooterBump, float);

/**
 * Движение электросамоката без Chaos Vehicles. Сантиметры, секунды, градусы.
 * Два колеса ищут пол лучами, корпус проверяется коробкой. Шаг расчёта не длиннее 1/60 с, поэтому езда не зависит от частоты кадров.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonScooterMovementComponent : public UPawnMovementComponent
{
    GENERATED_BODY()
public:
    /** Предел скорости. 694 см/с = 25 км/ч. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=50, ForceUnits="cm/s")) float MaxSpeed = 694.4f;
    /** Доля предела без Shift. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=0.1, ClampMax=1)) float CruiseShare = .72f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=0)) float ReverseSpeed = 90;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=1)) float Acceleration = 260;
    /** S. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=1)) float BrakeDeceleration = 480;
    /** Ctrl. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=1)) float EmergencyDeceleration = 850;
    /** Замедление, когда ничего не нажато. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=0)) float RollingResistance = 110;
    /** Как быстро газ и руль доходят до нажатого, 1/с. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=0.1)) float Response = 7;
    /** Влияние уклона на скорость, 0 — не влияет. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Speed", meta=(ClampMin=0, ClampMax=1)) float SlopeEffect = .35f;

    /** Наибольший поворот, градусов в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Turn", meta=(ClampMin=1)) float TurnSpeed = 110;
    /** Самый крутой разворот на малой скорости, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Turn", meta=(ClampMin=10)) float MinTurnRadius = 130;
    /** Почти на месте седок переставляет самокат ногами, градусов в секунду. 0 — только на ходу. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Turn", meta=(ClampMin=0)) float PivotSpeed = 50;
    /** Боковое ускорение, больше которого руль не даёт: на скорости повороты плавнее, см/с². */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Turn", meta=(ClampMin=10)) float MaxLateral = 480;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Turn", meta=(ClampMin=0, ClampMax=60)) float MaxLeanAngle = 24;

    /** Круче не едет, градусов. По наклону между колёсами, поэтому лестница тоже считается. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Ground", meta=(ClampMin=0, ClampMax=60)) float MaxSlopeAngle = 18;
    /** Бордюр ниже этого переезжает, см. В городе бордюр 12 см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Ground", meta=(ClampMin=0, ClampMax=60)) float MaxStepHeight = 14;
    /** С уступа выше этого не съезжает, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Ground", meta=(ClampMin=1)) float MaxDrop = 26;
    /** От середины до оси колеса, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Ground", meta=(ClampMin=5)) float WheelReach = 45;
    /** Высота, на которой ещё задевает преграды, см: с седоком и без. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Ground") float RiddenHeight = 185;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Ground") float EmptyHeight = 110;

    /** Высота прыжка, см. Больше MaxDrop: откуда съехал, туда можно и запрыгнуть. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Jump", meta=(ClampMin=5, ClampMax=200)) float JumpHeight = 55;
    /** С нажатой W или S прыжок не медленнее этого, см/с: выручает, когда разогнаться негде. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Jump", meta=(ClampMin=0)) float JumpPush = 260;

    /** Скорость в стену, с которой игрок падает. 430 см/с = 15,5 км/ч. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Crash", meta=(ClampMin=0)) float FallThreshold = 430;
    /** Трение, пока самокат скользит вдоль стены. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Crash", meta=(ClampMin=0)) float ScrapeFriction = 420;

    FObolonScooterCrash OnCrash;
    FObolonScooterBump OnBump;

    /** Изношенный мотор: доли предела скорости и разгона. 0 — не тянет совсем. */
    void SetPower(float Top, float Pull) { TopShare = Top; PullShare = Pull; }
    float GetTopSpeed() const { return MaxSpeed * TopShare; }
    /** Провал тяги на столько секунд. */
    void Stutter(float Seconds) { Miss = Seconds; }
    bool IsStuttering() const { return Miss > 0; }
    /** Мотор сейчас разгоняет: газ нажат, предел ещё не набран. */
    bool IsPulling() const { return bPull; }
    float GetThrottle() const { return Throttle; }

    void SetInput(const FObolonMountInput& In)
    {
        Input = In;
        if (In.bJump) JumpWish = .15f; // нажатие чуть раньше приземления не пропадает
    }
    void Halt();
    UFUNCTION(BlueprintPure, Category="Obolon") float GetSpeed() const { return Speed; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetAcceleration1D() const { return Gain; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetLean() const { return Lean; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetPitch() const { return Pitch + Tilt; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetSteer() const { return Steer; }
    /** Модель отстаёт от точки актора по высоте: бордюр проходит плавно, см. */
    float GetSink() const { return Sink; }
    /** Приседание после прыжка, 0–1. */
    float GetSquat() const { return Squat; }
    bool IsAirborne() const { return bAir; }
    bool IsAtRest() const { return Speed == 0 && !bAir && Squat < .01f && FMath::Abs(Lean) < .2f && FMath::Abs(Sink) < .1f; }
    virtual float GetMaxSpeed() const override { return MaxSpeed; }
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    void Step(float H, const UObolonMountSeat& Seat);
    /** Преграда на пути. bHard — в неё можно врезаться. */
    bool Blocked(const UObolonMountSeat& Seat, const FVector2D& Delta, float Rise, double FloorZ, FVector& Normal, bool& bHard) const;
    bool TryMove(const UObolonMountSeat& Seat, const FVector2D& Delta, FVector& Normal, bool& bHard);
    /** Полёт: сдвиг, если путь свободен и земля под колёсами не дальше прыжка. */
    bool TryFly(const UObolonMountSeat& Seat, const FVector2D& Delta, FVector& Normal, bool& bHard);
    /** Земля под колёсами не дальше прыжка от прежней. */
    bool Wheels(const UObolonMountSeat& Seat, const FVector2D& P, double& F, double& R) const;
    void Leap(const UObolonMountSeat& Seat);
    void Fly(float H, const UObolonMountSeat& Seat);
    /** Shrink — на сколько короче корпус, см. */
    bool Fits(const UObolonMountSeat& Seat, const FQuat& Turn, float Shrink = 0) const;
    /** Корпус длиннее ширины: поворот не должен завести его в стену. */
    bool CanTurn(const UObolonMountSeat& Seat, float From, float To) const;
    void Body(const UObolonMountSeat& Seat, FCollisionShape& Shape, float& Lift, float Shrink = 0) const;
    FVector GridNormal(const UObolonMountSeat& Seat, const FVector2D& P, const FVector2D& Dir) const;

    FObolonMountInput Input;
    float Speed = 0, Throttle = 0, Steer = 0, YawRate = 0, Lean = 0, Pitch = 0, Sink = 0, Gain = 0, HoldBack = 0;
    float Climb = 0, AirTime = 0, JumpWish = 0, Squat = 0;
    float Uneven = 0, Tilt = 0; // разница высот под колёсами; наклон в прыжке, только для вида
    // Climb — вертикальная скорость, JumpWish — сколько ещё ждёт нажатый прыжок.
    float TopShare = 1, PullShare = 1, Miss = 0;
    double Front = 0, Rear = 0; // высота земли под колёсами
    bool bWheels = false, bAir = false, bPull = false;
};

/** Насколько самокат побит. */
UENUM(BlueprintType)
enum class EObolonScooterWear : uint8
{
    Fine,      // целый
    Scuffed,   // царапины, погнутый руль, дребезг
    Sparking,  // искрит при разгоне, слабее тянет
    Failing,   // мотор проваливается, дымит, фара мигает
    Dead       // заглох
};

/** Электросамокат. Модель временная, из примитивов; свои модели — BodyMesh, BarMesh, WheelMesh в Blueprint-наследнике. */
UCLASS()
class OBOLON_API AObolonScooterPawn : public APawn, public IObolonUsable, public IObolonMountable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonScooterPawn();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UBoxComponent> Hull;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonScooterMovementComponent> Movement;
    /** Всё видимое: наклоняется и сглаживает бордюры. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Model;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Bar;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountSeat> Seat;
    // Точки рук и ног. Если в BodyMesh или BarMesh есть сокеты HandL, HandR, FootL, FootR, точки переезжают на них.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> HandL;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> HandR;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> FootL;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> FootR;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountArm> Arm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> Camera;

    /** Начало моделей — на земле посередине, вперёд X. Пусто — примитивы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Model") TObjectPtr<UStaticMesh> BodyMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Model") TObjectPtr<UStaticMesh> BarMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Model") TObjectPtr<UStaticMesh> WheelMesh;
    /** Наклон корпуса седока на каждые 100 см/с² разгона, градусов. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Model") float BodyReaction = 2.4f;

    /** Сколько ударов на полном ходу выдерживает: на последнем глохнет. Удары слабее изнашивают меньше. 0 — не ломается. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Wear", meta=(ClampMin=0, ClampMax=50)) int32 CrashesToBreak = 4;
    /** Сколько секунд дымит, когда заглох. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Wear", meta=(ClampMin=0)) float SmokeTime = 40;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Sound", meta=(ClampMin=0, ClampMax=4)) float MotorVolume = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Sound", meta=(ClampMin=0, ClampMax=4)) float RollVolume = .55f;
    /** Удары, искры, дребезг, сигнал включения. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Sound", meta=(ClampMin=0, ClampMax=4)) float NoiseVolume = .8f;

    virtual void Tick(float Dt) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    /** «Выкатить самокат» на второй клавише. */
    virtual void InteractAlternate(AActor* User) override;
    virtual void FillCard(const AActor* User, FObolonCard& Card) const override;
    virtual void PickAction(AActor* User, FName Id) override;
    /** Что уходит на ремонт: вещь и сколько штук. Заглохшему нужно вдвое больше. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Wear") FName RepairItem = TEXT("Metal");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Wear", meta=(ClampMin=1)) int32 RepairCount = 2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Wear", meta=(ClampMin=0)) float RepairTime = 3.5f;
    int32 GetRepairCost() const { return GetWearStage() == EObolonScooterWear::Dead ? RepairCount * 2 : RepairCount; }
    /** Парковка рядом, на которой есть место. bPower — на ней сейчас есть ток. */
    class AObolonMountStand* FindDock(int32& Slot, bool& bPower) const;

    // Батарея. Пока только показание: на скорость и дальность не влияет, это основа для будущего ограничения.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Battery", meta=(ClampMin=1)) float MaxBatteryCharge = 100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Battery", meta=(ClampMin=0)) float BatteryCharge = 72;
    /** Сколько уходит на сто метров пути. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scooter|Battery", meta=(ClampMin=0)) float BatteryPerHundredMetres = .5f;
    /** Процентов. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetCharge() const { return 100 * BatteryCharge / MaxBatteryCharge; }
    /** Стоит на парковке с питанием и ещё не заряжен. */
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsCharging() const { return bCharging; }

    virtual UObolonMountSeat* GetSeat() const override { return Seat; }
    virtual EObolonMountKind GetKind() const override { return EObolonMountKind::Scooter; }
    virtual float GetMountSpeed() const override { return Movement->GetSpeed(); }
    virtual bool IsMountAirborne() const override { return Movement->IsAirborne(); }
    virtual void DriveMount(const FObolonMountInput& In) override { Movement->SetInput(In); }
    virtual void HaltMount() override { Movement->Halt(); }
    virtual FText GetMountStatus() const override;
    virtual FObolonRiderPose GetRiderPose() const override;
    virtual void OnRiderChanged(AObolonCharacter* Rider) override;

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    bool IsToppled() const { return bToppled; }
    /** 0 — целый, 1 — заглох. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetWear() const { return Wear; }
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonScooterWear GetWearStage() const;
    /** Задать износ: 0 чинит полностью. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetWear(float Value);
    int32 GetSoundCount() const;
    /** Громкость мотора в этом кадре, 0 — молчит. */
    float GetMotorLoudness() const { return Loud[0]; }

protected:
    virtual void BeginPlay() override;

private:
    void Crash(float Impact, const FVector& Normal);
    void Bump(float Impact);
    void Place();
    /** Раз в секунду, пока стоит на парковке. */
    void Charge();
    FTimerHandle ChargeTimer;
    void Show();
    void Light(bool bOn);
    /** Искры, дым и провалы тяги. */
    void Suffer(float Dt);
    /** Мотор, качение и дребезг по скорости и газу. */
    void Sing(float Dt);
    void LoadSounds();
    void Noise(const TArray<TObjectPtr<USoundBase>>& From, float Volume, float Pitch = 1);
    FVector Motor() const;

    bool bToppled = false, bCharging = false;
    float Fallen = 0; // 0 стоит, 1 лежит
    float Wear = 0, Smoking = 0, Effort = 0, Spin = 0; // Effort — натуга мотора, Spin — фаза переднего колеса
    float SparkDebt = 0, SmokeDebt = 0, NextMiss = 2, NextCrackle = 0;
    float Loud[3] = {};
    bool bLit = true, bFlew = false;
    /** Царапины и копоть: появляются с износом. */
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Scars;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lamp;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StopLight;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Fender;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FrontWheel;
    /** Петли: мотор, качение, дребезг. */
    UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Voices;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> CrashSounds;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> SparkSounds;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> SputterSounds;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> StartSounds;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> StallSounds;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Falloff;
};
