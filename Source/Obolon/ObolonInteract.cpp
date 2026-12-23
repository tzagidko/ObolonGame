#include "ObolonInteract.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonInterior.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace
{
    UStaticMesh* MeshOf(const FString& Path)
    {
        return Path.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Path, *FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }
    FVector VectorOf(const FString& Text)
    {
        TArray<FString> P;
        Text.ParseIntoArray(P, TEXT(" "));
        return P.Num() == 3 ? FVector(FCString::Atod(*P[0]), FCString::Atod(*P[1]), FCString::Atod(*P[2])) : FVector::ZeroVector;
    }
    void Solid(UStaticMeshComponent* C)
    {
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        C->SetCanEverAffectNavigation(false);
    }
    void Say(const AActor* Who, const TCHAR* Text) { if (AObolonPlayer* P = AObolonPlayer::Get(Who)) P->Say(FText::FromString(Text)); }
    UObolonInventory* BagOf(const AActor* Who) { AObolonPlayer* P = AObolonPlayer::Get(Who); return P ? P->Inventory.Get() : nullptr; }
}

USoundBase* ObolonState::Sound(const FString& Name)
{
    return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Audio/S_%s.S_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void ObolonState::Play(const AActor* At, const FString& Name, float Volume)
{
    if (USoundBase* S = Name.IsEmpty() ? nullptr : Sound(Name)) if (AObolonFx* Fx = AObolonFx::Get(At)) Fx->Play(S, At->GetActorLocation() + FVector(0, 0, 100), Volume);
}

// ---------------------------------------------------------------- Дверь

AObolonDoor::AObolonDoor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AObolonDoor::Setup(const FObolonCellObject& O)
{
    DoorID = O.ObjectId;
    Kind = O.Param(TEXT("Kind"), TEXT("Swing"));
    Width = O.Number(TEXT("Width"), 90);
    Height = O.Number(TEXT("Height"), 210);
    Angle = O.Number(TEXT("Angle"), 95);
    Speed = O.Number(TEXT("Speed"), 1.6f);
    FixedSide = FMath::RoundToInt32(O.Number(TEXT("Swing"), 0));
    if (FixedSide) Side = FixedSide;
    Key = FName(*O.Param(TEXT("Key")));
    Power = FName(*O.Param(TEXT("Power")));
    Entrance = FName(*O.Param(TEXT("Entrance")));
    Title = FText::FromString(O.Param(TEXT("Name")));
    SoundName = O.Param(TEXT("Sound"), TEXT("DoorWood"));
    bOneSide = O.Number(TEXT("OneSide")) != 0;
    const FString First = O.Param(TEXT("State"));
    if (!First.IsEmpty()) State = EObolonDoorState(FMath::Max<int64>(0, StaticEnum<EObolonDoorState>()->GetValueByNameString(First)));
    if (State == EObolonDoorState::Open) Alpha = 1;
    if (State == EObolonDoorState::Broken || (State == EObolonDoorState::Blocked && O.Params.Contains(TEXT("Ajar")))) Alpha = O.Number(TEXT("Ajar"), .6f);

    UStaticMesh* Mesh = MeshOf(O.Param(TEXT("Mesh")));
    const bool bTwo = Kind == TEXT("Double") || Kind == TEXT("SlideDouble");
    for (int32 I = 0; I < (bTwo ? 2 : 1); ++I)
    {
        auto* C = NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(GetRootComponent());
        C->SetStaticMesh(Mesh);
        Solid(C);
        if (Mesh)
        {
            // Створка подгоняется к проёму: модель может быть на несколько сантиметров другой.
            const FBox B = Mesh->GetBoundingBox();
            MeshZ = Height / FMath::Max(1., B.Max.Z);
            C->SetRelativeScale3D(FVector(1, (bTwo ? Width / 2 : Width) / FMath::Max(1., -B.Min.Y), MeshZ));
        }
        C->RegisterComponent();
        AddInstanceComponent(C);
        Leaves.Add(C);
    }
    Pose();
}

void AObolonDoor::BeginPlay() { Super::BeginPlay(); Pose(); }

void AObolonDoor::Pose()
{
    // Плавное начало и конец.
    const float A = FMath::SmoothStep(0.f, 1.f, Alpha), Half = Width / 2;
    for (int32 I = 0; I < Leaves.Num(); ++I)
    {
        const float M = I ? -1.f : 1.f;
        UStaticMeshComponent* C = Leaves[I];
        if (Kind == TEXT("Slide") || Kind == TEXT("SlideDouble")) C->SetRelativeLocationAndRotation(FVector(0, M * (Half + A * (Leaves.Num() > 1 ? Half : Width) * .93f), 0), FRotator(0, I ? 180 : 0, 0));
        else if (Kind == TEXT("Shutter"))
        {
            const float S = FMath::Max(.06f, 1 - A);
            C->SetRelativeLocation(FVector(0, Half, Height * (1 - S)));
            C->SetRelativeScale3D(FVector(1, C->GetRelativeScale3D().Y, MeshZ * S));
        }
        else C->SetRelativeLocationAndRotation(FVector(0, M * Half, 0), FRotator(0, (I ? 180.f : 0.f) + M * Side * A * Angle, 0));
    }
}

bool AObolonDoor::Blocks(float At) const
{
    // Там, где створка окажется, стоит персонаж?
    FCollisionQueryParams Q(TEXT("ObolonDoor"), false, this);
    for (const UStaticMeshComponent* C : Leaves)
    {
        if (!C->GetStaticMesh()) continue;
        const FBox B = C->GetStaticMesh()->GetBoundingBox();
        FTransform T = C->GetComponentTransform();
        if (Kind == TEXT("Swing") || Kind == TEXT("Double"))
        {
            const float M = C == Leaves[0] ? 1.f : -1.f, A = FMath::SmoothStep(0.f, 1.f, At);
            T.SetRotation((GetActorTransform().GetRotation() * FRotator(0, (M < 0 ? 180.f : 0.f) + M * Side * A * Angle, 0).Quaternion()));
        }
        const FVector S = T.GetScale3D().GetAbs(), Half = B.GetExtent() * S + FVector(-.5, -2, -4);
        if (GetWorld()->OverlapAnyTestByObjectType(T.TransformPosition(B.GetCenter()), T.GetRotation(), FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Half.ComponentMax(FVector(1))), Q)) return true;
    }
    return false;
}

void AObolonDoor::SetState(EObolonDoorState To)
{
    State = To;
    bTouched = true;
    SetActorTickEnabled(To == EObolonDoorState::Opening || To == EObolonDoorState::Closing);
    if (To == EObolonDoorState::Open) Alpha = 1;
    if (To == EObolonDoorState::Closed || To == EObolonDoorState::Locked) Alpha = 0;
    Pose();
}

void AObolonDoor::Tick(float Dt)
{
    Super::Tick(Dt);
    const bool bOpening = State == EObolonDoorState::Opening;
    const float To = FMath::Clamp(Alpha + (bOpening ? 1 : -1) * FMath::Min(Dt, .05f) * Speed, 0.f, 1.f);
    if (Blocks(To))
    {
        // На пути игрок: створка ждёт, а через секунду идёт обратно.
        if (Waited <= 0) ++Pauses;
        if ((Waited += Dt) > 1) { Waited = 0; State = bOpening ? EObolonDoorState::Closing : EObolonDoorState::Opening; }
        return;
    }
    Waited = 0;
    Alpha = To;
    Pose();
    if (Alpha >= 1) SetState(EObolonDoorState::Open);
    else if (Alpha <= 0) { SetState(EObolonDoorState::Closed); ObolonState::Play(this, TEXT("DoorShut"), .6f); }
}

void AObolonDoor::OpenFor(const AActor* User)
{
    if (State == EObolonDoorState::Open || State == EObolonDoorState::Opening) return;
    const int32 Away = User ? GetActorTransform().InverseTransformPositionNoScale(User->GetActorLocation()).X < 0 ? 1 : -1 : FixedSide;
    Side = FixedSide ? FixedSide : User ? Away : Side;
    // Створка с постоянной стороной не бьёт того, кто стоит вплотную: тогда она уходит от него.
    if (FixedSide && FixedSide != Away)
        for (float At = .1f; At <= 1.01f; At += .1f)
            if (Blocks(FMath::Min(At, 1.f))) { Side = Away; break; }
    SetState(EObolonDoorState::Opening);
    ObolonState::Play(this, SoundName, .8f);
}

void AObolonDoor::Shut()
{
    if (State != EObolonDoorState::Open && State != EObolonDoorState::Opening) return;
    SetState(EObolonDoorState::Closing);
    ObolonState::Play(this, SoundName, .6f);
}

EObolonPrompt AObolonDoor::GetPrompt(const AActor* User, FText& Name) const
{
    Name = Title;
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    switch (State)
    {
    case EObolonDoorState::Blocked: return EObolonPrompt::Blocked;
    case EObolonDoorState::Broken: return EObolonPrompt::None;
    case EObolonDoorState::Opening: case EObolonDoorState::Open: return EObolonPrompt::Close;
    case EObolonDoorState::Locked:
        if (bOneSide && User && GetActorTransform().InverseTransformPositionNoScale(User->GetActorLocation()).X < 0) return EObolonPrompt::Open; // засов с внутренней стороны
        if (const UObolonInventory* Bag = BagOf(this); !Key.IsNone() && Bag && Bag->Has(Key)) return EObolonPrompt::Open;
        return Key.IsNone() ? EObolonPrompt::Locked : EObolonPrompt::NeedKey;
    default: break;
    }
    if (!Power.IsNone() && Rooms && !Rooms->HasPower(Power)) return EObolonPrompt::NoPower;
    if (const AObolonInteriorEntrance* E = Rooms ? Rooms->FindEntrance(Entrance) : nullptr)
    {
        if (E->IsBusy()) return EObolonPrompt::Loading;
        if (E->bBlocked) return EObolonPrompt::Blocked;
        return Rooms->GetOccupied().IsNone() ? EObolonPrompt::Enter : EObolonPrompt::Exit;
    }
    return EObolonPrompt::Open;
}

void AObolonDoor::OnUsed_Implementation(AActor* User)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    switch (State)
    {
    case EObolonDoorState::Blocked: Say(this, TEXT("Заблокировано: дверь не открыть")); ObolonState::Play(this, TEXT("Locked"), .7f); return;
    case EObolonDoorState::Broken: return;
    case EObolonDoorState::Open: case EObolonDoorState::Opening: Shut(); return;
    case EObolonDoorState::Closing: if (Who) SetState(EObolonDoorState::Opening); return;
    case EObolonDoorState::Locked:
    {
        const bool bInside = bOneSide && User && GetActorTransform().InverseTransformPositionNoScale(User->GetActorLocation()).X < 0;
        const UObolonInventory* Bag = BagOf(this);
        if (!bInside && (Key.IsNone() || !Bag || !Bag->Has(Key)))
        {
            Say(this, Key.IsNone() ? bOneSide ? TEXT("Заперто с другой стороны") : TEXT("Заперто") : *(FString(TEXT("Требуется ключ: ")) + ObolonText::Item(Key).ToString()));
            ObolonState::Play(this, TEXT("Locked"), .7f);
            return;
        }
        bUnlocked = true;
        State = EObolonDoorState::Closed;
        ObolonState::Play(this, TEXT("Unlock"), .8f);
        break;
    }
    default: break;
    }
    if (!Power.IsNone() && Rooms && !Rooms->HasPower(Power)) { Say(this, TEXT("Нет питания")); return; }
    if (AObolonInteriorEntrance* E = Rooms ? Rooms->FindEntrance(Entrance) : nullptr) { E->TryUse(Who, this); return; }
    OpenFor(User);
}

void AObolonDoor::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonDoorSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bUnlocked = S.bUnlocked;
    Side = S.Side;
    if (S.State == EObolonDoorState::Broken || S.State == EObolonDoorState::Blocked) { State = S.State; return; }
    SetState(S.State);
}

void AObolonDoor::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched && !bUnlocked) return; // к этой двери никто не подходил
    FObolonDoorSaveState S;
    S.DoorID = DoorID;
    S.Side = Side;
    S.bUnlocked = bUnlocked;
    S.State = State == EObolonDoorState::Opening ? EObolonDoorState::Open : State == EObolonDoorState::Closing ? EObolonDoorState::Closed : State;
    ObolonState::Pack(S, Saved);
}

// ---------------------------------------------------------------- Вход

AObolonInteriorEntrance::AObolonInteriorEntrance()
{
    PrimaryActorTick.bCanEverTick = false;
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
    Trigger->SetupAttachment(Root);
    Trigger->SetBoxExtent(FVector(60, 60, 110));
    Trigger->SetRelativeLocation(FVector(0, 0, 110));
    Trigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
    Arrow->SetupAttachment(Root);
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Root);
    Solid(Mesh);
}

void AObolonInteriorEntrance::Setup(const FObolonCellObject& O)
{
    EntranceID = O.ObjectId;
    BuildingID = FName(*O.Param(TEXT("Building")));
    InteriorID = FName(*O.Param(TEXT("Interior")));
    ExitID = FName(*O.Param(TEXT("Exit")));
    Key = FName(*O.Param(TEXT("Key")));
    InteractionDistance = O.Number(TEXT("Distance"), 220);
    bLocked = O.Number(TEXT("Locked")) != 0;
    bBlocked = O.Number(TEXT("Blocked")) != 0;
    bTransfer = O.Param(TEXT("Mode")) == TEXT("Transfer");
    InteractionText = FText::FromString(O.Param(TEXT("Name")));
    InteriorTransform = FTransform(FRotator(0, O.Number(TEXT("InYaw")), 0), VectorOf(O.Param(TEXT("In"))));
    ExteriorTransform = FTransform(FRotator(0, O.Number(TEXT("OutYaw")), 0), VectorOf(O.Param(TEXT("Out"))));
    const FString V = O.Param(TEXT("Verb"));
    if (!V.IsEmpty()) Verb = EObolonPrompt(FMath::Max<int64>(0, StaticEnum<EObolonPrompt>()->GetValueByNameString(V)));
    Mesh->SetStaticMesh(MeshOf(O.Param(TEXT("Mesh"))));
    if (!Mesh->GetStaticMesh()) Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (bTransfer)
    {
        // Лестницу и люк видно лучу «действие», пройти они не мешают.
        Trigger->SetBoxExtent(FVector(O.Number(TEXT("SizeX"), 45), O.Number(TEXT("SizeY"), 45), O.Number(TEXT("SizeZ"), 110)));
        Trigger->SetRelativeLocation(FVector(0, 0, O.Number(TEXT("SizeZ"), 110)));
        Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
        Trigger->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    }
}

void AObolonInteriorEntrance::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Rooms = UObolonInteriorSubsystem::Get(this)) Rooms->AddEntrance(this);
}

void AObolonInteriorEntrance::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bBusy && Reason == EEndPlayReason::Destroyed) Finish(FText()); // ячейка ушла посреди загрузки: игрока не держать
    if (auto* Rooms = UObolonInteriorSubsystem::Get(this)) Rooms->RemoveEntrance(this);
    Super::EndPlay(Reason);
}

EObolonPrompt AObolonInteriorEntrance::GetPrompt(const AActor*, FText& Name) const
{
    Name = InteractionText;
    const UObolonInventory* Bag = BagOf(this);
    return bBusy ? EObolonPrompt::Loading : bBlocked ? EObolonPrompt::Blocked : bLocked && !(Bag && Bag->Has(Key)) ? (Key.IsNone() ? EObolonPrompt::Locked : EObolonPrompt::NeedKey) : Verb;
}

void AObolonInteriorEntrance::OnUsed_Implementation(AActor* Who) { TryUse(Cast<AObolonCharacter>(Who), nullptr); }

bool AObolonInteriorEntrance::TryUse(AObolonCharacter* Who, AObolonDoor* Door)
{
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (!Who || !Rooms || bBusy || !bEnabled || Who->Stats->IsDead()) return false; // повторное E во время загрузки ничего не делает
    if (bBlocked) { Say(this, TEXT("Заблокировано")); return false; }
    if (bLocked)
    {
        const UObolonInventory* Bag = BagOf(this);
        if (Key.IsNone() || !Bag || !Bag->Has(Key)) { Say(this, Key.IsNone() ? TEXT("Заперто") : TEXT("Требуется ключ")); return false; }
        bLocked = false;
    }
    if (!InteriorID.IsNone() && !Rooms->Request(InteriorID)) { Say(this, TEXT("Войти нельзя")); return false; }
    bBusy = true;
    User = Who;
    Waiting = Door;
    bFaded = false;
    Until = GetWorld()->GetTimeSeconds() + Rooms->LoadTimeout;
    // В какую сторону: ближе к какой из точек стоит игрок.
    const FVector L = Who->GetActorLocation();
    bGoingOut = FVector::DistSquared(L, InteriorTransform.GetLocation()) < FVector::DistSquared(L, ExteriorTransform.GetLocation());
    if (!bGoingOut) Rooms->SetLastExit(ExteriorTransform);
    Check();
    if (bBusy) GetWorldTimerManager().SetTimer(Timer, this, &AObolonInteriorEntrance::Check, .05f, true);
    return true;
}

void AObolonInteriorEntrance::Check()
{
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (!bBusy || !Rooms) return;
    if (!IsValid(User) || User->Stats->IsDead()) { Finish(FText()); return; }
    if (!bTransfer && FVector::Dist2D(User->GetActorLocation(), GetActorLocation()) > 900) { Finish(FText()); return; } // ушёл, не дождавшись
    const bool bReady = InteriorID.IsNone() || Rooms->IsReady(InteriorID);
    const EObolonInteriorState S = InteriorID.IsNone() ? EObolonInteriorState::Ready : Rooms->GetState(InteriorID);
    if (S == EObolonInteriorState::Failed || GetWorld()->GetTimeSeconds() > Until) { Finish(FText::FromString(TEXT("Не получилось войти. Попробуйте ещё раз"))); return; }
    if (!bReady) return;
    if (!bTransfer)
    {
        if (AObolonDoor* D = Waiting.Get()) D->OpenFor(User);
        Finish(FText());
        return;
    }
    APlayerController* PC = Cast<APlayerController>(User->GetController());
    if (!bFaded)
    {
        // Экран гаснет, управление стоит, потом перенос.
        bFaded = true;
        if (PC)
        {
            PC->SetIgnoreMoveInput(true);
            if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0, 1, .18f, FLinearColor::Black, false, true);
        }
        GetWorldTimerManager().SetTimer(Timer, this, &AObolonInteriorEntrance::Check, .2f, true);
        return;
    }
    const FTransform& To = bGoingOut ? ExteriorTransform : InteriorTransform;
    FVector At;
    if (!Rooms->IsPlaceReady(To.GetLocation())) return;
    if (!Rooms->FindStand(To.GetLocation(), User, At)) { Finish(FText::FromString(TEXT("Проход завален"))); return; }
    User->GetCharacterMovement()->StopMovementImmediately();
    User->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
    if (PC) PC->SetControlRotation(To.Rotator());
    ObolonState::Play(User, TEXT("Ladder"), .7f);
    Finish(FText());
}

void AObolonInteriorEntrance::Finish(const FText& Message)
{
    GetWorldTimerManager().ClearTimer(Timer);
    if (bFaded && IsValid(User))
        if (APlayerController* PC = Cast<APlayerController>(User->GetController()))
        {
            PC->SetIgnoreMoveInput(false);
            if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1, 0, .25f, FLinearColor::Black, false, false);
        }
    if (!Message.IsEmpty()) if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Say(Message);
    bBusy = bFaded = false;
    User = nullptr;
    Waiting = nullptr;
}

// ---------------------------------------------------------------- Контейнер

AObolonLootContainer::AObolonLootContainer()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Solid(Body);
    Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
    Lid->SetupAttachment(Body);
    Lid->SetMobility(EComponentMobility::Movable);
    Lid->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // дверца не толкает игрока, но луч её видит
    Lid->SetCollisionResponseToAllChannels(ECR_Ignore);
    Lid->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AObolonLootContainer::Setup(const FObolonCellObject& O)
{
    ContainerID = O.ObjectId;
    Body->SetStaticMesh(MeshOf(O.Param(TEXT("Mesh"))));
    Lid->SetStaticMesh(MeshOf(O.Param(TEXT("Lid"))));
    LidAt = VectorOf(O.Param(TEXT("LidAt")));
    LidMove = VectorOf(O.Param(TEXT("LidMove")));
    const FVector T = VectorOf(O.Param(TEXT("LidTurn")));
    LidTurn = FRotator(T.X, T.Y, T.Z);
    Table = FName(*O.Param(TEXT("Table")));
    Key = FName(*O.Param(TEXT("Key")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Ящик")));
    SoundName = O.Param(TEXT("Sound"), TEXT("Container"));
    bCache = O.Number(TEXT("Cache")) != 0;
    TArray<FString> List;
    O.Param(TEXT("Items")).ParseIntoArray(List, TEXT(" "));
    for (const FString& S : List)
    {
        FString Id, N;
        if (S.Split(TEXT(":"), &Id, &N)) Fixed.Add(FName(*Id), FCString::Atoi(*N)); else Fixed.Add(FName(*S), 1);
    }
    const FString First = O.Param(TEXT("State"));
    if (!First.IsEmpty()) State = EObolonContainerState(FMath::Max<int64>(0, StaticEnum<EObolonContainerState>()->GetValueByNameString(First)));
    if (State == EObolonContainerState::Empty || State == EObolonContainerState::Open) Alpha = 1;
    Pose();
}

void AObolonLootContainer::Pose()
{
    const float A = FMath::SmoothStep(0.f, 1.f, Alpha);
    Lid->SetRelativeLocationAndRotation(LidAt + LidMove * A, LidTurn * A);
}

void AObolonLootContainer::Tick(float Dt)
{
    Super::Tick(Dt);
    Alpha = FMath::Min(1.f, Alpha + Dt * 2.4f);
    Pose();
    if (Alpha >= 1) SetActorTickEnabled(false);
}

EObolonPrompt AObolonLootContainer::GetPrompt(const AActor*, FText& Name) const
{
    Name = Title;
    switch (State)
    {
    case EObolonContainerState::Locked:
        if (const UObolonInventory* Bag = BagOf(this); Bag && !Key.IsNone() && Bag->Has(Key)) return EObolonPrompt::Open;
        return Key.IsNone() ? EObolonPrompt::Locked : EObolonPrompt::NeedKey;
    case EObolonContainerState::Closed: return EObolonPrompt::Open;
    case EObolonContainerState::Open:
    {
        FString Text = Title.ToString() + TEXT(": ");
        int32 N = 0;
        for (const auto& P : Items) Text += (N++ ? TEXT(", ") : TEXT("")) + ObolonText::Item(P.Key, P.Value).ToString();
        Name = FText::FromString(Text);
        return EObolonPrompt::Take;
    }
    default:
        Name = FText::FromString(Title.ToString() + TEXT(": пусто"));
        return EObolonPrompt::None;
    }
}

void AObolonLootContainer::OnUsed_Implementation(AActor* User)
{
    UObolonInventory* Bag = BagOf(this);
    if (!Bag) return;
    if (State == EObolonContainerState::Locked)
    {
        if (Key.IsNone() || !Bag->Has(Key)) { Say(this, Key.IsNone() ? TEXT("Заперто") : *(FString(TEXT("Требуется ключ: ")) + ObolonText::Item(Key).ToString())); ObolonState::Play(this, TEXT("Locked"), .7f); return; }
        bUnlocked = true;
        ObolonState::Play(this, TEXT("Unlock"), .8f);
        State = EObolonContainerState::Closed;
    }
    if (State == EObolonContainerState::Closed)
    {
        bTouched = true;
        Items = Fixed;
        if (const UObolonLootTable* T = Table.IsNone() ? nullptr : UObolonLootTable::Get(Table)) for (const auto& P : T->Roll(int32(FCrc::StrCrc32(*ContainerID.ToString())))) Items.FindOrAdd(P.Key) += P.Value;
        State = Items.IsEmpty() ? EObolonContainerState::Empty : EObolonContainerState::Open;
        ObolonState::Play(this, SoundName, .8f);
        SetActorTickEnabled(true);
        if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Discovery->Discover(ContainerID, bCache ? EObolonDiscoveryType::LootCache : EObolonDiscoveryType::Container, bCache ? Title : FText());
        return;
    }
    if (State != EObolonContainerState::Open) return;
    bTouched = true;
    int32 Taken = 0;
    for (auto It = Items.CreateIterator(); It; ++It)
    {
        const int32 N = Bag->Add(It->Key, It->Value);
        Taken += N;
        if ((It->Value -= N) <= 0) It.RemoveCurrent();
    }
    if (!Taken) { Say(this, TEXT("Нет места")); return; }
    ObolonState::Play(this, TEXT("Take"), .7f);
    if (Items.IsEmpty()) State = EObolonContainerState::Searched;
}

void AObolonLootContainer::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonContainerSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bTouched = true;
    State = S.State;
    bUnlocked = S.bUnlocked;
    Items = S.Items;
    Alpha = State == EObolonContainerState::Closed || State == EObolonContainerState::Locked ? 0 : 1;
    Pose();
}

void AObolonLootContainer::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonContainerSaveState S;
    S.ContainerID = ContainerID;
    S.State = State;
    S.bUnlocked = bUnlocked;
    S.Items = Items;
    ObolonState::Pack(S, Saved);
}

// ---------------------------------------------------------------- Рубильник

AObolonSwitch::AObolonSwitch()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Solid(Body);
}

void AObolonSwitch::Setup(const FObolonCellObject& O)
{
    SwitchID = O.ObjectId;
    Body->SetStaticMesh(MeshOf(O.Param(TEXT("Mesh"))));
    Needs = FName(*O.Param(TEXT("Needs")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Рубильник")));
    bOn = O.Param(TEXT("On")) == TEXT("1");
}

EObolonPrompt AObolonSwitch::GetPrompt(const AActor*, FText& Name) const { Name = Title; return bOn ? EObolonPrompt::SwitchOff : EObolonPrompt::SwitchOn; }

void AObolonSwitch::OnUsed_Implementation(AActor*)
{
    UObolonInventory* Bag = BagOf(this);
    if (!bOn && !bTouched && !Needs.IsNone())
    {
        if (!Bag || !Bag->Remove(Needs)) { Say(this, *(FString(TEXT("Не хватает: ")) + ObolonText::Item(Needs).ToString())); ObolonState::Play(this, TEXT("Locked"), .6f); return; }
    }
    bOn = !bOn;
    bTouched = true;
    ObolonState::Play(this, TEXT("Switch"), .9f);
    if (auto* Registry = UObolonWorldRegistrySubsystem::Get(this))
    {
        FObolonCellObjectState S;
        S.ObjectId = SwitchID;
        SaveCellState(S);
        Registry->SetCellObjectState(S);
    }
    if (auto* Rooms = UObolonInteriorSubsystem::Get(this)) Rooms->NotifyPower(SwitchID, bOn);
}

void AObolonSwitch::LoadCellState(const FObolonCellObjectState& Saved)
{
    if (const FString* On = Saved.Values.Find(TEXT("On"))) { bOn = *On == TEXT("1"); bTouched = true; }
}

void AObolonSwitch::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (bTouched) Saved.Values.Add(TEXT("On"), bOn ? TEXT("1") : TEXT("0"));
}
