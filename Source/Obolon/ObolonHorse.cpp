#include "ObolonHorse.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonHorseMind.h"
#include "ObolonMount.h"
#include "ObolonMountAnim.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonReins.h"
#include "ObolonRider.h"
#include "ObolonScabbard.h"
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
#include "Materials/MaterialInstanceDynamic.h"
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
    constexpr float HardStop = 2200;            // резче этого не остановиться: опоздал — удар
    constexpr float LieAt = 1.75f;              // с этой секунды клипа лежит: отсюда он поднимает лошадь после физики
    constexpr float CrashTime = 5.2f;           // длина клипов A_Horse_Crash*: CRASH в Tools/Mounts/horse_gaits.py
    float Ease(float Rate, float H) { return 1 - FMath::Exp(-Rate * H); }
    /** Насколько в лоб: 1 — прямо, 0 — вскользь. */
    float Into(const FVector& Dir, const FVector& Normal) { return FMath::Clamp(float(-(Dir | Normal.GetSafeNormal2D())), 0.f, 1.f); }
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

    auto Aim = [this, Capsule](const TCHAR* Name, const FVector& At, const FVector& Half, float Lean)
    {
        UBoxComponent* B = CreateDefaultSubobject<UBoxComponent>(Name);
        B->SetupAttachment(Capsule);
        B->SetRelativeLocationAndRotation(At - FVector(0, 0, ObolonHorse::Tall), FRotator(Lean, 0, 0));
        B->InitBoxExtent(Half);
        B->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        B->SetCollisionResponseToAllChannels(ECR_Ignore);
        B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        B->SetCanEverAffectNavigation(false);
        return B;
    };
    AimNeck = Aim(TEXT("AimNeck"), FVector(112, 0, 178), FVector(62, 20, 34), 28);
    AimLegs = Aim(TEXT("AimLegs"), FVector(0, 0, 42), FVector(78, 26, 42), 0);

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
    Seat->Saddle.MountTime = 1.1f;
    Seat->Saddle.DismountTime = .8f;
    Seat->Saddle.ViewPitch = -10;
    Mind = CreateDefaultSubobject<UObolonHorseMind>(TEXT("Mind"));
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
    if (Size != 1)
    {
        SetActorScale3D(FVector(Size)); // модель, капсула, корпус и недоуздок — вместе
        Seat->FootOffset *= Size;
        Seat->HalfSize *= Size;
        RiddenHeight += SaddleZ * (Size - 1); // всадник прежнего роста, но сидит выше или ниже
        for (FObolonGait* G : {&Walk, &Trot, &Gallop}) G->Stride *= Size; // копыта не скользят
    }
    LoadSounds();
    // Модель импортирует редактор при первом запуске (Tools/Mounts/UE_Horse.py): до этого её может не быть.
    if (!GetMesh()->GetSkeletalMeshAsset() && FPackageName::DoesPackageExist(HorseMesh.GetLongPackageName()))
    {
        GetMesh()->SetSkeletalMeshAsset(HorseMesh.LoadSynchronous());
        if (!GetMesh()->GetAnimClass()) GetMesh()->SetAnimInstanceClass(UObolonHorseMotion::StaticClass());
    }
    bSkinned = GetMesh()->GetSkeletalMeshAsset() != nullptr;
    Paint();
    MeshYaw = GetMesh()->GetRelativeRotation().Yaw;
    if (bSkinned)
    {
        // Кость повёрнута как угодно: запоминаем поворот до осей лошади в позе покоя.
        const FReferenceSkeleton& Bones = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton();
        if (const int32 Bone = Bones.FindBoneIndex(SaddleSocket); Bone != INDEX_NONE)
            SaddleTurn = (GetMesh()->GetRelativeRotation().Quaternion() * FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Bone).GetRotation()).Inverse();
        if (GetMesh()->DoesSocketExist(SaddleSocket)) Seat->SeatOn(GetMesh(), SaddleSocket);
        // Тело для падения: места костей в исходной позе.
        Limp.Init([&](FName Name, FVector& Place)
        {
            const int32 Bone = Bones.FindBoneIndex(Name);
            if (Bone != INDEX_NONE) Place = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Bone).GetLocation() * Size;
            return Bone != INDEX_NONE;
        });
        for (const FName& Name : FObolonHorseBody::Bones())
        {
            const int32 Bone = Bones.FindBoneIndex(Name);
            RestTurns.Add(Bone != INDEX_NONE ? FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Bone).GetRotation() : FQuat::Identity);
        }
        if (GetMesh()->DoesSocketExist(SaddleSocket))
        {
            Case = NewObject<UObolonScabbard>(this);
            Case->Hang(GetMesh(), SaddleSocket, SaddleTurn, Size);
            Case->SetItem(Stored);
            Case->OnChanged.AddWeakLambda(this, [this] { Seat->Touch(); if (auto* Mounts = UObolonMountSubsystem::Get(this)) Mounts->Forget(); });
        }
        Reins = NewObject<UObolonReins>(this);
        Reins->SetupAttachment(GetMesh());
        if (Reins->Bind(GetMesh()))
        {
            const TArray<FSkeletalMaterial>& Slots = GetMesh()->GetSkeletalMeshAsset()->GetMaterials();
            for (const FSkeletalMaterial& Slot : Slots) if (Slot.MaterialInterface && Slot.MaterialInterface->GetName().Contains(TEXT("Tack"))) Reins->SetMaterial(0, Slot.MaterialInterface);
            Reins->RegisterComponent();
        }
        else Reins = nullptr; // старая модель без уздечки: редактор обновит её при запуске
        return;
    }
    constexpr uint32 Hide = 0x7a4a2b, Dark = 0x2e1c12, Leather = 0x4a2a18;
    ObolonShape::Add(this, Model, 0, FVector(0, 0, 118), FVector(135, 46, 54), Hide);
    ObolonShape::Add(this, Model, 0, FVector(-8, 0, 147), FVector(50, 42, 8), Leather); // седло
    ObolonShape::Add(this, Model, 0, FVector(-78, 0, 112), FVector(10, 10, 62), Dark, FRotator(-14, 0, 0)); // хвост
    Neck = NewObject<USceneComponent>(this);
    Neck->SetupAttachment(Model);
    Neck->SetRelativeLocation(FVector(58, 0, 132));
    Neck->RegisterComponent();
    ObolonShape::Add(this, Neck, 0, FVector(20, 0, 28), FVector(30, 22, 78), Hide, FRotator(-36, 0, 0));
    ObolonShape::Add(this, Neck, 0, FVector(12, 0, 36), FVector(8, 8, 72), Dark, FRotator(-36, 0, 0)); // грива
    ObolonShape::Add(this, Neck, 0, FVector(58, 0, 58), FVector(56, 19, 24), Hide, FRotator(-24, 0, 0));
    for (int32 I = 0; I < 4; ++I)
    {
        USceneComponent* Hip = NewObject<USceneComponent>(this);
        Hip->SetupAttachment(Model);
        Hip->SetRelativeLocation(FVector(I < 2 ? 54 : -54, I % 2 ? 15 : -15, 96));
        Hip->RegisterComponent();
        ObolonShape::Add(this, Hip, 1, FVector(0, 0, -44), FVector(14, 14, 88), Hide);
        ObolonShape::Add(this, Hip, 1, FVector(0, 0, -91), FVector(16, 16, 10), Dark);
        Legs.Add(Hip);
    }
}

void AObolonHorseCharacter::Paint()
{
    const auto* Mounts = UObolonMountSubsystem::Get(this);
    const FObolonHorseCoat* C = Mounts ? Mounts->FindCoat(Coat) : nullptr;
    if (!C || !bSkinned) return;
    Coat = C->Name;
    const TArray<UMaterialInterface*> Skins = GetMesh()->GetMaterials();
    for (int32 I = 0; I < Skins.Num(); ++I)
    {
        if (!Skins[I] || Skins[I]->GetName().Contains(TEXT("Tack"))) continue;
        UMaterialInstanceDynamic* M = GetMesh()->CreateDynamicMaterialInstance(I);
        M->SetVectorParameterValue(TEXT("Body"), C->Body);
        M->SetVectorParameterValue(TEXT("Hair"), C->Hair);
        M->SetVectorParameterValue(TEXT("Points"), C->Points);
        M->SetVectorParameterValue(TEXT("White"), C->White);
        M->SetVectorParameterValue(TEXT("Marks"), FLinearColor(float(Marks.X), float(Marks.Y), float(Marks.Z), C->Patch));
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
    CrashAt = -1;
    if (bLimp) GetMesh()->BoundsScale = 1.6f;
    bLimp = false;
    LimpShare = 0;
    Limp.Stop();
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
    Mind->RiderChanged(Rider != nullptr);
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
    if (M->MovementMode == MOVE_None && !bLimp) M->SetMovementMode(MOVE_Walking);
    Dt = FMath::Min(Dt, .25f);
    if (CrashAt >= 0) { if (Reins) Reins->Hold(false); TickCrash(Dt); return; }
    const float Before = Pace, Yaw = GetActorRotation().Yaw;

    // Капсула не прошла столько, сколько хотели: упёрлась.
    const float Real = GetVelocity() | GetActorForwardVector();
    if (bPushed && M->IsMovingOnGround() && FMath::Abs(Pace) > 100 && FMath::Abs(Real) < FMath::Abs(Pace) * .5f)
    {
        const float Impact = Pace;
        Pace = Real;
        if (Wanted > EObolonHorseGait::Walk) Wanted = EObolonHorseGait::Walk;
        if (Seat->GetRider() && ThrowThreshold > 0 && Impact >= ThrowThreshold) { Crash(Impact); return; }
    }

    // Без всадника ведёт себя сама.
    const bool bCarries = Mind->IsCarrying(), bGoes = (!Seat->GetRider() || bCarries) && Mind->IsGoing(); // пьяного седока везёт сама
    if (bGoes)
    {
        Input = FObolonMountInput();
        Wanted = Mind->Lead(Dt, Input.Steer);
        Input.Throttle = Wanted != EObolonHorseGait::Idle ? 1 : 0;
    }
    else if (bAlone) { Input = FObolonMountInput(); Wanted = EObolonHorseGait::Idle; }
    bAlone = bGoes || bCarries;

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
        FAhead Ahead;
        const bool bBold = Sign > 0 && JumpCrashSpeed > 0 && FlyPace >= JumpCrashSpeed && Seat->GetRider();
        Pace = FlyPace == 0 ? 0.f : Sign * FMath::Min(FMath::Abs(FlyPace), AirPace(Sign, bBold, Dt, Ahead)); // над преградой темп вернётся
        if (bBold && Ahead.bSolid && Ahead.Left <= Pace * Dt + 2) { Crash(FlyPace); return; }
    }
    else if (Pace != 0)
    {
        // На полном ходу с нажатой W всадник гонит вперёд, и лошадь не бережётся. Отпустил или тормозит — старается остановиться.
        const float Sign = Pace < 0 ? -1.f : 1.f;
        const bool bFast = Pace > 0 && ThrowThreshold > 0 && Pace >= ThrowThreshold && Seat->GetRider();
        FAhead Ahead;
        const float Safe = SafePace(Sign, bFast && Input.Throttle > .1f && !Input.bBrake, Dt, Ahead);
        if (Ahead.bSolid && Ahead.Left <= FMath::Abs(Pace) * Dt + 2)
        {
            if (bFast && Ahead.Into > .5f) { Crash(Pace); return; }
            Pace = Sign * FMath::Min(FMath::Abs(Pace), FMath::Max(0.f, Ahead.Left) / FMath::Max(Dt, .001f));
        }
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
    if (Reins) Reins->Hold(Anim.bIsMounted);
    if (Anim.bIsMounted)
    {
        float Share[4];
        MixGaits(Anim.Speed, Share);
        for (int32 I = 0; I < 4; ++I) RideGaits[I] = FMath::Lerp(RideGaits[I], Share[I], ObolonHorse::Ease(7, Dt));
        RideAir = FMath::Lerp(RideAir, Anim.bIsFalling ? 1.f : 0.f, ObolonHorse::Ease(Anim.bIsFalling ? 11 : 6, Dt));
        RideTurn = FMath::Lerp(RideTurn, Anim.TurnRate, ObolonHorse::Ease(6, Dt));
    }
    if (Pace != 0) Seat->Track(false);

    // Оставленная лошадь остановилась: до следующей посадки кадр не тратит. Дыхание и ожидание — дело Animation Blueprint.
    Rest = !Anim.bIsMounted && !Mind->IsBusy() && Pace == 0 && M->IsMovingOnGround() ? Rest + Dt : 0;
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
    const FVector Ground = Seat->GetGround(), Dir = GetActorForwardVector() * Size * ObolonHorse::Hoof;
    if (Seat->FindFloor(Ground + Dir, 40, 60, Fore) && Seat->FindFloor(Ground - Dir, 40, 60, Back)) Anim.Slope = FMath::Lerp(Anim.Slope, FMath::RadiansToDegrees(float(FMath::Atan2(Fore - Back, 2. * Size * ObolonHorse::Hoof))), ObolonHorse::Ease(6, Dt));
    UpdateGait();
    Pose(Dt);
    if (!Seat->IsLed()) Pace = 0;
    Rest = 0;
}

void AObolonHorseCharacter::Shuffle()
{
    GetWorldTimerManager().SetTimer(ShuffleTimer, this, &AObolonHorseCharacter::Shuffle, FMath::FRandRange(11.f, 27.f), false);
    if (!Seat->IsTied() || Seat->IsLed() || Mind->IsBusy() || !GetMesh()->WasRecentlyRendered(1)) return; // никто не видит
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
    const bool bRider = Seat->GetRider() || bAlone, bGround = !GetCharacterMovement()->IsFalling();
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

float AObolonHorseCharacter::AirPace(float Sign, bool bBold, float Dt, FAhead& Ahead)
{
    const FVector Ground = Seat->GetGround(), Dir = GetActorForwardVector() * Sign;
    const float V = FMath::Abs(FlyPace), Nose = Sign > 0 ? Size * ObolonHorse::Head : Size * ObolonHorse::Chest, Look = V * V / 6000 + V * Dt + 20;
    Ahead.Left = Look; // свободно до ближайшей преграды
    const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseAir"));
    auto Sweep = [&](float Height, float Ball, float Lead)
    {
        FHitResult Hit;
        const FVector From = Ground + FVector(0, 0, Height);
        if (GetWorld()->SweepSingleByChannel(Hit, From, From + Dir * (Lead + Look), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Ball), Q) && Hit.ImpactNormal.Z < .7 && !Hit.bStartPenetrating && Hit.Distance + Ball - Lead < Ahead.Left)
            Ahead = {Hit.Distance + Ball - Lead, ObolonHorse::Into(Dir, Hit.ImpactNormal), true};
    };
    Sweep(42 * Size, 34 * Size, Size * ObolonHorse::Chest);  // поджатые ноги
    Sweep(105 * Size, 34 * Size, Size * ObolonHorse::Chest); // грудь
    if (Sign > 0) Sweep(Size * ObolonHorse::HeadUp, Size * ObolonHorse::HeadSize, Size * ObolonHorse::Head);
    if (Seat->GetRider()) Sweep(RiddenHeight - 30, 25, Size * ObolonHorse::RiderAt);
    if (bBold && Ahead.bSolid && Ahead.Into > .5f)
    {
        // Перелетит ли с верхней точки: ноги и грудь на той высоте, куда ещё поднимется.
        const float Climb = FMath::Max(0.f, float(GetCharacterMovement()->Velocity.Z)), Lift = Climb * Climb / (2 * -GetCharacterMovement()->GetGravityZ());
        for (const float Height : {42 * Size, 105 * Size})
        {
            FHitResult Hit;
            const FVector From = Ground + FVector(0, 0, Height + Lift);
            if (GetWorld()->SweepSingleByChannel(Hit, From, From + Dir * (Size * ObolonHorse::Chest + Ahead.Left + 40), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(34 * Size), Q) && Hit.ImpactNormal.Z < .7) return V; // нет: удара не избежать
        }
    }
    Ahead.bSolid = false; // перелетит или остановится: не удар
    if (Seat->CheckPlace(FVector2D(Ground + Dir * (Nose + V * Dt)), FloorAhead) != EObolonMountBar::None) return 0;
    // Земля впереди не выше и не ниже прыжка: оттуда всегда можно вернуться.
    const float Reach = FMath::Max(MaxDrop, JumpHeight - 10);
    double Z;
    const FVector Next = Ground + Dir * (Size * ObolonHorse::Hoof + V * Dt);
    if (!Seat->FindFloor(FVector(Next.X, Next.Y, FloorAhead), Reach, Reach, Z)) return 0;
    FloorAhead = Z;
    return Ahead.Left <= 0 ? 0.f : FMath::Min(FMath::Sqrt(6000 * Ahead.Left), Ahead.Left / FMath::Max(Dt, .001f));
}

// ---------------------------------------------------------------- Падение

void AObolonHorseCharacter::Crash(float Impact)
{
    if (CrashAt >= 0) return;
    // Валится туда, где ногам хватит места с другой стороны.
    const FVector Ground = Seat->GetGround(), Forward = GetActorForwardVector(), Right = GetActorRightVector();
    auto Room = [&](float Side)
    {
        return !GetWorld()->OverlapBlockingTestByChannel(Ground + Right * Side * 88 * Size + FVector(0, 0, 70 * Size), GetActorQuat(), ECC_Pawn, FCollisionShape::MakeBox(FVector(75, 42, 28) * Size), Seat->Query(TEXT("ObolonHorseFall")));
    };
    const bool bRoomLeft = Room(-1), bRoomRight = Room(1);
    bCrashLeft = bRoomLeft == bRoomRight ? FMath::FRand() < .5f : bRoomRight;
    CrashAt = 0;
    Pace = Steer = HoldBack = JumpWish = FlyPace = FallSpeed = Echo = Dip = 0;
    bPushed = bFlying = bWasFast = false;
    Wanted = EObolonHorseGait::Idle;
    Anim.Speed = Anim.Acceleration = Anim.TurnRate = 0;
    Anim.CurrentGait = EObolonHorseGait::Idle;
    Anim.bIsMoving = Anim.bIsStopping = Anim.bIsFalling = false;
    GetCharacterMovement()->MaxWalkSpeed = 1;
    Hoof(true, 1.2f);
    Thud(.8f);
    if (Neigh) { NeighAt = 0; Say(Neigh); }
    const float To = bCrashLeft ? -1.f : 1.f; // куда валится: вправо плюс
    if (Limp.IsReady())
    {
        const TArray<FName>& Names = FObolonHorseBody::Bones();
        const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseLimp"));
        Limp.Start([&](FName Name)
        {
            const FTransform Bone = GetMesh()->GetSocketTransform(Name);
            const int32 I = Names.Find(Name);
            return FTransform((Bone.GetRotation() * (I != INDEX_NONE ? RestTurns[I] : FQuat::Identity).Inverse()).GetNormalized(), Bone.GetLocation());
        }, Forward * Impact * .3 + FVector(0, 0, 110), Forward * (-2. * To) + Right * -.9 + FVector(0, 0, .4 * To), Ground + FVector(0, 0, 130),
            [&](const FVector& A, const FVector& B, float Ball, FVector& Hit, FVector& Normal) { return ObolonFall::Sweep(GetWorld(), Q, A, B, Ball, Hit, Normal); });
        bLimp = true;
        LimpShare = 0;
        GetCharacterMovement()->DisableMovement();
        GetMesh()->BoundsScale = 3; // тело уходит от точки актора, пока не встанет
        GetMesh()->UpdateBounds();
    }
    // Всадник летит вперёд и в сторону от падающей лошади.
    if (AObolonCharacter* Rider = Seat->GetRider()) Rider->Mount->ThrowOff(Forward * Impact * (bLimp ? .62 : .42) + Right * (bLimp ? -230. : -170.) * To + FVector(0, 0, bLimp ? 200 : 330), true);
    Wake(true);
}

void AObolonHorseCharacter::TickCrash(float Dt)
{
    if (bLimp)
    {
        const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseLimp"));
        Limp.Step(Dt, [&](const FVector& A, const FVector& B, float Ball, FVector& Hit, FVector& Normal) { return ObolonFall::Sweep(GetWorld(), Q, A, B, Ball, Hit, Normal); });
        LimpShare = FMath::Min(1.f, LimpShare + Dt / .14f);
        CrashAt = FMath::Min(Limp.GetTime(), ObolonHorse::LieAt - .01f); // клип под физикой нужен только хвосту и гриве
        if (const float Hit = Limp.TakeHit(); Hit > 500 && (Echo -= Dt) <= 0) { Thud(FMath::Clamp(Hit / 1100, .5f, 1.4f)); Echo = .18f; }
        else Echo -= Dt;
        if ((Limp.GetTime() > 1 && Limp.GetStill() > .25f) || Limp.GetTime() > 2.5f) EndLimp();
        return;
    }
    // Клип поднимает лошадь из того положения, в котором её оставила физика.
    LimpShare = FMath::Max(0.f, LimpShare - Dt / .8f);
    const float Was = CrashAt;
    CrashAt += Dt;
    auto Passed = [&](float At) { return Was < At && CrashAt >= At; };
    if (Passed(.74f)) Thud(1.2f);                                                     // тело на земле
    for (const float At : {3.2f, 3.32f, 3.62f, 4.62f, 4.77f, 4.92f, 5.07f}) if (Passed(At)) Hoof(false, .55f); // встаёт и переступает
    if (Passed(4.35f)) Say(Snort);                                                    // отряхивается
    if (!bSkinned) // временная модель просто ложится
    {
        const float Lie = FMath::SmoothStep(.15f, .75f, CrashAt) * (1 - FMath::SmoothStep(2.3f, 3.9f, CrashAt));
        Model->SetRelativeLocationAndRotation(FVector(0, 0, 30 * Lie - ObolonHorse::Tall), FRotator(0, 0, (bCrashLeft ? -85 : 85) * Lie));
    }
    if (CrashAt >= ObolonHorse::CrashTime) { CrashAt = -1; Echo = 0; }
}

bool AObolonHorseCharacter::Fits(const FVector& Ground, float Yaw) const
{
    const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseRise"));
    const FQuat Turn = FRotator(0, Yaw, 0).Quaternion();
    // Корпус от хвоста до кончика морды и капсула. Лошадь встаёт там, где потом сможет стоять.
    const float Rump = -86 * Size, Middle = (Size * ObolonHorse::Head + Rump) / 2, Half = (Size * ObolonHorse::Head - Rump) / 2;
    return !GetWorld()->OverlapBlockingTestByChannel(Ground + Turn.RotateVector(FVector(Middle, 0, 125 * Size)), Turn, ECC_Pawn, FCollisionShape::MakeBox(FVector(Half, 26 * Size, 72 * Size)), Q)
        && !GetWorld()->OverlapBlockingTestByChannel(Ground + FVector(0, 0, Size * ObolonHorse::Tall + 4), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Size * ObolonHorse::Radius, Size * ObolonHorse::Tall - 2), Q)
        && Seat->CheckPlace(FVector2D(Ground), Ground.Z) == EObolonMountBar::None;
}

void AObolonHorseCharacter::EndLimp()
{
    bLimp = false;
    bCrashLeft = Limp.IsOnLeft();
    CrashAt = ObolonHorse::LieAt;
    const float Side = bCrashLeft ? -1.f : 1.f;
    const FVector Home = Seat->GetGround(), Lies = Limp.GetTrunk(), Way = Limp.GetForward();
    const float HomeYaw = float(GetActorRotation().Yaw);
    // В клипе лежащий корпус сдвинут от точки актора и чуть повёрнут: вычитаем это, чтобы переход был на месте.
    const float LiesYaw = FMath::Abs(Way.Z) < .8 ? float(Way.Rotation().Yaw) - 9.5f * Side : HomeYaw;
    auto Try = [&](const FVector2D& Shift, float Yaw)
    {
        const FVector Want = Lies - FRotator(0, Yaw, 0).RotateVector(FVector(-21, 7 * Side, 0) * Size) + FVector(Shift, 0);
        double Z;
        if (!Seat->FindFloor(FVector(Want.X, Want.Y, Home.Z), 90, 90, Z) || !Fits(FVector(Want.X, Want.Y, Z), Yaw)) return false;
        SetActorLocationAndRotation(FVector(Want.X, Want.Y, Z + Size * ObolonHorse::Tall + 2), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
        return true;
    };
    // У стены: сначала шаг в сторону, потом поворот. Если тесно везде, встаёт там, где врезалась.
    bool bFound = false;
    for (const float Off : {0.f, 25.f, -25.f, 50.f, -50.f, 80.f, -80.f, 120.f, -120.f, 180.f})
    {
        for (int32 Ring = 0; Ring <= 4 && !bFound; ++Ring)
            for (int32 I = 0; I < (Ring ? 8 : 1) && !bFound; ++I) bFound = Try(FVector2D(FRotator(0, I * 45, 0).Vector()) * (Ring * 28), LiesYaw + Off);
        if (bFound) break;
    }
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    GetMesh()->BoundsScale = 1.6f;
    Seat->Track(false);
}

bool AObolonHorseCharacter::GetLimp(float& Share, TArray<FQuat>& Turns, FVector& Pelvis) const
{
    Share = FMath::SmoothStep(0.f, 1.f, LimpShare);
    if (Share <= 0 || !Limp.IsActive()) return false;
    const FTransform Model_ = GetMesh()->GetComponentTransform();
    Limp.GetTurns(Turns);
    for (int32 I = 0; I < Turns.Num(); ++I) Turns[I] = (Model_.GetRotation().Inverse() * Turns[I] * RestTurns[I]).GetNormalized();
    Pelvis = Model_.InverseTransformPosition(Limp.GetPelvisBone());
    return true;
}

void AObolonHorseCharacter::GetFallBalls(TArray<FObolonRagdoll::FBall>& Out) const
{
    Out.Reset();
    if (bLimp) Limp.GetBalls(Out);
}

// Голова выступает за капсулу: поворот не должен завести её в стену.
bool AObolonHorseCharacter::HeadFits(float Yaw) const
{
    const FVector Ground = Seat->GetGround(), Dir = FRotator(0, Yaw, 0).Vector();
    auto Free = [&](float At, float Up, float Ball)
    {
        return !GetWorld()->OverlapBlockingTestByChannel(Ground + Dir * At + FVector(0, 0, Up), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Ball), Seat->Query(TEXT("ObolonHorseHead")));
    };
    return Free(Size * ObolonHorse::ChestAt, Size * ObolonHorse::ChestUp, Size * ObolonHorse::ChestSize) && Free(Size * ObolonHorse::HeadAt, Size * ObolonHorse::HeadUp, Size * ObolonHorse::HeadSize);
}

float AObolonHorseCharacter::SafePace(float Sign, bool bBold, float Dt, FAhead& Ahead)
{
    const FVector Ground = Seat->GetGround(), Dir = GetActorForwardVector() * Sign;
    const float V = FMath::Abs(Pace), Nose = Sign > 0 ? Size * ObolonHorse::Head : Size * ObolonHorse::Chest, Look = V * V / (2 * StopDeceleration) + V * .1f + 20;
    float Left = Look; // свободно до ближайшей преграды
    constexpr float Beyond = 250; // контур здания в сетке грубее стены: смотрим, есть ли она за ним
    Ahead.Left = Look + Beyond;

    // Стены, заборы, деревья, люди: шары на высоте груди, головы и всадника. Всё ниже шага лошадь переступает.
    const FCollisionQueryParams Q = Seat->Query(TEXT("ObolonHorseAhead"));
    auto Sweep = [&](float Height, float Ball, float Lead)
    {
        FHitResult Hit;
        const FVector From = Ground + FVector(0, 0, Height), Rise(0, 0, (Lead + Look + Beyond) * FMath::Tan(FMath::DegreesToRadians(Anim.Slope * Sign))); // вдоль склона
        if (!GetWorld()->SweepSingleByChannel(Hit, From, From + Dir * (Lead + Look + Beyond) + Rise, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Ball), Q) || Hit.ImpactNormal.Z >= .7) return;
        const float D = Hit.bStartPenetrating ? 0.f : Hit.Distance + Ball - Lead;
        if (D < Ahead.Left) Ahead = {D, ObolonHorse::Into(Dir, Hit.ImpactNormal), true};
    };
    Sweep(MaxStepHeight + 42 * Size, 34 * Size, Size * ObolonHorse::Chest);
    if (Sign > 0) Sweep(Size * ObolonHorse::HeadUp, Size * ObolonHorse::HeadSize, Size * ObolonHorse::Head);
    if (Seat->GetRider()) Sweep(RiddenHeight - 30, 25, Size * ObolonHorse::RiderAt);

    const bool bCharge = bBold && Ahead.bSolid && Ahead.Into > .5f; // в лоб и на полном ходу
    if (!bCharge) Left = FMath::Min(Left, Ahead.Left);
    bool bEdge = false;

    // Здания, помещения, вода, край района и земля, которой ещё нет: четыре точки на тормозном пути.
    for (int32 K = 1; K <= 4; ++K)
    {
        const float D = Look * K / 4;
        if (D > Left) break;
        const EObolonMountBar Bar = Seat->CheckPlace(FVector2D(Ground + Dir * (Nose + D)), Ground.Z);
        if (Bar == EObolonMountBar::None || (Bar == EObolonMountBar::Wall && bCharge && Ahead.Left < D + Beyond)) continue; // за контуром настоящая стена
        Left = Look * (K - 1) / 4;
        bEdge = Bar == EObolonMountBar::Edge;
        break;
    }

    // Склон, лестница, обрыв: высота под ногами сейчас и на шаг вперёд.
    double Fore, Back;
    const FVector Step = Dir * FMath::Max(20.f, V * .12f);
    const float Up = MaxStepHeight + 25, Down = MaxDrop + 30;
    const bool bFore = Seat->FindFloor(Ground + Dir * Size * ObolonHorse::Hoof + Step, Up, Down, Fore), bBack = Seat->FindFloor(Ground - Dir * Size * ObolonHorse::Hoof + Step, Up, Down, Back);
    // Уступ выше шага, но ниже груди: на полном ходу спотыкается.
    if (double Near; bBold && bFore && Fore > Ground.Z + MaxStepHeight && Seat->FindFloor(Ground + Dir * (Size * ObolonHorse::Hoof - 30) + Step, Up, Down, Near) && Fore - Near > MaxStepHeight - 2)
    {
        Ahead = {0, 1, true};
        return V;
    }
    if (!bFore)
    {
        // Обрыв, высокая ступень или стена; развернуться можно на месте. С полного хода у самой стены мгновенно не встать.
        if (ThrowThreshold <= 0 || V < ThrowThreshold || !Ahead.bSolid || Ahead.Left > 200) return 0;
        return bCharge ? V : V - ObolonHorse::HardStop * Dt;
    }
    const float Slope = bBack ? FMath::RadiansToDegrees(FMath::Atan2(Fore - Back, 2. * Size * ObolonHorse::Hoof)) : 0.f;
    if (FMath::Abs(Slope) > MaxSlopeAngle && FMath::Abs(Slope) > FMath::Abs(Anim.Slope) + .5f) return 0;
    Anim.Slope = FMath::Lerp(Anim.Slope, Slope * Sign, .2f);

    const float Safe = Left <= 0 ? 0.f : FMath::Sqrt(2 * StopDeceleration * Left);
    // Перед краем останавливается всегда; перед твёрдым — насколько хватает ног.
    return bEdge ? Safe : FMath::Max(Safe, V - ObolonHorse::HardStop * Dt);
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
    ObolonRider::FHorse H;
    H.Saddle = FTransform(At.GetRotation(), At.GetLocation());
    H.Rein[0] = Point(HandSocketL, FVector(42, -9, 24));
    H.Rein[1] = Point(HandSocketR, FVector(42, 9, 24));
    H.Stirrup[0] = Point(FootSocketL, FVector(10, -36, -66));
    H.Stirrup[1] = Point(FootSocketR, FVector(10, 36, -66));
    for (int32 I = 0; I < 4; ++I) H.Gaits[I] = RideGaits[I];
    H.Move = FMath::SmoothStep(0.f, 60.f, Anim.Speed);
    H.Phase = GetPhase();
    H.Acceleration = Anim.Acceleration;
    H.TurnRate = RideTurn;
    H.Slope = Anim.Slope;
    H.Yaw = float(GetActorRotation().Yaw);
    H.Air = RideAir;
    H.Leap = LeapAt;
    H.Time = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 3600.));
    return ObolonRider::OnHorse(H);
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

void AObolonHorseCharacter::Thud(float Volume)
{
    if (SoftHooves.Num()) UGameplayStatics::PlaySoundAtLocation(this, SoftHooves[FMath::RandRange(0, SoftHooves.Num() - 1)], Seat->GetGround() + FVector(0, 0, 20), Volume * HoofVolume * 1.4f, FMath::FRandRange(.42f, .5f), 0, HoofFalloff);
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
    Voice = UGameplayStatics::SpawnSoundAttached(Sound, GetMesh(), TEXT("Head"), FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, VoiceVolume, FMath::FRandRange(.96f, 1.05f) / Size, 0, VoiceFalloff);
}

void AObolonHorseCharacter::Speak()
{
    GetWorldTimerManager().SetTimer(VoiceTimer, this, &AObolonHorseCharacter::Speak, FMath::FRandRange(float(VoicePause.X), float(VoicePause.Y)), false);
    if (CrashAt >= 0) return;
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager || FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) > 8000) return; // никто не услышит
    const bool bFree = !Seat->GetRider();
    if (bFree && GetWorld()->GetTimeSeconds() > NeighAt && FMath::FRand() < .35f) Say(Neigh);
    else if (bFree || FMath::FRand() < .5f) Say(Snort);
}

void AObolonHorseCharacter::Answer() { Say(Snort); }

void AObolonHorseCharacter::Startle()
{
    if (Voice.IsValid()) Voice->Stop();
    Say(Neigh);
    if (Seat->IsTied() && Seat->Fidget(FVector2D(FMath::FRandRange(-24.f, -10.f), FMath::FRandRange(-14.f, 14.f)), FMath::FRandRange(-9.f, 9.f), .7f)) Wake(true);
}

// ---------------------------------------------------------------- Действие и сохранение

void AObolonHorseCharacter::FillCard(const AActor* User, FObolonCard& Card) const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    Mind->FillCard(Who, Card);
    FObolonInteractionData Sit;
    Seat->Describe(User, Sit);
    Card.Add(TEXT("Mount"), EObolonInteractionType::Mount, Sit.ActionText, Mind->IsBusy() ? FText::FromString(TEXT("Подождите")) : Sit.bEnabled ? FText() : Sit.FailureText);
    if (Case)
    {
        const FText What = Case->GetAction(Who);
        FText Why = What.IsEmpty() ? FText::FromString(TEXT("Класть нечего")) : !Case->IsBeside(Who) ? FText::FromString(TEXT("Подойдите к седлу справа")) : Case->WhyNot(Who);
        Card.Add(TEXT("Case"), EObolonInteractionType::Storage, What.IsEmpty() ? FText::FromString(TEXT("Чехол у седла")) : What, Why);
    }
    if (Seat->IsTied()) Card.Add(TEXT("Alternate"), EObolonInteractionType::Use, Seat->UntieText, Seat->IsLed(true) ? FText::FromString(TEXT("Подождите")) : FText());
}

void AObolonHorseCharacter::PickAction(AActor* User, FName Id)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (Id == TEXT("Mount")) EnterVehicle(Who);
    else if (Id == TEXT("Case")) { if (Case) Case->UseBeside(Who); }
    else Mind->Pick(Who, Id);
}

// Ласка, корм и чехол сами ставят героя лицом к своему месту.
bool AObolonHorseCharacter::WantsFacing(const AActor* User, FName Action) const
{
    if (Action == TEXT("Main")) return !Case || !(Case->IsBusy() || Case->IsReached(User));
    return Action == TEXT("Mount") || Action == TEXT("Alternate");
}

void AObolonHorseCharacter::OnUsed_Implementation(AActor* User)
{
    if (Case && Case->IsReached(User)) { Case->UseBeside(Cast<AObolonCharacter>(User)); return; }
    EnterVehicle(Cast<AObolonCharacter>(User));
}

void AObolonHorseCharacter::InteractAlternate(AActor* User)
{
    if (!Seat->IsTied() || Seat->GetRider()) return;
    Mind->StopCare();
    Seat->Untie(true);
    Wake(true);
}

void AObolonHorseCharacter::GetInteractionData(const AActor* User, FObolonInteractionData& Data) const
{
    Seat->Describe(User, Data);
    if (!Case || !Case->IsReached(User)) return;
    Data.bEnabled = true;
    Data.FailureText = FText();
    Case->Describe(User, Data);
}

void AObolonHorseCharacter::Setup(const FObolonCellObject& Object)
{
    Seat->Setup(Object);
    Coat = FName(*Object.Param(TEXT("Coat")));
    Size = FMath::Clamp(float(Object.Number(TEXT("Size"), 1)), .8f, 1.2f);
    TArray<FString> Three;
    Object.Param(TEXT("Marks")).ParseIntoArray(Three, TEXT(" "));
    for (int32 I = 0; I < FMath::Min(3, Three.Num()); ++I) Marks[I] = FMath::Clamp(FCString::Atod(*Three[I]), 0., 1.);
    Mind->Setup(Object);
    Seat->MountName = Mind->GetName();
}

void AObolonHorseCharacter::SaveCellState(FObolonCellObjectState& State) const
{
    FObolonMountSaveState Own;
    Own.Kind = GetKind();
    Own.Scabbard = Case ? Case->GetItem() : Stored;
    Mind->Save(Own);
    Seat->Save(State, Own);
}

void AObolonHorseCharacter::LoadCellState(const FObolonCellObjectState& State)
{
    FObolonMountSaveState Own;
    HaltMount();
    if (Case) Case->Finish(); // раньше Seat->Load: конец движения помечает лошадь тронутой
    Seat->Load(State, Own);
    Stored = Own.Scabbard;
    Mind->Load(Own);
    if (Case) Case->SetItem(Stored);
    if (auto* Mounts = UObolonMountSubsystem::Get(this)) Mounts->Forget();
}
