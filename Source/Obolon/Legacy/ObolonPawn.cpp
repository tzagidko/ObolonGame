#include "Legacy/ObolonPawn.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonStats.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "NavigationInvokerComponent.h"
#include "TimerManager.h"

AObolonPawn::AObolonPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CarOrigin")));
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
    Arm->SetupAttachment(RootComponent);
    Arm->TargetArmLength = 835;
    Arm->bDoCollisionTest = true;
    Arm->SetRelativeLocation(FVector(0, 0, 176));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->FieldOfView = 82;
    Vehicle = CreateDefaultSubobject<USceneComponent>(TEXT("Hatchback"));
    Vehicle->SetupAttachment(RootComponent);
    // Кузов держит игрока и пули и ловит луч кнопки «действие».
    Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
    Hull->SetupAttachment(RootComponent);
    Hull->SetRelativeLocation(FVector(0, 0, 80));
    Hull->SetBoxExtent(FVector(216, 92, 76));
    Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hull->SetCollisionObjectType(ECC_WorldDynamic);
    Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Hull->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Headlamps = CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlamps"));
    Headlamps->SetupAttachment(RootComponent);
    Headlamps->SetRelativeLocationAndRotation(FVector(232, 0, 86), FRotator(-6, 0, 0));
    Headlamps->SetLightColor(FLinearColor(1, .81f, .48f));
    Headlamps->SetAttenuationRadius(4500);
    Headlamps->SetInnerConeAngle(12);
    Headlamps->SetOuterConeAngle(28);
    Headlamps->SetCastShadows(false);
    Headlamps->SetVisibility(false); // горят, пока в машине водитель
    CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("LocalNav"));
}

void AObolonPawn::BeginPlay()
{
    Super::BeginPlay();
    AObolonCity* City = AObolonCity::Get(this);
    if (!City) return;
    auto Model = [&](int32 Shape, FVector P, FVector Size, uint32 RGB, double Roll = 0)
    {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
        AddInstanceComponent(C);
        C->SetupAttachment(Vehicle);
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(City->Shape(Shape));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetRelativeTransform(FTransform(FRotator(0, 0, Roll), P, Size));
        C->bReceivesDecals = false;
        C->SetMaterial(0, City->Tint(RGB));
        C->RegisterComponent();
    };
    Model(0, {0, 0, 66}, {4.32, 1.84, .74}, 0xca4932);
    Model(0, {-24, 0, 119}, {2.29, 1.62, .57}, 0x263d50);
    Model(0, {-24, 0, 150}, {2.33, 1.69, .09}, 0xdc643b);
    for (int32 I : {-1, 1})
    {
        for (int32 J : {-1, 1}) Model(1, {I * 142., J * 89., 37}, {.72, .72, .23}, 0x222831, 90);
        Model(0, {-216, I * 62., 75}, {.04, .47, .16}, 0xffb265);
        Model(0, {216, I * 62., 75}, {.04, .47, .16}, 0xfff0cb);
    }
}

void AObolonPawn::SetHeadlamps(float Intensity) { Headlamps->SetIntensity(Intensity); }

void AObolonPawn::SetAt(FVector2D P, float NewYaw)
{
    XY = P;
    Yaw = NewYaw;
    Look = Speed = 0;
    Reposition();
}

void AObolonPawn::Reposition()
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City) return;
    SetActorLocationAndRotation(FVector(XY.X * 100, XY.Y * 100, City->GroundZ(XY) + 5), FRotator(0, Yaw, 0));
    Arm->SetRelativeRotation(FRotator(-13, Look, 0));
}

void AObolonPawn::OnUsed_Implementation(AActor* User)
{
    // Пересаживаемся в следующем кадре: сейчас движок ещё разбирает ввод персонажа.
    TWeakObjectPtr<AObolonCharacter> Who = Cast<AObolonCharacter>(User);
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Who] { if (Who.IsValid()) Enter(Who.Get()); }));
}

void AObolonPawn::Enter(AObolonCharacter* Who)
{
    APlayerController* PC = Cast<APlayerController>(Who->GetController());
    if (!PC || Who->Stats->IsDead()) return;
    Driver = Who;
    Who->SetActorHiddenInGame(true);
    Who->SetActorEnableCollision(false);
    PC->Possess(this);
    Headlamps->SetVisibility(true);
    Who->GetCharacterMovement()->StopMovementImmediately();
    Who->GetCharacterMovement()->DisableMovement();
    EnterTime = GetWorld()->GetTimeSeconds();
}

bool AObolonPawn::Leave()
{
    AObolonCity* City = AObolonCity::Get(this);
    AController* PC = GetController();
    if (!City || !PC || !Driver) return false;
    const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw))), Side(-Dir.Y, Dir.X);
    FCollisionQueryParams Q(TEXT("ObolonExit"), true, this);
    Q.AddIgnoredActor(Driver);
    // Водительская дверь, пассажирская, сзади, спереди.
    for (const FVector2D& O : {FVector2D(0, -1.7), FVector2D(0, 1.7), FVector2D(-3, 0), FVector2D(3, 0)})
    {
        const FVector2D P = XY + Dir * O.X + Side * O.Y;
        const FVector From = GetActorLocation() + FVector(0, 0, 110), Over(P.X * 100, P.Y * 100, From.Z);
        FHitResult Wall, Floor;
        if (!City->Allows(P) || GetWorld()->LineTraceSingleByChannel(Wall, From, Over, ECC_Pawn, Q)) continue;
        if (!GetWorld()->LineTraceSingleByChannel(Floor, Over, Over - FVector(0, 0, 300), ECC_Pawn, Q)) continue;
        if (GetWorld()->OverlapBlockingTestByChannel(Floor.ImpactPoint + FVector(0, 0, 97), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 90), Q)) continue;
        AObolonCharacter* Who = Driver;
        Driver = nullptr;
        Headlamps->SetVisibility(false);
        Speed = Look = 0;
        Reposition();
        Who->SetActorHiddenInGame(false);
        Who->SetActorEnableCollision(true);
        PC->Possess(Who);
        City->PlaceOnFoot(Who, P, Yaw);
        return true;
    }
    return false;
}

void AObolonPawn::Tick(float Dt)
{
    Super::Tick(Dt);
    APlayerController* PC = Cast<APlayerController>(GetController());
    AObolonCity* City = AObolonCity::Get(this);
    if (!PC || !City) return;
    SetHeadlamps(City->GetLampPower());
    Dt = FMath::Min(Dt, .1f);
    // Пауза, чтобы нажатие, которым сели, не высадило сразу же.
    if (PC->WasInputKeyJustPressed(EKeys::E) && GetWorld()->GetTimeSeconds() - EnterTime > .2 && Leave()) return;
    if (PC->WasInputKeyJustPressed(EKeys::R)) { City->ResetRun(); SetAt(City->GetStops()[0], -89); return; }

    auto Down = [&](FKey Key) { return PC->IsInputKeyDown(Key) ? 1.f : 0.f; };
    const float Throttle = Down(EKeys::W) - Down(EKeys::S), Steer = Down(EKeys::D) - Down(EKeys::A);
    const bool bBrake = PC->IsInputKeyDown(EKeys::SpaceBar);
    const float Max = (City->ReadGrid(XY) & 4096) ? 29.f : 9.f;
    Speed = FMath::FInterpConstantTo(Speed, bBrake ? 0.f : Throttle * (Throttle < 0 ? 10.f : Max), Dt, bBrake ? 24.f : Throttle == 0 ? 4.f : 9.f);
    Yaw += Steer * Dt * FMath::Clamp(Speed * 13.f, -74.f, 74.f) / (1 + FMath::Abs(Speed) * .025f);
    Look = (Down(EKeys::Right) - Down(EKeys::Left)) * 78;

    const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw))), Side(-Dir.Y, Dir.X);
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Speed) * Dt / .34f));
    for (int32 I = 0; I < Steps; ++I)
    {
        const FVector2D P = XY + Dir * (Speed * Dt / Steps);
        bool bOk = City->Allows(P);
        for (int32 U : {-1, 1}) for (int32 V : {-1, 1}) bOk = bOk && City->Allows(P + Dir * (U * 2.25) + Side * (V * 1.06));
        if (!bOk) { Speed = 0; break; }
        XY = P;
    }
    Reposition();
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld ObolonLegacyCar(TEXT("Obolon.LegacyCar"), TEXT("Legacy car in front of the player, for comparison only"),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        const APawn* Who = PC ? PC->GetPawn() : nullptr;
        if (!Who || !AObolonCity::Get(Who)) return;
        if (AObolonPawn* Car = World->SpawnActor<AObolonPawn>())
            Car->SetAt(FVector2D(Who->GetActorLocation() + Who->GetActorForwardVector() * 500) / 100, Who->GetActorRotation().Yaw);
    }));
#endif
