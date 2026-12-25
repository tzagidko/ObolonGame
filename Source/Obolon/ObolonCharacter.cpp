#include "ObolonCharacter.h"
#include "Obolon.h"
#include "ObolonCombat.h"
#include "ObolonCombatHud.h"
#include "ObolonCheckpoint.h"
#include "ObolonDummy.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.h"
#include "ObolonInterior.h"
#include "ObolonMap.h"
#include "ObolonMedicine.h"
#include "ObolonMelee.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonProbe.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonWeaponWheel.h"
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
    Combat = CreateDefaultSubobject<UObolonCombatComponent>(TEXT("Combat"));
    Effects = CreateDefaultSubobject<UObolonStatusEffectComponent>(TEXT("Effects"));
    Equipment = CreateDefaultSubobject<UObolonEquipmentComponent>(TEXT("Equipment"));
    Melee = CreateDefaultSubobject<UObolonMeleeComponent>(TEXT("Melee"));
    Throwing = CreateDefaultSubobject<UObolonThrowComponent>(TEXT("Throwing"));
    Medicine = CreateDefaultSubobject<UObolonMedicineComponent>(TEXT("Medicine"));
    Stealth = CreateDefaultSubobject<UObolonStealthComponent>(TEXT("Stealth"));
    Wheel = CreateDefaultSubobject<UObolonWeaponWheelComponent>(TEXT("Wheel"));
    Interaction = CreateDefaultSubobject<UObolonInteractionComponent>(TEXT("Interaction"));
    Mount = CreateDefaultSubobject<UObolonMountComponent>(TEXT("Mount"));
    CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("LocalNav"));

    // Оружие в натуральную величину. В кисть его кладёт HoldGun, а между кадрами оно едет вместе с капсулой.
    Gun = CreateDefaultSubobject<UObolonWeaponDisplayComponent>(TEXT("Gun"));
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
    Arsenal->OnChanged.AddUObject(this, &AObolonCharacter::ShowSlots);
    // Зоны попаданий — по настоящим костям фигуры, поэтому наклон, присед и бег сдвигают их вместе с телом.
    Combat->Body = [this](const FVector& A, const FVector& B, float Radius, FHitResult& Hit) { return Figure && Figure->IsShown() && Combat->GetZones()->Trace(*Figure, A, B, Radius, Hit); };
    Wheel->OnTap.AddUObject(this, &AObolonCharacter::ToggleBag);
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
    Interaction->OnInteractionCompleted.AddDynamic(this, &AObolonCharacter::Used);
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
    E->BindAction(Button(TEXT("IA_NextWeapon"), {EKeys::MouseScrollDown}), ETriggerEvent::Started, this, &AObolonCharacter::Cycle, 1);
    E->BindAction(Button(TEXT("IA_LastWeapon"), {EKeys::Q}), ETriggerEvent::Started, this, &AObolonCharacter::SwapLast);
    E->BindAction(Button(TEXT("IA_Heal"), {EKeys::V}), ETriggerEvent::Started, this, &AObolonCharacter::Heal);
    E->BindAction(Button(TEXT("IA_Shoulder"), {EKeys::Z}), ETriggerEvent::Started, this, &AObolonCharacter::SwitchShoulder);
    E->BindAction(Button(TEXT("IA_WeaponDevice"), {EKeys::N}), ETriggerEvent::Started, this, &AObolonCharacter::ToggleDevice);
    E->BindAction(Button(TEXT("IA_DropWeapon"), {EKeys::J}), ETriggerEvent::Started, this, &AObolonCharacter::DropWeapon);
    E->BindAction(Button(TEXT("IA_PreviousWeapon"), {EKeys::MouseScrollUp}), ETriggerEvent::Started, this, &AObolonCharacter::Cycle, -1);
    const FKey Digits[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
    for (int32 I = 0; I < 5; ++I) E->BindAction(Button(TEXT("IA_Weapon"), {Digits[I]}), ETriggerEvent::Started, this, &AObolonCharacter::Pick, I);
    // Клавиши взаимодействия заданы в настройках: их же читает подсказка.
    auto Keyed = [&](const TCHAR* Name, const TArray<FKey>& List) { UInputAction* A = Button(Name, {}); for (const FKey& K : List) Keys->MapKey(A, K); return A; };
    const auto& Hands = UObolonInteractionSettings::Get();
    UInputAction* UseA = Keyed(TEXT("IA_Interact"), Hands.InteractKeys);
    Hold(UseA, &AObolonCharacter::UseOn, &AObolonCharacter::UseOff);
    Hold(Keyed(TEXT("IA_WeaponWheel"), Wheel->OpenKeys), &AObolonCharacter::WheelOn, &AObolonCharacter::WheelOff);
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
    if (Wheel->IsOpen()) { Wheel->Point(Value.Get<FVector2D>()); return; } // камера стоит, мышь выбирает сектор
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
    // Оружие, патроны и экипировка — в инвентаре игрока: он переживает и смерть, и пересадку в машину.
    if (const AObolonPlayer* Player = Cast<AObolonPlayer>(NewController))
    {
        Arsenal->UseBag(Player->Inventory);
        Player->Inventory->OnChanged.AddUniqueDynamic(this, &AObolonCharacter::ShowThrowables);
        ShowThrowables();
    }
    ResetView();
}

// Клавиши, отпущенные уже в машине или верхом, сюда не придут, поэтому сбрасываем всё удержание.
void AObolonCharacter::UnPossessed()
{
    Mount->Abort();
    if (const AObolonPlayer* Player = Cast<AObolonPlayer>(GetController())) Player->Inventory->OnChanged.RemoveDynamic(this, &AObolonCharacter::ShowThrowables);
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
    Wheel->Close(false);
    MoveInput = FVector2D::ZeroVector;
    bWantsSprint = bSprinting = false;
    ReleaseFire();
    StopJumping();
}

void AObolonCharacter::ReleaseFire()
{
    Throwing->Cancel();
    Melee->Cancel();
    bFirePending = false;
    FireOff();
    AimOff();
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
void AObolonCharacter::UseOn() { if (!Wheel->IsOpen()) { Medicine->Cancel(); Interaction->StartInteraction(); } }
void AObolonCharacter::UseOff() { Interaction->StopInteraction(); }
void AObolonCharacter::UseCancel() { if (Wheel->IsOpen()) { Wheel->Close(false); return; } Medicine->Cancel(); Throwing->Cancel(); Interaction->CancelInteraction(EObolonInteractionCancel::OtherAction); }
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
    Stealth->Step(StepSurface);
    if (GetNetMode() == NM_DedicatedServer) return;
    if (USoundBase* S = ObolonState::Sound(FString::Printf(TEXT("Step%s%d"), Names[Code], Steps % 3 + 1)))
        if (AObolonFx* Fx = AObolonFx::Get(this)) Fx->Play(S, L - FVector(0, 0, Half), Volume);
}

// ---------------------------------------------------------------- Кадр

void AObolonCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    if (bDying)
    {
        // Оружие остаётся в руке: тело падает по физике, кость кисти известна.
        FTransform Hand;
        if (bGunShown && Figure && Figure->FindBone(TEXT("hand_r"), Hand)) Gun->SetWorldTransform(DeadGrip * Hand);
        return;
    }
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
    const bool bCan = bWantsSprint && MoveInput.Y > 0.1f && !bIsCrouched && !Arsenal->WantsAim() && !WantsFire() && !Melee->IsStriking() && !Throwing->IsAiming() && !Medicine->IsBusy() && !Effects->IsStunned();
    // В воздухе бег можно сохранить или отпустить, но не начать.
    if (!bCan) bSprinting = false;
    else if (!bSprinting && bGround) bSprinting = Stats->GetStamina() >= SprintMinStamina;

    if (bSprinting && bGround && !Stats->SpendStamina(SprintCost * Dt))
    {
        bSprinting = false;
        bWantsSprint = false; // выдохся: нужно отпустить и снова нажать Shift
    }
    // Раны и броня замедляют всё, тяжёлое оружие — только бег.
    float Scale = Effects->GetMoveScale() * Equipment->GetMoveScale();
    if (Medicine->IsBusy()) Scale *= Medicine->MoveScale;
    if (Effects->IsStunned()) Scale *= .35f;
    const float Heavy = Arsenal->GetHandWeapon() ? 1 - .02f * FMath::Max(0.f, Arsenal->GetRuntime().Weight - 4) : 1;
    M->MaxWalkSpeed = Scale * (bSprinting ? SprintSpeed * Heavy : Arsenal->IsAiming() ? Arsenal->GetRuntime().AimSpeed : Melee->IsBlocking() || Throwing->IsAiming() ? WalkSpeed * .7f : WalkSpeed);
    M->MaxWalkSpeedCrouched = Scale * CrouchSpeed;
}

void AObolonCharacter::UpdateCamera(float Dt)
{
    const float Aim = FMath::SmoothStep(0.f, 1.f, Arsenal->GetAimAlpha());
    LookFOV = FMath::FInterpTo(LookFOV, bSprinting ? SprintFOV : BaseFOV, Dt, 8);
    Camera->SetFieldOfView(Arsenal->IsGun() ? FMath::Lerp(LookFOV, Arsenal->GetRuntime().AimFOV, Aim) : LookFOV);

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
bool AObolonCharacter::GunUp() const { return Arsenal->GetWeapon() && !Wheel->IsOpen() && (Melee->IsStriking() || Throwing->IsAiming() || Throwing->IsTossing() || Arsenal->WantsAim() || WantsFire() || Arsenal->GetTimeSinceShot() < .35f); }
bool AObolonCharacter::IsFreeLook() const { return Mount->IsOnFoot() && MoveInput.IsZero() && !GunUp(); }

// ---------------------------------------------------------------- Тело

FVector AObolonCharacter::GetFeet() const { return GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

void AObolonCharacter::ShowBody(const UObolonRiderFigure* From)
{
    if (!Figure) return;
    Walk.Reset();
    Figure->Show(this, [this](FObolonRiderPose& P) { return PoseBody(P); }, From);
    DressBody();
}

void AObolonCharacter::DressBody()
{
    UObolonRiderFigure* On = Figure;
    if (Figure && !Figure->IsShown())
        if (const IObolonMountable* Ride = Cast<IObolonMountable>(Mount->GetMount())) if (UObolonRiderFigure* F = Ride->GetSeat()->GetFigure()) On = F;
    Equipment->Dress(On);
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
    Held = Arsenal->GetWeapon() ? ObolonRider::Carry(P, GetCarry()) : ObolonRider::FHeld();
    const float Yaw = GetActorRotation().Yaw;
    if (Medicine->GetWeight() > 0) ObolonRider::Treat(P, Yaw, Medicine->GetTime(), Medicine->GetWeight());
    if (const double Part = (GetWorld()->GetTimeSeconds() - ReachAt) / ReachTime; Part > 0 && Part < 1) ObolonRider::Reach(P, ReachPoint, Yaw, FMath::Sin(float(Part) * PI), bLeftReach);
    if (const FVector Push = Combat->GetFlinch(); !Push.IsNearlyZero(.01)) ObolonRider::Flinch(P, Push);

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
    if (Wheel->IsOpen()) return;
    if (Medicine->IsBusy()) { Medicine->Cancel(); return; }
    if (Arsenal->IsMelee()) { Melee->Press(); return; }
    if (Arsenal->IsThrown()) { Throwing->Press(); return; }
    bFireHeld = true;
    // Камера смотрит герою в лицо или в бок: сначала разворот, потом выстрел (UpdateLook).
    if (Arsenal->GetWeapon() && FMath::Abs(Look.Offset) > FireAngle) { bFirePending = true; return; }
    Arsenal->SetTrigger(true);
}
void AObolonCharacter::FireOff()
{
    bFireHeld = false;
    Arsenal->SetTrigger(false);
    Melee->Release();
    Throwing->Release();
}

void AObolonCharacter::AimOn()
{
    if (Wheel->IsOpen()) { Wheel->Close(false); return; }
    if (Medicine->IsBusy()) { Medicine->Cancel(); return; }
    if (Arsenal->IsThrown()) { Throwing->Cancel(); return; }
    Arsenal->SetAim(true);
    Melee->SetBlock(true);
}

void AObolonCharacter::AimOff() { Arsenal->SetAim(false); Melee->SetBlock(false); }

void AObolonCharacter::Reload()
{
    // С зарядом в руке та же клавиша — пульт.
    const UObolonWeapon* W = Arsenal->GetWeapon();
    if (W && W->IsThrown() && W->Throw.Effect == EObolonThrowEffect::Remote) Throwing->Detonate();
    else Arsenal->Reload();
}

// 1–4 — места на теле, 5 — граната или устройство, выбранное последним.
void AObolonCharacter::Pick(int32 Index)
{
    if (Wheel->IsOpen()) { Wheel->SetSector(Index); return; }
    static const EObolonWeaponPlace Places[] = {EObolonWeaponPlace::Primary, EObolonWeaponPlace::Secondary, EObolonWeaponPlace::HolsterRight, EObolonWeaponPlace::Melee};
    if (Index < 4) { if (!Arsenal->EquipPlace(Places[Index]) && Index == 2) Arsenal->EquipPlace(EObolonWeaponPlace::HolsterLeft); }
    else if (UObolonWeapon* W = Wheel->GetThrowable()) Arsenal->EquipSpecial(W);
}

void AObolonCharacter::Cycle(int32 Step)
{
    if (Wheel->IsOpen()) Wheel->Scroll(Step);
    else Arsenal->Cycle(Step);
}

void AObolonCharacter::SwapLast() { if (!Wheel->IsOpen()) Arsenal->SwapLast(); }
void AObolonCharacter::Heal() { if (Medicine->IsBusy()) Medicine->Cancel(); else if (!Wheel->IsOpen()) Medicine->UseBest(); }
void AObolonCharacter::SwitchShoulder() { CameraArm->SwitchShoulder(); }
float AObolonCharacter::GetShoulder() const { return CameraArm->GetShoulder(); }

void AObolonCharacter::ToggleDevice()
{
    if (!Gun->HasDevice()) return;
    Gun->SetDevice(!Gun->IsDeviceOn());
    ObolonState::Play(this, TEXT("Switch"), .25f);
}

void AObolonCharacter::DropWeapon()
{
    FObolonWeaponInstance Item;
    if (!Arsenal->IsBlocked() && Arsenal->GetItemId().IsValid() && Arsenal->TakeInstance(Arsenal->GetItemId(), Item)) AObolonPickup::Drop(this, Item);
}

void AObolonCharacter::WheelOn()
{
    if (Interaction->IsInteracting()) Interaction->CancelInteraction(EObolonInteractionCancel::Menu); // руки заняты сумкой
    Wheel->Press();
}
void AObolonCharacter::WheelOff() { Wheel->Release(); }
void AObolonCharacter::ToggleBag() { if (AObolonPlayer* P = Cast<AObolonPlayer>(GetController())) P->ToggleInventory(); }

void AObolonCharacter::ReachFor(const FVector& Point, float Seconds)
{
    ReachPoint = Point;
    ReachAt = GetWorld()->GetTimeSeconds();
    ReachTime = FMath::Max(.1f, Seconds);
    const UObolonWeapon* W = Arsenal->GetHandWeapon();
    bLeftReach = W && W->WeaponCategory != EObolonWeaponCategory::Fists;
}

void AObolonCharacter::Used(AActor* Target, FName)
{
    if (!Target || !Mount->IsOnFoot()) return;
    if (const IObolonUsable* U = Cast<IObolonUsable>(Target)) ReachFor(U->GetInteractionPoint(Target->GetActorLocation()));
}

UAISense_Sight::EVisibilityResult AObolonCharacter::CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength, int32*, const FOnPendingVisibilityQueryProcessedDelegate*)
{
    OutNumberOfAsyncLosCheckRequested = 0;
    OutNumberOfLoSChecksPerformed = 0;
    const float Open = Stealth->SeenFrom(Context.ObserverLocation, Context.IgnoreActor, OutSeenLocation, OutNumberOfLoSChecksPerformed);
    OutSightStrength = Open * Stealth->GetVisibility() / 100;
    return Open > 0 ? UAISense_Sight::EVisibilityResult::Visible : UAISense_Sight::EVisibilityResult::NotVisible;
}

FVector AObolonCharacter::GetChest() const { return GetPawnViewLocation() - FVector(0, 0, 27); }
FTransform AObolonCharacter::GetGrip() const { return Gun->GetComponentTransform(); }
FVector AObolonCharacter::GetMuzzle() const { return Muzzle->GetComponentLocation(); }

ObolonRider::FCarry AObolonCharacter::GetCarry() const
{
    ObolonRider::FCarry C;
    const UObolonWeapon* W = Arsenal->GetHandWeapon();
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
    C.Kick = GunKick;
    C.Sway = Walk.GetSway();
    const UObolonWeaponAnimSet& Set = W->GetAnim();
    C.Hold = ObolonRider::EHold(Set.Hold);
    C.Style = ObolonRider::EReload(Set.Reload);
    C.Stock = Set.Stock;
    C.Blade = Set.Blade;
    C.ReadyOffset = Set.ReadyOffset;
    C.LowOffset = Set.LowOffset;
    C.Fore = Gun->GetPoint(TEXT("Grip_Left"), FVector(W->Muzzle.X * .5, 0, 1)).GetLocation();
    C.Magazine = Gun->GetPoint(TEXT("Magazine"), C.Magazine).GetLocation();
    C.Action = Gun->GetPoint(TEXT("Action"), C.Action).GetLocation();
    C.ReloadAt = Arsenal->GetReloadProgress();
    C.Reload = C.ReloadAt > 0 ? FMath::SmoothStep(0.f, .12f, C.ReloadAt) * (1 - FMath::SmoothStep(.86f, 1.f, C.ReloadAt)) : 0;
    C.Bolt = Arsenal->GetHandCycle();
    // Достаёт с тела и убирает туда же. Из рюкзака — просто поднимает.
    const float Away = Arsenal->IsStowing() ? Arsenal->GetStow() : 1 - Arsenal->GetDraw();
    C.bPlace = Away > 0 && Arsenal->GetHandPlace() != EObolonWeaponPlace::Pack && Equipment->FindPlace(Arsenal->GetHandPlace(), W, C.Place);
    if (C.bPlace) C.Away = Away;
    else if (W->WeaponCategory != EObolonWeaponCategory::Fists) C.Raise = Away;
    if (Melee->IsStriking()) { C.Blow = Melee->GetBlow(); C.BlowAt = Melee->GetBlowAt(); }
    C.Guard = GunGuard;
    C.bTossing = Throwing->IsTossing();
    C.Toss = Throwing->GetToss();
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
    if (bDying) return;
    ShowGun(Figure->IsShown() && !Gun->IsEmpty() && !(Medicine->GetWeight() > .3f));
    const FTransform Palm = Figure->GetPalm(1);
    FTransform At(Palm.GetRotation() * ObolonRider::GripTurn().Inverse(), Palm.GetLocation());
    if (Held.HandOff > 0) At.Blend(At, FTransform(Held.Gun.GetRotation(), Held.Gun.GetLocation()), Held.HandOff); // правая рука у затвора
    Gun->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation() * HandTurn);
    if (Arsenal->IsReloading() || bMagazineMoved)
    {
        // Магазин едет вместе с левой рукой, затвор и барабан — по своему ходу.
        bMagazineMoved = Arsenal->IsReloading();
        const FTransform Home = Gun->GetPoint(TEXT("Magazine"));
        Gun->MoveMagazine(Held.MagazineShift.IsNearlyZero() ? 0 : 1, FTransform(Home.GetRotation(), Home.GetLocation() + Held.MagazineShift));
        Gun->ShowMagazine(!Held.bMagazineGone, bMagazineMoved);
    }
    Gun->MoveAction(FMath::Max(Held.Open, Arsenal->GetCycle()));
    if (Melee->IsStriking())
    {
        const bool bLeft = Melee->GetBlow() == ObolonRider::EBlow::PunchLeft;
        const float Reach = Arsenal->GetWeapon() ? Arsenal->GetWeapon()->Melee.Reach : 0;
        const FTransform Fist = Figure->GetPalm(bLeft ? 0 : 1);
        Melee->Sweep(Fist.GetLocation(), Arsenal->GetWeapon() && Arsenal->GetWeapon()->WeaponCategory == EObolonWeaponCategory::Fists ? Fist.GetLocation() + GetActorForwardVector() * 6 : Gun->GetComponentLocation() + Gun->GetForwardVector() * Reach);
    }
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
    // В кисти — то же, что скажет арсенал: пока прежнее убирают, это ещё оно. На теле его в этом кадре уже нет.
    const UObolonWeapon* W = Arsenal->GetHandWeapon();
    if (W) Gun->Show(Arsenal->GetHandItem());
    else Gun->Clear();
    Muzzle->SetRelativeLocation(Gun->GetPoint(TEXT("Muzzle"), W ? W->Muzzle : FVector::ZeroVector).GetLocation());
    HandTurn = W ? W->GetAnim().HandTurn.Quaternion() : FQuat::Identity;
    GunKick = 0;
    ShowSlots();
    if (!bGunShown) { bGunShown = true; ShowGun(false); } // новые детали видны сразу, а оружия в кадре нет
}

void AObolonCharacter::ShowSlots()
{
    // Модификацию или износ сменили на том, что в руке.
    if (Arsenal->GetHandWeapon() && Arsenal->GetHandItem().IsValid()) Gun->Show(Arsenal->GetHandItem());
    Equipment->ShowWeapons(Arsenal->GetSlots(), Arsenal->GetHandItem().InstanceID);
    ShowThrowables();
}

// Гранаты на поясе — те, что есть в инвентаре; последняя, если она в руке, на поясе не висит.
void AObolonCharacter::ShowThrowables()
{
    TArray<UObolonWeapon*> Kinds;
    for (const auto& P : UObolonGearLibrary::Get()->GetWeapons())
        if (P.Value && P.Value->WeaponCategory == EObolonWeaponCategory::Throwable && Throwing->GetCount(P.Value) > (Arsenal->GetHandWeapon() == P.Value ? 1 : 0)) Kinds.Add(P.Value);
    Kinds.Sort([](const UObolonWeapon& A, const UObolonWeapon& B) { return A.WeaponID.LexicalLess(B.WeaponID); });
    Equipment->ShowThrowables(Kinds);
}

void AObolonCharacter::ShowShot()
{
    const UObolonWeapon* W = Arsenal->GetWeapon();
    GunKick = FMath::Min(GunKick + W->KickBack, W->KickBack * 1.6f);
    FlashLeft = 0.045f;
    FlashFrame = GFrameCounter;
    Flash->SetRelativeRotation(FRotator(0, 0, FMath::FRandRange(0.f, 90.f)));
    const float Bright = Arsenal->GetRuntime().FlashSize;
    Flash->SetRelativeScale3D(FVector(Bright * FMath::FRandRange(0.8f, 1.2f)));
    Flash->SetVisibility(bGunShown && Bright > .15f, true);
    FlashLight->SetIntensity(9000 * FMath::Min(1.f, Bright));
    FlashLight->SetVisibility(bGunShown && Bright > .15f);
    Gun->SetWear(Arsenal->GetItem() ? Arsenal->GetItem()->Durability : 100);
    AObolonFx* Fx = AObolonFx::Get(this);
    if (!Fx || !bGunShown) return;
    Fx->Wisp(GetMuzzle(), Gun->GetForwardVector());
    // Гильза: у револьвера и обреза остаётся внутри, у Kar98k вылетает, когда передёрнут затвор.
    const EObolonReloadStyle Style = W->GetAnim().Reload;
    if (Style == EObolonReloadStyle::Cylinder || Style == EObolonReloadStyle::Break) return;
    auto Eject = [this, W]
    {
        AObolonFx* Where = AObolonFx::Get(this);
        if (!Where || bDying || Arsenal->GetHandWeapon() != W) return;
        const FTransform Port = Gun->GetPoint(TEXT("ShellEject"), FVector(4, 2, 5)) * Gun->GetComponentTransform();
        const FQuat Way = Gun->GetComponentQuat();
        const bool bShot = W->WeaponCategory == EObolonWeaponCategory::Shotgun;
        Where->Shell(Port.GetLocation(), Way.RotateVector(FVector(FMath::FRandRange(-60.f, 10.f), FMath::FRandRange(150.f, 230.f), FMath::FRandRange(90.f, 170.f))) + GetVelocity(), Way.Rotator(), bShot ? 6.5f : W->WeaponCategory == EObolonWeaponCategory::Pistol ? 2.f : 4.2f, bShot);
    };
    if (!W->GetAnim().bHandCycle) { Eject(); return; }
    FTimerHandle Later;
    GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, Eject), W->GetAnim().CycleTime * .45f, false);
}

void AObolonCharacter::UpdateGun(float Dt)
{
    if (FlashLeft > 0 && GFrameCounter > FlashFrame && (FlashLeft -= Dt) <= 0)
    {
        Flash->SetVisibility(false, true);
        FlashLight->SetVisibility(false);
    }
    // Поднимает к плечу для прицела и огня, на развороте — когда цель уже не за спиной; опускает не сразу.
    const bool bUp = (GunUp() || Melee->IsReady() || Arsenal->GetTimeSinceShot() < .7f) && FMath::Abs(Look.Offset) < 60;
    GunReady = FMath::FInterpConstantTo(GunReady, bUp ? 1 : 0, Dt, bUp ? 6 : 3.5f);
    GunKick = FMath::FInterpTo(GunKick, 0, Dt, 13);
    GunLow = FMath::FInterpTo(GunLow, bSprinting ? 1 : 0, Dt, 9);
    GunGuard = FMath::FInterpConstantTo(GunGuard, Melee->IsBlocking() ? 1.f : 0.f, Dt, 8);
}

// ---------------------------------------------------------------- Смерть

void AObolonCharacter::ObolonHurt(float Amount) { Stats->Damage(Amount); }
void AObolonCharacter::FellOutOfWorld(const UDamageType&) { Stats->Damage(Stats->MaxHealth * 10); }

void AObolonCharacter::Die()
{
    if (bDying) return;
    bDying = true;
    Mount->Abort();
    bSprinting = false;
    ReleaseKeys();
    Medicine->Cancel();
    Arsenal->CancelReload();
    Arsenal->SetBlocked(TEXT("Dead"), true);
    Effects->Clear();
    FTransform Hand;
    if (bGunShown && Figure && Figure->FindBone(TEXT("hand_r"), Hand)) DeadGrip = Gun->GetComponentTransform().GetRelativeTransform(Hand);
    // Падает той же физикой тела, что и с лошади. Камера остаётся на месте.
    if (Figure) Figure->StartFall(GetVelocity() * .6 - GetActorForwardVector() * 90, GetActorRightVector() * -1.2, GetActorLocation(), this);
    GetCharacterMovement()->DisableMovement();
    if (APlayerController* PC = Cast<APlayerController>(GetController())) DisableInput(PC);
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonCharacter::AfterDeath, 2);
}

void AObolonCharacter::AfterDeath()
{
    AController* C = GetController();
    AObolonPlayer* Player = Cast<AObolonPlayer>(C);
    if (auto* Points = UObolonCheckpointSubsystem::Get(this); Player && Points && Points->PlayerDied(Player)) return; // решает экран смерти
    if (Player) { Player->Revive(); return; }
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
    Combat = UObolonCombatHudWidget::Make(PlayerOwner);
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
    if (Combat)
    {
        const AObolonPlayer* Player = Cast<AObolonPlayer>(PlayerOwner);
        Combat->Watch(Cast<AObolonCharacter>(GetOwningPawn()));
        Combat->SetRenderOpacity(bShowHUD && !bBigMap && !(Player && Player->IsPanelOpen()) ? 1 : 0);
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

    if (const AObolonPlayer* Me = Cast<AObolonPlayer>(PlayerOwner))
    {
        const double Now = GetWorld()->GetTimeSeconds();
        auto Middle = [&](const FString& Text, FLinearColor Colour, float Y, float Scale)
        {
            float TW = 0, TH = 0;
            GetTextSize(Text, TW, TH, Font, Scale * S);
            Print(Text, Colour, (W - TW) / 2, Y, Scale);
        };
        if (Me->GetLine().Until > Now) Middle(Me->GetLine().Text.ToString(), FLinearColor(1, .93f, .8f, FMath::Min(1., (Me->GetLine().Until - Now) * 2)), H - 190 * S, 1.9f);
        float Y = 160 * S; // выше — глаз обнаружения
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
    PlayerControllerClass = AObolonPlayer::StaticClass(); // инвентарь, патроны и экипировка живут в нём
}

void AObolonMoveMode::StartPlay()
{
    Super::StartPlay();
    if (FParse::Param(FCommandLine::Get(), TEXT("ObolonProbe"))) GetWorld()->SpawnActor<AObolonProbe>();
}
