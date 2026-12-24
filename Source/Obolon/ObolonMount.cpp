#include "ObolonMount.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInterior.h"
#include "ObolonMountComponent.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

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

// ---------------------------------------------------------------- Фигура всадника

void UObolonRiderFigure::Build()
{
    if (Parts.Num()) return;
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

void UObolonRiderFigure::Show(bool bOn)
{
    for (UStaticMeshComponent* C : Parts) if (C) C->SetVisibility(bOn);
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

void UObolonRiderFigure::Pose(const FObolonRiderPose& P)
{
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

// ---------------------------------------------------------------- Транспорт для кнопки «взаимодействие»

bool IObolonMountable::CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const
{
    const EObolonMountFail No = Who ? Who->Mount->CanMount(Cast<AActor>(_getUObject())) : EObolonMountFail::Unavailable;
    Why = UObolonMountComponent::Reason(No);
    return No == EObolonMountFail::None;
}

bool IObolonMountable::EnterVehicle(AObolonCharacter* Who) { return Who && Who->Mount->TryMount(Cast<AActor>(_getUObject())); }

bool IObolonMountable::CanExitVehicle(FText& Why) const
{
    FTransform At;
    const EObolonMountFail Now = GetSeat()->CheckDismount(), No = Now != EObolonMountFail::None ? Now : GetExitTransform(At) ? EObolonMountFail::None : EObolonMountFail::NoRoom;
    Why = UObolonMountComponent::Reason(No);
    return No == EObolonMountFail::None;
}

bool IObolonMountable::ExitVehicle()
{
    AObolonCharacter* Rider = GetSeat()->GetRider();
    return Rider && Rider->Mount->TryDismount();
}

bool IObolonMountable::GetExitTransform(FTransform& Out) const
{
    const AObolonCharacter* Rider = GetSeat()->GetRider();
    FVector Centre;
    if (!Rider || !Rider->Mount->FindDismountSpot(Centre)) return false;
    Out = FTransform(FRotator(0, GetSeat()->GetOwner()->GetActorRotation().Yaw, 0), Centre - FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
    return true;
}

// ---------------------------------------------------------------- Седок

UObolonMountSeat::UObolonMountSeat()
{
    EnterText = FText::FromString(TEXT("Сесть"));
    ExitText = FText::FromString(TEXT("Сойти"));
}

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
    ShowFigure(false);
    AActor* Owner = GetOwner();
    if (!Owner || Owner->IsActorBeingDestroyed()) return;
    if (IObolonMountable* M = Cast<IObolonMountable>(Owner)) M->OnRiderChanged(nullptr);
    Track(true);
}

void UObolonMountSeat::Describe(const AActor* User, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    D.DisplayName = MountName;
    D.ObjectID = ObjectId;
    D.MaxDistance = S.VehicleDistance;
    D.Priority = S.PriorityVehicle;
    ObolonUse::Fill(D, TEXT("Mount.Enter"), EObolonInteractionType::Mount, EnterText);
    // Busy — игрок в прыжке или его ещё ставит город: это доли секунды, подсказка из-за них не мигает.
    const EObolonMountFail Why = Who ? Who->Mount->CanMount(GetOwner()) : EObolonMountFail::Unavailable;
    if (Why != EObolonMountFail::None && Why != EObolonMountFail::Busy) ObolonUse::Deny(D, UObolonMountComponent::Reason(Why));
}

void UObolonMountSeat::DescribeExit(FObolonInteractionData& D) const
{
    if (CheckDismount() != EObolonMountFail::None) return;
    D.DisplayName = MountName;
    D.ObjectID = ObjectId;
    ObolonUse::Fill(D, TEXT("Mount.Exit"), EObolonInteractionType::Dismount, ExitText);
}

void UObolonMountSeat::ShowFigure(bool bOn)
{
    if (bOn && !Figure)
    {
        Figure = NewObject<UObolonRiderFigure>(GetOwner());
        Figure->SetupAttachment(GetOwner()->GetRootComponent());
        Figure->RegisterComponent();
        Figure->Build();
    }
    if (Figure) Figure->Show(bOn);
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

/** Что мешает стоять здесь. Z — земля. Пусто — место свободно. */
FString UObolonMountSeat::TakenBy(const FVector& At, double Z) const
{
    FCollisionQueryParams Q = Query(TEXT("ObolonMountSettle"));
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (const APawn* Player = PC->GetPawn()) Q.AddIgnoredActor(Player); // его город ставит отдельно
    const FVector Half(HalfSize.X, HalfSize.Y, FMath::Max(5., HalfSize.Z - 11)); // ниже 22 см — бордюр и неровности
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByChannel(Hits, FVector(At.X, At.Y, Z + 22 + Half.Z), GetOwner()->GetActorQuat(), ECC_Pawn, FCollisionShape::MakeBox(Half), Q);
    for (const FOverlapResult& O : Hits)
        if (const auto* C = Cast<UStaticMeshComponent>(O.GetComponent()); O.bBlockingHit) return FString::Printf(TEXT("%s/%s"), *GetNameSafe(O.GetActor()), C ? *GetNameSafe(C->GetStaticMesh()) : *GetNameSafe(O.GetComponent()));
    return FString();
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
    // Земля строится частями, и соседняя часть бывает готова раньше: первые секунды ждём пол на своём месте, а не уходим к соседнему.
    double Z = 0;
    if (Now < GiveUpAt - 22 && !FindFloor(Base, 150, 350, Z)) return false;
    // Сначала само место, потом круги вокруг: там мог появиться предмет или стена.
    FString Why;
    for (int32 Lap = 0; Lap < 9; ++Lap) for (int32 K = 0; K < (Lap ? 12 : 1); ++K)
    {
        const FVector At = Base + FRotator(0, K * 30, 0).Vector() * Lap * 70;
        const FString No = CheckPlace(FVector2D(At), At.Z) != EObolonMountBar::None ? TEXT("wall or edge") : !FindFloor(At, 150, 350, Z) ? TEXT("no floor") : TakenBy(At, Z);
        if (!No.IsEmpty()) { if (!Lap) Why = No; continue; }
        if (Lap) UE_LOG(LogObolonMount, Log, TEXT("%s: place %s is taken (%s), stands %.1f m away"), *ObjectId.ToString(), *(Base / 100).ToString(), *Why, Lap * .7);
        Owner->SetActorLocation(FVector(At.X, At.Y, Z + FootOffset), false, nullptr, ETeleportType::TeleportPhysics);
        bSettled = true;
        GiveUpAt = 0;
        Track(true);
        // Обломки, скамейки и кусты ячейка ставит позже земли: когда встанут, место проверяется ещё раз.
        if (!Rider) GetWorld()->GetTimerManager().SetTimer(Recheck, this, &UObolonMountSeat::CheckClear, .5f, true);
        return true;
    }
    if (Now > GiveUpAt)
    {
        UE_LOG(LogObolonMount, Warning, TEXT("%s: no free place around %s"), *Owner->GetName(), *Base.ToString());
        GiveUpAt = Now + 30; // остаётся на месте и ждёт дальше: лучше так, чем внутри стены
    }
    return false;
}

void UObolonMountSeat::CheckClear()
{
    const FVector Ground = GetGround();
    const AObolonCity* City = AObolonCity::Get(this);
    const bool bWait = bSettled && !Rider && City && City->NearestPlain(FVector2D(Ground) / 100) < 2;
    if (bWait) return;
    GetWorld()->GetTimerManager().ClearTimer(Recheck);
    if (!bSettled || Rider || TakenBy(Ground, Ground.Z).IsEmpty()) return;
    if (IObolonMountable* M = Cast<IObolonMountable>(GetOwner())) M->HaltMount();
    GetOwner()->SetActorTickEnabled(true);
    bSettled = false;
    TriedAt = GiveUpAt = 0;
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
