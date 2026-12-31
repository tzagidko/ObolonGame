#include "ObolonInteract.h"
#include "ObolonInteractPrivate.h"
#include "ObolonStealth.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonInterior.h"
#include "ObolonInteractionUI.h"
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
#include "Misc/PackageName.h"

using namespace ObolonObj;

USoundBase* ObolonState::Sound(const FString& Name)
{
    // Записи города лежат отдельно от сделанных скриптом.
    for (const TCHAR* Folder : {TEXT("Interiors/Audio"), TEXT("Sound/City")})
    {
        // Сначала спрашивает, есть ли файл: попытка прочитать то, чего нет, останавливает кадр, пока не кончатся все загрузки.
        const FString Path = FString::Printf(TEXT("/Game/Obolon/%s/S_%s"), Folder, *Name);
        if (!FindPackage(nullptr, *Path) && !FPackageName::DoesPackageExist(Path)) continue;
        if (USoundBase* S = LoadObject<USoundBase>(nullptr, *(Path + TEXT(".S_") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) return S;
    }
    return nullptr;
}

void ObolonState::Play(const AActor* At, const FString& Name, float Volume)
{
    if (USoundBase* S = Name.IsEmpty() ? nullptr : Sound(Name)) if (AObolonFx* Fx = AObolonFx::Get(At)) Fx->Play(S, At->GetActorLocation() + FVector(0, 0, 100), Volume, true);
}

bool ObolonState::Operate(const UObject* Context, FName Id, bool bOn, AActor* User)
{
    auto* Registry = UObolonWorldRegistrySubsystem::Get(Context);
    const FObolonCellObject* O = Registry ? Registry->FindObject(Id) : nullptr;
    if (!O) return false;
    if (AActor* Live = Registry->GetCellObjectActor(Id))
    {
        IObolonMechanism* M = Cast<IObolonMechanism>(Live);
        if (M) M->Operate(bOn, User);
        return M != nullptr;
    }
    // Ячейка с воротами выгружена: они откроются в своей записи и встанут уже открытыми.
    const UClass* Class = O->ActorClass.LoadSynchronous();
    const IObolonMechanism* M = Class ? Cast<IObolonMechanism>(Class->GetDefaultObject()) : nullptr;
    if (!M) return false;
    FObolonCellObjectState S;
    Registry->GetCellObjectState(Id, S);
    if (S.bRemoved) return false;
    M->OperateSaved(*O, S, bOn);
    Registry->SetCellObjectState(S);
    return true;
}

bool ObolonState::IsOperated(const UObject* Context, FName Id)
{
    auto* Registry = UObolonWorldRegistrySubsystem::Get(Context);
    const FObolonCellObject* O = Registry ? Registry->FindObject(Id) : nullptr;
    const UClass* Class = O ? O->ActorClass.LoadSynchronous() : nullptr;
    const IObolonMechanism* M = Class ? Cast<IObolonMechanism>(Class->GetDefaultObject()) : nullptr;
    FObolonCellObjectState S;
    return M && Registry->GetCellObjectState(Id, S) && M->IsOperated(*O, S);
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
    ShutName = O.Param(TEXT("Shut"), TEXT("DoorShut"));
    bOneSide = O.Number(TEXT("OneSide")) != 0;
    bRemote = O.Number(TEXT("Remote")) != 0;
    Hold = O.Number(TEXT("Hold"), Hold);
    Auto = O.Number(TEXT("Auto"));
    Axis = O.Number(TEXT("Axis"), 95);
    bBreaks = O.Number(TEXT("Blast")) != 0;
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
            MeshZ = Kind == TEXT("Barrier") ? 1 : Height / FMath::Max(1., B.Max.Z);
            C->SetRelativeScale3D(FVector(1, (bTwo ? Width / 2 : Width) / FMath::Max(1., -B.Min.Y), MeshZ));
        }
        C->RegisterComponent();
        AddInstanceComponent(C);
        Leaves.Add(C);
    }
    if (Auto > 0)
    {
        // Сама открывается перед игроком. Проверка — событие входа в зону, а не опрос.
        auto* Zone = NewObject<UBoxComponent>(this);
        Zone->SetupAttachment(GetRootComponent());
        Zone->SetBoxExtent(FVector(210, Width / 2 + 40, 100));
        Zone->SetRelativeLocation(FVector(0, 0, 100));
        Zone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Zone->SetCollisionResponseToAllChannels(ECR_Ignore);
        Zone->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
        Zone->OnComponentBeginOverlap.AddDynamic(this, &AObolonDoor::Approach);
        Zone->OnComponentEndOverlap.AddDynamic(this, &AObolonDoor::Depart);
        Zone->RegisterComponent();
        AddInstanceComponent(Zone);
    }
    Pose();
}

void AObolonDoor::Approach(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    const APawn* P = Cast<APawn>(Other);
    if (!P || !P->IsPlayerControlled() || State == EObolonDoorState::Locked || State == EObolonDoorState::Blocked || State == EObolonDoorState::Broken || LacksPower()) return;
    GetWorldTimerManager().ClearTimer(AutoTimer);
    OpenFor(P);
}

void AObolonDoor::Depart(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32)
{
    if (Cast<APawn>(Other)) GetWorldTimerManager().SetTimer(AutoTimer, this, &AObolonDoor::AutoShut, Auto, false);
}

void AObolonDoor::AutoShut() { if (!LacksPower()) Shut(); }

bool AObolonDoor::LacksPower() const
{
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    return !Power.IsNone() && Rooms && !Rooms->HasPower(Power);
}

void AObolonDoor::BeginPlay() { Super::BeginPlay(); Pose(); }

FTransform AObolonDoor::LeafAt(int32 I, float At) const
{
    // Плавное начало и конец.
    const float A = FMath::SmoothStep(0.f, 1.f, At), Half = Width / 2, M = I ? -1.f : 1.f;
    const FVector Scale = Leaves[I]->GetRelativeScale3D();
    if (Kind == TEXT("Slide") || Kind == TEXT("SlideDouble")) return FTransform(FRotator(0, I ? 180 : 0, 0), FVector(0, M * (Half + A * (Leaves.Num() > 1 ? Half : Width) * .93f), 0), Scale);
    if (Kind == TEXT("Shutter"))
    {
        const float S = FMath::Max(.06f, 1 - A);
        return FTransform(FRotator::ZeroRotator, FVector(0, Half, Height * (1 - S)), FVector(1, Scale.Y, MeshZ * S));
    }
    if (Kind == TEXT("Garage"))
    {
        // Подъёмное полотно: верхний край уходит под потолок внутрь, нижний идёт вверх по проёму и на ходу немного выдвигается наружу.
        // Поэтому открыть ворота можно и изнутри, стоя в метре от них: полотно проходит над головой.
        const double R = FMath::DegreesToRadians(A * 87.);
        return FTransform(FRotator(A * 87, 0, 0), FVector(.2 * Height * FMath::Sin(2 * R), Half, Height * (1 - FMath::Cos(R))), Scale);
    }
    if (Kind == TEXT("Barrier"))
    {
        const FQuat Turn(FVector(1, 0, 0), -FMath::DegreesToRadians(A * 82));
        const FVector Pivot(0, 0, Axis);
        return FTransform(Turn, FVector(0, Half, 0) + Pivot - Turn.RotateVector(Pivot), Scale);
    }
    return FTransform(FRotator(0, (I ? 180.f : 0.f) + M * Side * A * Angle, 0), FVector(0, M * Half, 0), Scale);
}

void AObolonDoor::Pose() { for (int32 I = 0; I < Leaves.Num(); ++I) Leaves[I]->SetRelativeTransform(LeafAt(I, Alpha)); }

FVector AObolonDoor::GetMiddle(float& OutWidth) const
{
    FBox B(ForceInit);
    for (int32 I = 0; I < Leaves.Num(); ++I) if (Leaves[I] && Leaves[I]->GetStaticMesh()) B += Leaves[I]->GetStaticMesh()->GetBoundingBox().TransformBy(LeafAt(I, 0));
    OutWidth = Width;
    return B.IsValid ? GetActorTransform().TransformPosition(FVector(0, B.GetCenter().Y, 0)) : GetActorLocation();
}

FBox AObolonDoor::GetLeafBounds() const
{
    FBox B(ForceInit);
    for (const auto& C : Leaves) if (C && C->GetStaticMesh()) B += C->Bounds.GetBox();
    return B.IsValid ? B : FBox(GetActorLocation(), GetActorLocation());
}

bool AObolonDoor::TouchesLeaf(const FVector& Feet, float Radius, float Tall) const
{
    for (const auto& C : Leaves)
    {
        if (!C || !C->GetStaticMesh() || C->GetCollisionEnabled() == ECollisionEnabled::NoCollision) continue;
        const FBox Box = C->GetStaticMesh()->GetBoundingBox();
        const FTransform& T = C->GetComponentTransform();
        for (const float Up : {Radius, Tall * .5f, Tall - Radius})
        {
            const FVector P = Feet + FVector(0, 0, Up);
            if (FVector::DistSquared2D(T.TransformPosition(Box.GetClosestPointTo(T.InverseTransformPosition(P))), P) < FMath::Square(Radius) && FMath::Abs(T.TransformPosition(Box.GetClosestPointTo(T.InverseTransformPosition(P))).Z - P.Z) < Radius) return true;
        }
    }
    return false;
}

bool AObolonDoor::Blocks(float At) const
{
    // Там, где створка окажется, стоит персонаж или машина?
    FCollisionQueryParams Q(TEXT("ObolonDoor"), false, this);
    FCollisionObjectQueryParams Kinds(ECC_Pawn);
    const bool bGate = IsA<AObolonGate>();
    if (bGate) Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
    for (int32 I = 0; I < Leaves.Num(); ++I)
    {
        const UStaticMeshComponent* C = Leaves[I];
        if (!C->GetStaticMesh()) continue;
        const FBox B = C->GetStaticMesh()->GetBoundingBox();
        const FTransform T = LeafAt(I, At) * GetActorTransform();
        const FVector S = T.GetScale3D().GetAbs(), Half = B.GetExtent() * S + FVector(-.5, -2, -4);
        TArray<FOverlapResult> Near;
        GetWorld()->OverlapMultiByObjectType(Near, T.TransformPosition(B.GetCenter()), T.GetRotation(), Kinds, FCollisionShape::MakeBox(Half.ComponentMax(FVector(1))), Q);
        for (const FOverlapResult& N : Near)
            if (const APawn* P = Cast<APawn>(N.GetActor()))
            {
                if (Waited <= 0 && HasActorBegunPlay()) UE_LOG(LogTemp, Verbose, TEXT("ObolonDoor: %s is stopped by %s at %s"), *GetName(), *P->GetName(), *P->GetActorLocation().ToCompactString());
                return true;
            }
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
    else if (Alpha <= 0) { SetState(EObolonDoorState::Closed); ObolonState::Play(this, ShutName, .6f); }
}

void AObolonDoor::Blasted(const FVector& At)
{
    if (!bBreaks || (State != EObolonDoorState::Locked && State != EObolonDoorState::Closed) || GetLeafBounds().ComputeSquaredDistanceToPoint(At) > FMath::Square(190.)) return;
    Side = GetActorTransform().InverseTransformPositionNoScale(At).X < 0 ? 1 : -1; // летит от взрыва
    if (Kind == TEXT("Swing") || Kind == TEXT("Double")) Side = FixedSide ? FixedSide : Side;
    SetState(EObolonDoorState::Broken);
    Alpha = Torn;
    Pose();
    ObolonState::Play(this, SoundName, 1);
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
    if (const APawn* Who = Cast<APawn>(User); Who && Who->IsPlayerControlled()) if (AObolonCity* City = AObolonCity::Get(this)) City->QuietMoment(); // у двери герой стоит
    // Скрип слышно и охране; ворота громче двери. Свою дверь охранник не пугается.
    if (Cast<AObolonCharacter>(User) && Cast<APawn>(User)->IsPlayerControlled()) ObolonNoise::Make(this, GetActorLocation(), Kind == TEXT("Garage") || Kind == TEXT("Shutter") || IsA<AObolonGate>() ? 60 : 25, TEXT("Door"));
}

void AObolonDoor::Shut()
{
    if (State != EObolonDoorState::Open && State != EObolonDoorState::Opening) return;
    SetState(EObolonDoorState::Closing);
    ObolonState::Play(this, SoundName, .6f);
}

FText AObolonDoor::Verb(bool bOpen) const { return bOpen ? T(TEXT("Открыть")) : T(TEXT("Закрыть")); }

EObolonPrompt AObolonDoor::GetPrompt(const AActor* User, FText& Name) const
{
    Name = Title;
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    switch (State)
    {
    case EObolonDoorState::Blocked: return EObolonPrompt::Blocked;
    case EObolonDoorState::Broken: return EObolonPrompt::None;
    case EObolonDoorState::Locked:
        if (bOneSide && User && GetActorTransform().InverseTransformPositionNoScale(User->GetActorLocation()).X < 0) return EObolonPrompt::Open; // засов с внутренней стороны
        if (Has(this, Key)) return EObolonPrompt::Open;
        return Key.IsNone() ? EObolonPrompt::Locked : EObolonPrompt::NeedKey;
    case EObolonDoorState::Opening: case EObolonDoorState::Open: if (!LacksPower()) return EObolonPrompt::Close; break;
    default: break;
    }
    if (LacksPower()) return EObolonPrompt::NoPower;
    if (const AObolonInteriorEntrance* E = Rooms ? Rooms->FindEntrance(Entrance) : nullptr)
    {
        if (E->IsBusy()) return EObolonPrompt::Loading;
        if (E->bBlocked) return EObolonPrompt::Blocked;
        return Rooms->GetOccupied() == E->InteriorID ? EObolonPrompt::Exit : EObolonPrompt::Enter; // из подъезда в квартиру — «Войти», а не «Выйти»
    }
    return EObolonPrompt::Open;
}

void AObolonDoor::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    using K = EObolonInteractionType;
    const auto& S = UObolonInteractionSettings::Get();
    FText Name;
    const EObolonPrompt P = GetPrompt(User, Name);
    Base(D, DoorID, Title, S.PriorityDoor, S.DoorDistance);
    if (P == EObolonPrompt::None) return; // выломана: действовать не на что
    if (State == EObolonDoorState::Locked)
    {
        ObolonUse::Fill(D, TEXT("Door.Unlock"), K::Unlock, P == EObolonPrompt::Open ? Has(this, Key) ? T(TEXT("Открыть ключом")) : T(TEXT("Отодвинуть засов")) : FText(), S.HoldUnlock);
        D.Priority = S.PriorityLock;
        if (Has(this, Key)) D.RequiredItemID = Key;
        if (P == EObolonPrompt::NeedKey) ObolonUse::Deny(D, FText::FromString(FString(TEXT("Требуется ключ: ")) + ObolonText::Item(Key).ToString()), Key);
        else if (P == EObolonPrompt::Locked) ObolonUse::Deny(D, bOneSide ? T(TEXT("Заперто с другой стороны")) : T(TEXT("Заперто")));
        return;
    }
    const bool bShut = P == EObolonPrompt::Close;
    ObolonUse::Fill(D, bShut ? TEXT("Door.Close") : TEXT("Door.Open"), bShut ? K::Close : P == EObolonPrompt::Enter ? K::Enter : P == EObolonPrompt::Exit ? K::Exit : K::Open,
        P == EObolonPrompt::Enter || P == EObolonPrompt::Exit ? ObolonText::Prompt(P) : Verb(!bShut), Hold);
    if (P == EObolonPrompt::Blocked) ObolonUse::Deny(D, T(TEXT("Завалено, не открыть")));
    else if (P == EObolonPrompt::Loading) ObolonUse::Deny(D, T(TEXT("Открывается…")));
    else if (P == EObolonPrompt::NoPower) ObolonUse::Deny(D, T(TEXT("Нет питания")));
    else if (bRemote) ObolonUse::Deny(D, bShut ? T(TEXT("Закрывается с пульта")) : T(TEXT("Открывается с пульта")));
    else if (State == EObolonDoorState::Closed && Has(this, Key)) D.AlternateText = T(TEXT("Запереть"));
}

void AObolonDoor::GetHighlightParts(TArray<UMeshComponent*>& Parts) const { for (const auto& C : Leaves) Parts.Add(C); }

void AObolonDoor::RefuseInteraction(AActor*) { ObolonState::Play(this, State == EObolonDoorState::Locked || State == EObolonDoorState::Blocked ? TEXT("Locked") : TEXT("Deny"), .7f); }

void AObolonDoor::InteractAlternate(AActor*)
{
    if (State != EObolonDoorState::Closed || !Has(this, Key)) return;
    SetState(EObolonDoorState::Locked);
    bUnlocked = false;
    ObolonState::Play(this, TEXT("Unlock"), .8f);
}

void AObolonDoor::OnUsed_Implementation(AActor* User)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (State == EObolonDoorState::Broken) return;
    if (State == EObolonDoorState::Blocked) { RefuseInteraction(User); return; }
    if (State == EObolonDoorState::Locked)
    {
        const bool bInside = bOneSide && User && GetActorTransform().InverseTransformPositionNoScale(User->GetActorLocation()).X < 0;
        if (!bInside && !Has(this, Key)) { RefuseInteraction(User); return; }
        bUnlocked = bTouched = true;
        State = EObolonDoorState::Closed;
        ObolonState::Play(this, TEXT("Unlock"), .8f);
    }
    if (LacksPower() || bRemote) { RefuseInteraction(User); return; }
    if (State == EObolonDoorState::Open || State == EObolonDoorState::Opening) { Shut(); return; }
    if (State == EObolonDoorState::Closing) { if (Who) SetState(EObolonDoorState::Opening); return; }
    if (AObolonInteriorEntrance* E = Rooms ? Rooms->FindEntrance(Entrance) : nullptr) { E->TryUse(Who, this); return; }
    OpenFor(User);
}

void AObolonDoor::Operate(bool bOn, AActor* User)
{
    if (State == EObolonDoorState::Broken || State == EObolonDoorState::Blocked || State == EObolonDoorState::Locked || LacksPower()) return;
    if (!bOn) { Shut(); return; }
    if (State == EObolonDoorState::Closing) SetState(EObolonDoorState::Opening); else OpenFor(User);
}

void AObolonDoor::OperateSaved(const FObolonCellObject& O, FObolonCellObjectState& Saved, bool bOn) const
{
    const FString First = O.Param(TEXT("State"));
    FObolonDoorSaveState S;
    if (!ObolonState::Unpack(Saved, S) && !First.IsEmpty()) S.State = EObolonDoorState(FMath::Max<int64>(0, StaticEnum<EObolonDoorState>()->GetValueByNameString(First)));
    if (S.State == EObolonDoorState::Broken || S.State == EObolonDoorState::Blocked || S.State == EObolonDoorState::Locked) return;
    S.DoorID = O.ObjectId;
    S.State = bOn ? EObolonDoorState::Open : EObolonDoorState::Closed;
    ObolonState::Pack(S, Saved);
}

bool AObolonDoor::IsOperated(const FObolonCellObject& O, const FObolonCellObjectState& Saved) const
{
    FObolonDoorSaveState S;
    return ObolonState::Unpack(Saved, S) ? S.State == EObolonDoorState::Open : O.Param(TEXT("State")) == TEXT("Open");
}

// ---------------------------------------------------------------- Ворота

AObolonGate::AObolonGate()
{
    Speed = .45f; // тяжёлые
    Hold = -1;
    Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
    Frame->SetupAttachment(GetRootComponent());
    Solid(Frame);
    // Столбы сами не действуют: подсказка только у створок.
    Frame->SetCollisionResponseToChannel(ObolonUse::Target, ECR_Ignore);
}

void AObolonGate::Setup(const FObolonCellObject& O)
{
    Super::Setup(O);
    Speed = O.Number(TEXT("Speed"), .45f);
    if (Hold < 0) Hold = UObolonInteractionSettings::Get().HoldGate;
    SoundName = O.Param(TEXT("Sound"), TEXT("GateOpen"));
    ShutName = O.Param(TEXT("Shut"), TEXT("GateShut"));
    Frame->SetStaticMesh(MeshOf(O.Param(TEXT("Frame"))));
    if (!Frame->GetStaticMesh()) Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    for (const auto& C : Leaves) C->SetCollisionResponseToChannel(ObolonUse::Drive, ECR_Block);
}

FText AObolonGate::Verb(bool bOpen) const
{
    if (Kind == TEXT("Barrier")) return bOpen ? T(TEXT("Поднять шлагбаум")) : T(TEXT("Опустить шлагбаум"));
    if (Kind == TEXT("Shutter")) return bOpen ? T(TEXT("Поднять рольставни")) : T(TEXT("Опустить рольставни"));
    return bOpen ? T(TEXT("Открыть ворота")) : T(TEXT("Закрыть ворота"));
}

void AObolonDoor::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonDoorSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bUnlocked = S.bUnlocked;
    Side = S.Side;
    if (S.State == EObolonDoorState::Broken || S.State == EObolonDoorState::Blocked) { State = S.State; if (State == EObolonDoorState::Broken && Alpha <= 0) { Alpha = Torn; Pose(); } bTouched = true; return; }
    SetState(S.State);
}

void AObolonDoor::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched && !bUnlocked) return; // этой двери никто не касался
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
        ObolonUse::Mark(Trigger);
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

void AObolonInteriorEntrance::GetInteractionData(const AActor* Who, FObolonInteractionData& D) const
{
    using K = EObolonInteractionType;
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, EntranceID, InteractionText, S.PriorityDoor, InteractionDistance);
    FText Name;
    const EObolonPrompt P = GetPrompt(Who, Name);
    if (bTransfer && Who)
    {
        // Куда ведёт отсюда: лестница и люк в две стороны называются по-разному.
        const FVector L = Who->GetActorLocation(), In = InteriorTransform.GetLocation(), Out = ExteriorTransform.GetLocation();
        const bool bOut = FVector::DistSquared(L, In) < FVector::DistSquared(L, Out);
        const double Rise = bOut ? Out.Z - In.Z : In.Z - Out.Z;
        if (FMath::Abs(Rise) > 120) ObolonUse::Fill(D, Rise > 0 ? TEXT("Entrance.Up") : TEXT("Entrance.Down"), K::Climb, ObolonText::Prompt(Rise > 0 ? EObolonPrompt::Climb : EObolonPrompt::Descend));
        else ObolonUse::Fill(D, bOut ? TEXT("Entrance.Out") : TEXT("Entrance.In"), bOut ? K::Exit : K::Enter, ObolonText::Prompt(bOut ? EObolonPrompt::Exit : EObolonPrompt::Enter));
    }
    else ObolonUse::Fill(D, TEXT("Entrance.In"), K::Enter, ObolonText::Prompt(EObolonPrompt::Enter));
    if (bLocked && Has(this, Key)) { D.Duration = S.HoldUnlock; D.bRequiresHold = true; D.RequiredItemID = Key; }
    if (P == EObolonPrompt::Loading) ObolonUse::Deny(D, T(TEXT("Открывается…")));
    else if (P == EObolonPrompt::Blocked) ObolonUse::Deny(D, T(TEXT("Завалено, не пройти")));
    else if (P == EObolonPrompt::Locked) ObolonUse::Deny(D, T(TEXT("Заперто")));
    else if (P == EObolonPrompt::NeedKey) ObolonUse::Deny(D, FText::FromString(FString(TEXT("Требуется ключ: ")) + ObolonText::Item(Key).ToString()), Key);
}

void AObolonInteriorEntrance::OnUsed_Implementation(AActor* Who) { TryUse(Cast<AObolonCharacter>(Who), nullptr); }

bool AObolonInteriorEntrance::TryUse(AObolonCharacter* Who, AObolonDoor* Door)
{
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (!Who || !Rooms || bBusy || !bEnabled || Who->Stats->IsDead()) return false; // повторное E во время загрузки ничего не делает
    if (bBlocked) { Say(this, T(TEXT("Заблокировано"))); return false; }
    if (bLocked)
    {
        const UObolonInventory* Bag = BagOf(this);
        if (Key.IsNone() || !Bag || !Bag->Has(Key)) { Say(this, Key.IsNone() ? T(TEXT("Заперто")) : T(TEXT("Требуется ключ"))); return false; }
        bLocked = false;
        ObolonState::Play(this, TEXT("Unlock"), .8f);
    }
    if (!InteriorID.IsNone() && !Rooms->Request(InteriorID)) { Say(this, T(TEXT("Войти нельзя"))); return false; }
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
    User->ResetView();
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
    Touchable(Lid);
}

void AObolonLootContainer::Setup(const FObolonCellObject& O)
{
    ContainerID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Lid->SetStaticMesh(MeshOf(O.Param(TEXT("Lid"))));
    LidAt = VectorOf(O.Param(TEXT("LidAt")));
    LidMove = VectorOf(O.Param(TEXT("LidMove")));
    LidTurn = RotatorOf(O.Param(TEXT("LidTurn")));
    Table = FName(*O.Param(TEXT("Table")));
    Key = FName(*O.Param(TEXT("Key")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Ящик")));
    SoundName = O.Param(TEXT("Sound"), TEXT("Container"));
    bCache = O.Number(TEXT("Cache")) != 0;
    Fixed = ItemsOf(O.Param(TEXT("Items")));
    bBreaks = O.Number(TEXT("Blast")) != 0;
    // Обыскать рюкзак быстрее, чем шкаф, а шкаф — быстрее контейнера.
    const auto& S = UObolonInteractionSettings::Get();
    const double Size = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBounds().SphereRadius * O.Transform.GetScale3D().GetMax() : 0;
    Hold = O.Number(TEXT("Hold"), Size < 75 ? S.HoldBox : Size < 135 ? S.HoldWardrobe : S.HoldLarge);
    const FString First = O.Param(TEXT("State"));
    if (!First.IsEmpty()) State = EObolonContainerState(FMath::Max<int64>(0, StaticEnum<EObolonContainerState>()->GetValueByNameString(First)));
    if (State == EObolonContainerState::Empty || State == EObolonContainerState::Open) Alpha = 1;
    Pose();
}

void AObolonLootContainer::Blasted(const FVector& At)
{
    if (!bBreaks || State != EObolonContainerState::Locked || FVector::DistSquared(Body->Bounds.Origin, At) > FMath::Square(210.)) return;
    State = EObolonContainerState::Closed; // замок сорвало, содержимое цело
    bUnlocked = bTouched = true;
    ObolonState::Play(this, SoundName, 1);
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
    if (Alpha < 1) return;
    SetActorTickEnabled(false);
    if (State == EObolonContainerState::Opening) State = Items.IsEmpty() ? EObolonContainerState::Empty : EObolonContainerState::Open;
}

EObolonPrompt AObolonLootContainer::GetPrompt(const AActor*, FText& Name) const
{
    Name = Title;
    switch (State)
    {
    case EObolonContainerState::Blocked: return EObolonPrompt::Blocked;
    case EObolonContainerState::Locked: return Has(this, Key) ? EObolonPrompt::Open : Key.IsNone() ? EObolonPrompt::Locked : EObolonPrompt::NeedKey;
    case EObolonContainerState::Closed: return EObolonPrompt::Open;
    case EObolonContainerState::Opening: case EObolonContainerState::Open: return EObolonPrompt::Take;
    default: return EObolonPrompt::None;
    }
}

void AObolonLootContainer::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    using K = EObolonInteractionType;
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, ContainerID, Title, S.PriorityContainer, S.UsualDistance);
    switch (State)
    {
    case EObolonContainerState::Blocked: ObolonUse::Fill(D, TEXT("Container.Search"), K::Search, FText()); ObolonUse::Deny(D, T(TEXT("Заклинило, не открыть"))); break;
    case EObolonContainerState::Locked:
        D.Priority = S.PriorityLock;
        ObolonUse::Fill(D, TEXT("Container.Unlock"), K::Unlock, T(TEXT("Открыть ключом")), S.HoldUnlock + Hold);
        D.RequiredItemID = Key;
        if (!Has(this, Key)) ObolonUse::Deny(D, Key.IsNone() ? T(TEXT("Заперто")) : FText::FromString(FString(TEXT("Требуется ключ: ")) + ObolonText::Item(Key).ToString()), Key);
        break;
    case EObolonContainerState::Closed: ObolonUse::Fill(D, TEXT("Container.Search"), K::Search, T(TEXT("Обыскать")), Hold); break;
    case EObolonContainerState::Opening: ObolonUse::Fill(D, TEXT("Container.Take"), K::Pickup, FText()); ObolonUse::Deny(D, T(TEXT("Открывается…"))); break;
    case EObolonContainerState::Open:
        ObolonUse::Fill(D, TEXT("Container.Take"), K::Pickup, T(TEXT("Забрать всё")));
        D.Details = ListOf(Items);
        D.AlternateText = T(TEXT("Выбрать"));
        break;
    default: ObolonUse::Fill(D, TEXT("Container.Empty"), K::Search, FText()); ObolonUse::Deny(D, T(TEXT("Пусто"))); break;
    }
}

void AObolonLootContainer::RefuseInteraction(AActor*) { ObolonState::Play(this, State == EObolonContainerState::Locked || State == EObolonContainerState::Blocked ? TEXT("Locked") : TEXT("Deny"), .6f); }

void AObolonLootContainer::InteractAlternate(AActor*) { if (State == EObolonContainerState::Open) if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->OpenPanel(this); }

void AObolonLootContainer::FillPage(FObolonPanelPage& Page) const
{
    Page.Title = Title;
    Page.Heads[0] = T(TEXT("Внутри"));
    Page.Verb = T(TEXT("Взять"));
    Page.AllVerb = T(TEXT("Взять всё"));
    for (const auto& P : Items) Page.Rows[0].Add({P.Key, ObolonText::Item(P.Key, P.Value), FText()});
}

bool AObolonLootContainer::Pick(int32, FName Row, bool bAll, AActor* User)
{
    if (State != EObolonContainerState::Open) return false;
    if (bAll) { OnUsed_Implementation(User); return !Items.IsEmpty(); }
    UObolonInventory* Bag = BagOf(this);
    int32* Left = Items.Find(Row);
    if (!Bag || !Left) return !Items.IsEmpty();
    const int32 N = Bag->Add(Row, *Left);
    if (!N) { Say(this, Bag->WhyNot(Row)); return true; }
    bTouched = true;
    ObolonState::Play(this, ObolonText::ItemSound(Row), .7f);
    if ((*Left -= N) <= 0) Items.Remove(Row);
    if (Items.IsEmpty()) State = EObolonContainerState::Searched;
    return !Items.IsEmpty();
}

void AObolonLootContainer::OnUsed_Implementation(AActor*)
{
    UObolonInventory* Bag = BagOf(this);
    if (!Bag) return;
    if (State == EObolonContainerState::Locked)
    {
        if (!Has(this, Key)) { RefuseInteraction(nullptr); return; }
        bUnlocked = true;
        ObolonState::Play(this, TEXT("Unlock"), .8f);
        State = EObolonContainerState::Closed;
    }
    if (State == EObolonContainerState::Closed)
    {
        // Содержимое определяется один раз: дальше оно живёт в сохранении.
        bTouched = true;
        Items = Fixed;
        if (const UObolonLootTable* Loot = Table.IsNone() ? nullptr : UObolonLootTable::Get(Table)) for (const auto& P : Loot->Roll(int32(FCrc::StrCrc32(*ContainerID.ToString())))) Items.FindOrAdd(P.Key) += P.Value;
        State = EObolonContainerState::Opening;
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
    if (!Taken) { Say(this, Bag->WhyNot(Items.CreateConstIterator().Key())); return; }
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
    S.State = State != EObolonContainerState::Opening ? State : Items.IsEmpty() ? EObolonContainerState::Empty : EObolonContainerState::Open;
    S.bUnlocked = bUnlocked;
    S.Items = Items;
    ObolonState::Pack(S, Saved);
}
