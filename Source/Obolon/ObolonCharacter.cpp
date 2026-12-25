#include "ObolonCharacter.h"
#include "Obolon.h"
#include "ObolonCombat.h"
#include "ObolonDummy.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGear.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.h"
#include "ObolonInterior.h"
#include "ObolonMap.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonProbe.h"
#include "ObolonStats.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInterface.h"
#include "NavigationInvokerComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

static constexpr float GunBackTime = .16f; // за сколько оружие доходит до ладони, если редкое движение прервали

AObolonCharacter::AObolonCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(34, 90);
    BaseEyeHeight = 72;
    CrouchedEyeHeight = 38;
    bUseControllerRotationYaw = true;

    CameraArm = CreateDefaultSubobject<UObolonWalkArm>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false; // поворот приходит со штанги
    Stats = CreateDefaultSubobject<UObolonStats>(TEXT("Stats"));
    Combat = CreateDefaultSubobject<UObolonCombatComponent>(TEXT("Combat"));
    Equipment = CreateDefaultSubobject<UObolonEquipmentComponent>(TEXT("Equipment"));
    Status = CreateDefaultSubobject<UObolonStatusEffectComponent>(TEXT("Status"));
    Arsenal = CreateDefaultSubobject<UObolonArsenal>(TEXT("Arsenal"));
    Interaction = CreateDefaultSubobject<UObolonInteractionComponent>(TEXT("Interaction"));
    Mount = CreateDefaultSubobject<UObolonMountComponent>(TEXT("Mount"));
    CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("LocalNav"));

    // Оружие в натуральную величину. В кисть его кладёт HoldGun, а между кадрами оно едет вместе с капсулой.
    Gun = CreateDefaultSubobject<USceneComponent>(TEXT("Gun"));
    Gun->SetupAttachment(GetCapsuleComponent());
    Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
    Muzzle->SetupAttachment(Gun);
    Flash = CreateDefaultSubobject<USceneComponent>(TEXT("Flash"));
    Flash->SetupAttachment(Muzzle);
    FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
    FlashLight->SetupAttachment(Muzzle);
    FlashLight->SetLightColor(FLinearColor(1, 0.66f, 0.3f));
    FlashLight->SetIntensity(9000);
    FlashLight->SetAttenuationRadius(700);
    FlashLight->SetCastShadows(false);
    FlashLight->SetVisibility(false);
    Torch = CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch"));
    Torch->SetupAttachment(GetCapsuleComponent()); // на груди: у камеры он светил бы герою в спину
    Torch->SetRelativeLocation(FVector(24, 12, 40));
    Torch->SetIntensityUnits(ELightUnits::Candelas);
    Torch->SetIntensity(22);
    Torch->SetLightColor(FLinearColor(1, .93f, .8f));
    Torch->SetAttenuationRadius(1800);
    Torch->SetOuterConeAngle(27);
    Torch->SetInnerConeAngle(9);
    Torch->SetCastShadows(false);
    Torch->SetVisibility(false);

    // Итоговые цифры движения. После правки пересними замеры: Tools\MeasureJump.bat
    UCharacterMovementComponent* M = GetCharacterMovement();
    M->GetNavAgentPropertiesRef().bCanCrouch = true;
    M->SetCrouchedHalfHeight(55);
    M->GravityScale = 1.25f;
    M->JumpZVelocity = 520;
    M->AirControl = 0.35f;
    M->MaxAcceleration = 2800;
    M->BrakingDecelerationWalking = 2400;
    M->MaxStepHeight = 45;
}

void AObolonCharacter::BeginPlay()
{
    // Вспышка: звезда из трёх лучей и ядра. Свой цвет у M_Fx задан по умолчанию.
    UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/M_Fx.M_Fx"));
    for (const FVector& Size : {FVector(20, 3, 3), FVector(4, 15, 2.5f), FVector(4, 2.5f, 15), FVector(8, 7, 7)})
    {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(Flash);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Size.X == 8 ? TEXT("/Engine/BasicShapes/Sphere.Sphere") : TEXT("/Engine/BasicShapes/Cube.Cube")));
        C->SetMaterial(0, Glow);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);
        C->SetRelativeScale3D(Size / 100);
        C->RegisterComponent();
    }
    // Крошечная невидимая глазу вспышка заранее собирает шейдер, иначе первый выстрел был бы серым.
    Flash->SetRelativeScale3D(FVector(0.01f));
    FlashLeft = 0.5f;
    Arsenal->MuzzlePoint = Muzzle;
    Arsenal->OnEquipped.AddUObject(this, &AObolonCharacter::ShowWeapon);
    Arsenal->OnShot.AddUObject(this, &AObolonCharacter::ShowShot);
    Super::BeginPlay(); // здесь арсенал достаёт первое оружие
    EyeZ = BaseEyeHeight;
    LookFOV = BaseFOV;
    // Тот же человек, что в седле: класс фигуры, модель и расчёт костей общие, экземпляр свой.
    Figure = NewObject<UObolonRiderFigure>(this);
    Figure->SetupAttachment(GetCapsuleComponent());
    Figure->RegisterComponent();
    Figure->Build(GetDefault<UObolonMountSeat>()->RiderMesh);
    Figure->bHideByBody = true;
    Figure->HideNear = 42;
    Figure->OnPosed = [this](const UObolonRiderFigure&) { HoldGun(); };
    Interaction->AddTickPrerequisiteComponent(CameraArm); // цель ищется по камере этого кадра
    ShowBody();
    GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed;
    Stats->OnDied.AddDynamic(this, &AObolonCharacter::Die);
}

// ---------------------------------------------------------------- Управление

void AObolonCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    UEnhancedInputComponent* E = CastChecked<UEnhancedInputComponent>(Input);
    // Имена уникальные: когда персонажа снова берёт контроллер, ввод создаётся заново, а старый ещё может быть занят.
    Keys = NewObject<UInputMappingContext>(this, MakeUniqueObjectName(this, UInputMappingContext::StaticClass(), TEXT("IMC_Obolon")));

    auto Action = [this](const TCHAR* Name, EInputActionValueType Type, std::initializer_list<FKey> List)
    {
        UInputAction* A = NewObject<UInputAction>(this, MakeUniqueObjectName(this, UInputAction::StaticClass(), Name));
        A->ValueType = Type;
        for (const FKey& K : List) Keys->MapKey(A, K);
        return A;
    };
    auto Button = [&](const TCHAR* Name, std::initializer_list<FKey> List) { return Action(Name, EInputActionValueType::Boolean, List); };

    UInputAction* MoveA = Action(TEXT("IA_Move"), EInputActionValueType::Axis2D, {});
    auto Direction = [&](FKey Key, bool bForward, bool bNegate)
    {
        FEnhancedActionKeyMapping& Map = Keys->MapKey(MoveA, Key);
        if (bNegate) Map.Modifiers.Add(NewObject<UInputModifierNegate>(Keys));
        if (bForward) Map.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Keys)); // X -> Y
    };
    Direction(EKeys::W, true, false);
    Direction(EKeys::S, true, true);
    Direction(EKeys::D, false, false);
    Direction(EKeys::A, false, true);
    E->BindAction(MoveA, ETriggerEvent::Triggered, this, &AObolonCharacter::Move);
    E->BindAction(MoveA, ETriggerEvent::Completed, this, &AObolonCharacter::StopMove);

    UInputAction* LookA = Action(TEXT("IA_Look"), EInputActionValueType::Axis2D, {EKeys::Mouse2D});
    E->BindAction(LookA, ETriggerEvent::Triggered, this, &AObolonCharacter::LookAround);

    UInputAction* JumpA = Button(TEXT("IA_Jump"), {EKeys::SpaceBar});
    E->BindAction(JumpA, ETriggerEvent::Started, this, &ACharacter::Jump);
    E->BindAction(JumpA, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

    auto Hold = [&](UInputAction* A, void (AObolonCharacter::*On)(), void (AObolonCharacter::*Off)())
    {
        E->BindAction(A, ETriggerEvent::Started, this, On);
        E->BindAction(A, ETriggerEvent::Completed, this, Off);
    };
    Hold(Button(TEXT("IA_Sprint"), {EKeys::LeftShift}), &AObolonCharacter::SprintOn, &AObolonCharacter::SprintOff);
    Hold(Button(TEXT("IA_Crouch"), {EKeys::C, EKeys::LeftControl}), &AObolonCharacter::CrouchOn, &AObolonCharacter::CrouchOff);
    Hold(Button(TEXT("IA_Fire"), {EKeys::LeftMouseButton}), &AObolonCharacter::FireOn, &AObolonCharacter::FireOff);
    Hold(Button(TEXT("IA_Aim"), {EKeys::RightMouseButton}), &AObolonCharacter::AimOn, &AObolonCharacter::AimOff);
    E->BindAction(Button(TEXT("IA_Reload"), {EKeys::R}), ETriggerEvent::Started, this, &AObolonCharacter::Reload);
    E->BindAction(Button(TEXT("IA_NextWeapon"), {EKeys::MouseScrollDown, EKeys::Q}), ETriggerEvent::Started, this, &AObolonCharacter::Cycle, 1);
    E->BindAction(Button(TEXT("IA_PreviousWeapon"), {EKeys::MouseScrollUp}), ETriggerEvent::Started, this, &AObolonCharacter::Cycle, -1);
    const FKey Digits[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
    for (int32 I = 0; I < 5; ++I) E->BindAction(Button(TEXT("IA_Weapon"), {Digits[I]}), ETriggerEvent::Started, this, &AObolonCharacter::Pick, I);
    // Клавиши взаимодействия заданы в настройках: их же читает подсказка.
    auto Keyed = [&](const TCHAR* Name, const TArray<FKey>& List) { UInputAction* A = Button(Name, {}); for (const FKey& K : List) Keys->MapKey(A, K); return A; };
    const auto& Hands = UObolonInteractionSettings::Get();
    UInputAction* UseA = Keyed(TEXT("IA_Interact"), Hands.InteractKeys);
    Hold(UseA, &AObolonCharacter::UseOn, &AObolonCharacter::UseOff);
    E->BindAction(UseA, ETriggerEvent::Canceled, this, &AObolonCharacter::UseOff);
    E->BindAction(Keyed(TEXT("IA_CancelInteraction"), Hands.CancelKeys), ETriggerEvent::Started, this, &AObolonCharacter::UseCancel);
    E->BindAction(Keyed(TEXT("IA_AlternateInteraction"), Hands.AlternateKeys), ETriggerEvent::Started, this, &AObolonCharacter::UseOther);
    E->BindAction(Button(TEXT("IA_Torch"), {EKeys::F}), ETriggerEvent::Started, this, &AObolonCharacter::ToggleTorch);
    E->BindAction(Button(TEXT("IA_Fists"), {EKeys::V}), ETriggerEvent::Started, this, &AObolonCharacter::ToggleFists);
    E->BindAction(Button(TEXT("IA_Treat"), {EKeys::Z}), ETriggerEvent::Started, this, &AObolonCharacter::Treat);
    Mount->SetupInput(E);

    if (const APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
        {
            Sub->ClearAllMappings(); // после возрождения старая раскладка не нужна
            Sub->AddMappingContext(Keys, 0);
        }
    }
}

void AObolonCharacter::Move(const FInputActionValue& Value)
{
    if (!Mount->IsOnFoot()) return; // раскладка снимается со следующего кадра
    MoveInput = Value.Get<FVector2D>(); // диагональ ограничивает сам CharacterMovement
    if (MoveInput.SizeSquared() < FMath::Square(MoveDeadZone)) MoveInput = FVector2D::ZeroVector;
    // Куда смотрит камера, туда и вперёд, с первого же кадра. Смещение осмотра уже внутри GetViewRotation(), наклон не нужен.
    const FQuat View = FRotator(0, GetViewRotation().Yaw, 0).Quaternion();
    AddMovementInput(View.GetForwardVector(), MoveInput.Y);
    AddMovementInput(View.GetRightVector(), MoveInput.X);
}

void AObolonCharacter::LookAround(const FInputActionValue& Value)
{
    const FVector2D V = Value.Get<FVector2D>() * LookSensitivity * FMath::Min(1.f, Camera->FieldOfView / BaseFOV);
    AddControllerPitchInput(-V.Y);
    APlayerController* PC = Cast<APlayerController>(GetController());
    // С прицелом тело поворачивается вместе со взглядом. Иначе мышь ведёт камеру, а тело на ходу догоняет её само (UpdateLook).
    if (!PC || !Mount->IsOnFoot() || GunUp()) { AddControllerYawInput(V.X); return; }
    // Чувствительность и запрет взгляда считает движок, но поворот достаётся камере, а не телу.
    const double Was = PC->RotationInput.Yaw;
    AddControllerYawInput(V.X);
    Look.Orbit(float(PC->RotationInput.Yaw - Was));
    PC->RotationInput.Yaw = Was;
}

void AObolonCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearAllTimersForObject(this);
    Super::EndPlay(Reason);
}

void AObolonCharacter::ToggleFists() { Arsenal->SetBare(!Arsenal->IsBare()); }

void AObolonCharacter::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);
    ResetView();
}

// Клавиши, отпущенные уже в машине или верхом, сюда не придут, поэтому сбрасываем всё удержание.
void AObolonCharacter::UnPossessed()
{
    Mount->Abort();
    if (const APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer())) Sub->RemoveMappingContext(Keys);
    }
    ReleaseKeys();
    UnCrouch();
    Super::UnPossessed();
}

void AObolonCharacter::ReleaseKeys()
{
    Interaction->StopInteraction();
    MoveInput = FVector2D::ZeroVector;
    bWantsSprint = bSprinting = false;
    bFirePending = false;
    FireOff();
    AimOff();
    StopJumping();
}

void AObolonCharacter::SetFootControls(bool bOn)
{
    ReleaseKeys();
    UnCrouch();
    const APlayerController* PC = Cast<APlayerController>(GetController());
    auto* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
    if (!Sub || !Keys) return;
    if (bOn) Sub->AddMappingContext(Keys, 0);
    else Sub->RemoveMappingContext(Keys);
}

AActor* AObolonCharacter::FindUsable() const
{
    return Interaction->FindInteractionTarget();
}

void AObolonCharacter::Use() { UseOn(); UseOff(); }
void AObolonCharacter::UseOn() { Interaction->StartInteraction(); }
void AObolonCharacter::UseOff() { Interaction->StopInteraction(); }
void AObolonCharacter::UseCancel() { Interaction->CancelInteraction(EObolonInteractionCancel::OtherAction); }
void AObolonCharacter::UseOther() { Interaction->StartAlternate(); }

void AObolonCharacter::ToggleTorch()
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (P && !P->Inventory->Has(TEXT("Flashlight"))) { P->Say(FText::FromString(TEXT("Фонарика нет"))); return; }
    Torch->SetVisibility(!Torch->IsVisible());
    ObolonState::Play(this, TEXT("Switch"), .3f);
}
bool AObolonCharacter::HasTorchOn() const { return Torch->IsVisible(); }

// Шаг: материал под ногами задан у предметов помещений (ObolonInt::Surface). Земля города — бетон и асфальт.
void AObolonCharacter::PlayStep(float Volume)
{
    ++Steps;
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonStep"), false, this);
    Q.bReturnPhysicalMaterial = true;
    const FVector L = GetActorLocation();
    const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    GetWorld()->LineTraceSingleByChannel(Hit, L, L - FVector(0, 0, Half + 30), ECC_Pawn, Q);
    static const TCHAR* Names[] = {TEXT("Concrete"), TEXT("Concrete"), TEXT("Wood"), TEXT("Metal"), TEXT("Tile"), TEXT("Glass"), TEXT("Linoleum"), TEXT("Carpet"), TEXT("Debris")};
    const UPhysicalMaterial* PM = Hit.PhysMaterial.Get();
    const int32 Code = PM ? FMath::Clamp(int32(PM->SurfaceType), 0, int32(UE_ARRAY_COUNT(Names)) - 1) : 0;
    StepSurface = Names[Code];
    if (GetNetMode() == NM_DedicatedServer) return;
    if (USoundBase* S = ObolonState::Sound(FString::Printf(TEXT("Step%s%d"), Names[Code], Steps % 3 + 1)))
        if (AObolonFx* Fx = AObolonFx::Get(this)) Fx->Play(S, L - FVector(0, 0, Half), Volume);
}

// ---------------------------------------------------------------- Кадр

void AObolonCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    if (bDying) return;
    UpdateLook(Dt);
    UpdateSprint(Dt);
    UpdateCamera(Dt);
    UpdateGun(Dt);
}

// Прицел и огонь важнее движения, движение важнее осмотра. Доворот переносит угол из Offset в курс тела, поэтому взгляд в мире стоит на месте.
void AObolonCharacter::UpdateLook(float Dt)
{
    AController* C = GetController();
    bTurning = false;
    if (!C || !Mount->IsOnFoot()) return; // верхом камерой управляет UObolonMountComponent
    FRotator R = C->GetControlRotation();
    const double Pitch = FRotator::NormalizeAxis(R.Pitch), Fits = FMath::Clamp(Pitch, double(CameraArm->MinPitch), double(CameraArm->MaxPitch));
    const bool bAims = GunUp(), bWalks = !MoveInput.IsZero() && !C->IsMoveInputIgnored();
    const float Turn = bAims ? Look.Align(Dt, AimTurnRate, AimTurnSpeed) : bWalks ? Look.Follow(Dt, MoveTurnRate, MoveTurnSpeed) : Look.Settle(Dt);
    bTurning = bAims || bWalks;
    if (Turn != 0 || Pitch != Fits)
    {
        R.Pitch = Fits;
        R.Yaw += Turn;
        C->SetControlRotation(R);
        FaceRotation(R, Dt); // тело — в этом же кадре, вместе с камерой
    }
    if (!bFirePending || FMath::Abs(Look.Offset) > FireAngle) return;
    // Довернулся. Короткий щелчок не теряется: спуск нажат и сразу отпущен.
    bFirePending = false;
    Arsenal->SetTrigger(true);
    if (!bFireHeld) Arsenal->SetTrigger(false);
}

void AObolonCharacter::UpdateSprint(float Dt)
{
    UCharacterMovementComponent* M = GetCharacterMovement();
    const bool bGround = M->IsMovingOnGround();
    const bool bCan = bWantsSprint && MoveInput.Y > 0.1f && !bIsCrouched && !Arsenal->WantsAim() && !WantsFire();
    // В воздухе бег можно сохранить или отпустить, но не начать.
    if (!bCan) bSprinting = false;
    else if (!bSprinting && bGround) bSprinting = Stats->GetStamina() >= SprintMinStamina;

    if (bSprinting && bGround && !Stats->SpendStamina(SprintCost * Dt))
    {
        bSprinting = false;
        bWantsSprint = false; // выдохся: нужно отпустить и снова нажать Shift
    }
    M->MaxWalkSpeed = (bSprinting ? SprintSpeed : Arsenal->IsAiming() ? Arsenal->GetStats().AimSpeed : WalkSpeed) * Equipment->GetSpeed();
    M->MaxWalkSpeedCrouched = CrouchSpeed * Equipment->GetSpeed();
}

void AObolonCharacter::UpdateCamera(float Dt)
{
    const float Aim = FMath::SmoothStep(0.f, 1.f, Arsenal->GetAimAlpha());
    LookFOV = FMath::FInterpTo(LookFOV, bSprinting ? SprintFOV : BaseFOV, Dt, 8);
    Camera->SetFieldOfView(Arsenal->GetWeapon() ? FMath::Lerp(LookFOV, Arsenal->GetStats().AimFOV, Aim) : LookFOV);

    // Приземление: пружина, которую толкает скорость падения. Малые шаги не дают ей взорваться на низком FPS.
    for (float Left = FMath::Min(Dt, 0.1f); Left > 0; Left -= 0.01f)
    {
        const float H = FMath::Min(Left, 0.01f);
        LandSpeed += (-220 * LandZ - 22 * LandSpeed) * H;
        LandZ += LandSpeed * H;
    }

    EyeZ = FMath::FInterpTo(EyeZ, bIsCrouched ? CrouchedEyeHeight : BaseEyeHeight, Dt, 12);
    CameraShift = FVector(0, 0, LandZ); // добавляет UObolonWalkArm
}

void AObolonCharacter::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    if (GetVelocity().Z < -200) PlayStep(.7f);
    LandSpeed -= FMath::Min(-GetVelocity().Z, 1200.f) * LandKick;
    Walk.Land(float(-GetVelocity().Z));
}

// На земле капсула при приседе сдвигается целиком. Возвращаем глаза на место и плавно ведём их в UpdateCamera.
void AObolonCharacter::OnStartCrouch(float Adjust, float ScaledAdjust)
{
    Super::OnStartCrouch(Adjust, ScaledAdjust);
    if (GetCharacterMovement()->bCrouchMaintainsBaseLocation) EyeZ += ScaledAdjust;
}

void AObolonCharacter::OnEndCrouch(float Adjust, float ScaledAdjust)
{
    Super::OnEndCrouch(Adjust, ScaledAdjust);
    if (GetCharacterMovement()->bCrouchMaintainsBaseLocation) EyeZ -= ScaledAdjust;
}

// ---------------------------------------------------------------- Взгляд

FVector AObolonCharacter::GetPawnViewLocation() const { return GetActorLocation() + FVector(0, 0, EyeZ); }

FRotator AObolonCharacter::GetViewRotation() const
{
    FRotator R = Super::GetViewRotation();
    R.Yaw += Look.Offset;
    return R;
}

void AObolonCharacter::GetLookRay(FVector& From, FVector& Dir) const
{
    const FRotator R = GetViewRotation();
    From = CameraArm->GetPivot(R);
    Dir = R.Vector();
}

FVector AObolonCharacter::GetAimPoint() const
{
    FVector From, Dir;
    GetLookRay(From, Dir);
    const FVector Far = From + Dir * 20000;
    FHitResult Hit;
    return GetWorld()->LineTraceSingleByChannel(Hit, From, Far, ECC_Visibility, FCollisionQueryParams(TEXT("ObolonAim"), true, this)) ? Hit.ImpactPoint : Far;
}

FVector AObolonCharacter::GetHoldPoint() const
{
    FVector From, Dir;
    GetLookRay(From, Dir);
    return From + Dir / FMath::Clamp(double(AimNear + AimSlip), 1. / 20000, 1. / 250);
}

void AObolonCharacter::LookAt(const FVector& Point)
{
    AController* C = GetController();
    if (!C) return;
    // Плечо поворачивается вместе со взглядом, поэтому угол уточняется за несколько шагов.
    FRotator R = C->GetControlRotation();
    for (int32 I = 0; I < 8; ++I) R = (Point - CameraArm->GetPivot(R)).Rotation();
    Look.Reset();
    C->SetControlRotation(R);
    FaceRotation(R);
}

void AObolonCharacter::ResetView(bool bKeepCamera)
{
    Walk.Reset();
    bFirePending = bTurning = false;
    if (bKeepCamera) return;
    Look.Reset();
    CameraArm->Snap();
}

void AObolonCharacter::ViewFrom(float Yaw)
{
    Look.Reset();
    Look.Orbit(FMath::FindDeltaAngleDegrees(float(GetControlRotation().Yaw), Yaw));
}

void AObolonCharacter::ViewBack(float Dt) { Look.Return(Dt, CameraArm->ReturnTime); }

bool AObolonCharacter::WantsFire() const { return bFirePending || Arsenal->IsTriggerDown(); }
// После выстрела герой ещё мгновение смотрит туда, куда стрелял.
bool AObolonCharacter::GunUp() const { return Arsenal->GetWeapon() && (Arsenal->WantsAim() || WantsFire() || Arsenal->IsRaising() || Arsenal->GetTimeSinceShot() < .35f); }
bool AObolonCharacter::IsFreeLook() const { return Mount->IsOnFoot() && MoveInput.IsZero() && !GunUp(); }

// ---------------------------------------------------------------- Тело

FVector AObolonCharacter::GetFeet() const { return GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

void AObolonCharacter::ShowBody(const UObolonRiderFigure* From)
{
    if (!Figure) return;
    Walk.Reset();
    Figure->Show(this, [this](FObolonRiderPose& P) { return PoseBody(P); }, From);
}

void AObolonCharacter::HideBody()
{
    if (Figure) Figure->Hide();
    ShowGun(false);
}

// Фигура спрашивает позу в конце кадра: капсула, взгляд и оружие уже на своих местах.
bool AObolonCharacter::PoseBody(FObolonRiderPose& P)
{
    if (IsHidden()) { ShowGun(false); return false; }
    const FVector Feet = GetFeet();
    if (!bSamePose)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        const UCharacterMovementComponent* M = GetCharacterMovement();
        FObolonWalk::FFrame F;
        F.Feet = Feet;
        F.Velocity = GetVelocity();
        F.Yaw = GetActorRotation().Yaw;
        F.Turn = bTurning ? Look.GetLeft() : 0;
        F.Aim = FMath::SmoothStep(0.f, 1.f, GunReady);
        F.Pitch = float(FRotator::NormalizeAxis(GetViewRotation().Pitch)) * (1 - FMath::Min(1.f, FMath::Abs(Look.Offset) / 70)); // осмотр со стороны головой не водит
        F.Dt = float(Now - WalkedAt);
        F.bGround = !M->IsFalling();
        F.bCrouch = bIsCrouched;
        F.Low = Mount->GetRecover();
        WalkedAt = Now;
        PoseDt = F.Dt;
        FCollisionQueryParams Q(TEXT("ObolonFeet"), false, this);
        if (bIsCrouched)
        {
            // Капсула приседа ниже головы: под низким потолком пригибается сильнее, чем на открытом месте.
            FHitResult Top;
            const FVector From = Feet + FRotator(0, F.Yaw, 0).RotateVector(FVector(22, 0, 72));
            if (GetWorld()->SweepSingleByChannel(Top, From, From + FVector(0, 0, 80), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(14), Q) && !Top.bStartPenetrating) F.Ceiling = float(Top.Location.Z - Feet.Z) + 14;
        }
        WalkPose = Walk.Step(F, [&](const FVector& At, double& Z, FVector& Normal)
        {
            FHitResult Hit;
            if (!GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 48), At - FVector(0, 0, 55), ECC_Pawn, Q) || Hit.bStartPenetrating || Hit.ImpactNormal.Z < .5) return false;
            Z = Hit.ImpactPoint.Z;
            Normal = Hit.ImpactNormal;
            return true;
        });
        // Звук — ровно в касание стопы. В воздухе и верхом стопы земли не касаются.
        if (Walk.TakeSteps() > 0 && M->IsMovingOnGround()) PlayStep(bIsCrouched ? .18f : bSprinting ? .6f : .38f);
        WalkFeet = Feet;
    }
    P = WalkPose;
    if (bSamePose) for (FVector* Point : {&P.Hips, &P.HandLeft, &P.HandRight, &P.FootLeft, &P.FootRight}) *Point += Feet - WalkFeet;
    if (Shown)
    {
        const FTransform Held = ObolonRider::Carry(P, GetCarry(), &InHand);
        GunAt = FTransform(Held.Rotator(), Held.GetLocation()).GetRelativeTransform(FTransform(P.HandTurnRight, P.HandRight));
        if (GunBack > 0)
        {
            if (!bSamePose) GunBack = FMath::Max(0.f, GunBack - PoseDt);
            const float From = FMath::SmoothStep(0.f, 1.f, GunBack / GunBackTime);
            GunAt = FTransform(FQuat::Slerp(GunAt.GetRotation(), GunFrom.GetRotation(), From), FMath::Lerp(GunAt.GetLocation(), GunFrom.GetLocation(), double(From)));
        }
        // Чем заняты руки: сменилось — новое движение начинается оттуда, где они сейчас.
        const uint32 Doing = HashCombine(GetTypeHash(Shown.Get()) + Arsenal->GetTakeCount(), HashCombine(GetTypeHash(int32(Arsenal->IsReloading()) + 2 * Trick), GetTypeHash(Arsenal->GetSwing() >= 0 ? Arsenal->GetSwingCount() : 0)));
        Settle.Apply(P, GetActorRotation().Yaw, Doing, bSamePose ? 0 : PoseDt, .28f, Arsenal->GetEquipLeft() > 0);
    }

    if (Torch->IsVisible())
    {
        // Осмотр фонарь не двигает: он светит вперёд от груди. С прицелом — в точку под прицелом.
        const FVector From = GetChest();
        const float Aside = FMath::Min(1.f, FMath::Abs(Look.Offset) / 60);
        const FRotator Ahead(FRotator::NormalizeAxis(GetViewRotation().Pitch) * (1 - Aside) - 4 * Aside, GetActorRotation().Yaw, 0);
        const FVector To = GunReady > .01f ? GetHoldPoint() - From : FVector::ZeroVector;
        const FQuat At = To.SizeSquared() > 60 * 60 ? FQuat::Slerp(Ahead.Quaternion(), To.Rotation().Quaternion(), GunReady) : Ahead.Quaternion();
        Torch->SetWorldLocationAndRotation(From + FRotator(0, GetActorRotation().Yaw, 0).RotateVector(FVector(24, 12, -5)), At);
    }
    return true;
}

// ---------------------------------------------------------------- Оружие

// Стреляет, заряжает и считает разброс UObolonArsenal. Здесь только кнопки и то, как оружие выглядит в руках.
void AObolonCharacter::FireOn()
{
    bFireHeld = true;
    // Камера смотрит герою в лицо или в бок: сначала разворот, потом выстрел (UpdateLook).
    if (Arsenal->GetWeapon() && FMath::Abs(Look.Offset) > FireAngle) { bFirePending = true; return; }
    Arsenal->SetTrigger(true);
}
void AObolonCharacter::FireOff() { bFireHeld = false; Arsenal->SetTrigger(false); }
void AObolonCharacter::AimOn() { Arsenal->SetAim(true); }
void AObolonCharacter::AimOff() { Arsenal->SetAim(false); }
void AObolonCharacter::Reload() { Arsenal->Reload(); }
void AObolonCharacter::Pick(int32 Index) { Arsenal->Equip(Index); }
void AObolonCharacter::Cycle(int32 Step) { Arsenal->Cycle(Step); }

FVector AObolonCharacter::GetChest() const { return GetPawnViewLocation() - FVector(0, 0, 27); }
FTransform AObolonCharacter::GetGrip() const { return Gun->GetComponentTransform(); }
FVector AObolonCharacter::GetMuzzle() const { return Muzzle->GetComponentLocation(); }

ObolonRider::FCarry AObolonCharacter::GetCarry() const
{
    using namespace ObolonRider;
    FCarry C;
    const UObolonWeapon* W = Shown;
    C.Yaw = GetActorRotation().Yaw;
    C.Aim = FRotator(0, C.Yaw, 0);
    if (!W) return C;
    C.Grasp = EGrasp(W->Hold);
    C.Load = ELoad(W->ReloadKind);
    C.bOne = W->bOneHanded;
    if (GunReady > .01f)
    {
        // Ствол смотрит в точку под прицелом, но не вплотную и не дальше, чем пускают плечи: на развороте он идёт за телом.
        const FVector To = GetHoldPoint();
        // От настоящего плеча: в приседе оно выше, чем GetChest, и ствол смотрел бы мимо прицела. Пистолет держат посередине и выше.
        const FVector Base = C.Grasp == EGrasp::Long ? FVector(0, 14, 45) : C.bOne ? FVector(0, 9, 55 + W->Muzzle.Z) : C.Grasp == EGrasp::Pistol ? FVector(0, 4, 55 + W->Muzzle.Z) : FVector(0, 4, 50);
        C.Aim = (To - WalkPose.Hips - FRotator(0, C.Yaw, 0).RotateVector(Base)).Rotation();
        C.Aim.Yaw = C.Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(C.Yaw, float(C.Aim.Yaw)), -50.f, 50.f);
    }
    C.Ready = FMath::SmoothStep(0.f, 1.f, GunReady);
    C.Low = GunLow;
    C.Move = GunMove;
    // Смена: до середины прежнее оружие уходит к кобуре, потом оттуда выходит новое.
    const float Left = Arsenal->GetEquipLeft();
    C.Stow = Left <= 0 ? 0 : bSwap ? FMath::SmoothStep(0.f, 1.f, (1 - Left) / .4f) : FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, Left / .6f));
    C.Kick = GunKick;
    C.Lift = GunLift;
    C.Trick = Trick;
    C.Time = TrickTime;
    C.Fore = W->ForePoint.IsZero() ? FVector(W->Muzzle.X * .5, 0, 1) : W->ForePoint;
    C.bFore = C.Grasp == EGrasp::Pistol && !W->ForePoint.IsZero();
    C.bPlace = W->Attack == EObolonAttack::Place;
    C.LoadAt = W->LoadPoint;
    // Затвор: у пистолета — задний верх кожуха, у длинного — над коробкой.
    C.Rack = C.Grasp == EGrasp::Pistol ? FVector(W->SightPoint.X - .5, 0, W->SightPoint.Z - 3) : W->LoadPoint.X < 0 ? FVector(15, -2, W->SightPoint.Z - 2.5) : FVector(W->LoadPoint.X - 4, .5, W->SightPoint.Z - 2.5); // у буллпапа ручка впереди
    C.Sway = Walk.GetSway();
    if (bSwap) return C; // действие уже относится к следующему оружию
    if (Arsenal->IsReloading()) C.Loading = Arsenal->GetReloadProgress();
    C.Swing = Arsenal->GetSwing();
    C.Blow = Arsenal->GetSwingCount() - 1;
    if (const float Cycle = Arsenal->GetCycle(); Cycle >= 0 && C.Grasp == EGrasp::Long)
    {
        if (C.Load == ELoad::Clip) C.Bolt = Cycle;
        else if (C.Load == ELoad::Shells) C.Pump = FMath::Sin(UE_PI * FMath::Clamp((Cycle - .3f) / .5f, 0.f, 1.f));
    }
    return C;
}

void AObolonCharacter::RaiseGun()
{
    if (!Figure || GunReady > .6f) return;
    GunReady = .7f;
    GunLow = 0;
    TGuardValue<bool> Guard(bSamePose, true); // ноги свой шаг в этом кадре ещё сделают
    Figure->Refresh();
}

void AObolonCharacter::EaseGun(float Ready)
{
    if (!Figure || Ready >= GunReady) return;
    GunReady = Ready;
    TGuardValue<bool> Guard(bSamePose, true);
    Figure->Refresh();
}

// Рука уже стоит, оружие ложится в неё в том же кадре. Обратной связи нет: место кисти дал Carry, а не модель оружия.
void AObolonCharacter::HoldGun()
{
    // Брошенной гранаты в руке нет, пока не достал следующую.
    const bool bGone = Shown && Shown->Attack != EObolonAttack::Shot && Shown->UsesAmmo() && !bSwap && Arsenal->GetAmmo() <= 0 && Arsenal->GetReloadProgress() < .5f;
    ShowGun(Figure->IsShown() && !bDying && Shown && !bGone);
    ShowClip();
    if (bDying) return;
    const FTransform At = GunAt * FTransform(Figure->GetHeldTurn(1), Figure->GetPalm(1).GetLocation());
    Gun->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation());
}

void AObolonCharacter::ShowGun(bool bOn)
{
    if (bGunShown == bOn) return;
    bGunShown = bOn;
    Gun->SetVisibility(bOn, true);
    Flash->SetVisibility(bOn && FlashLeft > 0, true);
    FlashLight->SetVisibility(bOn && FlashLeft > 0);
}

void AObolonCharacter::ShowWeapon()
{
    // Прежнее оружие сначала возвращается к кобуре: сменит его UpdateGun.
    bSwap = Shown && Shown != Arsenal->GetWeapon() && Figure && Figure->IsShown() && Arsenal->GetEquipLeft() > .6f;
    if (!bSwap) SwapGun();
}

// Маленькая деталь в левой ладони на время перезарядки: у моделей магазин от корпуса не отделяется.
void AObolonCharacter::ShowClip()
{
    const bool bOn = InHand.bItem && bGunShown && Shown && Figure->IsShown() && !bDying;
    if (!bOn) { if (Clip && Clip->IsVisible()) Clip->SetVisibility(false); return; }
    if (!Clip)
    {
        Clip = NewObject<UStaticMeshComponent>(this);
        Clip->SetupAttachment(GetCapsuleComponent());
        Clip->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Clip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Clip->SetCanEverAffectNavigation(false);
        Clip->RegisterComponent();
        if (UMaterialInterface* Tint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/M_Weapon.M_Weapon"))) Clip->CreateDynamicMaterialInstance(0, Tint);
    }
    // Длина — вдоль Y ладони: от неё наружу.
    static const FVector Sizes[] = {{4.6, 15, 2.4}, {2.4, 9.5, 1.4}, {3, 2.6, 2.6}, {1.2, 7.5, 2.6}, {6, 1.9, 1.9}};
    static const double Up[] = {4.5, 3, .5, .5, .5};
    const int32 K = FMath::Min(int32(Shown->ReloadKind), 4);
    if (auto* M = Cast<UMaterialInstanceDynamic>(Clip->GetMaterial(0))) M->SetVectorParameterValue(TEXT("Tint"), K < 2 ? FLinearColor(.03f, .03f, .035f) : K == 4 ? FLinearColor(.4f, .04f, .03f) : FLinearColor(.55f, .36f, .12f));
    const FTransform Palm = Figure->GetPalm(0);
    Clip->SetWorldTransform(FTransform(Palm.GetRotation(), Palm.TransformPositionNoScale(FVector(1, Up[K], 0)), Sizes[K] / 100));
    Clip->SetVisibility(true);
}

void AObolonCharacter::SwapGun()
{
    bSwap = false;
    Shown = Arsenal->GetWeapon();
    const UObolonWeapon* W = Arsenal->GetWeapon();
    if (W) W->Show(Gun, Arsenal->GetSlot());
    else FObolonPart::Build(Gun, {});
    Muzzle->SetRelativeLocation(W ? W->Muzzle + FVector(Arsenal->GetStats().ExtraLength, 0, 0) : FVector::ZeroVector);
    GunPush = 0;
    if (!bGunShown) { bGunShown = true; ShowGun(false); } // новые детали видны сразу, а оружия в кадре нет
}

void AObolonCharacter::ShowShot()
{
    const UObolonWeapon* W = Arsenal->GetWeapon();
    const FObolonGunStats& Now = Arsenal->GetStats();
    GunPush = FMath::Min(GunKick + Now.KickBack, Now.KickBack * (W->Hold == EObolonHold::Pistol ? 1.3f : 1.6f));
    FlashLeft = 0.045f;
    Flash->SetRelativeRotation(FRotator(0, 0, FMath::FRandRange(0.f, 90.f)));
    Flash->SetRelativeScale3D(FVector(Now.FlashSize * FMath::FRandRange(0.8f, 1.2f)));
    Flash->SetVisibility(bGunShown, true);
    FlashLight->SetVisibility(bGunShown && !Now.bSilenced);
    if (!bGunShown) return;
    // Дым и гильза — только у того оружия, у которого они бывают.
    AObolonFx* Fx = AObolonFx::Get(this);
    const FTransform At = Gun->GetComponentTransform();
    if (W->SmokeSize > 0) for (int32 I = 0; I < 2; ++I) Fx->Smoke(Muzzle->GetComponentLocation(), At.GetUnitAxis(EAxis::X) * 70, W->SmokeSize);
    if (W->CasingSize > 0) Fx->Casing(At.TransformPosition(W->CasingPoint), At.GetUnitAxis(EAxis::Y) * FMath::FRandRange(130.f, 190.f) + FVector(0, 0, FMath::FRandRange(120.f, 180.f)) + GetVelocity(), W->CasingSize);
}

void AObolonCharacter::UpdateGun(float Dt)
{
    if (FlashLeft > 0 && (FlashLeft -= Dt) <= 0)
    {
        Flash->SetVisibility(false, true);
        FlashLight->SetVisibility(false);
    }
    // Поднимает к плечу для прицела и огня, на развороте — когда цель уже не за спиной; опускает не сразу.
    if (bSwap && Arsenal->GetEquipLeft() <= .6f) SwapGun();
    FVector From, Dir;
    GetLookRay(From, Dir);
    const float Near = float(1 / FMath::Max(250., (GetAimPoint() - From) | Dir));
    if (GunReady <= 0) AimSlip = AimSlipRate = 0; // оружие опущено: поднимется сразу к верной точке
    else
    {
        // Вдоль стены или земли расстояние меняется плавно, рука идёт за ним без задержки. На краю предмета оно прыгает: лишнее уходит в AimSlip.
        const float Step = Near - AimNear;
        AimSlip -= Step - FMath::Clamp(Step, -.01f * Dt, .01f * Dt); // около 25° в секунду
        FMath::CriticallyDampedSmoothing(AimSlip, AimSlipRate, 0.f, 0.f, Dt, .17f);
    }
    AimNear = Near;
    const bool bLong = Shown && Shown->Hold == EObolonHold::Shoulder;
    const bool bUp = (GunUp() || Arsenal->GetTimeSinceShot() < .7f) && FMath::Abs(Look.Offset) < 60;
    GunReady = FMath::FInterpConstantTo(GunReady, bUp ? 1 : 0, Dt, Arsenal->IsRaising() ? 6 : bUp ? bLong ? Arsenal->GetTimeSinceShot() < .2f ? 11 : 6 : 3.4f : bLong ? 3.5f : 2.9f);
    // Толчок приходит за три сотых секунды, а не за один кадр: одинаково при 30 и 120 кадрах.
    // Пистолет подбрасывает за десятую секунды, а оседает он почти полсекунды.
    const bool bPistol = Shown && Shown->Hold == EObolonHold::Pistol && Shown->ForePoint.IsZero();
    auto Chase = [Dt](float& V, float To, float Rate) { V += (To - V) * (1 - FMath::Exp(-Rate * Dt)); };
    Chase(GunPush, 0, bPistol ? 7.5f : 13);
    Chase(GunJolt, GunPush * 1.6f, 28);
    Chase(GunKick, bPistol ? GunJolt : GunPush * 1.35f, bPistol ? 28 : 38);
    GunLift = bPistol ? FMath::FInterpTo(GunLift, bUp && GunReady < 1 ? 1 : 0, Dt, GunReady < 1 ? 12 : 8) : 0;
    GunMove = FMath::FInterpTo(GunMove, float(FMath::Min(1., GetVelocity().Size2D() / 260)), Dt, 7);
    GunLow = FMath::FInterpTo(GunLow, bSprinting ? 1 : 0, Dt, 9);
    SpillGun();
    UpdateTrick(Dt);
}

void AObolonCharacter::SpillGun()
{
    const float Now = Arsenal->IsReloading() ? Arsenal->GetReloadProgress() : 0, Was = LoadWas;
    LoadWas = Now;
    if (!Shown || bSwap || !bGunShown || !Shown->ForePoint.IsZero() || Shown->Hold != EObolonHold::Pistol) return;
    const bool bMagazine = Shown->ReloadKind == EObolonReload::PistolMagazine;
    const float At = bMagazine ? .165f : .12f;
    if ((!bMagazine && Shown->ReloadKind != EObolonReload::Revolver) || Was >= At || Now < At) return;
    const FTransform G = Gun->GetComponentTransform();
    AObolonFx* Fx = AObolonFx::Get(this);
    const FVector Down = -G.GetUnitAxis(EAxis::Z), Place = G.TransformPosition(Shown->LoadPoint);
    if (bMagazine) { Fx->DropMagazine(Place + Down * 4, Down.Rotation(), Down * 70 + GetVelocity()); return; }
    // Высыпаются только стреляные: сколько в барабане пусто, столько и гильз.
    for (int32 I = Arsenal->GetAmmo(); I < Arsenal->GetStats().MagazineSize; ++I)
        Fx->Casing(Place + FMath::VRand() * 1.6, -G.GetUnitAxis(EAxis::X) * FMath::FRandRange(40.f, 90.f) - G.GetUnitAxis(EAxis::Y) * FMath::FRandRange(20.f, 60.f) + GetVelocity(), 3.4f);
}

bool AObolonCharacter::IsIdle() const
{
    return Shown && !bSwap && Shown->Hold == EObolonHold::Pistol && Shown->ForePoint.IsZero() && GunReady <= 0 && bGunShown && !bDying && !GunUp() && !Arsenal->IsReloading() && Arsenal->GetEquipLeft() <= 0
        && Mount->IsOnFoot() && MoveInput.IsZero() && !bIsCrouched && !GetCharacterMovement()->IsFalling() && GetVelocity().SizeSquared2D() < 30 * 30;
}

void AObolonCharacter::ObolonTrick(int32 Kind)
{
    if (!IsIdle() || Kind < 1 || Kind > 3) return;
    Trick = LastTrick = Kind;
    TrickTime = 0;
}

// Любое дело прерывает движение сразу: руки идут дальше оттуда, где были, оружие возвращается в кулак.
void AObolonCharacter::UpdateTrick(float Dt)
{
    const bool bIdle = IsIdle();
    if (Trick)
    {
        TrickTime += Dt;
        if (bIdle && TrickTime < ObolonRider::TrickSeconds(Trick)) return;
        if (InHand.bFree) { GunFrom = GunAt; GunBack = GunBackTime; }
        Trick = 0;
        TrickWait = 0;
    }
    if (!bIdle) { TrickWait = 0; return; }
    if (TrickWait <= 0) TrickWait = FMath::FRandRange(16.f, 34.f);
    if ((TrickWait -= Dt) <= 0) ObolonTrick((LastTrick + FMath::RandRange(0, 1)) % 3 + 1);
}

// ---------------------------------------------------------------- Смерть

void AObolonCharacter::ObolonHurt(float Amount) { Combat->Drain(Amount); }
void AObolonCharacter::ObolonWound(float Amount, FName Zone, float Bleed)
{
    FObolonStrike S;
    S.Base = Amount;
    S.HeadMultiplier = 2;
    S.Harm = EObolonHarm::Bullet;
    S.Hit.ImpactPoint = GetChest();
    S.Hit.BoneName = Zone == TEXT("arm") ? TEXT("lowerarm_r") : Zone == TEXT("leg") ? TEXT("calf_r") : Zone == TEXT("head") ? TEXT("head") : TEXT("spine_02");
    if (const UObolonWeapon* W = Arsenal->GetWeapon()) S.Bleed = W->Bleed;
    S.Bleed.Chance = Bleed;
    UObolonCombatComponent::Strike(this, S, nullptr, nullptr);
}
void AObolonCharacter::FellOutOfWorld(const UDamageType&) { Stats->Damage(Stats->MaxHealth); }

void AObolonCharacter::Die()
{
    if (bDying) return;
    bDying = true;
    Mount->Abort();
    bSprinting = false;
    ReleaseKeys();
    Arsenal->Halt();
    Status->Stop();
    ShowGun(false);
    // Падает той же физикой тела, что и с лошади. Камера остаётся на месте.
    if (Figure) Figure->StartFall(GetVelocity() * .6 - GetActorForwardVector() * 90, GetActorRightVector() * -1.2, GetActorLocation(), this);
    GetCharacterMovement()->DisableMovement();
    if (APlayerController* PC = Cast<APlayerController>(GetController())) DisableInput(PC);
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonCharacter::Respawn, 2);
}

void AObolonCharacter::Respawn()
{
    AController* C = GetController();
    AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
    // Вещи в сумке живут у игрока. То, что в руках и на теле, переезжает к новому телу здесь — и больше нигде не хранится.
    AObolonPlayer* P = Cast<AObolonPlayer>(C);
    const bool bKeep = P && P->GetCheckpoint();
    const TArray<FObolonSlot> Guns = Arsenal->GetSlots();
    const int32 Held = Arsenal->GetCurrent();
    const bool bBare = Arsenal->IsBare();
    const TMap<EObolonWear, FObolonArmor> Worn = Equipment->GetWorn();
    Destroy();
    if (!C || !Mode) return;
    Mode->RestartPlayer(C);
    AObolonCharacter* Next = Cast<AObolonCharacter>(C->GetPawn());
    if (!Next || Next == this) return;
    for (const auto& W : Worn) Next->Equipment->Wear(W.Value);
    if (bKeep) Next->Arsenal->SetSlots(Guns, Held, bBare); // без места отдыха — штатный стартовый набор
}

// ---------------------------------------------------------------- Интерфейс

AObolonHUD::AObolonHUD() { PrimaryActorTick.bCanEverTick = true; }

void AObolonHUD::BeginPlay()
{
    Super::BeginPlay();
    Map = FObolonMap::Load(GetWorld());
    Prompt = UObolonInteractionWidget::Make(PlayerOwner);
}

void AObolonHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Prompt)
    {
        const AObolonCharacter* Who = Cast<AObolonCharacter>(GetOwningPawn());
        const bool bRides = Who && !Who->Mount->IsOnFoot();
        Prompt->Watch(Who && !bRides ? Who->Interaction : nullptr);
        Prompt->SetRenderOpacity(bShowHUD && !bBigMap ? 1 : 0);
        FObolonInteractionData Note;
        // В машине и верхом, когда можно сойти: как это сделать.
        if (const AObolonPawn* Wheels = Cast<AObolonPawn>(GetOwningPawn()); Wheels && FMath::Abs(Wheels->GetSpeed()) < 2) Wheels->GetExitData(Note);
        if (const IObolonMountable* Ride = bRides && Who->Mount->IsMounted() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr) Ride->GetSeat()->DescribeExit(Note);
        if (!Who || bRides) Prompt->ShowNote(Note);
        Prompt->SetRenderTranslation(bRides ? FVector2D(0, 190) : Who ? FVector2D(250, -50) : FVector2D::ZeroVector); // под прицелом сам герой: пешком подсказка справа от него, верхом ниже
    }
    if (!Map) return;
    const AObolonPlayer* Me = Cast<AObolonPlayer>(PlayerOwner);
    if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::M) && !(Me && Me->IsPanelOpen())) SetBigMap(!bBigMap);
    // На ходу, в машине и верхом, миникарта плавно отдаляется: на 30 м/с видно в 2,5 раза дальше.
    const APawn* Pawn = GetOwningPawn();
    const AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn);
    const AActor* Mover = Pawn;
    if (Who && Who->Mount->IsRiding()) Mover = Who->Mount->GetMount();
    const float Speed = Mover ? Mover->GetVelocity().Size2D() / 100 : 0;
    const float Target = Map->MiniReach * (1 + 1.5f * FMath::Clamp((Speed - 8) / 22, 0.f, 1.f));
    Reach = Reach > 0 ? FMath::FInterpTo(Reach, Target, Dt, 1.5f) : Target;
}

void AObolonHUD::SetBigMap(bool bOpen)
{
    bBigMap = bOpen && Map.IsValid();
    if (const AObolonCharacter* Who = Cast<AObolonCharacter>(GetOwningPawn())) Who->Interaction->SetBlocked(bBigMap);
}
int32 AObolonHUD::GetMapShapes() const { return Map ? Map->Num() : 0; }
FVector AObolonHUD::GetMapShares() const { return Map ? Map->GetShares() : FVector::ZeroVector; }
FString AObolonHUD::GetMapInfo() const { return Map ? Map->Describe() : FString(); }

void AObolonHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;
    const float W = Canvas->SizeX, H = Canvas->SizeY, S = H / 1080;
    UFont* Font = GEngine->GetLargeFont();
    // Город светлый, поэтому у текста тёмный контур.
    auto Print = [&](const FString& Text, FLinearColor Colour, float X, float Y, float Scale)
    {
        const float E = FMath::Max(1.f, 1.5f * S);
        for (const FVector2D& O : {FVector2D(-E, -E), FVector2D(E, -E), FVector2D(-E, E), FVector2D(E, E)}) DrawText(Text, FLinearColor(0, 0, 0, 0.7f * Colour.A), X + O.X, Y + O.Y, Font, Scale * S);
        DrawText(Text, Colour, X, Y, Font, Scale * S);
    };
    // Справа налево: возвращает левый край напечатанного. Y — нижняя линия.
    auto PrintRight = [&](const FString& Text, FLinearColor Colour, float Right, float Bottom, float Scale)
    {
        float TW = 0, TH = 0;
        GetTextSize(Text, TW, TH, Font, Scale * S);
        Print(Text, Colour, Right - TW, Bottom - TH, Scale);
        return Right - TW;
    };
    // Под открытой картой строка подсказок не нужна: её место занимает заголовок карты.
    if (const AObolonCity* City = AObolonCity::Get(this); City && !bBigMap) Print(City->GetStatus(), FLinearColor::White, 48 * S, 36 * S, 1.6f);

    // Карта и пешком, и верхом. Верхом вверх миникарты — курс транспорта.
    const APawn* Pawn = GetOwningPawn();
    if (!Pawn) return;
    const AObolonCharacter* P = Cast<AObolonCharacter>(Pawn);
    const AActor* Mount = P ? nullptr : Pawn;
    if (P && P->Mount->IsRiding()) Mount = P->Mount->GetMount();
    // Пешком вверх миникарты — взгляд, а стрелка показывает, куда повёрнут сам герой: при осмотре это разные стороны.
    const float BodyYaw = (Mount ? Mount : static_cast<const AActor*>(Pawn))->GetActorRotation().Yaw, ViewYaw = Mount ? BodyYaw : Pawn->GetViewRotation().Yaw;
    if (Map && !bBigMap) Map->DrawMini(this, Canvas, Pawn->GetActorLocation(), ViewYaw, BodyYaw, S, Reach > 0 ? Reach : Map->MiniReach);
    auto BigMap = [&] { if (Map && bBigMap) Map->DrawBig(this, Canvas, Pawn->GetActorLocation(), BodyYaw, S); };

    if (!P) { BigMap(); return; }

    auto Bar = [&](float Y, float Value, float Max, FLinearColor Colour)
    {
        const float X = 48 * S, Width = 340 * S, Height = 16 * S, Edge = 2 * S;
        DrawRect(FLinearColor(0, 0, 0, 0.55f), X - Edge, Y - Edge, Width + 2 * Edge, Height + 2 * Edge);
        DrawRect(Colour, X, Y, Width * Value / Max, Height);
    };
    const UObolonStats* St = P->Stats;
    const bool bLow = St->GetHealth() < 0.3f * St->MaxHealth;
    Bar(H - 92 * S, St->GetHealth(), St->MaxHealth, bLow ? FLinearColor(0.9f, 0.05f, 0.03f) : FLinearColor(0.65f, 0.09f, 0.07f));
    // Последняя потеря, что взяла на себя броня, кровь и защита корпуса и головы.
    {
        const FObolonWound& Last = P->Combat->GetLast();
        const float Age = GetWorld()->GetTimeSeconds() - P->Combat->GetLastTime();
        float X = 402 * S;
        auto Put = [&](const FString& Text, FLinearColor Colour)
        {
            float TW = 0, TH = 0;
            GetTextSize(Text, TW, TH, Font, 1.5f * S);
            Print(Text, Colour, X, H - 98 * S, 1.5f);
            X += TW + 16 * S;
        };
        Put(FString::FromInt(FMath::CeilToInt(St->GetHealth())), FLinearColor::White);
        if (P->Status->IsBleeding())
        {
            // Капля и сколько ещё течёт; мигает в ритме.
            const float Beat = .6f + .4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6);
            const float DX = X + 8 * S, DY = H - 84 * S, R = 7 * S;
            for (int32 I = -7; I <= 7; ++I) { const float T = I / 7.f, Low = FMath::Sqrt(FMath::Max(0.f, 1 - T * T)) * R; DrawLine(DX + T * R, DY - R * 1.9f * (1 - FMath::Abs(T)), DX + T * R, DY + Low, FLinearColor(.95f, .05f, .04f, Beat), 1.6f * S); }
            X += 24 * S;
            Put(FString::Printf(TEXT("кровь %.0f с"), P->Status->GetTimeLeft()), FLinearColor(1, .35f, .28f));
        }
        if (Age < 1.8f && Last.bAlive)
        {
            Put(FString::Printf(TEXT("−%.0f %s"), Last.Lost, *ObolonText::Zone(Last.Zone)), FLinearColor(1, .3f, .2f, FMath::Min(1.f, 1.8f - Age)));
            if (Last.Absorbed > 0) Put(FString::Printf(TEXT("броня −%.0f"), Last.Absorbed), FLinearColor(.55f, .8f, 1, FMath::Min(1.f, 1.8f - Age)));
        }
        const float Vest = P->Equipment->GetProtection(EObolonZone::Torso, EObolonHarm::Bullet), Helmet = P->Equipment->GetProtection(EObolonZone::Head, EObolonHarm::Bullet);
        if (P->Equipment->GetWorn().Num()) Print(FString::Printf(TEXT("Защита от пуль: корпус %.0f %%, голова %.0f %%"), Vest * 100, Helmet * 100), FLinearColor(.7f, .85f, 1), 48 * S, H - 122 * S, 1.3f);
    }
    // Тускнеет, пока запаса не хватает на новый рывок.
    const bool bTired = !P->IsSprinting() && St->GetStamina() < P->SprintMinStamina;
    Bar(H - 62 * S, St->GetStamina(), St->MaxStamina, bTired ? FLinearColor(0.3f, 0.28f, 0.2f) : FLinearColor(0.85f, 0.65f, 0.12f));

    const UObolonArsenal* A = P->Arsenal;
    const UObolonWeapon* Weapon = A->GetWeapon();
    const float CX = W / 2, CY = H / 2, T = FMath::Max(2 * S, 1.f);
    if (Weapon && !St->IsDead() && !P->Mount->IsRiding() && !P->Mount->IsWatchingFall())
    {
        // Патроны: крупно в магазине, мельче в запасе. Ниже список оружия с цифрами.
        const FObolonGunStats& Now = A->GetStats();
        float Right = W - 48 * S;
        if (Weapon->UsesAmmo())
        {
            const bool bLowAmmo = A->GetAmmo() * 4 <= Now.MagazineSize;
            Right = PrintRight(FString::Printf(TEXT(" / %d"), A->GetReserve()), FLinearColor(0.85f, 0.85f, 0.85f), Right, H - 92 * S, 1.9f);
            Right = PrintRight(FString::FromInt(A->GetAmmo()), bLowAmmo ? FLinearColor(1, 0.25f, 0.15f) : FLinearColor::White, Right, H - 82 * S, 3.4f);
        }
        if (Weapon->Icon && Weapon->Icon->GetResource()) DrawTexture(Weapon->Icon, Right - 150 * S, H - 205 * S, 130 * S, 130 * S, 0, 0, 1, 1, FLinearColor::White, BLEND_Translucent);
        if (Weapon->WearPerAttack > 0 && !A->IsBare())
        {
            const float Fit = A->GetSlot()->Condition, Wide = 90 * S;
            DrawRect(FLinearColor(0, 0, 0, .55f), W - 48 * S - Wide, H - 60 * S, Wide, 5 * S);
            DrawRect(FMath::Lerp(FLinearColor(.9f, .1f, .05f), FLinearColor(.6f, .8f, .6f), Fit), W - 48 * S - Wide, H - 60 * S, Wide * Fit, 5 * S);
        }
        Right = W - 48 * S;
        if (A->IsBare()) Right = PrintRight(FString::Printf(TEXT("V %s"), *Weapon->DisplayName.ToString()), FLinearColor::White, Right, H - 48 * S, 1.6f) - 26 * S;
        // Длинный список не наезжает на полоски слева: видны соседи оружия в руках.
        const int32 Num = A->GetSlots().Num(), Shown = 6, First = FMath::Clamp(A->GetCurrent() - Shown / 2, 0, FMath::Max(0, Num - Shown));
        for (int32 I = FMath::Min(Num, First + Shown) - 1; I >= First; --I)
        {
            const FString Name = FString::Printf(TEXT("%d %s"), I + 1, *A->GetSlots()[I].Weapon->DisplayName.ToString());
            Right = PrintRight(Name, I == A->GetCurrent() && !A->IsBare() ? FLinearColor::White : FLinearColor(1, 1, 1, 0.5f), Right, H - 48 * S, Num > 4 ? 1.2f : 1.6f) - (Num > 4 ? 16 : 26) * S;
        }
        // Прицел: зазор равен реальному разбросу на экране. С мушкой остаётся одна точка.
        const float HalfFOV = FMath::DegreesToRadians(P->Camera->FieldOfView / 2);
        const float Gap = FMath::Max(3 * S, FMath::Tan(FMath::DegreesToRadians(A->GetSpread())) / FMath::Tan(HalfFOV) * W / 2);
        const float L = 9 * S;
        const bool bBarred = A->IsFireBarred(); // по лошади стрелять нельзя: прицел тускнеет и перечёркнут
        const FLinearColor Lines(1, 1, 1, (P->IsSprinting() || bBarred ? 0.35f : 0.9f) * (1 - A->GetAimAlpha()));
        auto Tick = [&](float X, float Y, float SizeX, float SizeY, FLinearColor C)
        {
            const float E = FMath::Max(1.f, S);
            DrawRect(FLinearColor(0, 0, 0, 0.6f * C.A), X - E, Y - E, SizeX + 2 * E, SizeY + 2 * E);
            DrawRect(C, X, Y, SizeX, SizeY);
        };
        Tick(CX - T / 2, CY - T / 2, T, T, FLinearColor(1, 1, 1, 0.9f));
        if (bBarred)
        {
            const float D = 8 * S;
            DrawLine(CX - D, CY + D, CX + D, CY - D, FLinearColor(0, 0, 0, .6f), 5 * S);
            DrawLine(CX - D, CY + D, CX + D, CY - D, FLinearColor(1, .22f, .12f), 3 * S);
        }
        if (Lines.A > 0.02f)
        {
            Tick(CX - Gap - L, CY - T / 2, L, T, Lines);
            Tick(CX + Gap, CY - T / 2, L, T, Lines);
            Tick(CX - T / 2, CY - Gap - L, T, L, Lines);
            Tick(CX - T / 2, CY + Gap, T, L, Lines);
        }
        if (A->IsReloading())
        {
            const float Width = 90 * S, Y = CY + 60 * S;
            DrawRect(FLinearColor(0, 0, 0, 0.55f), CX - Width / 2, Y, Width, 5 * S);
            DrawRect(FLinearColor::White, CX - Width / 2, Y, Width * A->GetReloadProgress(), 5 * S);
        }

        // Отметка попадания: белая, в голову жёлтая, последний выстрел красный.
        const FObolonHitMark& Mark = A->GetHitMark();
        const float Age = GetWorld()->GetTimeSeconds() - Mark.Time, Life = Mark.bKill ? 0.4f : 0.22f;
        if (Age < Life)
        {
            FLinearColor C = Mark.bKill ? FLinearColor(1, 0.1f, 0.06f) : Mark.bHead ? FLinearColor(1, 0.75f, 0.1f) : FLinearColor::White;
            C.A = 1 - FMath::Square(Age / Life);
            const float In = (Mark.bKill ? 10 : 7) * S + 5 * S * Age / Life, Out = In + (Mark.bHead || Mark.bKill ? 13 : 9) * S;
            for (int32 X : {-1, 1}) for (int32 Y : {-1, 1})
            {
                DrawLine(CX + X * In, CY + Y * In, CX + X * Out, CY + Y * Out, FLinearColor(0, 0, 0, 0.6f * C.A), 5 * S);
                DrawLine(CX + X * In, CY + Y * In, CX + X * Out, CY + Y * Out, C, 3 * S);
            }
        }
    }
    if (const AObolonPlayer* Me = Cast<AObolonPlayer>(PlayerOwner))
    {
        const double Now = GetWorld()->GetTimeSeconds();
        auto Middle = [&](const FString& Text, FLinearColor Colour, float Y, float Scale)
        {
            float TW = 0, TH = 0;
            GetTextSize(Text, TW, TH, Font, Scale * S);
            Print(Text, Colour, CX - TW / 2, Y, Scale);
        };
        if (Me->GetLine().Until > Now) Middle(Me->GetLine().Text.ToString(), FLinearColor(1, .93f, .8f, FMath::Min(1., (Me->GetLine().Until - Now) * 2)), H - 190 * S, 1.9f);
        float Y = 130 * S;
        for (const auto& Toast : Me->GetToasts())
        {
            if (Toast.Until < Now) continue;
            const float Fade = FMath::Min(1., (Toast.Until - Now) * 1.5);
            Middle(Toast.Head.ToString(), FLinearColor(.92f, .63f, .22f, Fade), Y, 1.5f);
            Middle(Toast.Text.ToString(), FLinearColor(1, 1, 1, Fade), Y + 26 * S, 2.4f);
            Y += 84 * S;
        }
        if (Me->ShowsInventory() && !Me->IsPanelOpen())
        {
            const auto& Items = Me->Inventory->GetItems();
            const float X = W - 470 * S, Top = 250 * S, Row = 32 * S;
            DrawRect(FLinearColor(.02f, .02f, .03f, .72f), X - 18 * S, Top - 14 * S, 440 * S, (FMath::Max(1, Items.Num()) + 2) * Row + 24 * S);
            Print(FString::Printf(TEXT("Вещи %d/%d"), Items.Num(), Me->Inventory->Slots), FLinearColor(.92f, .63f, .22f), X, Top, 1.8f);
            float At = Top + 1.3f * Row;
            if (Items.IsEmpty()) Print(TEXT("Пусто"), FLinearColor(.7f, .7f, .7f), X, At, 1.6f);
            for (const auto& I : Items) { Print(ObolonText::Item(I.Key, I.Value).ToString(), FLinearColor::White, X, At, 1.6f); At += Row; }
        }
    }
    BigMap();
}

AObolonMoveMode::AObolonMoveMode()
{
    DefaultPawnClass = AObolonCharacter::StaticClass();
    HUDClass = AObolonHUD::StaticClass();
    PlayerControllerClass = AObolonPlayer::StaticClass();
}

void AObolonMoveMode::StartPlay()
{
    Super::StartPlay();
    // Фонарик на тестовой карте был всегда, теперь он лежит в сумке.
    if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Inventory->Add(TEXT("Flashlight"));
    if (FParse::Param(FCommandLine::Get(), TEXT("ObolonProbe"))) { GetWorld()->SpawnActor<AObolonProbe>(); return; }
    // Стенд со всем каталогом рядом со стартом: проверить оружие, моды и броню за пару минут. Ряды — слева, между мишенями и дорожкой прыжков.
    const APawn* Who = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
    if (!Who || !ObolonStand::IsWanted()) return;
    ObolonStand::Build(GetWorld(), -1, -5, [this, Who](FVector2D Offset, FTransform& Out)
    {
        const FVector From = Who->GetActorLocation() + FVector(600 + Offset.X * 100, Offset.Y * 100, 0);
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByChannel(Floor, From, From - FVector(0, 0, 400), ECC_Visibility, FCollisionQueryParams(TEXT("ObolonStand"), false, Who))) return false;
        Out = FTransform(FRotator(0, 180, 0), Floor.ImpactPoint);
        return true;
    });
    GetWorld()->SpawnActor<AObolonDummy>(Who->GetActorLocation() + FVector(700, 0, -90), FRotator(0, 180, 0));
}

// Место отдыха на этой карте, если капсула там помещается; иначе обычный старт.
void AObolonMoveMode::RestartPlayer(AController* NewPlayer)
{
    const AObolonPlayer* P = Cast<AObolonPlayer>(NewPlayer);
    if (const FObolonCheckpoint* Point = P ? P->GetCheckpoint() : nullptr)
    {
        const FVector At = Point->Feet + FVector(0, 0, 93);
        if (!GetWorld()->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 90)))
        {
            RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0, Point->View.Yaw, 0), At));
            if (NewPlayer->GetPawn()) return;
        }
    }
    Super::RestartPlayer(NewPlayer);
}
