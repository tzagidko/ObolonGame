#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ObolonInteract.h"
#include "ObolonRider.h"
#include "ObolonWalk.h"
#include "ObolonCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UObolonInteractionComponent;
class UObolonInteractionWidget;
class UObolonArsenal;
class AObolonPickup;
enum class EObolonWear : uint8;
enum class EObolonModSlot : uint8;
class UObolonCombatComponent;
class UObolonEquipmentComponent;
class UObolonStatusEffectComponent;
class UObolonMountComponent;
class UObolonRiderFigure;
class UObolonWeapon;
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
 * Мышь меняет только Offset. Стоя он остаётся; в движении, с прицелом и огнём переходит в курс тела: герой доворачивается к взгляду,
 * а взгляд в мире на месте. Идёт герой с первого кадра туда, куда смотрит камера, а не туда, куда повёрнуто тело.
 * Взгляд целиком — GetViewRotation(), GetControlRotation() — только тело.
 *
 * Столкновения и движение — капсула и CharacterMovement. Тело ничего не блокирует и ставится в конце кадра.
 * Все цифры ниже меняются в Blueprint-наследнике или прямо здесь; камера настраивается в CameraArm.
 */
UCLASS()
class OBOLON_API AObolonCharacter : public ACharacter, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonCharacter();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> Camera;
    /** Дистанция, высота, плечо, скорость возврата за спину, столкновения камеры. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonWalkArm> CameraArm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStats> Stats;
    /** Вход урона, надетая броня, кровотечение. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonCombatComponent> Combat;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonEquipmentComponent> Equipment;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStatusEffectComponent> Status;

    /** Кнопка «взаимодействие»: что под прицелом, удержание, отмена. Настройки — UObolonInteractionSettings. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonInteractionComponent> Interaction;

    /** Оружие: урон, магазин, разброс и всё остальное лежит в файлах /Game/Weapons. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonArsenal> Arsenal;

    /** Посадка на транспорт, езда и высадка. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountComponent> Mount;

    // Скорости, см/с. Скорость с прицелом задаёт оружие. Прыжок, гравитация и управление в воздухе лежат в CharacterMovement.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float WalkSpeed = 450;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Move") float SprintSpeed = 700;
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
    /** Консоль: ObolonWound 20 head 1 — рана в зону (torso, head, arm, leg) через броню, 1 — с кровотечением. */
    UFUNCTION(Exec) void ObolonWound(float Amount, FName Zone, float Bleed);
    /** Консоль: ObolonTrick 1 — подбросить пистолет, 2 — осмотреть, 3 — крутить на пальце. Сам герой делает это изредка, когда стоит без дела. */
    UFUNCTION(Exec) void ObolonTrick(int32 Kind);

    // ---- Сумка (ObolonBag.cpp): окно по Tab. Слева вещи, справа надетое, оружие и его модификации.
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override;
    /** Применить предмет из сумки: надеть, взять в руки, зарядить, поставить, вылечиться. Тратится только при успехе. Why — почему нет. */
    bool UseItem(FName Item, FString& Why);
    /** Снять броню с этого места в сумку. */
    bool TakeOff(EObolonWear Place, FString& Why);
    /** Снять модификацию с оружия в руках в сумку. */
    bool RemoveMod(EObolonModSlot Place, FString& Why);
    /** Положить экземпляр на землю перед собой. */
    AObolonPickup* DropWeapon(const FGuid& Id);

    virtual void Tick(float Dt) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnStartCrouch(float Adjust, float ScaledAdjust) override;
    virtual void OnEndCrouch(float Adjust, float ScaledAdjust) override;
    virtual void FellOutOfWorld(const UDamageType& Type) override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void UnPossessed() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    /** Глаза героя, а не камера: отсюда меряются расстояние и преграды. */
    virtual FVector GetPawnViewLocation() const override;
    /** Куда смотрит камера. */
    virtual FRotator GetViewRotation() const override;

    // ---- Взгляд
    /**
     * Луч центра экрана: им выбирают цель кнопка, подсказка и оружие. From лежит на этом луче у головы или плеча, поэтому то,
     * что стоит между камерой и героем, целью не станет. Считается по углам сейчас, без задержки на кадр.
     */
    void GetLookRay(FVector& From, FVector& Dir) const;
    /** Куда попадает луч взгляда: ближайшая преграда или точка вдали. */
    FVector GetAimPoint() const;
    /** Куда смотрят ствол и фонарь: на той же линии взгляда, но расстояние меняется плавно. Иначе на краю каждого предмета рука прыгала бы. */
    FVector GetHoldPoint() const;
    /** Поворачивает тело и камеру так, чтобы центр экрана пришёлся на точку. */
    void LookAt(const FVector& Point);
    /** Камера за спину, ноги под тело, без переходов: возрождение, телепорт, сход с транспорта, выход из машины. bKeepCamera — только ноги: камера уже на месте. */
    void ResetView(bool bKeepCamera = false);
    /** Камера смотрит на героя с этой стороны, его курс не меняется. ViewBack потом обводит её за спину: встаёт после падения. */
    void ViewFrom(float Yaw);
    void ViewBack(float Dt);
    /** Стоит или присел, без прицела и огня: мышь обходит героя и тело не поворачивает. */
    bool IsFreeLook() const;
    /** Камера минус тело, градусы. */
    float GetLookOffset() const { return Look.Offset; }

    // ---- Тело
    UObolonRiderFigure* GetFigure() const { return Figure; }
    const FObolonWalk& GetWalk() const { return Walk; }
    /** Пешая фигура. From — фигура, которую игрок видел до этого: переход идёт от её позы. */
    void ShowBody(const UObolonRiderFigure* From = nullptr);
    void HideBody();

    // ---- Точки подключения оружия. Стрельбу считает UObolonArsenal, эти функции дают ему место в мире.
    /** Середина груди: отсюда проверяется, не за стеной ли уже ствол. */
    FVector GetChest() const;
    /** Рукоять в правой кисти: место и поворот оружия, X — вдоль ствола. */
    FTransform GetGrip() const;
    /** Конец ствола. Здесь вспышка и начало трассера. */
    FVector GetMuzzle() const;
    /** Всё, что верхняя часть тела знает об оружии: куда ствол, поднят ли, перезарядка, откат. Другая система оружия заполняет то же. */
    ObolonRider::FCarry GetCarry() const;
    /** Ствол к плечу в этом же кадре: выстрел с опущенного оружия должен выйти из ствола. */
    void RaiseGun();
    /** Выстрел посчитан, но видно, как рука поднимается: возвращает её туда, где она была. */
    void EaseGun(float Ready);
    /** Огонь нажат, даже если тело ещё доворачивается. */
    bool WantsFire() const;
    /** 0 — оружие опущено, 1 — поднято к цели. */
    float GetGunReady() const { return GunReady; }
    /** Поднято и не прижато к груди бегом. */
    bool IsOnTarget() const { return GunReady >= 1 && GunLow < .01f; }
    /** Переход между действиями рук закончен. */
    bool IsSettled() const { return Settle.GetLeft() <= 0; }
    /** Модель оружия в кадре. */
    const UObolonWeapon* GetShownWeapon() const { return Shown; }
    /** Магазин или патроны в левой руке. */
    bool HasClip() const { return InHand.bItem; }
    bool IsGunShown() const { return bGunShown; }
    /** Редкое движение с пистолетом: 0 — нет. */
    int32 GetTrick() const { return Trick; }
    /** Оружие сейчас не в кулаке: летит или крутится на пальце. */
    bool IsGunFree() const { return InHand.bFree; }
    bool IsFlashing() const { return FlashLeft > 0; }
    /** То, на что подействует кнопка взаимодействия прямо сейчас, или nullptr. */
    AActor* FindUsable() const;
    /** Нажать и отпустить кнопку взаимодействия. */
    void Use();
    /** Отпустить всё, что удерживается: пересадка в машину, окно, смерть. */
    void ReleaseKeys();
    int32 GetSteps() const { return Steps; }
    FName GetStepSurface() const { return StepSurface; }
    bool HasTorchOn() const;
    /** Пешая раскладка клавиш. Выключение отпускает всё, что было зажато. */
    void SetFootControls(bool bOn);

protected:
    virtual void BeginPlay() override;

private:
    void Move(const FInputActionValue& Value);
    void StopMove() { MoveInput = FVector2D::ZeroVector; }
    void LookAround(const FInputActionValue& Value);
    void SprintOn() { bWantsSprint = true; }
    void SprintOff() { bWantsSprint = false; }
    void CrouchOn() { Crouch(); }
    void CrouchOff() { UnCrouch(); }
    void FireOn();
    void FireOff();
    void AimOn();
    void AimOff();
    void Reload();
    void Pick(int32 Index);
    void Cycle(int32 Step);
    void ToggleTorch();
    void ToggleFists();
    void Treat();
    void UseOn();
    void UseOff();
    void UseCancel();
    void UseOther();
    void PlayStep(float Volume);
    void ShowWeapon();
    void SwapGun();
    void ShowClip();
    void ShowShot();
    void ShowGun(bool bOn);
    /** Поза пешей фигуры на этот кадр. false — героя не видно. */
    bool PoseBody(FObolonRiderPose& P);
    /** Кисть уже на месте: оружие ложится в неё. */
    void HoldGun();
    bool GunUp() const;
    FVector GetFeet() const;
    UFUNCTION() void Die();
    void Respawn();

    void UpdateLook(float Dt);
    void UpdateSprint(float Dt);
    void UpdateGun(float Dt);
    /** Стоит без дела с пистолетом в опущенной руке. */
    bool IsIdle() const;
    void UpdateTrick(float Dt);
    void UpdateCamera(float Dt);

    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Keys;
    UPROPERTY(Transient) TObjectPtr<UObolonRiderFigure> Figure;
    UPROPERTY() TObjectPtr<USceneComponent> Gun;
    UPROPERTY() TObjectPtr<USceneComponent> Muzzle;
    UPROPERTY() TObjectPtr<USceneComponent> Flash;
    UPROPERTY() TObjectPtr<UPointLightComponent> FlashLight;
    UPROPERTY() TObjectPtr<USpotLightComponent> Torch; // фонарик, клавиша F, если он есть в инвентаре
    int32 Steps = 0;
    FName StepSurface;

    FVector2D MoveInput = FVector2D::ZeroVector;
    FVector CameraShift = FVector::ZeroVector;
    bool bWantsSprint = false, bSprinting = false, bDying = false;
    /** Огонь нажат, пока герой стоял боком: выстрелит, когда довернётся. bFireHeld — кнопку ещё держат. */
    bool bFirePending = false, bFireHeld = false;
    bool bGunShown = true, bSamePose = false;
    /** Модель, которая сейчас в кадре. При смене прежняя видна, пока рука не дошла до кобуры. */
    UPROPERTY(Transient) TObjectPtr<UObolonWeapon> Shown;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Clip; // магазин, обойма или патроны в левой ладони
    bool bSwap = false;
    ObolonRider::FHeld InHand;
    FObolonSettle Settle;
    FTransform GunAt; // оружие от правого кулака
    /** Редкое движение прервали, пока оружие было не в кулаке: оно доходит до ладони отсюда. */
    FTransform GunFrom;
    float GunBack = 0;
    int32 Trick = 0, LastTrick = 0;
    float TrickTime = 0, TrickWait = 0;
    float PoseDt = 0;
    /** Тело доворачивается к взгляду: идёт или целится. */
    bool bTurning = false;
    FObolonLook Look;
    FObolonWalk Walk;
    FObolonRiderPose WalkPose;
    FVector WalkFeet = FVector::ZeroVector;
    double WalkedAt = 0;
    float FlashLeft = 0, GunKick = 0, GunPush = 0, GunJolt = 0, GunLift = 0, GunLow = 0, GunMove = 0, GunReady = 0, LookFOV = 90;
    /** Что высыпается при перезарядке: пустой магазин пистолета, гильзы револьвера. */
    void SpillGun();
    float LoadWas = 0;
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
    const UObolonInteractionWidget* GetPrompt() const { return Prompt; }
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
    bool bBigMap = false;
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
    virtual void RestartPlayer(AController* NewPlayer) override;
};
