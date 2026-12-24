#include "ObolonHorse.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonMount.h"
#include "ObolonMountAnim.h"
#include "ObolonMountComponent.h"
#include "AnimationRuntime.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace ObolonHorse
{
    constexpr float Radius = 42, Tall = 85;     // капсула
    constexpr float Hoof = 62;                  // от середины до передних и задних ног
    constexpr float ChestAt = 88, ChestSize = 26, ChestUp = 120; // грудь: от середины, радиус, высота
    constexpr float HeadAt = 128, HeadSize = 30, HeadUp = 175;   // голова: выше заборов, но дальше груди
    constexpr float Chest = ChestAt + ChestSize + 8, Head = HeadAt + HeadSize + 6; // ближе к преграде не подходит: с запасом, чтобы ещё могла повернуться
    constexpr float RiderAt = 60;
    constexpr float MaxStep = 1.f / 60;
    float Ease(float Rate, float H) { return 1 - FMath::Exp(-Rate * H); }
}

AObolonHorseCharacter::AObolonHorseCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::Disabled;
    bUseControllerRotationYaw = false;
    Walk.Speed = 170;   Walk.Acceleration = 170;   Walk.TurnRate = 75;   Walk.Stride = 170;   Walk.Bob = 2;
    Trot.Speed = 420;   Trot.Acceleration = 230;   Trot.TurnRate = 58;   Trot.Stride = 260;   Trot.Bob = 5;
    Gallop.Speed = 1150; Gallop.Acceleration = 310; Gallop.TurnRate = 36; Gallop.Stride = 560; Gallop.Bob = 9;

    UCapsuleComponent* Capsule = GetCapsuleComponent();
    Capsule->InitCapsuleSize(ObolonHorse::Radius, ObolonHorse::Tall);
    Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    // Тело длиннее капсулы: не пускает игрока внутрь и ловит луч «действия». Путь впереди проверяет SafePace.
    Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
    Hull->SetupAttachment(Capsule);
    Hull->SetRelativeLocation(FVector(0, 0, 20));
    Hull->InitBoxExtent(FVector(92, 30, 60));
    Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hull->SetCollisionObjectType(ECC_Vehicle);
    Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Hull->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    ObolonUse::Mark(Capsule);
    ObolonUse::Mark(Hull);

    UCharacterMovementComponent* M = GetCharacterMovement();
    M->bRunPhysicsWithNoController = true; // контроллер остаётся у всадника
    M->bOrientRotationToMovement = false;
    M->MaxAcceleration = 100000;           // инерцию считает Drive, капсула только выполняет
    M->BrakingDecelerationWalking = 100000;
    M->AirControl = 1;                     // и в прыжке: темп держит FlyPace
    M->BrakingDecelerationFalling = 100000;
    M->GravityScale = 1.25f;
    M->JumpZVelocity = 0;                  // высоту считает Leap
    M->bEnablePhysicsInteraction = false;

    Model = CreateDefaultSubobject<USceneComponent>(TEXT("Model"));
    Model->SetupAttachment(Capsule);
    Model->SetRelativeLocation(FVector(0, 0, -ObolonHorse::Tall));
    // Начало модели на земле; в файле лошадь смотрит в минус X. Пока лошадь не видно, анимация спит.
    GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -ObolonHorse::Tall), FRotator(0, 180, 0));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    GetMesh()->BoundsScale = 1.6f; // хвост и прыжок выходят за границы покоя
    HorseMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Obolon/Mounts/Horse/SK_Horse.SK_Horse")));
    Seat = CreateDefaultSubobject<UObolonMountSeat>(TEXT("Seat"));
    Seat->SetupAttachment(Model);
    Seat->SetRelativeLocation(FVector(-8, 0, 152));
    Seat->MountName = FText::FromString(TEXT("Лошадь"));
    Seat->EnterText = FText::FromString(TEXT("Сесть верхом"));
    Seat->ExitText = FText::FromString(TEXT("Спешиться"));
    Seat->TiedEnterText = FText::FromString(TEXT("Отвязать и оседлать"));
    Seat->UntieText = FText::FromString(TEXT("Отвязать лошадь"));
    Seat->HalfSize = FVector(95, 36, 80);
    Seat->FootOffset = ObolonHorse::Tall;
    Seat->Saddle.Offset = FVector(0, 0, 12); // бёдра на седле
    Seat->Saddle.Reach = 300;
    Seat->Saddle.MountTime = .7f;
    Seat->Saddle.DismountTime = .55f;
    Seat->Saddle.ViewPitch = -10;
    Arm = CreateDefaultSubobject<UObolonMountArm>(TEXT("Arm"));
    Arm->SetupAttachment(Capsule);
    Arm->SetRelativeLocation(FVector(0, 0, 240 - ObolonHorse::Tall));
    Arm->TargetArmLength = 430;
    Arm->SocketOffset = FVector(0, 60, 15);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->FieldOfView = 85;
}

void AObolonHorseCharacter::BeginPlay()
{
    Super::BeginPlay();
    UCharacterMovementComponent* M = GetCharacterMovement();
    M->MaxStepHeight = MaxStepHeight;
    M->SetWalkableFloorAngle(FMath::Min(60.f, MaxSlopeAngle + 14)); // отдельная грань бывает круче всего склона
    M->DisableMovement(); // пока Settle не нашёл землю
    SaddleZ = Seat->GetRelativeLocation().Z;
    LoadSounds();
    // Модель импортирует редактор при первом запуске (Tools/Mounts/UE_Horse.py): до этого её может не быть.
    if (!GetMesh()->GetSkeletalMeshAsset() && FPackageName::DoesPackageExist(HorseMesh.GetLongPackageName()))
    {
        GetMesh()->SetSkeletalMeshAsset(HorseMesh.LoadSynchronous());
        if (!GetMesh()->GetAnimClass()) GetMesh()->SetAnimInstanceClass(UObolonHorseMotion::StaticClass());
    }
    bSkinned = GetMesh()->GetSkeletalMeshAsset() != nullptr;
    MeshYaw = GetMesh()->GetRelativeRotation().Yaw;
    if (bSkinned)
    {
        // Кость повёрнута как угодно: запоминаем поворот до осей лошади в позе покоя.
        const FReferenceSkeleton& Bones = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton();
        if (const int32 Bone = Bones.FindBoneIndex(SaddleSocket); Bone != INDEX_NONE)
            SaddleTurn = (GetMesh()->GetRelativeRotation().Quaternion() * FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Bone).GetRotation()).Inverse();
        if (GetMesh()->DoesSocketExist(SaddleSocket)) Seat->SeatOn(GetMesh(), SaddleSocket);
        return;
    }
    constexpr uint32 Coat = 0x7a4a2b, Dark = 0x2e1c12, Leather = 0x4a2a18;
    ObolonShape::Add(this, Model, 0, FVector(0, 0, 118), FVector(135, 46, 54), Coat);
    ObolonShape::Add(this, Model, 0, FVector(-8, 0, 147), FVector(50, 42, 8), Leather); // седло
    ObolonShape::Add(this, Model, 0, FVector(-78, 0, 112), FVector(10, 10, 62), Dark, FRotator(-14, 0, 0)); // хвост
    Neck = NewObject<USceneComponent>(this);
    Neck->SetupAttachment(Model);
    Neck->SetRelativeLocation(FVector(58, 0, 132));
    Neck->RegisterComponent();
    ObolonShape::Add(this, Neck, 0, FVector(20, 0, 28), FVector(30, 22, 78), Coat, FRotator(-36, 0, 0));
    ObolonShape::Add(this, Neck, 0, FVector(12, 0, 36), FVector(8, 8, 72), Dark, FRotator(-36, 0, 0)); // грива
    ObolonShape::Add(this, Neck, 0, FVector(58, 0, 58), FVector(56, 19, 24), Coat, FRotator(-24, 0, 0));
    for (int32 I = 0; I < 4; ++I)
    {
        USceneComponent* Hip = NewObject<USceneComponent>(this);
        Hip->SetupAttachment(Model);
        Hip->SetRelativeLocation(FVector(I < 2 ? 54 : -54, I % 2 ? 15 : -15, 96));
        Hip->RegisterComponent();
        ObolonShape::Add(this, Hip, 1, FVector(0, 0, -44), FVector(14, 14, 88), Coat);
        ObolonShape::Add(this, Hip, 1, FVector(0, 0, -91), FVector(16, 16, 10), Dark);
        Legs.Add(Hip);
    }
}

// ---------------------------------------------------------------- Управление

// W — идти, Shift — следующий аллюр, S — медленнее и назад, Пробел — прыжок, Ctrl — стоп.
void AObolonHorseCharacter::DriveMount(const FObolonMountInput& In)
{
    const bool bWasGo = Input.Throttle > .1f, bGo = In.Throttle > .1f;
    if (In.bBrake || In.Throttle < -.1f || !bGo) Wanted = EObolonHorseGait::Idle;
    else if (!bWasGo || Wanted == EObolonHorseGait::Idle) Wanted = FMath::Max(EObolonHorseGait::Walk, Anim.CurrentGait); // подхватывает темп, с которым ещё идёт
    if (bGo && !In.bBrake && In.bBoost && !Input.bBoost) Wanted = EObolonHorseGait(FMath::Min(int32(Wanted) + 1, int32(EObolonHorseGait::Gallop)));
    Input = In;
    if (In.bJump) JumpWish = .15f; // нажатие чуть раньше приземления не пропадает
}

bool AObolonHorseCharacter::IsMountAirborne() const { return GetCharacterMovement()->IsFalling(); }

void AObolonHorseCharacter::HaltMount()
{
    Input = FObolonMountInput();
    Wanted = EObolonHorseGait::Idle;
    Pace = Steer = HoldBack = JumpWish = FlyPace = FallSpeed = AirLean = Dip = 0;
    bPushed = bFlying = false;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement(); // вернёт Tick, когда Settle найдёт землю
    Wake(true);
}

void AObolonHorseCharacter::OnRiderChanged(AObolonCharacter* Rider)
{
    Input = FObolonMountInput();
    Wanted = EObolonHorseGait::Idle;
    if (Rider && GetWorld()->GetTimeSeconds() > NeighAt && FMath::FRand() < .4f) Say(Neigh);
    Arm->Follow(Rider);
    GetMesh()->VisibilityBasedAnimTickOption = Rider ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    Wake(true);
}

void AObolonHorseCharacter::Wake(bool bOn)
{
    Rest = 0;
    SetActorTickEnabled(bOn);
    GetCharacterMovement()->SetComponentTickEnabled(bOn);
}

// ---------------------------------------------------------------- Кадр

void AObolonHorseCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    UCharacterMovementComponent* M = GetCharacterMovement();
    if (!Seat->Settle()) return; // ячейка ещё строится
    if (Halter ? Halter->IsVisible() != Seat->IsTied() : Seat->IsTied()) ShowHalter(Seat->IsTied());
    if (Seat->IsLed()) { Walked(FMath::Min(Dt, .1f)); return; }
    if (M->MovementMode == MOVE_None) M->SetMovementMode(MOVE_Walking);
    Dt = FMath::Min(Dt, .25f);
    const float Before = Pace, Yaw = GetActorRotation().Yaw;

    // Капсула не прошла столько, сколько хотели: упёрлась.
    const float Real = GetVelocity() | GetActorForwardVector();
    if (bPushed && M->IsMovingOnGround() && FMath::Abs(Pace) > 100 && FMath::Abs(Real) < FMath::Abs(Pace) * .5f)
    {
        const float Impact = FMath::Abs(Pace);
        Pace = Real;
        if (Wanted > EObolonHorseGait::Walk) Wanted = EObolonHorseGait::Walk;
        AObolonCharacter* Rider = Seat->GetRider();
        if (Rider && ThrowThreshold > 0 && Impact > ThrowThreshold) Rider->Mount->ThrowOff(GetActorForwardVector() * Impact * .4 + FVector(0, 0, 260));
    }

    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Dt / ObolonHorse::MaxStep - .01f));
    for (int32 I = 0; I < Steps; ++I) Drive(Dt / Steps);
    if (JumpWish > 0 && Seat->GetRider() && M->IsMovingOnGround()) Leap();
    JumpWish = FMath::Max(0.f, JumpWish - Dt);
    // Осмотр пути — раз за кадр, этого хватает: запас считается по тормозному пути.
    if (M->IsFalling())
    {
        if (!bFlying) { bFlying = true; FlyPace = Pace; FloorAhead = Seat->GetGround().Z; }
        FallSpeed = FMath::Max(0.f, float(-M->Velocity.Z));
        LeapAt = FMath::Clamp(.5f - float(M->Velocity.Z) / (2 * FMath::Sqrt(2 * -M->GetGravityZ() * JumpHeight)), 0.f, 1.f);
        const float Sign = FlyPace < 0 ? -1.f : 1.f;
        Pace = FlyPace == 0 ? 0.f : Sign * FMath::Min(FMath::Abs(FlyPace), AirPace(Sign, Dt)); // над преградой темп вернётся
    }
    else if (Pace != 0)
    {
        const float Safe = SafePace(Pace < 0 ? -1.f : 1.f);
        Pace = FMath::Clamp(Pace, -Safe, Safe);
    }
    if (bFlying && M->IsMovingOnGround())
    {
        bFlying = false;
        Dip = FMath::Min(1.f, FallSpeed / 550);
        if (Pace > 0)
        {
            // Шаг продолжается с той фазы, где ноги ближе всего к позе приземления: передние на земле, задние подтягиваются.
            static const float Touch[] = {.84f, .25f, .43f, .64f};
            Phase = Touch[TopGait(Pace)] * UE_TWO_PI;
        }
        if (Dip > .15f)
        {
            Hoof(true, .7f + .4f * Dip);
            Echo = .075f; // следом задние
        }
    }
    bPushed = FMath::Abs(Pace) > 1;
    M->MaxWalkSpeed = FMath::Max(1.f, FMath::Abs(Pace));
    if (bPushed) AddMovementInput(GetActorForwardVector(), Pace < 0 ? -1.f : 1.f, true);

    Anim.Speed = FMath::Abs(Pace);
    Anim.Direction = Pace < 0 ? 180 : 0;
    Anim.Acceleration = FMath::Lerp(Anim.Acceleration, (Pace - Before) / Dt, ObolonHorse::Ease(8, Dt));
    Anim.TurnRate = FMath::FindDeltaAngleDegrees(Yaw, float(GetActorRotation().Yaw)) / Dt;
    Anim.bIsMounted = Seat->GetRider() != nullptr;
    Anim.bIsMoving = Anim.Speed > 5;
    Anim.bIsStopping = Anim.bIsMoving && Wanted == EObolonHorseGait::Idle && Anim.Acceleration < -40;
    Anim.bIsFalling = M->IsFalling();
    UpdateGait();
    Pose(Dt);
    if (Anim.bIsMounted) Seat->PoseFigure(GetRiderPose());
    if (Pace != 0) Seat->Track(false);

    // Оставленная лошадь остановилась: до следующей посадки кадр не тратит. Дыхание и ожидание — дело Animation Blueprint.
    Rest = !Anim.bIsMounted && Pace == 0 && M->IsMovingOnGround() ? Rest + Dt : 0;
    if (Rest > 1) Wake(false);
}

void AObolonHorseCharacter::Walked(float Dt)
{
    UCharacterMovementComponent* M = GetCharacterMovement();
    if (M->MovementMode != MOVE_None) M->DisableMovement(); // путь уже проверен, капсулу ведёт Seat
    const FVector Was = GetActorLocation();
    const float Yaw = GetActorRotation().Yaw;
    Seat->Lead(Dt);
    const FVector Step = GetActorLocation() - Was;
    const float V = Seat->GetLeadSpeed(), Way = (Step | GetActorForwardVector()) < -.01 ? -1.f : 1.f;
    Pace = V * Way;
    Anim.Acceleration = 0;
    Anim.Speed = V;
    Anim.Direction = Way < 0 ? 180 : 0;
    Anim.TurnRate = Dt > 0 ? FMath::FindDeltaAngleDegrees(Yaw, float(GetActorRotation().Yaw)) / Dt : 0;
    Anim.bIsMounted = Anim.bIsFalling = Anim.bIsStopping = false;
    Anim.bIsMoving = V > 5;
    double Fore, Back;
    const FVector Ground = Seat->GetGround(), Dir = GetActorForwardVector() * ObolonHorse::Hoof;
    if (Seat->FindFloor(Ground + Dir, 40, 60, Fore) && Seat->FindFloor(Ground - Dir, 40, 60, Back)) Anim.Slope = FMath::Lerp(Anim.Slope, FMath::RadiansToDegrees(float(FMath::Atan2(Fore - Back, 2. * ObolonHorse::Hoof))), ObolonHorse::Ease(6, Dt));
    UpdateGait();
    Pose(Dt);
    if (!Seat->IsLed()) Pace = 0;
    Rest = 0;
}

void AObolonHorseCharacter::Shuffle()
{
    GetWorldTimerManager().SetTimer(ShuffleTimer, this, &AObolonHorseCharacter::Shuffle, FMath::FRandRange(11.f, 27.f), false);
    if (!Seat->IsTied() || Seat->IsLed() || !GetMesh()->WasRecentlyRendered(1)) return; // никто не видит
    const float Turn = FMath::FRandRange(-9.f, 9.f);
    if (Seat->Fidget(FVector2D(FMath::FRandRange(-22.f, 6.f), FMath::FRandRange(-14.f, 14.f)), Turn, FMath::FRandRange(1.1f, 1.7f))) Wake(true);
}

void AObolonHorseCharacter::ShowHalter(bool bOn)
{
    if (bOn && !Halter && bSkinned)
    {
        // Недоуздок смоделирован на голове в позе покоя, поэтому его начало — начало модели, а не кость.
        const FReferenceSkeleton& Bones = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton();
        const int32 Head = Bones.FindBoneIndex(TEXT("Head"));
        UStaticMesh* Model3D = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Obolon/Props/Hitching/SM_HitchHalter.SM_HitchHalter"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (Head != INDEX_NONE && Model3D)
        {
            Halter = NewObject<UStaticMeshComponent>(this);
            Halter->SetStaticMesh(Model3D);
            Halter->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Halter->SetupAttachment(GetMesh(), TEXT("Head"));
            Halter->SetRelativeTransform(FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Head).Inverse());
            Halter->RegisterComponent();
        }
    }
    if (Halter) Halter->SetVisibility(bOn);
    if (bOn != GetWorldTimerManager().IsTimerActive(ShuffleTimer))
    {
        GetWorldTimerManager().ClearTimer(ShuffleTimer);
        if (bOn) GetWorldTimerManager().SetTimer(ShuffleTimer, this, &AObolonHorseCharacter::Shuffle, FMath::FRandRange(6.f, 18.f), false);
    }
}

FVector AObolonHorseCharacter::GetHalterRing() const
{
    if (Halter) return Halter->GetComponentTransform().TransformPosition(FVector(-132.8, 0, 156));
    if (bSkinned && GetMesh()->DoesSocketExist(TEXT("Head"))) return GetMesh()->GetSocketLocation(TEXT("Head")) - FVector(0, 0, 25);
    return Neck ? Neck->GetComponentTransform().TransformPosition(FVector(76, 0, 38)) : GetActorLocation() + GetActorForwardVector() * 130 + FVector(0, 0, 60);
}

void AObolonHorseCharacter::Drive(float H)
{
    const bool bRider = Seat->GetRider() != nullptr, bGround = !GetCharacterMovement()->IsFalling();
    if (!bGround) return; // в воздухе не разгоняется и не поворачивает
    Steer = FMath::Lerp(Steer, bRider ? Input.Steer : 0.f, ObolonHorse::Ease(TurnResponse, H));

    float Want = 0, By = Deceleration;
    if (!bRider || Input.bBrake) By = StopDeceleration;
    else if (Input.Throttle < -.1f)
    {
        By = SlowDeceleration;
        HoldBack = Pace <= 0 ? HoldBack + H : 0;
        if (HoldBack > .4f) { Want = -BackSpeed; By = Walk.Acceleration; }
    }
    else if (Wanted != EObolonHorseGait::Idle)
    {
        const FObolonGait& G = Of(Wanted);
        Want = G.Speed * (1 - TurnSlowdown * FMath::Abs(Steer) * FMath::Min(1.f, FMath::Abs(Pace) / FMath::Max(1.f, Gallop.Speed)));
        // Разгон идёт через аллюры: сначала как у шага, потом как у рыси.
        By = Pace > Want ? Deceleration : Pace < Walk.Speed ? Walk.Acceleration : Pace < Trot.Speed ? Trot.Acceleration : G.Acceleration;
    }
    if (Input.Throttle >= -.1f) HoldBack = 0;
    Pace = FMath::FInterpConstantTo(Pace, Want, H, By);

    // На скорости поворачивает шире.
    const float V = FMath::Abs(Pace);
    const float Rate = V < Walk.Speed ? FMath::GetMappedRangeValueClamped(FVector2f(0, Walk.Speed), FVector2f(TurnInPlace, Walk.TurnRate), V)
        : V < Trot.Speed ? FMath::GetMappedRangeValueClamped(FVector2f(Walk.Speed, Trot.Speed), FVector2f(Walk.TurnRate, Trot.TurnRate), V)
        : FMath::GetMappedRangeValueClamped(FVector2f(Trot.Speed, Gallop.Speed), FVector2f(Trot.TurnRate, Gallop.TurnRate), V);
    if (FMath::Abs(Steer) < .01f) return;
    const float Yaw = GetActorRotation().Yaw, To = Yaw + Steer * Rate * H * (Pace < 0 ? -1 : 1);
    if (HeadFits(To) || !HeadFits(Yaw)) SetActorRotation(FRotator(0, To, 0));
}

void AObolonHorseCharacter::Leap()
{
    UCharacterMovementComponent* M = GetCharacterMovement();
    JumpWish = 0;
    // Под низким потолком прыжок ниже, а если места нет совсем — не прыгает.
    float Height = JumpHeight;
    FHitResult Hit;
    const FVector From = Seat->GetGround() + FVector(0, 0, RiddenHeight - 30);
    if (GetWorld()->SweepSingleByChannel(Hit, From, From + FVector(0, 0, JumpHeight), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(25), Seat->Query(TEXT("ObolonHorseLeap"))))
        Height = Hit.bStartPenetrating ? 0.f : FMath::Min(Height, Hit.Distance - 5);
    if (Height < 15) return;
    if (Input.Throttle > .1f) Pace = FMath::Max(Pace, JumpPush);
    else if (Input.Throttle < -.1f && Pace <= 0) Pace = -JumpPush * .7f;
    HoldBack = LeapAt = 0;
    Hoof(true, .7f);
    M->SetMovementMode(MOVE_Falling);
    M->Velocity.Z = FMath::Sqrt(2 * -M->GetGravityZ() * Height);
}

float AObolonHorseCharacter::AirPace(float Sign, float Dt)
{
    const FVector Ground = Seat->GetGround(), Dir = GetActorForwardVector() * Sign;
    const float V = FMath::Abs(FlyPace), Nose = Sign > 0 ? ObolonHorse::Head : ObolonHorse::Chest, Look = V * V / 6000 + V * Dt + 20;
    float Left = Look; // свободно до ближайшей преграды
    const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseAir"));
    auto Sweep = [&](float Height, float Size, float Lead)
    {
        FHitResult Hit;
        const FVector From = Ground + FVector(0, 0, Height);
        if (GetWorld()->SweepSingleByChannel(Hit, From, From + Dir * (Lead + Look), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Size), Q) && Hit.ImpactNormal.Z < .7 && !Hit.bStartPenetrating)
            Left = FMath::Min(Left, Hit.Distance + Size - Lead);
    };
    Sweep(42, 34, ObolonHorse::Chest);  // поджатые ноги
    Sweep(105, 34, ObolonHorse::Chest); // грудь
    if (Sign > 0) Sweep(ObolonHorse::HeadUp, ObolonHorse::HeadSize, ObolonHorse::Head);
    if (Seat->GetRider()) Sweep(RiddenHeight - 30, 25, ObolonHorse::RiderAt);
    if (Seat->CheckPlace(FVector2D(Ground + Dir * (Nose + V * Dt)), FloorAhead) != EObolonMountBar::None) return 0;
    // Земля впереди не выше и не ниже прыжка: оттуда всегда можно вернуться.
    const float Reach = FMath::Max(MaxDrop, JumpHeight - 10);
    double Z;
    const FVector Next = Ground + Dir * (ObolonHorse::Hoof + V * Dt);
    if (!Seat->FindFloor(FVector(Next.X, Next.Y, FloorAhead), Reach, Reach, Z)) return 0;
    FloorAhead = Z;
    return Left <= 0 ? 0.f : FMath::Min(FMath::Sqrt(6000 * Left), Left / FMath::Max(Dt, .001f));
}

// Голова выступает за капсулу: поворот не должен завести её в стену.
bool AObolonHorseCharacter::HeadFits(float Yaw) const
{
    const FVector Ground = Seat->GetGround(), Dir = FRotator(0, Yaw, 0).Vector();
    auto Free = [&](float At, float Up, float Size)
    {
        return !GetWorld()->OverlapBlockingTestByChannel(Ground + Dir * At + FVector(0, 0, Up), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Size), Seat->Query(TEXT("ObolonHorseHead")));
    };
    return Free(ObolonHorse::ChestAt, ObolonHorse::ChestUp, ObolonHorse::ChestSize) && Free(ObolonHorse::HeadAt, ObolonHorse::HeadUp, ObolonHorse::HeadSize);
}

float AObolonHorseCharacter::SafePace(float Sign)
{
    const FVector Ground = Seat->GetGround(), Dir = GetActorForwardVector() * Sign;
    const float V = FMath::Abs(Pace), Nose = Sign > 0 ? ObolonHorse::Head : ObolonHorse::Chest, Look = V * V / (2 * StopDeceleration) + V * .1f + 20;
    float Left = Look; // свободно до ближайшей преграды

    // Стены, заборы, деревья, люди: шары на высоте груди, головы и всадника. Всё ниже шага лошадь переступает.
    const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseAhead"));
    auto Sweep = [&](float Height, float Size, float Lead)
    {
        FHitResult Hit;
        const FVector From = Ground + FVector(0, 0, Height), Rise(0, 0, (Lead + Look) * FMath::Tan(FMath::DegreesToRadians(Anim.Slope * Sign))); // вдоль склона
        if (GetWorld()->SweepSingleByChannel(Hit, From, From + Dir * (Lead + Look) + Rise, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Size), Q) && Hit.ImpactNormal.Z < .7)
            Left = FMath::Min(Left, Hit.bStartPenetrating ? 0.f : Hit.Distance + Size - Lead);
    };
    Sweep(MaxStepHeight + 42, 34, ObolonHorse::Chest);
    if (Sign > 0) Sweep(ObolonHorse::HeadUp, ObolonHorse::HeadSize, ObolonHorse::Head);
    if (Seat->GetRider()) Sweep(RiddenHeight - 30, 25, ObolonHorse::RiderAt);

    // Здания, помещения, вода, край района и земля, которой ещё нет: четыре точки на тормозном пути.
    for (int32 K = 1; K <= 4; ++K)
    {
        const float D = Look * K / 4;
        if (D > Left) break;
        if (Seat->CheckPlace(FVector2D(Ground + Dir * (Nose + D)), Ground.Z) == EObolonMountBar::None) continue;
        Left = Look * (K - 1) / 4;
        break;
    }

    // Склон, лестница, обрыв: высота под ногами сейчас и на шаг вперёд.
    double Fore, Back;
    const FVector Step = Dir * FMath::Max(20.f, V * .12f);
    const float Up = MaxStepHeight + 25, Down = MaxDrop + 30;
    const bool bFore = Seat->FindFloor(Ground + Dir * ObolonHorse::Hoof + Step, Up, Down, Fore), bBack = Seat->FindFloor(Ground - Dir * ObolonHorse::Hoof + Step, Up, Down, Back);
    if (!bFore) return 0; // обрыв, высокая ступень или стена; развернуться можно на месте
    const float Slope = bBack ? FMath::RadiansToDegrees(FMath::Atan2(Fore - Back, 2. * ObolonHorse::Hoof)) : 0.f;
    if (FMath::Abs(Slope) > MaxSlopeAngle && FMath::Abs(Slope) > FMath::Abs(Anim.Slope) + .5f) return 0;
    Anim.Slope = FMath::Lerp(Anim.Slope, Slope * Sign, .2f);

    return Left <= 0 ? 0.f : FMath::Sqrt(2 * StopDeceleration * Left);
}

void AObolonHorseCharacter::UpdateGait()
{
    // Границы посередине между скоростями; запас не даёт аллюру дрожать на границе.
    const float V = Anim.Speed, Slack = 18, A = (Walk.Speed + Trot.Speed) / 2, B = (Trot.Speed + Gallop.Speed) / 2;
    const EObolonHorseGait Was = Anim.CurrentGait;
    auto Over = [&](float Edge, EObolonHorseGait From) { return V > Edge + (Was >= From ? -Slack : Slack); };
    Anim.CurrentGait = Over(B, EObolonHorseGait::Gallop) ? EObolonHorseGait::Gallop : Over(A, EObolonHorseGait::Trot) ? EObolonHorseGait::Trot
        : V > (Was >= EObolonHorseGait::Walk ? 4.f : 12.f) ? EObolonHorseGait::Walk : EObolonHorseGait::Idle;
}

// ---------------------------------------------------------------- Вид

// Клип чистый на своей скорости, переходы короткие: посередине между аллюрами ноги шли бы вразнобой.
float AObolonHorseCharacter::MixGaits(float V, float (&Share)[4]) const
{
    const float W = Walk.Speed, T = Trot.Speed, G = Gallop.Speed, C = FMath::Lerp(T, G, .41f); // кентер — между рысью и галопом
    auto Between = [V](float A, float B, float From, float To) { return FMath::SmoothStep(FMath::Lerp(A, B, From), FMath::Lerp(A, B, To), V); };
    const float ToTrot = Between(W, T, .26f, .74f), ToCanter = Between(T, C, .33f, .67f), ToGallop = Between(C, G, .3f, .65f);
    Share[0] = 1 - ToTrot;
    Share[1] = ToTrot * (1 - ToCanter);
    Share[2] = ToTrot * ToCanter * (1 - ToGallop);
    Share[3] = ToTrot * ToCanter * ToGallop;
    return Share[0] * Walk.Stride + Share[1] * Trot.Stride + Share[2] * FMath::Lerp(Trot.Stride, Gallop.Stride, .367f) + Share[3] * Gallop.Stride;
}

int32 AObolonHorseCharacter::TopGait(float V) const
{
    float Share[4];
    MixGaits(V, Share);
    int32 Top = 0;
    for (int32 I = 1; I < 4; ++I) if (Share[I] > Share[Top]) Top = I;
    return Top;
}

void AObolonHorseCharacter::Pose(float Dt)
{
    const EObolonHorseGait Now = Anim.CurrentGait;
    const FObolonGait& G = Of(Now);
    const bool bAir = Anim.bIsFalling;
    if (!bAir)
    {
        float Share[4];
        const float Cycles = Pace * Dt / MixGaits(FMath::Abs(Pace), Share);
        if (Anim.bIsMoving) HoofBeats(GetPhase(), Cycles, TopGait(FMath::Abs(Pace)));
        Phase = FMath::Fmod(Phase + Cycles * UE_TWO_PI + UE_TWO_PI, UE_TWO_PI);
        // Переступает на месте.
        Turned = Anim.Speed < 30 ? Turned + FMath::Abs(Anim.TurnRate) * Dt : 0;
        if (Turned > 24) { Turned = 0; Hoof(false, .35f); }
        // Остановилась после быстрой езды — отдувается.
        if (Anim.Speed > Trot.Speed + 150) bWasFast = true;
        else if (bWasFast && Anim.Speed < 20) { bWasFast = false; Say(Snort); }
    }
    if (Echo > 0 && (Echo -= Dt) <= 0) Hoof(true, .75f);
    AirLean = FMath::Lerp(AirLean, bAir ? FMath::Clamp(float(GetCharacterMovement()->Velocity.Z) * .025f, -12.f, 14.f) : 0.f, ObolonHorse::Ease(9, Dt));
    Dip = FMath::Lerp(Dip, 0.f, ObolonHorse::Ease(9, Dt));
    const float Move = bAir ? 0.f : FMath::Min(1.f, Anim.Speed / FMath::Max(1.f, Walk.Speed));
    // Шаг и рысь качают дважды за цикл, галоп — один раз.
    const float Wave = FMath::Sin(Phase * (Now == EObolonHorseGait::Gallop ? 1 : 2)) * G.Bob * Move;
    Arm->Bob = Wave * .45f - Dip * 10;
    const float Roll = FMath::Clamp(Anim.TurnRate * Anim.Speed * .00022f, -7.f, 7.f);
    if (bSkinned)
    {
        // Дальше работает анимация, седло едет на кости. Здесь только склон и наклон в повороте.
        GetMesh()->SetRelativeRotation(FRotator(Anim.Slope, 0, Roll).Quaternion() * FRotator(0, MeshYaw, 0).Quaternion());
        return;
    }

    Model->SetRelativeLocationAndRotation(FVector(0, 0, Wave * .5f - Dip * 7 - ObolonHorse::Tall), FRotator(Anim.Slope + AirLean + (Now == EObolonHorseGait::Gallop && !bAir ? FMath::Cos(Phase) * 4 : 0), 0, Roll));
    Seat->SetRelativeLocation(FVector(-8, 0, SaddleZ + Wave * .5f)); // седок пружинит сильнее лошади
    if (Neck) Neck->SetRelativeRotation(FRotator(-Wave * 1.2f - (Now == EObolonHorseGait::Gallop ? 12 : 0), FMath::Clamp(Anim.TurnRate * .25f, -18.f, 18.f), 0));
    // Сдвиг фазы ног: шаг — по одной, рысь — по диагонали, галоп — передние и задние парами.
    static const float Shift[3][4] = {{0, .5f, .75f, .25f}, {0, .5f, .5f, 0}, {0, .1f, .5f, .6f}};
    const int32 Row = FMath::Max(0, int32(Now) - 1);
    const float Swing = (Now == EObolonHorseGait::Gallop ? 40.f : Now == EObolonHorseGait::Trot ? 28.f : 20.f) * Move;
    for (int32 I = 0; I < Legs.Num(); ++I) if (Legs[I]) Legs[I]->SetRelativeRotation(FRotator(bAir ? (I < 2 ? 38.f : -34.f) : FMath::Sin(Phase + Shift[Row][I] * UE_TWO_PI) * Swing, 0, 0)); // в прыжке вытянуты вперёд и назад
}

FObolonRiderPose AObolonHorseCharacter::GetRiderPose() const
{
    FObolonRiderPose P;
    FTransform At = Seat->GetComponentTransform();
    if (bSkinned && GetMesh()->DoesSocketExist(SaddleSocket))
    {
        At = GetMesh()->GetSocketTransform(SaddleSocket);
        At.SetRotation(At.GetRotation() * SaddleTurn);
    }
    auto Point = [&](FName Socket, const FVector& Else)
    {
        return bSkinned && GetMesh()->DoesSocketExist(Socket) ? GetMesh()->GetSocketLocation(Socket) : At.TransformPositionNoScale(Else);
    };
    P.HandLeft = Point(HandSocketL, FVector(42, -9, 24));
    P.HandRight = Point(HandSocketR, FVector(42, 9, 24));
    P.FootLeft = Point(FootSocketL, FVector(10, -36, -66));
    P.FootRight = Point(FootSocketR, FVector(10, 36, -66));
    P.Hips = At.TransformPositionNoScale(FVector(0, 0, 8));
    // На рыси и галопе всадник подаётся вперёд, при остановке отклоняется.
    const float Forward = 3 + 13 * FMath::Min(1.f, Anim.Speed / FMath::Max(1.f, Gallop.Speed)) + FMath::Clamp(Anim.Acceleration * .012f, -9.f, 5.f);
    P.Body = FRotator(Anim.Slope * .4f - Forward - FMath::Max(0.f, AirLean) * .6f, GetActorRotation().Yaw, FMath::Clamp(Anim.TurnRate * Anim.Speed * .0003f, -9.f, 9.f));
    return P;
}

FText AObolonHorseCharacter::GetMountStatus() const
{
    static const TCHAR* Names[] = {TEXT("Стоит"), TEXT("Шаг"), TEXT("Рысь"), TEXT("Галоп")};
    return FText::FromString(FString::Printf(TEXT("%s, %.0f км/ч"), Names[FMath::Min(int32(Anim.CurrentGait), 3)], Anim.Speed * .036f));
}

// ---------------------------------------------------------------- Звук

void AObolonHorseCharacter::LoadSounds()
{
    const FString Folder = FPackageName::GetLongPackagePath(HorseMesh.GetLongPackageName());
    auto Load = [&Folder](const FString& Name) -> USoundBase*
    {
        const FString Package = Folder + TEXT("/S_Horse_") + Name;
        return FPackageName::DoesPackageExist(Package) ? LoadObject<USoundBase>(nullptr, *(Package + TEXT(".S_Horse_") + Name)) : nullptr;
    };
    for (int32 I = 1; I <= 16; ++I)
    {
        if (USoundBase* S = Load(FString::Printf(TEXT("Walk%d"), I))) SoftHooves.Add(S);
        if (USoundBase* S = Load(FString::Printf(TEXT("Run%d"), I))) HardHooves.Add(S);
    }
    Snort = Load(TEXT("Snort"));
    Neigh = Load(TEXT("Neigh"));
    auto Falloff = [this](float Near, float Far)
    {
        USoundAttenuation* A = NewObject<USoundAttenuation>(this);
        A->Attenuation.AttenuationShapeExtents = FVector(Near, 0, 0);
        A->Attenuation.FalloffDistance = Far;
        return A;
    };
    HoofFalloff = Falloff(550, 4500); // камера всадника внутри первого радиуса
    VoiceFalloff = Falloff(700, 8000);
    NeighAt = GetWorld()->GetTimeSeconds() + 8;
    GetWorldTimerManager().SetTimer(VoiceTimer, this, &AObolonHorseCharacter::Speak, FMath::FRandRange(4.f, float(VoicePause.Y)), false);
}

void AObolonHorseCharacter::Hoof(bool bHard, float Volume)
{
    const TArray<TObjectPtr<USoundBase>>& From = bHard && HardHooves.Num() ? HardHooves : SoftHooves;
    if (!From.Num()) return;
    int32 I = FMath::RandRange(0, From.Num() - 1);
    if (I == LastHoof) I = (I + 1) % From.Num(); // один и тот же удар подряд слышен как запись
    LastHoof = I;
    UGameplayStatics::PlaySoundAtLocation(this, From[I], Seat->GetGround() + FVector(0, 0, 10), Volume * HoofVolume * FMath::FRandRange(.85f, 1.f), FMath::FRandRange(.94f, 1.06f), 0, HoofFalloff);
}

void AObolonHorseCharacter::HoofBeats(float From, float Cycles, int32 Clip)
{
    // Фазы касаний из Tools/Mounts/horse_gaits.py; на рыси и посередине кентера две ноги бьют вместе.
    static const TArray<float> Beats[] = {{0, .25f, .5f, .75f}, {0, .5f}, {0, .315f, .6f}, {0, .13f, .4f, .54f}};
    static const float Volumes[] = {.5f, .65f, .8f, .95f};
    const float Way = Cycles < 0 ? -1.f : 1.f;
    for (const float Beat : Beats[FMath::Clamp(Clip, 0, 3)])
    {
        float Left = FMath::Fmod((Beat - From) * Way + 2, 1.f); // сколько осталось до удара
        if (Left < 1e-5f) Left = 1;                              // уже прозвучал
        if (Left <= FMath::Abs(Cycles)) Hoof(Clip > 0, Volumes[FMath::Clamp(Clip, 0, 3)]);
    }
}

void AObolonHorseCharacter::Say(USoundBase* Sound)
{
    if (!Sound || (Voice.IsValid() && Voice->IsPlaying())) return;
    if (Sound == Neigh) NeighAt = GetWorld()->GetTimeSeconds() + 45;
    Voice = UGameplayStatics::SpawnSoundAttached(Sound, GetMesh(), TEXT("Head"), FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, VoiceVolume, FMath::FRandRange(.96f, 1.05f), 0, VoiceFalloff);
}

void AObolonHorseCharacter::Speak()
{
    GetWorldTimerManager().SetTimer(VoiceTimer, this, &AObolonHorseCharacter::Speak, FMath::FRandRange(float(VoicePause.X), float(VoicePause.Y)), false);
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager || FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) > 8000) return; // никто не услышит
    const bool bFree = !Seat->GetRider();
    if (bFree && GetWorld()->GetTimeSeconds() > NeighAt && FMath::FRand() < .35f) Say(Neigh);
    else if (bFree || FMath::FRand() < .5f) Say(Snort);
}

// ---------------------------------------------------------------- Действие и сохранение

void AObolonHorseCharacter::OnUsed_Implementation(AActor* User)
{
    EnterVehicle(Cast<AObolonCharacter>(User));
}

void AObolonHorseCharacter::InteractAlternate(AActor* User)
{
    if (!Seat->IsTied() || Seat->GetRider()) return;
    Seat->Untie(true);
    Wake(true);
}

void AObolonHorseCharacter::GetInteractionData(const AActor* User, FObolonInteractionData& Data) const { Seat->Describe(User, Data); }
void AObolonHorseCharacter::Setup(const FObolonCellObject& Object) { Seat->Setup(Object); }

void AObolonHorseCharacter::SaveCellState(FObolonCellObjectState& State) const
{
    FObolonMountSaveState Own;
    Own.Kind = GetKind();
    Seat->Save(State, Own);
}

void AObolonHorseCharacter::LoadCellState(const FObolonCellObjectState& State)
{
    FObolonMountSaveState Own;
    HaltMount();
    Seat->Load(State, Own);
}
