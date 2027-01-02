#include "ObolonVan.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonDriver.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGuard.h"
#include "ObolonInteract.h"
#include "ObolonInventory.h"
#include "ObolonMenu.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonRider.h"
#include "ObolonSky.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "ObolonVanCare.h"
#include "ObolonVanMove.h"
#include "ObolonVanSound.h"
#include "ObolonWeapon.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonVan, Log, All);

namespace ObolonVanLook
{
    /** Взмах дворников, с, и на сколько градусов. */
    constexpr float WipeTime = 1.46f, WipeAngle = 88;
    /** Камера в салоне: на 10 см выше и на 6 позади кости head сидящего героя, в осях машины. */
    const FVector Eye(101, -48.4, 190.2);
    FText T(const TCHAR* S) { return FText::FromString(S); }
    float Ease(float Rate, float H) { return 1 - FMath::Exp(-Rate * H); }

    const FName CanisterId(TEXT("Canister")), EmptyId(TEXT("CanisterEmpty")), MetalId(TEXT("Metal")), ToolsId(TEXT("Tools")), WiresId(TEXT("Wires"));
    /** Крышка бака и корма, куда смотрит герой, в осях машины. */
    const FVector CapAt(64, -98.5, 96.7);
    constexpr double CapWide = 24, TailX = -235;
    /** Решётка радиатора: отсюда дымит. */
    const FVector Grille(232, 0, 112);
    /** Стекло фары: середина правой и поперечник. */
    const FVector Lamp(233, 61, 117);
    constexpr float LampWide = 26;
    /** Стартер крутит столько секунд, прежде чем мотор схватит. */
    constexpr float Catch = .9f;
    constexpr int32 MostMarks = 14;
    /** Груз на полу: модель, место, поворот, масштаб. Первые три — «немного», все вместе — «полно». */
    struct FLoad { const TCHAR* Mesh; FVector At; float Yaw; };
    const FLoad Loads[] = {
        {TEXT("/Game/Obolon/Interiors/Furniture/Industrial/SM_Ind_Toolbox"), {-176, -18, 88}, 84},
        {TEXT("/Game/Obolon/Interiors/Decorations/SM_Deco_Box"), {-120, 14, 88}, 8},
        {TEXT("/Game/Obolon/Interiors/Decorations/SM_Item_Canister"), {-62, -28, 88}, 12},
        {TEXT("/Game/Obolon/Interiors/Decorations/SM_Deco_Boxes"), {-20, 6, 88}, 92},
        {TEXT("/Game/Obolon/Props/Hitching/SM_HitchFeedBag"), {-126, 62, 121}, 4},
        {TEXT("/Game/Obolon/Interiors/Decorations/SM_Deco_Box"), {-96, -64, 121}, -6},
        {TEXT("/Game/Obolon/Interiors/Decorations/SM_Item_Canister"), {-178, 24, 88}, 96}};
    constexpr int32 FewLoads = 3;
}
using namespace ObolonVanLook;

const FName AObolonVan::CarId(TEXT("Car"));

AObolonVan::AObolonVan()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::Disabled;
    bUseControllerRotationYaw = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CarOrigin")));
    Movement = CreateDefaultSubobject<UObolonVanMovementComponent>(TEXT("Movement"));
    Movement->SetUpdatedComponent(RootComponent);
    AddTickPrerequisiteComponent(Movement);
    Model = CreateDefaultSubobject<USceneComponent>(TEXT("Model"));
    Model->SetupAttachment(RootComponent);
    Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(Model);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->bReceivesDecals = true;
    // Кузов держит людей и пули и ловит луч кнопки «действие». Путь машина проверяет сама.
    int32 N = 0;
    for (const auto& B : UObolonVanMovementComponent::Boxes())
    {
        UBoxComponent* C = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Hull%d"), N++));
        C->SetupAttachment(Model);
        C->SetRelativeLocation(B.At);
        C->InitBoxExtent(B.Half);
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        C->SetCollisionObjectType(ECC_Vehicle);
        C->SetCollisionResponseToAllChannels(ECR_Ignore);
        C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        ObolonUse::Mark(C);
        Hull.Add(C);
    }
    Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));
    Shell->SetupAttachment(Model);
    Shell->SetVisibility(false);
    Shell->SetCastShadow(false);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->SetCanEverAffectNavigation(false);
    Sound = CreateDefaultSubobject<UObolonVanSound>(TEXT("Sound"));
    Sound->SetupAttachment(Model);
    Sound->SetRelativeLocation(FVector(132, 0, 110));
    Care = CreateDefaultSubobject<UObolonVanCare>(TEXT("Care"));
    Seat = CreateDefaultSubobject<UObolonMountSeat>(TEXT("Seat"));
    Seat->SetupAttachment(Model);
    Seat->SetRelativeLocation(FVector(111, -48.4, 85.4));
    Seat->MountName = T(TEXT("Твоя буханка"));
    Seat->EnterText = T(TEXT("Сесть за руль"));
    Seat->ExitText = T(TEXT("Выйти"));
    Seat->HalfSize = FVector(249, 94, 123);
    Seat->FootOffset = 0;
    Seat->DismountSpeed = 139; // 5 км/ч
    Seat->Saddle.Offset = FVector(0, 0, 60);
    Seat->Saddle.Reach = 430; // дальше дойдёт до двери сам
    Seat->Saddle.ViewPitch = -12;

    Arm = CreateDefaultSubobject<UObolonMountArm>(TEXT("Arm"));
    Arm->SetupAttachment(RootComponent);
    Arm->SetRelativeLocation(FVector(0, 0, 205));
    Arm->TargetArmLength = 650;
    Arm->CameraLagSpeed = 9;
    Arm->CameraLagMaxDistance = 110;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->FieldOfView = 82;
    CabCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CabCamera"));
    CabCamera->SetupAttachment(Model);
    CabCamera->SetRelativeLocation(Eye);
    CabCamera->FieldOfView = 82;
    CabCamera->bAutoActivate = false;

    Headlamps = CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlamps"));
    Headlamps->SetupAttachment(Model);
    Headlamps->SetRelativeLocationAndRotation(FVector(232, 0, 117), FRotator(-7, 0, 0));
    Headlamps->SetLightColor(FLinearColor(1, .81f, .48f));
    Headlamps->SetAttenuationRadius(6500);
    Headlamps->SetInnerConeAngle(10);
    Headlamps->SetOuterConeAngle(30);
    // Луч ровный по всей длине: у капота не выгорает и на тридцати метрах ещё светит.
    Headlamps->SetUseInverseSquaredFalloff(false);
    Headlamps->SetLightFalloffExponent(3);
    Headlamps->SetCastShadows(false);
    Headlamps->SetVisibility(false);
    CabLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("CabLamp"));
    CabLamp->SetupAttachment(Model);
    CabLamp->SetRelativeLocation(FVector(150, -20, 176));
    CabLamp->SetLightColor(FLinearColor(1, .74f, .46f));
    CabLamp->SetAttenuationRadius(150);
    CabLamp->SetSourceRadius(4);
    CabLamp->SetCastShadows(false);
    CabLamp->SetVisibility(false);
}

void AObolonVan::BeginPlay()
{
    Super::BeginPlay();
    Movement->OnHit.AddUObject(this, &AObolonVan::Hit);
    Movement->OnKnock.AddUObject(this, &AObolonVan::Knock);
    Movement->OnShift.AddWeakLambda(this, [this](int32) { if (bMotor && GearAgo > .6f) { GearAgo = 0; Sound->Play(TEXT("Gear"), .55f, 3); } });
    Movement->SetPower(false, 1, 1);
    Sound->Load();
    // Пули и наклейки — по настоящей форме кузова, коробки остаются людям и кнопке.
    if (UStaticMesh* Skin = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Obolon/Mounts/Van/SM_VanShell.SM_VanShell"), nullptr, LOAD_NoWarn | LOAD_Quiet))
    {
        Shell->SetStaticMesh(Skin);
        Shell->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Shell->SetCollisionObjectType(ECC_Vehicle);
        Shell->SetCollisionResponseToAllChannels(ECR_Ignore);
        Shell->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        for (UBoxComponent* B : Hull) B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    }
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Obolon/Mounts/Van/SK_Van.SK_Van"));
    if (!Mesh) { UE_LOG(LogObolonVan, Error, TEXT("No SK_Van: open the editor once, Tools/Mounts/UE_Van.py imports it")); return; }
    Body->SetSkinnedAssetAndUpdate(Mesh);
    for (int32 I = 0; I < Body->GetNumBones(); ++I)
    {
        const FName Name = Body->GetBoneName(I);
        Bones.Add(Name, {I, Body->BoneSpaceTransforms.IsValidIndex(I) ? Body->BoneSpaceTransforms[I] : FTransform::Identity});
    }
    for (int32 I = 0; I < Body->GetNumMaterials(); ++I)
    {
        UMaterialInstanceDynamic* M = Body->CreateDynamicMaterialInstance(I);
        (Body->GetMaterialSlotNames().IsValidIndex(I) && Body->GetMaterialSlotNames()[I].ToString().Contains(TEXT("Glass")) ? Glass : Enamel) = M;
    }
    Place(0);
    Light(0);
}

// ---------------------------------------------------------------- Кадр

void AObolonVan::Tick(float Dt)
{
    Super::Tick(Dt);
    Dt = FMath::Min(Dt, .1f);
    if (Comer.IsValid()) Await(Dt);
    Care->TickLeaves(Dt);
    Place(Dt);
    Engine(Dt);
    Light(Dt);
    if (Seat->GetRider()) { Stow(Seat->GetRider()); View(Dt); Seat->Track(false); }
    // Пустая и неподвижная машина спит: ждёт кнопки, удара или перестановки.
    else if (!Comer.IsValid() && Seat->Settle() && Movement->IsAtRest() && (State.Body >= 30 ? Loose <= 0 : FMath::Abs(LooseRate) + FMath::Abs(Loose - 13) < .5f) && Wipe <= 0 && !bLit && !bMotor && Smoking <= 0 && !Care->IsBusy() && !Care->IsTrunkOpen() && Sound->IsQuiet())
    {
        for (float D : Door) if (D != 0) return;
        for (UBoxComponent* B : Hull) B->SetCanEverAffectNavigation(true);
        SetActorTickEnabled(false);
        Movement->SetComponentTickEnabled(false);
    }
}

void AObolonVan::Turn(FName Bone, const FQuat& By, const FVector& Move)
{
    const auto* B = Bones.Find(Bone);
    if (B && Body->BoneSpaceTransforms.IsValidIndex(B->Key)) Body->BoneSpaceTransforms[B->Key] = FTransform(By * B->Value.GetRotation(), B->Value.GetLocation() + Move, B->Value.GetScale3D());
}

FTransform AObolonVan::GetBone(FName Name) const
{
    return Body->DoesSocketExist(Name) || Body->GetBoneIndex(Name) != INDEX_NONE ? const_cast<UPoseableMeshComponent*>(Body.Get())->GetBoneTransformByName(Name, EBoneSpaces::WorldSpace) : GetActorTransform();
}

float AObolonVan::GetBoarding() const
{
    const AObolonCharacter* Who = Seat->GetRider();
    if (!Who) return -1;
    const float Clock = Who->Mount->GetClock() * Haste;
    return Who->Mount->GetState() == EObolonMountState::Mounting ? Clock : Who->Mount->GetState() == EObolonMountState::Dismounting && !bAfoot ? FMath::Max(0.f, ObolonDriver::Length(bRight, true) - Clock) : -1;
}

void AObolonVan::Place(float Dt)
{
    const FVector& Sway = Movement->GetSway();
    Model->SetRelativeLocationAndRotation(FVector(0, 0, Sway.X - Seat->FootOffset), Movement->GetSlope().Quaternion() * FRotator(Sway.Y, 0, Sway.Z).Quaternion());
    if (!Bones.Num()) return;

    // Двери: во время посадки угол ведёт рука, иначе прикрываются сами.
    const float Now = GetBoarding();
    for (int32 I = 0; I < Doors; ++I)
    {
        const bool bHeld = Now >= 0 && I == (bRight ? CabRight : CabLeft);
        Door[I] = bHeld ? ObolonDriver::Door(Now, bRight) : I >= BarnLeft ? Care->GetLeaf(I - BarnLeft) : FMath::FInterpConstantTo(Door[I], 0.f, Dt, 260);
        // Тронулась с места — ручка и замок, встала на место — хлопок. Створки багажника хлопают один раз.
        if (Heard[I] <= 0 && Door[I] > 0 && I != BarnLeft) { Sound->Play(TEXT("Handle"), .7f); Sound->Play(TEXT("DoorOpen"), .6f, 2); }
        if (Heard[I] > 0 && Door[I] <= 0 && I != BarnRight) { if (I == BarnLeft) Sound->Play(TEXT("DoorShut2"), .9f); else Sound->Play(TEXT("DoorShut"), .8f, 3); }
        Heard[I] = Door[I];
    }
    // Запаска уходит вместе со створкой: герой встаёт на её место.
    if (const bool bClear = Door[BarnLeft] > 3; Hull.Num() > 4 && bClear != (Hull[4]->GetCollisionEnabled() == ECollisionEnabled::NoCollision)) Hull[4]->SetCollisionEnabled(bClear ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
    // Разбитый кузов: боковая дверь не держится и болтается от поворотов и толчков.
    if (State.Body < 30)
    {
        const float Pulls = 13 + FMath::Clamp(Movement->GetSpeed() * FMath::DegreesToRadians(Movement->GetYawRate()) * -.05f + FMath::Max(0.f, -Movement->GetGain()) * .05f, -5.f, 30.f);
        LooseRate += ((Pulls - Loose) * 26 - LooseRate * 2.4f + FMath::Min(40.f, Movement->GetJolt() * 14)) * Dt;
        Loose += LooseRate * Dt;
        if (Loose < 1) { Loose = 1; LooseRate = FMath::Abs(LooseRate) * .35f; }
        Loose = FMath::Min(Loose, 50.f);
    }
    else Loose = FMath::FInterpConstantTo(Loose, 0.f, Dt, 90);
    auto Yaw = [](float A) { return FRotator(0, A, 0).Quaternion(); };
    Turn(TEXT("Cab_L"), Yaw(Door[CabLeft]));
    Turn(TEXT("Cab_R"), Yaw(-Door[CabRight]));
    Turn(TEXT("Saloon_R"), Yaw(-FMath::Max(Door[Saloon], Loose)));
    Turn(TEXT("Barn_L"), Yaw(-Door[BarnLeft]));
    Turn(TEXT("Barn_R"), Yaw(Door[BarnRight]));

    Spin = FMath::Fmod(Spin + Movement->GetSpeed() * Dt / float(UObolonVanMovementComponent::Radius), UE_TWO_PI);
    const FQuat Roll(FVector::YAxisVector, Spin);
    for (int32 I = 0; I < 4; ++I)
    {
        static const FName Wheels[] = {TEXT("Wheel_FL"), TEXT("Wheel_FR"), TEXT("Wheel_BL"), TEXT("Wheel_BR")}, Steers[] = {TEXT("Steer_L"), TEXT("Steer_R")};
        const FVector Up(0, 0, Movement->GetTravel(I));
        if (I < 2) Turn(Steers[I], Yaw(Movement->GetWheel()), Up);
        Turn(Wheels[I], Roll, I < 2 ? FVector::ZeroVector : Up);
    }
    // Руль: вправо — по часовой для водителя.
    static const FVector Axis = (FVector::YAxisVector ^ FVector(.828, 0, .56)).GetSafeNormal(), Pane(.956, 0, .292);
    Turn(TEXT("Column"), FQuat(Axis, -FMath::DegreesToRadians(Movement->GetSteer())));
    const float Blade = Wipe > 0 ? WipeAngle * .5f * (1 - FMath::Cos(Wipe * UE_TWO_PI)) : 0;
    for (const TCHAR* W : {TEXT("Wiper_L"), TEXT("Wiper_R")}) Turn(W, FQuat(Pane, FMath::DegreesToRadians(Blade)));
    Body->MarkRefreshTransformDirty();
    if (Glass) Glass->SetScalarParameterValue(TEXT("Wipe"), Wipe > 0 ? Blade : -1);
}

void AObolonVan::SetHeadlamps(float Power)
{
    Lamps = Power;
    if (!IsActorTickEnabled() && Seat->GetRider()) SetActorTickEnabled(true);
}

void AObolonVan::Light(float Dt)
{
    const AObolonCity* City = AObolonCity::Get(this);
    const bool bDriver = Seat->GetRider() && Seat->GetRider()->Mount->IsMounted();
    bLit = bDriver && Lamps > .02f;
    // Одна фара разбита — светит вторая, вполсилы и со своей стороны.
    const int32 Good = 2 - State.bLeftOut - State.bRightOut;
    const float Beam = Lamps * Good * .5f;
    if (Headlamps->IsVisible() != (bLit && Good > 0)) { Headlamps->SetVisibility(bLit && Good > 0); Headlamps->SetRelativeLocation(FVector(232, Good == 1 ? (State.bLeftOut ? 61 : -61) : 0, 117)); }
    if (CabLamp->IsVisible() != bLit) CabLamp->SetVisibility(bLit);
    if (bLit && Headlamps->Intensity != Beam) { Headlamps->SetIntensity(Beam); CabLamp->SetIntensity(2.2f * Lamps); }
    const float Stop = bDriver ? Movement->GetBrake() : 0, Sum = (bLit ? 1 + Lamps : 0) + 10 * Stop + 100 * State.bLeftOut + 200 * State.bRightOut;
    if (Enamel && FMath::Abs(Sum - Glare) > .01f)
    {
        Glare = Sum;
        Enamel->SetVectorParameterValue(TEXT("Lamps"), FLinearColor(bLit && !State.bLeftOut ? 9 * Lamps : 0, bLit && !State.bRightOut ? 9 * Lamps : 0, (bLit ? 1.2f : 0) + 7 * Stop, 0));
    }
    // Дождь: капли на стекле и дворники. Начатый взмах доводят до конца.
    const float Rain = City && City->GetSky() ? City->GetSky()->Look().Wet : 0;
    if (Glass && FMath::Abs(Rain - Wet) > .02f) { Wet = Rain; Glass->SetScalarParameterValue(TEXT("Wet"), Wet); }
    if (Wipe > 0 || (bDriver && Rain > .25f))
    {
        const float Was = Wipe;
        Wipe = Wipe + Dt / WipeTime;
        if (Wipe >= 1) Wipe = bDriver && Rain > .25f ? FMath::Fmod(Wipe, 1.f) + 1e-4f : Was > 0 ? 0 : Wipe;
    }
}

// ---------------------------------------------------------------- Камера

bool AObolonVan::IsInside() const { return bInside; }

void AObolonVan::View(float Dt)
{
    AObolonCharacter* Who = Seat->GetRider();
    const bool bIn = State.bCabView && Who->Mount->IsMounted();
    if (bIn != bInside)
    {
        bInside = bIn;
        Camera->SetActive(!bIn);
        CabCamera->SetActive(bIn);
        // Отражения на стекле мешают смотреть изнутри.
        if (Glass) Glass->SetScalarParameterValue(TEXT("Opacity"), bIn ? .08f : .24f);
    }
    if (UObolonRiderFigure* Man = Seat->GetFigure()) { Man->HideNear = bIn ? 0 : 60; Man->SetHeadless(bIn); }
    const float V = FMath::Min(1.f, FMath::Abs(Movement->GetKmh()) / UObolonVanSettings::Get().RoadKmh), Bobbing = UObolonVideo::Get().Sway / 100.f, Time = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 1000.));
    // Тряска: от скорости и покрытия, на кочке и от удара.
    const float Rough = (bMotor && State.Engine < 60 ? .55f : 0) + V * (Movement->IsOnRoad() ? .35f : 1.5f) + FMath::Min(1.5f, Movement->GetJolt() * .35f) * FMath::Min(1.f, V * 6);
    Shaking = FMath::Lerp(Shaking, Rough, Ease(6, Dt));
    Kick *= FMath::Exp(-7 * Dt);
    const FVector2D Shake = FVector2D(FMath::PerlinNoise1D(Time * 9 + 40), FMath::PerlinNoise1D(Time * 13)) * Shaking + KickWay * (Kick * FMath::Cos(Time * 46));
    if (bIn)
    {
        const FRotator R = Who->GetControlRotation();
        CabCamera->SetRelativeLocationAndRotation(Eye + FVector(0, Shake.X, Shake.Y) * (.5 * Bobbing), FRotator(R.Pitch, FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw), float(R.Yaw)), 0));
        return;
    }
    Arm->BobIntensity = Bobbing;
    Arm->Bob = 0;
    Arm->Jerk = Shake;
    Arm->Swing = FMath::Lerp(Arm->Swing, FMath::Clamp(-Movement->GetYawRate() * .2f, -10.f, 10.f), Ease(2.5f, Dt));
    // При торможении наезжает, на скорости видно шире.
    Arm->TargetArmLength = FMath::Lerp(Arm->TargetArmLength, 650 - FMath::Clamp(-Movement->GetGain() * .11f, 0.f, 80.f) * FMath::Min(1.f, V * 5), Ease(4, Dt));
    Camera->SetFieldOfView(FMath::Lerp(82.f, 88.f, FMath::SmoothStep(.1f, 1.f, V)));
}


bool AObolonVan::LimitView(FRotator& Turn, float& Rest) const
{
    if (!bInside) return false;
    Turn.Yaw = FMath::Clamp(Turn.Yaw, -100., 100.);
    Turn.Pitch = FMath::Clamp(Turn.Pitch, -28., 25.);
    Rest = -16;
    return true;
}

void AObolonVan::SwitchView()
{
    State.bCabView = !State.bCabView;
    const AObolonCharacter* Who = Seat->GetRider();
    if (APlayerController* PC = Who ? Cast<APlayerController>(Who->GetController()) : nullptr) PC->SetControlRotation(FRotator(State.bCabView ? -16 : Seat->Saddle.ViewPitch, GetActorRotation().Yaw, 0));
}

// ---------------------------------------------------------------- Водитель

float AObolonVan::GetMountSpeed() const { return Movement->GetSpeed(); }
void AObolonVan::DriveMount(const FObolonMountInput& In) { Input = In; Movement->SetInput(In); }
void AObolonVan::HaltMount() { Movement->Halt(); SetActorTickEnabled(true); Movement->SetComponentTickEnabled(true); }

FText AObolonVan::GetMountStatus() const
{
    FString Text = FString::Printf(TEXT("%.0f км/ч"), FMath::Abs(Movement->GetKmh()));
    if (!CanRun()) Text += State.Fuel > 0 ? TEXT(", мотор разбит") : TEXT(", бак пуст");
    else if (!bMotor) Text += TEXT(", заглохла: держите W");
    if (State.Engine < 60 && State.Engine > 0) Text += FString::Printf(TEXT(", мотор %.0f %%"), State.Engine);
    if (State.Body < 60) Text += FString::Printf(TEXT(", кузов %.0f %%"), State.Body);
    return FText::FromString(Text);
}

FObolonRiderPose AObolonVan::GetRiderPose() const
{
    ObolonDriver::FCab C;
    C.Car = FTransform(Model->GetComponentQuat(), Model->GetComponentLocation());
    C.Steer = Movement->GetSteer();
    C.Gas = Movement->GetThrottle();
    C.Brake = Movement->GetBrake();
    // Смена передачи: нога на сцеплении, рука полсекунды у рычага.
    const float Since = Movement->GetShifting();
    C.Shift = Since < .5f ? FMath::SmoothStep(0.f, .17f, Since) * (1 - FMath::SmoothStep(.3f, .5f, Since)) : 0;
    C.Clutch = Since < .45f ? FMath::SmoothStep(0.f, .1f, Since) * (1 - FMath::SmoothStep(.25f, .45f, Since)) : 0;
    C.Side = Movement->GetSpeed() * FMath::DegreesToRadians(Movement->GetYawRate()) / 100;
    C.Push = Movement->GetGain() / 100;
    // Голова идёт туда, куда рулит, назад — через плечо.
    const float Dt = GetWorld()->GetDeltaSeconds();
    AObolonVan* Me = const_cast<AObolonVan*>(this);
    Me->Look = FMath::Lerp(Look, FMath::Clamp(Movement->GetWheel() * 1.9f, -42.f, 42.f) * (1 - Back), Ease(5, Dt));
    Me->Back = FMath::FInterpConstantTo(Back, Movement->GetSpeed() < -25 || (Input.Throttle < 0 && Movement->GetSpeed() <= 0) ? 1.f : 0.f, Dt, 2.2f);
    C.Look = Look;
    C.Back = FMath::SmoothStep(0.f, 1.f, Back);
    C.Shake = Shaking;
    C.Time = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 3600.));
    return ObolonDriver::AtWheel(C);
}

void AObolonVan::Board(FObolonRiderPose& P, const FObolonRiderPose& Beside, bool bOut, float Clock) const
{
    const FObolonRiderPose Ride = P;
    const FTransform Car(Model->GetComponentQuat(), Model->GetComponentLocation());
    if (bAfoot) { P = ObolonRider::Climb(Beside, Ride, FTransform(GetActorQuat(), Seat->GetComponentLocation()), false, 1 - Clock / FMath::Max(.01f, Seat->Saddle.DismountTime)); return; }
    const float T = bOut ? ObolonDriver::Length(bRight, true) - Clock * Haste : Clock * Haste;
    P = ObolonDriver::Board(Beside, Ride, Car, bRight, T);
    // Дверь — в том же кадре, что и рука на ней.
    AObolonVan* Me = const_cast<AObolonVan*>(this);
    const EDoor Mine = bRight ? CabRight : CabLeft;
    Me->Door[Mine] = ObolonDriver::Door(T, bRight);
    Me->Turn(bRight ? TEXT("Cab_R") : TEXT("Cab_L"), FRotator(0, bRight ? -Door[Mine] : Door[Mine], 0).Quaternion());
    Me->Body->RefreshBoneTransforms();
    // Ближняя к двери рука ставит рюкзак на сиденье, дальняя перекладывает автомат.
    auto Carries = [&](bool bPack, float Takes, float Has, float Leaves, float Gone)
    {
        const float Busy = FMath::SmoothStep(Takes, Has, T) * (1 - FMath::SmoothStep(Leaves, Gone, T));
        const int32 S = bRight == bPack ? 1 : 0;
        FVector Grip;
        if (const AObolonCharacter* Who = Busy > 0 ? Seat->GetRider() : nullptr; Who && Who->Equipment->FindCarried(bPack, Grip)) P.Hand(S) = FMath::Lerp(P.Hand(S), Grip, double(Busy));
    };
    Carries(true, ObolonDriver::PackAt, ObolonDriver::PackAt + .14f, 1.04f, 1.18f);
    Carries(false, ObolonDriver::LaysAt, ObolonDriver::LaysAt + .16f, ObolonDriver::LaidAt - .35f, ObolonDriver::LaidAt - .1f);
    if (bOut) P = ObolonRider::Mix(Ride, P, FMath::SmoothStep(0.f, .3f, Clock * Haste));
}

void AObolonVan::Stow(AObolonCharacter* Who) const
{
    FObolonAside A;
    const float T = GetBoarding();
    const bool bIn = T < 0 && !(bAfoot && !Who->Mount->IsMounted());
    if (T >= 0 || bIn)
    {
        A.On = Model;
        A.Guns = bIn ? 1 : FMath::SmoothStep(ObolonDriver::LaysAt, ObolonDriver::LaidAt, T);
        A.Pack = bIn ? 1 : FMath::SmoothStep(ObolonDriver::PackAt, ObolonDriver::PackedAt, T);
        // Автомат стоит между кожухом мотора и правым сиденьем, второй рядом; рюкзак на сиденье.
        A.Butt[0] = FVector(164, 20.5, 87);
        A.Butt[1] = FVector(167, 27, 87);
        A.Along = FVector(-.47, 0, .88);
        A.Up = FVector(-.88, 0, -.47);
        A.Floor = FVector(113, 46, 112.5);
        const double Out = bRight ? 1 : -1;
        A.Gate = FVector(139, 112 * Out, 152);
        A.Within = FVector(128, 22 * Out, 170);
        A.Level = FVector(0, -Out, .12).GetSafeNormal();
    }
    Who->Equipment->LayAside(A);
}

void AObolonVan::OnRiderChanged(AObolonCharacter* Rider)
{
    if (Last.IsValid() && Last != Rider) Last->Equipment->LayAside(FObolonAside());
    Last = Rider;
    SetActorTickEnabled(true);
    Movement->SetComponentTickEnabled(true);
    Movement->SetInput(FObolonMountInput());
    for (UBoxComponent* B : Hull) B->SetCanEverAffectNavigation(false);
    Arm->Follow(Rider);
    Kick = Look = Back = 0;
    bKey = bTried = false;
    Cranks = 0;
    if (!Rider)
    {
        if (UObolonRiderFigure* Man = Seat->GetFigure()) Man->SetHeadless(false);
        if (bInside) { bInside = false; Camera->SetActive(true); CabCamera->SetActive(false); if (Glass) Glass->SetScalarParameterValue(TEXT("Opacity"), .24f); }
        return;
    }
    // Рядом дерутся — вдвое быстрее.
    const auto* Ears = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    Haste = Ears && Ears->IsFight(Rider->GetActorLocation(), 4500) ? 2.f : 1.f;
    bAfoot = false;
    Seat->Saddle.MountTime = ObolonDriver::Length(bRight, false) / Haste;
}

// ---------------------------------------------------------------- Двери: подойти, сесть, выйти

FTransform AObolonVan::DoorSpot(bool bFar) const { return ObolonDriver::Spot(bFar) * FTransform(FRotator(0, GetActorRotation().Yaw, 0), Seat->GetGround()); }

bool AObolonVan::DoorFree(bool bFar, const AActor* But) const
{
    const FTransform Ground(FRotator(0, GetActorRotation().Yaw, 0), Seat->GetGround());
    FCollisionQueryParams Q = Seat->Query(TEXT("ObolonVanDoor"));
    if (But) Q.AddIgnoredActor(But);
    const double Out = bFar ? 1 : -1;
    double Z = 0;
    const FVector Feet = DoorSpot(bFar).GetLocation();
    const AObolonCity* City = AObolonCity::Get(this);
    if ((City && !City->Allows(FVector2D(Feet) / 100)) || !Seat->FindFloor(Feet, 60, 90, Z)) return false;
    // Дверь распахивается назад на 84 см, герой стоит за её краем.
    return !GetWorld()->OverlapBlockingTestByChannel(Ground.TransformPosition(FVector(172, 138 * Out, 130)), Ground.GetRotation(), ECC_Pawn, FCollisionShape::MakeBox(FVector(34, 36, 50)), Q)
        && !GetWorld()->OverlapBlockingTestByChannel(FVector(Feet.X, Feet.Y, Z + 96), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(33, 90), Q);
}

void AObolonVan::FindExits(TArray<FVector>& Out) const
{
    for (const bool bFar : {false, true}) if (DoorFree(bFar, Seat->GetRider())) Out.Add(DoorSpot(bFar).GetLocation());
}

float AObolonVan::Leave(const FVector& Feet)
{
    const auto* Ears = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    Haste = Ears && Ears->IsFight(GetActorLocation(), 4500) ? 2.f : 1.f;
    bAfoot = true;
    for (const bool bFar : {false, true}) if (FVector::DistSquared2D(Feet, DoorSpot(bFar).GetLocation()) < 400) { bRight = bFar; bAfoot = false; }
    // Обе двери заперты стенами: вылезает через корму.
    return Seat->Saddle.DismountTime = bAfoot ? .8f : ObolonDriver::Length(bRight, true) / Haste;
}

bool AObolonVan::EnterVehicle(AObolonCharacter* Who)
{
    FText Why;
    if (!Who || Comer.IsValid()) return false;
    Care->StopCare();
    if (!CanEnterVehicle(Who, Why)) return Who->Mount->TryMount(this); // скажет, почему нельзя
    const bool bFar = GetActorTransform().InverseTransformPosition(Who->GetActorLocation()).Y > 0;
    const bool bNear = DoorFree(bFar, Who);
    if (!bNear && !DoorFree(!bFar, Who))
    {
        if (AObolonPlayer* P = Cast<AObolonPlayer>(Who->GetController())) P->Say(T(TEXT("Двери не открыть: тесно")));
        return false;
    }
    bRight = bNear ? bFar : !bFar;
    Comer = Who;
    ComeUntil = GetWorld()->GetTimeSeconds() + 7;
    Who->SetFootControls(false); // идёт сам; своя клавиша шага отменяет
    SetActorTickEnabled(true);
    return true;
}

void AObolonVan::StopAwait(bool bBack)
{
    if (Comer.IsValid() && bBack && Comer->Mount->IsOnFoot()) Comer->SetFootControls(true);
    Comer = nullptr;
}

void AObolonVan::Await(float Dt)
{
    AObolonCharacter* Who = Comer.Get();
    const APlayerController* PC = Cast<APlayerController>(Who->GetController());
    bool bOwn = !PC || Who->Stats->IsDead() || !Who->Mount->IsOnFoot() || GetWorld()->GetTimeSeconds() > ComeUntil;
    if (PC) for (const FKey& K : {EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::SpaceBar}) bOwn |= PC->WasInputKeyJustPressed(K);
    if (bOwn) { StopAwait(true); return; }
    const FTransform Ground(FRotator(0, GetActorRotation().Yaw, 0), Seat->GetGround()), Spot = DoorSpot(bRight);
    const FVector Me = Ground.InverseTransformPosition(Who->GetFeet());
    const double Out = bRight ? 1 : -1, End = Me.X > 0 ? 1 : -1;
    FVector To = Spot.GetLocation();
    // Машина не насквозь: сначала обойти угол.
    bool bLast = Me.Y * Out > 112;
    if (!bLast) To = Ground.TransformPosition(FMath::Abs(Me.X) > 268 ? FVector(300 * End, 158 * Out, 0) : FVector(306 * End, 158 * FMath::Sign(Me.Y), 0));
    const double Left = FVector::Dist2D(To, Who->GetFeet());
    if (!bLast || Left > 75) { Who->AddMovementInput((To - Who->GetFeet()).GetSafeNormal2D(), 1, true); return; }
    if (!Who->StepTo(To, float(Spot.Rotator().Yaw), Dt, 14)) return;
    StopAwait(false);
    if (!Who->Mount->TryMount(this)) Who->SetFootControls(true);
}

// ---------------------------------------------------------------- Удары

void AObolonVan::Hit(float Kmh, const FVector& Normal, const FVector& At, AActor* Other)
{
    const FVector Flat = GetActorTransform().InverseTransformVectorNoScale(Normal);
    Kick = FMath::Clamp(Kmh * .35f, 1.5f, 14.f);
    KickWay = FVector2D(Flat.Y, .6).GetSafeNormal();
    // Упёрлась и толкается — это один удар, а не двадцать.
    const double Now = GetWorld()->GetTimeSeconds();
    if (const bool bAgain = Now - HitAt < .5; Kmh > 8 && !bAgain)
    {
        const auto& S = UObolonVanSettings::Get();
        const bool bHard = Kmh > S.HitKmh.Y;
        const FVector2D Loss = LossOf(Kmh);
        HitAt = Now;
        Sound->Play(bHard ? TEXT("Crash") : TEXT("Bump"), bHard ? 1 : FMath::Clamp(Kmh / 25, .35f, 1.f));
        // В записи сильного удара нет железа.
        if (bHard) Sound->Play(TEXT("Crash"), .7f, 3, .8f, TEXT("/Game/Obolon/Mounts/Scooter/S_Scooter_"));
        ObolonNoise::Make(Seat->GetRider() ? static_cast<AActor*>(Seat->GetRider()) : this, At, Kmh > S.HitKmh.X ? S.HitNoise : S.HitNoise * .6f, TEXT("Crash"));
        if (Loss.X > 0) Mark(At, -Normal, bHard);
        Wound(float(Loss.X), float(Loss.Y), At);
        if (AObolonCharacter* Who = Kmh > S.HitKmh.Z ? Seat->GetRider() : nullptr)
        {
            FObolonStrike Blow;
            Blow.Damage = S.DriverHurt;
            Blow.Kind = EObolonDamageKind::Fixed;
            Blow.Direction = -Normal;
            Blow.SourceID = TEXT("Car");
            Blow.Hit = FHitResult(Who, nullptr, Who->GetActorLocation(), Normal);
            ObolonCombat::Deliver(Who, Blow, nullptr);
        }
        if (Loss.Y >= S.EngineLoss.Z && bMotor) StopMotor(true);
    }
    UE_LOG(LogObolonVan, Verbose, TEXT("Hit %.0f km/h at %s, %s"), Kmh, *At.ToString(), *GetNameSafe(Other));
}

void AObolonVan::Knock(AActor* Who, const FVector& Way)
{
    Kick = FMath::Max(Kick, 3.f);
    KickWay = FVector2D(.3, .95);
    if (AObolonGuard* Man = Cast<AObolonGuard>(Who)) Man->KnockDown(Way);
}

// ---------------------------------------------------------------- Место

void AObolonVan::SetAt(FVector2D P, float Yaw, double NearZ)
{
    Seat->MoveTo(P, Yaw);
    if (const AObolonCity* City = NearZ < 1e8 ? AObolonCity::Get(this) : nullptr)
        SetActorLocation(FVector(P * 100, City->GroundZ(P, NearZ) + Seat->FootOffset), false, nullptr, ETeleportType::TeleportPhysics);
    Movement->SetComponentTickEnabled(true);
}

void AObolonVan::SetState(const FObolonVanState& To)
{
    State = To;
    State.Fuel = FMath::Clamp(State.Fuel, 0.f, UObolonVanSettings::Get().Tank);
    Glare = -1;
    SetActorTickEnabled(true);
    ShowMarks();
    ShowCargo();
}

bool AObolonVan::FindRoad(FVector2D& Best, float& BestYaw) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City) return false;
    auto Road = [&](const FVector2D& P) { return (City->ReadGrid(P) & 4096) && City->Allows(P); };
    const FVector2D Me = GetXY();
    for (double R = 4; R < 260; R += 4) for (int32 K = 0, N = FMath::Max(8, int32(R * 1.2)); K < N; ++K)
    {
        const double A = K * UE_TWO_PI / N;
        const FVector2D P = Me + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
        if (!Road(P)) continue;
        // Вдоль дороги: сторона, где она тянется дальше всего.
        float Long = 0, Yaw = 0;
        for (int32 D = 0; D < 18; ++D)
        {
            const FVector2D Way(FMath::Cos(FMath::DegreesToRadians(D * 10.)), FMath::Sin(FMath::DegreesToRadians(D * 10.)));
            float Run = 0;
            for (const double S : {1., -1.}) for (double L = 1; L < 30 && Road(P + Way * (L * S)); L += 1.5) Run += 1.5f;
            if (Run > Long) { Long = Run; Yaw = D * 10; }
        }
        if (Long < 14) continue;
        if (FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, GetYaw())) > 90) Yaw += 180;
        const FTransform At(FRotator(0, Yaw, 0), FVector(P * 100, City->GroundZ(P) + 4));
        bool bClear = true;
        for (const FVector& C : {FVector(260, -105, 0), FVector(260, 105, 0), FVector(-260, -105, 0), FVector(-260, 105, 0)}) bClear &= Road(FVector2D(At.TransformPosition(C)) / 100);
        if (!bClear || City->NearestUnbuilt(P) < 4 || !Movement->Fits(At, -12)) continue;
        Best = P;
        BestYaw = Yaw;
        return true;
    }
    return false;
}

bool AObolonVan::PushOut()
{
    FVector2D P;
    float Yaw = 0;
    AObolonCity* City = AObolonCity::Get(this);
    if (!City || Seat->GetRider() || !FindRoad(P, Yaw)) return false;
    SetAt(P, Yaw);
    return true;
}

// ---------------------------------------------------------------- Мотор и бензин

float AObolonVan::GetFuelShare() const { return State.Fuel / FMath::Max(1.f, UObolonVanSettings::Get().Tank); }

void AObolonVan::StartMotor(bool bQuiet)
{
    bMotor = true;
    Ran = bQuiet ? 9 : 0;
    Cranks = 0;
    NextStall = FMath::FRandRange(9.f, 20.f);
    if (!bQuiet) Sound->Start();
}

void AObolonVan::StopMotor(bool bStalled)
{
    if (!bMotor) return;
    bMotor = false;
    Cranks = bStalled ? -1.6f : 0; // заглохла под газом: сначала докатится, потом стартер
    Sound->Stop(bStalled);
}

void AObolonVan::Engine(float Dt)
{
    const auto& S = UObolonVanSettings::Get();
    AObolonCharacter* Who = Seat->GetRider();
    const bool bDriver = Who && Who->Mount->IsMounted(), bOut = Who && Who->Mount->GetState() == EObolonMountState::Dismounting;
    AObolonPlayer* P = Who ? Cast<AObolonPlayer>(Who->GetController()) : nullptr;
    auto Tell = [&](const TCHAR* Text) { if (P) P->Say(T(Text)); };
    GearAgo += Dt;
    Ran += Dt;
    if (bMotor && (!Who || bOut)) StopMotor(false);
    // Ключ поворачивает рука в конце посадки. Из сохранения герой появляется за рулём: мотор уже работает.
    if (const float Board = GetBoarding(); Who && !bKey && !bOut && (bDriver || Board >= ObolonDriver::Length(bRight, false) - (ObolonDriver::Boards - ObolonDriver::KeyAt)))
    {
        bKey = true;
        if (CanRun()) StartMotor(Board < 0);
        else { bTried = true; Sound->Play(TEXT("NoStart"), .9f); Cranks = -2.9f; Tell(State.Fuel > 0 ? TEXT("Не заводится: мотор разбит") : TEXT("Не заводится: бак пуст")); }
    }
    const bool bGas = bDriver && FMath::Abs(Input.Throttle) > .1f;
    bool bCranks = false;
    if (bDriver && !bMotor && bKey)
    {
        if (!bGas) { Cranks = FMath::Min(0.f, Cranks + Dt); bTried = bTried && Cranks < 0; }
        else if ((Cranks += Dt) > .15f)
        {
            if (CanRun()) StartMotor();
            else
            {
                bCranks = true;
                if (!bTried) { bTried = true; Tell(State.Fuel > 0 ? TEXT("Не заводится: мотор разбит") : TEXT("Не заводится: бак пуст")); }
            }
        }
    }

    const float Speed = FMath::Abs(Movement->GetSpeed()), Kmh = Speed * .036f;
    if (bMotor)
    {
        const bool bHad = State.Fuel > 0;
        State.Fuel = FMath::Max(0.f, State.Fuel - Speed * Dt / 1e5f * S.PerKm);
        const bool bLow = GetFuelShare() < S.LowShare;
        if (!bLow) bWarned = false;
        else if (!bWarned) { bWarned = true; Tell(TEXT("Бензин на исходе")); }
        // На последних литрах чихает: тяга пропадает на полсекунды.
        if (bLow && Movement->GetThrottle() > .3f && (NextMiss -= Dt) <= 0) { NextMiss = FMath::FRandRange(1.2f, 3.2f); Movement->Stutter(FMath::FRandRange(.25f, .55f)); }
        if (State.Fuel <= 0) { if (bHad) Tell(TEXT("Бензин кончился")); StopMotor(true); }
        else if (State.Engine <= 0) { Tell(TEXT("Мотор разбит")); StopMotor(true); }
        else if (State.Engine < 30 && Movement->GetThrottle() > .3f && (NextStall -= Dt) <= 0) StopMotor(true);
    }
    Movement->SetPower(bMotor && Ran > Catch, 1, GetPull());

    // Дымит, пока работает на последних процентах, и сразу после сильного удара.
    Smoking = FMath::Max(0.f, Smoking - Dt);
    const float Rate = bMotor && State.Engine < 30 ? 9 : Smoking > 0 ? 7 : 0;
    if (Rate > 0)
        if (AObolonFx* Fx = AObolonFx::Get(this))
            for (SmokeDebt = FMath::Min(SmokeDebt + Rate * Dt, 3.f); SmokeDebt >= 1; --SmokeDebt)
                Fx->Smoke(Model->GetComponentTransform().TransformPosition(Grille + FVector(0, FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-8.f, 14.f))), FVector(0, 0, 55) - GetActorForwardVector() * 12, 15);

    // Газ на нейтрали: машина стоит на тормозе.
    const bool bRev = bDriver && bMotor && Ran > 2 && Input.bBrake && Input.Throttle > .3f && Speed < 1;
    if (bRev && !bRevved) Sound->Rev();
    bRevved = bRev;
    bSkids = bDriver && Movement->GetBrake() > .8f && Kmh > (bSkids ? 6 : 25);
    Sound->Skid(bSkids, Movement->IsOnRoad());
    NextCreak -= Dt;
    if (NextCreak <= 0 && Movement->GetJolt() > 2.5f && Kmh > 4) { NextCreak = 4; Sound->Play(TEXT("Creak"), FMath::Clamp(Movement->GetJolt() * .09f, .25f, .8f)); }
    if (bMotor && Kmh > 3 && (NextNoise -= Dt) <= 0) { NextNoise = .7f; ObolonNoise::Make(Who, GetActorLocation() + FVector(0, 0, 100), S.DriveNoise, TEXT("Car")); }

    UObolonVanSound::FNow N;
    N.Rpm = Movement->GetRpm();
    N.Gas = Movement->GetThrottle();
    N.Kmh = Movement->GetKmh();
    N.bMotor = bMotor;
    N.bCough = Movement->IsStuttering() || Movement->GetShifting() < S.ShiftTime;
    N.bCrank = bCranks;
    N.bRoad = Movement->IsOnRoad();
    N.bWipe = Wipe > 0;
    N.bPour = Care->IsPouring();
    N.Loose = State.Body < 60 ? 1 - State.Body / 90 : 0;
    Sound->Sing(N, Dt);
}

void AObolonVan::Honk(bool bOn)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!bOn || Now - HornAt < 1.1) return;
    HornAt = Now;
    Sound->Play(TEXT("Horn"), 1);
    ObolonNoise::Make(Seat->GetRider(), GetActorLocation() + FVector(0, 0, 120), UObolonVanSettings::Get().HornNoise, TEXT("Horn"));
}

// ---------------------------------------------------------------- Поломки и ремонт

FVector2D AObolonVan::LossOf(float Kmh)
{
    const auto& S = UObolonVanSettings::Get();
    const int32 I = Kmh > S.HitKmh.Z ? 2 : Kmh > S.HitKmh.Y ? 1 : Kmh > S.HitKmh.X ? 0 : -1;
    return I < 0 ? FVector2D::ZeroVector : FVector2D(S.BodyLoss[I], S.EngineLoss[I]);
}

void AObolonVan::Wound(float Body_, float Engine_, const FVector& At)
{
    const float Was = State.Body;
    State.Body = FMath::Max(0.f, State.Body - Body_);
    State.Engine = FMath::Max(0.f, State.Engine - Engine_);
    if (Engine_ > 0) Smoking = FMath::Max(Smoking, Engine_ * .3f);
    if (Was >= 30 && State.Body < 30)
    {
        // Фара — с той стороны, куда ударили; вместе с ней трескается стекло.
        (GetActorTransform().InverseTransformPosition(At).Y < 0 ? State.bLeftOut : State.bRightOut) = true;
        Glare = -1;
        Sound->Play(TEXT("Glass"), .9f);
    }
    ShowMarks();
    SetActorTickEnabled(true);
}

float AObolonVan::TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* With)
{
    const float Out = Super::TakeDamage(Damage, Event, By, With);
    if (Damage > 0 && Event.IsOfType(FPointDamageEvent::ClassID)) Wound(UObolonVanSettings::Get().BulletLoss, 0, static_cast<const FPointDamageEvent&>(Event).HitInfo.ImpactPoint);
    return Out;
}

// Место удара известно по коробке кузова, наклейка ложится на настоящую стенку под ней.
void AObolonVan::Mark(const FVector& At, const FVector& Outward, bool bDeep)
{
    const FVector Way = FVector(Outward.X, Outward.Y, 0).GetSafeNormal(UE_SMALL_NUMBER, -GetActorForwardVector());
    const FTransform Car = Model->GetComponentTransform();
    FVector Local = Car.InverseTransformPosition(At);
    Local.Z = FMath::Clamp(Local.Z, 74., 128.);
    const FVector Mid = Car.TransformPosition(Local);
    FHitResult Hit;
    if (!Shell->GetStaticMesh() || !Shell->LineTraceComponent(Hit, Mid + Way * 70, Mid - Way * 110, FCollisionQueryParams(TEXT("ObolonDent"), true))) return;
    FObolonVanDent D;
    D.At = Car.InverseTransformPosition(Hit.ImpactPoint);
    D.Out = Car.InverseTransformVectorNoScale(Way);
    D.Cell = FMath::RandRange(0, 3) + (bDeep ? 4 : 0);
    D.Size = bDeep ? FMath::FRandRange(52.f, 74.f) : FMath::FRandRange(38.f, 56.f);
    D.Turn = FMath::FRandRange(-14.f, 14.f);
    State.Dents.Add(D);
    if (State.Dents.Num() > MostMarks) State.Dents.RemoveAt(0);
}

void AObolonVan::ShowMarks()
{
    if (Glass)
    {
        // Трещина — на лобовом, напротив разбитой фары.
        Glass->SetScalarParameterValue(TEXT("Crack"), State.Body < 30 ? 1 : 0);
        Glass->SetVectorParameterValue(TEXT("CrackAt"), FLinearColor(State.bLeftOut ? -38 : 34, 172, 0, 0));
    }
    // Разбитая фара — такая же наклейка, но её место известно.
    TArray<FObolonVanDent> All = State.Dents;
    for (const int32 Side : {-1, 1}) if (Side < 0 ? State.bLeftOut : State.bRightOut) { FObolonVanDent& D = All.AddDefaulted_GetRef(); D.At = Lamp * FVector(1, Side, 1); D.Cell = Side < 0 ? 8 : 9; D.Size = LampWide; D.Turn = 0; }
    UMaterialInterface* Sheet = All.Num() ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Obolon/Mounts/Van/M_VanMark.M_VanMark"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
    const int32 Want = Sheet ? All.Num() : 0;
    while (Marks.Num() > Want) if (UDecalComponent* D = Marks.Pop()) D->DestroyComponent();
    for (int32 I = 0; I < Want; ++I)
    {
        const FObolonVanDent& M = All[I];
        if (!Marks.IsValidIndex(I))
        {
            UDecalComponent* D = NewObject<UDecalComponent>(this);
            D->SetupAttachment(Model);
            D->SetDecalMaterial(Sheet);
            D->SetFadeScreenSize(.004f);
            D->RegisterComponent();
            Marks.Add(D);
        }
        UDecalComponent* D = Marks[I];
        D->DecalSize = FVector(16, M.Size * (M.Cell < 4 ? .25f : .5f), M.Size * .5f);
        const FVector Up = FQuat(M.Out, FMath::DegreesToRadians(M.Turn)).RotateVector(FVector::VectorPlaneProject(M.Cell < 4 ? M.Out ^ FVector::UpVector : FVector::UpVector, M.Out).GetSafeNormal());
        D->SetRelativeLocationAndRotation(M.At, FRotationMatrix::MakeFromXZ(-M.Out, Up).ToQuat());
        D->SetDecalColor(FLinearColor(float(M.Cell), 0, 0, 1));
        D->MarkRenderStateDirty();
    }
}

int32 AObolonVan::CountPart(FName Item) const
{
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    return (P ? P->Inventory->Has(Item) : 0) + State.Trunk.Has(Item);
}

bool AObolonVan::TakePart(FName Item, int32 Count)
{
    if (CountPart(Item) < Count) return false;
    AObolonPlayer* P = AObolonPlayer::Get(this);
    // Сначала у героя, потом из багажника.
    const int32 Mine = P ? FMath::Min(Count, P->Inventory->Has(Item)) : 0;
    if (Mine > 0) P->Inventory->Remove(Item, Mine);
    if (Count > Mine) { State.Trunk.Remove(Item, Count - Mine); ShowCargo(); }
    return true;
}

FText AObolonVan::WhyNotFuel() const
{
    const auto& S = UObolonVanSettings::Get();
    return State.Fuel > S.Tank - S.Canister ? T(TEXT("Бак почти полный")) : CountPart(CanisterId) < 1 ? T(TEXT("Нет канистры с бензином")) : FText();
}

FText AObolonVan::WhyNotMend(bool bBody) const
{
    const auto& S = UObolonVanSettings::Get();
    const float Now = bBody ? State.Body : State.Engine;
    const bool bLamp = bBody && (State.bLeftOut || State.bRightOut), bTools = CountPart(ToolsId) > 0, bMetal = CountPart(MetalId) > 0, bWires = CountPart(WiresId) > 0;
    if (Now > 99.5f && !bLamp) return T(TEXT("Чинить нечего"));
    if (bLamp && bWires) return FText();
    if (Now > 99.5f) return T(TEXT("Фара разбита: нужны провода"));
    if (!bTools && Now >= S.BareLimit) return T(TEXT("Дальше — только с инструментами"));
    return bMetal ? FText() : T(TEXT("Нужны металлические детали"));
}

bool AObolonVan::Refuel(AObolonCharacter* Who)
{
    const auto& S = UObolonVanSettings::Get();
    if (!WhyNotFuel().IsEmpty() || !TakePart(CanisterId)) return false;
    State.Fuel = FMath::Min(S.Tank, State.Fuel + S.Canister);
    AObolonPlayer* P = AObolonPlayer::Get(this);
    // Пустая остаётся у него. Руки заняты — в багажник, там полно — на землю.
    if (!P || P->Inventory->Add(EmptyId) <= 0)
    {
        if (Window().GetFree(State.Trunk) >= UObolonInventory::SizeOf(EmptyId)) { State.Trunk.Add(EmptyId, 1); ShowCargo(); }
        else if (Who) AObolonPickup::DropItem(Who, EmptyId, 1);
    }
    if (P) P->Say(FText::FromString(FString::Printf(TEXT("В баке %.0f л из %.0f"), State.Fuel, S.Tank)));
    return true;
}

bool AObolonVan::Mend(bool bBody)
{
    if (!WhyNotMend(bBody).IsEmpty()) return false;
    const auto& S = UObolonVanSettings::Get();
    float& Now = bBody ? State.Body : State.Engine;
    const float Most = CountPart(ToolsId) > 0 ? 100.f : S.BareLimit;
    const int32 N = FMath::Min(CountPart(MetalId), FMath::CeilToInt32(FMath::Max(0.f, Most - Now) / S.PerPart - .01f));
    if (N > 0 && TakePart(MetalId, N)) Now = FMath::Min(Most, Now + N * S.PerPart);
    bool bLamp = false;
    if (bBody) for (bool* Out : {&State.bLeftOut, &State.bRightOut}) if (*Out && TakePart(WiresId)) { *Out = false; bLamp = true; }
    // Выправленный кузов: следов остаётся столько, сколько осталось поломок.
    if (bBody) State.Dents.SetNum(FMath::Min(State.Dents.Num(), FMath::CeilToInt32(MostMarks * (1 - State.Body / 100) * .8f)));
    Glare = -1;
    ShowMarks();
    if (AObolonPlayer* P = AObolonPlayer::Get(this))
        P->Say(FText::FromString(FString::Printf(TEXT("%s: %.0f %%%s"), bBody ? TEXT("Кузов") : TEXT("Мотор"), Now, bLamp ? TEXT(", фара снова светит") : bBody && (State.bLeftOut || State.bRightOut) ? TEXT(". Фаре нужны провода") : TEXT(""))));
    return true;
}

// ---------------------------------------------------------------- Багажник

FObolonStashWindow AObolonVan::Window() const
{
    FObolonStashWindow W;
    W.Title = T(TEXT("Багажник"));
    W.Inside = T(TEXT("В багажнике"));
    W.Full = T(TEXT("Багажник полон"));
    W.Slots = UObolonVanSettings::Get().TrunkSlots;
    return W;
}

void AObolonVan::FillPage(FObolonPanelPage& Page) const { Window().Fill(this, State.Trunk, Page); }

bool AObolonVan::Pick(int32 Column, FName Row, bool bAll, AActor* User)
{
    const bool bDone = Window().Pick(this, State.Trunk, Column, Row, bAll, User);
    if (bDone) ShowCargo();
    ObolonState::Play(this, bDone ? TEXT("Take") : TEXT("Deny"), .6f);
    return true;
}

void AObolonVan::PanelClosed() { Care->Shut(); }

int32 AObolonVan::GetCargoLook() const
{
    const int32 N = State.Trunk.CountCells();
    return N <= 0 ? 0 : N * 2 <= UObolonVanSettings::Get().TrunkSlots ? 1 : 2;
}

void AObolonVan::ShowCargo()
{
    const int32 Want = GetCargoLook();
    if (Want == CargoLook) return;
    CargoLook = Want;
    const int32 N = Want == 0 ? 0 : Want == 1 ? FewLoads : int32(UE_ARRAY_COUNT(Loads));
    for (int32 I = Cargo.Num(); I < N; ++I)
    {
        auto* C = NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(Model);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false); // внутри закрытого кузова
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), Loads[I].Mesh, *FPackageName::GetShortName(Loads[I].Mesh)), nullptr, LOAD_NoWarn | LOAD_Quiet));
        C->SetRelativeLocationAndRotation(Loads[I].At, FRotator(0, Loads[I].Yaw, 0));
        C->RegisterComponent();
        Cargo.Add(C);
    }
    for (int32 I = 0; I < Cargo.Num(); ++I) Cargo[I]->SetVisibility(I < N);
}

// ---------------------------------------------------------------- Подсказка и панель

AObolonVan::EPart AObolonVan::Aimed(const AActor* User) const
{
    // Дело начато — подсказка та же до конца.
    if (Care->GetWork() == EObolonVanWork::Pour) return EPart::Cap;
    if (Care->GetWork() == EObolonVanWork::Trunk) return EPart::Trunk;
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (!Who || Seat->GetRider() || FMath::Abs(GetKmh()) > .5f) return EPart::Ride;
    FVector From, Dir;
    Who->GetLookRay(From, Dir);
    const FTransform Car = Model->GetComponentTransform();
    const FVector O = Car.InverseTransformPosition(From), D = Car.InverseTransformVectorNoScale(Dir), Me = Car.InverseTransformPosition(Who->GetActorLocation());
    if (Me.X < TailX && FMath::Abs(Me.Y) < 150 && D.X > .15)
    {
        const FVector P = O + D * ((TailX - O.X) / D.X);
        if (FMath::Abs(P.Y) < 98 && P.Z > 30 && P.Z < 235) return EPart::Trunk;
    }
    if (Me.Y < CapAt.Y && D.Y > .15 && FVector::Dist2D(Me, CapAt) < 210)
    {
        const FVector P = O + D * ((CapAt.Y - O.Y) / D.Y);
        // Рядом дверь водителя: крышка отзывается, только когда есть что лить.
        if (FVector2D(P.X - CapAt.X, P.Z - CapAt.Z).Size() < CapWide && CountPart(CanisterId) > 0) return EPart::Cap;
    }
    return EPart::Ride;
}

void AObolonVan::OnUsed_Implementation(AActor* User)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (Care->GetWork() == EObolonVanWork::Pour) { Care->Finish(); return; }
    if (Aimed(User) == EPart::Trunk) Care->Start(Who, EObolonVanWork::Trunk);
    else EnterVehicle(Who);
}

bool AObolonVan::BeginInteraction(AActor* User) { return Aimed(User) != EPart::Cap || Care->Start(Cast<AObolonCharacter>(User), EObolonVanWork::Pour, true); }
void AObolonVan::CancelInteraction(AActor* User, EObolonInteractionCancel Why) { if (Care->GetWork() == EObolonVanWork::Pour) Care->StopCare(); }

void AObolonVan::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    Seat->Describe(User, D);
    D.ObjectID = CarId;
    D.InteractionType = EObolonInteractionType::Drive;
    const EPart Part = Aimed(User);
    if (Part != EPart::Ride)
    {
        D.bEnabled = D.bShowWhenUnavailable = true;
        D.FailureText = FText();
        if (Part == EPart::Cap)
        {
            ObolonUse::Fill(D, TEXT("Van.Fuel"), EObolonInteractionType::Use, T(TEXT("Заправить")), UObolonVanSettings::Get().PourTime);
            D.DisplayName = T(TEXT("Бак"));
            D.Details = FText::FromString(FString::Printf(TEXT("%.0f л из %.0f"), State.Fuel, UObolonVanSettings::Get().Tank));
            D.MaxDistance = 260;
            if (const FText Why = WhyNotFuel(); Care->GetWork() != EObolonVanWork::Pour && !Why.IsEmpty()) ObolonUse::Deny(D, Why);
        }
        else
        {
            ObolonUse::Fill(D, TEXT("Van.Trunk"), EObolonInteractionType::Storage, T(TEXT("Открыть багажник")));
            D.MaxDistance = 260;
            if (Care->IsBusy()) D.bEnabled = D.bShowWhenUnavailable = false;
            else if (!Care->HasRoom(User)) ObolonUse::Deny(D, T(TEXT("Двери не открыть")));
        }
        return;
    }
    if (Comer.IsValid() || Care->IsBusy()) D.bEnabled = D.bShowWhenUnavailable = false;
}

void AObolonVan::FillCard(const AActor* User, FObolonCard& Card) const
{
    const auto& S = UObolonVanSettings::Get();
    FObolonInteractionData Ride;
    GetInteractionData(User, Ride);
    const EPart Part = Aimed(User);
    const FText Taken = Seat->GetRider() ? T(TEXT("Занято")) : FMath::Abs(GetKmh()) > .5f ? T(TEXT("Машина катится")) : FText();
    Card.Name = Seat->MountName;
    Card.About = FText::FromString(FString::Printf(TEXT("Бензин: %.0f из %.0f л"), State.Fuel, S.Tank));
    FString How = FString::Printf(TEXT("Мотор %.0f %%, кузов %.0f %%"), State.Engine, State.Body);
    if (State.bLeftOut || State.bRightOut) How += TEXT(", фара разбита");
    Card.State = FText::FromString(How);
    Card.Bar = FMath::Min(State.Engine, State.Body) / 100;
    // У крышки бака главное действие — заправка, она в панели своей строкой.
    if (Part == EPart::Cap) Card.Add(TEXT("Ride"), EObolonInteractionType::Drive, Seat->EnterText, Taken);
    else Card.Add(TEXT("Main"), Ride.InteractionType, Ride.ActionText, Ride.bEnabled ? FText() : Ride.FailureText);
    auto Row = [&](const TCHAR* Id, EObolonInteractionType Type, const TCHAR* Text, const FText& Why) { Card.Add(Id, Type, T(Text), !Taken.IsEmpty() ? Taken : Why); };
    Row(TEXT("Fuel"), EObolonInteractionType::Use, TEXT("Заправить"), WhyNotFuel());
    Row(TEXT("Engine"), EObolonInteractionType::Repair, TEXT("Починить мотор"), WhyNotMend(false));
    Row(TEXT("Body"), EObolonInteractionType::Repair, TEXT("Починить кузов"), WhyNotMend(true));
    const AObolonCity* City = AObolonCity::Get(this);
    const bool bRoad = City && (City->ReadGrid(GetXY()) & 4096);
    Card.Add(TEXT("Push"), EObolonInteractionType::Use, T(TEXT("Вытолкать на дорогу")), bRoad && Movement->IsOnRoad() ? T(TEXT("Уже на дороге")) : Taken, 2.5f);
}

void AObolonVan::PickAction(AActor* User, FName Id)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    AObolonPlayer* P = Who ? Cast<AObolonPlayer>(Who->GetController()) : nullptr;
    if (Id == TEXT("Ride")) { if (Who) { Who->Interaction->CloseCard(); EnterVehicle(Who); } return; }
    if (Id == TEXT("Fuel") || Id == TEXT("Engine") || Id == TEXT("Body"))
    {
        const bool bFuel = Id == TEXT("Fuel"), bBody = Id == TEXT("Body");
        if ((bFuel ? WhyNotFuel() : WhyNotMend(bBody)).IsEmpty()) Care->Start(Who, bFuel ? EObolonVanWork::Pour : bBody ? EObolonVanWork::Body : EObolonVanWork::Engine);
        return;
    }
    if (Id != TEXT("Push") || !Who) return;
    if (!PushOut()) { if (P) P->Say(T(TEXT("Дороги рядом нет"))); return; }
    // Герой толкал её до самой дороги и стоит у двери.
    if (P && P->PlayerCameraManager) P->PlayerCameraManager->StartCameraFade(1, 0, 1.2f, FLinearColor::Black, false, false);
    const FTransform Spot = DoorSpot(false);
    if (AObolonCity* City = AObolonCity::Get(this)) City->PlaceOnFoot(Who, FVector2D(Spot.GetLocation()) / 100, float(Spot.Rotator().Yaw), Spot.GetLocation().Z);
}
