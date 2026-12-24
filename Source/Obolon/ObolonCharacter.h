#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ObolonCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UObolonInteractionComponent;
class UObolonInteractionWidget;
class UObolonArsenal;
class UObolonMountComponent;
class UObolonStats;
class UPointLightComponent;
class USpotLightComponent;
struct FInputActionValue;
struct FObolonMap;

/** Персонаж от первого лица. Все цифры ниже меняются в Blueprint-наследнике или прямо здесь. */
UCLASS()
class OBOLON_API AObolonCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    AObolonCharacter();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonStats> Stats;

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

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float BaseFOV = 90;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float SprintFOV = 98;
    /** Размах покачивания, см. 0 выключает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float BobHeight = 1.8f;
    /** Длина двух шагов, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float BobStride = 320;
    /** Сила толчка камеры на единицу скорости падения. 0 выключает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Camera") float LandKick = 0.3f;

    UFUNCTION(BlueprintPure, Category="Obolon") bool IsSprinting() const { return bSprinting; }
    /** Смещение камеры от покачивания и приземления, см. */
    FVector GetCameraShift() const { return CameraShift; }

    /** Консоль в игре: ObolonHurt 25 */
    UFUNCTION(Exec) void ObolonHurt(float Amount);

    virtual void Tick(float Dt) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnStartCrouch(float Adjust, float ScaledAdjust) override;
    virtual void OnEndCrouch(float Adjust, float ScaledAdjust) override;
    virtual void FellOutOfWorld(const UDamageType& Type) override;
    virtual void UnPossessed() override;
    /** Пули летят ровно из камеры, со всеми её сдвигами. */
    virtual FVector GetPawnViewLocation() const override;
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
    void ShowGun(bool bOn);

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
    void UseOn();
    void UseOff();
    void UseCancel();
    void UseOther();
    void PlayStep(float Volume);
    void ShowWeapon();
    void ShowShot();
    UFUNCTION() void Die();
    void Respawn();

    void UpdateSprint(float Dt);
    void UpdateGun(float Dt);
    void UpdateCamera(float Dt);

    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Keys;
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
    float FlashLeft = 0, GunKick = 0, GunLow = 0, LookFOV = 90;
    FVector2D GunSway = FVector2D::ZeroVector;
    FRotator LastView = FRotator::ZeroRotator;
    float EyeZ = 0, BobPhase = 0, BobAlpha = 0, LandZ = 0, LandSpeed = 0;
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
};
