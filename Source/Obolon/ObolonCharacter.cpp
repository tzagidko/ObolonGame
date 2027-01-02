#include "ObolonCharacter.h"
#include "Obolon.h"
#include "ObolonCombat.h"
#include "ObolonCombatHud.h"
#include "ObolonCheckpoint.h"
#include "ObolonCloth.h"
#include "ObolonDaylight.h"
#include "ObolonDummy.h"
#include "ObolonEquipment.h"
#include "ObolonFace.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonHome.h"
#include "ObolonHorse.h"
#include "ObolonHorseMind.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.h"
#include "ObolonInterior.h"
#include "ObolonMantle.h"
#include "ObolonMap.h"
#include "ObolonGuide.h"
#include "ObolonMedicine.h"
#include "ObolonMelee.h"
#include "ObolonMotion.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonProbe.h"
#include "ObolonRoll.h"
#include "ObolonScabbard.h"
#include "ObolonSky.h"
#include "ObolonSlide.h"
#include "ObolonSmoking.h"
#include "ObolonDrunk.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonWeaponWheel.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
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
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInterface.h"
#include "NavigationInvokerComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarObolonMoveDebug(TEXT("Obolon.MoveDebug"), 0, TEXT("Состояние пешего движения на экране: темп, действие, нажатый заранее прыжок, причина отказа. 2 — ещё и геометрия подъёма."));
static constexpr float GunBackTime = .16f; // за сколько оружие доходит до ладони, если редкое движение прервали
/** У пистолета свои прицеливание, отдача, перезарядка и мягкие переходы. Остальное оружие движется по-своему. */
static bool IsPistol(const UObolonWeapon* W) { return W && W->GetAnim().Hold == EObolonHold::Pistol; }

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
    Smoking = CreateDefaultSubobject<UObolonSmokingComponent>(TEXT("Smoking"));
    Drunk = CreateDefaultSubobject<UObolonDrunkComponent>(TEXT("Drunk"));
    Stealth = CreateDefaultSubobject<UObolonStealthComponent>(TEXT("Stealth"));
    Wheel = CreateDefaultSubobject<UObolonWeaponWheelComponent>(TEXT("Wheel"));
    Interaction = CreateDefaultSubobject<UObolonInteractionComponent>(TEXT("Interaction"));
    Motion = CreateDefaultSubobject<UObolonMotionComponent>(TEXT("Motion"));
    Mantle = CreateDefaultSubobject<UObolonMantleComponent>(TEXT("Mantle"));
    Roll = CreateDefaultSubobject<UObolonRollComponent>(TEXT("Roll"));
    Slide = CreateDefaultSubobject<UObolonSlideComponent>(TEXT("Slide"));
    Mount = CreateDefaultSubobject<UObolonMountComponent>(TEXT("Mount"));
    Face = CreateDefaultSubobject<UObolonFaceComponent>(TEXT("Face"));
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
    FlashLight->SetIntensity(2600);
    FlashLight->SetRelativeLocation(FVector(35, 0, 0)); // впереди ствола: лицо стрелка не засвечивает
    FlashLight->SetAttenuationRadius(700);
    FlashLight->SetCastShadows(false);
    FlashLight->SetVisibility(false);
    Torch = CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch"));
    Torch->SetupAttachment(GetCapsuleComponent()); // на груди: у камеры он светил бы герою в спину
    Torch->SetRelativeLocation(FVector(24, 12, 40));
    // Ровный луч: вблизи не выгорает, человека видно с тридцати метров.
    Torch->SetUseInverseSquaredFalloff(false);
    Torch->SetLightFalloffExponent(3);
    Torch->SetIntensity(1.9f);
    Torch->SetLightColor(FLinearColor(1, .9f, .72f));
    Torch->SetAttenuationRadius(5000);
    Torch->SetOuterConeAngle(25);
    Torch->SetInnerConeAngle(8);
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
    M->GroundFriction = 8; // обратно — мягче, см. BackFriction
    // Останавливается за 0,24 с на бегу и за 0,32 с на спринте: тело гасит скорость шагом, а не встаёт столбом.
    M->bUseSeparateBrakingFriction = true;
    M->BrakingFrictionFactor = 1;
    M->BrakingFriction = 4;
    M->BrakingDecelerationWalking = 1100;
    M->MaxStepHeight = 45;
    // На краю стоит только пока под серединой тела есть опора. Иначе капсула сползала бы по кромке и проваливалась на полметра за кадр.
    M->PerchRadiusThreshold = 20;
    M->PerchAdditionalHeight = 0;
}

TSoftObjectPtr<USkeletalMesh> AObolonCharacter::GetModel() const { return GetDefault<UObolonMountSeat>()->RiderMesh; }

void AObolonCharacter::BeginPlay()
{
    // Вспышка: карточки вдоль и поперёк ствола с нарисованными кадрами, материал уже в модели.
    if (UStaticMesh* Drawn = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/Meshes/Fx/SM_FxFlash.SM_FxFlash")))
    {
        FlashDrawn = NewObject<UStaticMeshComponent>(this);
        FlashDrawn->SetupAttachment(Flash);
        FlashDrawn->SetStaticMesh(Drawn);
        FlashDrawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FlashDrawn->SetCastShadow(false);
        FlashDrawn->RegisterComponent();
    }
    // Крошечная невидимая глазу вспышка заранее собирает шейдер, иначе первый выстрел был бы серым.
    Flash->SetRelativeScale3D(FVector(0.01f));
    FlashLeft = FlashFull = 0.5f;
    Arsenal->MuzzlePoint = Muzzle;
    Arsenal->OnEquipped.AddUObject(this, &AObolonCharacter::ShowWeapon);
    Arsenal->OnShot.AddUObject(this, &AObolonCharacter::ShowShot);
    Arsenal->OnChanged.AddUObject(this, &AObolonCharacter::ShowSlots);
    Equipment->OnChanged.AddUniqueDynamic(this, &AObolonCharacter::WeighLoad);
    // Зоны попаданий — по настоящим костям фигуры, поэтому наклон, присед и бег сдвигают их вместе с телом.
    Combat->Body = [this](const FVector& A, const FVector& B, float Radius, FHitResult& Hit) { return Figure && Figure->IsShown() && Combat->GetZones()->Trace(*Figure, A, B, Radius, Hit); };
    Wheel->OnTap.AddUObject(this, &AObolonCharacter::ToggleBag);
    FObolonGrips::Read();
    Super::BeginPlay(); // здесь арсенал достаёт первое оружие
    EyeZ = BaseEyeHeight;
    LookFOV.Set(BaseFOV);
    // Тот же человек, что в седле: класс фигуры, модель и расчёт костей общие, экземпляр свой.
    Figure = NewObject<UObolonRiderFigure>(this);
    Figure->SetupAttachment(GetCapsuleComponent());
    Figure->RegisterComponent();
    Figure->Build(GetModel());
    Figure->Learn(Motion->Get(EObolonMotion::Roll)); // клипы и фигура появляются в любом порядке
    Figure->bHideByBody = true;
    Figure->HideNear = HideNear;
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
    E->BindAction(JumpA, ETriggerEvent::Started, this, &AObolonCharacter::JumpOn);
    E->BindAction(JumpA, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

    auto Hold = [&](UInputAction* A, void (AObolonCharacter::*On)(), void (AObolonCharacter::*Off)())
    {
        E->BindAction(A, ETriggerEvent::Started, this, On);
        E->BindAction(A, ETriggerEvent::Completed, this, Off);
    };
    Hold(Button(TEXT("IA_Sprint"), {EKeys::LeftShift}), &AObolonCharacter::SprintOn, &AObolonCharacter::SprintOff);
    Hold(Button(TEXT("IA_Stroll"), {EKeys::LeftAlt}), &AObolonCharacter::StrollOn, &AObolonCharacter::StrollOff);
    Hold(Button(TEXT("IA_Crouch"), {EKeys::C, EKeys::LeftControl}), &AObolonCharacter::CrouchOn, &AObolonCharacter::CrouchOff);
    Hold(Button(TEXT("IA_Fire"), {EKeys::LeftMouseButton}), &AObolonCharacter::FireOn, &AObolonCharacter::FireOff);
    Hold(Button(TEXT("IA_Aim"), {EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger}), &AObolonCharacter::AimOn, &AObolonCharacter::AimOff);
    E->BindAction(Button(TEXT("IA_Reload"), {EKeys::R}), ETriggerEvent::Started, this, &AObolonCharacter::Reload);
    E->BindAction(Button(TEXT("IA_NextWeapon"), {EKeys::MouseScrollDown}), ETriggerEvent::Started, this, &AObolonCharacter::Cycle, 1);
    E->BindAction(Button(TEXT("IA_LastWeapon"), {EKeys::Q}), ETriggerEvent::Started, this, &AObolonCharacter::SwapLast);
    // V: сигарета есть — бросок, нет — лечение, как раньше. H лечит всегда.
    UInputAction* ThrowA = Button(TEXT("IA_ThrowCigarette"), {EKeys::V});
    Hold(ThrowA, &AObolonCharacter::ThrowOn, &AObolonCharacter::ThrowOff);
    E->BindAction(ThrowA, ETriggerEvent::Canceled, this, &AObolonCharacter::ThrowOff);
    E->BindAction(Button(TEXT("IA_Heal"), {EKeys::H}), ETriggerEvent::Started, this, &AObolonCharacter::Heal);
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
    // X: второе действие предмета под прицелом, а когда такого нет — затяжка.
    UInputAction* OtherA = Keyed(TEXT("IA_AlternateInteraction"), Hands.AlternateKeys);
    Hold(OtherA, &AObolonCharacter::UseOther, &AObolonCharacter::PuffOff);
    E->BindAction(OtherA, ETriggerEvent::Canceled, this, &AObolonCharacter::PuffOff);
    E->BindAction(Button(TEXT("IA_CardDown"), {EKeys::Gamepad_DPad_Down}), ETriggerEvent::Started, this, &AObolonCharacter::CardStep, 1);
    E->BindAction(Button(TEXT("IA_CardUp"), {EKeys::Gamepad_DPad_Up}), ETriggerEvent::Started, this, &AObolonCharacter::CardStep, -1);
    E->BindAction(Button(TEXT("IA_Whistle"), {EKeys::U}), ETriggerEvent::Started, this, &AObolonCharacter::Whistle);
    E->BindAction(Button(TEXT("IA_Torch"), {EKeys::F}), ETriggerEvent::Started, this, &AObolonCharacter::ToggleTorch);
    E->BindAction(Button(TEXT("IA_Inspect"), {EKeys::I}), ETriggerEvent::Started, this, &AObolonCharacter::ObolonInspect);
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
    if (Roll->IsActive() || Slide->IsActive()) return; // направление уже выбрано, нажатое пригодится на выходе
    // Куда смотрит камера, туда и вперёд, с первого же кадра. Смещение осмотра уже внутри GetViewRotation(), наклон не нужен.
    const FQuat View = FRotator(0, GetViewRotation().Yaw, 0).Quaternion();
    AddMovementInput(View.GetForwardVector(), MoveInput.Y);
    AddMovementInput(View.GetRightVector(), MoveInput.X + (MoveInput.IsZero() ? 0 : Drunk->GetDrift())); // пьяного ведёт вбок
    // Обратно на ходу: скорость уходит за полторы десятых секунды, а не за пять кадров, и нога успевает упереться. Капсула двигается раньше Tick, поэтому — здесь.
    UCharacterMovementComponent* M = GetCharacterMovement();
    M->GroundFriction = FMath::Lerp(8.f, BackFriction, FMath::SmoothStep(.1f, .8f, -float(GetWish() | M->Velocity.GetSafeNormal2D())));
}

FVector AObolonCharacter::GetWish() const
{
    return MoveInput.IsZero() ? FVector::ZeroVector : FRotator(0, GetViewRotation().Yaw, 0).RotateVector(FVector(MoveInput.Y, MoveInput.X, 0)).GetSafeNormal();
}

// Сейчас нельзя — нажатие ждёт приземления или конца действия, но недолго.
void AObolonCharacter::JumpOn()
{
    StopLean();
    Smoking->Interrupt();
    if (IsActing() || Slide->IsActive() || GetCharacterMovement()->IsFalling()) JumpAskedAt = GetWorld()->GetTimeSeconds();
    else StartJump(false);
}

bool AObolonCharacter::AsksJump() const { return GetWorld()->GetTimeSeconds() - JumpAskedAt <= JumpBuffer * 2; }

// Залезает туда, куда идёт, а стоя — куда повёрнут. Края нет — обычный прыжок.
void AObolonCharacter::StartJump(bool bMoved)
{
    JumpAskedAt = -10;
    if (!Mantle->TryStart(WantsMove() ? GetWish() : GetActorForwardVector(), bMoved)) Jump();
}

// В полёте C просит кувырок на приземлении и ничего больше: ноги не поджимает. На полном спринте — подкат, иначе присед.
void AObolonCharacter::CrouchOn()
{
    StopLean();
    bWantsLow = true;
    if (IsActing() || !Mount->IsOnFoot()) return;
    if (GetCharacterMovement()->IsFalling()) Roll->Ask();
    else if (Slide->TryStart()) PlayStep(.6f);
    else Crouch();
}

void AObolonCharacter::UnCrouch(bool bClientSimulation)
{
    if (bIsCrouched && GetCharacterMovement()->IsFalling()) GetCharacterMovement()->bCrouchMaintainsBaseLocation = true;
    Super::UnCrouch(bClientSimulation);
}

void AObolonCharacter::CrouchOff()
{
    bWantsLow = false;
    if (!Roll->IsActive() && !Slide->IsActive()) UnCrouch(); // кувырок и подкат сами решат, встать ли
}

bool AObolonCharacter::HoldsThing() const
{
    const UObolonWeapon* W = Arsenal->GetHandWeapon();
    return IsGunShown() && W && W->WeaponCategory != EObolonWeaponCategory::Fists;
}

bool AObolonCharacter::IsActing() const { return Mantle->IsActive() || Roll->IsActive(); }

void AObolonCharacter::EndAction()
{
    // Во время действия ждать можно чуть дольше: конец игроку не так очевиден, как касание земли.
    if (AsksJump()) bJumpNow = true;
    else if (bWantsLow && !bIsCrouched && !GetCharacterMovement()->IsFalling()) Crouch();
    JumpAskedAt = -10;
}

bool AObolonCharacter::IsFacingLook() const { return TurnsWithLook() || (Arsenal->GetWeapon() && !bWantsSprint && Arsenal->GetTimeSinceShot() < FaceAfterShot); }

void AObolonCharacter::OnMovementModeChanged(EMovementMode Was, uint8 WasCustom)
{
    Super::OnMovementModeChanged(Was, WasCustom);
    if (Mantle && GetCharacterMovement()->IsFalling()) Mantle->SetTakeoff(GetFeet().Z);
}

// В воздухе край ловится сам, пока игрок держит на него. На земле выполняется прыжок, нажатый чуть раньше касания.
void AObolonCharacter::UpdateAir()
{
    if (!Mount->IsOnFoot()) { bJumpNow = false; return; }
    if (GetCharacterMovement()->IsFalling())
    {
        if (!IsActing()) UnCrouch(); // приседа в полёте нет, даже если герой сошёл с края пригнувшись
        if (WantsMove() && !IsActing()) Mantle->TryCatch(GetWish());
    }
    else if (bJumpNow && !IsActing())
    {
        ++Buffered;
        StartJump(true);
    }
    bJumpNow = false;
}

void AObolonCharacter::ShowState() const
{
    const UCharacterMovementComponent* M = GetCharacterMovement();
    static const TCHAR* Climbs[] = {TEXT("-"), TEXT("низкий"), TEXT("средний"), TEXT("высокий"), TEXT("прыжком")};
    const double Now = GetWorld()->GetTimeSeconds();
    const FString Text = FString::Printf(TEXT("%s, %s%s  %.0f из %.0f см/с  взгляд-тело %.0f°\nподъём: %s %.2f  кувырок: %s %.2f  подкат: %s %.2f\nпрыжок заранее: %s  кувырок заказан: %s\nне полез: %s; не кувыркнулся: %s; без подката: %s"),
        M->IsFalling() ? TEXT("в воздухе") : bIsCrouched ? TEXT("присед") : bSprinting ? TEXT("спринт") : bWantsStroll ? TEXT("шаг") : TEXT("бег"), IsFacingLook() ? TEXT("по взгляду") : TEXT("по ходу"),
        GetController() && GetController()->IsMoveInputIgnored() ? TEXT(", ввод закрыт") : TEXT(""), GetVelocity().Size2D(), M->GetMaxSpeed(), Look.Offset,
        Mantle->IsActive() ? Climbs[int32(Mantle->GetKind())] : TEXT("-"), Mantle->GetTime(), Roll->IsActive() ? TEXT("да") : TEXT("-"), Roll->GetTime(), Slide->IsActive() ? TEXT("да") : TEXT("-"), Slide->GetTime(),
        Now - JumpAskedAt < JumpBuffer ? TEXT("ждёт") : TEXT("-"), Roll->IsAsked() ? TEXT("да") : TEXT("-"), Mantle->GetRefusal(), Roll->GetRefusal(), Slide->GetRefusal());
    GEngine->AddOnScreenDebugMessage(uint64(GetUniqueID()), 0, FColor::Yellow, Text);
}

void AObolonCharacter::LookAround(const FInputActionValue& Value)
{
    if (Wheel->IsOpen()) { Wheel->Point(Value.Get<FVector2D>()); return; } // камера стоит, мышь выбирает сектор
    const FVector2D V = Value.Get<FVector2D>() * LookSensitivity * FMath::Min(1.f, Camera->FieldOfView / BaseFOV);
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (PC && Inspect.IsOn())
    {
        // Рассматривает оружие: мышь чуть поводит глазами, а взгляд за спиной остаётся, каким был.
        const FRotator Was = PC->RotationInput;
        AddControllerPitchInput(-V.Y);
        AddControllerYawInput(V.X);
        PeekLook += FVector2D(PC->RotationInput.Yaw - Was.Yaw, PC->RotationInput.Pitch - Was.Pitch);
        PeekLook *= FMath::Min(1., UObolonInspectSettings::Get().Look / FMath::Max(PeekLook.Size(), .001));
        PC->RotationInput = Was;
        return;
    }
    AddControllerPitchInput(-V.Y);
    // С прицелом тело поворачивается вместе со взглядом. Иначе мышь ведёт камеру, а тело на ходу догоняет её само (UpdateLook).
    if (!PC || !Mount->IsOnFoot() || TurnsWithLook()) { AddControllerYawInput(V.X); return; }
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
        Equipment->UseBag(Player->Inventory);
        ShowThrowables();
        Motion->Load();
        if (Figure) Figure->Learn(Motion->Get(EObolonMotion::Roll));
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
    StopInspect(true);
    Interaction->StopInteraction();
    Wheel->Close(false);
    Smoking->EndPuff();
    Smoking->CancelCigaretteThrow();
    MoveInput = FVector2D::ZeroVector;
    bWantsSprint = bSprinting = bWantsStroll = bWantsLow = bJumpNow = false;
    JumpAskedAt = -10;
    Roll->Forget();
    ReleaseFire();
    StopJumping();
}

void AObolonCharacter::ReleaseFire()
{
    Throwing->Cancel();
    Melee->Cancel();
    bFirePending = bMeleeOff = false;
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
void AObolonCharacter::UseOn() { if (Interaction->IsCardOpen()) Interaction->PickCard(); else if (!Wheel->IsOpen()) { if (Caring.IsValid()) Caring->StopCare(); Medicine->Cancel(); Smoking->Interrupt(); Smoking->CancelCigaretteThrow(); Interaction->StartInteraction(); } }
void AObolonCharacter::UseOff() { Interaction->StopInteraction(); }
void AObolonCharacter::UseCancel() { if (Wheel->IsOpen()) { Wheel->Close(false); return; } Medicine->Cancel(); Throwing->Cancel(); Smoking->Interrupt(); Smoking->CancelCigaretteThrow(); Interaction->CancelInteraction(EObolonInteractionCancel::OtherAction); }
void AObolonCharacter::UseOther() { if (!Interaction->StartAlternate() && !Wheel->IsOpen()) Smoking->StartPuff(); }
void AObolonCharacter::PuffOff() { Smoking->EndPuff(); }

void AObolonCharacter::ToggleTorch()
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (P && !P->Inventory->Has(TEXT("Flashlight"))) { P->Say(FText::FromString(TEXT("Фонарика нет"))); return; }
    Torch->SetVisibility(!Torch->IsVisible());
    ObolonState::Play(this, TEXT("Switch"), .3f);
}
bool AObolonCharacter::HasTorchOn() const { return Torch->IsVisible(); }

// Шаг: материал под ногами задан у предметов помещений (ObolonInt::Surface). Земля города — бетон и асфальт.
void AObolonCharacter::PlayStep(float Volume, const FVector* At)
{
    if (!At) ++Steps;
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonStep"), false, this);
    Q.bReturnPhysicalMaterial = true;
    const FVector L = GetActorLocation();
    const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Spot = At ? *At : L - FVector(0, 0, Half);
    GetWorld()->LineTraceSingleByChannel(Hit, At ? Spot + FVector(0, 0, 20) : L, Spot - FVector(0, 0, 30), ECC_Pawn, Q);
    static const TCHAR* Names[] = {TEXT("Concrete"), TEXT("Concrete"), TEXT("Wood"), TEXT("Metal"), TEXT("Tile"), TEXT("Glass"), TEXT("Linoleum"), TEXT("Carpet"), TEXT("Debris")};
    const UPhysicalMaterial* PM = Hit.PhysMaterial.Get();
    const int32 Code = PM ? FMath::Clamp(int32(PM->SurfaceType), 0, int32(UE_ARRAY_COUNT(Names)) - 1) : 0;
    if (!At)
    {
        StepSurface = Names[Code];
        Stealth->Step(StepSurface);
    }
    if (GetNetMode() == NM_DedicatedServer) return;
    if (USoundBase* S = ObolonState::Sound(FString::Printf(TEXT("Step%s%d"), Names[Code], (At ? FMath::Rand() : Steps) % 3 + 1)))
        if (AObolonFx* Fx = AObolonFx::Get(this)) Fx->Play(S, Spot, Volume);
}

// ---------------------------------------------------------------- Кадр

void AObolonCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    if (bDying || bLimp)
    {
        // Оружие остаётся в руке: тело падает по физике, кость кисти известна.
        FTransform Hand;
        if (bGunShown && Figure && Figure->FindBone(TEXT("hand_r"), Hand)) Gun->SetWorldTransform(DeadGrip * Hand);
        return;
    }
    UpdateAir();
    UpdateReach();
    UpdateLook(Dt);
    UpdateSprint(Dt);
    UpdateCamera(Dt);
    UpdateGun(Dt);
    UpdateLean(Dt);
    if (IsPlayerControlled()) UpdateCloth(Dt);
    if (Caring.IsValid()) Caring->TickHero(this, Dt);
    else if (bCaring) SetCaring(nullptr); // лошадь выгружена вместе с ячейкой
    if (const int32 Debug = CVarObolonMoveDebug.GetValueOnGameThread(); Debug && IsPlayerControlled())
    {
        ShowState();
        if (Debug > 1) Mantle->Draw();
    }
}

// Прицел и огонь важнее движения, движение важнее осмотра. Доворот переносит угол из Offset в курс тела, поэтому взгляд в мире стоит на месте.
void AObolonCharacter::UpdateLook(float Dt)
{
    AController* C = GetController();
    bTurning = false;
    if (!C || !Mount->IsOnFoot()) return; // верхом камерой управляет UObolonMountComponent
    FRotator R = C->GetControlRotation();
    const double Pitch = FRotator::NormalizeAxis(R.Pitch), Fits = FMath::Clamp(Pitch, double(CameraArm->MinPitch), double(CameraArm->MaxPitch));
    const bool bAims = TurnsWithLook(), bSlides = Slide->IsActive(), bWalks = bSlides || (WantsMove() && !C->IsMoveInputIgnored() && !IsActing()), bAir = GetCharacterMovement()->IsFalling();
    const bool bFaces = !bAims && !bWalks && !IsActing() && LeanIn < .2f && GetWorld()->GetTimeSeconds() <= FaceUntil; // к предмету, который сейчас возьмёт
    // По ходу: лицом туда, куда нажато. Мечется влево-вправо — не вертится, а переступает приставным шагом.
    if (bFaces) Look.Goal = FMath::FindDeltaAngleDegrees(FaceYaw, float(GetViewRotation().Yaw));
    else if (bAims || IsFacingLook()) Look.Goal = 0;
    else if (bSlides) Look.Goal = FMath::FindDeltaAngleDegrees(float(Slide->GetWay().Rotation().Yaw), float(GetViewRotation().Yaw));
    else if (bWalks) Look.Goal = -FMath::RadiansToDegrees(FMath::Atan2(float(MoveInput.X), float(MoveInput.Y)));
    const float Calm = 1 - .75f * Walk.GetCarriage().Shuffle;
    const float Turn = bAims ? Look.Align(Dt, AimTurnRate, AimTurnSpeed) : bWalks || bFaces ? Look.Follow(Dt, bAir ? AirTurnRate : MoveTurnRate, (bAir ? AirTurnSpeed : MoveTurnSpeed) * Calm) : IsActing() || Inspect.IsOn() || CameraArm->IsPeeking() ? 0 : Look.Settle(Dt);
    bTurning = bAims || bWalks || bFaces;
    if (Turn != 0 || Pitch != Fits)
    {
        R.Pitch = Fits;
        R.Yaw += Turn;
        C->SetControlRotation(R);
        FaceRotation(R, Dt); // тело — в этом же кадре, вместе с камерой
    }
    if (!bFirePending || FMath::Abs(Look.Offset) > FireAngle || Smoking->HoldsFire()) return;
    // Довернулся. Короткий щелчок не теряется: спуск нажат и сразу отпущен.
    bFirePending = false;
    Arsenal->SetTrigger(true);
    if (!bFireHeld) Arsenal->SetTrigger(false);
}

void AObolonCharacter::UpdateCloth(float Dt)
{
    UObolonRiderFigure* On = Equipment->GetFigure();
    if (!On || !On->Cloth.IsOn()) return;
    const UObolonWind& W = UObolonWind::Get();
    FObolonCloth& Cloth = On->Cloth;
    const EObolonSeat Seat = Equipment->GetSeat();
    if ((OpenWait -= Dt) <= 0)
    {
        OpenWait = .2f;
        Cloth.Open = Seat == EObolonSeat::Car ? 0 : W.Open(GetWorld(), GetActorLocation(), true);
    }
    Cloth.bSeated = Seat == EObolonSeat::Horse;
    Cloth.KeepHair = Equipment->CoversHair() ? W.HairUnderHat : 1;
    float Keep = Equipment->HasCape() ? W.CoatUnderCape : 1;
    if (Equipment->GetShown(EObolonWeaponPlace::Primary) || Equipment->GetShown(EObolonWeaponPlace::Secondary)) Keep *= W.CoatByGun;
    if (Roll->IsActive() || Slide->IsActive() || Mantle->IsActive() || Seat == EObolonSeat::Car) Keep *= W.CoatInStunt;
    Cloth.KeepCoat = Keep;
    // В окне снаряжения и на снимках герой стоит спокойно.
    static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("ObolonArmsShots")) || FParse::Param(FCommandLine::Get(), TEXT("ObolonRiderShots"));
    const AObolonPlayer* P = Cast<AObolonPlayer>(GetController());
    Cloth.bCalm = (bShots && !bWindyShot) || (P && P->IsPanelOpen());
    // Взрыв толкает волной сам, FeelBlast; остальное — от места удара.
    if (const FObolonDamageReport& R = Combat->GetLast(); R.Time > PushedAt)
    {
        PushedAt = R.Time;
        if (R.Kind != EObolonDamageKind::Blast && R.Direction != FVector::ZeroVector) Cloth.Push(R.Direction.GetSafeNormal() * W.HitPush * .4, R.Direction.GetSafeNormal() * W.HitPush * W.Coat.Jerk * 2);
    }
    // Поправляет волосы: пряди идут за рукой назад и потом ложатся на место.
    if (const FVector Comb = Fidget.Comb(); !Comb.IsNearlyZero(.01)) Cloth.Push(GetActorRotation().RotateVector(Comb) * (FMath::Square(UE_TWO_PI * W.Hair.Beat) * UObolonIdle::Get().HairPush * Dt), FVector::ZeroVector);
}

void AObolonCharacter::FeelBlast(const FVector& At, float Radius)
{
    UObolonRiderFigure* On = Equipment->GetFigure();
    const FVector Way = GetActorLocation() - At;
    const float Part = 1 - FMath::SmoothStep(.3f, 2.2f, float(Way.Size()) / FMath::Max(1.f, Radius));
    if (!On || !On->Cloth.IsOn() || Part <= 0) return;
    const UObolonWind& W = UObolonWind::Get();
    const FVector Push = Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector) * (W.BlastPush * Part);
    On->Cloth.Push(Push * .4, Push * W.Coat.Jerk);
}

void AObolonCharacter::UpdateSprint(float Dt)
{
    UCharacterMovementComponent* M = GetCharacterMovement();
    const bool bGround = M->IsMovingOnGround();
    const bool bCard = Interaction->IsCardOpen(); // с открытой панелью — только шагом
    const bool bCan = bWantsSprint && !bCard && Stats->CanSprint() && WantsMove() && !bIsCrouched && !Arsenal->WantsAim() && !WantsFire() && !Melee->IsStriking() && !Throwing->IsAiming() && !Medicine->IsBusy() && !Effects->IsStunned() && !Smoking->IsLighting() && !Smoking->WantsFacing();
    // В воздухе бег можно сохранить или отпустить, но не начать.
    if (!bCan) bSprinting = false;
    else if (!bSprinting && bGround) bSprinting = Stats->GetStamina() >= SprintMinStamina;

    if (bSprinting && bGround && !Stats->SpendStamina(SprintCost * Dt))
    {
        bSprinting = false;
        bWantsSprint = false; // выдохся: нужно отпустить и снова нажать Shift
    }
    // Раны и броня замедляют всё, тяжёлое оружие — только бег.
    float Scale = Effects->GetMoveScale() * Equipment->GetMoveScale() * Stats->GetCarrySpeed();
    if (Medicine->IsBusy()) Scale *= Medicine->MoveScale;
    if (Smoking->IsLighting()) Scale *= Smoking->MoveScale;
    Scale *= Drunk->GetMoveScale();
    if (Effects->IsStunned()) Scale *= .35f;
    const float Heavy = Arsenal->GetHandWeapon() ? 1 - .02f * FMath::Max(0.f, Arsenal->GetRuntime().Weight - 4) : 1;
    if (Roll->IsActive() || Slide->IsActive() || ((Roll->IsRising() || Slide->IsRising()) && bIsCrouched && !bWantsLow)) return; // скоростью управляют кувырок и подкат
    M->MaxWalkSpeed = Scale * (bSprinting ? SprintSpeed * Heavy : Arsenal->IsAiming() ? Arsenal->GetRuntime().AimSpeed : Melee->IsBlocking() || Throwing->IsAiming() ? WalkSpeed * .7f : bWantsStroll || bCard ? StrollSpeed : WalkSpeed);
    M->MaxWalkSpeedCrouched = Scale * CrouchSpeed;
}

void AObolonCharacter::UpdateCamera(float Dt)
{
    const float Aim = FMath::SmoothStep(0.f, 1.f, Arsenal->GetAimAlpha());
    LookFOV.Step(bSprinting || (bWantsSprint && (IsActing() || Slide->IsActive())) ? SprintFOV : BaseFOV, Dt, 9);
    const float Usual = Arsenal->IsGun() ? FMath::Lerp(LookFOV.At, Arsenal->GetRuntime().AimFOV, Aim) : LookFOV.At;
    Camera->SetFieldOfView(FMath::Lerp(Usual, UObolonInspectSettings::Get().FOV, FMath::SmoothStep(0.f, 1.f, CameraArm->GetPeek())));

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
    // Просят сразу два действия: первым — прыжок, потом кувырок, иначе мягкое приземление. Второе нажатие при этом гаснет.
    if (GetWorld()->GetTimeSeconds() - JumpAskedAt <= JumpBuffer) { bJumpNow = true; Roll->Forget(); }
    else if (!Roll->TryStart(GetVelocity()) && bWantsLow && !bIsCrouched) Crouch();
    JumpAskedAt = -10;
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
    FaceUntil = -10;
    C->SetControlRotation(R);
    FaceRotation(R);
}

void AObolonCharacter::ResetView(bool bKeepCamera)
{
    Walk.Reset();
    bFirePending = bTurning = false;
    FaceUntil = -10;
    if (bReachWaits) { bReachWaits = false; ReachAt = -10; }
    if (bKeepCamera) return;
    Look.Reset();
    CameraArm->Snap();
}

void AObolonCharacter::ViewFrom(float Yaw)
{
    Look.Reset();
    Look.Orbit(FMath::FindDeltaAngleDegrees(float(GetControlRotation().Yaw), Yaw));
}

void AObolonCharacter::TurnBody(float Degrees)
{
    AController* C = GetController();
    if (!C || Degrees == 0) return;
    FRotator R = C->GetControlRotation();
    R.Yaw += Degrees;
    C->SetControlRotation(R);
    FaceRotation(R);
    Look.Orbit(-Degrees);
}

void AObolonCharacter::ViewBack(float Dt) { Look.Return(Dt, CameraArm->ReturnTime); }

bool AObolonCharacter::WantsFire() const { return bFirePending || Arsenal->IsTriggerDown(); }
// После выстрела герой ещё мгновение смотрит туда, куда стрелял.
bool AObolonCharacter::GunUp() const { return Arsenal->GetWeapon() && !Wheel->IsOpen() && (Melee->IsStriking() || Throwing->IsAiming() || Throwing->IsTossing() || Arsenal->WantsAim() || WantsFire() || Arsenal->GetTimeSinceShot() < .35f); }
bool AObolonCharacter::TurnsWithLook() const { return GunUp() || (Smoking->WantsFacing() && !bLeaning); }
bool AObolonCharacter::IsFreeLook() const { return Mount->IsOnFoot() && MoveInput.IsZero() && !TurnsWithLook() && !IsActing() && !Slide->IsActive(); }

// ---------------------------------------------------------------- Тело

FVector AObolonCharacter::GetFeet() const { return GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

float AObolonCharacter::GetLandingTime() const
{
    const UCharacterMovementComponent* M = GetCharacterMovement();
    FVector V = GetVelocity(), At = GetFeet() + FVector(0, 0, 24);
    if (!M->IsFalling() || V.Z > 60) return 10;
    const FCollisionQueryParams Q(TEXT("ObolonLanding"), false, this);
    constexpr float Part = .12f;
    for (int32 I = 0; I < 3; ++I)
    {
        const FVector Next = At + V * Part + FVector(0, 0, .5f * M->GetGravityZ() * Part * Part);
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit, At, Next, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(20), Q)) return Hit.ImpactNormal.Z >= M->GetWalkableFloorZ() ? Part * (I + Hit.Time) : 10;
        V.Z += M->GetGravityZ() * Part;
        At = Next;
    }
    return 10;
}

float AObolonCharacter::GetHalt() const
{
    // Так тормозит CharacterMovement: трение растёт со скоростью, к нему — постоянное торможение.
    const UCharacterMovementComponent* M = GetCharacterMovement();
    const float V = GetVelocity().Size2D(), Rub = M->BrakingFriction * M->BrakingFrictionFactor, Brake = FMath::Max(1.f, M->BrakingDecelerationWalking);
    return Rub > .01f ? (V - Brake / Rub * FMath::Loge(1 + Rub * V / Brake)) / Rub : V * V / (2 * Brake);
}

void AObolonCharacter::ShowBody(const UObolonRiderFigure* From)
{
    if (!Figure) return;
    Walk.Reset();
    Figure->Show(this, [this](FObolonRiderPose& P) { return PoseBody(P); }, From);
    DressBody();
}

void AObolonCharacter::TakeFeet()
{
    if (Figure && Figure->IsShown() && Figure->IsSkinned()) for (int32 S = 0; S < 2; ++S) Walk.Adopt(S, Figure->GetSole(S), Figure->GetSoleSpeed(S));
}

void AObolonCharacter::DressBody()
{
    UObolonRiderFigure* On = Figure;
    EObolonSeat Seat = EObolonSeat::Foot;
    if (Figure && !Figure->IsShown())
        if (const IObolonMountable* Ride = Cast<IObolonMountable>(Mount->GetMount())) if (UObolonRiderFigure* F = Ride->GetSeat()->GetFigure())
        {
            On = F;
            Seat = Ride->GetKind() == EObolonMountKind::Horse ? EObolonSeat::Horse : Ride->GetKind() == EObolonMountKind::Scooter ? EObolonSeat::Scooter : EObolonSeat::Car;
        }
    Equipment->Dress(On, Seat);
}

void AObolonCharacter::SpareBody()
{
    if (Figure) { Figure->bThrift = true; Figure->Tow = Gun; }
    for (USceneComponent* C : {static_cast<USceneComponent*>(CameraArm.Get()), static_cast<USceneComponent*>(Gun.Get())})
    {
        C->SetUsingAbsoluteLocation(true);
        C->SetUsingAbsoluteRotation(true);
        C->SetUsingAbsoluteScale(true);
    }
}

void AObolonCharacter::HideBody()
{
    if (Figure) Figure->Hide();
    ShowGun(false);
}

// Фигура спрашивает позу в конце кадра: капсула, взгляд и оружие уже на своих местах.
bool AObolonCharacter::PoseBody(FObolonRiderPose& P)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObPoseSource);
    if (IsHidden()) { ShowGun(false); return false; }
    if (Drunk->PoseDown(P)) return true;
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
        F.bGround = !M->IsFalling() && !Mantle->IsHanging();
        F.bCrouch = bIsCrouched;
        F.bSlide = Slide->IsActive();
        F.bRoll = Roll->IsActive();
        F.SlideWay = Slide->GetWay();
        F.SlideUp = Slide->GetSlope();
        F.SlideAhead = Slide->GetAhead();
        F.Landing = GetLandingTime();
        F.bGo = WantsMove() || !IsPlayerControlled(); // охранника ведёт путь, а не кнопки
        F.Halt = F.bGo ? 10000 : GetHalt();
        F.bReverse = WantsMove() && !IsActing() && (GetWish() | F.Velocity.GetSafeNormal2D()) < -.3;
        F.Low = Mount->GetRecover();
        F.Melt = Figure && Figure->Clip.Motion && Figure->Clip.bSteps ? FMath::Clamp(Figure->Clip.Weight, 0.f, 1.f) : 0;
        F.bEasyArms = IsPistol(Arsenal->GetHandWeapon());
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
        if (Walk.TakeSteps() > 0 && M->IsMovingOnGround() && !IsActing() && !Slide->IsActive()) PlayStep(bIsCrouched ? .18f : bSprinting ? .6f : .38f);
        WalkFeet = Feet;
    }
    P = WalkPose;
    if (bSamePose) for (FVector* Point : {&P.Hips, &P.HandLeft, &P.HandRight, &P.FootLeft, &P.FootRight}) *Point += Feet - WalkFeet;
    const float Yaw = GetActorRotation().Yaw;
    if (FreeArms < 1)
    {
        // Руки заняты оружием, но грудь качается в шаг по записи, а не по синусу. Таз остаётся за ногами, поэтому его поворот возвращается. Целится — плечо стоит.
        float Part = 0;
        const FRotator Sway = Motion->Sway(Walk, Part);
        Part *= (1 - FMath::SmoothStep(0.f, .6f, GunReady)) * (1 - FreeArms);
        const float Turns = (float(Sway.Yaw) - Walk.GetCarriage().Chest) * Part, Rolls = float(Sway.Roll) * Part;
        P.Body.Yaw += Turns;
        P.Twist -= Turns;
        P.Body.Roll += Rolls;
        P.Tilt -= Rolls;
        P.Body.Pitch += float(Sway.Pitch) * Part;
    }
    if (const UObolonWeapon* W = Arsenal->GetHandWeapon(); W && Arsenal->GetWeapon())
    {
        const bool bPistol = IsPistol(W);
        const ObolonRider::FCarry C = GetCarry();
        Held = ObolonRider::Carry(P, C);
        if (Inspect.IsOn() && Figure) Inspect.Pose(P, Held, Feet, Yaw, *Gun, C, Figure->GetRig());
        GunAt = bPistol ? Held.Gun.GetRelativeTransform(FTransform(P.HandTurnRight.Quaternion() * ObolonRider::GripTurn().Inverse(), P.HandRight)) : FTransform::Identity;
        if (bPistol && GunBack > 0)
        {
            if (!bSamePose) GunBack = FMath::Max(0.f, GunBack - PoseDt);
            const float From = FMath::SmoothStep(0.f, 1.f, GunBack / GunBackTime);
            GunAt = FTransform(FQuat::Slerp(GunAt.GetRotation(), GunFrom.GetRotation(), From), FMath::Lerp(GunAt.GetLocation(), GunFrom.GetLocation(), double(From)));
        }
        // Чем заняты руки: сменилось — новое движение начинается оттуда, где они сейчас. За новым оружием рука доходит раньше, чем оно сойдёт с места.
        const bool bEquip = Arsenal->GetEquipLeft() > 0;
        const uint32 Doing = HashCombine(GetTypeHash(W) + GetTypeHash(Arsenal->GetHandItem().InstanceID), GetTypeHash(int32(Arsenal->IsReloading()) + 2 * (Inspect.IsOn() ? 4 : Trick) + 16 * int32(Arsenal->IsStowing())));
        if (!bSamePose && !Inspect.IsOn() && Settle.GetLeft() <= 0) InspectMelt = 0;
        // К новому оружию рука должна дойти раньше, чем начнёт снимать его с места (ObolonDraw.cpp).
        const bool bEmpty = W->WeaponCategory == EObolonWeaponCategory::Fists, bNew = Arsenal->GetEquipLeft() > 0 && !Arsenal->IsStowing();
        Settle.Apply(P, Yaw, Doing, bSamePose ? 0 : PoseDt * (bEquip ? Arsenal->GetHaste() : 1), bNew && C.bPlace ? FMath::Clamp(Arsenal->GetDrawTime() * .28f, .05f, .3f) : InspectMelt > 0 ? InspectMelt : .28f, !bEquip && (bPistol || bEmpty), &Held.Gun, bNew, bEquip && C.bPlace && (bNew || !C.bBack));
        GunFit = FTransform::Identity;
        if (Figure && Figure->IsHero())
        {
            Grips.Take(W);
            GunFit = Grips.Fit(P, Held, C, *Gun, Inspect.IsOn() ? &Inspect.GetShown() : nullptr, Figure->GetRig());
        }
    }
    else { Held = ObolonRider::FHeld(); Settle.Reset(); }
    if (LeanIn > 0)
    {
        // Край задан в мире, а герой к нему ещё идёт: руки едут вместе с ним.
        FTransform Edge = LeanEdge;
        Edge.AddToTranslation(FVector(FVector2D(GetFeet() - LeanSpot), 0));
        if (bSitting) ObolonRider::SitDown(P, Edge, GetWorld()->GetTimeSeconds(), LeanIn);
        else ObolonRider::LeanOver(P, Edge, GetWorld()->GetTimeSeconds(), LeanIn);
    }
    if (Medicine->IsDrinking()) Drunk->PoseDrink(P, Yaw, Medicine->GetLast(), Medicine->GetTime(), Medicine->GetFull(), Medicine->GetWeight(), bSamePose ? 0 : PoseDt);
    else if (Medicine->GetWeight() > 0) ObolonRider::Treat(P, Yaw, Medicine->GetTime(), Medicine->GetWeight());
    Smoking->Pose(P, Yaw, bSamePose ? 0 : PoseDt);
    if (Caring.IsValid()) Caring->Pose(P, Yaw);
    Drunk->Pose(P, Yaw);
    if (Figure && Fidget.IsShown()) Fidget.Pose(P, Yaw, Figure->GetRig());
    if (const double Part = (GetWorld()->GetTimeSeconds() - ReachAt) / ReachTime; Part > 0 && Part < 1) ObolonRider::Reach(P, ReachPoint, Yaw, FMath::Sin(float(Part) * PI), bLeftReach);
    if (const FVector Push = Combat->GetFlinch(); !Push.IsNearlyZero(.01))
    {
        ObolonRider::Flinch(P, Push);
        // Героя рука и нога не подводят: ему это мешало бы управлять. Остальные отвечают тем местом, куда попали.
        const EObolonHitZone Z = Combat->GetFlinchZone();
        const int32 Limb = Z == EObolonHitZone::LeftArm ? 0 : Z == EObolonHitZone::RightArm || Z == EObolonHitZone::Hands ? 1 : Z == EObolonHitZone::LeftLeg ? 2 : Z == EObolonHitZone::RightLeg || Z == EObolonHitZone::Feet ? 3 : Z == EObolonHitZone::Head ? 4 : -1;
        if (Limb >= 0 && !IsPlayerControlled()) ObolonRider::Wince(P, Limb, Yaw, FMath::Min(1.f, float(Push.Size2D()) * 1.4f));
    }

    // Свободные руки и корпус — из записанных движений. Лечится, тянется к предмету или дерётся — снова расчёт.
    if (!bSamePose && Figure)
    {
        const bool bReaches = GetWorld()->GetTimeSeconds() - ReachAt < ReachTime;
        const bool bFree = !HoldsThing() && !Inspect.IsOn() && !Caring.IsValid() && LeanIn <= 0 && !Interaction->IsInteracting() && !bReaches && Medicine->GetWeight() <= 0 && !Drunk->IsSeated() && !Drunk->IsTripping() && !Melee->IsStriking() && !Melee->IsBlocking() && Mount->GetRecover() <= 0 && Settle.GetLeft() <= 0 && Smoking->GetHands() <= 0 && Smoking->GetWall() <= 0 && !Fidget.IsShown();
        const bool bFetches = bAfterEmpty && Arsenal->GetEquipLeft() > 0; // пустая рука идёт за оружием к спине или к бедру
        FreeArms = FMath::FInterpConstantTo(FreeArms, bFree ? 1 - FMath::SmoothStep(0.f, .3f, GunReady) : 0, PoseDt, bFree ? 4 : bFetches ? 5 : Fidget.IsShown() ? 3 : 9);
        Motion->Mix(Walk, FMath::SmoothStep(0.f, 1.f, FreeArms), Figure->Mix);
        Figure->Free = Mantle->IsActive() ? FMath::Max(0.f, Figure->Free - PoseDt * 6) : FMath::SmoothStep(0.f, 1.f, FreeArms); // на краю руки держатся за него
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

// ---------------------------------------------------------------- Подоконник

void AObolonCharacter::LeanOn(const AObolonRail* Rail)
{
    if (!Rail || bLeaning || bDying || !Mount->IsOnFoot() || IsActing() || Slide->IsActive() || !GetCharacterMovement()->IsMovingOnGround()) return;
    if (bIsCrouched) CrouchOff();
    LeanEdge = Rail->GetEdge();
    const FVector Out = FRotator(0, LeanEdge.Rotator().Yaw, 0).Vector();
    const FVector Feet = GetFeet();
    LeanSpot = LeanEdge.GetLocation() - Out * Rail->GetStand();
    // Вдоль края встаёт там, где стоял, но не дальше ширины проёма.
    const FVector Along(-Out.Y, Out.X, 0);
    LeanSpot += Along * FMath::Clamp((Feet - LeanSpot) | Along, -double(Rail->GetHalf()), double(Rail->GetHalf()));
    LeanSpot.Z = Feet.Z;
    LeanEdge.SetLocation(LeanSpot + Out * Rail->GetStand() + FVector(0, 0, LeanEdge.GetLocation().Z - Feet.Z));
    bLeaning = true;
    LeanFar = float(FVector::Dist2D(Feet, LeanSpot));
    LeanWait = 0;
    bSitting = Rail->IsSeat();
    bLeanHeld = WantsMove();
    Arsenal->Stow(TEXT("Lean"));
}

void AObolonCharacter::StopLean()
{
    if (Caring.IsValid()) Caring->StopCare();
    if (!bLeaning) return;
    bLeaning = false;
    Arsenal->Unstow(TEXT("Lean"));
}

void AObolonCharacter::UpdateLean(float Dt)
{
    if (!bLeaning && LeanIn <= 0) return;
    if (bLeaning)
    {
        if (!WantsMove()) bLeanHeld = false;
        // Кнопка работает и с метра: сначала герой подходит, и пока он ближе, чем был, он не «ушёл». Не дошёл — значит, не пройти.
        const float Off = float(FVector::Dist2D(GetFeet(), LeanSpot));
        LeanFar = FMath::Min(LeanFar, Off);
        LeanWait = Off > LeanNear ? LeanWait + Dt : 0;
        const bool bAway = Off > FMath::Max(70.f, LeanFar + 30) || LeanWait > 2.5f || FMath::Abs(GetFeet().Z - LeanSpot.Z) > 40;
        if ((WantsMove() && !bLeanHeld) || bAway || !Mount->IsOnFoot() || IsActing() || bIsCrouched || Medicine->IsBusy() || Effects->IsStunned() || GetCharacterMovement()->IsFalling()) StopLean();
    }
    const FVector Left = FVector(FVector2D(LeanSpot - GetFeet()), 0);
    const bool bComes = bLeaning && Left.SizeSquared() > LeanNear * LeanNear;
    if (!bComes) LeanIn = FMath::FInterpConstantTo(LeanIn, bLeaning ? 1 : 0, Dt, bLeaning ? 2.2f : 3.4f);
    if (!bLeaning) return;
    if (bComes) AddMovementInput(Left.GetSafeNormal(), .35f); // шагом, а не скольжением
    else if (Left.SizeSquared() > .01) AddActorWorldOffset(Left.GetClampedToMaxSize(120 * Dt), true);
    const float Turn = FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw), float(LeanEdge.Rotator().Yaw));
    if (FMath::Abs(Turn) > .05f) TurnBody(FMath::Clamp(Turn, -260 * Dt, 260 * Dt));
}

bool AObolonCharacter::StepTo(const FVector& Spot, float Yaw, float Dt, float Near)
{
    const FVector Left = FVector(FVector2D(Spot - GetFeet()), 0);
    if (Left.SizeSquared() > LeanNear * LeanNear) AddMovementInput(Left.GetSafeNormal(), .35f);
    else if (Left.SizeSquared() > .01) AddActorWorldOffset(Left.GetClampedToMaxSize(120 * Dt), true);
    const float Turn = FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw), Yaw);
    if (FMath::Abs(Turn) > .05f) TurnBody(FMath::Clamp(Turn, -260 * Dt, 260 * Dt));
    return Left.SizeSquared() < Near * Near && FMath::Abs(Turn) < 25;
}

bool AObolonCharacter::FaceTo(const FVector& Point, float Limit)
{
    const AController* C = GetController();
    const FVector To = Point - GetActorLocation();
    if (!C || !IsPlayerControlled() || bDying || !Mount->IsOnFoot() || To.SizeSquared2D() < 12 * 12) return true;
    if (IsActing() || Slide->IsActive() || (WantsMove() && !C->IsMoveInputIgnored())) return true;
    const double Now = GetWorld()->GetTimeSeconds();
    const float Yaw = float(To.Rotation().Yaw), Off = FMath::Abs(FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw), Yaw));
    // Начал поворачиваться — доворачивается до конца, а не до границы.
    if (Off > (Now <= FaceUntil ? 2 : Limit))
    {
        if (bLeaning || Caring.IsValid()) StopLean();
        FaceYaw = Yaw;
        FaceUntil = Now + .15 + GetWorld()->GetDeltaSeconds();
    }
    return Off <= Limit;
}

void AObolonCharacter::SetCaring(UObolonCare* To)
{
    if (To == Caring.Get() && bCaring == (To != nullptr)) return;
    if (To && !bCaring) { if (bIsCrouched) CrouchOff(); Arsenal->Stow(TEXT("Care")); }
    if (!To && bCaring) Arsenal->Unstow(TEXT("Care"));
    Caring = To;
    bCaring = To != nullptr;
}

void AObolonCharacter::Whistle()
{
    if (Wheel->IsOpen() || IsActing() || GetWorld()->GetTimeSeconds() - WhistledAt < 1.2) return;
    WhistledAt = GetWorld()->GetTimeSeconds();
    UObolonHorseMind::Whistle(this);
}

// ---------------------------------------------------------------- Оружие

// Стреляет, заряжает и считает разброс UObolonArsenal. Здесь только кнопки и то, как оружие выглядит в руках.
void AObolonCharacter::FireOn()
{
    if (Interaction->IsCardOpen()) { Interaction->PickCard(); return; }
    StopLean();
    if (Wheel->IsOpen() || IsActing()) return;
    Mantle->GiveBack();
    if (Medicine->IsBusy()) { Medicine->Cancel(); return; }
    // Огонь важнее сигареты: не прикуренная вернётся в пачку, не брошенная — в зубы. Сама она огню не мешает.
    Smoking->Interrupt();
    Smoking->CancelCigaretteThrow();
    if (Arsenal->IsMelee()) { bMeleeOff = false; Smoking->FreeHand(); Melee->Press(); return; }
    if (Arsenal->IsThrown()) { Throwing->Press(); return; }
    bFireHeld = true;
    // Камера смотрит герою в лицо или в бок: сначала разворот, потом выстрел (UpdateLook).
    if ((Arsenal->GetWeapon() && FMath::Abs(Look.Offset) > FireAngle) || Smoking->HoldsFire()) { bFirePending = true; return; }
    Arsenal->SetTrigger(true);
}
void AObolonCharacter::FireOff()
{
    bFireHeld = false;
    Arsenal->SetTrigger(false);
    // Удар ждёт, пока рука отнесёт сигарету к губам: четверть секунды.
    if (Arsenal->IsMelee() && Smoking->FreeHand() > 0) bMeleeOff = true;
    else Melee->Release();
    Throwing->Release();
}

bool AObolonCharacter::IsReaching() const { return GetWorld()->GetTimeSeconds() - ReachAt < ReachTime; }

void AObolonCharacter::HoldFireForThrow(bool bLongGun)
{
    if (!bLongGun || !bFireHeld || !Arsenal->IsTriggerDown()) return;
    Arsenal->SetTrigger(false);
    bFirePending = true; // огонь зажат: продолжит, как только рука вернётся на оружие
}

void AObolonCharacter::AimOn()
{
    StopLean();
    if (IsActing()) return;
    Mantle->GiveBack();
    if (Wheel->IsOpen()) { Wheel->Close(false); return; }
    if (Medicine->IsBusy()) { Medicine->Cancel(); return; }
    // Оружие убрано, рядом тихо, смотрит на предмет: вместо прицела — панель этого предмета.
    if (Interaction->OpenCard()) return;
    Smoking->Interrupt();
    Smoking->CancelCigaretteThrow();
    if (Arsenal->IsThrown()) { Throwing->Cancel(); return; }
    Arsenal->SetAim(true);
    Melee->SetBlock(true);
}

void AObolonCharacter::AimOff() { Interaction->CloseCard(); Arsenal->SetAim(false); Melee->SetBlock(false); }

void AObolonCharacter::Reload()
{
    StopLean();
    Smoking->Interrupt();
    Smoking->CancelCigaretteThrow();
    // С зарядом в руке та же клавиша — пульт.
    const UObolonWeapon* W = Arsenal->GetWeapon();
    if (W && W->IsThrown() && W->Throw.Effect == EObolonThrowEffect::Remote) Throwing->Detonate();
    else Arsenal->Reload();
}

// 1–4 — места на теле, 5 — граната или устройство, выбранное последним.
void AObolonCharacter::Pick(int32 Index)
{
    if (Interaction->IsCardOpen()) { Interaction->PickCard(Index); return; }
    StopLean();
    if (Wheel->IsOpen()) { Wheel->SetSector(Index); return; }
    Smoking->Interrupt();
    static const EObolonWeaponPlace Places[] = {EObolonWeaponPlace::Primary, EObolonWeaponPlace::Secondary, EObolonWeaponPlace::HolsterRight, EObolonWeaponPlace::Melee};
    if (Index < 4) { if (!Arsenal->EquipPlace(Places[Index]) && Index == 2) Arsenal->EquipPlace(EObolonWeaponPlace::HolsterLeft); }
    else if (UObolonWeapon* W = Wheel->GetThrowable()) Arsenal->EquipSpecial(W);
}

void AObolonCharacter::Cycle(int32 Step)
{
    if (Interaction->IsCardOpen()) { Interaction->MoveCard(Step); return; }
    StopLean();
    if (Wheel->IsOpen()) { Wheel->Scroll(Step); return; }
    Smoking->Interrupt();
    Arsenal->Cycle(Step);
}

void AObolonCharacter::SwapLast() { StopLean(); if (!Wheel->IsOpen()) { Smoking->Interrupt(); Arsenal->SwapLast(); } }
void AObolonCharacter::Heal() { StopLean(); if (Medicine->IsBusy()) Medicine->Cancel(); else if (!Wheel->IsOpen()) { Smoking->Interrupt(); Smoking->CancelCigaretteThrow(); Medicine->UseBest(); } }
// Бросать можно и с подоконника, и сидя: с места герой не сходит.
void AObolonCharacter::ThrowOn()
{
    if (Smoking->bIsSmoking && Smoking->HasCigarette()) Smoking->StartThrowAim();
    else if (!Smoking->IsLighting()) Heal();
}
void AObolonCharacter::ThrowOff() { Smoking->ReleaseCigaretteThrow(); }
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
    StopLean();
    FObolonWeaponInstance Item;
    if (!Arsenal->IsBlocked() && Arsenal->GetItemId().IsValid() && Arsenal->TakeInstance(Arsenal->GetItemId(), Item)) AObolonPickup::Drop(this, Item);
}

void AObolonCharacter::WheelOn()
{
    if (Interaction->IsInteracting() || Interaction->IsTurning()) Interaction->CancelInteraction(EObolonInteractionCancel::Menu); // руки заняты сумкой
    Wheel->Press();
}
void AObolonCharacter::WheelOff() { Wheel->Release(); }
void AObolonCharacter::ToggleBag() { if (AObolonPlayer* P = Cast<AObolonPlayer>(GetController())) P->ToggleInventory(); }

void AObolonCharacter::ReachCase(UObolonScabbard* At, const FGuid& Id)
{
    AtCase = At;
    CaseItem = Id;
}

void AObolonCharacter::ReachFor(const FVector& Point, float Seconds)
{
    ReachPoint = Point;
    ReachAt = ReachAsked = GetWorld()->GetTimeSeconds();
    ReachTime = FMath::Max(.1f, Seconds);
    bReachWaits = !FaceTo(Point);
    const UObolonWeapon* W = Arsenal->GetHandWeapon();
    bLeftReach = W && W->WeaponCategory != EObolonWeaponCategory::Fists;
}

// Рука и поворот к предмету. Стоит спиной — сначала лицом, потом рука: пока ждёт, движение не началось.
void AObolonCharacter::UpdateReach()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!IsPlayerControlled() || (!bReachWaits && Now - ReachAt >= ReachTime)) return;
    // Сел в седло или прошёл через вход: тянуться уже не к чему.
    if (!Mount->IsOnFoot() || FVector::DistSquared2D(ReachPoint, GetActorLocation()) > FMath::Square(400.)) { bReachWaits = false; ReachAt = -10; return; }
    const bool bFaced = FaceTo(ReachPoint);
    if (!bReachWaits) return;
    ReachAt = Now;
    bReachWaits = !bFaced && Now - ReachAsked < 1;
}

void AObolonCharacter::Used(AActor* Target, FName)
{
    if (!Target || !Mount->IsOnFoot()) return;
    // Туда же, куда смотрел и повернулся. Лавка, чехол и машина двигают героя сами.
    if (const IObolonUsable* U = Cast<IObolonUsable>(Target); U && U->WantsFacing(this, TEXT("Main"))) ReachFor(Interaction->GetFocusPoint());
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
FTransform AObolonCharacter::GetFistGrip() const { return GunFit * FTransform(Figure->GetHeldTurn(1) * ObolonRider::GripTurn().Inverse(), Figure->GetPalm(1).GetLocation()); }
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
        // От настоящего плеча: в приседе оно выше, чем GetChest, и ствол смотрел бы мимо прицела. Пистолет держат посередине и выше.
        const FVector Base = IsPistol(W) ? FVector(0, W->GetAnim().bOneHand ? 9 : 4, 55 + Muzzle->GetRelativeLocation().Z) : FVector(0, 14, 45);
        C.Aim = (GetHoldPoint() - WalkPose.Hips - FRotator(0, C.Yaw, 0).RotateVector(Base)).Rotation();
        C.Aim.Yaw = C.Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(C.Yaw, float(C.Aim.Yaw)), -50.f, 50.f);
    }
    C.Ready = FMath::SmoothStep(0.f, 1.f, GunReady);
    C.Low = GunLow;
    C.Kick = GunKick;
    C.Lift = GunLift;
    C.Move = GunMove;
    C.Trick = Trick;
    C.Time = TrickTime;
    C.Sway = Walk.GetSway();
    const UObolonWeaponAnimSet& Set = W->GetAnim();
    C.Hold = ObolonRider::EHold(Set.Hold);
    C.Style = ObolonRider::EReload(Set.Reload);
    C.Stock = Set.Stock;
    C.Blade = Set.Blade;
    C.bOne = Set.bOneHand;
    C.ReadyOffset = Set.ReadyOffset;
    C.LowOffset = Set.LowOffset;
    C.Fore = Gun->GetPoint(TEXT("Grip_Left"), FVector(W->Muzzle.X * .5, 0, 1)).GetLocation();
    // У револьвера это донце патрона в верхней каморе открытого барабана.
    C.Magazine = Gun->GetMagazineHome(1).TransformPositionNoScale(C.Style == ObolonRider::EReload::Cylinder ? FVector(1.3, 0, 1.24) : FVector::ZeroVector);
    C.Action = Gun->GetPoint(TEXT("Action"), C.Action).GetLocation();
    if (!IsPistol(W) && W->IsGun())
    {
        C.Well = Gun->GetMagazineHome(1);
        if (const UStaticMeshComponent* M = Gun->GetMagazine(); M && M->GetStaticMesh()) C.MagazineLow = float(M->GetStaticMesh()->GetBoundingBox().Min.Z);
        const float Lifted[] = {0, W->ActionTurn.IsNearlyZero() ? 0 : ObolonRider::LiftPart, 1};
        for (int32 I = 0; I < 3; ++I) C.Knob[I] = Gun->GetKnob(Lifted[I]);
        C.Hinge = Gun->GetHinge();
        C.Swing = W->ActionOpen;
    }
    C.Rack = Gun->GetRack();
    if (const FObolonGripRow* Row = Grips.Find(EObolonGrip::Grip); Row)
    {
        if (!Row->Guard.IsZero()) C.Ring = Row->Guard;
        C.Seat = Row->At;
    }
    C.ReloadAt = Arsenal->GetReloadMotion();
    C.Reload = C.ReloadAt > 0 ? FMath::SmoothStep(0.f, .12f, C.ReloadAt) * (1 - FMath::SmoothStep(.86f, 1.f, C.ReloadAt)) : 0;
    C.Bolt = Arsenal->GetHandCycle();
    // Достаёт с тела и убирает туда же. Из рюкзака — просто поднимает.
    const float Away = Arsenal->IsStowing() ? Arsenal->GetStow() : 1 - Arsenal->GetDraw();
    C.bClimbs = Mantle->IsActive();
    C.bStows = Arsenal->IsStowing();
    C.bPlace = Away > 0 && Arsenal->GetHandPlace() != EObolonWeaponPlace::Pack && Equipment->FindPlace(Arsenal->GetHandPlace(), Gun, C.Place);
    C.bBack = Arsenal->GetHandPlace() == EObolonWeaponPlace::Primary || Arsenal->GetHandPlace() == EObolonWeaponPlace::Secondary;
    if (C.bPlace)
    {
        C.bLeft = C.bBack && Equipment->HangsLeft(Arsenal->GetHandPlace(), Gun);
        // Место взято с тела прошлого кадра: клип наклонил его уже после рук, а герой с тех пор продвинулся.
        if (C.bBack) C.Place = Figure->ToFigured(C.Place);
        if (const FVector Gone = GetFeet() - PosedFeet; Gone.SizeSquared() < 100 * 100) C.Place.AddToTranslation(Gone);
    }
    if (Away > 0 && AtCase.IsValid() && Arsenal->GetHandItem().InstanceID == CaseItem && AtCase->FindPlace(W, C.Place)) { C.bPlace = C.bCase = true; C.bBack = C.bLeft = false; }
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
    // Выстрел посреди осмотра: ствол сразу у цели, а не на пути от лица.
    if (Inspect.IsOn()) { StopInspect(true); Settle.Reset(); GunBack = InspectOwn = 0; }
    GunReady = .7f;
    GunLow = GunLowRate = 0;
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
    PosedFeet = GetFeet();
    if (bDying) return;
    Smoking->Place();
    Drunk->Place();
    ShowGun(Figure->IsShown() && !Gun->IsEmpty() && !(Medicine->GetWeight() > .3f));
    FTransform At = GunAt * GetFistGrip();
    // Правая рука у затвора — оружие держит левая. Достают и убирают — оружие идёт своим путём, кисти поставлены на него; пока рука не дошла, оно висит на месте.
    const FTransform Rests = Figure->ToShown(Held.Gun);
    const float Own = Held.bPath ? 1 : FMath::Max(Held.HandOff, FMath::SmoothStep(0.f, 1.f, InspectOwn));
    if (Own > 0) At.Blend(At, Rests, Own);
    Gun->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation() * HandTurn);
    GunPut = Gun->GetComponentTransform();
    LaySling();
    if (Arsenal->IsReloading() || bMagazineMoved)
    {
        // Магазин едет вместе с левой рукой, затвор и барабан — по своему ходу. У пистолета он ещё и поворачивается с ладонью.
        bMagazineMoved = Arsenal->IsReloading();
        FTransform Home = Gun->GetMagazineHome(Held.Open);
        if (Held.bItem && bMagazineMoved) Home = ObolonRider::ItemAt(Held, Home, FTransform(Figure->GetHeldTurn(Held.bRight), Figure->GetPalm(Held.bRight).GetLocation()).GetRelativeTransform(Gun->GetComponentTransform()));
        else Home.AddToTranslation(Held.MagazineShift);
        Gun->MoveMagazine(Home);
        Gun->ShowSpent(Held.bSpent);
        Gun->ShowMagazine(!Held.bMagazineGone, bMagazineMoved && (Held.bItem || !IsPistol(Arsenal->GetWeapon())));
    }
    if (Inspect.IsOn())
    {
        // Магазин в руке только показан: патроны не трогали, и прерванный осмотр в следующем же кадре возвращает его в гнездо.
        const FObolonInspect::FShown& Shown = Inspect.GetShown();
        Gun->MoveMagazine(Shown.Magazine);
        Gun->MoveAction(Shown.Cycle, Shown.Open, Shown.Spin);
        Gun->ShowRounds(Arsenal->GetAmmo(), Arsenal->GetRuntime().MagazineSize, FMath::Max(Shown.Open, Shown.Cycle));
        bMagazineMoved = true;
    }
    else Gun->MoveAction(Arsenal->GetCycle(), Held.Open);
    // Грудь дышит по записи, руки с оружием — вместе с ней. Кадр повторяет это едва заметно: PeekMean — где она в среднем.
    const FVector Plan = FObolonInspect::Eyes(PosedFeet, GetActorRotation().Yaw).GetLocation();
    PeekSway = Figure->ToShown(FTransform(Plan)).GetLocation() - Plan;
    if (!CameraArm->IsPeeking()) PeekMean = PeekSway;
    else if (!bSamePose) PeekMean += (PeekSway - PeekMean) * (1 - FMath::Exp(-1.2f * PoseDt));
    if (Melee->GetBlow() == ObolonRider::EBlow::Butt) Melee->Sweep(Gun->GetComponentLocation(), Gun->GetComponentLocation() - Gun->GetForwardVector() * Arsenal->GetWeapon()->GetAnim().Stock);
    else if (Melee->IsStriking())
    {
        const bool bLeft = Melee->GetBlow() == ObolonRider::EBlow::PunchLeft;
        const float Reach = Arsenal->GetWeapon() ? Arsenal->GetWeapon()->Melee.Reach : 0;
        const FTransform Fist = Figure->GetPalm(bLeft ? 0 : 1);
        Melee->Sweep(Fist.GetLocation(), Arsenal->GetWeapon() && Arsenal->GetWeapon()->WeaponCategory == EObolonWeaponCategory::Fists ? Fist.GetLocation() + GetActorForwardVector() * 6 : Gun->GetComponentLocation() + Gun->GetForwardVector() * Reach);
    }
}

// Ремень оружия в руках: снимается с тела вместе с ним через голову и дальше свисает.
void AObolonCharacter::LaySling()
{
    if (!bGunShown) { Gun->HideSling(); return; }
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bSeldom = Figure->IsFar() && !Held.bPath;
    if (bSeldom && Now - SlungAt < .1) return;
    TArray<FVector> Worn;
    float On = 0;
    if (Held.bPath && !AtCase.IsValid() && Equipment->IsBack(Arsenal->GetHandPlace()))
    {
        Equipment->FindStrap(Arsenal->GetHandPlace(), Gun, Worn);
        On = Arsenal->IsStowing() ? FMath::SmoothStep(.35f, .85f, Arsenal->GetStow()) : 1 - FMath::SmoothStep(.3f, .74f, Arsenal->GetDraw());
    }
    Gun->LaySling(Figure, Worn, On, bSamePose ? 0 : bSeldom ? FMath::Min(.12f, float(Now - SlungAt)) : PoseDt);
    SlungAt = Now;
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
    const UObolonWeapon* Was = Gun->GetWeapon();
    if (W != Was) BarrelHeat = 0; // другой ствол — холодный
    bAfterEmpty = !Was || Was->WeaponCategory == EObolonWeaponCategory::Fists;
    if (W) Gun->Show(Arsenal->GetHandItem());
    else Gun->Clear();
    Muzzle->SetRelativeLocation(Gun->GetPoint(TEXT("Muzzle"), W ? W->Muzzle : FVector::ZeroVector).GetLocation());
    HandTurn = W ? W->GetAnim().HandTurn.Quaternion() : FQuat::Identity;
    GunPush = GunJolt = GunKick = 0;
    ShowSlots();
    if (!bGunShown) { bGunShown = true; ShowGun(false); } // новые детали видны сразу, а оружия в кадре нет
}

void AObolonCharacter::ShowSlots()
{
    // Модификацию или износ сменили на том, что в руке.
    if (Arsenal->GetHandWeapon() && Arsenal->GetHandItem().IsValid()) Gun->Show(Arsenal->GetHandItem());
    Equipment->ShowWeapons(Arsenal->GetSlots(), Arsenal->GetHandItem().InstanceID);
    ShowThrowables();
    // Правая рука сначала отдаёт сигарету губам и только потом идёт за оружием.
    if (const UObolonWeapon* W = Arsenal->GetHandWeapon(); W && W->WeaponCategory != EObolonWeaponCategory::Fists && Arsenal->GetEquipLeft() > 0) Arsenal->DelayDraw(Smoking->FreeHand());
}

// Гранаты на поясе — те, что есть в инвентаре; последняя, если она в руке, на поясе не висит.
void AObolonCharacter::ShowThrowables()
{
    TArray<UObolonWeapon*> Kinds;
    for (const auto& P : UObolonGearLibrary::Get()->GetWeapons())
        if (P.Value && P.Value->WeaponCategory == EObolonWeaponCategory::Throwable && Throwing->GetCount(P.Value) > (Arsenal->GetHandWeapon() == P.Value ? 1 : 0)) Kinds.Add(P.Value);
    Kinds.Sort([](const UObolonWeapon& A, const UObolonWeapon& B) { return A.WeaponID.LexicalLess(B.WeaponID); });
    Equipment->ShowThrowables(Kinds);
    WeighLoad();
}

// Всё, что на герое и в сумке. Охранникам вес не считается.
void AObolonCharacter::WeighLoad()
{
    if (const AObolonPlayer* Player = Cast<AObolonPlayer>(GetController())) Stats->SetCarryWeight(Player->Inventory->GetWeight() + Equipment->GetMass());
}

void AObolonCharacter::ShowShot()
{
    const UObolonWeapon* W = Arsenal->GetWeapon();
    GunPush = FMath::Min(GunKick + W->KickBack, W->KickBack * (IsPistol(W) ? 1.3f : 1.7f));
    // Пистолет, автомат, винтовка, дробовик: у каждого своя вспышка, размер листа и сколько она живёт.
    const int32 Kind = int32(AObolonFx::CaseOf(W));
    static constexpr float Life[] = {.07f, .06f, .09f, .11f}, Size[] = {.86f, 1.05f, 1.3f, 1.15f};
    FlashLeft = FlashFull = Life[Kind];
    FlashFrame = GFrameCounter;
    Flash->SetRelativeRotation(FRotator(0, 0, FMath::FRandRange(-25.f, 25.f)));
    const float Bright = Arsenal->GetRuntime().FlashSize;
    Flash->SetRelativeScale3D(FVector(Size[Kind] * FMath::Min(1.4f, FMath::Sqrt(Bright)) * FMath::FRandRange(0.88f, 1.12f)));
    if (FlashDrawn)
    {
        FlashDrawn->SetCustomPrimitiveDataFloat(0, Kind);
        FlashDrawn->SetCustomPrimitiveDataFloat(1, 1); // первый кадр выстрела — уже полная вспышка: на шестидесяти кадрах маленькую не успеть увидеть
        const AObolonFx* Sky = AObolonFx::Get(this);
        FlashDrawn->SetCustomPrimitiveDataFloat(2, Sky ? FMath::Lerp(1.f, .18f, Sky->GetDark()) : 1);
    }
    Flash->SetVisibility(bGunShown && Bright > .15f, true);
    FlashLight->SetIntensity(2600 * FMath::Min(1.5f, Bright));
    FlashLight->SetVisibility(bGunShown && Bright > .15f);
    Gun->SetWear(Arsenal->GetItem() ? Arsenal->GetItem()->Durability : 100);
    AObolonFx* Fx = AObolonFx::Get(this);
    if (!Fx || !bGunShown) return;
    BarrelHeat = FMath::Min(1.f, BarrelHeat + (Kind == int32(EObolonCase::Auto) ? .09f : .16f));
    for (int32 I = 0; I < (Kind >= int32(EObolonCase::Rifle) ? 3 : 1); ++I) Fx->Wisp(GetMuzzle(), Gun->GetForwardVector(), I * .4f);
    // Гильза: у револьвера и обреза остаётся внутри, у Kar98k вылетает, когда передёрнут затвор.
    const EObolonReloadStyle Style = W->GetAnim().Reload;
    if (Style == EObolonReloadStyle::Cylinder || Style == EObolonReloadStyle::Break) return;
    auto Eject = [this, W]
    {
        AObolonFx* Where = AObolonFx::Get(this);
        if (!Where || bDying || Arsenal->GetHandWeapon() != W) return;
        const FTransform Port = Gun->GetPoint(TEXT("ShellEject"), FVector(4, 2, 5)) * Gun->GetComponentTransform();
        const FQuat Way = Gun->GetComponentQuat();
        Where->Shell(Port.GetLocation(), Way.RotateVector(FVector(FMath::FRandRange(-60.f, 10.f), FMath::FRandRange(150.f, 230.f), FMath::FRandRange(90.f, 170.f))) + GetVelocity(), Way, AObolonFx::CaseOf(W));
    };
    if (!W->GetAnim().bHandCycle) { Eject(); return; }
    FTimerHandle Later;
    GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, Eject), W->GetAnim().CycleTime * .45f, false);
}

void AObolonCharacter::UpdateGun(float Dt)
{
    if (bMeleeOff && Smoking->FreeHand() <= 0) { bMeleeOff = false; Melee->Release(); }
    if (FlashLeft > 0 && GFrameCounter > FlashFrame)
    {
        if ((FlashLeft -= Dt) <= 0)
        {
            Flash->SetVisibility(false, true);
            FlashLight->SetVisibility(false);
        }
        else if (FlashDrawn) FlashDrawn->SetCustomPrimitiveDataFloat(1, FMath::Clamp(FMath::FloorToFloat(1 + 5 * (1 - FlashLeft / FlashFull)), 1.f, 5.f));
    }
    // После очереди ствол дымит, пока не остынет: сначала густо, потом редкими нитками.
    if (BarrelHeat > 0)
    {
        if (BarrelHeat > .22f && bGunShown && Arsenal->GetHandWeapon() && Arsenal->GetTimeSinceShot() > .12f)
        {
            if ((WispDebt += BarrelHeat * 9 * Dt) >= 1) { WispDebt = 0; AObolonFx::Get(this)->Wisp(GetMuzzle(), FVector::UpVector * .4, BarrelHeat); }
        }
        BarrelHeat = FMath::Max(0.f, BarrelHeat - .3f * Dt);
    }
    // Поднимает к плечу для прицела и огня, на развороте — когда цель уже не за спиной; опускает не сразу.
    const bool bUp = (GunUp() || Melee->IsReady() || Arsenal->GetTimeSinceShot() < .7f) && FMath::Abs(Look.Offset) < 60;
    UpdateAim(Dt, bUp);
    if (IsPistol(Arsenal->GetHandWeapon())) UpdatePistol(Dt, bUp);
    else
    {
        GunReady = FMath::FInterpConstantTo(GunReady, bUp ? 1 : 0, Dt, bUp ? 6 : 3.5f);
        // Толчок в плечо приходит за три сотых секунды и гаснет за две десятых: приклад держат крепче, чем пистолет.
        auto Chase = [Dt](float& V, float To, float Rate) { V += (To - V) * (1 - FMath::Exp(-Rate * Dt)); };
        Chase(GunPush, 0, 14);
        Chase(GunJolt, GunPush * 1.7f, 40);
        Chase(GunKick, GunJolt, 40);
        GunLift = 0;
    }
    GunMove = FMath::FInterpTo(GunMove, float(FMath::Min(1., GetVelocity().Size2D() / 260)), Dt, 7);
    FMath::CriticallyDampedSmoothing(GunLow, GunLowRate, bSprinting ? 1.f : 0.f, 0.f, Dt, .12f); // рывка в начале нет: руки с поднятым оружием проходят полметра
    GunGuard = FMath::FInterpConstantTo(GunGuard, Melee->IsBlocking() ? 1.f : 0.f, Dt, 8);
    SpillGun();
    UpdateTrick(Dt);
}

void AObolonCharacter::SpillGun()
{
    const float Now = Arsenal->GetReloadMotion(), Before = LoadWas;
    LoadWas = Now;
    const UObolonWeapon* W = Arsenal->GetWeapon();
    if (!W || !W->IsGun() || !bGunShown) return;
    const float At = ObolonRider::CuesOf(ObolonRider::EReload(W->GetAnim().Reload), ObolonRider::EHold(W->GetAnim().Hold)).Spill;
    AObolonFx* Fx = AObolonFx::Get(this);
    if (At <= 0 || Before >= At || Now < At || !Fx) return;
    const FQuat Way = Gun->GetComponentQuat();
    if (W->GetAnim().Reload == EObolonReloadStyle::Break)
    {
        // Стреляные вылетают из открытых стволов назад и вбок.
        const FVector Rear = Gun->GetComponentTransform().TransformPosition(Gun->GetMagazineHome(1).GetLocation());
        for (int32 I = Arsenal->GetAmmo(); I < Arsenal->GetRuntime().MagazineSize; ++I)
            Fx->Shell(Rear + FMath::VRand() * 1.5, Way.RotateVector(FVector(FMath::FRandRange(-170.f, -110.f), FMath::FRandRange(-30.f, 40.f), FMath::FRandRange(60.f, 110.f))) + GetVelocity(), Way, EObolonCase::Shot);
        return;
    }
    if (W->GetAnim().Reload != EObolonReloadStyle::Cylinder) 
    {
        // Обойму Kar98k сбрасывает затвор: пустую, вправо и вверх.
        const bool bClip = W->GetAnim().Reload == EObolonReloadStyle::Clip;
        if (bClip && !Gun->GetSpent()) return;
        Fx->DropMagazine(bClip ? Gun->GetSpent() : Gun->GetMagazine(), Way.RotateVector(bClip ? FVector(-20, 90, 110) : FVector(0, 0, -70)) + GetVelocity());
        return;
    }
    // Высыпаются только стреляные: сколько в барабане пусто, столько и гильз.
    const FVector Drum = Gun->GetComponentTransform().TransformPosition(Gun->GetMagazineHome(1).GetLocation());
    for (int32 I = Arsenal->GetAmmo(); I < Arsenal->GetRuntime().MagazineSize; ++I)
        Fx->Shell(Drum + FMath::VRand() * 1.4, Way.RotateVector(FVector(FMath::FRandRange(-90.f, -40.f), FMath::FRandRange(-60.f, -10.f), 0)) + GetVelocity(), Way, EObolonCase::Pistol);
}

void AObolonCharacter::UpdateAim(float Dt, bool bUp)
{
    if (!bUp && GunReady <= 0) return;
    FVector From, Dir;
    GetLookRay(From, Dir);
    const float Near = float(1 / FMath::Max(250., (GetAimPoint() - From) | Dir));
    if (GunReady <= 0 || AimNear <= 0) AimSlip = AimSlipRate = 0; // оружие опущено: поднимется сразу к верной точке
    else
    {
        // Вдоль стены или земли расстояние меняется плавно, рука идёт за ним без задержки. На краю предмета оно прыгает: лишнее уходит в AimSlip.
        const float Step = Near - AimNear;
        AimSlip -= Step - FMath::Clamp(Step, -.01f * Dt, .01f * Dt); // около 25° в секунду
        FMath::CriticallyDampedSmoothing(AimSlip, AimSlipRate, 0.f, 0.f, Dt, .17f);
    }
    AimNear = Near;
}

void AObolonCharacter::UpdatePistol(float Dt, bool bUp)
{
    GunReady = FMath::FInterpConstantTo(GunReady, bUp ? 1 : 0, Dt, bUp ? Arsenal->IsRaising() ? 6 : 3.4f : 2.9f);
    // Толчок приходит за три сотых секунды, а не за один кадр: одинаково при 30 и 120 кадрах. Подбрасывает за десятую секунды, оседает почти полсекунды.
    auto Chase = [Dt](float& V, float To, float Rate) { V += (To - V) * (1 - FMath::Exp(-Rate * Dt)); };
    Chase(GunPush, 0, 7.5f);
    Chase(GunJolt, GunPush * 1.6f, 28);
    Chase(GunKick, GunJolt, 28);
    GunLift = FMath::FInterpTo(GunLift, bUp && GunReady < 1 ? 1 : 0, Dt, GunReady < 1 ? 12 : 8);
}

bool AObolonCharacter::IsStill() const
{
    return !bDying && !GunUp() && !Arsenal->IsReloading() && !Arsenal->IsBlocked() && Arsenal->GetEquipLeft() <= 0
        && Mount->IsOnFoot() && MoveInput.IsZero() && !bIsCrouched && !GetCharacterMovement()->IsFalling() && GetVelocity().SizeSquared2D() < 30 * 30
        && !Medicine->IsBusy() && !Wheel->IsOpen() && !Interaction->IsInteracting() && Combat->GetFlinch().IsNearlyZero(.01) && GetWorld()->GetTimeSeconds() - ReachAt > ReachTime;
}

bool AObolonCharacter::IsIdle() const
{
    const UObolonWeapon* W = Arsenal->GetWeapon();
    return W && W->IsGun() && GunReady <= 0 && bGunShown && IsStill();
}

bool AObolonCharacter::IsFree() const
{
    return IsPlayerControlled() && IsStill() && IsCalmAround() && !IsActing() && !Slide->IsActive() && !bReachWaits && !bLeaning && LeanIn <= 0 && !Caring.IsValid()
        && !Melee->IsStriking() && !Melee->IsBlocking() && !Throwing->IsAiming() && !Throwing->IsTossing() && Mount->GetRecover() <= 0;
}

bool AObolonCharacter::IsAtEase() const { return !Inspect.IsOn() && !HoldsThing() && GunReady <= 0 && !Melee->IsReady() && IsFree(); }

bool AObolonCharacter::IsCalmAround() const
{
    const auto* Watch = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    const AObolonPlayer* P = Cast<AObolonPlayer>(GetController());
    const EObolonCigaretteLocation Smoke = Smoking->GetLocation();
    return (!Watch || Watch->GetAlert() == EObolonAlert::Calm) && !(P && P->IsPanelOpen()) && !Interaction->IsCardOpen()
        && Smoke != EObolonCigaretteLocation::InRightHand && Smoke != EObolonCigaretteLocation::InLeftHand && Smoke != EObolonCigaretteLocation::InMouth && Smoking->GetHands() <= 0 && Smoking->GetWall() <= 0
        && !Drunk->IsOut() && !Drunk->IsSeated() && !Drunk->IsTripping() && Drunk->GetShown() <= Drunk->Stages.Num() - UObolonIdle::Get().DrunkStages;
}

bool AObolonCharacter::CanFidget(EObolonFidget Move) const
{
    if (FObolonFidget::TouchesHair(Move) && Equipment->CoversHair()) return false;
    const FObolonGearItem* Hat = Equipment->GetWorn(EObolonGearSlot::Head);
    if (FObolonFidget::TouchesFace(Move) && (Equipment->CoversMouth() || (Hat && UObolonIdle::Get().FaceGear.Contains(Hat->GearID)))) return false;
    if (Move == EObolonFidget::Nape && Equipment->HasCape()) return false; // под капюшоном до затылка не добраться
    return IsAtEase() || (FObolonFidget::IsLeftOnly(Move) && IsPistol(Arsenal->GetHandWeapon()) && !Trick && !IsGunFree() && IsIdle() && IsCalmAround());
}

bool AObolonCharacter::IsInStrongWind() const
{
    const AObolonCity* City = AObolonCity::Get(GetWorld());
    const UObolonSky* Sky = City ? City->GetSky() : nullptr;
    const UObolonRiderFigure* On = Equipment->GetFigure();
    return (!On || On->Cloth.Open > .5f) && Sky && Sky->Look().Wind >= UObolonIdle::Get().StrongWind;
}

EObolonFidget AObolonCharacter::PickFidget() const
{
    const UObolonIdle& Rules = UObolonIdle::Get();
    const AObolonCity* City = AObolonCity::Get(GetWorld());
    const UObolonSky* Sky = City ? City->GetSky() : nullptr;
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bRain = Sky && Sky->Look().Wet > .5f;
    UObolonIdle::FMoment M;
    M.bCold = bRain || (City && FObolonHour::Night(City->GetHours()) > Rules.Night);
    M.bSweat = bRain || Now - FoughtAt < Rules.Recent;
    M.bDusty = Now - DustyAt < Rules.Recent;
    M.bWindy = IsInStrongWind();
    return Rules.Pick(M, LastFidget, [this](EObolonFidget Move) { return CanFidget(Move); });
}

void AObolonCharacter::ObolonFidget(const FString& Name)
{
    const EObolonFidget Move = FObolonFidget::Find(Name);
    if (Move == EObolonFidget::None || !CanFidget(Move)) return;
    const UObolonIdle& Rules = UObolonIdle::Get();
    Fidget.Begin(Move, Move == EObolonFidget::Pockets ? FMath::FRandRange(Rules.PocketsMin, Rules.PocketsMax) : 0);
    LastFidget = Move;
}

void AObolonCharacter::ObolonTrick(int32 Kind)
{
    if (!IsIdle() || Fidget.IsOn() || Kind < 1 || Kind > 3) return;
    Trick = LastTrick = Kind;
    TrickTime = 0;
}

// Любое дело прерывает движение сразу: руки идут дальше оттуда, где были, оружие возвращается в кулак.
void AObolonCharacter::UpdateTrick(float Dt)
{
    const double Now = GetWorld()->GetTimeSeconds();
    const float Health = Stats->GetHealth();
    const bool bHurt = Health < HealthWas;
    HealthWas = Health;
    if (IsActing() || Slide->IsActive()) DustyAt = Now;
    if (bHurt || Melee->IsStriking() || Arsenal->GetTimeSinceShot() < .5f) FoughtAt = Now;
    UpdateInspect(Dt, bHurt);
    if (Inspect.IsOn() || InspectAsked > 0)
    {
        // Просили рассмотреть — мелкие движения в сторону.
        Fidget.Step(Dt);
        if (Fidget.IsOn()) Fidget.Stop();
        if (Trick && Held.bFree && !Inspect.IsOn()) { GunFrom = GunAt; GunBack = GunBackTime; }
        Trick = 0;
        TrickWait = 0;
        return;
    }

    const bool bEmpty = IsAtEase() && !bHurt, bIdle = bEmpty || IsIdle();
    Fidget.Step(Dt);
    if (Fidget.IsOn())
    {
        // Взгляд мышью действие не прерывает, всё остальное — сразу.
        if (!bHurt && (bEmpty || (bIdle && FObolonFidget::IsLeftOnly(Fidget.GetMove()) && IsCalmAround()))) return;
        Fidget.Stop();
        TrickWait = 0;
    }
    if (Trick)
    {
        TrickTime += Dt;
        if (bIdle && TrickTime < ObolonRider::TrickSeconds(Trick)) return;
        if (Held.bFree) { GunFrom = GunAt; GunBack = GunBackTime; }
        Trick = 0;
        TrickWait = 0;
    }
    if (!bIdle) { TrickWait = 0; bRested = false; return; }
    const UObolonIdle& Rules = UObolonIdle::Get();
    if (TrickWait <= 0) TrickWait = !bEmpty ? FMath::FRandRange(16.f, 34.f) : bRested ? FMath::FRandRange(Rules.EveryMin, Rules.EveryMax) : Rules.First;
    if ((TrickWait -= Dt) > 0) return;
    bRested = true;
    if (bEmpty || (IsPistol(Arsenal->GetHandWeapon()) && FMath::FRand() < Rules.WithPistol))
        if (const EObolonFidget Move = PickFidget(); Move != EObolonFidget::None) { ObolonFidget(FObolonFidget::NameOf(Move)); return; }
    if (!bEmpty) ObolonTrick((LastTrick + FMath::RandRange(0, 1)) % 3 + 1);
}

// ---------------------------------------------------------------- Осмотр оружия

bool AObolonCharacter::CanInspect() const { return FObolonInspect::KindOf(Arsenal->GetWeapon()) != EObolonInspect::None && !bWantsLow && IsFree(); }

void AObolonCharacter::ObolonInspect()
{
    if (Inspect.IsOn()) { StopInspect(false); return; }
    if (InspectAsked > 0) { InspectAsked = -10; return; } // передумал, пока оружие опускалось
    AObolonPlayer* Player = Cast<AObolonPlayer>(GetController());
    if (!Player || FObolonInspect::KindOf(Arsenal->GetWeapon()) == EObolonInspect::None) return;
    const auto* Watch = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    if (Watch && Watch->GetAlert() != EObolonAlert::Calm) { Player->Say(FText::FromString(TEXT("Рядом тревога — не до осмотра"))); return; }
    if (!CanInspect()) return;
    bInspectTurns = false;
    InspectAsked = GetWorld()->GetTimeSeconds();
}

bool AObolonCharacter::HasRoom(float Yaw) const
{
    // Длинное оружие лежит в кадре поперёк: ему нужно место и по бокам.
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    const UObolonWeapon* W = Arsenal->GetWeapon();
    const bool bLong = W && W->IsGun() && !IsPistol(W);
    const FVector From = GetFeet() + Way.RotateVector(FVector(16, bLong ? -12 : 0, 152)), To = From + Way.GetForwardVector() * (UObolonInspectSettings::Get().Room - 24);
    return !GetWorld()->SweepTestByChannel(From, To, Way, ECC_Visibility, FCollisionShape::MakeBox(FVector(8, bLong ? 38 : 20, 22)), FCollisionQueryParams(TEXT("ObolonInspect"), false, this));
}

// Просьба ждёт, пока оружие опустится, а герой повернётся спиной к камере и лицом туда, где есть место. Дальше любое дело игрока важнее.
void AObolonCharacter::UpdateInspect(float Dt, bool bHurt)
{
    const UObolonInspectSettings& Rules = UObolonInspectSettings::Get();
    const double Now = GetWorld()->GetTimeSeconds();
    if (Inspect.IsOn())
    {
        if (bHurt || !CanInspect()) StopInspect(true);
        else
        {
            const UObolonWeaponSounds* S = Arsenal->GetWeapon()->SoundSet;
            Inspect.Step(Dt, [&](FObolonInspect::ECue Cue)
            {
                USoundBase* Sound = !S ? nullptr : Cue == FObolonInspect::ECue::Start ? S->ReloadStart : Cue == FObolonInspect::ECue::Out ? S->MagazineOut : Cue == FObolonInspect::ECue::In ? S->MagazineIn : Cue == FObolonInspect::ECue::End ? S->ReloadEnd : S->Round;
                AObolonFx* Fx = Sound ? AObolonFx::Get(this) : nullptr;
                const bool bClick = Cue == FObolonInspect::ECue::Click;
                if (UAudioComponent* Voice = Fx ? Fx->Voice(Sound, this, Rules.Volume * (bClick ? .5f : 1), FMath::FRandRange(.96f, 1.04f) * (bClick ? 1.3f : 1)) : nullptr) InspectVoices.Add(Voice);
            });
            if (Inspect.IsOver()) StopInspect(false);
        }
    }
    else if (InspectAsked > 0)
    {
        if (bHurt || !CanInspect() || Now - InspectAsked > Rules.Wait + (bInspectTurns ? .8 : 0)) InspectAsked = -10;
        else if (GunReady <= 0 && !IsGunFree() && !Melee->IsReady())
        {
            if (!bInspectTurns)
            {
                const float Is = GetActorRotation().Yaw, View = GetViewRotation().Yaw;
                TArray<float, TInlineAllocator<12>> Ways;
                if (FMath::Abs(Look.Offset) < 60) Ways.Add(Is);
                for (const float Off : {0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 115.f, -115.f}) Ways.Add(View + Off);
                const float* Way = Ways.FindByPredicate([this](float Yaw) { return HasRoom(Yaw); });
                if (!Way)
                {
                    InspectAsked = -10;
                    if (AObolonPlayer* Player = Cast<AObolonPlayer>(GetController())) Player->Say(FText::FromString(TEXT("Здесь тесно")));
                    return;
                }
                InspectYaw = *Way;
                bInspectTurns = true;
            }
            if (FMath::Abs(FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw), InspectYaw)) > 3) { FaceYaw = InspectYaw; FaceUntil = Now + .1; }
            else
            {
                InspectAsked = FaceUntil = -10;
                InspectMelt = Rules.Enter;
                PeekLook = FVector2D::ZeroVector;
                Inspect.Begin(FObolonInspect::KindOf(Arsenal->GetWeapon()));
                CameraArm->Inspect(true, Rules.Enter);
            }
        }
    }
    const UObolonWeapon* W = Arsenal->GetWeapon();
    if (Inspect.IsOn()) InspectOwn = IsPistol(W) || Inspect.GetKind() == EObolonInspect::Fists ? 0 : 1;
    else InspectOwn = FMath::Max(0.f, InspectOwn - Dt / .28f);
    Figure->HideNear = CameraArm->IsPeeking() ? 0 : HideNear;
}

void AObolonCharacter::StopInspect(bool bCut)
{
    InspectAsked = -10;
    if (!Inspect.IsOn()) return;
    const UObolonInspectSettings& Rules = UObolonInspectSettings::Get();
    if (Held.bFree) { GunFrom = GunAt; GunBack = GunBackTime; }
    Inspect.Stop();
    Gun->HideRounds();
    CameraArm->Inspect(false, bCut ? Rules.Cut : Rules.Enter);
    InspectMelt = bCut ? .28f : Rules.Enter;
    TrickWait = 0;
    if (bCut) for (UAudioComponent* C : InspectVoices) if (IsValid(C) && C->IsPlaying()) C->FadeOut(.05f, 0);
    InspectVoices.Reset();
}

void AObolonCharacter::GetInspectEyes(FTransform& Eyes, FVector& Head) const
{
    const UObolonInspectSettings& Rules = UObolonInspectSettings::Get();
    const float Yaw = GetActorRotation().Yaw;
    const FVector Feet = GetFeet() + PeekMean + (PeekSway - PeekMean) * Rules.Sway;
    Eyes = FObolonInspect::Eyes(Feet, Yaw);
    Eyes.SetRotation(FRotator(Rules.Pitch + PeekLook.Y, Yaw + PeekLook.X, 0).Quaternion());
    Head = Feet + FVector(0, 0, Rules.Eye.Z);
}

// ---------------------------------------------------------------- Смерть

void AObolonCharacter::ObolonHurt(float Amount) { Stats->Damage(Amount); }
void AObolonCharacter::FellOutOfWorld(const UDamageType&) { Stats->Damage(Stats->MaxHealth * 10); }

void AObolonCharacter::Die()
{
    if (bDying) return;
    bDying = true;
    StopInspect(true);
    Mantle->Stop();
    Roll->Stop();
    Slide->Stop();
    Mount->Abort();
    bSprinting = false;
    ReleaseKeys();
    Medicine->Cancel();
    Arsenal->CancelReload();
    Arsenal->SetBlocked(TEXT("Dead"), true);
    Effects->Clear();
    Smoking->DropCigarette(); // выпадает изо рта или из пальцев
    // Падает той же физикой тела, что и с лошади. Камера остаётся на месте.
    if (!bLimp) GoLimp(GetVelocity() * .6 - GetActorForwardVector() * 90, GetActorRightVector() * -1.2);
    GetCharacterMovement()->DisableMovement();
    if (APlayerController* PC = Cast<APlayerController>(GetController())) DisableInput(PC);
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonCharacter::AfterDeath, 2);
}

bool AObolonCharacter::GoLimp(const FVector& Velocity, const FVector& Spin)
{
    FTransform Hand;
    if (bGunShown && Figure && Figure->FindBone(TEXT("hand_r"), Hand)) DeadGrip = Gun->GetComponentTransform().GetRelativeTransform(Hand);
    bLimp = Figure && Figure->StartFall(Velocity, Spin, GetActorLocation(), this);
    return bLimp;
}

void AObolonCharacter::Recollect(float Seconds)
{
    if (!bLimp || bDying) return;
    bLimp = false;
    if (Figure) Figure->EndFall(Seconds);
}

void AObolonCharacter::SetTorch(bool bOn) { if (Torch->IsVisible() != bOn) Torch->SetVisibility(bOn); }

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
    Use = MakeShared<FObolonMapUse>(); // большая карта района рисуется без мыши, но масштаб ей тоже нужен
    Prompt = UObolonInteractionWidget::Make(PlayerOwner);
    Card = UObolonCardWidget::Make(PlayerOwner);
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
        const bool bCard = Card && Who && Who->Interaction->IsCardOpen();
        if (Card) { Card->Watch(Who && !bRides ? Who->Interaction : nullptr); Card->SetRenderOpacity(bShowHUD && !bBigMap ? 1 : 0); }
        Prompt->SetRenderOpacity(bShowHUD && !bBigMap && !bCard ? 1 - (Who && !bRides ? Who->CameraArm->GetPeek() : 0) : 0);
        FObolonInteractionData Note;
        // На транспорте, когда можно сойти: как это сделать.
        if (const IObolonMountable* Ride = bRides && Who->Mount->IsMounted() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr)
        {
            Ride->GetSeat()->DescribeExit(Note);
            if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Who->Mount->GetMount()); Horse && Horse->GetCase() && !Note.ActionText.IsEmpty()) Note.AlternateText = Horse->GetCase()->GetAction(Who);
        }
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
    if (PlayerOwner && !(Me && Me->IsPanelOpen()))
    {
        const auto& Set = UObolonInteractionSettings::Get();
        const AObolonCharacter* Walker = Cast<AObolonCharacter>(GetOwningPawn());
        if (PlayerOwner->WasInputKeyJustPressed(EKeys::M) || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)) SetBigMap(!bBigMap);
        else if (bBigMap && (Set.JustPressed(PlayerOwner, Set.CancelKeys) || (Walker && Walker->Stats->IsDead()))) SetBigMap(false);
        else if (bBigMap && Map->IsCity())
            if (UObolonGuide* Guide = UObolonGuide::Get(this))
            {
                int32 X = 0, Y = 0;
                PlayerOwner->GetViewportSize(X, Y);
                if (X <= 0 && Use->Hand.IsSet()) { X = 1600; Y = 900; } // проверка без окна
                if (X > 0 && Y > 0) Map->Run(*Use, PlayerOwner, *Guide, FVector2D(X, Y), Dt);
            }
    }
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
    const bool bWas = bBigMap;
    bBigMap = bOpen && Map.IsValid();
    AObolonCharacter* Who = Cast<AObolonCharacter>(GetOwningPawn());
    if (Who) Who->Interaction->SetBlocked(bBigMap);
    if (bWas && !bBigMap) MapClosed = GFrameCounter;
    if (!bWas && bBigMap) if (AObolonCity* City = AObolonCity::Get(this)) City->QuietMoment();
    if (!PlayerOwner || bBigMap == bMapHands || (bBigMap && !Map->IsCity())) return;
    // Карта города берёт мышь и стики: пеший герой стоит, а в седле и за рулём едет дальше по кнопкам, только без взгляда.
    bMapHands = bBigMap;
    PlayerOwner->SetIgnoreLookInput(bBigMap);
    PlayerOwner->SetShowMouseCursor(bBigMap);
    if (bBigMap)
    {
        if (const APawn* Pawn = GetOwningPawn()) Map->Open(*Use, Pawn->GetActorLocation());
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        PlayerOwner->SetInputMode(Mode);
        if (Who && Who->Mount->IsOnFoot() && !Who->Stats->IsDead())
        {
            MapPawn = Who;
            Who->ReleaseKeys();
            Who->DisableInput(PlayerOwner);
        }
        return;
    }
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    if (AObolonCharacter* Was = MapPawn.Get(); Was && !Was->Stats->IsDead()) Was->EnableInput(PlayerOwner);
    MapPawn = nullptr;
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
    // Бензин: полоска под скоростью, на исходе — красная.
    const IObolonMountable* Ride = Cast<IObolonMountable>(Mount);
    if (const float Fuel = Ride && !bBigMap ? Ride->GetFuelShare() : -1; Fuel >= 0)
    {
        const float X = 48 * S, Y = 76 * S, Long = 190 * S, High = 9 * S, E = 2 * S;
        DrawRect(FLinearColor(0, 0, 0, .62f), X - E, Y - E, Long + 2 * E, High + 2 * E);
        DrawRect(Fuel < .05f ? FLinearColor(.9f, .12f, .06f) : Fuel < .2f ? FLinearColor(.95f, .5f, .1f) : FLinearColor(.93f, .8f, .5f), X, Y, Long * FMath::Min(1.f, Fuel), High);
        Print(TEXT("Бензин"), FLinearColor(1, 1, 1, .85f), X + Long + 10 * S, Y - 7 * S, 1.1f);
    }
    // Пешком вверх миникарты — взгляд, а стрелка показывает, куда повёрнут сам герой: при осмотре это разные стороны.
    const float BodyYaw = (Mount ? Mount : static_cast<const AActor*>(Pawn))->GetActorRotation().Yaw, ViewYaw = Mount ? BodyYaw : Pawn->GetViewRotation().Yaw;
    const float Peek = P && P->Mount->IsOnFoot() ? P->CameraArm->GetPeek() : 0; // рассматривает оружие: карта гаснет
    if (Map && !bBigMap && Peek < .98f) Map->DrawMini(this, Canvas, Pawn->GetActorLocation(), ViewYaw, BodyYaw, S, Reach > 0 ? Reach : Map->MiniReach, 1 - Peek);
    auto BigMap = [&] { if (Map && bBigMap) Map->DrawBig(this, Canvas, Pawn->GetActorLocation(), BodyYaw, S, *Use); };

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
            TMap<FName, int32> Items = Me->Inventory->GetItems();
            for (const auto& R : Me->Inventory->GetAllRounds()) if (R.Value > 0) Items.Add(R.Key, R.Value);
            const float X = W - 470 * S, Top = 250 * S, Row = 32 * S;
            DrawRect(FLinearColor(.02f, .02f, .03f, .72f), X - 18 * S, Top - 14 * S, 440 * S, (FMath::Max(1, Items.Num()) + 2) * Row + 24 * S);
            Print(FString::Printf(TEXT("Ячеек занято %d/%d"), Me->Inventory->GetSlotsUsed(), Me->Inventory->GetSlotCount()), FLinearColor(.92f, .63f, .22f), X, Top, 1.8f);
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
