#pragma once
#include "CoreMinimal.h"
#include "CollisionShape.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "ObolonMountable.h"
#include "ObolonMountComponent.generated.h"

class UObolonRiderFigure;
class APlayerController;
class UEnhancedInputComponent;
class UInputMappingContext;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonMountStateChanged, EObolonMountState, State, AActor*, Mount);

/**
 * Посадка и высадка. Живёт на персонаже, работает с любым IObolonMountable.
 *
 * Контроллер продолжает владеть персонажем: в поездке меняются раскладка клавиш и камера, а персонаж прикреплён к седлу.
 * Поэтому здоровье, HUD, сохранение, карта и подгрузка города работают верхом так же, как пешком.
 * Любой выход из поездки проходит через Release(), и пешее управление возвращается при любом прерывании.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonMountComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonMountComponent();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float LookSensitivity = 1;
    /** Через столько секунд без мыши камера на ходу возвращается за транспорт. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float LookReturn = 1.5f;
    /** Сколько лежит после падения, прежде чем управление вернётся, секунд. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) float RecoverTime = .7f;
    /** То же, когда падение видно со стороны: сколько встаёт, когда тело уже улеглось. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0.5)) float WatchedRecoverTime = 1.8f;
    /** Для анимаций, звука и интерфейса. */
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonMountStateChanged OnStateChanged;

    UFUNCTION(BlueprintPure, Category="Obolon") EObolonMountState GetState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Obolon") AActor* GetMount() const { return Ride; }
    /** Сколько длится нынешнее состояние, с. */
    float GetClock() const { return Clock; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsOnFoot() const { return State == EObolonMountState::OnFoot; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsMounted() const { return State == EObolonMountState::Mounted; }
    /** От начала посадки до конца высадки: положением персонажа управляет компонент. */
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsRiding() const { return !IsOnFoot() && State != EObolonMountState::Falling; }
    /** Свободный транспорт рядом, на который можно сесть, даже если прицел смотрит мимо. */
    UFUNCTION(BlueprintPure, Category="Obolon") AActor* GetCandidate() const { return Candidate.Get(); }

    UFUNCTION(BlueprintCallable, Category="Obolon") EObolonMountFail CanMount(AActor* Target) const;
    /** false, если сесть нельзя; причина пишется внизу экрана. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool TryMount(AActor* Target);
    /** false, если транспорт едет или встать негде: игрок остаётся в седле. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool TryDismount();
    /** Сразу в седло, без подхода и проверки расстояния: восстановление сохранения, сделанного в поездке. */
    bool Restore(AActor* Target);
    /** Сбрасывает седока с этой скоростью, см/с. bWatch — падает физикой тела, а камера показывает его со стороны, пока не встанет. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void ThrowOff(FVector Velocity, bool bWatch = false);
    /** Кадр снимает камера персонажа, а не транспорта. */
    bool UsesFootCamera() const { return !bLooking; }
    /** Падение без камеры со стороны: 1 — только упал на землю, 0 — встал. */
    float GetRecover() const;
    /** Падение видно со стороны: оружие и прицел не рисуются. */
    bool IsWatchingFall() const { return bWatching; }
    /** Сразу прекращает поездку в любом состоянии: смерть, телепорт, загрузка игры. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Abort();
    /** Причина отказа словами: для подсказки и строки внизу экрана. */
    static FText Reason(EObolonMountFail Why);
    /** Поза тела всадника в этом кадре: посадка, езда, высадка, падение со стороны. false — показывать нечего. */
    bool GetFigurePose(FObolonRiderPose& P) const;
    /** Середина капсулы на свободном месте рядом с транспортом. */
    bool FindDismountSpot(FVector& Centre) const;

    /** Вызывает персонаж, когда создаёт свой ввод. */
    void SetupInput(UEnhancedInputComponent* Input);

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    AObolonCharacter* Who() const;
    APlayerController* Player() const;
    IObolonMountable* Face() const { return Cast<IObolonMountable>(Ride.Get()); }
    void SetState(EObolonMountState To);
    void Tell(EObolonMountFail Why) const;
    void SetDriving(bool bOn);
    bool Begin(AActor* Target, float Blend);
    void Attach(float Blend);
    void Play(class UAnimMontage* Montage) const;
    /** Передаёт показ тела: true — его рисует седло (или никто), false — сам персонаж, позой от фигуры Was. */
    void Hide(bool bOn, const UObolonRiderFigure* Was = nullptr);
    FTransform RideGround() const;
    /** bLock — уходящий вид замирает: транспорт, с которого он снят, может сдвинуться или исчезнуть. */
    void Look(AActor* At, float Blend, bool bLock = false);
    /** bFresh — только что сел: второе оружие уходит в чехол. */
    void Sit(bool bFresh = false);
    /** Возвращает персонажу всё, кроме места, режима движения и пеших клавиш. */
    void Release(float Blend = 0);
    /** bKeepCamera — пешая камера уже показывает героя, заново её не ставить. */
    void StandAt(const FVector& Centre, bool bKeepCamera = false);
    void Land();
    /** Отпускает транспорт и роняет персонажа с того места, где он сидел. */
    void Fall(const FVector& Velocity, bool bWatch = false);
    /** Кадр падения со стороны: поза летящего, лежащего и встающего всадника и камера за ним. */
    void Watch(float Dt);
    /** Тело улеглось: ищет рядом место, где можно стоять, и начинает вставать. */
    void RiseUp();
    void StopWatch();
    /** Тело улеглось: курс героя — куда он встанет лицом. Взгляд при этом с места не сходит. */
    void FaceUp();
    /** С этой стороны упавшего не закрывают ни лошадь, ни стена. */
    bool SeesFrom(float Yaw, float Pitch) const;
    void Scan();
    void Follow(float Dt);
    bool CheckSpot(const FVector& Base, const FVector& P, FVector& Centre) const;
    bool IsFree(const FVector& Centre, const AActor* Ignore) const;
    FCollisionShape Body() const;
    FObolonRiderPose Tumble() const;
    /** Тело того, чьё падение видно. */
    UObolonRiderFigure* Fallen() const;
    UFUNCTION() void OnRideEnded(AActor* Actor, EEndPlayReason::Type Reason);

    void OnDrive(const FInputActionValue& Value);
    void OnDriveEnd() { Input.Throttle = Input.Steer = 0; }
    void OnLook(const FInputActionValue& Value);
    void BrakeOn() { Input.bBrake = true; }
    void BrakeOff() { Input.bBrake = false; }
    void JumpOn() { Input.bJump = true; }
    void BoostOn() { Input.bBoost = true; }
    void BoostOff() { Input.bBoost = false; }
    void OnLeave() { TryDismount(); }
    void OnView() { if (IObolonMountable* M = Face()) M->SwitchView(); }
    void HonkOn() { if (IObolonMountable* M = Face()) M->Honk(true); }
    void HonkOff() { if (IObolonMountable* M = Face()) M->Honk(false); }
    /** Чехол у седла: оружие со спины туда или обратно. */
    void OnCase();

    /** Раскладки по видам транспорта. В переходных состояниях не подключена ни одна. */
    UPROPERTY(Transient) TMap<EObolonMountKind, TObjectPtr<UInputMappingContext>> Contexts;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Keys;
    UPROPERTY(Transient) TObjectPtr<AActor> Ride;
    UPROPERTY(Transient) FObolonMountSetup Setup;
    /** От кого падаем: столкновение с ним выключено, пока не приземлимся. */
    TWeakObjectPtr<AActor> Dropped;
    TWeakObjectPtr<AActor> Candidate;
    EObolonMountState State = EObolonMountState::OnFoot;
    FObolonMountInput Input;
    FTransform RideAt; // последнее место транспорта на земле: нужно, когда он исчез
    FTransform From;   // начало движения к седлу (от седла) или к земле (в мире)
    FVector Exit = FVector::ZeroVector;
    float Clock = 0, Down = 0, ScanLeft = 0, LastYaw = 0, SinceLook = 0, ExitYaw = 0;
    FRotator ExitFrom = FRotator::ZeroRotator; // взгляд в начале высадки
    bool bHadCollision = true, bHadYaw = true, bWasHidden = false, bLooking = false, bWatching = false;
    /** Курс уже выставлен (FaceUp), камера обходит героя за спину. */
    bool bFaced = false;
    /** Упавшего что-то закрыло: камера обходит его сюда, градусы. */
    float Scout = 0, ScoutAt = 0, ScoutSpeed = 0;
    /** Транспорт, с которого упал: на нём остаётся фигура всадника; и куда он летит. */
    TWeakObjectPtr<AActor> Watched;
    float FallYaw = 0;
    /** Куда он в итоге встанет лицом. Обычно FallYaw; если там за спиной лошадь, поднимаясь, поворачивается туда, где его видно. */
    float StandYaw = 0;
    FObolonRiderPose Beside, Thrown; // стоял рядом перед посадкой; в какой позе вылетел
    FVector ThrownAt = FVector::ZeroVector;
    /** Падением управляет физика тела; потом встаёт с груди или со спины. */
    bool bLimp = false, bProne = true;
    /** Тело улеглось и встаёт. До этого — ещё летит. */
    bool bRisen = false;
};
