#include "ObolonGuard.h"
#include "ObolonDrunk.h"
#include "ObolonNpc.h"
#include "ObolonPreload.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"
#include "Components/PoseableMeshComponent.h"
#include "Obolon.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInteractPrivate.h"
#include "ObolonInterior.h"
#include "ObolonMantle.h"
#include "ObolonMelee.h"
#include "ObolonMotion.h"
#include "ObolonMount.h"
#include "ObolonMountable.h"
#include "ObolonRoll.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonThrow.h"
#include "ObolonVoice.h"
#include "ObolonMedicine.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponWheel.h"
#include "ObolonWorldRegistrySubsystem.h"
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
#include "Components/SphereComponent.h"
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

void FObolonWalkGrid::Start(UWorld* InWorld, const FBox& Bounds, const TArray<FVector>& Seeds, const FBox& Core)
{
    World = InWorld;
    Box = Bounds;
    Inner = Core.IsValid ? Core : Bounds;
    Nodes.Reset();
    Covers.Reset();
    Queue.Reset();
    Later.Reset();
    Hops.Reset();
    Waiting.Reset();
    Columns.Reset();
    Doors.Reset();
    Throats.Reset();
    Ignored.Reset();
    Head = 0;
    bReady = false;
    // Живое и ездящее в сетку не попадает: оно уйдёт, а сетка останется.
    for (TActorIterator<APawn> It(InWorld); It; ++It) if (Box.ExpandBy(500).IsInsideXY(It->GetActorLocation())) Ignored.Add(*It);
    for (TActorIterator<AObolonDoor> It(InWorld); It; ++It)
        if (Box.ExpandBy(200).IsInsideXY(It->GetActorLocation()) && CanPass(**It)) { float Wide = 0; Ignored.Add(*It); Doors.Add(*It); Throats.Add({It->GetMiddle(Wide), It->GetActorRightVector().GetSafeNormal2D()}); }
    FVector At;
    // Проба достаёт на полметра вниз от своей высоты: с шестидесяти она до ровной земли не доходила, и сетка росла только оттуда, где под точкой ступенька.
    for (const FVector& S : Seeds) if (Find(S, 60) == INDEX_NONE && (Probe(S.X, S.Y, S.Z + 30, At) || Probe(S.X, S.Y, S.Z + 60, At))) Add(At);
}

int32 FObolonWalkGrid::Add(const FVector& P)
{
    FNode N;
    N.P = FVector3f(P);
    for (int32& I : N.Next) I = INDEX_NONE;
    const int32 I = Nodes.Add(N);
    Columns.Add(ColumnOf(P), I);
    (bReady || Inner.IsInsideXY(P) ? Queue : Later).Add(I);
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
void FObolonWalkGrid::Dump(const FString& File) const
{
    FString Out;
    for (const FNode& N : Nodes)
    {
        Out += FString::Printf(TEXT("%.0f %.0f %.0f"), N.P.X, N.P.Y, N.P.Z);
        for (const int32 J : N.Next) Out += FString::Printf(TEXT(" %d"), J);
        Out += TEXT("\n");
    }
    FFileHelper::SaveStringToFile(Out, *File);
}

bool FObolonWalkGrid::ProbeNear(double X, double Y, double Z, FVector& Out) const
{
    if (Probe(X, Y, Z, Out)) return true;
    // Ровно на середину прохода, а не куда влезет: у петель стоит открытая створка.
    for (const FThroat& T : Throats)
    {
        const FVector D = FVector(X, Y, Z) - T.Middle;
        const double Aside = D | T.Side;
        if (FMath::Abs(D.Z) > 150 || FMath::Abs(Aside) > Cell * .5 + .5 || FMath::Abs(D | FVector(-T.Side.Y, T.Side.X, 0)) > 100) continue;
        if (Probe(X, Y, Z, Out, -Aside * T.Side.X, -Aside * T.Side.Y)) return true;
    }
    return false;
}

bool FObolonWalkGrid::Probe(double X, double Y, double Z, FVector& Out, double Dx, double Dy) const
{
    const UWorld* W = World.Get();
    if (!W) return false;
    X = FMath::RoundToDouble(X / Cell) * Cell + Dx;
    Y = FMath::RoundToDouble(Y / Cell) * Cell + Dy;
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
        // Капсула повисла на кромке: под серединой пола нет, значит, это край мешков или обрыв, а не ступенька. Пройти там человек не сможет.
        // Капсула могла повиснуть на кромке. Кромка до сорока сантиметров над полом — бордюр или ступень крыльца, туда шагают; выше — табурет, стол, мешки: места там нет.
        auto Floor = [&](double Ax, double Ay, double& Height)
        {
            FHitResult F;
            const FVector At = Out + FVector(Ax, Ay, 0);
            const bool bHit = W->SweepSingleByChannel(F, At + FVector(0, 0, 20), At - FVector(0, 0, 41), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(4), Q);
            Height = F.Location.Z - 4;
            return bHit;
        };
        double Under = 0;
        if (Floor(0, 0, Under)) return Hit.ImpactPoint.Z - Under <= 40;
        // В проёме между комнатами пол расходится сантиметров на двенадцать: такая щель — тоже пол, если он вровень с обеих сторон.
        auto Level = [&](double Ax, double Ay) { double Height = 0; return Floor(Ax, Ay, Height) && FMath::Abs(Height - Out.Z) <= 6; };
        return (Level(10, 0) && Level(-10, 0)) || (Level(0, 10) && Level(0, -10));
    }
    return false;
}

bool FObolonWalkGrid::Step(double Seconds)
{
    const double Until = FPlatformTime::Seconds() + Seconds;
    while (Head < Queue.Num())
    {
        Expand(Queue[Head++]);
        if (FPlatformTime::Seconds() > Until) return bReady;
    }
    if (Waiting.Num()) LinkHops();
    if (bReady) return true;
    // Своя земля готова: охрана уже может ходить, улица вокруг дойдёт следом.
    Stamp = 0;
    bReady = true;
    Queue = MoveTemp(Later);
    Head = 0;
    return true;
}

void FObolonWalkGrid::Expand(int32 I)
{
    const FVector P(Nodes[I].P);
    for (int32 K = 0; K < 8; ++K)
    {
        if (Nodes[I].Next[K] != INDEX_NONE) continue;
        // Наискосок — только если свободно и рядом: угла стены так не срезать.
        if (K > 3 && (Nodes[I].Next[K - 4] == INDEX_NONE || Nodes[I].Next[(K - 3) % 4] == INDEX_NONE)) continue;
        const FIntPoint C = ColumnOf(P) + GSteps[K];
        int32 J = InColumn(C, P.Z, Climb);
        FVector At;
        if (J == INDEX_NONE && ProbeNear(C.X * Cell, C.Y * Cell, P.Z, At)) J = InColumn(C, At.Z, 8) != INDEX_NONE ? InColumn(C, At.Z, 8) : Add(At);
        if (J == INDEX_NONE || FMath::Abs(Nodes[J].P.Z - P.Z) > 42) continue;
        Nodes[I].Next[K] = J;
        Nodes[J].Next[K < 4 ? (K + 2) % 4 : 4 + (K - 4 + 2) % 4] = I;
    }
    FindCover(I);
}

// Дальше прохода нет — значит, рядом что-то стоит. По двум высотам видно, что: за мешками приседают, из-за угла выглядывают.
void FObolonWalkGrid::FindCover(int32 I)
{
    const UWorld* W = World.Get();
    const FVector P(Nodes[I].P);
    const FIntPoint C = ColumnOf(P);
    if (!W) return;
    FCollisionQueryParams Q(TEXT("ObolonCover"), false);
    for (const auto& A : Ignored) if (A.IsValid()) Q.AddIgnoredActor(A.Get());
    auto Blocked = [&](const FVector& From, float Up, const FVector& Way, float Far)
    {
        FHitResult Hit;
        const FVector A = From + FVector(0, 0, Up);
        return W->LineTraceSingleByChannel(Hit, A, A + Way * Far, ECC_Visibility, Q);
    };
    for (int32 K = 0; K < 4; ++K)
    {
        if (Nodes[I].Next[K] != INDEX_NONE) continue;
        const FVector Way(GSteps[K].X, GSteps[K].Y, 0);
        if (!Blocked(P, 48, Way, 85)) continue; // обрыв, а не стена
        FCover New;
        New.At = New.Peek = FVector3f(P);
        New.Way = FVector2f(float(Way.X), float(Way.Y));
        if (!Blocked(P, 146, Way, 220))
        {
            if ((C.X + C.Y) & 1) continue;
            New.bLow = true;
            Covers.Add(New);
            FindHop(I, K);
            continue;
        }
        for (const int32 Side : {(K + 1) % 4, (K + 3) % 4})
        {
            const int32 J = Nodes[I].Next[Side];
            if (J == INDEX_NONE || Blocked(FVector(Nodes[J].P), 146, Way, 400)) continue;
            New.Peek = Nodes[J].P;
            Covers.Add(New);
            break;
        }
    }
}

// Те же условия, что у UObolonMantleComponent::FindEdge: ровная стена, верх 50–122 см и не уже 45 см, наверху есть место встать.
void FObolonWalkGrid::FindHop(int32 I, int32 K)
{
    const UWorld* W = World.Get();
    const FVector P(Nodes[I].P), Way(GSteps[K].X, GSteps[K].Y, 0);
    FCollisionQueryParams Q(TEXT("ObolonHop"), false);
    for (const auto& A : Ignored) if (A.IsValid()) Q.AddIgnoredActor(A.Get());
    FHitResult Wall;
    if (!W->SweepSingleByChannel(Wall, P + FVector(0, 0, 42), P + FVector(0, 0, 42) + Way * 75, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(12), Q) || Wall.bStartPenetrating) return;
    const UPrimitiveComponent* On = Wall.GetComponent();
    if (!On || !Wall.GetActor() || On->CanCharacterStepUpOn == ECB_No || On->IsSimulatingPhysics() || On->ComponentHasTag(TEXT("NoClimb")) || Wall.GetActor()->ActorHasTag(TEXT("NoClimb")) || Wall.GetActor()->FindComponentByClass<UObolonStats>()) return;
    const FVector In = -Wall.ImpactNormal.GetSafeNormal2D();
    if (Wall.ImpactNormal.Z > .5 || (In | Way) < .8) return;
    double High = 0;
    for (const float Deep : {15.f, 45.f})
    {
        FHitResult Hit;
        const FVector At(Wall.ImpactPoint.X + In.X * Deep, Wall.ImpactPoint.Y + In.Y * Deep, P.Z);
        if (!W->SweepSingleByChannel(Hit, At + FVector(0, 0, 150), At + FVector(0, 0, 40), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(8), Q) || Hit.bStartPenetrating || Hit.ImpactNormal.Z < .7) return;
        const double Up = Hit.ImpactPoint.Z - P.Z;
        if (Up < 50 || Up > 122 || (High > 0 && FMath::Abs(Up - High) > 25)) return;
        High = FMath::Max(High, Up);
    }
    const FVector Top(Wall.ImpactPoint.X + In.X * 15, Wall.ImpactPoint.Y + In.Y * 15, P.Z + High + 3);
    if (W->OverlapBlockingTestByChannel(Top + FVector(0, 0, Half + 2), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Q)) return;
    Waiting.Add({I, K, FVector3f(Top)});
}

// Место за преградой ищется, когда сетка уже обошла её вокруг: перелезать туда, куда иначе не дойти, охрана не станет.
void FObolonWalkGrid::LinkHops()
{
    for (const FHopWait& W : Waiting)
    {
        const FIntPoint C = ColumnOf(FVector(Nodes[W.I].P));
        for (int32 D = 3; D <= 10; ++D) // до трёх метров: штабель в два поддона ещё перелезают
        {
            const int32 J = InColumn(C + GSteps[W.K] * D, Nodes[W.I].P.Z, Climb);
            if (J == INDEX_NONE) continue;
            FLink& L = Hops.Add(W.I);
            L.To = J;
            L.Top = W.Top;
            break;
        }
    }
    Waiting.Reset();
}

void FObolonWalkGrid::Ban(const FVector& From) { if (const int32 I = Find(From, 60); I != INDEX_NONE) Hops.Remove(I); }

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
        if (J != A && J != B && Swung.Contains(J)) return false;
        // Сдвинутую точку в дверях не срезать: мимо неё косяк.
        if (J != A && J != B && FMath::Max(FMath::Abs(Nodes[J].P.X - ColumnOf(P).X * Cell), FMath::Abs(Nodes[J].P.Y - ColumnOf(P).Y * Cell)) > 3) return false;
        Z = Nodes[J].P.Z;
    }
    return FMath::Abs(Z - To.Z) <= Climb;
}

void FObolonWalkGrid::LookAtLeaves()
{
    TArray<uint8> Now;
    for (const auto& D : Doors) Now.Add(!D.IsValid() ? 255 : D->GetState() == EObolonDoorState::Open || D->GetState() == EObolonDoorState::Broken ? 1 + uint8(D->GetState()) : 0);
    if (Now == LeafWas && LeafOf == Nodes.Num()) return;
    LeafWas = MoveTemp(Now);
    LeafOf = Nodes.Num();
    Swung.Reset();
    for (int32 I = 0; I < Doors.Num(); ++I)
    {
        if (LeafWas[I] == 0 || LeafWas[I] == 255) continue;
        const FBox B = Doors[I]->GetLeafBounds().ExpandBy(Radius + Cell);
        const FIntPoint Lo = ColumnOf(B.Min), Hi = ColumnOf(B.Max);
        for (int32 X = Lo.X; X <= Hi.X; ++X)
            for (int32 Y = Lo.Y; Y <= Hi.Y; ++Y)
                for (auto It = Columns.CreateConstKeyIterator(FIntPoint(X, Y)); It; ++It)
                    if (Doors[I]->TouchesLeaf(At(It.Value()), Radius + 8, Half * 2)) Swung.Add(It.Value());
    }
}

bool FObolonWalkGrid::FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out, bool bPartial, TArray<FHop>* Over)
{
    Out.Reset();
    if (Over) Over->Reset();
    if (!bReady) return false;
    LookAtLeaves();
    const int32 A = Find(From, 160), B = Find(To, 260, 220);
    if (A == INDEX_NONE || (B == INDEX_NONE && !bPartial)) return false;
    const FVector Aim = B == INDEX_NONE ? To : At(B);
    if (Cost.Num() < Nodes.Num()) { Cost.SetNumZeroed(Nodes.Num()); Back.SetNumZeroed(Nodes.Num()); Seen.SetNumZeroed(Nodes.Num()); } // улица вокруг ещё достраивается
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
        if (const FLink* L = Over ? Hops.Find(O.I) : nullptr)
        {
            // Перелезть — полторы секунды: стоит того, только если обходить дольше семи метров.
            const float C = Cost[O.I] + float(FVector3f::Dist2D(Nodes[O.I].P, Nodes[L->To].P)) + 700;
            if (Seen[L->To] != Stamp || Cost[L->To] > C)
            {
                Seen[L->To] = Stamp;
                Cost[L->To] = C;
                Back[L->To] = O.I;
                Open.HeapPush({C + Guess(L->To), L->To});
            }
        }
        for (int32 K = 0; K < 8; ++K)
        {
            const int32 J = Nodes[O.I].Next[K];
            if (J == INDEX_NONE) continue;
            int32 Free = 0;
            for (const int32 N : Nodes[J].Next) Free += N != INDEX_NONE;
            const float C = Cost[O.I] + (K < 4 ? Cell : Cell * 1.4142f) * (Free < 8 ? 1.35f : 1) * (Swung.Contains(J) ? 12 : 1); // вдоль стены не жмётся, сквозь открытую створку не идёт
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
        const FLink* L = Over ? Hops.Find(Way[I]) : nullptr;
        if (L && L->To == Way[J] && !Nodes[Way[I]].Has(L->To))
        {
            Over->Add({At(Way[I]), FVector(L->Top), At(L->To)});
            if (I == 0) Out.Add(At(Way[0]));
            Out.Add(At(Way[J]));
            I = J;
            continue;
        }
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
    Side = FName(*O.Param(TEXT("Side")));
    Band = float(O.Number(TEXT("Band"), 0)) * 100;
    Patience = float(O.Number(TEXT("Patience"), IsOutpost() ? 0 : 7));
    Chase = float(O.Number(TEXT("Chase"), 40)) * 100;
}

float AObolonGuardZone::Off(const FVector& P) const
{
    if (P.Z < Area.Min.Z || P.Z > Area.Max.Z) return 1e6f;
    double Least = 1e12;
    for (const FBox2D& B : Keep) Least = FMath::Min(Least, B.ComputeSquaredDistanceToPoint(FVector2D(P)));
    return float(FMath::Sqrt(Least));
}

bool AObolonGuardZone::IsFree(const UObject* Context, FName Id)
{
    if (Id.IsNone()) return true;
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(Context);
    if (!Registry) return true;
    if (const auto* Z = Cast<AObolonGuardZone>(Registry->GetCellObjectActor(Id))) return Z->bCleared;
    FObolonCellObjectState Saved;
    FObolonZoneSaveState S;
    return const_cast<UObolonWorldRegistrySubsystem*>(Registry)->GetCellObjectState(Id, Saved) && ObolonState::Unpack(Saved, S) && S.bCleared;
}

bool AObolonGuardZone::Keeps(const FVector& P) const { return Off(P) <= 0; }

// Что изменило бы сетку: двери, помещение. Двери — сами акторы, а не имена: после загрузки сохранения они новые, и старых охрана уже не откроет.
uint32 AObolonGuardZone::Sign() const
{
    uint32 H = 17;
    if (const auto* Rooms = UObolonInteriorSubsystem::Get(this)) H = HashCombine(H, uint32(Interior.IsNone() || Rooms->IsReady(Interior)));
    int32 N = 0;
    for (TActorIterator<AObolonDoor> It(GetWorld()); It; ++It)
        if (Area.ExpandBy(200).IsInsideXY(It->GetActorLocation())) { ++N; H = HashCombine(H, HashCombine(It->GetUniqueID(), uint32(FObolonWalkGrid::CanPass(**It)) | (It->GetState() == EObolonDoorState::Broken ? 2u : 0u))); } // выбитая взрывом тоже открывает проход
    return HashCombine(H, N);
}

void AObolonGuardZone::Tick(float Dt)
{
    Super::Tick(Dt);
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const AObolonCity* City = AObolonCity::Get(this);
    TickGroup(Dt);
    if (!IsEnabled() || !PC || !PC->GetPawn() || (City && City->IsHolding())) return;
    const float Far = float(FMath::Sqrt(Area.ComputeSquaredDistanceToPoint(PC->GetPawn()->GetActorLocation())));
    // Помещение внутри нужно раньше, чем подойдёт игрок: охранник там уже ходит.
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (Rooms && !Interior.IsNone() && Far < (IsOutpost() ? 14000 : 4500)) Rooms->Request(Interior); // стрелка в окне аванпоста должно быть видно издалека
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
        else { UE_LOG(LogTemp, Verbose, TEXT("ObolonGuard: %s no ground yet, %d places"), *ZoneID.ToString(), Next.Num()); Signed = 0; } // земля ещё не готова: попробовать снова
        Next = FObolonWalkGrid();
        return;
    }
    if (Grid.IsReady() && !Grid.IsWhole()) Grid.Step(.0005);
    if ((Wait -= Dt) > 0) return;
    Wait = 1.5f;
    if (Far > (IsOutpost() || Roused > 0 ? 17000 : 10000) || Guards.IsEmpty()) return;
    if (Rooms && IsOutpost() && !Interior.IsNone() && Far < 14000 && !Rooms->IsReady(Interior)) { Wait = .3f; return; } // дом вот-вот будет: без него сетку пришлось бы строить дважды
    const uint32 Now = Sign();
    if (Now == Signed && Grid.IsReady()) return;
    Signed = Now;
    TArray<FVector> Seeds;
    for (const auto& G : Guards) if (G.IsValid()) for (const auto& S : G->GetRoute()) Seeds.Add(S.At);
    // Сначала двор с запасом на полосу, потом улица, куда выходят в погоне.
    FBox Core(ForceInit);
    for (const FBox2D& B : Keep) { Core += FVector(B.Min, Area.Min.Z); Core += FVector(B.Max, Area.Max.Z); }
    Next.Start(GetWorld(), Area, Seeds, Core.IsValid ? Core.ExpandBy(FVector(600, 600, 0)) : Area);
    bBuilding = true;
}

// ---------------------------------------------------------------- Охранник

AObolonGuard::AObolonGuard()
{
    AIControllerClass = AObolonGuardBrain::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    GetCapsuleComponent()->InitCapsuleSize(27, 88);
    Pockets = CreateDefaultSubobject<USphereComponent>(TEXT("Pockets"));
    Pockets->SetupAttachment(GetCapsuleComponent());
    Pockets->SetUsingAbsoluteLocation(true);
    Pockets->InitSphereRadius(48);
    Pockets->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pockets->SetCanEverAffectNavigation(false);
    WalkSpeed = 150;
    Effects->StunRest = 4;
    Melee->GunParry = .5f;
    Melee->InterruptDamage = 24; // лёгкий удар кулаком замаха не сбивает
    // Своей камеры, прицела на предметы и кругового меню у него нет.
    Camera->SetAutoActivate(false);
    CameraArm->SetAutoActivate(false); // штанга включается сама и считала бы камеру каждому, дороже позы
    CameraArm->PrimaryComponentTick.bStartWithTickEnabled = false;
    Stealth->PrimaryComponentTick.bStartWithTickEnabled = false;
    Wheel->PrimaryComponentTick.bStartWithTickEnabled = false;
    GetCharacterMovement()->bAlwaysCheckFloor = false; // стоящему пол под ногами искать незачем
    GetCharacterMovement()->MaxAcceleration = 900;
    GetCharacterMovement()->BrakingDecelerationWalking = 900;
}

void AObolonGuard::Setup(const FObolonCellObject& O)
{
    GuardID = O.ObjectId;
    Stock = O.Param(TEXT("Items"));
    ZoneID = FName(*O.Param(TEXT("Zone")));
    Npc = UObolonNpc::Find(FName(*O.Param(TEXT("Npc"))));
    // Своё у каждого: по имени, если генератор не раздал номера сам.
    const uint32 Luck = GetTypeHash(GuardID.ToString());
    TArray<FString> Picks;
    O.Param(TEXT("Look")).ParseIntoArrayWS(Picks);
    HeadPick = Picks.Num() > 0 ? FCString::Atoi(*Picks[0]) : int32(Luck % 97);
    WearPick = Picks.Num() > 1 ? FCString::Atoi(*Picks[1]) : int32(Luck / 97 % 89);
    WeaponID = FName(*O.Param(TEXT("Weapon"), Npc && Npc->Weapons.Num() ? *Npc->Weapons[Luck % Npc->Weapons.Num()].ToString() : TEXT("Makarov")));
    Gear = O.Param(TEXT("Gear")).IsEmpty() && Npc ? Npc->Gear : NamesOf(O.Param(TEXT("Gear")));
    Title = O.Param(TEXT("Name")).IsEmpty() && Npc ? Npc->Title : FText::FromString(O.Param(TEXT("Name"), TEXT("Охранник")));
    Role = Npc ? Npc->Role : EObolonGuardRole::Sentry;
    if (const FString R = O.Param(TEXT("Role")); !R.IsEmpty()) Role = EObolonGuardRole(FMath::Clamp(int32(StaticEnum<EObolonGuardRole>()->GetValueByNameString(R)), 0, int32(EObolonGuardRole::Boss)));
    Grenades = int32(O.Number(TEXT("Grenades"), Npc ? Npc->Grenades : 0));
    Heals = int32(O.Number(TEXT("Heals"), Npc ? Npc->Heals : 1));
    if (Npc && Npc->GearDepth > 0) Equipment->Fit(Npc->GearDepth, Npc->GearWidth);
    if (Npc && Npc->Heads.Num()) if (const int32 I = HeadPick % Npc->Heads.Num(); Npc->HeadFits.IsValidIndex(I)) Equipment->FitHead(Npc->HeadFits[I]);
    if (Npc && Npc->Health > 0) Left = Stats->MaxHealth = Npc->Health;
    bHolds = O.Number(TEXT("Hold")) > 0;
    bReserve = O.Number(TEXT("Reserve")) > 0;
    First = int32(O.Number(TEXT("Start")));
    TArray<FString> List;
    O.Param(TEXT("Route")).ParseIntoArray(List, TEXT(";"));
    for (const FString& S : List)
    {
        TArray<FString> W;
        S.ParseIntoArrayWS(W);
        if (W.Num() < 3) continue;
        FStop New;
        New.At = FVector(FCString::Atod(*W[0]), FCString::Atod(*W[1]), FCString::Atod(*W[2])) * 100;
        if (W.Num() > 3) New.Wait = FCString::Atof(*W[3]);
        if (W.Num() > 4) New.Rest = W[4] == TEXT("sit") ? ObolonRider::ERest::Sit : W[4] == TEXT("sleep") ? ObolonRider::ERest::Sleep : W[4] == TEXT("warm") ? ObolonRider::ERest::Warm : W[4] == TEXT("smoke") ? ObolonRider::ERest::Smoke : ObolonRider::ERest::None;
        if (W.Num() > 5) New.Yaw = FCString::Atof(*W[5]);
        if (W.Num() > 6) New.Seat = FCString::Atof(*W[6]);
        Route.Add(New);
    }
    if (Route.IsEmpty()) { FStop Own; Own.At = O.Transform.GetLocation(); Own.Wait = 5; Route.Add(Own); }
    First = FMath::Clamp(First, 0, Route.Num() - 1);
    Arsenal->StartWeapons.Reset();
    if (UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(WeaponID)) Arsenal->StartWeapons.Add(W);
}

// Голос — от лица, поэтому после загрузки он тот же.
const UObolonVoice* AObolonGuard::GetVoice() const { return Npc && Npc->Voices.Num() && Npc->Heads.Num() ? Npc->Voices[HeadPick % Npc->Heads.Num() % Npc->Voices.Num()].Get() : nullptr; }
TSoftObjectPtr<USkeletalMesh> AObolonGuard::GetModel() const { return Npc && Npc->Heads.Num() && Npc->Heads[HeadPick % Npc->Heads.Num()] ? TSoftObjectPtr<USkeletalMesh>(Npc->Heads[HeadPick % Npc->Heads.Num()].Get()) : Super::GetModel(); }
float AObolonGuard::GetPace() const { return Npc ? Npc->Pace : 1; }

// Слои модели: Uniform и Pads красит комплект, погоны и нашивку показывают по стороне.
void AObolonGuard::Dress()
{
    UPoseableMeshComponent* Body = GetFigure() ? GetFigure()->GetBody() : nullptr;
    const USkeletalMesh* Model = Body ? Cast<USkeletalMesh>(Body->GetSkinnedAsset()) : nullptr;
    if (!Npc || !Model) return;
    UMaterialInterface* Wear = Npc->Wears.Num() ? Npc->Wears[WearPick % Npc->Wears.Num()].Get() : nullptr;
    const TArray<FSkeletalMaterial>& Slots = Model->GetMaterials();
    for (int32 I = 0; I < Slots.Num(); ++I)
    {
        const FName Slot = Slots[I].MaterialSlotName;
        const bool bPads = Slot == TEXT("Pads"), bPatch = Slot == TEXT("Patch");
        if (Wear && (bPads || Slot == TEXT("Uniform"))) Body->SetMaterial(I, Wear);
        if (bPads || bPatch) for (int32 L = 0; L < Model->GetLODNum(); ++L) Body->ShowMaterialSection(I, I, bPads ? Npc->bPads : Npc->bPatch, L);
    }
}

UObolonInventory* AObolonGuard::Bag() const { return Arsenal->GetBag(); }
AObolonGuardBrain* AObolonGuard::GetBrain() const { return Cast<AObolonGuardBrain>(GetController()); }

void AObolonGuard::BeginPlay()
{
    Super::BeginPlay();
    GetCharacterMovement()->DisableMovement(); // земля города достраивается после появления объектов
    Interaction->SetComponentTickEnabled(false);
    SpareBody();
    Dress();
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
    Bag()->Clear();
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
        // Стоял на виду — просыпается там же, где его видели, а не прыгает на пост.
        const FVector Was = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        int32 N = Z && bStood ? Z->GetGrid().Find(Was, 200, 160) : INDEX_NONE;
        if (Z && N == INDEX_NONE) N = Z->GetGrid().Find(Route[First].At, 200, 160);
        if (N == INDEX_NONE) return;
        SetActorLocation(Z->GetGrid().At(N) + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3), false, nullptr, ETeleportType::TeleportPhysics);
        ResetView();
        bStood = true;
        Motion->Load(); // клипы у всех общие: второй раз с диска не читаются
        if (GetFigure()) GetFigure()->Learn(Motion->Get(EObolonMotion::Roll));
    }
    else { Resting = ObolonRider::ERest::None; RestPart = 0; Arsenal->Unstow(TEXT("Rest")); SetTorch(false); if (Down != EDown::No) GetUp(); Down = EDown::No; }
    Appear(bOn);
    bAwake = bOn;
    SetActorTickInterval(bOn ? 0 : .2f);
    if (bOn) GetCharacterMovement()->SetMovementMode(MOVE_Walking); else GetCharacterMovement()->DisableMovement();
}

void AObolonGuard::Appear(bool bOn)
{
    if (bOn == bShown || bDying) return;
    bShown = bOn;
    if (bOn && !bStood) SetActorLocation(Route[First].At + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3), false, nullptr, ETeleportType::TeleportPhysics);
    SetActorHiddenInGame(!bOn);
    SetActorEnableCollision(bOn);
}

AObolonGuardZone* AObolonGuard::FindZone()
{
    if (ZoneID.IsNone() || bDying) return nullptr;
    Zone = AObolonGuardZone::Find(this, ZoneID);
    if (Zone.IsValid()) Zone->Join(this);
    return Zone.Get();
}

void AObolonGuard::Recall()
{
    if (bDying) return;
    if (AObolonGuardBrain* B = GetBrain()) B->Reset();
    Effects->Clear(); // оглушение и кровь остались в том бою, которого уже не было
    Wake(false); // проснётся уже на посту
    Appear(false);
    bStood = false;
}

void AObolonGuard::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonGuardSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    Left = S.Health;
    Fallen = S.Feet;
    bRolled = S.bRolled;
    Loot = S.Loot;
    bHurt = true;
    if (!HasActorBegunPlay()) { bWasDead = S.bDead; return; }
    if (S.bDead && !bDying)
    {
        SetActorLocation(S.Feet + FVector(0, 0, 90));
        Bag()->Clear();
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
    S.bRolled = bRolled;
    S.Loot = Loot;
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
    if (Zone.IsValid() && Cast<APawn>(R.By.Get()) && Cast<APawn>(R.By.Get())->IsPlayerControlled()) Zone->Rouse();
    if (R.Zone == EObolonHitZone::LeftLeg) Lame = 0;
    else if (R.Zone == EObolonHitZone::RightLeg || R.Zone == EObolonHitZone::Feet) Lame = 1;
    if (R.Kind == EObolonDamageKind::Blast && !R.bKill && R.Final > 14) KnockDown(R.Direction);
    if (AObolonGuardBrain* B = GetBrain()) B->Struck(R);
}

void AObolonGuard::Die()
{
    if (bDying) return;
    bHurt = true;
    bAims = false;
    Resting = ObolonRider::ERest::None;
    SetTorch(false);
    SetActorTickInterval(0);
    SetActorHiddenInGame(false);
    if (AObolonGuardBrain* B = GetBrain()) B->Quit();
    // Оружие падает рядом: это тот же экземпляр, второго не появляется.
    Arsenal->Unstow(TEXT("Calm"));
    Arsenal->Unstow(TEXT("Rest"));
    const TArray<FObolonSlot> Had = Arsenal->GetSlots();
    // Обрывает на полуслове и вскрикивает; после этого он уже никого не перебьёт.
    if (UObolonVoices* V = UObolonVoices::Get(this))
    {
        V->Hush(this);
        V->Speak(this, GetVoice(), TEXT("Death"), Zone.IsValid() ? Zone->GetFName() : GetFName());
    }
    Super::Die();
    for (const FObolonSlot& S : Had)
        if (FObolonWeaponInstance Item; Arsenal->TakeInstance(S.Item.InstanceID, Item)) AObolonPickup::Drop(this, Item);
    if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) All->Forget(this);
    // Тело никому не мешает пройти и пулю не ловит капсулой.
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pockets->SetWorldLocation(GetActorLocation() - FVector(0, 0, 60));
    Pockets->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Pockets->SetCollisionResponseToAllChannels(ECR_Ignore);
    ObolonUse::Mark(Pockets, false);
}

// ---------------------------------------------------------------- Обыск тела

void AObolonGuard::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    if (!bDying || IsSearched()) return;
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, GuardID, Title, S.PriorityContainer, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Container.Search"), EObolonInteractionType::Search, T(TEXT("Обыскать")), S.HoldBox);
}

// Что в карманах, решается один раз и всегда одинаково: дальше это живёт в сохранении.
void AObolonGuard::Rummage()
{
    if (bRolled) return;
    bRolled = bHurt = true;
    const int32 Luck = int32(FCrc::StrCrc32(*GuardID.ToString()));
    Loot = ItemsOf(Stock);
    if (const UObolonLootTable* Table = UObolonLootTable::Get(Npc ? Npc->Loot : FName(TEXT("Guard")))) for (const auto& P : Table->Roll(Luck)) Loot.FindOrAdd(P.Key) += P.Value;
    if (const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(WeaponID); W && W->IsGun()) Loot.FindOrAdd(W->GetAmmoType()) += FMath::Clamp(W->MagazineSize / 2, 2, 18) + (Luck & 3);
}

bool AObolonGuard::HasCard() const { return Stats->IsDead(); }

void AObolonGuard::OnUsed_Implementation(AActor*)
{
    UObolonInventory* Mine = BagOf(this);
    if (!bDying || !Mine || IsSearched()) return;
    Rummage();
    TMap<FName, int32> Got;
    for (auto It = Loot.CreateIterator(); It; ++It)
    {
        const int32 N = Mine->Add(It->Key, It->Value);
        if (N > 0) Got.Add(It->Key, N);
        if ((It->Value -= N) <= 0) It.RemoveCurrent();
    }
    ObolonState::Play(this, Got.IsEmpty() ? TEXT("Deny") : TEXT("TakeSoft"), .7f);
    Say(this, Got.IsEmpty() ? T(TEXT("Нет места")) : FText::FromString(FString(TEXT("Взято: ")) + ListOf(Got).ToString()));
}

void AObolonGuard::KnockDown(const FVector& Way)
{
    if (bDying || !bAwake || Down != EDown::No) return;
    Mantle->Stop();
    Roll->Stop();
    UnCrouch();
    const FVector Go = Way.GetSafeNormal2D(UE_SMALL_NUMBER, -GetActorForwardVector());
    if (AObolonGuardBrain* B = GetBrain()) B->Pause(true);
    Medicine->Cancel();
    Arsenal->SetTrigger(false);
    Arsenal->SetAim(false);
    Arsenal->CancelReload();
    Arsenal->SetBlocked(TEXT("Down"), true);
    bAims = false;
    if (!GoLimp(Go * 330 + FVector(0, 0, 210), FVector(-Go.Y, Go.X, 0) * 1.6)) { if (AObolonGuardBrain* B = GetBrain()) B->Pause(false, GetActorRotation().Yaw); Arsenal->SetBlocked(TEXT("Down"), false); return; }
    ++Falls;
    Down = EDown::Lies;
    DownFor = 0;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); // пулю ловит само тело
}

// Тело улеглось: капсула становится рядом, откуда можно идти, дальше поза поднимает его с земли.
void AObolonGuard::GetUp()
{
    const FObolonRiderBody& Fall = GetFigure()->GetFall();
    const FVector Lies = Fall.IsActive() ? Fall.GetPelvis() : GetActorLocation();
    bProne = Fall.IsProne();
    DownYaw = Fall.GetYaw();
    AObolonGuardZone* Z = Zone.Get();
    const int32 N = Z ? Z->GetGrid().Find(Lies - FVector(0, 0, 15), 260, 160) : INDEX_NONE;
    const FVector Feet = N != INDEX_NONE ? Z->GetGrid().At(N) : GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    SetActorLocationAndRotation(Feet + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3), FRotator(0, DownYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Recollect(.7f);
    Down = EDown::Rises;
    DownFor = 0;
}

void AObolonGuard::Signal(ObolonRider::ESign What, const FVector& To, float Seconds)
{
    if (Medicine->IsBusy() || Arsenal->IsReloading() || Down != EDown::No) return;
    Sign = What;
    SignTo = To;
    SignLong = Seconds;
    SignAt = GetWorld()->GetTimeSeconds();
}

void AObolonGuard::Rest(ObolonRider::ERest Kind, float Seat)
{
    if (Kind == Resting) return;
    if (Kind != ObolonRider::ERest::None) { RestWas = Kind; RestSeat = Seat; RestAt = GetWorld()->GetTimeSeconds(); }
    Resting = Kind;
    // Оружие на это время за спиной.
    if (Kind != ObolonRider::ERest::None) Arsenal->Stow(TEXT("Rest")); else Arsenal->Unstow(TEXT("Rest"));
}

void AObolonGuard::Swap(AObolonGuard& With)
{
    ::Swap(Route, With.Route);
    ::Swap(First, With.First);
    for (AObolonGuard* G : {this, &With}) if (AObolonGuardBrain* B = G->GetBrain()) B->NewRoute();
}

void AObolonGuard::Tick(float Dt)
{
    const FObolonGuardCost Cost(FObolonGuardCost::Body);
    Super::Tick(Dt);
    if (bDying) if (FTransform Hips; GetFigure() && GetFigure()->FindBone(TEXT("pelvis"), Hips)) Pockets->SetWorldLocation(Hips.GetLocation());
    if (bDying || !bAwake) return;
    // Кого не видно, того ведут двадцать раз в секунду.
    if (UCharacterMovementComponent* M = GetCharacterMovement(); GetFigure())
        if (const float Pace = GetFigure()->IsUnseen() && !Mantle->IsActive() ? .05f : 0; M->PrimaryComponentTick.TickInterval != Pace) M->SetComponentTickInterval(Pace);
    RestPart = FMath::FInterpConstantTo(RestPart, Resting != ObolonRider::ERest::None ? 1.f : 0.f, Dt, RestWas == ObolonRider::ERest::Sleep || RestWas == ObolonRider::ERest::Sit ? .8f : 1.6f);
    if (Down == EDown::No) return;
    DownFor += Dt;
    if (Down == EDown::Lies)
    {
        const FObolonRiderBody& Fall = GetFigure()->GetFall();
        if (Fall.IsActive()) SetActorLocation(Fall.GetPelvis() + FVector(0, 0, 20), false, nullptr, ETeleportType::TeleportPhysics);
        if (!Fall.IsActive() || (DownFor > .9f && Fall.GetStill() > .3f) || DownFor > 2.6f) GetUp();
        return;
    }
    if (DownFor < 1.7f) return;
    Down = EDown::No;
    ShowBody(GetFigure()); // шаг начинается заново, с этого места
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Arsenal->SetBlocked(TEXT("Down"), false);
    if (AObolonGuardBrain* B = GetBrain()) B->Pause(false, DownYaw);
}

bool AObolonGuard::PoseBody(FObolonRiderPose& P)
{
    if (Down == EDown::Rises && !IsHidden())
    {
        const FVector Middle = GetActorLocation(), Ground = Middle - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        const float Up = FMath::SmoothStep(.2f, 1.6f, DownFor);
        P = ObolonRider::Tumble(Middle, Ground, DownYaw, DownFor, (bProne ? 1.f : -1.f) * (1 - Up), 1, Up, 0);
        return true;
    }
    if (!Super::PoseBody(P)) return false;
    const float Yaw = GetActorRotation().Yaw;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Npc && Npc->Stoop != 0 && !bAims) P.Body.Pitch -= Npc->Stoop;
    if (Lame >= 0)
    {
        // Хромает, пока действует замедление, и ещё немного после.
        if (Effects->Has(ObolonEffect::Slow)) { const FObolonWalk::FCarriage& C = GetWalk().GetCarriage(); ObolonRider::Favour(P, Lame, Yaw, C.Phase, C.Moving, 1); }
        else Lame = -1;
    }
    if (RestPart > .01f) ObolonRider::Rest(P, RestWas, GetActorLocation() - FVector(0, 0, GetSimpleCollisionHalfHeight()), RestSeat, Yaw, float(Now - RestAt), RestPart);
    if (const float T = float(Now - SignAt); T < SignLong) ObolonRider::Signal(P, Sign, SignTo, Yaw, T, FMath::Min(1.f, FMath::Min(T, SignLong - T) / .28f));
    return true;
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

/**
 * Движок сверяет «дошёл ли» не с концом пути, а с концом текущего отрезка. С большим запасом («подойти на двенадцать метров») путь с углом кончался,
 * не начавшись, и охранник каждый кадр просил его заново, стоя на месте. Этот флаг и нужен только тем, кто идёт за движущимся.
 */
UObolonGuardFeet::UObolonGuardFeet() { bMoveToGoalOnLastSegment = false; }

void UObolonGuardFeet::Renew(const TArray<FVector>& Points)
{
    if (!Path.IsValid() || Status != EPathFollowingStatus::Moving || Points.Num() < 2) return;
    TArray<FNavPathPoint>& P = Path->GetPathPoints();
    P.Reset();
    for (const FVector& V : Points) P.Add(FNavPathPoint(V));
    HandlePathUpdateEvent();
}

AObolonGuardBrain::AObolonGuardBrain(const FObjectInitializer& Init) : Super(Init.SetDefaultSubobjectClass<UObolonGuardFeet>(TEXT("PathFollowingComponent")))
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
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this] { if (!Me || !Me->GetZone()) return; Me->GetZone()->Join(Me); if (Me->GetZone()->IsOutpost()) SetMode(Mode); })); // на аванпосте оружие сразу в руках
    if (Me->GetRole() != EObolonGuardRole::Marksman) return;
    // Стрелок с вышки смотрит в прицел: видит втрое дальше.
    SightRange = 11000;
    if (auto* Eyes = Cast<UAISenseConfig_Sight>(GetPerceptionComponent()->GetSenseConfig(UAISense::GetSenseID<UAISense_Sight>())))
    {
        Eyes->SightRadius = SightRange;
        Eyes->LoseSightRadius = SightRange + 800;
        GetPerceptionComponent()->ConfigureSense(*Eyes);
    }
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
    Play = FPlay();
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
    const bool bOutpost = Me && Me->GetZone() && Me->GetZone()->IsOutpost();
    const bool bArmed = bOutpost || To == EObolonGuardMode::Fight || To == EObolonGuardMode::Warn || (To == EObolonGuardMode::Search && (bHostile || bReason));
    Mode = To;
    if (UBlackboardComponent* B = GetBlackboardComponent()) { B->SetValueAsVector(TEXT("Interest"), Interest); B->SetValueAsInt(TEXT("Mode"), int32(To)); }
    if (!Me) return;
    Me->WalkSpeed = To == EObolonGuardMode::Patrol ? (Wary > 0 ? 200 : 150) : To == EObolonGuardMode::Curious ? 210 : To == EObolonGuardMode::Warn ? 200 : To == EObolonGuardMode::Search ? 300 : Me->GetRole() == EObolonGuardRole::Stormer || Me->GetRole() == EObolonGuardRole::Marauder ? 480 : 430;
    Me->WalkSpeed *= Me->GetPace();
    // У склада спокойный ходит с убранным оружием, встревоженный достаёт. На аванпосте оружие всегда в руках, стволом вниз.
    if (bArmed) Me->Arsenal->Unstow(TEXT("Calm")); else Me->Arsenal->Stow(TEXT("Calm"));
    if (To != EObolonGuardMode::Fight) { Me->bAims = false; Me->Arsenal->SetAim(false); Me->Arsenal->SetTrigger(false); }
}

void AObolonGuardBrain::SetGoal(const FVector& At)
{
    Goal = At;
    if (UBlackboardComponent* B = GetBlackboardComponent()) B->SetValueAsVector(TEXT("Goal"), At);
}

// Короткие оклики. Их слышно рядом: издалека строка на экране выдала бы охранника за стеной.
// Строку из набора и того, кому сейчас можно говорить, выбирает UObolonVoices; субтитр — те же слова, пока голос слышен.
void AObolonGuardBrain::Say(const TCHAR* Set)
{
    const ObolonVoice::FSet* S = ObolonVoice::Find(Set);
    UObolonVoices* V = UObolonVoices::Get(this);
    if (!S || !V || !Me) return;
    Sign(S->Call);
    const double Now = GetWorld()->GetTimeSeconds();
    // Крики важнее ворчания: их не глушит только что сказанная фраза.
    const bool bLoud = ObolonVoice::IsLoud(S->Call);
    if (Now - SaidAt < (bLoud ? 1.2 : 3)) return;
    // Перед ним едва стоят: первое слово — об этом. Записи к этим словам нет, только строка на экране.
    if (AObolonPlayer* Player = AObolonPlayer::Get(this); Player && !bLoud && Now - DrunkSaidAt > 45)
        if (const UObolonDrunkComponent* Drunk = UObolonDrunkComponent::Of(Player->GetPawn()); Drunk && Drunk->GetShown() >= 3 && Drunk->GuardLines.Num() && bSees && FVector::Dist(Player->GetPawn()->GetActorLocation(), Me->GetActorLocation()) < 2500)
        {
            SaidAt = DrunkSaidAt = Now;
            Player->Say(FText::Format(FText::FromString(TEXT("{0}: «{1}»")), Me->GetTitle(), FText::FromString(Drunk->GuardLines[FMath::RandHelper(Drunk->GuardLines.Num())])));
            return;
        }
    const AObolonGuardZone* Zone = Me->GetZone();
    const int32 Line = V->Speak(Me, Me->GetVoice(), Set, Zone ? Zone->GetFName() : Me->GetFName());
    if (Line == INDEX_NONE) return;
    SaidAt = Now;
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (*S->Lines[Line] && P && P->GetPawn() && FVector::Dist(P->GetPawn()->GetActorLocation(), Me->GetActorLocation()) < ObolonNoise::RangeOf(bLoud ? ObolonVoice::Shout : ObolonVoice::Mutter))
        P->Say(FText::Format(FText::FromString(TEXT("{0}: «{1}»")), Me->GetTitle(), FText::FromString(S->Lines[Line])));
}

void AObolonGuardBrain::Sign(EObolonCall Call)
{
    if (!Me || Me->bAims) return;
    if (Call == EObolonCall::Demand) Me->Signal(ObolonRider::ESign::Stop, Interest, 1.8f);
    else if (Call == EObolonCall::CallAll || Call == EObolonCall::Lost) Me->Signal(ObolonRider::ESign::Come, Interest, 1.6f);
    else if (Call == EObolonCall::Order || Call == EObolonCall::Flank || Call == EObolonCall::Notice) Me->Signal(ObolonRider::ESign::There, Interest, 1.3f);
}

// Зовёт своих. Услышавшие узнают то место, которое он помнит, а не то, где игрок на самом деле.
void AObolonGuardBrain::Shout() { if (Me) ObolonNoise::Make(Me, Me->GetActorLocation(), ObolonVoice::Shout, TEXT("Shout")); }

const AObolonCharacter* AObolonGuardBrain::Enemy() const
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    return PC ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr;
}

// Стреляет, бьёт или целится именно в него.
bool AObolonGuardBrain::IsThreat(const AObolonCharacter& P) const
{
    const EObolonArmsState Arms = P.Stealth->GetArms();
    if (Arms == EObolonArmsState::Firing || Arms == EObolonArmsState::Melee) return true;
    return Arms == EObolonArmsState::Aiming && (P.GetViewRotation().Vector() | (Me->GetPawnViewLocation() - P.GetPawnViewLocation()).GetSafeNormal()) > .97;
}

void AObolonGuardBrain::Attack(const TCHAR* Phrase)
{
    bHostile = true;
    Awareness = 100;
    AObolonGuardZone* Zone = Me->GetZone();
    if (Zone && Zone->IsOutpost()) { Zone->Resent(); Zone->Rouse(); }
    Say(Phrase);
    SetMode(EObolonGuardMode::Fight);
    Shout();
}

void AObolonGuardBrain::Challenge(const AObolonCharacter& P)
{
    const AObolonGuardZone* Zone = Me->GetZone();
    const bool bOutpost = Zone && Zone->IsOutpost();
    Told = 0;
    // Внутри аванпоста и под прицелом не разговаривают.
    if (bHostile || (bOutpost && (Zone->IsResentful() || Zone->Keeps(P.GetActorLocation()) || IsThreat(P)))) { Attack(TEXT("Enemy")); return; }
    Say(bOutpost ? TEXT("Land") : Mode == EObolonGuardMode::Search ? TEXT("Found") : TEXT("Closed"));
    SetMode(EObolonGuardMode::Warn);
    if (!bOutpost) Shout(); // у забора кричать «все сюда» незачем: гость пока просто идёт мимо
}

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
    // По аванпосту или рядом с ним стреляют: разбираться, кто и зачем, не будут.
    if (bShot && Zone->IsOutpost() && Zone->Off(At) < Zone->GetChase() && Cast<APawn>(By) && Cast<APawn>(By)->IsPlayerControlled()) { bHostile = true; Me->GetZone()->Resent(); Me->GetZone()->Rouse(); }
    if (Mode == EObolonGuardMode::Fight || Mode == EObolonGuardMode::Warn || Mode == EObolonGuardMode::Evade) return;
    if (bShot || (!bStep && Heard >= 4) || Mode == EObolonGuardMode::Search)
    {
        if (Mode != EObolonGuardMode::Search) Say(TEXT("Check"));
        Places = 0;
        ModeTime = 0;
        SetMode(EObolonGuardMode::Search);
        return;
    }
    if (Mode != EObolonGuardMode::Curious) Say(TEXT("Who"));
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
    if (R.Final >= 14 || Me->Stats->GetHealth() < Me->Stats->MaxHealth * .4f) HitAt = GetWorld()->GetTimeSeconds(); // царапина за укрытие не загоняет
    if (AObolonGuardZone* Zone = Me->GetZone(); Zone && Zone->IsOutpost()) Zone->Resent();
    Say(TEXT("Hit"));
    // В бою попадание не сбивает с дела: раненый в укрытии не бросается искать, откуда прилетело.
    if (Mode == EObolonGuardMode::Fight) { Shout(); return; }
    // Ударили рукой или ножом — тот, кто бил, стоит рядом.
    if (By && (R.Kind == EObolonDamageKind::Blunt || R.Kind == EObolonDamageKind::Blade) && FVector::DistSquared(By->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(350.)) { bSees = true; Lost = 0; Interest = By->GetActorLocation(); }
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
    if (bHostile) return Zone && Zone->IsOutpost() ? 4 : 1.6f;
    if (Arms == EObolonArmsState::Firing || Arms == EObolonArmsState::Melee) return To.Size() < 3000 ? 1.4f : .6f;
    if (Arms == EObolonArmsState::Aiming && (P.GetViewRotation().Vector() | To.GetSafeNormal()) > .97) return 1.4f;
    const float Off = Zone ? Zone->Off(P.GetActorLocation()) : 1e6f;
    const bool bOutpost = Zone && Zone->IsOutpost();
    if (Off <= 0) return (Arms >= EObolonArmsState::InHands ? 1.25f : 1) * (bOutpost ? 3 : 1);
    if (bOutpost && Zone->IsResentful() && Off < Zone->GetChase()) return 3; // этого уже знают
    // Полоса у забора. Кто проносится мимо, того провожают взглядом: пока окликнешь, он уже проехал.
    if (Zone && Off <= Zone->GetBand()) { if (P.GetVelocity().Size2D() > 650) Cap = 60; return 1.8f; }
    // Снаружи: крадётся у забора или идёт с оружием в руках — присматривает, но не поднимает тревогу.
    Cap = 45;
    if (Bored > 0) return 0;
    if (bOutpost && Off < Zone->GetBand() + 2500) return .5f;
    if (Off < 700 && P.bIsCrouched) return .5f;
    if (Off < 1500 && Arms >= EObolonArmsState::InHands) return .4f;
    return 0;
}

void AObolonGuardBrain::Look(float Dt, AObolonCharacter* P)
{
    const bool bWas = bSees;
    bSees = false;
    float Strength = 0;
    if (P && !P->Stats->IsDead() && !Me->Effects->IsStunned() && Me->GetRest() != ObolonRider::ERest::Sleep) // спящий только слышит
    {
        FActorPerceptionBlueprintInfo Info;
        GetPerceptionComponent()->GetActorsPerception(P, Info);
        for (const FAIStimulus& S : Info.LastSensedStimuli)
            if (S.Type == UAISense::GetSenseID<UAISense_Sight>() && S.IsActive() && S.GetAge() < .6f) { bSees = true; Strength = S.Strength; }
        // Вплотную врага не теряют и за спиной: его слышно.
        if (!bSees && bHostile && Me->IsAwake() && FVector::DistSquared(P->GetActorLocation(), Me->GetActorLocation()) < 300 * 300 && ObolonCombat::IsClear(GetWorld(), Me->GetPawnViewLocation(), P->GetChest(), Me, P)) { bSees = true; Strength = 1; }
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
    // За укрытием он не видит врага сам: это ещё не значит, что тот пропал.
    const bool bDucks = Mode == EObolonGuardMode::Fight && Play.Step != EPlay::Open && Play.Step != EPlay::Peek;
    Lost += bDucks ? Dt * .3f : Dt;
    if (bWas && Mode == EObolonGuardMode::Fight && !bDucks) Say(TEXT("Gone"));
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
        Say(TEXT("Body"));
        SetMode(EObolonGuardMode::Search);
        Shout();
        return;
    }
}

// Присмотрелся и возвращается к делу. Человек на месте, но за забором и ничего не делает: стоять над ним всю смену незачем.
void AObolonGuardBrain::Dismiss()
{
    if (bSees) Bored = 40;
    Say(bSees ? TEXT("Leave") : TEXT("Nobody"));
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
    else if (!bWait && bPaused) { ResumeMove(GetCurrentMoveRequestID()); Reroute(); } // створка встала — может быть, как раз поперёк пути
}

void AObolonGuardBrain::Reroute()
{
    UObolonGuardFeet* Feet = Cast<UObolonGuardFeet>(GetPathFollowingComponent());
    AObolonGuardZone* Zone = Me->GetZone();
    if (!Feet || !Zone || Feet->GetStatus() != EPathFollowingStatus::Moving || !Feet->GetPath().IsValid() || Feet->GetPath()->GetPathPoints().Num() < 2) return;
    TArray<FVector> Points;
    const bool bHops = !Over.IsEmpty();
    if (Zone->GetGrid().FindPath(Me->GetActorLocation() - FVector(0, 0, Me->GetSimpleCollisionHalfHeight()), Feet->GetPath()->GetPathPoints().Last().Location, Points, true, bHops ? &Over : nullptr)) Feet->Renew(Points);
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
            if (It->IsDanger() && FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(It->GetRadius() + 120.) && ObolonCombat::IsClear(GetWorld(), Me->GetPawnViewLocation(), It->GetActorLocation() + FVector(0, 0, 12), Me, *It))
            {
                Interest = It->GetActorLocation();
                bReason = true;
                Awareness = FMath::Max(Awareness, 85.f);
                Say(TEXT("Danger"));
                SetMode(EObolonGuardMode::Evade);
                return;
            }
    switch (Mode)
    {
    case EObolonGuardMode::Patrol:
    case EObolonGuardMode::Curious:
        if (Awareness >= 100 && bSees && Player) Challenge(*Player);
        else if (Awareness >= 65 && !bSees) { Places = 0; SetMode(EObolonGuardMode::Search); }
        else if (Awareness >= 38 && bSees && Mode == EObolonGuardMode::Patrol) { Say(TEXT("Who")); SetMode(EObolonGuardMode::Curious); }
        else if (Mode == EObolonGuardMode::Curious && ModeTime > 24) Dismiss(); // не дойти, а смотреть уже не на что
        break;
    case EObolonGuardMode::Search:
        if (bSees && Awareness >= 95 && Player) Challenge(*Player);
        else if (ModeTime > SearchTime && !bSees)
        {
            Say(TEXT("Nobody"));
            Wary = 45;
            Awareness = 15;
            bReason = false;
            Heard = 0;
            SetMode(EObolonGuardMode::Patrol);
        }
        break;
    case EObolonGuardMode::Warn:
    {
        const float Patience = Zone ? Zone->GetPatience() : 7;
        if (Zone && Zone->IsOutpost())
        {
            // Полоса у забора: требует уйти, через 4 секунды ещё раз, потом просто держит на виду. Стреляет, только если гость шагнул внутрь или сам напал.
            const float Off = Player ? Zone->Off(Player->GetActorLocation()) : 1e6f;
            if (bSees && Player && (Off <= 0 || IsThreat(*Player))) { Attack(Off <= 0 ? TEXT("Warned") : TEXT("Aims")); break; }
            if (bSees && Off <= Zone->GetBand() + 50)
            {
                Told += Dt;
                if (Told > 4 && Told - Dt <= 4) Say(TEXT("Last"));
                if (Told > 18) Told = 4 - Dt * .5f; // стоит и смотрит: напомнить
            }
            else if (Off > Zone->GetBand() + 150 && ModeTime > 1.5f)
            {
                Say(TEXT("Leave"));
                Awareness = 20;
                Wary = 45;
                Bored = 8;
                SetMode(EObolonGuardMode::Patrol);
            }
            else if (!bSees && Lost > 5) { Awareness = 30; Wary = 45; SetMode(EObolonGuardMode::Patrol); }
            break;
        }
        const EObolonArmsState Arms = Player && bSees ? Player->Stealth->GetArms() : EObolonArmsState::Away;
        const bool bIn = Player && Zone && Zone->Keeps(Player->GetActorLocation());
        // Гость уходит — время не идёт. Стоит или идёт вглубь — терпение кончается, с оружием в руках быстрее.
        if (bSees && bIn) Told += Dt * (Arms >= EObolonArmsState::InHands ? 1.6f : 1);
        if (bSees && Arms == EObolonArmsState::Aiming && Player && (Player->GetViewRotation().Vector() | (Me->GetPawnViewLocation() - Player->GetPawnViewLocation()).GetSafeNormal()) > .97) Told += Dt * 3;
        if (Arms == EObolonArmsState::Firing || Arms == EObolonArmsState::Melee) Told = Patience;
        if (Told > Patience * .5f && Told - Dt * 2 < Patience * .5f) Say(TEXT("Last"));
        if (Told >= Patience) Attack(TEXT("Warned"));
        else if (!bSees && Lost > 2.5f) { Places = 0; SetMode(EObolonGuardMode::Search); }
        else if (!bIn && ModeTime > 4) { Awareness = 30; Wary = 45; Say(TEXT("Leave")); SetMode(EObolonGuardMode::Patrol); }
        break;
    }
    case EObolonGuardMode::Fight:
        if (!Player || Player->Stats->IsDead()) { bHostile = false; Awareness = 20; Wary = 45; SetMode(EObolonGuardMode::Patrol); }
        else if (Lost > 7) { Places = 0; SetMode(EObolonGuardMode::Search); }
        // Далеко за забором бросают: пост важнее. Но в лицо его теперь знают.
        else if (Zone && Zone->Off(Interest) > Zone->GetChase() && Zone->Off(Me->GetActorLocation()) > 0 && Zone->IsOutpost())
        {
            Say(TEXT("Posts"));
            bHostile = false;
            Awareness = 20;
            Wary = 60;
            SetMode(EObolonGuardMode::Patrol);
        }
        break;
    case EObolonGuardMode::Evade:
        if (ModeTime > 3.6f) { Places = 1; SetMode(bHostile && bSees ? EObolonGuardMode::Fight : EObolonGuardMode::Search); }
        break;
    }
}

void AObolonGuardBrain::Pause(bool bOn, float Yaw)
{
    if (!BrainComponent) return;
    if (bOn) { StopMovement(); Over.Reset(); Play = FPlay(); if (AObolonGuardZone* Zone = Me ? Me->GetZone() : nullptr) Zone->GiveShot(Me); BrainComponent->PauseLogic(TEXT("Down")); return; }
    Facing = FRotator(0, Yaw, 0);
    LookYaw = Yaw;
    BrainComponent->ResumeLogic(TEXT("Down"));
    BrainComponent->RestartLogic();
}

void AObolonGuardBrain::NewRoute()
{
    Stop = 0;
    if (Me) for (int32 I = 1; I < Me->GetRoute().Num(); ++I)
        if (FVector::DistSquared(Me->GetRoute()[I].At, Me->GetActorLocation()) < FVector::DistSquared(Me->GetRoute()[Stop].At, Me->GetActorLocation())) Stop = I;
    if (BrainComponent) BrainComponent->RestartLogic();
}

// На пути низкая преграда: лезет тем же движением, что и герой. Не вышло — запоминает место и идёт в обход.
void AObolonGuardBrain::HopOver(float Dt)
{
    if (Me->Mantle->IsActive()) { HopFor = 0; return; }
    if (Over.IsEmpty() || GetMoveStatus() != EPathFollowingStatus::Moving) { HopFor = 0; return; }
    const FObolonWalkGrid::FHop& H = Over[0];
    const FVector Feet = Me->GetActorLocation() - FVector(0, 0, Me->GetSimpleCollisionHalfHeight());
    if (FVector::Dist2D(Feet, H.From) > 75 || FMath::Abs(Feet.Z - H.From.Z) > 60) return;
    Me->UnCrouch();
    if (Me->Mantle->TryStart((H.To - H.From).GetSafeNormal2D())) { ++Deeds.Hops; Over.RemoveAt(0); HopFor = 0; return; }
    if ((HopFor += Dt) < 1.2f) return;
    UE_LOG(LogTemp, Verbose, TEXT("ObolonGuard: no hop at %s: %s"), *H.From.ToCompactString(), Me->Mantle->GetRefusal());
    if (AObolonGuardZone* Zone = Me->GetZone()) Zone->GetGrid().Ban(H.From);
    Over.Reset();
    HopFor = 0;
    StopMovement();
    Play.bSpot = false;
    if (Mode == EObolonGuardMode::Fight) SetPlay(EPlay::Open);
}

// Двое в проходе между столом и мешками стоят лбом друг к другу, пока один не уступит: на пару секунд они друг друга не держат.
void AObolonGuardBrain::Unjam(float Dt)
{
    if (PassFor > 0 && (PassFor -= Dt) <= 0)
    {
        AObolonGuard* G = Passing.Get();
        if (G && FVector::Dist2D(G->GetActorLocation(), Me->GetActorLocation()) < 60 && !G->IsDead()) PassFor = .3f; // ещё не разошлись
        else { Me->MoveIgnoreActorRemove(G); if (G) G->MoveIgnoreActorRemove(Me); Passing = nullptr; }
    }
    // Открытая створка прижала к стене: отпускает она так же, когда он от неё отошёл.
    if (LeafFor > 0 && (LeafFor -= Dt) <= 0)
    {
        AObolonDoor* D = JamLeaf.Get();
        if (D && D->GetLeafBounds().ExpandBy(45).IsInside(Me->GetActorLocation())) LeafFor = .3f;
        else { Me->MoveIgnoreActorRemove(D); JamLeaf = nullptr; }
    }
    if (!Me->IsAwake() || Me->Mantle->IsActive() || GetMoveStatus() != EPathFollowingStatus::Moving || Me->GetVelocity().SizeSquared2D() > 400) { Jam = 0; return; }
    const float Was = Jam;
    Jam += Dt;
    if (Was < .8f && Jam >= .8f && PassFor <= 0)
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It)
            if (*It != Me && !It->IsDead() && It->IsAwake() && FMath::Abs(It->GetActorLocation().Z - Me->GetActorLocation().Z) < 100 && FVector::Dist2D(It->GetActorLocation(), Me->GetActorLocation()) < 90)
            {
                Passing = *It;
                PassFor = 2;
                Me->MoveIgnoreActorAdd(*It);
                It->MoveIgnoreActorAdd(Me);
                break;
            }
    if (Was < 1.5f && Jam >= 1.5f && LeafFor <= 0)
        for (TActorIterator<AObolonDoor> It(GetWorld()); It; ++It)
            if (It->GetState() == EObolonDoorState::Open && It->GetLeafBounds().ExpandBy(50).IsInside(Me->GetActorLocation()))
            {
                JamLeaf = *It;
                LeafFor = 1.5f;
                Me->MoveIgnoreActorAdd(*It);
                break;
            }
    if (Jam < 4) return;
    if (UE_LOG_ACTIVE(LogTemp, Verbose))
    {
        const FVector At = Me->GetActorLocation(), Next = GetPathFollowingComponent() ? GetPathFollowingComponent()->GetCurrentTargetLocation() : Goal;
        TArray<FHitResult> Hits;
        FComponentQueryParams Skip(TEXT("ObolonJam"), Me);
        GetWorld()->ComponentSweepMulti(Hits, Me->GetCapsuleComponent(), At, At + (Next - At).GetSafeNormal2D() * 40, Me->GetCapsuleComponent()->GetComponentQuat(), Skip);
        FString By;
        for (const FHitResult& H : Hits) By += FString::Printf(TEXT(" %s.%s at %s%s"), *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()), *H.ImpactPoint.ToCompactString(), H.bStartPenetrating ? TEXT(" inside") : TEXT(""));
        UE_LOG(LogTemp, Verbose, TEXT("ObolonGuard: %s jammed at %s, goal %s, next %s, blocked by%s"), *Me->GetId().ToString(), *At.ToCompactString(), *Goal.ToCompactString(), *Next.ToCompactString(), By.IsEmpty() ? TEXT(" nothing") : *By);
    }
    Jam = 0;
    if (Mode == EObolonGuardMode::Patrol && !Me->GetRoute().IsEmpty()) Stop = (Stop + 1) % Me->GetRoute().Num();
    StopMovement();
}

void AObolonGuardBrain::Tick(float Dt)
{
    const FObolonGuardCost Cost(FObolonGuardCost::Mind);
    Super::Tick(Dt);
    if (!Me) return;
    if (Me->IsDown()) return;
    HopOver(Dt);
    Unjam(Dt);
    Since += Dt;
    if (Since >= .12f)
    {
        const float Step = FMath::Min(Since, .5f);
        Since = 0;
        AObolonGuardZone* Zone = Me->GetZone();
        if (!Zone && (Zone = Me->FindZone()) != nullptr && Zone->IsOutpost()) SetMode(Mode); // без места он невидимка: ни думать, ни показаться
        const APlayerController* PC = GetWorld()->GetFirstPlayerController();
        const APawn* P = PC ? PC->GetPawn() : nullptr;
        const double OffSq = P && (Me->IsAwake() || Me->GetRoute().IsValidIndex(Me->First)) ? FVector::DistSquared(P->GetActorLocation(), Me->IsAwake() ? Me->GetActorLocation() : Me->GetRoute()[Me->First].At) : 1e30;
        // Далеко — стоит на виду, но не думает и не ходит; ещё дальше его нет совсем. Резерв прячется, пока нет тревоги.
        const bool bOn = Zone && AObolonGuardZone::IsEnabled() && !(Me->IsReserve() && !Me->IsAwake() && !Zone->IsRoused());
        const float Range = Zone ? Zone->GetWakeRange() : 0;
        const bool bWake = bOn && Zone->IsReady() && OffSq < FMath::Square(Me->IsAwake() ? Range + 1500. : double(Range));
        // Проснуться стоит 2–3 мс: вся застава в одном кадре — рывок. По одному за кадр, остальные — в следующих.
        static uint64 LastRise = 0;
        const bool bRise = bWake && !Me->IsAwake();
        if (bRise && LastRise == GFrameCounter && !UObolonPreload::IsOld(TEXT("spawn"))) { Since = .12f; return; }
        if (bRise) LastRise = GFrameCounter;
        Me->Wake(bWake);
        if (!Me->IsAwake()) Me->Appear(bOn && !Me->IsReserve() && OffSq < FMath::Square(Me->IsShown() ? 26000. : 24000.));
        auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
        // Ночью часть обходит посты с фонарём. В бою и на отдыхе он погашен.
        const AObolonCity* City = Me->IsAwake() && Zone && Zone->IsOutpost() ? AObolonCity::Get(this) : nullptr;
        const bool bNight = City && (City->GetHours() > 20.5f || City->GetHours() < 5.5f);
        Me->SetTorch(bNight && Me->IsAwake() && Zone && Zone->IsOutpost() && Mode != EObolonGuardMode::Fight && !Me->IsSettled() && !Me->HoldsPost() && GetTypeHash(Me->GetId()) % 2 == 0);
        if (Me->IsAwake() && AObolonGuardZone::IsEnabled()) { Think(Step); if (All) All->Report(Me, Awareness, GetAlert()); }
        else if (All) All->Forget(Me);
    }
    if (!Back.IsZero() && Me->IsAwake()) Me->AddMovementInput(Back, .8f);
    if (Mode == EObolonGuardMode::Fight && Me->IsAwake()) Shoot(Dt);
}

// Поворачивается, как человек, а не мгновенно.
void AObolonGuardBrain::UpdateControlRotation(float Dt, bool bUpdatePawn)
{
    if (!Me || !Me->IsAwake() || Me->IsDown() || Me->IsActing()) return;
    const FVector Eye = Me->GetPawnViewLocation(), V = Me->GetVelocity();
    FRotator To(0, LookYaw, 0);
    // К укрытию бежит лицом по ходу, в остальное время держит врага перед собой, даже когда сам за укрытием.
    const bool bFights = Mode == EObolonGuardMode::Fight;
    const bool bTarget = (bFights && !Play.bRuns && Lost < 6) || (Mode == EObolonGuardMode::Warn && (bSees || Lost < 1.5f));
    if (bTarget) To = (Interest + FVector(0, 0, 30) - Eye).Rotation();
    else if (V.SizeSquared2D() > 900 && Back.IsZero()) { To.Yaw = V.Rotation().Yaw; LookYaw = To.Yaw; }
    const float Rate = bTarget ? (Play.Step == EPlay::Close ? 540 : 320) : V.SizeSquared2D() > 900 ? 260 : 130;
    Facing.Yaw = FMath::FixedTurn(FRotator::ClampAxis(Facing.Yaw), FRotator::ClampAxis(To.Yaw), Rate * Dt);
    Facing.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(Facing.Pitch), FMath::Clamp(FRotator::NormalizeAxis(To.Pitch), -60., 60.), Dt, 6);
    SetControlRotation(Facing);
    if (bUpdatePawn) Me->FaceRotation(Facing, Dt);
}

// ---------------------------------------------------------------- Действия

// Стрелок на крыше и начальник в кабинете на шум не сбегаются: обходят свои места и ждут, что придут к ним. Next — которое по близости к шуму.
FVector AObolonGuardBrain::Post(int32 Next) const
{
    TArray<FVector> At;
    for (const AObolonGuard::FStop& S : Me->GetRoute()) At.Add(S.At);
    if (At.IsEmpty()) return Me->GetActorLocation();
    At.Sort([this](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Interest) < FVector::DistSquared2D(B, Interest); });
    return At[Next % At.Num()];
}

void AObolonGuardBrain::Begin(EAct Act)
{
    if (!Me) return;
    AObolonGuardZone* Zone = Me->GetZone();
    switch (Act)
    {
    case EAct::NextStop: SetGoal(Me->GetRoute()[Stop].At); break;
    case EAct::Pause:
    {
        const AObolonGuard::FStop& S = Me->GetRoute()[Stop];
        ++Stops;
        if (S.Yaw > -360) LookYaw = S.Yaw;
        if (S.Rest != ObolonRider::ERest::None && Wary <= 0 && FVector::Dist2D(S.At, Me->GetActorLocation()) < 130) Me->Rest(S.Rest, S.Seat);
        Stop = (Stop + 1) % Me->GetRoute().Num();
        break;
    }
    case EAct::Turn: StopMovement(); LookYaw = (Interest - Me->GetActorLocation()).Rotation().Yaw; break;
    case EAct::GoSee:
    {
        if (Me->HoldsPost()) { SetGoal(Post(0)); break; }
        // За забор аванпоста на каждый шорох не выходят: смотрит с поста.
        if (Zone && Zone->IsOutpost() && Zone->Off(Interest) > 0) { SetGoal(Me->GetActorLocation()); break; }
        // К человеку не вплотную: на его место не встать, и охранник топтался бы рядом без конца.
        const FVector To = (Interest - Me->GetActorLocation()) * FVector(1, 1, 0);
        SetGoal(bSees ? Interest - To.GetSafeNormal() * FMath::Min(To.Size(), 240.) : Interest);
        break;
    }
    case EAct::LookAround: LookYaw = Me->HoldsPost() ? (Interest - Me->GetActorLocation()).Rotation().Yaw : Me->GetActorRotation().Yaw; break;
    case EAct::NextPlace:
    {
        // Сначала — где видел или слышал в последний раз, дальше — места вокруг.
        FVector At = Interest;
        if (Me->HoldsPost()) At = Post(Places++);
        else if (Places++ > 0 && Zone) Zone->GetGrid().Around(Interest, 250, 1100, At);
        SetGoal(At);
        break;
    }
    case EAct::Warn: StopMovement(); break;
    case EAct::Fight: StopMovement(); Play = FPlay(); Play.bThrown = false; break;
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
    {
        const AObolonGuard::FStop& S = Me->GetRoute()[(Stop + Me->GetRoute().Num() - 1) % Me->GetRoute().Num()];
        // Стоит и оглядывается. Сидит или спит — с места не вертится.
        if (Me->GetRest() == ObolonRider::ERest::None) LookYaw += FMath::Cos(T * .9f) * 38 * Dt;
        if (T <= S.Wait) return false;
        Me->Rest(ObolonRider::ERest::None, 0);
        return !Me->IsSettled();
    }
    case EAct::Turn: LookYaw = (Interest - Me->GetActorLocation()).Rotation().Yaw; return T > 1.3f;
    case EAct::LookAround:
        LookYaw += FMath::Cos(T * 1.3f) * 85 * Dt;
        if (T < (Mode == EObolonGuardMode::Search ? 2.4f : 4.2f)) return false;
        if (Mode == EObolonGuardMode::Curious) Dismiss();
        return true;
    case EAct::Warn:
        if (Me->GetZone() && Me->GetZone()->IsOutpost()) { StopMovement(); return false; } // стоит, где стоял: к забору его не выманить
        // Держится в нескольких шагах и не выпускает из виду.
        if (const double Off = FVector::Dist2D(Interest, Me->GetActorLocation()); Off > 650 && GetMoveStatus() == EPathFollowingStatus::Idle) MoveToLocation(Interest, 450, false, false, false, false);
        else if (Off < 420) StopMovement();
        return false;
    case EAct::Fight: return Battle(Dt);
    }
    return true;
}

void AObolonGuardBrain::End(EAct Act)
{
    if (Act == EAct::Warn || Act == EAct::Fight) StopMovement();
    if (Me && Act == EAct::Pause) Me->Rest(ObolonRider::ERest::None, 0);
    if (Act != EAct::Fight || !Me) return;
    Me->UnCrouch();
    Play.bRuns = false;
    if (AObolonGuardZone* Zone = Me->GetZone()) Zone->GiveShot(Me);
}

// Запрос приходит без сетки движка (в городе её нет): путь по сетке зоны кладётся в обычный FNavigationPath, дальше его ведёт UPathFollowingComponent.
void AObolonGuardBrain::FindPathForMoveRequest(const FAIMoveRequest& Move, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const
{
    AObolonGuardZone* Zone = Me ? Me->GetZone() : nullptr;
    TArray<FVector> Points;
    // Перелезает только в деле: патруль ходит вокруг.
    const bool bHops = Mode == EObolonGuardMode::Fight || Mode == EObolonGuardMode::Evade || (Mode == EObolonGuardMode::Search && bHostile);
    Over.Reset();
    if (!Zone || !Zone->GetGrid().FindPath(Query.StartLocation, Query.EndLocation, Points, true, bHops ? &Over : nullptr)) return;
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
