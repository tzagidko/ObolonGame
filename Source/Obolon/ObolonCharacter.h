#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ObolonFidget.h"
#include "ObolonGrips.h"
#include "ObolonInspect.h"
#include "ObolonRider.h"
#include "ObolonWalk.h"
#include "Perception/AISightTargetInterface.h"
#include "ObolonCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class AObolonRail;
class UObolonInteractionComponent;
class UObolonMantleComponent;
class UObolonMotionComponent;
class UObolonRollComponent;
class UObolonSlideComponent;
class UObolonSmokingComponent;
class UObolonDrunkComponent;
class UObolonCombatHudWidget;
class UObolonInteractionWidget;
class UObolonArsenal;
class UObolonCombatComponent;
class UObolonEquipmentComponent;
class UObolonMedicineComponent;
class UObolonMeleeComponent;
class UObolonStatusEffectComponent;
class UObolonStealthComponent;
class UObolonThrowComponent;
class UObolonWeaponDisplayComponent;
class UObolonWeaponWheelComponent;
class UObolonMountComponent;
class UObolonRiderFigure;
class UObolonWalkArm;
class UObolonStats;
class UPointLightComponent;
class USpotLightComponent;
struct FInputActionValue;
struct FObolonMap;

/**
 * Игрок. Вид от третьего лица: тело — та же модель, что в седле (SK_Rider), камера — UObolonWalkArm.
 *
 * Углы разделены. Курс тела — ControlRotation.Yaw, его, как обычно, применяет ACharacter. Камера смотрит туда же плюс Look.Offset.
 * Мышь меняет только Offset. Стоя он остаётся. На ходу герой поворачивается лицом туда, куда идёт, с прицелом и огнём — туда, куда смотрит камера;
 * взгляд в мире при этом на месте. Идёт он с первого кадра от взгляда, а не от того, куда повёрнуто тело.
 * Взгляд целиком — GetViewRotation(), GetControlRotation() — только тело.
 *
 * Столкновения и движение — капсула и CharacterMovement. Тело ничего не блокирует и ставится в конце кадра.
 * Все цифры ниже меняются в Blueprint-наследнике или прямо здесь; камера настраивается в CameraArm.
 */
UCLASS()
class OBOLON_API AObolonCharacter : public ACharacter, public IAISightTargetInterface
{
    GENERATED_BODY()
public:
    AObolonCharacter();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> Camera;
    /** Дистанция, высота, плечо, скорость возврата за спину, столкновения камеры. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonWalkArm> CameraArm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStats> Stats;

    /** Кнопка «взаимодействие»: что под прицелом, удержание, отмена. Настройки — UObolonInteractionSettings. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonInteractionComponent> Interaction;

    /** Оружие: урон, магазин, разброс и всё остальное лежит в файлах /Game/Weapons. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonArsenal> Arsenal;

    /** Полученный урон: зоны, броня, последствия. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonCombatComponent> Combat;
    /** Кровотечение, оглушение и другие временные состояния. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStatusEffectComponent> Effects;
    /** Броня, рюкзак и убранное оружие на теле. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonEquipmentComponent> Equipment;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMeleeComponent> Melee;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonThrowComponent> Throwing;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMedicineComponent> Medicine;
    /** Сигарета: в руке, в зубах, затяжка и бросок. Не мешает ни оружию, ни движению. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonSmokingComponent> Smoking;
    /** Опьянение: походка, кадр, глоток, отключка. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonDrunkComponent> Drunk;
    /** Насколько героя видно и слышно. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStealthComponent> Stealth;
    /** Круговое меню оружия: Tab. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonWeaponWheelComponent> Wheel;

    /** Записанные движения: корпус и руки на ходу, клипы подъёма и кувырка. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMotionComponent> Motion;
    /** Подъёмы на препятствия с земли и из полёта. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMantleComponent> Mantle;
    /** Мимика. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<class UObolonFaceComponent> Face;
    /** Кувырок на приземлении. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonRollComponent> Roll;
    /** Подкат со спринта. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonSlideComponent> Slide;

    /** Посадка на транспорт, езда и высадка. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountComponent> Mount;

    // Скорости, см/с. Скорость с прицелом задаёт оружие. Прыжок, гравитация и управление в воздухе лежат в CharacterMovement.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float WalkSpeed = 450;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float SprintSpeed = 700;
    /** Спокойный шаг, пока держат левый Alt. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float StrollSpeed = 175;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float CrouchSpeed = 225;
    /** Расход выносливости на бег, единиц в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float SprintCost = 20;
    /** Меньше этого запаса бег не начать. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float SprintMinStamina = 20;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float LookSensitivity = 1;
    /** Отклонение стика меньше этого — не движение: герой к взгляду не доворачивается. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=0, ClampMax=0.9)) float MoveDeadZone = .2f;
    /** Доворот тела к взгляду в движении: резкость, 1/с, и предел, градусов в секунду. Разгоняется и тормозит плавно, кругом — около 0,7 с. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=1)) float MoveTurnRate = 11;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=30)) float MoveTurnSpeed = 540;
    /** Попросили обратно на ходу: с каким трением тело гасит скорость. 8 — почти мгновенно, меньше — дольше и мягче. Вбок трение обычное, 8. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=1, ClampMax=8)) float BackFriction = 3;
    /** В полёте тело доворачивается медленно, траектория от этого не меняется. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=1)) float AirTurnRate = 6;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=30)) float AirTurnSpeed = 260;
    /** Столько секунд после выстрела герой на ходу ещё обращён к взгляду, а не по ходу: между выстрелами он не вертится. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=0)) float FaceAfterShot = 1.2f;
    /** Прыжок, нажатый в воздухе или во время действия не раньше чем за столько секунд до конца, выполнится сразу после него. Один раз. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=0, ClampMax=0.5)) float JumpBuffer = .16f;
    /** То же с прицелом и огнём. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float AimTurnRate = 14;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float AimTurnSpeed = 900;
    /** Выстрел ждёт, пока тело не довернётся к цели ближе этого угла: сквозь себя герой не стреляет. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move", meta=(ClampMin=1, ClampMax=80)) float FireAngle = 35;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float BaseFOV = 90;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float SprintFOV = 98;
    /** Сила толчка камеры на единицу скорости падения. 0 выключает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float LandKick = 0.3f;

    UFUNCTION(BlueprintPure, Category="Obolon") bool IsSprinting() const { return bSprinting; }
    /** Смещение камеры от приземления, см. */
    FVector GetCameraShift() const { return CameraShift; }

    /** Консоль в игре: ObolonHurt 25 */
    UFUNCTION(Exec) void ObolonHurt(float Amount);

    virtual void Tick(float Dt) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnMovementModeChanged(EMovementMode Was, uint8 WasCustom = 0) override;
    virtual void OnStartCrouch(float Adjust, float ScaledAdjust) override;
    virtual void OnEndCrouch(float Adjust, float ScaledAdjust) override;
    virtual void FellOutOfWorld(const UDamageType& Type) override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void UnPossessed() override;
    /** Глаза героя, а не камера: отсюда меряются расстояние и преграды. */
    virtual FVector GetPawnViewLocation() const override;
    /** Куда смотрит камера. */
    virtual FRotator GetViewRotation() const override;

    // ---- Взгляд
    /**
     * Луч центра экрана: им выбирают цель кнопка, подсказка и оружие. From лежит на этом луче у головы или плеча, поэтому то,
     * что стоит между камерой и героем, целью не станет. Считается по углам сейчас, без задержки на кадр.
     */
    virtual void GetLookRay(FVector& From, FVector& Dir) const;
    /** AI Perception: сколько точек тела открыто наблюдателю и насколько герой заметен. */
    virtual UAISense_Sight::EVisibilityResult CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength, int32* UserData = nullptr, const FOnPendingVisibilityQueryProcessedDelegate* Delegate = nullptr) override;
    /** Куда попадает луч взгляда: ближайшая преграда или точка вдали. */
    FVector GetAimPoint() const;
    /** Куда смотрит ствол: та же точка, но на краю предмета рука переводит оружие плавно. */
    FVector GetHoldPoint() const;
    /** Поворачивает тело и камеру так, чтобы центр экрана пришёлся на точку. */
    void LookAt(const FVector& Point);
    /** Камера за спину, ноги под тело, без переходов: возрождение, телепорт, сход с транспорта, выход из машины. bKeepCamera — только ноги: камера уже на месте. */
    /** Волна от взрыва рядом толкает волосы и полы плаща. */
    void FeelBlast(const FVector& At, float Radius);
    /** Снимок с ветром: остальные снимки без него. */
    bool bWindyShot = false;
    void ResetView(bool bKeepCamera = false);
    /** Камера смотрит на героя с этой стороны, его курс не меняется. ViewBack потом обводит её за спину: встаёт после падения. */
    void ViewFrom(float Yaw);
    void ViewBack(float Dt);
    /** Поворачивает тело, взгляд в мире остаётся. */
    void TurnBody(float Degrees);
    /** Стоит или присел, без прицела и огня: мышь обходит героя и тело не поворачивает. */
    bool IsFreeLook() const;
    /** Облокотиться на подоконник или перила. Оружие уходит на место; шаг, прыжок, прицел или оружие возвращают обратно. */
    void LeanOn(const AObolonRail* Rail);
    void StopLean();
    bool IsLeaning() const { return bLeaning; }
    /** Занят лошадью: гладит или кормит. Ходом и рукой управляет UObolonHorseMind; любое другое дело это прерывает. */
    void SetCaring(class UObolonHorseMind* To);
    class UObolonHorseMind* GetCaring() const { return Caring.Get(); }
    /** Подходит шагом к месту и поворачивается, камера остаётся. true — стоит там не дальше Near, см. */
    bool StepTo(const FVector& Spot, float Yaw, float Dt, float Near);
    /**
     * Поворачивает стоящего героя лицом к точке, камера остаётся. Звать каждый кадр, пока это нужно. true — точка не дальше Limit градусов от груди, можно действовать.
     * На ходу, в подъёме, кувырке и подкате тело занято движением: там сразу true, скорость та же. За спину рука не тянется и так (ObolonRider::Reach).
     */
    bool FaceTo(const FVector& Point, float Limit = 50);
    /** Сидит на лавке, а не стоит у перил. */
    bool IsSitting() const { return bSitting; }
    /** Рука тянется к предмету. */
    bool IsReaching() const;
    /** Бросок сигареты: поддерживающая рука уходит с оружия. Зажатый огонь продолжится, когда она вернётся. */
    void HoldFireForThrow(bool bLongGun);
    /** 0 — стоит прямо, 1 — локти на подоконнике. */
    float GetLean() const { return LeanIn; }
    /** Камера минус тело, градусы. */
    float GetLookOffset() const { return Look.Offset; }

    // ---- Движение
    /** Точка на земле под героем. */
    FVector GetFeet() const;
    /** Направление, которое игрок держит, от взгляда камеры; ноль — не держит. */
    FVector GetWish() const;
    bool WantsMove() const { return !MoveInput.IsZero(); }
    /** Кнопку приседа держат. */
    bool WantsLow() const { return bWantsLow; }
    /** В правой руке что-то есть: оружие, а не пустой кулак. */
    bool HoldsThing() const;
    /** Сколько герой ещё проедет по земле, если направление отпустили, см. */
    float GetHalt() const;
    /** Идёт подъём или кувырок. */
    bool IsActing() const;
    /** Подъём или кувырок отдал управление: поздно нажатый прыжок ещё считается. */
    void EndAction();
    /** Обращён к взгляду (прицел, огонь, удар), а не по ходу. */
    bool IsFacingLook() const;
    /** В полёте капсула распрямляется вверх от подошв: иначе тело за кадр провалилось бы на 35 см. */
    virtual void UnCrouch(bool bClientSimulation = false) override;
    /** Прыжок нажат только что и ещё не выполнен. */
    bool AsksJump() const;
    /** Сколько прыжков сработало от раннего нажатия: для проверок. */
    int32 GetBuffered() const { return Buffered; }

    // ---- Тело
    UObolonRiderFigure* GetFigure() const { return Figure; }
    const FObolonWalk& GetWalk() const { return Walk; }
    /** Клип отпускает тело: шаг продолжается с того места, где клип оставил ступни. */
    void TakeFeet();
    /** Пешая фигура. From — фигура, которую игрок видел до этого: переход идёт от её позы. */
    void ShowBody(const UObolonRiderFigure* From = nullptr);
    void HideBody();
    /** Броня и убранное оружие — на той фигуре, которую сейчас видно. */
    void DressBody();
    /** Не игрок: позу можно считать реже, а оружие и камеру не возить за капсулой каждый шаг. */
    void SpareBody();
    UObolonWeaponDisplayComponent* GetGun() const { return Gun; }
    const FTransform& GetGunPut() const { return GunPut; }
    /** Тянется правой рукой к точке: подбор, стойка, верстак. */
    /** Оружие Id берут из чехла у седла или кладут в него: рука идёт туда, а не за спину. nullptr — всё как обычно. */
    void ReachCase(class UObolonScabbard* At, const FGuid& Id);
    void ReachFor(const FVector& Point, float Seconds = .55f);
    /** Плечо камеры: 1 — правое, -1 — левое. */
    float GetShoulder() const;

    // ---- Точки подключения оружия. Стрельбу считает UObolonArsenal, эти функции дают ему место в мире.
    /** Середина груди: отсюда проверяется, не за стеной ли уже ствол. */
    FVector GetChest() const;
    /** Рукоять в правой кисти: место и поворот оружия, X — вдоль ствола. */
    FTransform GetGrip() const;
    /** Где рукояти быть, раз кулак стоит так: ладонь лежит на ней по таблице хватов. */
    FTransform GetFistGrip() const;
    /** Конец ствола. Здесь вспышка и начало трассера. */
    FVector GetMuzzle() const;
    /** Всё, что верхняя часть тела знает об оружии: куда ствол, поднят ли, перезарядка, откат. Другая система оружия заполняет то же. */
    ObolonRider::FCarry GetCarry() const;
    /** Ствол к плечу в этом же кадре: выстрел с опущенного оружия должен выйти из ствола. */
    void RaiseGun();
    /** После выстрела с опущенного пистолета: рука поднимается дальше оттуда, где была. */
    void EaseGun(float Ready);
    /** 0 — оружие опущено, 1 — поднято к цели. */
    float GetGunReady() const { return GunReady; }
    bool IsOnTarget() const { return GunReady >= 1 && GunLow < .01f; }
    /** Через сколько секунд полёта под ногами окажется земля; 10 — нескоро. */
    float GetLandingTime() const;
    /** Прежнее движение рук закончилось, переход не идёт. */
    bool IsSettled() const { return Settle.GetLeft() <= 0; }
    bool IsGunShown() const { return bGunShown; }
    /** Оружие не в кулаке: подброшено или крутится на пальце. */
    bool IsGunFree() const { return Held.bFree || GunBack > 0; }
    const ObolonRider::FHeld& GetHeld() const { return Held; }
    /** Редкое движение стоя без дела, 0 — его нет: 1–3 — с оружием, от 11 — действия в покое по порядку EObolonFidget. */
    int32 GetTrick() const { return Trick ? Trick : Fidget.IsOn() ? 10 + int32(Fidget.GetMove()) : 0; }
    const FObolonFidget& GetFidget() const { return Fidget; }
    /** Разрешено ли это действие сейчас: стоит спокойно, руки пустые или с опущенным пистолетом, шапка и маска не мешают. */
    bool CanFidget(EObolonFidget Move) const;
    /** Консоль в игре: ObolonFidget Nose или ObolonFidget 9 — любое из девяти действий в покое, Docs/Characters/IdleActions.md. */
    UFUNCTION(Exec) void ObolonFidget(const FString& Name);
    /** Консоль в игре: ObolonTrick 1 — подбросить и поймать, 2 — осмотреть, 3 — покрутить на пальце. */
    UFUNCTION(Exec) void ObolonTrick(int32 Kind);
    /** Клавиша I и консоль в игре: рассмотреть то, что в руках, глазами героя. Второй раз — закончить. Docs/Weapons/Inspect.md. */
    UFUNCTION(Exec) void ObolonInspect();
    const FObolonInspect& GetInspect() const { return Inspect; }
    const FObolonGrips& GetGrips() const { return Grips; }
    /** Стоит под открытым небом, и ветер сильный. */
    bool IsInStrongWind() const;
    /** Стоит спокойно, и в руках то, что можно рассмотреть. */
    bool CanInspect() const;
    /** Где глаза при осмотре и середина головы, которую камера огибает. */
    void GetInspectEyes(FTransform& Eyes, FVector& Head) const;
    /** Огонь нажат, даже если тело ещё доворачивается. */
    bool WantsFire() const;
    bool IsFlashing() const { return FlashLeft > 0; }
    uint64 FlashFrame = 0; // кадр выстрела: в нём вспышка видна всегда, каким бы долгим он ни был
    float FlashFull = .08f; // вся жизнь вспышки, с: на неё приходится шесть нарисованных кадров
    float BarrelHeat = 0, WispDebt = 0; // ствол греется от выстрелов и дымит, пока не остынет
    /** То, на что подействует кнопка взаимодействия прямо сейчас, или nullptr. */
    AActor* FindUsable() const;
    /** Нажать и отпустить кнопку взаимодействия. */
    void Use();
    /** Отпустить огонь, прицел, замах. */
    void ReleaseFire();
    /** Отпустить всё, что удерживается: пересадка в машину, окно, смерть. */
    void ReleaseKeys();
    int32 GetSteps() const { return Steps; }
    /** Звук шага по тому, что под ногами. At — касание в другом месте: ладони на краю, спина в кувырке. Такое не считается шагом, и охрана его не слышит. */
    void PlayStep(float Volume, const FVector* At = nullptr);
    FName GetStepSurface() const { return StepSurface; }
    bool HasTorchOn() const;
    void SetTorch(bool bOn);
    /** Пешая раскладка клавиш. Выключение отпускает всё, что было зажато. */
    void SetFootControls(bool bOn);

protected:
    virtual void BeginPlay() override;
    /** Через две секунды после смерти. Игрок возвращается к контрольной точке, NPC остаётся лежать. */
    virtual void AfterDeath();
    UFUNCTION() virtual void Die();
    /** Поза на этот кадр. */
    /** Чьё это тело: модель на скелете SK_Rider. */
    virtual TSoftObjectPtr<class USkeletalMesh> GetModel() const;
    virtual bool PoseBody(FObolonRiderPose& P);
    /** Тело обмякло и падает по физике, оружие остаётся в кисти. Recollect — тело снова ведёт поза, переход Seconds секунд. */
    bool GoLimp(const FVector& Velocity, const FVector& Spin);
    void Recollect(float Seconds);
    bool IsLimp() const { return bLimp; }
    bool bDying = false;
    bool bLimp = false;

private:
    void Move(const FInputActionValue& Value);
    void JumpOn();
    void StopMove() { MoveInput = FVector2D::ZeroVector; }
    void LookAround(const FInputActionValue& Value);
    void SprintOn() { bWantsSprint = true; }
    void SprintOff() { bWantsSprint = false; }
    void StrollOn() { bWantsStroll = true; }
    void StrollOff() { bWantsStroll = false; }
    void CrouchOn();
    void CrouchOff();
    /** bMoved — CharacterMovement в этом кадре уже сдвинул капсулу. */
    void StartJump(bool bMoved);
    void UpdateAir();
    void ShowState() const;
    void FireOn();
    void FireOff();
    void AimOn();
    void AimOff();
    void Reload();
    void Pick(int32 Index);
    void SwapLast();
    void Heal();
    /** V: горящую сигарету бросает, без неё — лечение. */
    void ThrowOn();
    void ThrowOff();
    void PuffOff();
    /** Тело обращено туда же, куда камера: прицел, огонь, бросок. */
    bool TurnsWithLook() const;
    void SwitchShoulder();
    void ToggleDevice();
    void DropWeapon();
    void Cycle(int32 Step);
    void CardStep(int32 Step) { Interaction->MoveCard(Step); }
    void Whistle();
    void ToggleTorch();
    void UseOn();
    void UseOff();
    void UseCancel();
    void UseOther();
    void ShowWeapon();
    void ShowShot();
    void ShowGun(bool bOn);
    /** Поза пешей фигуры на этот кадр. false — героя не видно. */
    /** Кисть уже на месте: оружие ложится в неё. */
    void HoldGun();
    void LaySling();
    double SlungAt = 0;
    bool GunUp() const;
    UFUNCTION() void Used(AActor* Target, FName ObjectID);
    void ShowSlots();
    UFUNCTION() void ShowThrowables();
    friend class AObolonProbe;
    friend class UObolonDrunkComponent;
    UFUNCTION() void WeighLoad();
    void WheelOn();
    void WheelOff();
    void ToggleBag();
    bool bLeftReach = false;
    /** Оружие в кисти упавшего. */
    FTransform DeadGrip;
    void UpdateLook(float Dt);
    void UpdateSprint(float Dt);
    void UpdateGun(float Dt);
    /** Расстояние до точки под прицелом без скачков на краях предметов: по нему любое оружие и фонарик поворачиваются плавно. */
    void UpdateAim(float Dt, bool bUp);
    void UpdatePistol(float Dt, bool bUp);
    /** Стоит, и руки ничем не заняты. */
    bool IsStill() const;
    /** Стоит без дела с опущенным оружием. */
    bool IsIdle() const;
    /** Стоит, и ничего вокруг и в руках его не занимает. Что в руках — неважно. */
    bool IsFree() const;
    /** Стоит без дела с пустыми руками. */
    bool IsAtEase() const;
    /** Вокруг спокойно: нет тревоги, окна, сигареты, он не пьян в стельку. */
    bool IsCalmAround() const;
    /** Действие по погоде, времени суток и тому, что было недавно. */
    EObolonFidget PickFidget() const;
    void UpdateTrick(float Dt);
    void UpdateInspect(float Dt, bool bHurt);
    /** bCut — прервали: камера возвращается быстрее, звуки гаснут. */
    void StopInspect(bool bCut);
    /** Есть ли перед лицом место для рук и оружия, если повернуться туда. */
    bool HasRoom(float Yaw) const;
    /** Что сейчас мешает ветру: дом, шапка, накидка, ствол за спиной, кувырок. */
    void UpdateCloth(float Dt);
    float OpenWait = 0;
    double PushedAt = -100;
    void UpdateCamera(float Dt);

    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Keys;
    UPROPERTY(Transient) TObjectPtr<UObolonRiderFigure> Figure;
    UPROPERTY() TObjectPtr<UObolonWeaponDisplayComponent> Gun;
    UPROPERTY() TObjectPtr<USceneComponent> Muzzle;
    UPROPERTY() TObjectPtr<USceneComponent> Flash;
    /** Рисунок вспышки: SM_FxFlash с кадрами из T_FxFlash. */
    UPROPERTY() TObjectPtr<UStaticMeshComponent> FlashDrawn;
    UPROPERTY() TObjectPtr<UPointLightComponent> FlashLight;
    UPROPERTY() TObjectPtr<USpotLightComponent> Torch; // фонарик, клавиша F, если он есть в инвентаре
    int32 Steps = 0;
    FName StepSurface;

    FVector2D MoveInput = FVector2D::ZeroVector;
    FVector CameraShift = FVector::ZeroVector;
    bool bWantsSprint = false, bSprinting = false, bWantsStroll = false, bWantsLow = false;
    /** Когда нажали прыжок, который пока нельзя выполнить. bJumpNow — уже можно. */
    double JumpAskedAt = -10;
    bool bJumpNow = false;
    int32 Buffered = 0;
    /** Огонь нажат, пока герой стоял боком: выстрелит, когда довернётся. bFireHeld — кнопку ещё держат. */
    bool bFirePending = false, bFireHeld = false;
    bool bGunShown = true, bSamePose = false;
    /** Тело доворачивается к взгляду: идёт или целится. */
    bool bTurning = false;
    FObolonLook Look;
    FObolonWalk Walk;
    FObolonRiderPose WalkPose;
    FVector WalkFeet = FVector::ZeroVector;
    double WalkedAt = 0;
    ObolonRider::FHeld Held;
    FObolonSettle Settle;
    /** Оружие от правого кулака. Обычно они совпадают; при броске пистолета и работе затвором — нет. */
    /** Где оружие легло в кисть. До следующей позы оно ещё едет вместе с капсулой, а руки стоят. */
    FTransform GunPut;
    FTransform GunAt;
    /** Пальцы и ладони по таблице хватов, и на сколько рукоять от этого сдвинулась в кулаке. */
    FObolonGrips Grips;
    FTransform GunFit;
    /** Редкое движение прервали, пока оружие было не в кулаке: оно доходит до ладони отсюда. */
    FTransform GunFrom;
    float GunBack = 0, PoseDt = 0, FreeArms = 0;
    bool bAfterEmpty = false; // до него в руках ничего не было
    FVector PosedFeet = FVector::ZeroVector; // где стоял герой, когда тело ставили в позу
    int32 Trick = 0, LastTrick = 0;
    float TrickTime = 0, TrickWait = 0;
    FObolonInspect Inspect;
    double InspectAsked = -10;                      // нажал, но оружие ещё опускается или герой поворачивается
    float InspectYaw = 0;                           // куда повернётся, чтобы рассмотреть
    bool bInspectTurns = false;
    float InspectMelt = 0, InspectOwn = 0;          // за сколько руки переходят к осмотру и от него; 1 — оружие идёт своим путём, а не за ладонью
    FVector2D PeekLook = FVector2D::ZeroVector;     // мышь при осмотре: вправо, вверх, градусов
    FVector PeekMean = FVector::ZeroVector, PeekSway = FVector::ZeroVector; // насколько грудь ушла от расчётной позы: в среднем и сейчас
    UPROPERTY(Transient) TArray<TObjectPtr<class UAudioComponent>> InspectVoices;
    /** Ближе этого, см, камера прячет героя. */
    static constexpr float HideNear = 42;
    FObolonFidget Fidget;
    EObolonFidget LastFidget = EObolonFidget::None;
    bool bRested = false;                           // первое действие уже было: дальше они идут чаще
    double FoughtAt = -1000, DustyAt = -1000;       // когда дрался и когда кувыркался
    float HealthWas = 0;
    /** Середина хвата относительно модели: её поворачивает набор движений. */
    FQuat HandTurn = FQuat::Identity;
    FVector ReachPoint = FVector::ZeroVector;
    /** Чехол у седла, к которому сейчас тянется рука, и чьё это оружие. */
    TWeakObjectPtr<class UObolonScabbard> AtCase;
    FGuid CaseItem;
    double ReachAt = -10, WhistledAt = -10;
    /** Рука ждёт, пока герой повернётся к предмету; ReachAsked — с какого времени. */
    bool bReachWaits = false;
    double ReachAsked = -10;
    void UpdateReach();
    /** Куда повернуться лицом и до какого времени (FaceTo). */
    float FaceYaw = 0;
    double FaceUntil = -10;
    void UpdateLean(float Dt);
    TWeakObjectPtr<class UObolonHorseMind> Caring;
    bool bCaring = false;
    FTransform LeanEdge;
    FVector LeanSpot = FVector::ZeroVector;
    float LeanIn = 0;
    /** Ближе этого, см, к месту у подоконника герой уже не шагает, а пододвигается. */
    static constexpr float LeanNear = 28;
    float LeanFar = 0, LeanWait = 0;
    bool bMeleeOff = false; // удар отпущен, но рука ещё несёт сигарету к губам
    bool bLeaning = false, bSitting = false, bLeanHeld = false; // шаг был зажат ещё до подоконника
    float ReachTime = .5f;
    /** Что высыпается при перезарядке: пустой магазин пистолета, гильзы револьвера. */
    void SpillGun();
    float LoadWas = 0;
    bool bMagazineMoved = false;
    float FlashLeft = 0, GunGuard = 0, GunKick = 0, GunPush = 0, GunJolt = 0, GunLift = 0, GunMove = 0, GunLow = 0, GunLowRate = 0, GunReady = 0;
    FObolonEase LookFOV; // угол обзора без прицела
    /** Единица, делённая на расстояние до точки под прицелом: угол руки зависит именно от неё. AimSlip — остаток последнего скачка, он тает. */
    float AimNear = 0, AimSlip = 0, AimSlipRate = 0;
    float EyeZ = 72, LandZ = 0, LandSpeed = 0;
};

/** Полоски здоровья и выносливости, патроны, прицел, отметка попадания. В городе ещё строка маршрута. В городе и в районе миникарта и карта на M. */
UCLASS()
class OBOLON_API AObolonHUD : public AHUD
{
    GENERATED_BODY()
public:
    AObolonHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void DrawHUD() override;

    /** Большая карта района или города (клавиша M). */
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetBigMap(bool bOpen);
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsBigMapOpen() const { return bBigMap; }
    /** Карта открыта или закрыта этим же кадром: её кнопки больше никому не достаются. */
    bool TakesKeys() const { return bBigMap || GFrameCounter == MapClosed; }
    struct FObolonMapUse& GetMapUse() { return *Use; }
    const TSharedPtr<FObolonMap>& GetMap() const { return Map; }
    const UObolonInteractionWidget* GetPrompt() const { return Prompt; }
    UObolonCombatHudWidget* GetCombat() const { return Combat; }
    /** Район: сколько контуров у карты. Город: сколько ячеек сетки в картинке. 0 — карты нет. */
    UFUNCTION(BlueprintPure, Category="Obolon") int32 GetMapShapes() const;
    /** Город: доли дорог, домов и воды на карте. */
    UFUNCTION(BlueprintPure, Category="Obolon") FVector GetMapShares() const;
    /** Описание карты одной строкой, для проверок. */
    UFUNCTION(BlueprintPure, Category="Obolon") FString GetMapInfo() const;
    /** Радиус миникарты сейчас, метры: верхом на скорости она отдаляется. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetMapReach() const { return Reach; }

private:
    TSharedPtr<FObolonMap> Map;
    /** Одна подсказка на игрока: персонажи меняются, она остаётся. */
    UPROPERTY(Transient) TObjectPtr<UObolonInteractionWidget> Prompt;
    UPROPERTY(Transient) TObjectPtr<class UObolonCardWidget> Card;
    UPROPERTY(Transient) TObjectPtr<UObolonCombatHudWidget> Combat;
    /** Кто стоял, когда карту открыли: ему и вернуть управление. */
    TWeakObjectPtr<AObolonCharacter> MapPawn;
    TSharedPtr<struct FObolonMapUse> Use;
    uint64 MapClosed = 0;
    bool bBigMap = false, bMapHands = false;
    float Reach = 0;
};

/** Режим игры для тестовой карты движения. Город использует AObolonMode с тем же персонажем. */
UCLASS()
class OBOLON_API AObolonMoveMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AObolonMoveMode();
    virtual void StartPlay() override;
};
