#include "ObolonGuard.h"
#include "Obolon.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInteractPrivate.h"
#include "ObolonInterior.h"
#include "ObolonMelee.h"
#include "ObolonMount.h"
#include "ObolonMountable.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonThrow.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponWheel.h"
#include "AbstractNavData.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "TimerManager.h"

using namespace ObolonObj;

static TAutoConsoleVariable<int32> CVarObolonGuards(TEXT("Obolon.Guards"), 1, TEXT("Охрана: 0 — никого не замечает и не нападает."));

// ---------------------------------------------------------------- Сетка

namespace { const FIntPoint GSteps[8] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}}; }

bool FObolonWalkGrid::CanPass(const AObolonDoor& D)
{
    const EObolonDoorState S = D.GetState();
    if (S == EObolonDoorState::Open || S == EObolonDoorState::Opening) return true;
    return S != EObolonDoorState::Locked && S != EObolonDoorState::Blocked && S != EObolonDoorState::Broken && !D.IsRemote() && !D.LacksPower();
}

void FObolonWalkGrid::Start(UWorld* InWorld, const FBox& Bounds, const TArray<FVector>& Seeds)
{
    World = InWorld;
    Box = Bounds;
    Nodes.Reset();
    Columns.Reset();
    Doors.Reset();
    Ignored.Reset();
    Head = 0;
    bReady = false;
    // Живое и ездящее в сетку не попадает: оно уйдёт, а сетка останется.
    for (TActorIterator<APawn> It(InWorld); It; ++It) if (Box.ExpandBy(500).IsInsideXY(It->GetActorLocation())) Ignored.Add(*It);
    for (TActorIterator<AObolonDoor> It(InWorld); It; ++It)
        if (Box.ExpandBy(200).IsInsideXY(It->GetActorLocation()) && CanPass(**It)) { Ignored.Add(*It); Doors.Add(*It); }
    FVector At;
    for (const FVector& S : Seeds) if (Find(S, 60) == INDEX_NONE && Probe(S.X, S.Y, S.Z + 60, At)) Add(At);
}

int32 FObolonWalkGrid::Add(const FVector& P)
{
    FNode N;
    N.P = FVector3f(P);
    for (int32& I : N.Next) I = INDEX_NONE;
    const int32 I = Nodes.Add(N);
    Columns.Add(ColumnOf(P), I);
    return I;
}

int32 FObolonWalkGrid::InColumn(const FIntPoint& C, double Z, double Within) const
{
    int32 Best = INDEX_NONE;
    for (auto It = Columns.CreateConstKeyIterator(C); It; ++It)
        if (const double D = FMath::Abs(Nodes[It.Value()].P.Z - Z); D <= Within) { Within = D; Best = It.Value(); }
    return Best;
}

// Капсула человека сверху вниз: влезает ли она здесь и на какой высоте встанет. Z — откуда шагают.
bool FObolonWalkGrid::Probe(double X, double Y, double Z, FVector& Out) const
{
    const UWorld* W = World.Get();
    if (!W) return false;
    X = FMath::RoundToDouble(X / Cell) * Cell;
    Y = FMath::RoundToDouble(Y / Cell) * Cell;
    if (!Box.IsInside(FVector(X, Y, Z))) return false;
    FCollisionQueryParams Q(TEXT("ObolonGrid"), false);
    for (const auto& A : Ignored) if (A.IsValid()) Q.AddIgnoredActor(A.Get());
    const FCollisionShape Man = FCollisionShape::MakeCapsule(Radius, Half);
    for (const double Up : {double(Climb), 6.})
    {
        FHitResult Hit;
        const FVector From(X, Y, Z + Up + Half), To(X, Y, Z - Climb - 5 + Half);
        if (!W->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, Man, Q)) return false;
        if (Hit.bStartPenetrating) continue; // низкий потолок или притолока: ещё раз, без запаса на ступеньку
        if (FMath::Max(Hit.Normal.Z, Hit.ImpactNormal.Z) < .64) return false;
        Out = FVector(X, Y, Hit.Location.Z - Half);
        return true;
    }
    return false;
}

bool FObolonWalkGrid::Step(double Seconds)
{
    if (bReady) return true;
    const double Until = FPlatformTime::Seconds() + Seconds;
    while (Head < Nodes.Num())
    {
        const int32 I = Head++;
        const FVector P(Nodes[I].P);
        for (int32 K = 0; K < 8; ++K)
        {
            if (Nodes[I].Next[K] != INDEX_NONE) continue;
            // Наискосок — только если свободно и рядом: угла стены так не срезать.
            if (K > 3 && (Nodes[I].Next[K - 4] == INDEX_NONE || Nodes[I].Next[(K - 3) % 4] == INDEX_NONE)) continue;
            const FIntPoint C = ColumnOf(P) + GSteps[K];
            int32 J = InColumn(C, P.Z, Climb);
            FVector At;
            if (J == INDEX_NONE && Probe(C.X * Cell, C.Y * Cell, P.Z, At)) J = InColumn(C, At.Z, 8) != INDEX_NONE ? InColumn(C, At.Z, 8) : Add(At);
            if (J == INDEX_NONE) continue;
            Nodes[I].Next[K] = J;
            Nodes[J].Next[K < 4 ? (K + 2) % 4 : 4 + (K - 4 + 2) % 4] = I;
        }
        if (FPlatformTime::Seconds() > Until) return false;
    }
    Cost.Init(0, Nodes.Num());
    Back.Init(INDEX_NONE, Nodes.Num());
    Seen.Init(0, Nodes.Num());
    Stamp = 0;
    bReady = true;
    return true;
}

int32 FObolonWalkGrid::Find(const FVector& P, float Reach, float Up) const
{
    const FIntPoint C = ColumnOf(P);
    const int32 R = FMath::CeilToInt(Reach / Cell);
    int32 Best = INDEX_NONE;
    double Least = FMath::Square(double(Reach) + Cell);
    // Кольцами от середины: ближайшее почти всегда рядом.
    for (int32 Ring = 0; Ring <= R && (Best == INDEX_NONE || Ring * Ring * Cell * Cell < Least); ++Ring)
        for (int32 X = -Ring; X <= Ring; ++X)
            for (int32 Y = -Ring; Y <= Ring; Y += (FMath::Abs(X) == Ring || Ring == 0) ? 1 : 2 * Ring)
            {
                const int32 I = InColumn(C + FIntPoint(X, Y), P.Z, Up);
                if (I == INDEX_NONE) continue;
                const double D = FVector2D::DistSquared(FVector2D(At(I)), FVector2D(P)) + FMath::Square(At(I).Z - P.Z) * .5;
                if (D < Least) { Least = D; Best = I; }
            }
    return Best;
}

// Прямо от A до B: под каждым шагом есть сетка.
bool FObolonWalkGrid::IsStraight(int32 A, int32 B) const
{
    const FVector From = At(A), To = At(B);
    const int32 N = FMath::CeilToInt(FVector::Dist2D(From, To) / (Cell * .5));
    double Z = From.Z;
    for (int32 I = 1; I < N; ++I)
    {
        const FVector P = FMath::Lerp(From, To, double(I) / N);
        const int32 J = InColumn(ColumnOf(P), Z, Climb);
        if (J == INDEX_NONE) return false;
        Z = Nodes[J].P.Z;
    }
    return FMath::Abs(Z - To.Z) <= Climb;
}

bool FObolonWalkGrid::FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out, bool bPartial)
{
    Out.Reset();
    if (!bReady) return false;
    const int32 A = Find(From, 160), B = Find(To, 260, 220);
    if (A == INDEX_NONE || (B == INDEX_NONE && !bPartial)) return false;
    const FVector Aim = B == INDEX_NONE ? To : At(B);
    ++Stamp;
    struct FOpen { float F; int32 I; bool operator<(const FOpen& O) const { return F < O.F; } };
    TArray<FOpen> Open;
    auto Guess = [&](int32 I) { return float(FVector::Dist(At(I), Aim)); };
    Cost[A] = 0;
    Back[A] = INDEX_NONE;
    Seen[A] = Stamp;
    Open.HeapPush({Guess(A), A});
    int32 Near = A;
    float Closest = Guess(A);
    while (Open.Num())
    {
        FOpen O;
        Open.HeapPop(O, EAllowShrinking::No);
        if (O.F > Cost[O.I] + Guess(O.I) + .5f) continue; // старая запись
        if (const float G = Guess(O.I); G < Closest) { Closest = G; Near = O.I; }
        if (O.I == B) break;
        for (int32 K = 0; K < 8; ++K)
        {
            const int32 J = Nodes[O.I].Next[K];
            if (J == INDEX_NONE) continue;
            int32 Free = 0;
            for (const int32 N : Nodes[J].Next) Free += N != INDEX_NONE;
            const float C = Cost[O.I] + (K < 4 ? Cell : Cell * 1.4142f) * (Free < 8 ? 1.35f : 1); // вдоль стены не жмётся
            if (Seen[J] == Stamp && Cost[J] <= C) continue;
            Seen[J] = Stamp;
            Cost[J] = C;
            Back[J] = O.I;
            Open.HeapPush({C + Guess(J), J});
        }
    }
    const int32 End = B != INDEX_NONE && Seen[B] == Stamp ? B : Near;
    if (End != B && !bPartial) return false;
    TArray<int32> Way;
    for (int32 I = End; I != INDEX_NONE; I = Back[I]) Way.Add(I);
    Algo::Reverse(Way);
    // Лишние повороты убираются: дальше всего, куда можно пройти прямо.
    Out.Add(From);
    for (int32 I = 0; I < Way.Num() - 1;)
    {
        int32 J = I + 1;
        while (J + 1 < Way.Num() && J - I < 50 && IsStraight(Way[I], Way[J + 1])) ++J;
        Out.Add(At(Way[J]));
        I = J;
    }
    if (Out.Num() == 1) Out.Add(At(End));
    return true;
}

bool FObolonWalkGrid::Around(const FVector& P, float Near, float Far, FVector& Out) const
{
    if (!bReady) return false;
    for (int32 I = 0; I < 24; ++I)
    {
        const float A = FMath::FRandRange(0.f, UE_TWO_PI), R = FMath::FRandRange(Near, Far);
        const int32 N = Find(P + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0), 60, 160);
        if (N != INDEX_NONE) { Out = At(N); return true; }
    }
    return false;
}

// ---------------------------------------------------------------- Зона

AObolonGuardZone::AObolonGuardZone()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool AObolonGuardZone::IsEnabled()
{
    static const bool bNone = FParse::Param(FCommandLine::Get(), TEXT("ObolonNoGuards"));
    return !bNone && CVarObolonGuards.GetValueOnGameThread() != 0;
}

AObolonGuardZone* AObolonGuardZone::Find(const UObject* Context, FName Id)
{
    for (TActorIterator<AObolonGuardZone> It(Context->GetWorld()); It; ++It) if (It->ZoneID == Id || (Id.IsNone() && It->IsReady())) return *It;
    return nullptr;
}

static TArray<double> NumbersOf(const FString& Text)
{
    TArray<FString> P;
    TArray<double> Out;
    Text.ParseIntoArrayWS(P);
    for (const FString& S : P) Out.Add(FCString::Atod(*S));
    return Out;
}

void AObolonGuardZone::Setup(const FObolonCellObject& O)
{
    ZoneID = O.ObjectId;
    Interior = FName(*O.Param(TEXT("Interior")));
    const TArray<double> A = NumbersOf(O.Param(TEXT("Area")));
    if (A.Num() == 4) Area = FBox(FVector(A[0], A[1], O.Number(TEXT("Low"))) * 100, FVector(A[2], A[3], O.Number(TEXT("High"), 20)) * 100);
    TArray<FString> List;
    O.Param(TEXT("Keep")).ParseIntoArray(List, TEXT(";"));
    for (const FString& S : List) if (const TArray<double> K = NumbersOf(S); K.Num() == 4) Keep.Add(FBox2D(FVector2D(K[0], K[1]) * 100, FVector2D(K[2], K[3]) * 100));
}

float AObolonGuardZone::Off(const FVector& P) const
{
    if (P.Z < Area.Min.Z || P.Z > Area.Max.Z) return 1e6f;
    double Least = 1e12;
    for (const FBox2D& B : Keep) Least = FMath::Min(Least, B.ComputeSquaredDistanceToPoint(FVector2D(P)));
    return float(FMath::Sqrt(Least));
}

bool AObolonGuardZone::Keeps(const FVector& P) const { return Off(P) <= 0; }

// Что изменило бы сетку: двери, помещение. Двери — сами акторы, а не имена: после загрузки сохранения они новые, и старых охрана уже не откроет.
uint32 AObolonGuardZone::Sign() const
{
    uint32 H = 17;
    if (const auto* Rooms = UObolonInteriorSubsystem::Get(this)) H = HashCombine(H, uint32(Interior.IsNone() || Rooms->IsReady(Interior)));
    int32 N = 0;
    for (TActorIterator<AObolonDoor> It(GetWorld()); It; ++It)
        if (Area.ExpandBy(200).IsInsideXY(It->GetActorLocation())) { ++N; H = HashCombine(H, HashCombine(It->GetUniqueID(), uint32(FObolonWalkGrid::CanPass(**It)))); }
    return HashCombine(H, N);
}

void AObolonGuardZone::Tick(float Dt)
{
    Super::Tick(Dt);
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const AObolonCity* City = AObolonCity::Get(this);
    if (!IsEnabled() || !PC || !PC->GetPawn() || (City && City->IsHolding())) return;
    const float Far = float(FMath::Sqrt(Area.ComputeSquaredDistanceToPoint(PC->GetPawn()->GetActorLocation())));
    // Помещение внутри нужно раньше, чем подойдёт игрок: охранник там уже ходит.
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (Rooms && !Interior.IsNone() && Far < 4500) Rooms->Request(Interior);
    if (bBuilding)
    {
        if (!Next.Step(.0012)) return;
        bBuilding = false;
        if (Next.Num() > 40)
        {
            Grid = MoveTemp(Next);
            ++Builds;
            UE_LOG(LogTemp, Display, TEXT("ObolonGuard: %s grid %d places, %d doors"), *ZoneID.ToString(), Grid.Num(), Grid.GetDoors().Num());
        }
        else Signed = 0; // земля ещё не готова: попробовать снова
        Next = FObolonWalkGrid();
        return;
    }
    if ((Wait -= Dt) > 0) return;
    Wait = 1.5f;
    if (Far > 10000 || Guards.IsEmpty()) return;
    const uint32 Now = Sign();
    if (Now == Signed && Grid.IsReady()) return;
    Signed = Now;
    TArray<FVector> Seeds;
    for (const auto& G : Guards) if (G.IsValid()) for (const auto& S : G->GetRoute()) Seeds.Add(S.At);
    Next.Start(GetWorld(), Area, Seeds);
    bBuilding = true;
}

// ---------------------------------------------------------------- Охранник

AObolonGuard::AObolonGuard()
{
    AIControllerClass = AObolonGuardBrain::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    GetCapsuleComponent()->InitCapsuleSize(27, 88);
    WalkSpeed = 150;
    // Своей камеры, прицела на предметы и кругового меню у него нет.
    Camera->SetAutoActivate(false);
    CameraArm->PrimaryComponentTick.bStartWithTickEnabled = false;
    Stealth->PrimaryComponentTick.bStartWithTickEnabled = false;
    Wheel->PrimaryComponentTick.bStartWithTickEnabled = false;
    GetCharacterMovement()->MaxAcceleration = 900;
    GetCharacterMovement()->BrakingDecelerationWalking = 900;
}

void AObolonGuard::Setup(const FObolonCellObject& O)
{
    GuardID = O.ObjectId;
    ZoneID = FName(*O.Param(TEXT("Zone")));
    WeaponID = FName(*O.Param(TEXT("Weapon"), TEXT("Makarov")));
    Gear = NamesOf(O.Param(TEXT("Gear")));
    First = int32(O.Number(TEXT("Start")));
    TArray<FString> List;
    O.Param(TEXT("Route")).ParseIntoArray(List, TEXT(";"));
    for (const FString& S : List) if (const TArray<double> N = NumbersOf(S); N.Num() >= 3) Route.Add({FVector(N[0], N[1], N[2]) * 100, N.Num() > 3 ? float(N[3]) : 2.f});
    if (Route.IsEmpty()) Route.Add({O.Transform.GetLocation(), 5});
    First = FMath::Clamp(First, 0, Route.Num() - 1);
    Arsenal->StartWeapons.Reset();
    if (UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(WeaponID)) Arsenal->StartWeapons.Add(W);
}

UObolonInventory* AObolonGuard::Bag() const { return Arsenal->GetBag(); }
AObolonGuardBrain* AObolonGuard::GetBrain() const { return Cast<AObolonGuardBrain>(GetController()); }

void AObolonGuard::BeginPlay()
{
    Super::BeginPlay();
    GetCharacterMovement()->DisableMovement(); // земля города достраивается после появления объектов
    Interaction->SetComponentTickEnabled(false);
    for (const FName Id : Gear) if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(Id)) Equipment->Wear(FObolonGearItem::Make(A));
    Combat->OnDamaged.AddDynamic(this, &AObolonGuard::Hurt);
    Arsenal->Stow(TEXT("Calm"), true);
    if (Left < Stats->MaxHealth) { FObolonStatsState S = Stats->GetState(); S.Health = FMath::Max(1.f, Left); Stats->SetState(S); }
    Zone = AObolonGuardZone::Find(this, ZoneID);
    // Пока спит, его нет: ни вида, ни тела. Иначе невидимка держал бы ворота.
    SetActorHiddenInGame(true);
    if (!bWasDead) { SetActorEnableCollision(false); return; }
    // Погиб в прошлый раз: лежит там, где упал. Оружие он выронил тогда же.
    SetActorLocation(Fallen + FVector(0, 0, 90));
    bWasDead = false;
    Bag()->SetArms({}, {}, {});
    Stats->Damage(Stats->MaxHealth * 10);
}

void AObolonGuard::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) All->Forget(this);
    Super::EndPlay(Reason);
}

void AObolonGuard::Wake(bool bOn)
{
    if (bOn == bAwake || bDying) return;
    if (bOn)
    {
        AObolonGuardZone* Z = Zone.Get();
        const int32 N = Z ? Z->GetGrid().Find(Route[First].At, 200, 160) : INDEX_NONE;
        if (N == INDEX_NONE) return;
        SetActorLocation(Z->GetGrid().At(N) + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3), false, nullptr, ETeleportType::TeleportPhysics);
        ResetView();
    }
    bAwake = bOn;
    SetActorHiddenInGame(!bOn);
    SetActorEnableCollision(bOn);
    if (bOn) GetCharacterMovement()->SetMovementMode(MOVE_Walking); else GetCharacterMovement()->DisableMovement();
}

void AObolonGuard::Recall()
{
    if (bDying) return;
    if (AObolonGuardBrain* B = GetBrain()) B->Reset();
    Wake(false); // проснётся уже на посту
}

void AObolonGuard::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonGuardSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    Left = S.Health;
    Fallen = S.Feet;
    bHurt = true;
    if (!HasActorBegunPlay()) { bWasDead = S.bDead; return; }
    if (S.bDead && !bDying)
    {
        SetActorLocation(S.Feet + FVector(0, 0, 90));
        Bag()->SetArms({}, {}, {});
        Stats->Damage(Stats->MaxHealth * 10);
    }
    else if (!S.bDead && !bDying) { FObolonStatsState Now = Stats->GetState(); Now.Health = FMath::Max(1.f, S.Health); Stats->SetState(Now); }
}

bool AObolonGuard::NeedsRespawn(const FObolonCellObjectState& Saved) const
{
    FObolonGuardSaveState S;
    return bDying && (!ObolonState::Unpack(Saved, S) || !S.bDead);
}

void AObolonGuard::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bHurt) return;
    FObolonGuardSaveState S;
    S.GuardID = GuardID;
    S.bDead = bDying;
    S.Health = Stats->GetHealth();
    S.Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    S.Yaw = GetActorRotation().Yaw;
    ObolonState::Pack(S, Saved);
}

void AObolonGuard::GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const { Location = GetPawnViewLocation(); Rotation = GetViewRotation(); }

void AObolonGuard::GetLookRay(FVector& From, FVector& Dir) const
{
    From = GetPawnViewLocation();
    Dir = bAims ? (AimAt - From).GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector()) : GetViewRotation().Vector();
}

// Охрана друг друга не высматривает: лучи тратятся только на игрока.
UAISense_Sight::EVisibilityResult AObolonGuard::CanBeSeenFrom(const FCanBeSeenFromContext&, FVector&, int32& Checks, int32& Async, float& Strength, int32*, const FOnPendingVisibilityQueryProcessedDelegate*)
{
    Checks = Async = 0;
    Strength = 0;
    return UAISense_Sight::EVisibilityResult::NotVisible;
}

void AObolonGuard::FellOutOfWorld(const UDamageType& Type) { if (bAwake) { Wake(false); return; } }

void AObolonGuard::Hurt(const FObolonDamageReport& R)
{
    bHurt = true;
    if (AObolonGuardBrain* B = GetBrain()) B->Struck(R);
}

void AObolonGuard::Die()
{
    if (bDying) return;
    bHurt = true;
    bAims = false;
    SetActorHiddenInGame(false);
    if (AObolonGuardBrain* B = GetBrain()) B->Quit();
    // Оружие падает рядом: это тот же экземпляр, второго не появляется.
    Arsenal->Unstow(TEXT("Calm"));
    const TArray<FObolonSlot> Had = Arsenal->GetSlots();
    Super::Die();
    for (const FObolonSlot& S : Had)
        if (FObolonWeaponInstance Item; Arsenal->TakeInstance(S.Item.InstanceID, Item)) AObolonPickup::Drop(this, Item);
    if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) All->Forget(this);
    // Тело никому не мешает пройти и пулю не ловит капсулой.
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AObolonGuard::AfterDeath()
{
    if (AController* C = GetController()) { C->UnPossess(); C->Destroy(); }
    // Улёгся — физика тела больше не считается.
    FTimerHandle Later;
    GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, [this]
    {
        if (GetFigure()) GetFigure()->SetComponentTickEnabled(false);
        SetActorTickEnabled(false);
    }), 7, false);
}

// ---------------------------------------------------------------- Голова

AObolonGuardBrain::AObolonGuardBrain()
{
    PrimaryActorTick.bCanEverTick = true;
    bSetControlRotationFromPawnOrientation = false;
    auto* Senses = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
    SetPerceptionComponent(*Senses);
    auto* Eyes = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("Sight"));
    Eyes->SightRadius = SightRange;
    Eyes->LoseSightRadius = SightRange + 600;
    Eyes->PeripheralVisionAngleDegrees = SightAngle;
    Eyes->DetectionByAffiliation.bDetectEnemies = Eyes->DetectionByAffiliation.bDetectFriendlies = Eyes->DetectionByAffiliation.bDetectNeutrals = true;
    Eyes->SetMaxAge(3);
    auto* Ears = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("Hearing"));
    Ears->HearingRange = 10000; // громкость ужимает её до дальности шума: ObolonNoise::Make
    Ears->DetectionByAffiliation = Eyes->DetectionByAffiliation;
    Ears->SetMaxAge(3);
    Senses->ConfigureSense(*Eyes);
    Senses->ConfigureSense(*Ears);
    Senses->SetDominantSense(UAISense_Sight::StaticClass());
}

/**
 * Дерево одно на всех и собирается кодом: ветви сверху вниз — от срочного к обычному, условие каждой — режим на доске.
 *   Укрыться от гранаты | Бой: стрелять, потом идти к последнему месту | Предупредить | Обыскать | Проверить шум | Обход
 */
UBehaviorTree* AObolonGuardBrain::GetTree()
{
    static TWeakObjectPtr<UBehaviorTree> Made;
    if (Made.IsValid()) return Made.Get();
    UBehaviorTree* T = NewObject<UBehaviorTree>(GetTransientPackage(), TEXT("BT_ObolonGuard"));
    T->AddToRoot();
    auto* Board = NewObject<UBlackboardData>(T, TEXT("BB_ObolonGuard"));
    auto Key = [Board](const TCHAR* Name, UBlackboardKeyType* Type) { FBlackboardEntry E; E.EntryName = Name; E.KeyType = Type; Board->Keys.Add(E); };
    Key(TEXT("Mode"), NewObject<UBlackboardKeyType_Int>(Board));
    Key(TEXT("Goal"), NewObject<UBlackboardKeyType_Vector>(Board));
    Key(TEXT("Interest"), NewObject<UBlackboardKeyType_Vector>(Board));
    T->BlackboardAsset = Board;
    auto* Root = NewObject<UBTComposite_Selector>(T);
    T->RootNode = Root;
    auto Branch = [T, Root](EObolonGuardMode Mode, std::initializer_list<EAct> Acts, int32 MoveAfter)
    {
        auto* S = NewObject<UBTComposite_Sequence>(T);
        FBTCompositeChild C;
        C.ChildComposite = S;
        auto* When = NewObject<UObolonGuardBranch>(T);
        When->Set(Mode);
        C.Decorators.Add(When);
        Root->Children.Add(C);
        int32 I = 0;
        for (const EAct A : Acts)
        {
            auto* Task = NewObject<UObolonGuardTask>(T);
            Task->Set(A);
            FBTCompositeChild Leaf;
            Leaf.ChildTask = Task;
            S->Children.Add(Leaf);
            if (I++ != MoveAfter) continue;
            FBTCompositeChild Walk;
            Walk.ChildTask = NewObject<UObolonGuardMove>(T);
            S->Children.Add(Walk);
        }
    };
    Branch(EObolonGuardMode::Evade, {EAct::Hide}, 0);
    Branch(EObolonGuardMode::Fight, {EAct::Fight, EAct::Follow}, 1);
    Branch(EObolonGuardMode::Warn, {EAct::Warn}, -1);
    Branch(EObolonGuardMode::Search, {EAct::NextPlace, EAct::LookAround}, 0);
    Branch(EObolonGuardMode::Curious, {EAct::Turn, EAct::GoSee, EAct::LookAround}, 1);
    Branch(EObolonGuardMode::Patrol, {EAct::NextStop, EAct::Pause}, 0);
    Made = T;
    return T;
}

void AObolonGuardBrain::OnPossess(APawn* Who)
{
    Super::OnPossess(Who);
    Me = Cast<AObolonGuard>(Who);
    if (!Me) return;
    Me->Arsenal->DamageScale = DamageScale;
    Stop = Me->First;
    Facing = Who->GetActorRotation();
    LookYaw = Facing.Yaw;
    GetPerceptionComponent()->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AObolonGuardBrain::Perceived);
    RunBehaviorTree(GetTree());
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this] { if (Me && Me->GetZone()) Me->GetZone()->Join(Me); }));
}

void AObolonGuardBrain::OnUnPossess() { Quit(); Super::OnUnPossess(); }

void AObolonGuardBrain::Quit()
{
    if (BrainComponent) BrainComponent->StopLogic(TEXT("Quit"));
    StopMovement();
    Me = nullptr;
}

void AObolonGuardBrain::Reset()
{
    Super::Reset();
    StopMovement();
    if (Me) Me->Arsenal->SetTrigger(false);
    Awareness = Wary = Lost = Told = Bored = 0;
    bHostile = bSees = bReason = false;
    Known.Reset();
    Heard = 0;
    if (Me) Stop = Me->First;
    GetPerceptionComponent()->ForgetAll();
    SetMode(EObolonGuardMode::Patrol);
}

EObolonAlert AObolonGuardBrain::GetAlert() const
{
    switch (Mode)
    {
    case EObolonGuardMode::Patrol: return Awareness > 25 ? EObolonAlert::Curious : EObolonAlert::Calm;
    case EObolonGuardMode::Curious: return EObolonAlert::Curious;
    case EObolonGuardMode::Search: case EObolonGuardMode::Evade: return EObolonAlert::Searching;
    default: return EObolonAlert::Alarmed;
    }
}

void AObolonGuardBrain::SetMode(EObolonGuardMode To)
{
    if (Mode != To) ModeTime = 0;
    const bool bArmed = To == EObolonGuardMode::Fight || To == EObolonGuardMode::Warn || (To == EObolonGuardMode::Search && (bHostile || bReason));
    Mode = To;
    if (UBlackboardComponent* B = GetBlackboardComponent()) { B->SetValueAsVector(TEXT("Interest"), Interest); B->SetValueAsInt(TEXT("Mode"), int32(To)); }
    if (!Me) return;
    Me->WalkSpeed = To == EObolonGuardMode::Patrol ? (Wary > 0 ? 200 : 150) : To == EObolonGuardMode::Curious ? 210 : To == EObolonGuardMode::Warn ? 200 : To == EObolonGuardMode::Search ? 300 : 430;
    // Спокойный ходит с убранным оружием, встревоженный достаёт.
    if (bArmed) Me->Arsenal->Unstow(TEXT("Calm")); else Me->Arsenal->Stow(TEXT("Calm"));
    if (To != EObolonGuardMode::Fight) { Me->bAims = false; Me->Arsenal->SetAim(false); Me->Arsenal->SetTrigger(false); }
}

void AObolonGuardBrain::SetGoal(const FVector& At)
{
    Goal = At;
    if (UBlackboardComponent* B = GetBlackboardComponent()) B->SetValueAsVector(TEXT("Goal"), At);
}

// Короткие оклики. Их слышно рядом: издалека строка на экране выдала бы охранника за стеной.
void AObolonGuardBrain::Say(const TCHAR* Text)
{
    const double Now = GetWorld()->GetTimeSeconds();
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (Now - SaidAt < 3 || !P || !P->GetPawn() || !Me || FVector::Dist(P->GetPawn()->GetActorLocation(), Me->GetActorLocation()) > 2800) return;
    SaidAt = Now;
    P->Say(FText::FromString(FString(TEXT("Охранник: «")) + Text + TEXT("»")));
}

// Зовёт своих. Услышавшие узнают то место, которое он помнит, а не то, где игрок на самом деле.
void AObolonGuardBrain::Shout() { if (Me) ObolonNoise::Make(Me, Me->GetActorLocation(), 80, TEXT("Shout")); }

void AObolonGuardBrain::Perceived(AActor* Actor, FAIStimulus S)
{
    if (!Me || !S.WasSuccessfullySensed() || S.Type != UAISense::GetSenseID<UAISense_Hearing>()) return; // зрение читается в Look: там важна сила, а не событие
    Hear(S.StimulusLocation, FMath::Pow(FMath::Max(0.f, S.Strength) * 1000, 1 / 1.35f), S.Tag, Actor);
}

void AObolonGuardBrain::Hear(const FVector& At, float Loud, FName Tag, AActor* By)
{
    if (!Me || !Me->IsAwake() || By == Me || !AObolonGuardZone::IsEnabled() || Me->Effects->IsStunned()) return;
    const AObolonGuard* Mate = Cast<AObolonGuard>(By);
    const AObolonGuardZone* Zone = Me->GetZone();
    if (!Zone || (Mate && Tag != TEXT("Shout") && Tag != TEXT("Shot"))) return;
    // Стены глушат, встревоженный слушает внимательнее.
    const FVector Ear = Me->GetPawnViewLocation();
    const bool bOpen = ObolonCombat::IsClear(GetWorld(), Ear, At + FVector(0, 0, 40), Me, By);
    const float Range = ObolonNoise::RangeOf(Loud) * (bOpen ? 1 : .55f) * (Mode != EObolonGuardMode::Patrol || Wary > 0 ? 1.25f : 1);
    const float Off = float(FVector::Dist(Ear, At));
    if (Off > Range) return;
    const float Score = Loud * (.4f + .6f * (1 - Off / Range));
    ++Noises;
    if (Mode == EObolonGuardMode::Fight && bSees) return;
    if (Mate)
    {
        const AObolonGuardBrain* Other = Mate->GetBrain();
        if (!Other || (Tag == TEXT("Shot") && !Other->bHostile)) return;
        Interest = Other->Interest;
        bHostile |= Other->bHostile;
        bReason = true;
        Awareness = FMath::Max(Awareness, 72.f);
        if (Mode != EObolonGuardMode::Fight) SetMode(EObolonGuardMode::Search);
        return;
    }
    const bool bStep = Tag == TEXT("Step");
    // Шаги прохожего за забором никого не касаются.
    if (bStep && Zone->Off(At) > 200 && !bHostile) return;
    if (Score < (bStep ? 16.f : 10.f)) return;
    // Место шума он представляет себе с ошибкой: чем дальше, тем больше.
    Interest = At + FVector(FMath::VRand().GetSafeNormal2D()) * FMath::Min(350.f, Off * .12f);
    Awareness = FMath::Min(FMath::Max(Awareness, 30.f) + Score * .25f, 85.f);
    const double Now = GetWorld()->GetTimeSeconds();
    Heard = Now - HeardAt < 25 ? Heard + 1 : 1;
    HeardAt = Now;
    const bool bShot = Tag == TEXT("Shot") || Loud >= 95;
    if (bShot && Tag != TEXT("Alarm")) bReason = true;
    if (Mode == EObolonGuardMode::Fight || Mode == EObolonGuardMode::Warn || Mode == EObolonGuardMode::Evade) return;
    if (bShot || (!bStep && Heard >= 4) || Mode == EObolonGuardMode::Search)
    {
        if (Mode != EObolonGuardMode::Search) Say(TEXT("Что там? Проверяю!"));
        Places = 0;
        ModeTime = 0;
        SetMode(EObolonGuardMode::Search);
        return;
    }
    if (Mode != EObolonGuardMode::Curious) Say(TEXT("Кто здесь?"));
    // Новый шум во время проверки — идёт к нему.
    if (Mode == EObolonGuardMode::Curious) SetMode(EObolonGuardMode::Patrol);
    SetMode(EObolonGuardMode::Curious);
}

void AObolonGuardBrain::Struck(const FObolonDamageReport& R)
{
    if (!Me || !AObolonGuardZone::IsEnabled()) return;
    const AActor* By = R.By.Get();
    if (R.Kind == EObolonDamageKind::Bleeding || R.Kind == EObolonDamageKind::Fall || Cast<AObolonGuard>(By)) return;
    bHostile = bReason = true;
    Awareness = 100;
    // Видит — отвечает. Не видит — знает только сторону, откуда прилетело.
    if (!bSees) Interest = Me->GetActorLocation() - R.Direction.GetSafeNormal2D() * 900;
    SetMode(bSees ? EObolonGuardMode::Fight : EObolonGuardMode::Search);
    Places = 0;
    Shout();
}

float AObolonGuardBrain::Suspect(const AObolonCharacter& P, float& Cap) const
{
    Cap = 100;
    const AObolonGuardZone* Zone = Me->GetZone();
    const EObolonArmsState Arms = P.Stealth->GetArms();
    const FVector To = Me->GetActorLocation() - P.GetActorLocation();
    if (bHostile) return 1.6f;
    if (Arms == EObolonArmsState::Firing || Arms == EObolonArmsState::Melee) return To.Size() < 3000 ? 1.4f : .6f;
    if (Arms == EObolonArmsState::Aiming && (P.GetViewRotation().Vector() | To.GetSafeNormal()) > .97) return 1.4f;
    const float Off = Zone ? Zone->Off(P.GetActorLocation()) : 1e6f;
    if (Off <= 0) return Arms >= EObolonArmsState::InHands ? 1.25f : 1;
    // Снаружи: крадётся у забора или идёт с оружием в руках — присматривает, но не поднимает тревогу.
    Cap = 45;
    if (Bored > 0) return 0;
    if (Off < 700 && P.bIsCrouched) return .5f;
    if (Off < 1500 && Arms >= EObolonArmsState::InHands) return .4f;
    return 0;
}

void AObolonGuardBrain::Look(float Dt, AObolonCharacter* P)
{
    const bool bWas = bSees;
    bSees = false;
    float Strength = 0;
    if (P && !P->Stats->IsDead() && !Me->Effects->IsStunned())
    {
        FActorPerceptionBlueprintInfo Info;
        GetPerceptionComponent()->GetActorsPerception(P, Info);
        for (const FAIStimulus& S : Info.LastSensedStimuli)
            if (S.Type == UAISense::GetSenseID<UAISense_Sight>() && S.IsActive() && S.GetAge() < .6f) { bSees = true; Strength = S.Strength; }
    }
    float Cap = 100;
    const float Odd = bSees ? Suspect(*P, Cap) : 0;
    if (bSees && Odd > 0)
    {
        const FVector To = P->GetActorLocation() - Me->GetActorLocation();
        const float Off = float(To.Size());
        const float Near = Off < 400 ? 3 : FMath::GetMappedRangeValueClamped(FVector2f(400, SightRange), FVector2f(2.2f, .22f), Off);
        const float Side = float(Me->GetActorForwardVector() | To.GetSafeNormal()) > .8f ? 1 : .55f;
        const float Rise = 62 * Strength * Near * Side * Odd * (Wary > 0 ? 1.3f : 1) * Dt;
        if (Awareness < Cap) Awareness = FMath::Min(Cap, Awareness + Rise);
        if (Awareness > 30 || bHostile) { Interest = P->GetActorLocation(); Lost = 0; }
        return;
    }
    Lost += Dt;
    if (bWas && Mode == EObolonGuardMode::Fight) Say(TEXT("Ушёл! Ищите!"));
    if (Mode == EObolonGuardMode::Patrol || Mode == EObolonGuardMode::Curious) Awareness = FMath::Max(0.f, Awareness - (Mode == EObolonGuardMode::Patrol ? 11 : 3) * Dt);
}

void AObolonGuardBrain::FindBodies()
{
    if (Mode == EObolonGuardMode::Fight || !Me->GetZone()) return;
    const FVector Eye = Me->GetPawnViewLocation();
    for (const auto& W : Me->GetZone()->GetGuards())
    {
        const AObolonGuard* G = W.Get();
        if (!G || !G->IsDead() || Known.Contains(G)) continue;
        FTransform At;
        const FVector Body = G->GetFigure() && G->GetFigure()->FindBone(TEXT("pelvis"), At) ? At.GetLocation() : G->GetActorLocation();
        const FVector To = Body - Eye;
        if (To.Size() > 1800 || (Me->GetActorForwardVector() | To.GetSafeNormal()) < .45 || !ObolonCombat::IsClear(GetWorld(), Eye, Body + FVector(0, 0, 15), Me, G)) continue;
        Known.Add(G);
        Interest = Body;
        bReason = true;
        Awareness = FMath::Max(Awareness, 80.f);
        Places = 0;
        Say(TEXT("Наш лежит! Все сюда!"));
        SetMode(EObolonGuardMode::Search);
        Shout();
        return;
    }
}

// Присмотрелся и возвращается к делу. Человек на месте, но за забором и ничего не делает: стоять над ним всю смену незачем.
void AObolonGuardBrain::Dismiss()
{
    if (bSees) Bored = 40;
    Say(bSees ? TEXT("Иди своей дорогой.") : TEXT("Показалось."));
    Wary = 25;
    Awareness = FMath::Min(Awareness, 15.f);
    SetMode(EObolonGuardMode::Patrol);
}

// На пути закрытая, но не запертая дверь: открывает её, ждёт, пока створка отойдёт, а пройдя — закрывает за собой.
void AObolonGuardBrain::OpenDoors()
{
    Back = FVector::ZeroVector;
    if (!Me->GetZone()) return;
    const FVector P = Me->GetActorLocation();
    UPathFollowingComponent* Feet = GetPathFollowingComponent();
    const bool bPaused = Feet->GetStatus() == EPathFollowingStatus::Paused, bGoes = bPaused || Feet->GetStatus() == EPathFollowingStatus::Moving;
    if (AObolonDoor* D = Opened.Get(); D && GetWorld()->GetTimeSeconds() - OpenedAt > 3 && FVector::Dist2D(D->GetActorLocation(), P) > 260) { if (Mode == EObolonGuardMode::Patrol) D->Shut(); Opened = nullptr; }
    const FVector Way = bGoes ? Feet->GetCurrentDirection().GetSafeNormal2D() : FVector::ZeroVector, Ahead = Way * 230;
    bool bWait = false;
    for (const auto& W : Me->GetZone()->GetGrid().GetDoors())
    {
        AObolonDoor* D = W.Get();
        if (!D || D->GetState() == EObolonDoorState::Open || !FObolonWalkGrid::CanPass(*D) || FMath::Abs(D->GetActorLocation().Z - P.Z) > 160) continue;
        // Мерить надо до створки: у широких ворот петля в двух с половиной метрах от другого края.
        const FBox Leaf = D->GetLeafBounds();
        const FVector2D On = FBox2D(FVector2D(Leaf.Min), FVector2D(Leaf.Max)).GetClosestPointTo(FVector2D(P));
        const double Off = FVector2D::Distance(On, FVector2D(P));
        if (Off > 230) continue;
        const bool bAhead = bGoes && FMath::LineBoxIntersection(Leaf.ExpandBy(25), P, P + Ahead, Ahead);
        if (bAhead && D->GetState() == EObolonDoorState::Closed)
        {
            D->OpenFor(Me);
            Opened = D;
            OpenedAt = GetWorld()->GetTimeSeconds();
        }
        bWait |= bAhead;
        // Стоит вплотную к створке: отступить, иначе она упрётся в него и пойдёт обратно — и так без конца.
        if (Off < 105 && D->GetState() != EObolonDoorState::Closed) Back = Off > 5 ? FVector(FVector2D(P) - On, 0).GetSafeNormal() : -Way;
    }
    if (bWait && !bPaused) PauseMove(GetCurrentMoveRequestID());
    else if (!bWait && bPaused) ResumeMove(GetCurrentMoveRequestID());
}

void AObolonGuardBrain::Think(float Dt)
{
    const AController* PC = GetWorld()->GetFirstPlayerController();
    AObolonCharacter* Player = PC ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr;
    ModeTime += Dt;
    Wary = FMath::Max(0.f, Wary - Dt);
    Bored = FMath::Max(0.f, Bored - Dt);
    Look(Dt, Player);
    if ((BodyLag -= Dt) < 0) { BodyLag = .7f; FindBodies(); }
    OpenDoors();
    const AObolonGuardZone* Zone = Me->GetZone();
    // Граната под ногами важнее всего.
    if (Mode != EObolonGuardMode::Evade)
        for (TActorIterator<AObolonThrown> It(GetWorld()); It; ++It)
            if (It->IsDanger() && FVector::Dist(It->GetActorLocation(), Me->GetActorLocation()) < It->GetRadius() + 120 && ObolonCombat::IsClear(GetWorld(), Me->GetPawnViewLocation(), It->GetActorLocation() + FVector(0, 0, 12), Me, *It))
            {
                Interest = It->GetActorLocation();
                bReason = true;
                Awareness = FMath::Max(Awareness, 85.f);
                Say(TEXT("Граната!"));
                SetMode(EObolonGuardMode::Evade);
                return;
            }
    switch (Mode)
    {
    case EObolonGuardMode::Patrol:
    case EObolonGuardMode::Curious:
        if (Awareness >= 100 && bSees) { Told = 0; Say(TEXT("Стой! Здесь закрытая территория. Уходи.")); SetMode(bHostile ? EObolonGuardMode::Fight : EObolonGuardMode::Warn); Shout(); }
        else if (Awareness >= 65 && !bSees) { Places = 0; SetMode(EObolonGuardMode::Search); }
        else if (Awareness >= 38 && bSees && Mode == EObolonGuardMode::Patrol) { Say(TEXT("Кто там?")); SetMode(EObolonGuardMode::Curious); }
        else if (Mode == EObolonGuardMode::Curious && ModeTime > 24) Dismiss(); // не дойти, а смотреть уже не на что
        break;
    case EObolonGuardMode::Search:
        if (bSees && Awareness >= 95 && Player) { Told = 0; if (!bHostile) Say(TEXT("Вот ты где. Уходи отсюда!")); SetMode(bHostile ? EObolonGuardMode::Fight : EObolonGuardMode::Warn); Shout(); }
        else if (ModeTime > SearchTime && !bSees)
        {
            Say(TEXT("Никого. Показалось."));
            Wary = 45;
            Awareness = 15;
            bReason = false;
            Heard = 0;
            SetMode(EObolonGuardMode::Patrol);
        }
        break;
    case EObolonGuardMode::Warn:
    {
        const EObolonArmsState Arms = Player && bSees ? Player->Stealth->GetArms() : EObolonArmsState::Away;
        const bool bIn = Player && Zone && Zone->Keeps(Player->GetActorLocation());
        // Гость уходит — время не идёт. Стоит или идёт вглубь — терпение кончается, с оружием в руках быстрее.
        if (bSees && bIn) Told += Dt * (Arms >= EObolonArmsState::InHands ? 1.6f : 1);
        if (bSees && Arms == EObolonArmsState::Aiming && Player && (Player->GetViewRotation().Vector() | (Me->GetPawnViewLocation() - Player->GetPawnViewLocation()).GetSafeNormal()) > .97) Told += Dt * 3;
        if (Arms == EObolonArmsState::Firing || Arms == EObolonArmsState::Melee) Told = Patience;
        if (Told > Patience * .5f && Told - Dt * 2 < Patience * .5f) Say(TEXT("Последний раз говорю: уходи!"));
        if (Told >= Patience) { bHostile = true; Say(TEXT("Сам напросился!")); SetMode(EObolonGuardMode::Fight); Shout(); }
        else if (!bSees && Lost > 2.5f) { Places = 0; SetMode(EObolonGuardMode::Search); }
        else if (!bIn && ModeTime > 4) { Awareness = 30; Wary = 45; Say(TEXT("Вот и иди.")); SetMode(EObolonGuardMode::Patrol); }
        break;
    }
    case EObolonGuardMode::Fight:
        if (!Player || Player->Stats->IsDead()) { bHostile = false; Awareness = 20; Wary = 45; SetMode(EObolonGuardMode::Patrol); }
        else if (Lost > 7) { Places = 0; SetMode(EObolonGuardMode::Search); }
        break;
    case EObolonGuardMode::Evade:
        if (ModeTime > 3.6f) { Places = 1; SetMode(bHostile && bSees ? EObolonGuardMode::Fight : EObolonGuardMode::Search); }
        break;
    }
}

void AObolonGuardBrain::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!Me) return;
    Since += Dt;
    if (Since >= .12f)
    {
        const float Step = FMath::Min(Since, .5f);
        Since = 0;
        AObolonGuardZone* Zone = Me->GetZone();
        const APlayerController* PC = GetWorld()->GetFirstPlayerController();
        const APawn* P = PC ? PC->GetPawn() : nullptr;
        const double Off = P ? FVector::Dist(P->GetActorLocation(), Me->IsAwake() ? Me->GetActorLocation() : Me->GetRoute()[Me->First].At) : 1e9;
        // Спит, пока игрок далеко: ни движения, ни позы, ни лучей.
        Me->Wake(Zone && AObolonGuardZone::IsEnabled() && Zone->IsReady() && Off < (Me->IsAwake() ? 11000 : 9500));
        auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
        if (Me->IsAwake() && AObolonGuardZone::IsEnabled()) { Think(Step); if (All) All->Report(Me, Awareness, GetAlert()); }
        else if (All) All->Forget(Me);
    }
    if (!Back.IsZero() && Me->IsAwake()) Me->AddMovementInput(Back, .8f);
    if (Mode == EObolonGuardMode::Fight && Me->IsAwake()) Shoot(Dt);
}

// Поворачивается, как человек, а не мгновенно.
void AObolonGuardBrain::UpdateControlRotation(float Dt, bool bUpdatePawn)
{
    if (!Me || !Me->IsAwake()) return;
    const FVector Eye = Me->GetPawnViewLocation(), V = Me->GetVelocity();
    FRotator To(0, LookYaw, 0);
    const bool bTarget = (Mode == EObolonGuardMode::Fight || Mode == EObolonGuardMode::Warn) && (bSees || Lost < 1.5f);
    if (bTarget) To = (Interest + FVector(0, 0, 30) - Eye).Rotation();
    else if (V.SizeSquared2D() > 900 && Back.IsZero()) { To.Yaw = V.Rotation().Yaw; LookYaw = To.Yaw; }
    const float Rate = bTarget ? 320 : V.SizeSquared2D() > 900 ? 260 : 130;
    Facing.Yaw = FMath::FixedTurn(FRotator::ClampAxis(Facing.Yaw), FRotator::ClampAxis(To.Yaw), Rate * Dt);
    Facing.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(Facing.Pitch), FMath::Clamp(FRotator::NormalizeAxis(To.Pitch), -60., 60.), Dt, 6);
    SetControlRotation(Facing);
    if (bUpdatePawn) Me->FaceRotation(Facing, Dt);
}

// Стреляет очередями и с ошибкой: чем дольше видит цель, тем точнее.
void AObolonGuardBrain::Shoot(float Dt)
{
    UObolonArsenal* A = Me->Arsenal;
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const AObolonCharacter* P = PC ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr;
    const UObolonWeapon* W = A->GetWeapon();
    const bool bCan = bSees && P && !P->Stats->IsDead() && W && !Me->Effects->IsStunned();
    Me->bAims = bCan;
    if (!bCan) { A->SetTrigger(false); A->SetAim(false); Gap = FMath::Max(Gap, .55f); return; }
    Interest = P->GetActorLocation();
    const double Off = FVector::Dist(Me->GetPawnViewLocation(), P->GetChest());
    if (W->IsMelee())
    {
        Me->AimAt = P->GetChest();
        if (Off < 150 && (Gap -= Dt) <= 0) { Me->Melee->Strike(FMath::FRand() < .25f); Gap = FMath::FRandRange(.7f, 1.3f); }
        return;
    }
    if ((Lag -= Dt) <= 0)
    {
        Lag = FMath::FRandRange(.25f, .5f);
        const float Miss = FMath::Lerp(7.f, 3.f, FMath::Min(1.f, ModeTime / 7)) * (P->GetVelocity().Size2D() > 400 ? 1.5f : 1); // градусы
        Error = FMath::VRand() * Off * FMath::Tan(FMath::DegreesToRadians(Miss)) * FMath::FRandRange(.2f, 1.f);
    }
    Me->AimAt = FMath::VInterpTo(Me->AimAt.IsZero() ? P->GetChest() : Me->AimAt, P->GetChest() + Error, Dt, 9);
    A->SetAim(true);
    if (A->GetAmmo() <= 0)
    {
        A->SetTrigger(false);
        // Запас у него свой: в игре на земле остаётся только магазин.
        if (A->GetReserve() <= 0) if (UObolonInventory* Bag = A->GetBag()) Bag->AddRounds(W->GetAmmoType(), W->MagazineSize * 2, 999);
        A->Reload();
        return;
    }
    const bool bOn = FMath::Abs(FMath::FindDeltaAngleDegrees(Me->GetActorRotation().Yaw, (P->GetActorLocation() - Me->GetActorLocation()).Rotation().Yaw)) < 14;
    if (!bOn || A->IsReloading() || A->GetEquipLeft() > 0) return;
    if ((Gap -= Dt) > 0) return;
    if (W->bAutomatic)
    {
        if (!A->IsTriggerDown()) { A->SetTrigger(true); Burst = FMath::FRandRange(.18f, .42f); }
        else if ((Burst -= Dt) <= 0) { A->SetTrigger(false); Gap = FMath::FRandRange(.6f, 1.2f); }
        return;
    }
    A->SetTrigger(true);
    A->SetTrigger(false);
    Gap = ++Shots % 3 ? FMath::FRandRange(.38f, .6f) : FMath::FRandRange(1.f, 1.7f);
}

// ---------------------------------------------------------------- Действия

void AObolonGuardBrain::Begin(EAct Act)
{
    if (!Me) return;
    AObolonGuardZone* Zone = Me->GetZone();
    switch (Act)
    {
    case EAct::NextStop: SetGoal(Me->GetRoute()[Stop].At); break;
    case EAct::Pause: ++Stops; Stop = (Stop + 1) % Me->GetRoute().Num(); break;
    case EAct::Turn: StopMovement(); LookYaw = (Interest - Me->GetActorLocation()).Rotation().Yaw; break;
    case EAct::GoSee:
    {
        // К человеку не вплотную: на его место не встать, и охранник топтался бы рядом без конца.
        const FVector To = (Interest - Me->GetActorLocation()) * FVector(1, 1, 0);
        SetGoal(bSees ? Interest - To.GetSafeNormal() * FMath::Min(To.Size(), 240.) : Interest);
        break;
    }
    case EAct::LookAround: LookYaw = Me->GetActorRotation().Yaw; break;
    case EAct::NextPlace:
    {
        // Сначала — где видел или слышал в последний раз, дальше — места вокруг.
        FVector At = Interest;
        if (Places++ > 0 && Zone) Zone->GetGrid().Around(Interest, 250, 1100, At);
        SetGoal(At);
        break;
    }
    case EAct::Warn: case EAct::Fight: StopMovement(); break;
    case EAct::Follow: SetGoal(Interest); break;
    case EAct::Hide:
    {
        const FVector From = Me->GetActorLocation(), Away = (From - Interest).GetSafeNormal2D();
        FVector Best = From + Away * 700, At;
        double Most = 0;
        for (int32 I = 0; I < 10 && Zone; ++I)
            if (Zone->GetGrid().Around(From + Away * 500, 0, 500, At))
                if (const double D = FVector::Dist2D(At, Interest) + (ObolonCombat::IsClear(GetWorld(), Interest + FVector(0, 0, 20), At + FVector(0, 0, 60), Me) ? 0 : 500); D > Most) { Most = D; Best = At; }
        SetGoal(Best);
        break;
    }
    }
}

bool AObolonGuardBrain::Run(EAct Act, float Dt, float T)
{
    if (!Me) return true;
    switch (Act)
    {
    case EAct::NextStop: case EAct::GoSee: case EAct::NextPlace: case EAct::Follow: return T > .12f;
    case EAct::Hide: return true;
    case EAct::Pause:
        // Стоит и оглядывается.
        LookYaw += FMath::Cos(T * .9f) * 38 * Dt;
        return T > Me->GetRoute()[(Stop + Me->GetRoute().Num() - 1) % Me->GetRoute().Num()].Wait;
    case EAct::Turn: LookYaw = (Interest - Me->GetActorLocation()).Rotation().Yaw; return T > 1.3f;
    case EAct::LookAround:
        LookYaw += FMath::Cos(T * 1.3f) * 85 * Dt;
        if (T < (Mode == EObolonGuardMode::Search ? 2.4f : 4.2f)) return false;
        if (Mode == EObolonGuardMode::Curious) Dismiss();
        return true;
    case EAct::Warn:
        // Держится в нескольких шагах и не выпускает из виду.
        if (const double Off = FVector::Dist2D(Interest, Me->GetActorLocation()); Off > 650 && GetMoveStatus() == EPathFollowingStatus::Idle) MoveToLocation(Interest, 450, false, false, false, false);
        else if (Off < 420) StopMovement();
        return false;
    case EAct::Fight:
    {
        if (!bSees) return Lost > 1.1f;
        const double Off = FVector::Dist2D(Interest, Me->GetActorLocation());
        const bool bClose = Me->Arsenal->GetWeapon() && Me->Arsenal->GetWeapon()->IsMelee();
        const double Want = bClose ? 110 : 1500;
        if (Off > Want * 1.2 && GetMoveStatus() == EPathFollowingStatus::Idle) MoveToLocation(Interest, float(Want * .8), false, false, false, false);
        else if (Off < Want) StopMovement();
        return false;
    }
    }
    return true;
}

void AObolonGuardBrain::End(EAct Act) { if (Act == EAct::Warn || Act == EAct::Fight) StopMovement(); }

// Запрос приходит без сетки движка (в городе её нет): путь по сетке зоны кладётся в обычный FNavigationPath, дальше его ведёт UPathFollowingComponent.
void AObolonGuardBrain::FindPathForMoveRequest(const FAIMoveRequest& Move, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const
{
    AObolonGuardZone* Zone = Me ? Me->GetZone() : nullptr;
    TArray<FVector> Points;
    if (!Zone || !Zone->GetGrid().FindPath(Query.StartLocation, Query.EndLocation, Points)) return;
    Super::FindPathForMoveRequest(Move, Query, OutPath);
    if (!OutPath.IsValid()) return;
    TArray<FNavPathPoint>& P = OutPath->GetPathPoints();
    P.Reset();
    for (const FVector& V : Points) P.Add(FNavPathPoint(V));
    OutPath->MarkReady();
}

// ---------------------------------------------------------------- Дерево

UObolonGuardBranch::UObolonGuardBranch()
{
    NodeName = TEXT("Guard mode");
    FlowAbortMode = EBTFlowAbortMode::Both;
    bAllowAbortNone = bAllowAbortLowerPri = bAllowAbortChildNodes = true;
    BlackboardKey.AddIntFilter(this, GET_MEMBER_NAME_CHECKED(UObolonGuardBranch, BlackboardKey));
    BlackboardKey.SelectedKeyName = TEXT("Mode");
}

bool UObolonGuardBranch::CalculateRawConditionValue(UBehaviorTreeComponent& Tree, uint8*) const
{
    const UBlackboardComponent* B = Tree.GetBlackboardComponent();
    return B && B->GetValueAsInt(TEXT("Mode")) == Wanted;
}

EBlackboardNotificationResult UObolonGuardBranch::OnBlackboardKeyValueChange(const UBlackboardComponent& Board, FBlackboard::FKey)
{
    auto* Tree = Cast<UBehaviorTreeComponent>(Board.GetBrainComponent());
    if (!Tree) return EBlackboardNotificationResult::RemoveObserver;
    ConditionalFlowAbort(*Tree, EBTDecoratorAbortRequest::ConditionResultChanged);
    return EBlackboardNotificationResult::ContinueObserving;
}

UObolonGuardTask::UObolonGuardTask()
{
    NodeName = TEXT("Guard act");
    bNotifyTick = true;
    bNotifyTaskFinished = true;
}

EBTNodeResult::Type UObolonGuardTask::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
    auto* Brain = Cast<AObolonGuardBrain>(Tree.GetAIOwner());
    if (!Brain) return EBTNodeResult::Failed;
    *reinterpret_cast<float*>(Memory) = 0;
    Brain->Begin(AObolonGuardBrain::EAct(Act));
    return EBTNodeResult::InProgress;
}

void UObolonGuardTask::TickTask(UBehaviorTreeComponent& Tree, uint8* Memory, float Dt)
{
    auto* Brain = Cast<AObolonGuardBrain>(Tree.GetAIOwner());
    float& Time = *reinterpret_cast<float*>(Memory);
    Time += Dt;
    if (!Brain || Brain->Run(AObolonGuardBrain::EAct(Act), Dt, Time)) FinishLatentTask(Tree, EBTNodeResult::Succeeded);
}

void UObolonGuardTask::OnTaskFinished(UBehaviorTreeComponent& Tree, uint8* Memory, EBTNodeResult::Type Result)
{
    if (auto* Brain = Cast<AObolonGuardBrain>(Tree.GetAIOwner())) Brain->End(AObolonGuardBrain::EAct(Act));
    Super::OnTaskFinished(Tree, Memory, Result);
}

UObolonGuardMove::UObolonGuardMove()
{
    NodeName = TEXT("Guard move");
    BlackboardKey.SelectedKeyName = TEXT("Goal");
    AcceptableRadius = 45.f;
    bAllowStrafe = false;
    bAllowPartialPath = true;
    bRequireNavigableEndLocation = false;
    bProjectGoalLocation = false;
    bReachTestIncludesAgentRadius = false;
    bReachTestIncludesGoalRadius = false;
    bTrackMovingGoal = false;
    bUsePathfinding = false; // путь даёт FindPathForMoveRequest
}

EBTNodeResult::Type UObolonGuardMove::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
    const EBTNodeResult::Type R = Super::ExecuteTask(Tree, Memory);
    return R == EBTNodeResult::Failed ? EBTNodeResult::Succeeded : R;
}
