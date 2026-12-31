#include "ObolonScooter.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonInteract.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonStand.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "TimerManager.h"
#include "ObolonRider.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

// ---------------------------------------------------------------- Движение

namespace ObolonScooter
{
    constexpr float MaxStep = 1.f / 60, Gravity = 980;
    /** Доля пути к цели за время H: одинакова при любой частоте кадров. */
    float Ease(float Rate, float H) { return 1 - FMath::Exp(-Rate * H); }
    float Toward(float Value, float To, float By) { return Value < To ? FMath::Min(To, Value + By) : FMath::Max(To, Value - By); }
}

void UObolonScooterMovementComponent::Halt()
{
    Input = FObolonMountInput();
    Speed = Throttle = Steer = YawRate = Pitch = Sink = Gain = HoldBack = Climb = AirTime = JumpWish = Squat = Uneven = Tilt = Miss = 0;
    Velocity = FVector::ZeroVector;
    bWheels = bAir = bPull = false;
}

void UObolonScooterMovementComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    UObolonMountSeat* Seat = M ? M->GetSeat() : nullptr;
    if (!UpdatedComponent || !Seat || ShouldSkipUpdate(Dt) || !Seat->Settle()) return;
    Dt = FMath::Min(Dt, .25f);
    const float Before = Speed;
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Dt / ObolonScooter::MaxStep - .01f));
    for (int32 I = 0; I < Steps; ++I) Step(Dt / Steps, *Seat);
    JumpWish = FMath::Max(0.f, JumpWish - Dt);
    Gain = FMath::Lerp(Gain, (Speed - Before) / Dt, ObolonScooter::Ease(8, Dt));
    Velocity = UpdatedComponent->GetForwardVector() * Speed + FVector(0, 0, bAir ? Climb : 0.f);
    UpdateComponentVelocity();
}

void UObolonScooterMovementComponent::Body(const UObolonMountSeat& Seat, FCollisionShape& Shape, float& Lift, float Shrink) const
{
    // Одно колесо на уступе: корпус не должен считать этот уступ преградой, иначе за ним не заметит настоящую.
    const float Low = MaxStepHeight + 4 + FMath::Max(0.f, Uneven - MaxStepHeight), High = FMath::Max(Low + 10, Seat.GetRider() ? RiddenHeight : EmptyHeight);
    Shape = FCollisionShape::MakeBox(FVector(Seat.HalfSize.X - Shrink, Seat.HalfSize.Y, (High - Low) / 2));
    Lift = (High + Low) / 2;
}

bool UObolonScooterMovementComponent::Fits(const UObolonMountSeat& Seat, const FQuat& Turn, float Shrink) const
{
    FCollisionShape Shape;
    float Lift;
    Body(Seat, Shape, Lift, Shrink);
    return !GetWorld()->OverlapBlockingTestByChannel(Seat.GetGround() + Turn.GetUpVector() * Lift, Turn, ECC_Pawn, Shape, Seat.Query(TEXT("ObolonScooterTurn")));
}

bool UObolonScooterMovementComponent::CanTurn(const UObolonMountSeat& Seat, float From, float To) const
{
    const FQuat Now = FRotator(Pitch, From, 0).Quaternion(), Next = FRotator(Pitch, To, 0).Quaternion();
    if (Fits(Seat, Next)) return true;
    if (Fits(Seat, Now)) return false;
    // Уже касается: чуть-чуть можно, чтобы отвернуться, глубже — нет.
    return Fits(Seat, Next, 12) || !Fits(Seat, Now, 12);
}

/** Здание в сетке — клетки по 0,75 м без нормали: складываем направления, где свободно. */
FVector UObolonScooterMovementComponent::GridNormal(const UObolonMountSeat& Seat, const FVector2D& P, const FVector2D& Dir) const
{
    FVector2D Sum = FVector2D::ZeroVector;
    const double Z = Seat.GetGround().Z;
    for (int32 K = 0; K < 12; ++K)
    {
        const FVector2D D(FMath::Cos(K * UE_PI / 6), FMath::Sin(K * UE_PI / 6));
        if (Seat.CheckPlace(P + D * 160, Z) != EObolonMountBar::Wall) Sum += D;
    }
    Sum = Sum.GetSafeNormal();
    return FVector(Sum.IsNearlyZero() || (Sum | Dir) > 0 ? -Dir : Sum, 0);
}

bool UObolonScooterMovementComponent::Blocked(const UObolonMountSeat& Seat, const FVector2D& Delta, float Rise, double FloorZ, FVector& Normal, bool& bHard) const
{
    const FVector Ground = Seat.GetGround();
    const FRotator Turn(Pitch, UpdatedComponent->GetComponentRotation().Yaw, 0);
    const FVector2D Dir(FRotator(0, Turn.Yaw, 0).Vector()), Side(-Dir.Y, Dir.X), Way = Delta.GetSafeNormal(), To = FVector2D(Ground) + Delta;
    Normal = FVector(-Way, 0);
    bHard = false;

    // Здания, помещения, вода, край района — передними по ходу углами.
    const double Nose = (Way | Dir) < 0 ? -Seat.HalfSize.X : Seat.HalfSize.X;
    for (double V : {-1., 0., 1.})
    {
        const FVector2D Corner = To + Dir * Nose + Side * (V * Seat.HalfSize.Y);
        const EObolonMountBar Bar = Seat.CheckPlace(Corner, FloorZ);
        if (Bar == EObolonMountBar::None) continue;
        bHard = Bar == EObolonMountBar::Wall;
        if (bHard) Normal = GridNormal(Seat, Corner, Way);
        return true;
    }

    // Стены, столбы, деревья, люди, высокие бордюры.
    FCollisionShape Shape;
    float Lift;
    Body(Seat, Shape, Lift);
    const FQuat Q = Turn.Quaternion();
    const FVector Up = Q.GetUpVector() * Lift;
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit, Ground + Up, Ground + Up + FVector(Delta, Rise), Q, ECC_Pawn, Shape, Seat.Query(TEXT("ObolonScooterMove"))))
    {
        // Уже касаемся (кто-то подошёл вплотную): наружу можно, глубже нет. Пологий пол не преграда, его проверят колёса.
        const FVector N = Hit.bStartPenetrating ? FVector(Hit.Normal) : FVector(Hit.ImpactNormal);
        const FVector Flat = FVector(N.X, N.Y, 0).GetSafeNormal();
        if (N.Z < .7 && (Flat | FVector(Way, 0)) < (Hit.bStartPenetrating ? 0. : .02))
        {
            bHard = !Hit.bStartPenetrating;
            if (!Flat.IsNearlyZero()) Normal = Flat;
            return true;
        }
    }
    return false;
}

bool UObolonScooterMovementComponent::TryMove(const UObolonMountSeat& Seat, const FVector2D& Delta, FVector& Normal, bool& bHard)
{
    const FVector Ground = Seat.GetGround();
    const FVector2D Dir(UpdatedComponent->GetForwardVector()), To = FVector2D(Ground) + Delta;
    const float Rise = FMath::Tan(FMath::DegreesToRadians(Pitch)) * float(Delta | Dir);
    if (Blocked(Seat, Delta, Rise, Ground.Z, Normal, bHard)) return false;

    // Колёса: у каждого своя высота, отсюда наклон.
    const bool bFirst = !bWheels; // после переноса высоты колёс ещё не измерены
    if (bFirst) Front = Rear = Ground.Z;
    const float Search = bFirst ? 20.f : 0.f;
    double F, R;
    if (!Seat.FindFloor(FVector(To + Dir * WheelReach, Front), MaxStepHeight + 1 + Search, MaxDrop + Search, F)) return false;
    if (!Seat.FindFloor(FVector(To - Dir * WheelReach, Rear), MaxStepHeight + 1 + Search, MaxDrop + Search, R)) return false;
    const float Slope = FMath::RadiansToDegrees(FMath::Atan2(F - R, 2. * WheelReach));
    if (!bFirst && FMath::Abs(Slope) > MaxSlopeAngle && FMath::Abs(Slope) > FMath::Abs(Pitch)) return false; // круто или лестница; назад — можно

    const double Z = (F + R) / 2;
    Sink += Ground.Z + Rise - Z;
    Sink = FMath::Clamp(Sink, -30.f, 30.f);
    bWheels = true;
    Front = F;
    Rear = R;
    Uneven = float(FMath::Abs(F - R));
    Pitch = Slope;
    UpdatedComponent->SetWorldLocation(FVector(To, Z + Seat.FootOffset), false, nullptr, ETeleportType::TeleportPhysics);
    return true;
}

// ---------------------------------------------------------------- Прыжок

bool UObolonScooterMovementComponent::Wheels(const UObolonMountSeat& Seat, const FVector2D& P, double& F, double& R) const
{
    // Скачок земли больше прыжка — не лететь туда: оттуда потом не выбраться. На склоне высота меняется понемногу и не мешает.
    const FVector2D Dir(UpdatedComponent->GetForwardVector());
    const float Reach = FMath::Max(MaxDrop, JumpHeight - 8);
    return Seat.FindFloor(FVector(P + Dir * WheelReach, Front), Reach, Reach, F) && Seat.FindFloor(FVector(P - Dir * WheelReach, Rear), Reach, Reach, R);
}

void UObolonScooterMovementComponent::Leap(const UObolonMountSeat& Seat)
{
    const FVector Ground = Seat.GetGround();
    if (!bWheels) Front = Rear = Ground.Z;
    double F, R;
    if (Wheels(Seat, FVector2D(Ground), F, R)) { Front = F; Rear = R; }
    if (Input.Throttle > 0) Speed = FMath::Max(Speed, JumpPush);
    else if (Input.Throttle < 0 && Speed <= 0) Speed = -JumpPush;
    Climb = FMath::Sqrt(2 * ObolonScooter::Gravity * JumpHeight);
    AirTime = JumpWish = HoldBack = 0;
    bAir = true;
}

bool UObolonScooterMovementComponent::TryFly(const UObolonMountSeat& Seat, const FVector2D& Delta, FVector& Normal, bool& bHard)
{
    const FVector Ground = Seat.GetGround();
    if (Blocked(Seat, Delta, 0, (Front + Rear) / 2, Normal, bHard)) return false;
    double F, R;
    if (!Wheels(Seat, FVector2D(Ground) + Delta, F, R)) return false;
    Front = F;
    Rear = R;
    UpdatedComponent->SetWorldLocation(UpdatedComponent->GetComponentLocation() + FVector(Delta, 0), false, nullptr, ETeleportType::TeleportPhysics);
    return true;
}

void UObolonScooterMovementComponent::Fly(float H, const UObolonMountSeat& Seat)
{
    using namespace ObolonScooter;
    AirTime += H;
    if (Speed != 0)
    {
        const FVector2D Way = FVector2D(UpdatedComponent->GetForwardVector()) * (Speed < 0 ? -1 : 1);
        FVector N;
        bool bHard;
        if (!TryFly(Seat, Way * (FMath::Abs(Speed) * H), N, bHard))
        {
            // Уступ, который останется внизу, в том числе под приподнятым колесом: ждём высоты и не теряем скорость.
            bool bClears = false;
            if (Climb > 0)
            {
                FCollisionShape Shape;
                float Lift;
                Body(Seat, Shape, Lift);
                const FQuat Q = FRotator(0, UpdatedComponent->GetComponentRotation().Yaw, 0).Quaternion();
                bClears = !GetWorld()->OverlapBlockingTestByChannel(Seat.GetGround() + FVector(Way * 15, Lift + Climb * Climb / (2 * Gravity)), Q, ECC_Pawn, Shape, Seat.Query(TEXT("ObolonScooterClear")));
            }
            if (!bClears)
            {
                const float Into = bHard ? float(FMath::Max(0., -(FVector(Way, 0) | N))) : 1.f, Impact = Into * FMath::Abs(Speed);
                const FVector2D Along = (Way - FVector2D(N) * (Way | FVector2D(N))).GetSafeNormal();
                if (bHard && Seat.GetRider() && Impact >= FallThreshold * TopShare)
                {
                    Speed = 0;
                    OnCrash.Broadcast(Impact, N); // самокат падает дальше без седока
                }
                else if (Into > .64f)
                {
                    Speed = 0;
                    if (Seat.GetRider() && Impact > 120) OnBump.Broadcast(Impact);
                }
                else
                {
                    Speed *= FMath::Sqrt(1 - Into * Into);
                    TryFly(Seat, Along * (FMath::Abs(Speed) * H), N, bHard);
                }
            }
        }
    }

    const float Rise = Climb * H - Gravity * H * H / 2;
    Climb -= Gravity * H;
    if (Climb <= 0) Uneven = 0;
    const FVector Ground = Seat.GetGround();
    Pitch = FMath::Lerp(Pitch, 0.f, Ease(6, H));
    if (Rise > 0)
    {
        FCollisionShape Shape;
        float Lift;
        Body(Seat, Shape, Lift);
        const FQuat Q = FRotator(Pitch, UpdatedComponent->GetComponentRotation().Yaw, 0).Quaternion();
        const FVector From = Ground + Q.GetUpVector() * Lift;
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit, From, From + FVector(0, 0, Rise), Q, ECC_Pawn, Shape, Seat.Query(TEXT("ObolonScooterRise"))) && !Hit.bStartPenetrating) Climb = 0; // потолок
        else UpdatedComponent->SetWorldLocation(UpdatedComponent->GetComponentLocation() + FVector(0, 0, Rise), false, nullptr, ETeleportType::TeleportPhysics);
        return;
    }
    double F, R;
    if (Wheels(Seat, FVector2D(Ground), F, R)) { Front = F; Rear = R; }
    if (Ground.Z + Rise > FMath::Max(Front, Rear) && AirTime < 4)
    {
        UpdatedComponent->SetWorldLocation(UpdatedComponent->GetComponentLocation() + FVector(0, 0, Rise), false, nullptr, ETeleportType::TeleportPhysics);
        return;
    }
    // Коснулся земли хотя бы одним колесом. Модель догоняет точку актора плавно, как на бордюре.
    const double Z = (Front + Rear) / 2;
    Sink = FMath::Clamp(Sink + float(Ground.Z - Z), -30.f, 30.f);
    Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Rear, 2. * WheelReach));
    Squat = FMath::Clamp(-Climb / FMath::Sqrt(2 * Gravity * JumpHeight), 0.f, 1.f);
    Climb = 0;
    bAir = false;
    bWheels = true;
    Uneven = float(FMath::Abs(Front - Rear));
    UpdatedComponent->SetWorldLocation(FVector(Ground.X, Ground.Y, Z + Seat.FootOffset), false, nullptr, ETeleportType::TeleportPhysics);
}

// ---------------------------------------------------------------- Шаг расчёта

void UObolonScooterMovementComponent::Step(float H, const UObolonMountSeat& Seat)
{
    using namespace ObolonScooter;
    const bool bRider = Seat.GetRider() != nullptr;
    const float Gas = bRider ? Input.Throttle : 0;
    Throttle = FMath::Lerp(Throttle, FMath::Max(0.f, Gas), Ease(Response, H));
    Steer = FMath::Lerp(Steer, bRider ? Input.Steer : 0.f, Ease(Response, H));

    if (bRider && JumpWish > 0 && !bAir) Leap(Seat);

    // Скорость. В воздухе остаётся той, с какой оттолкнулся.
    const float Limit = MaxSpeed * TopShare * (Input.bBoost ? 1.f : CruiseShare);
    const bool bMotor = Gas > 0 && Miss <= 0;
    Miss = FMath::Max(0.f, Miss - H);
    bPull = bMotor && !bAir && !Input.bBrake && TopShare > 0 && Speed >= 0 && Speed < Limit - 1;
    if (bAir) {}
    else if (!bRider || Input.bBrake) Speed = Toward(Speed, 0, (bRider ? EmergencyDeceleration : BrakeDeceleration) * H);
    else if (Gas < 0)
    {
        if (Speed > 0) { Speed = Toward(Speed, 0, BrakeDeceleration * H); HoldBack = 0; }
        else if ((HoldBack += H) > .35f) Speed = Toward(Speed, -ReverseSpeed, Acceleration * .5f * H); // отталкивается ногой, чтобы отъехать от стены
    }
    else if (bMotor) Speed = Speed < 0 ? Toward(Speed, 0, BrakeDeceleration * H) : Speed <= Limit ? FMath::Min(Limit, Speed + Acceleration * PullShare * Throttle * H) : Toward(Speed, Limit, RollingResistance * H);
    else Speed = Toward(Speed, 0, RollingResistance * H);
    if (bRider && !bAir && FMath::Abs(Speed) > 20 && !Input.bBrake) Speed -= FMath::Sin(FMath::DegreesToRadians(Pitch)) * 980 * SlopeEffect * H;
    if (!bAir) Speed = FMath::Clamp(Speed, -ReverseSpeed, MaxSpeed);

    // Поворот: на малой скорости ограничен радиусом, на большой — сцеплением.
    const float V = FMath::Abs(Speed);
    const float Rate = V < 1 ? 0.f : FMath::Min3(TurnSpeed, FMath::RadiansToDegrees(V / MinTurnRadius), FMath::RadiansToDegrees(MaxLateral / V));
    YawRate = Steer * (V < 60 ? FMath::Max(Rate, PivotSpeed) : Rate) * (Speed < 0 ? -1 : 1) * (bAir ? .5f : 1.f);
    const FRotator Now = UpdatedComponent->GetComponentRotation();
    if (FMath::Abs(YawRate) > .01f)
    {
        if (CanTurn(Seat, Now.Yaw, Now.Yaw + YawRate * H))
            UpdatedComponent->SetWorldRotation(FRotator(0, Now.Yaw + YawRate * H, 0), false, nullptr, ETeleportType::TeleportPhysics);
        else YawRate = 0;
    }
    const float WantLean = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Speed * FMath::DegreesToRadians(YawRate) / 980)), -MaxLeanAngle, MaxLeanAngle);
    Lean = FMath::Lerp(Lean, WantLean, Ease(7, H));
    Sink = FMath::Lerp(Sink, 0.f, Ease(16, H));
    Squat = FMath::Lerp(Squat, 0.f, Ease(9, H));
    Tilt = FMath::Lerp(Tilt, bAir ? FMath::Clamp(Climb * .02f, -5.f, 7.f) : 0.f, Ease(8, H));
    if (bAir) { Fly(H, Seat); return; }
    if (FMath::Abs(Speed) < .5f && Gas == 0) Speed = 0;
    if (Speed == 0) return;

    const FVector Forward = UpdatedComponent->GetForwardVector();
    const FVector2D Way = FVector2D(Forward) * (Speed < 0 ? -1 : 1);
    FVector N;
    bool bHard;
    if (TryMove(Seat, Way * (FMath::Abs(Speed) * H), N, bHard)) return;
    if (!bHard) { Speed = 0; return; }

    const float Into = float(FMath::Max(0., -(FVector(Way, 0) | N))), Impact = Into * FMath::Abs(Speed);
    if (bRider && Impact >= FallThreshold * TopShare)
    {
        Speed = 0;
        OnCrash.Broadcast(Impact, N);
        return;
    }
    if (Into > .64f) // почти в лоб
    {
        Speed = 0;
        if (bRider && Impact > 120) OnBump.Broadcast(Impact);
        return;
    }
    // Вскользь: теряет скорость в стену, доворачивает вдоль неё и скользит.
    const FVector2D Along = (Way - FVector2D(N) * (Way | FVector2D(N))).GetSafeNormal();
    Speed = Toward(Speed * FMath::Sqrt(1 - Into * Into), 0, ScrapeFriction * H);
    const float Yaw = UpdatedComponent->GetComponentRotation().Yaw, Aim = FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)) + (Speed < 0 ? 180 : 0);
    const float Turned = Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, Aim), -170 * H, 170 * H);
    if (Fits(Seat, FRotator(Pitch, Turned, 0).Quaternion())) UpdatedComponent->SetWorldRotation(FRotator(0, Turned, 0), false, nullptr, ETeleportType::TeleportPhysics);
    if (!TryMove(Seat, Along * (FMath::Abs(Speed) * H), N, bHard)) Speed = Toward(Speed, 0, EmergencyDeceleration * H);
}

// ---------------------------------------------------------------- Самокат

AObolonScooterPawn::AObolonScooterPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::Disabled;
    constexpr float Z = 55;
    // Корпус держит игрока, ловит луч «действия» и виден поиску рядом. Самокат сам проверяет путь, поэтому физика ему не нужна.
    Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
    SetRootComponent(Hull);
    Hull->InitBoxExtent(FVector(58, 20, Z));
    Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hull->SetCollisionObjectType(ECC_Vehicle);
    Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Hull->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    ObolonUse::Mark(Hull);
    Movement = CreateDefaultSubobject<UObolonScooterMovementComponent>(TEXT("Movement"));
    Movement->SetUpdatedComponent(Hull);

    auto Point = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& At)
    {
        USceneComponent* C = CreateDefaultSubobject<USceneComponent>(Name);
        C->SetupAttachment(Parent);
        C->SetRelativeLocation(At);
        return C;
    };
    Model = Point(TEXT("Model"), Hull, FVector(0, 0, -Z)); // начало модели на земле
    Bar = Point(TEXT("Bar"), Model, FVector(44, 0, 16));   // ось руля
    HandL = Point(TEXT("HandL"), Bar, FVector(-12, -23, 90));
    HandR = Point(TEXT("HandR"), Bar, FVector(-12, 23, 90));
    FootL = Point(TEXT("FootL"), Model, FVector(12, -5, 18));
    FootR = Point(TEXT("FootR"), Model, FVector(-20, 6, 18));
    Seat = CreateDefaultSubobject<UObolonMountSeat>(TEXT("Seat"));
    Seat->SetupAttachment(Model);
    Seat->SetRelativeLocation(FVector(-6, 0, 18)); // платформа
    Seat->MountName = FText::FromString(TEXT("Электросамокат"));
    Seat->HalfSize = FVector(58, 20, Z);
    Seat->FootOffset = Z;
    Seat->TiedEnterText = FText::FromString(TEXT("Снять с парковки и ехать"));
    Seat->UntieText = FText::FromString(TEXT("Выкатить самокат"));
    Arm = CreateDefaultSubobject<UObolonMountArm>(TEXT("Arm"));
    Arm->SetupAttachment(Hull);
    Arm->SetRelativeLocation(FVector(0, 0, 165 - Z));
    Arm->TargetArmLength = 340;
    Arm->SocketOffset = FVector(0, 45, 15);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->FieldOfView = 85;
}

void AObolonScooterPawn::BeginPlay()
{
    Super::BeginPlay();
    Movement->OnCrash.AddUObject(this, &AObolonScooterPawn::Crash);
    Movement->OnBump.AddUObject(this, &AObolonScooterPawn::Bump);
    auto Mesh = [this](UStaticMesh* Asset, USceneComponent* Parent, const FVector& At)
    {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(Parent);
        C->SetRelativeLocation(At);
        C->SetStaticMesh(Asset);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->RegisterComponent();
        for (USceneComponent* Point : {HandL.Get(), HandR.Get(), FootL.Get(), FootR.Get()})
            if (C->DoesSocketExist(Point->GetFName())) Point->AttachToComponent(C, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Point->GetFName());
    };
    if (BodyMesh) Mesh(BodyMesh, Model, FVector::ZeroVector);
    else
    {
        ObolonShape::Add(this, Model, 0, FVector(-2, 0, 15), FVector(88, 17, 6), 0x2b2f36);   // платформа
        Fender = ObolonShape::Add(this, Model, 0, FVector(-46, 0, 24), FVector(22, 9, 3), 0x2b2f36);   // заднее крыло
        StopLight = ObolonShape::Add(this, Model, 0, FVector(-55, 0, 22), FVector(3, 7, 4), 0xd0342c);    // стоп-сигнал
    }
    if (BarMesh) Mesh(BarMesh, Bar, -Bar->GetRelativeLocation());
    else
    {
        ObolonShape::Add(this, Bar, 1, FVector(-5, 0, 45), FVector(5, 5, 92), 0x39c26a, FRotator(6, 0, 0)); // стойка
        ObolonShape::Add(this, Bar, 1, FVector(-11, 0, 90), FVector(3.5, 3.5, 50), 0x23262b, FRotator(0, 0, 90));
        Lamp = ObolonShape::Add(this, Bar, 0, FVector(-4, 0, 80), FVector(6, 7, 6), 0xfff0cb); // фара
    }
    for (double X : {-45., 45.})
    {
        USceneComponent* Parent = X > 0 ? Bar.Get() : Model.Get();
        const FVector At = X > 0 ? FVector(1, 0, -6) : FVector(X, 0, 10);
        if (WheelMesh) Mesh(WheelMesh, Parent, At);
        else
        {
            UStaticMeshComponent* Wheel = ObolonShape::Add(this, Parent, 1, At, FVector(20, 20, 5), 0x17191c, FRotator(0, 0, 90));
            if (X > 0) FrontWheel = Wheel;
        }
    }
    LoadSounds();
    SetWear(Wear); // состояние из сохранения могло прийти раньше
    Place();
}

void AObolonScooterPawn::Tick(float Dt)
{
    Super::Tick(Dt);
    const bool bRider = Seat->GetRider() != nullptr;
    // Стоит на подножке с лёгким наклоном, после падения лежит.
    Fallen = FMath::FInterpTo(Fallen, bToppled ? 1.f : 0.f, Dt, 7);
    Place();
    if (bRider)
    {
        // Дрожь от покрытия растёт со скоростью; силу задаёт Arm.BobIntensity.
        const float V = FMath::Abs(Movement->GetSpeed()) / Movement->MaxSpeed;
        Arm->Bob = Movement->GetSink() * .5f - Movement->GetSquat() * 6 + FMath::Sin(GetWorld()->GetTimeSeconds() * 17) * .5f * V;
    }
    Suffer(Dt);
    Sing(Dt);
    if (Seat->IsLed())
    {
        // Колесо входит в фиксатор или выходит из него: путь проверен, физика ждёт.
        Movement->SetComponentTickEnabled(false);
        Seat->Lead(FMath::Min(Dt, .1f));
        if (!Seat->IsLed()) Movement->SetComponentTickEnabled(true); // меряет наклон под колёсами
        return;
    }
    if (Seat->IsTied() && !GetWorldTimerManager().IsTimerActive(ChargeTimer)) { GetWorldTimerManager().SetTimer(ChargeTimer, this, &AObolonScooterPawn::Charge, 1, true, .1f); }
    if (Movement->GetSpeed() != 0)
    {
        Seat->Track(false);
        BatteryCharge = FMath::Max(MaxBatteryCharge * .03f, BatteryCharge - FMath::Abs(Movement->GetSpeed()) * Dt / 10000 * BatteryPerHundredMetres);
    }
    // Брошенный самокат докатывается и засыпает.
    if (!bRider && Smoking <= 0 && FMath::Max3(Loud[0], Loud[1], Loud[2]) < .01f && Seat->Settle() && Movement->IsAtRest() && FMath::Abs(Fallen - (bToppled ? 1.f : 0.f)) < .01f)
    {
        SetActorTickEnabled(false);
        Movement->SetComponentTickEnabled(false);
    }
}

void AObolonScooterPawn::Charge()
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    const AObolonScooterParking* Dock = Seat->IsTied() && Registry ? Cast<AObolonScooterParking>(Registry->GetCellObjectActor(Seat->GetStand())) : nullptr;
    if (!Seat->IsTied()) GetWorldTimerManager().ClearTimer(ChargeTimer);
    bCharging = Dock && Dock->CanCharge() && BatteryCharge < MaxBatteryCharge;
    if (bCharging) BatteryCharge = FMath::Min(MaxBatteryCharge, BatteryCharge + Dock->ChargeRate * MaxBatteryCharge / 100);
}

void AObolonScooterPawn::InteractAlternate(AActor* User)
{
    if (Seat->IsTied() && !Seat->GetRider()) Seat->Untie(true);
}

void AObolonScooterPawn::Place()
{
    const float Rest = Seat->GetRider() || Seat->IsTied() ? 0.f : 5.f; // подножка; в фиксаторе стоит прямо
    const float Roll = Movement->GetLean() + FMath::Lerp(Rest, 78.f, Fallen);
    Model->SetRelativeLocationAndRotation(FVector(0, 0, Movement->GetSink() - Seat->FootOffset + 6 * Fallen), FRotator(Movement->GetPitch(), 0, Roll));
    // Побитый руль стоит криво, переднее колесо виляет.
    const float Bent = GetWearStage() == EObolonScooterWear::Fine ? 0.f : Wear;
    Bar->SetRelativeRotation(FRotator(0, Movement->GetSteer() * 22 + Bent * 9, -Bent * 5));
    if (FrontWheel) FrontWheel->SetRelativeRotation(FRotator(0, FMath::Sin(Spin) * Bent * 7, 90));
}

void AObolonScooterPawn::OnRiderChanged(AObolonCharacter* Rider)
{
    if (Rider) bToppled = false; // поднял
    SetActorTickEnabled(true);
    Movement->SetComponentTickEnabled(true);
    Movement->SetInput(FObolonMountInput());
    Arm->Follow(Rider);
    NextMiss = 2;
    if (Rider) Noise(StartSounds, .5f, 1 - Wear * .12f);
}

void AObolonScooterPawn::Crash(float Impact, const FVector& Normal)
{
    AObolonCharacter* Rider = Seat->GetRider();
    if (!Rider) return;
    bToppled = true;
    const FVector Forward = GetActorForwardVector(), Along = Forward - Normal * (Forward | Normal);
    const float Hard = FMath::Clamp(Impact / FMath::Max(1.f, Movement->GetTopSpeed() * .9f), 0.f, 1.f); // 1 — полный ход
    Noise(CrashSounds, .6f + .4f * Hard, 1.06f - .12f * Hard);
    if (AObolonFx* Fx = AObolonFx::Get(this)) Fx->Sparks(Bar->GetComponentLocation() + Forward * 12, Normal * 260 + FVector(0, 0, 160), 10 + FMath::RoundToInt(14 * Hard));
    if (CrashesToBreak > 0) SetWear(Wear + Hard / CrashesToBreak);
    if (GetWearStage() == EObolonScooterWear::Dead)
    {
        Smoking = SmokeTime;
        Noise(StallSounds, 1);
        if (AObolonPlayer* Player = Cast<AObolonPlayer>(Rider->GetController())) Player->Say(FText::FromString(TEXT("Самокат заглох: больше не поедет")));
    }
    // Перелетает через руль. Со стеной дальше разбирается физика тела: ударится и отскочит.
    Rider->Mount->ThrowOff(Along * Impact * .5 + Forward * Impact * .45 + FVector(0, 0, 210), true);
}

void AObolonScooterPawn::Bump(float Impact) { Noise(CrashSounds, FMath::Clamp(Impact / 900, .12f, .5f), 1.3f); }

// ---------------------------------------------------------------- Износ

EObolonScooterWear AObolonScooterPawn::GetWearStage() const
{
    return Wear >= 1 ? EObolonScooterWear::Dead : Wear >= .7f ? EObolonScooterWear::Failing : Wear >= .38f ? EObolonScooterWear::Sparking : Wear >= .15f ? EObolonScooterWear::Scuffed : EObolonScooterWear::Fine;
}

void AObolonScooterPawn::SetWear(float Value)
{
    Wear = Value > .97f ? 1.f : FMath::Max(0.f, Value);
    const EObolonScooterWear Stage = GetWearStage();
    const bool bDead = Stage == EObolonScooterWear::Dead;
    const float Tired = FMath::GetRangePct(.38f, 1.f, FMath::Clamp(Wear, .38f, 1.f));
    Movement->SetPower(bDead ? 0.f : 1 - .3f * Tired, bDead ? 0.f : 1 - .35f * Tired);
    Seat->bUsable = !bDead;
    if (!bDead) Smoking = 0;
    if (HasActorBegunPlay() || IsActorBeginningPlay()) Show();
}

void AObolonScooterPawn::Show()
{
    for (UStaticMeshComponent* C : Scars) if (C) C->DestroyComponent();
    Scars.Reset();
    const EObolonScooterWear Stage = GetWearStage();
    auto Scar = [&](EObolonScooterWear From, bool bBar, int32 Type, const FVector& At, const FVector& Size, uint32 RGB, const FRotator& Turn)
    {
        if (Stage < From || (bBar ? BarMesh : BodyMesh)) return; // у своих моделей другая форма
        Scars.Add(ObolonShape::Add(this, bBar ? Bar.Get() : Model.Get(), Type, At, Size, RGB, Turn));
    };
    // Содранная краска.
    Scar(EObolonScooterWear::Scuffed, false, 0, FVector(14, 8.6, 16), FVector(30, .5, 1.4), 0xa7adb3, FRotator(4, 0, 0));
    Scar(EObolonScooterWear::Scuffed, false, 0, FVector(-8, -8.6, 14.5), FVector(24, .5, 1.2), 0xa7adb3, FRotator(-5, 0, 0));
    Scar(EObolonScooterWear::Scuffed, true, 1, FVector(-3.4, 0, 30), FVector(5.5, 5.5, 5), 0x8d9298, FRotator(6, 0, 0));
    // Смятая кромка и вылезший провод.
    Scar(EObolonScooterWear::Sparking, false, 0, FVector(41, 0, 18.4), FVector(5, 15, 1.6), 0x7b8086, FRotator(-14, 5, 0));
    Scar(EObolonScooterWear::Sparking, true, 1, FVector(-6.6, 0, 60), FVector(5.5, 5.5, 9), 0x8d9298, FRotator(6, 0, 0));
    Scar(EObolonScooterWear::Sparking, false, 1, FVector(-34, 7.5, 21), FVector(1.1, 1.1, 15), 0xe0862a, FRotator(58, 20, 0));
    // Копоть у мотора.
    Scar(EObolonScooterWear::Failing, false, 0, FVector(-35, 0, 18.1), FVector(20, 17.3, .5), 0x0e0d0c, FRotator::ZeroRotator);
    Scar(EObolonScooterWear::Failing, false, 0, FVector(-46, 0, 25.6), FVector(18, 9.3, .6), 0x0e0d0c, FRotator(14, 0, 0));
    Scar(EObolonScooterWear::Failing, true, 1, FVector(-1.5, 0, 12), FVector(5.6, 5.6, 16), 0x17150f, FRotator(6, 0, 0));
    if (Fender) Fender->SetRelativeRotation(FRotator(Stage >= EObolonScooterWear::Sparking ? 14 : 0, 0, 0)); // повисло
    if (AObolonCity* City = AObolonCity::Get(this); City && StopLight) StopLight->SetMaterial(0, City->Tint(Stage == EObolonScooterWear::Dead ? 0x3d1512 : 0xd0342c));
    bLit = Stage == EObolonScooterWear::Dead;
    Light(!bLit);
}

void AObolonScooterPawn::Light(bool bOn)
{
    if (bOn == bLit) return;
    bLit = bOn;
    if (AObolonCity* City = AObolonCity::Get(this); City && Lamp) Lamp->SetMaterial(0, City->Tint(bOn ? 0xfff0cb : 0x3b3a36));
}

FVector AObolonScooterPawn::Motor() const { return Model->GetComponentTransform().TransformPosition(FVector(-45, 0, 12)); } // мотор в заднем колесе

void AObolonScooterPawn::Suffer(float Dt)
{
    const EObolonScooterWear Stage = GetWearStage();
    Spin = FMath::Fmod(Spin + Movement->GetSpeed() * Dt / 10, 2 * PI);
    Smoking = FMath::Max(0.f, Smoking - Dt);
    if (Stage < EObolonScooterWear::Sparking) return;
    AObolonFx* Fx = AObolonFx::Get(this);
    if (!Fx) return;
    const bool bRider = Seat->GetRider() != nullptr, bAlive = Stage != EObolonScooterWear::Dead;
    const float V = FMath::Abs(Movement->GetSpeed()) / Movement->MaxSpeed;
    const FVector Back = -GetActorForwardVector();

    // Искры, пока набирает скорость; побитый сильнее искрит гуще.
    if (bAlive && Movement->IsPulling()) SparkDebt += Dt * FMath::Lerp(28.f, 75.f, Wear) * FMath::FRandRange(0.f, 2.f);
    if (const int32 N = FMath::Min(FMath::FloorToInt(SparkDebt), 8); N > 0)
    {
        SparkDebt = 0;
        Fx->Sparks(Motor(), Back * (160 + 240 * V) + FVector(0, 0, 150) + Movement->Velocity * .35, N);
        if (NextCrackle <= 0)
        {
            Noise(SparkSounds, .55f, 1);
            NextCrackle = FMath::FRandRange(.12f, .45f);
        }
    }
    NextCrackle -= Dt;

    // Мотор проваливается: рывок, хлопок, клуб дыма.
    if (Stage == EObolonScooterWear::Failing)
    {
        if (bRider && Movement->GetThrottle() > .5f && V > .15f && (NextMiss -= Dt) <= 0)
        {
            NextMiss = FMath::FRandRange(1.8f, 4.5f);
            Movement->Stutter(FMath::FRandRange(.22f, .45f));
            Noise(SputterSounds, .9f, FMath::FRandRange(.9f, 1.1f));
            Fx->Sparks(Motor(), Back * 260 + FVector(0, 0, 220), 14);
            for (int32 I = 0; I < 4; ++I) Fx->Smoke(Motor(), Back * 40, 11);
        }
        Light(!bRider || (!Movement->IsStuttering() && FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 7) > -.22f));
    }
    const float Rate = Smoking > 0 ? 3 + 11 * Smoking / FMath::Max(1.f, SmokeTime) : bAlive && bRider && Stage == EObolonScooterWear::Failing ? 5 + 5 * V : 0.f;
    for (SmokeDebt = FMath::Min(SmokeDebt + Rate * Dt, 3.f); SmokeDebt >= 1; --SmokeDebt) Fx->Smoke(Motor(), Back * 25, bAlive ? 8 : 12);
}

// ---------------------------------------------------------------- Звук

void AObolonScooterPawn::LoadSounds()
{
    // Синтез — Tools/Mounts/scooter_sounds.py, импорт — UE_Scooter.py при запуске редактора: до этого звуков может не быть.
    auto Load = [](const FString& Name) -> USoundBase*
    {
        const FString Asset = TEXT("S_Scooter_") + Name, Package = TEXT("/Game/Obolon/Mounts/Scooter/") + Asset;
        return FPackageName::DoesPackageExist(Package) ? LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Asset)) : nullptr;
    };
    auto Several = [&Load](TArray<TObjectPtr<USoundBase>>& To, const TCHAR* Name, int32 Count)
    {
        for (int32 I = 1; I <= Count; ++I) if (USoundBase* S = Load(Count > 1 ? FString::Printf(TEXT("%s%d"), Name, I) : FString(Name))) To.Add(S);
    };
    Several(CrashSounds, TEXT("Crash"), 3);
    Several(SparkSounds, TEXT("Spark"), 4);
    Several(SputterSounds, TEXT("Sputter"), 2);
    Several(StartSounds, TEXT("Start"), 1);
    Several(StallSounds, TEXT("Stall"), 1);
    Falloff = NewObject<USoundAttenuation>(this);
    Falloff->Attenuation.AttenuationShapeExtents = FVector(450, 0, 0); // камера всадника внутри
    Falloff->Attenuation.FalloffDistance = 3500;
    for (const TCHAR* Name : {TEXT("Motor"), TEXT("Roll"), TEXT("Rattle")})
    {
        UAudioComponent* C = nullptr;
        if (USoundBase* S = Load(Name))
        {
            C = NewObject<UAudioComponent>(this);
            C->SetupAttachment(Model);
            C->bAutoActivate = false;
            C->SetSound(S);
            C->AttenuationSettings = Falloff;
            C->RegisterComponent();
        }
        Voices.Add(C);
    }
}

int32 AObolonScooterPawn::GetSoundCount() const
{
    int32 N = CrashSounds.Num() + SparkSounds.Num() + SputterSounds.Num() + StartSounds.Num() + StallSounds.Num();
    for (const UAudioComponent* C : Voices) N += C != nullptr;
    return N;
}

void AObolonScooterPawn::Noise(const TArray<TObjectPtr<USoundBase>>& From, float Volume, float Pitch)
{
    if (From.Num()) UGameplayStatics::PlaySoundAtLocation(this, From[FMath::RandRange(0, From.Num() - 1)], Motor(), Volume * NoiseVolume, Pitch * FMath::FRandRange(.96f, 1.04f), 0, Falloff);
}

void AObolonScooterPawn::Sing(float Dt)
{
    const bool bRider = Seat->GetRider() != nullptr, bAir = Movement->IsAirborne(), bAlive = GetWearStage() != EObolonScooterWear::Dead;
    const float V = FMath::Min(1.f, FMath::Abs(Movement->GetSpeed()) / Movement->MaxSpeed), T = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 1000.));
    // Под нагрузкой мотор гудит громче и чуть выше, накатом едва слышен.
    Effort = FMath::FInterpTo(Effort, Movement->IsPulling() ? 1.f : Movement->GetThrottle() > .3f ? .5f : .12f, Dt, 6);
    const float Drive = bRider && bAlive && !Movement->IsStuttering() ? Effort * FMath::Min(1.f, V * 3 + Movement->GetThrottle() * .35f) : 0.f;
    const float Shake = GetWearStage() == EObolonScooterWear::Fine ? 0.f : Wear;
    const float Want[] = {Drive * MotorVolume, bAir ? 0.f : FMath::Min(1.f, V * 1.4f) * RollVolume, Shake * V * (bAir ? .3f : 1.f) * NoiseVolume};
    const float Pitch[] = {.5f + 1.05f * V + .1f * Effort + Shake * (.05f * FMath::Sin(T * 23) + .1f * FMath::PerlinNoise1D(T * 9)), .7f + .5f * V, .75f + .4f * V};
    for (int32 I = 0; I < 3; ++I)
    {
        Loud[I] = FMath::FInterpTo(Loud[I], Want[I], Dt, I == 0 && Want[I] < Loud[I] ? 18 : 10);
        UAudioComponent* C = Voices.IsValidIndex(I) ? Voices[I].Get() : nullptr;
        if (!C) continue;
        if (Loud[I] > .01f)
        {
            C->SetVolumeMultiplier(Loud[I]);
            C->SetPitchMultiplier(FMath::Max(.2f, Pitch[I]));
            if (!C->IsPlaying()) C->Play(FMath::FRandRange(0.f, 1.5f));
        }
        else if (C->IsPlaying()) C->Stop();
    }
    if (bFlew && !bAir) Noise(CrashSounds, .1f + .22f * Movement->GetSquat(), 1.45f); // приземлился
    bFlew = bAir;
}

void AObolonScooterPawn::OnUsed_Implementation(AActor* User)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (!Who) return;
    AObolonPlayer* Player = Cast<AObolonPlayer>(Who->GetController());
    if (GetWearStage() == EObolonScooterWear::Dead && Player) Player->Say(FText::FromString(TEXT("Самокат заглох: больше не поедет")));
    else EnterVehicle(Who);
}

void AObolonScooterPawn::GetInteractionData(const AActor* User, FObolonInteractionData& Data) const
{
    Seat->Describe(User, Data);
    if (Seat->IsTied()) Data.Details = FText::FromString(FString::Printf(TEXT("Заряд %.0f %%%s"), GetCharge(), bCharging ? TEXT(", заряжается") : TEXT("")));
    if (GetWearStage() == EObolonScooterWear::Dead) ObolonUse::Deny(Data, FText::FromString(TEXT("Заглох: больше не поедет")));
}

AObolonMountStand* AObolonScooterPawn::FindDock(int32& Slot, bool& bPower) const
{
    AObolonMountStand* Best = nullptr;
    double Least = MAX_dbl;
    for (TActorIterator<AObolonScooterParking> It(GetWorld()); It; ++It)
    {
        const double D = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
        const int32 Free = D < FMath::Min(Least, double(It->Reach)) && It->bUsable && !It->bDamaged ? It->FindFree(0) : INDEX_NONE;
        if (Free == INDEX_NONE) continue;
        Best = *It;
        Least = D;
        Slot = Free;
        bPower = It->CanCharge();
    }
    return Best;
}

void AObolonScooterPawn::FillCard(const AActor* User, FObolonCard& Card) const
{
    static const TCHAR* How[] = {TEXT("Исправен"), TEXT("Потрёпан"), TEXT("Искрит, тянет слабее"), TEXT("Мотор сбоит"), TEXT("Заглох")};
    auto T = [](const FString& S) { return FText::FromString(S); };
    const FText Taken = Seat->GetRider() ? T(TEXT("Занято")) : FText();
    FObolonInteractionData Ride;
    GetInteractionData(User, Ride);
    Card.Name = Seat->MountName;
    Card.About = T(FString::Printf(TEXT("Заряд %.0f %%%s"), GetCharge(), bCharging ? TEXT(", заряжается") : TEXT("")));
    Card.State = T(How[int32(GetWearStage())]);
    Card.Bar = 1 - Wear;
    Card.Add(TEXT("Main"), EObolonInteractionType::Mount, Seat->EnterText, Ride.bEnabled ? FText() : Ride.FailureText);
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    const int32 Need = GetRepairCost(), Has = P ? P->Inventory->Has(RepairItem) : 0;
    const FObolonItemDefinition* D = UObolonInventory::Define(RepairItem);
    const FString Part = D ? D->DisplayName.ToString() : RepairItem.ToString();
    Card.Add(TEXT("Repair"), EObolonInteractionType::Repair, T(TEXT("Починить")), !Taken.IsEmpty() ? Taken : Wear <= .01f ? T(TEXT("Чинить нечего")) : Has < Need ? T(FString::Printf(TEXT("Нужно: %s ×%d, есть %d"), *Part, Need, Has)) : FText(), RepairTime);
    if (Seat->IsTied()) { Card.Add(TEXT("Alternate"), EObolonInteractionType::Use, Seat->UntieText, Seat->IsLed(true) ? T(TEXT("Подождите")) : Taken); return; }
    int32 Slot = INDEX_NONE;
    bool bPower = false;
    const AObolonMountStand* Dock = FindDock(Slot, bPower);
    Card.Add(TEXT("Dock"), EObolonInteractionType::SwitchOn, T(Dock && !bPower ? TEXT("Поставить на парковку") : TEXT("Поставить на зарядку")), !Taken.IsEmpty() ? Taken : Dock ? FText() : T(TEXT("Рядом нет свободной парковки")));
}

void AObolonScooterPawn::PickAction(AActor* User, FName Id)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (Id == TEXT("Repair"))
    {
        // Вещи уходят, только когда работа закончена.
        if (!P || Wear <= .01f || Seat->GetRider() || !P->Inventory->Remove(RepairItem, GetRepairCost())) return;
        SetWear(0);
        Seat->Touch();
        ObolonState::Play(this, TEXT("Lever"), .7f);
        P->Say(FText::FromString(TEXT("Самокат снова в порядке")));
        return;
    }
    if (Id != TEXT("Dock")) return;
    int32 Slot = INDEX_NONE;
    bool bPower = false;
    if (AObolonMountStand* Dock = FindDock(Slot, bPower)) { if (!Dock->Put(this, Slot, User) && P) P->Say(FText::FromString(TEXT("К парковке не проехать"))); }
}

FText AObolonScooterPawn::GetMountStatus() const
{
    static const TCHAR* How[] = {TEXT(""), TEXT(", потрёпан"), TEXT(", искрит"), TEXT(", мотор сбоит"), TEXT(", заглох")};
    return FText::FromString(FString::Printf(TEXT("%.0f км/ч%s"), FMath::Abs(Movement->GetSpeed()) * .036f, How[int32(GetWearStage())]));
}

FObolonRiderPose AObolonScooterPawn::GetRiderPose() const
{
    ObolonRider::FScooter S;
    S.Board = FTransform(Model->GetComponentQuat(), Model->GetComponentLocation());
    S.Grip[0] = HandL->GetComponentLocation();
    S.Grip[1] = HandR->GetComponentLocation();
    S.Foot[0] = FootL->GetComponentLocation();
    S.Foot[1] = FootR->GetComponentLocation();
    S.Share = FMath::Min(1.f, FMath::Abs(Movement->GetSpeed()) / Movement->MaxSpeed);
    S.Push = Movement->GetAcceleration1D() / 100 * BodyReaction;
    S.Lean = Movement->GetLean();
    S.Squat = Movement->GetSquat();
    S.Steer = Movement->GetSteer();
    S.Shake = S.Share * (.35f + Wear);
    S.Time = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 3600.));
    return ObolonRider::OnScooter(S);
}

void AObolonScooterPawn::Setup(const FObolonCellObject& Object) { Seat->Setup(Object); }

void AObolonScooterPawn::SaveCellState(FObolonCellObjectState& State) const
{
    FObolonMountSaveState Own;
    Own.Kind = GetKind();
    Own.bToppled = bToppled;
    Own.bCharging = bCharging;
    Own.BatteryCharge = BatteryCharge;
    Own.Wear = Wear;
    Seat->Save(State, Own);
}

void AObolonScooterPawn::LoadCellState(const FObolonCellObjectState& State)
{
    FObolonMountSaveState Own;
    Movement->Halt();
    Seat->Load(State, Own);
    bToppled = Own.bToppled && !Seat->IsTied();
    bCharging = false; // решит парковка, когда загрузится
    if (Own.BatteryCharge >= 0) BatteryCharge = FMath::Min(Own.BatteryCharge, MaxBatteryCharge);
    Fallen = bToppled ? 1 : 0;
    SetWear(Own.Wear);
    Smoking = 0;
    Movement->SetComponentTickEnabled(true);
}
