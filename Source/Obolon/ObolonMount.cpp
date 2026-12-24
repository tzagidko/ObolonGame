#include "ObolonMount.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonFx.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonInterior.h"
#include "ObolonMountComponent.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Animation/Skeleton.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ReferenceSkeleton.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonMount, Log, All);

// ---------------------------------------------------------------- Примитивы

UStaticMeshComponent* ObolonShape::Add(AActor* Owner, USceneComponent* Parent, int32 Type, const FVector& At, const FVector& Size, uint32 RGB, const FRotator& Turn)
{
    static const TCHAR* Names[] = {TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Engine/BasicShapes/Sphere.Sphere")};
    UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
    C->SetupAttachment(Parent);
    C->SetMobility(EComponentMobility::Movable);
    C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Names[FMath::Clamp(Type, 0, 2)]));
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetRelativeTransform(FTransform(Turn, At, Size / 100));
    C->bReceivesDecals = false;
    if (AObolonCity* City = AObolonCity::Get(Owner)) C->SetMaterial(0, City->Tint(RGB));
    C->RegisterComponent();
    return C;
}

// ---------------------------------------------------------------- Столкновения падающих тел

bool ObolonFall::Sweep(const UWorld* World, const FCollisionQueryParams& Query, const FVector& From, const FVector& To, float Size, FVector& Hit, FVector& Normal)
{
    if (FVector::DistSquared(From, To) < 1e-6) return false;
    FHitResult H;
    if (!World->SweepSingleByChannel(H, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Size), Query)) return false;
    Normal = H.bStartPenetrating ? H.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector) : H.ImpactNormal;
    // Уже внутри — выходит кратчайшим путём; иначе останавливается у самой преграды, не касаясь её.
    Hit = H.bStartPenetrating ? From + Normal * (FMath::Min(H.PenetrationDepth, 12.f) + .1) : H.Location + Normal * .1;
    return true;
}

// ---------------------------------------------------------------- Фигура всадника

UObolonRiderFigure::UObolonRiderFigure()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UObolonRiderFigure::Build(USkeletalMesh* Model)
{
    if (Body || Parts.Num() || (Model && Bind(Model))) return;
    // Туловище, голова, затем по две кости: левая и правая рука, левая и правая нога.
    static const uint32 Colours[] = {0x3b4a5c, 0xd9a47c, 0x3b4a5c, 0xd9a47c, 0x3b4a5c, 0xd9a47c, 0x23262b, 0x23262b, 0x23262b, 0x23262b};
    for (int32 I = 0; I < 10; ++I)
    {
        UStaticMeshComponent* C = ObolonShape::Add(GetOwner(), this, I == 0 ? 0 : I == 1 ? 2 : 1, FVector::ZeroVector, FVector(20), Colours[I]);
        C->SetUsingAbsoluteLocation(true);
        C->SetUsingAbsoluteRotation(true);
        C->SetUsingAbsoluteScale(true);
        Parts.Add(C);
    }
}

bool UObolonRiderFigure::Bind(USkeletalMesh* Model)
{
    const FReferenceSkeleton& Bones = Model->GetRefSkeleton();
    RestLocal = Bones.GetRefBonePose();
    RestWhole = RestLocal;
    Parents.Reset();
    for (int32 I = 0; I < Bones.GetNum(); ++I)
    {
        Parents.Add(Bones.GetParentIndex(I));
        if (Parents[I] != INDEX_NONE) RestWhole[I] = RestLocal[I] * RestWhole[Parents[I]];
    }
    const bool bFits = Rig.Init([&](FName Name, FVector& Place)
    {
        const int32 I = Bones.FindBoneIndex(Name);
        if (I == INDEX_NONE) return false;
        Place = RestWhole[I].GetLocation();
        return true;
    });
    if (!bFits)
    {
        UE_LOG(LogObolonMount, Warning, TEXT("%s: в скелете нет нужных костей, всадник останется из примитивов"), *Model->GetName());
        return false;
    }
    Driven.Init(INDEX_NONE, Bones.GetNum());
    for (int32 K = 0; K < FObolonRiderRig::Count; ++K)
        if (const int32 I = Bones.FindBoneIndex(FObolonRiderRig::NameOf(K)); I != INDEX_NONE) Driven[I] = K;
    Body = NewObject<UPoseableMeshComponent>(GetOwner());
    Body->SetupAttachment(this);
    Body->SetUsingAbsoluteLocation(true);
    Body->SetUsingAbsoluteRotation(true);
    Body->SetUsingAbsoluteScale(true);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetSkinnedAssetAndUpdate(Model);
    Body->BoundsScale = 1.7f; // наклоны, падение, нога через круп
    Body->bReceivesDecals = false;
    Body->RegisterComponent();
    return true;
}

void UObolonRiderFigure::Show(const UObolonMountComponent* From)
{
    if (From != Driver.Get() || !From) { Rag.Stop(); Blend = 1; }
    Driver = From;
    SetComponentTickEnabled(From != nullptr);
    if (!From) Reveal(false); // покажется в конце кадра, уже в нужной позе
}

void UObolonRiderFigure::Reveal(bool bOn)
{
    if (bShown == bOn) return;
    bShown = bOn;
    if (Body) Body->SetVisibility(bOn);
    for (UStaticMeshComponent* C : Parts) if (C) C->SetVisibility(bOn);
}

FVector UObolonRiderFigure::GetHead() const
{
    return Last.Hips + (Body ? Rig.At[FObolonRiderRig::Head] - Rig.PelvisAt : Last.Body.Quaternion().GetUpVector() * 68);
}

void UObolonRiderFigure::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    FObolonRiderPose P;
    if (!Driver.IsValid()) { Reveal(false); return; }
    if (Rag.IsActive()) Tumble(Dt);
    else if (!Driver->GetFigurePose(P)) { Reveal(false); return; }
    else
    {
        Blend = FMath::Min(1.f, Blend + Dt / FMath::Max(.01f, BlendTime));
        // Моргает раз в несколько секунд.
        if ((NextBlink -= Dt) < 0) NextBlink = FMath::FRandRange(1.8f, 5.5f);
        P.Blink = FMath::Clamp(1 - FMath::Abs(NextBlink - .09f) / .09f, 0.f, 1.f);
        Pose(P);
    }
    // Камера вплотную к голове: в начале посадки, в конце высадки и у стены.
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    Reveal(!PC || !PC->PlayerCameraManager || FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetHead()) > FMath::Square(60.));
}

bool UObolonRiderFigure::StartFall(const FVector& Velocity, const FVector& Spin, const FVector& Safe, const AActor* Rider)
{
    if (!Body) return false;
    Whose = Rider;
    Before = Rig;
    BeforeAt = Body->GetComponentLocation();
    Blend = 0;
    BlendTime = .12f;
    Ache = 0;
    FCollisionQueryParams Q(TEXT("ObolonRiderFall"), false, Rider);
    Q.AddIgnoredActor(GetOwner());
    Rag.Start(Rig, BeforeAt, Velocity, Spin, Safe, [&](const FVector& A, const FVector& B, float Size, FVector& Hit, FVector& Normal) { return ObolonFall::Sweep(GetWorld(), Q, A, B, Size, Hit, Normal); });
    return true;
}

void UObolonRiderFigure::Tumble(float Dt)
{
    FCollisionQueryParams Q(TEXT("ObolonRiderFall"), false, Whose.Get());
    Q.AddIgnoredActor(GetOwner());
    if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(GetOwner())) Horse->GetFallBalls(Rag.Others);
    Rag.Step(FMath::Min(Dt, .1f), [&](const FVector& A, const FVector& B, float Size, FVector& Hit, FVector& Normal) { return ObolonFall::Sweep(GetWorld(), Q, A, B, Size, Hit, Normal); });
    const FVector Origin = Rag.GetPelvis() - Rig.Rest[FObolonRiderRig::Pelvis];
    Rag.Apply(Rig, Origin);
    Blend = FMath::Min(1.f, Blend + Dt / BlendTime);
    if (Blend < 1)
    {
        // Первые мгновения — от позы седока, но место уже своё.
        FObolonRiderRig From = Before;
        const FVector Shift = Rig.PelvisAt - From.PelvisAt;
        Rig.BlendFrom(From, Shift, FMath::SmoothStep(0.f, 1.f, Blend));
    }
    Last.Hips = Origin + Rig.PelvisAt;
    Body->SetWorldLocationAndRotation(Origin, FQuat::Identity);
    Skin(Origin);
    // Удар тела о стену или землю.
    Ache -= Dt;
    if (const float Hit = Rag.TakeHit(); Hit > 260 && Ache <= 0)
    {
        Ache = .16f;
        if (AObolonFx* Fx = AObolonFx::Get(this)) Fx->Play(ObolonState::Sound(TEXT("StepCarpet1")), Last.Hips, FMath::Clamp(Hit / 700, .4f, 1.4f));
    }
}

void UObolonRiderFigure::EndFall(float Seconds)
{
    if (!Rag.IsActive() || !Body) return;
    Rag.Stop();
    Before = Rig;
    BeforeAt = Body->GetComponentLocation();
    Blend = 0;
    BlendTime = Seconds;
}

void UObolonRiderFigure::Bone(int32 Index, const FVector& A, const FVector& B, float Width)
{
    if (!Parts.IsValidIndex(Index) || !Parts[Index]) return;
    const FVector Line = B - A;
    Parts[Index]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Line.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)).ToQuat(), (A + B) / 2, FVector(Width, Width, FMath::Max(1., Line.Size())) / 100));
}

// Плечо или бедро в A, кисть или стопа в B, сгиб в сторону Bend.
void UObolonRiderFigure::Limb(int32 First, const FVector& A, const FVector& B, float Upper, float Lower, const FVector& Bend)
{
    const FVector Dir = (B - A).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
    const double D = FMath::Clamp((B - A).Size(), 1., double(Upper + Lower) - .5);
    const double Along = FMath::Clamp((D * D + Upper * Upper - Lower * Lower) / (2 * D), -double(Upper), double(Upper));
    const FVector Side = (Bend - Dir * FVector::DotProduct(Bend, Dir)).GetSafeNormal();
    const FVector Middle = A + Dir * Along + Side * FMath::Sqrt(FMath::Max(0., double(Upper) * Upper - Along * Along));
    Bone(First, A, Middle, 11);
    Bone(First + 1, Middle, A + Dir * D, 9);
}

void UObolonRiderFigure::Skin(const FVector& Origin)
{
    // Повороты заданы в пространстве компонента; кости, о которых Rig не знает, идут за родителем.
    TArray<FQuat, TInlineAllocator<80>> Turn, Whole;
    Turn.SetNum(Parents.Num());
    Whole.SetNum(Parents.Num());
    for (int32 I = 0; I < Parents.Num() && I < Body->BoneSpaceTransforms.Num(); ++I)
    {
        const int32 Up = Parents[I], K = Driven[I];
        Turn[I] = K != INDEX_NONE ? Rig.Turn[K] : Up != INDEX_NONE ? Turn[Up] : FQuat::Identity;
        Whole[I] = Turn[I] * RestWhole[I].GetRotation();
        FTransform Local = RestLocal[I];
        Local.SetRotation((Up != INDEX_NONE ? Whole[Up].Inverse() * Whole[I] : Whole[I]).GetNormalized());
        if (K == FObolonRiderRig::Pelvis) Local.SetLocation(Up != INDEX_NONE ? RestWhole[Up].InverseTransformPosition(Rig.PelvisAt) : Rig.PelvisAt);
        Body->BoneSpaceTransforms[I] = Local;
    }
    Body->RefreshBoneTransforms();
}

void UObolonRiderFigure::Pose(const FObolonRiderPose& P)
{
    Last = P;
    if (Body)
    {
        const FVector Origin = P.Hips - Rig.Rest[FObolonRiderRig::Pelvis];
        Body->SetWorldLocationAndRotation(Origin, FQuat::Identity);
        Rig.Solve(P, Origin);
        if (Blend < 1) Rig.BlendFrom(Before, BeforeAt - Origin, FMath::SmoothStep(0.f, 1.f, Blend));
        Skin(Origin);
        // Меряем по костям движка, а не по расчёту.
        Miss = 0;
        for (int32 S = 0; S < 2; ++S)
        {
            const int32 Hand = FObolonRiderRig::Hand + S * FObolonRiderRig::Side, Foot = FObolonRiderRig::Foot + S * FObolonRiderRig::Side;
            const FVector Palm = Body->GetSocketLocation(FObolonRiderRig::NameOf(Hand)) + Rig.Hold[S];
            const FVector Sole = Body->GetSocketLocation(FObolonRiderRig::NameOf(Foot)) + P.FootTurn(S).Quaternion().RotateVector(FVector(9, 0, -Rig.Rest[Foot].Z));
            Miss = FMath::Max3(Miss, float(FVector::Dist(Palm, P.Hand(S))), float(FVector::Dist(Sole, P.Foot(S))));
        }
        return;
    }
    if (Parts.Num() < 10) return;
    const FQuat Q = P.Body.Quaternion();
    const FVector F = Q.GetForwardVector(), R = Q.GetRightVector(), U = Q.GetUpVector();
    const FVector Neck = P.Hips + U * 52;
    if (Parts[0]) Parts[0]->SetWorldTransform(FTransform(Q, P.Hips + U * 26, FVector(.22, .38, .54)));
    if (Parts[1]) Parts[1]->SetWorldTransform(FTransform(Q, Neck + U * 16 + F * 2, FVector(.21, .19, .25)));
    Limb(2, Neck - U * 5 - R * 21, P.HandLeft, 30, 28, -U - R * .6);
    Limb(4, Neck - U * 5 + R * 21, P.HandRight, 30, 28, -U + R * .6);
    Limb(6, P.Hips - R * 10, P.FootLeft, 46, 46, F - R * .3);
    Limb(8, P.Hips + R * 10, P.FootRight, 46, 46, F + R * .3);
}

// ---------------------------------------------------------------- Камера

UObolonMountArm::UObolonMountArm()
{
    TargetArmLength = 420;
    bDoCollisionTest = true;
    ProbeSize = 14;
    bEnableCameraLag = true;
    CameraLagSpeed = 14;
    CameraLagMaxDistance = 90;
    bUseCameraLagSubstepping = true;
}

void UObolonMountArm::BeginPlay()
{
    Super::BeginPlay();
    Shoulder = SocketOffset.Z;
    SetComponentTickEnabled(false);
}

void UObolonMountArm::Follow(AObolonCharacter* Rider)
{
    Whom = Rider;
    Bob = 0;
    SetComponentTickEnabled(Rider != nullptr);
}

void UObolonMountArm::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    if (const AObolonCharacter* Rider = Whom.Get()) SetWorldRotation(Rider->GetControlRotation());
    SocketOffset.Z = Shoulder + Bob * BobIntensity;
    Super::TickComponent(Dt, Type, Fn);
}

// ---------------------------------------------------------------- Седок

FObolonMountSetup UObolonMountSeat::GetSetup() const
{
    FObolonMountSetup S = Saddle;
    S.Seat = Carrier ? Carrier.Get() : const_cast<UObolonMountSeat*>(this);
    S.Socket = Carrier ? CarrierSocket : NAME_None;
    S.HalfSize = FVector2D(HalfSize);
    return S;
}

EObolonMountFail UObolonMountSeat::CheckMount(const AObolonCharacter* Who) const
{
    if (!bUsable) return EObolonMountFail::Unavailable;
    if (Rider && Rider != Who) return EObolonMountFail::Occupied;
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    if (M && M->IsMountDown()) return EObolonMountFail::Unavailable;
    return M && (M->IsMountAirborne() || FMath::Abs(M->GetMountSpeed()) > 100) ? EObolonMountFail::Moving : EObolonMountFail::None;
}

EObolonMountFail UObolonMountSeat::CheckDismount() const
{
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    return M && (M->IsMountAirborne() || FMath::Abs(M->GetMountSpeed()) > DismountSpeed) ? EObolonMountFail::Moving : EObolonMountFail::None;
}

bool UObolonMountSeat::Reserve(AObolonCharacter* Who)
{
    if (!Who || (Rider && Rider != Who)) return false;
    Rider = Who;
    if (IObolonMountable* M = Cast<IObolonMountable>(GetOwner())) M->OnRiderChanged(Who);
    return true;
}

void UObolonMountSeat::Release(AObolonCharacter* Who)
{
    if (!Rider || Rider != Who) return;
    Rider = nullptr;
    ShowFigure(nullptr);
    AActor* Owner = GetOwner();
    if (!Owner || Owner->IsActorBeingDestroyed()) return;
    if (IObolonMountable* M = Cast<IObolonMountable>(Owner)) M->OnRiderChanged(nullptr);
    Track(true);
}

EObolonPrompt UObolonMountSeat::GetPrompt(FText& Name) const
{
    Name = MountName;
    return Rider ? EObolonPrompt::Occupied : bUsable ? EObolonPrompt::Mount : EObolonPrompt::Blocked;
}

void UObolonMountSeat::ShowFigure(const UObolonMountComponent* From)
{
    if (From && !Figure)
    {
        Figure = NewObject<UObolonRiderFigure>(GetOwner());
        Figure->SetupAttachment(GetOwner()->GetRootComponent());
        Figure->RegisterComponent();
        // Модель импортирует редактор при первом запуске (Tools/Mounts/UE_Rider.py): до этого её может не быть.
        Figure->Build(FPackageName::DoesPackageExist(RiderMesh.GetLongPackageName()) ? RiderMesh.LoadSynchronous() : nullptr);
        Figure->Show(nullptr);
    }
    if (Figure) Figure->Show(From);
}

// ---------------------------------------------------------------- Земля

FVector UObolonMountSeat::GetGround() const { return GetOwner()->GetActorLocation() - FVector(0, 0, FootOffset); }
FTransform UObolonMountSeat::GetGroundTransform() const { return FTransform(FRotator(0, GetOwner()->GetActorRotation().Yaw, 0), GetGround()); }

FCollisionQueryParams UObolonMountSeat::Query(const TCHAR* Name) const
{
    FCollisionQueryParams Q(FName(Name), false, GetOwner());
    if (Rider) Q.AddIgnoredActor(Rider);
    return Q;
}

bool UObolonMountSeat::FindFloor(const FVector& At, float Up, float Down, double& Z) const
{
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, Up), At - FVector(0, 0, Down), ECC_Pawn, Query(TEXT("ObolonMountFloor")))) return false;
    if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < .64) return false;
    Z = Hit.ImpactPoint.Z;
    return true;
}

EObolonMountBar UObolonMountSeat::CheckPlace(const FVector2D& P, double Z) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City) return EObolonMountBar::None; // карта района: только коллизия
    const FVector2D Metres = P / 100;
    if (City->ReadGrid(Metres) & 0x2000) return EObolonMountBar::Wall;
    if (!City->Allows(Metres)) return EObolonMountBar::Edge;
    // Открытые помещения (рынок, проходы) в сетке не отмечены.
    if (const auto* Rooms = UObolonInteriorSubsystem::Get(this); Rooms && !Rooms->InteriorAt(FVector(P, Z + 90)).IsNone()) return EObolonMountBar::Wall;
    return City->NearestUnbuilt(Metres) < 1 ? EObolonMountBar::Edge : EObolonMountBar::None;
}

void UObolonMountSeat::MoveTo(FVector2D P, float Yaw)
{
    AActor* Owner = GetOwner();
    if (IObolonMountable* M = Cast<IObolonMountable>(Owner)) M->HaltMount();
    const AObolonCity* City = AObolonCity::Get(this);
    const double Z = City ? City->GroundZ(P) : GetGround().Z;
    Owner->SetActorLocationAndRotation(FVector(P * 100, Z + FootOffset), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    Owner->SetActorTickEnabled(true);
    bMoved = true;
    bSettled = false;
    TriedAt = GiveUpAt = 0;
    Track(true);
}

bool UObolonMountSeat::Settle()
{
    if (bSettled) return true;
    AActor* Owner = GetOwner();
    const FVector Base = GetGround();
    const AObolonCity* City = AObolonCity::Get(this);
    if (City && City->NearestUnbuilt(FVector2D(Base) / 100) < 2) return false;
    // Коллизия земли готовится в фоне и появляется позже самой ячейки: не нашли пол — пробуем ещё, а не падаем под карту.
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < TriedAt + .2) return false;
    TriedAt = Now;
    if (GiveUpAt <= 0) GiveUpAt = Now + 30;
    FCollisionQueryParams Q = Query(TEXT("ObolonMountSettle"));
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (const APawn* Player = PC->GetPawn()) Q.AddIgnoredActor(Player); // его город ставит отдельно
    const FQuat Turn = Owner->GetActorQuat();
    const FVector Half(HalfSize.X, HalfSize.Y, FMath::Max(5., HalfSize.Z - 11)); // ниже 22 см — бордюр и неровности
    // Сначала само место, потом круги вокруг: там мог появиться предмет или стена.
    for (int32 Lap = 0; Lap < 9; ++Lap) for (int32 K = 0; K < (Lap ? 12 : 1); ++K)
    {
        const FVector At = Base + FRotator(0, K * 30, 0).Vector() * Lap * 70;
        double Z;
        if (CheckPlace(FVector2D(At), At.Z) != EObolonMountBar::None || !FindFloor(At, 150, 350, Z)) continue;
        if (GetWorld()->OverlapBlockingTestByChannel(FVector(At.X, At.Y, Z + 22 + Half.Z), Turn, ECC_Pawn, FCollisionShape::MakeBox(Half), Q)) continue;
        Owner->SetActorLocation(FVector(At.X, At.Y, Z + FootOffset), false, nullptr, ETeleportType::TeleportPhysics);
        bSettled = true;
        GiveUpAt = 0;
        Track(true);
        return true;
    }
    if (Now > GiveUpAt)
    {
        UE_LOG(LogObolonMount, Warning, TEXT("%s: no free place around %s"), *Owner->GetName(), *Base.ToString());
        GiveUpAt = Now + 30; // остаётся на месте и ждёт дальше: лучше так, чем внутри стены
    }
    return false;
}

// ---------------------------------------------------------------- Реестр мира и сохранение

void UObolonMountSeat::Track(bool bAlways)
{
    if (Rider) bMoved = true;
    const FIntPoint Now = UObolonWorldRegistrySubsystem::CellAt(GetOwner()->GetActorLocation());
    if (Now == Cell && !bAlways) return;
    Cell = Now;
    if (auto* Registry = ObjectId.IsNone() ? nullptr : UObolonWorldRegistrySubsystem::Get(this)) Registry->NotifyObjectMoved(ObjectId);
}

void UObolonMountSeat::Save(FObolonCellObjectState& State, FObolonMountSaveState Own) const
{
    State.bMoved = bMoved;
    if (!bMoved) return; // нетронутый транспорт известен из списка мест
    State.Transform = FTransform(FRotator(0, GetOwner()->GetActorRotation().Yaw, 0), GetOwner()->GetActorLocation());
    Own.Class = FSoftClassPath(GetOwner()->GetClass());
    Own.bOccupied = Rider != nullptr;
    Own.Rider = Rider ? FName(TEXT("Player")) : NAME_None;
    ObolonState::Pack(Own, State);
}

// Место уже поставил реестр. Седок возвращается отдельно (AObolonPlayer), здесь транспорт свободен.
void UObolonMountSeat::Load(const FObolonCellObjectState& State, FObolonMountSaveState& Own)
{
    bMoved = State.bMoved;
    bSettled = false;
    TriedAt = GiveUpAt = 0;
    ObolonState::Unpack(State, Own);
    GetOwner()->SetActorTickEnabled(true);
}
