#include "ObolonCharacter.h"
#include "Obolon.h"
#include "ObolonDummy.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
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
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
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
    M->MaxWalkSpeed = bSprinting ? SprintSpeed : Arsenal->IsAiming() ? Arsenal->GetWeapon()->AimSpeed : WalkSpeed;
}

void AObolonCharacter::UpdateCamera(float Dt)
{
    const float Aim = FMath::SmoothStep(0.f, 1.f, Arsenal->GetAimAlpha());
    LookFOV = FMath::FInterpTo(LookFOV, bSprinting ? SprintFOV : BaseFOV, Dt, 8);
    Camera->SetFieldOfView(Arsenal->GetWeapon() ? FMath::Lerp(LookFOV, Arsenal->GetWeapon()->AimFOV, Aim) : LookFOV);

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
bool AObolonCharacter::GunUp() const { return Arsenal->GetWeapon() && (Arsenal->WantsAim() || WantsFire() || Arsenal->GetTimeSinceShot() < .35f); }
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
    if (Arsenal->GetWeapon()) ObolonRider::Carry(P, GetCarry());

    if (Torch->IsVisible())
    {
        // Осмотр фонарь не двигает: он светит вперёд от груди. С прицелом — в точку под прицелом.
        const FVector From = GetChest();
        const float Aside = FMath::Min(1.f, FMath::Abs(Look.Offset) / 60);
        const FRotator Ahead(FRotator::NormalizeAxis(GetViewRotation().Pitch) * (1 - Aside) - 4 * Aside, GetActorRotation().Yaw, 0);
        const FVector To = GunReady > .01f ? GetAimPoint() - From : FVector::ZeroVector;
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
    ObolonRider::FCarry C;
    const UObolonWeapon* W = Arsenal->GetWeapon();
    C.Yaw = GetActorRotation().Yaw;
    C.Aim = FRotator(0, C.Yaw, 0);
    if (!W) return C;
    if (GunReady > .01f)
    {
        // Ствол смотрит в точку под прицелом, но не вплотную и не дальше, чем пускают плечи: на развороте он идёт за телом.
        FVector From, Dir;
        GetLookRay(From, Dir);
        const FVector To = From + Dir * FMath::Max(250., (GetAimPoint() - From) | Dir);
        // От настоящего плеча: в приседе оно выше, чем GetChest, и ствол смотрел бы мимо прицела.
        C.Aim = (To - WalkPose.Hips - FRotator(0, C.Yaw, 0).RotateVector(FVector(0, 14, 45))).Rotation();
        C.Aim.Yaw = C.Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(C.Yaw, float(C.Aim.Yaw)), -50.f, 50.f);
    }
    C.Ready = FMath::SmoothStep(0.f, 1.f, GunReady);
    C.Low = GunLow;
    C.Reload = FMath::Sin(Arsenal->GetReloadProgress() * PI);
    C.Raise = Arsenal->GetEquipLeft();
    C.Kick = GunKick;
    C.Fore.X = W->Muzzle.X * .5;
    C.Sway = Walk.GetSway();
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

// Рука уже стоит, оружие ложится в неё в том же кадре. Обратной связи нет: место кисти дал Carry, а не модель оружия.
void AObolonCharacter::HoldGun()
{
    ShowGun(Figure->IsShown() && !bDying && Arsenal->GetWeapon());
    if (bDying) return;
    const FTransform Palm = Figure->GetPalm(1);
    Gun->SetWorldLocationAndRotation(Palm.GetLocation(), Palm.GetRotation() * ObolonRider::GripTurn().Inverse());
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
    const UObolonWeapon* W = Arsenal->GetWeapon();
    FObolonPart::Build(Gun, W->Parts);
    Muzzle->SetRelativeLocation(W->Muzzle);
    GunKick = 0;
    if (!bGunShown) { bGunShown = true; ShowGun(false); } // новые детали видны сразу, а оружия в кадре нет
}

void AObolonCharacter::ShowShot()
{
    const UObolonWeapon* W = Arsenal->GetWeapon();
    GunKick = FMath::Min(GunKick + W->KickBack, W->KickBack * 1.6f);
    FlashLeft = 0.045f;
    Flash->SetRelativeRotation(FRotator(0, 0, FMath::FRandRange(0.f, 90.f)));
    Flash->SetRelativeScale3D(FVector(W->FlashSize * FMath::FRandRange(0.8f, 1.2f)));
    Flash->SetVisibility(bGunShown, true);
    FlashLight->SetVisibility(bGunShown);
}

void AObolonCharacter::UpdateGun(float Dt)
{
    if (FlashLeft > 0 && (FlashLeft -= Dt) <= 0)
    {
        Flash->SetVisibility(false, true);
        FlashLight->SetVisibility(false);
    }
    // Поднимает к плечу для прицела и огня, на развороте — когда цель уже не за спиной; опускает не сразу.
    const bool bUp = (GunUp() || Arsenal->GetTimeSinceShot() < .7f) && FMath::Abs(Look.Offset) < 60;
    GunReady = FMath::FInterpConstantTo(GunReady, bUp ? 1 : 0, Dt, bUp ? 6 : 3.5f);
    GunKick = FMath::FInterpTo(GunKick, 0, Dt, 13);
    GunLow = FMath::FInterpTo(GunLow, bSprinting ? 1 : 0, Dt, 9);
}

// ---------------------------------------------------------------- Смерть

void AObolonCharacter::ObolonHurt(float Amount) { Stats->Damage(Amount); }
void AObolonCharacter::FellOutOfWorld(const UDamageType&) { Stats->Damage(Stats->MaxHealth); }

void AObolonCharacter::Die()
{
    if (bDying) return;
    bDying = true;
    Mount->Abort();
    bSprinting = false;
    ReleaseKeys();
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
    Destroy();
    if (C && Mode) Mode->RestartPlayer(C);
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
    // Тускнеет, пока запаса не хватает на новый рывок.
    const bool bTired = !P->IsSprinting() && St->GetStamina() < P->SprintMinStamina;
    Bar(H - 62 * S, St->GetStamina(), St->MaxStamina, bTired ? FLinearColor(0.3f, 0.28f, 0.2f) : FLinearColor(0.85f, 0.65f, 0.12f));

    const UObolonArsenal* A = P->Arsenal;
    const UObolonWeapon* Weapon = A->GetWeapon();
    const float CX = W / 2, CY = H / 2, T = FMath::Max(2 * S, 1.f);
    if (Weapon && !St->IsDead() && !P->Mount->IsRiding() && !P->Mount->IsWatchingFall())
    {
        // Патроны: крупно в магазине, мельче в запасе. Ниже список оружия с цифрами.
        const bool bLowAmmo = A->GetAmmo() * 4 <= Weapon->MagazineSize;
        float Right = PrintRight(FString::Printf(TEXT(" / %d"), A->GetReserve()), FLinearColor(0.85f, 0.85f, 0.85f), W - 48 * S, H - 92 * S, 1.9f);
        PrintRight(FString::FromInt(A->GetAmmo()), bLowAmmo ? FLinearColor(1, 0.25f, 0.15f) : FLinearColor::White, Right, H - 82 * S, 3.4f);
        Right = W - 48 * S;
        for (int32 I = A->GetSlots().Num() - 1; I >= 0; --I)
        {
            const FString Name = FString::Printf(TEXT("%d %s"), I + 1, *A->GetSlots()[I].Weapon->DisplayName.ToString());
            Right = PrintRight(Name, I == A->GetCurrent() ? FLinearColor::White : FLinearColor(1, 1, 1, 0.5f), Right, H - 48 * S, 1.6f) - 26 * S;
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
        if (Me->ShowsInventory())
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
}

void AObolonMoveMode::StartPlay()
{
    Super::StartPlay();
    if (FParse::Param(FCommandLine::Get(), TEXT("ObolonProbe"))) GetWorld()->SpawnActor<AObolonProbe>();
}
