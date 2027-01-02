#include "ObolonGuide.h"
#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonDaylight.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonGuard.h"
#include "ObolonMountComponent.h"
#include "ObolonVendor.h"
#include "ObolonWeapon.h"
#include "ObolonVan.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<int32> CVarObolonDev(TEXT("Obolon.Dev"), 0, TEXT("Режим разработки: 1 — контрольные точки тестовой трассы и места 1–9 на карте и в городе"));

bool UObolonGuide::IsDevelop()
{
    static const bool bKey = FParse::Param(FCommandLine::Get(), TEXT("ObolonDev"));
    return bKey || CVarObolonDev.GetValueOnGameThread() > 0;
}

UObolonGuide::UObolonGuide()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = .05f;
}

UObolonGuide* UObolonGuide::Get(const UObject* Context)
{
    const AObolonPlayer* P = AObolonPlayer::Get(Context);
    return P ? P->Guide : nullptr;
}

void UObolonGuide::BeginPlay()
{
    Super::BeginPlay();
    if (!AObolonCity::Get(this)) { SetComponentTickEnabled(false); return; } // карта движения и район: ни мест, ни дорог
    LoadPlaces();
    Loading = Async(EAsyncExecution::ThreadPool, [File = FObolonWays::DefaultFile()] { return FObolonWays::Load(File); });
}

void UObolonGuide::EndPlay(const EEndPlayReason::Type Reason)
{
    // Задачи держат свои данные сами; дождаться их нужно только затем, чтобы модуль не выгрузился раньше.
    if (Loading.IsValid()) Loading.Wait();
    if (Search.IsValid()) Search.Wait();
    Super::EndPlay(Reason);
}

void UObolonGuide::LoadPlaces()
{
    FString Text;
    TArray<TSharedPtr<FJsonValue>> Rows_;
    const FString File = FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/MapPlaces.json");
    if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows_)) { UE_LOG(LogTemp, Error, TEXT("%s: missing or damaged"), *File); return; }
    static const TCHAR* Kinds[] = {TEXT("Home"), TEXT("Trader"), TEXT("Outpost"), TEXT("Metro"), TEXT("Landmark"), TEXT("Workbench"), TEXT("Armory"), TEXT("Hitch"), TEXT("Dock")};
    for (const auto& V : Rows_)
    {
        const TSharedPtr<FJsonObject> O = V->AsObject();
        FString Kind, Id, See, Zone;
        if (!O || !O->TryGetStringField(TEXT("Kind"), Kind) || !O->TryGetStringField(TEXT("Id"), Id)) continue;
        int32 K = 0;
        while (K < UE_ARRAY_COUNT(Kinds) && Kind != Kinds[K]) ++K;
        if (K == UE_ARRAY_COUNT(Kinds)) { UE_LOG(LogTemp, Error, TEXT("%s: unknown kind %s"), *File, *Kind); continue; }
        FObolonPlace& P = Places.AddDefaulted_GetRef();
        P.Id = FName(Id);
        P.Kind = EObolonPlace(K);
        P.Name = O->GetStringField(TEXT("Name"));
        P.At = FVector2D(O->GetNumberField(TEXT("X")), O->GetNumberField(TEXT("Y")));
        if (O->TryGetStringField(TEXT("Zone"), Zone)) P.Zone = FName(Zone);
        O->TryGetStringField(TEXT("See"), See);
        P.bClose = See == TEXT("close");
        P.Near = See.StartsWith(TEXT("near:")) ? FCString::Atof(*See.Mid(5)) : See == TEXT("visit") ? 6 : 0;
    }
}

float UObolonGuide::GetFade(const FObolonSeen& S) const
{
    const double Past = GetWorld()->GetTimeSeconds() - S.Time;
    return float(FMath::Clamp((ForgetSeconds - Past) / (ForgetSeconds * .4), 0., 1.));
}

float UObolonGuide::GetSight() const
{
    const APlayerController* PC = Cast<APlayerController>(GetOwner());
    const AObolonCity* City = AObolonCity::Get(this);
    float Out = FMath::Lerp(SightDay, SightNight, City ? FObolonHour::Night(City->GetHours()) : 0.f);
    if (const AObolonCharacter* Me = PC ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr)
        if (const FObolonGearItem* Face = Me->Equipment->GetWorn(EObolonGearSlot::Face); Face && Face->GearID == TEXT("Binoculars")) Out *= BinocularScale;
    // В прицел с увеличением — во столько же раз дальше.
    if (PC && PC->PlayerCameraManager) Out *= FMath::Clamp(FMath::Tan(FMath::DegreesToRadians(35.f)) / FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() / 2)), 1.f, 4.f);
    return Out;
}

void UObolonGuide::Look()
{
    const APlayerController* PC = Cast<APlayerController>(GetOwner());
    const APawn* Me = PC ? PC->GetPawn() : nullptr;
    if (!Me || !PC->PlayerCameraManager) return;
    const double Now = GetWorld()->GetTimeSeconds();
    const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(), Dir = PC->PlayerCameraManager->GetCameraRotation().Vector();
    const float Sight = GetSight() * 100;
    const float Edge = FMath::Cos(FMath::DegreesToRadians(FMath::Min(85.f, PC->PlayerCameraManager->GetFOVAngle() / 2 + 3)));
    const AObolonCharacter* Rider = Cast<AObolonCharacter>(Me);
    const AActor* Under = Rider ? Rider->Mount->GetMount() : nullptr;
    auto Sees = [&](const AActor* Who, const FVector& Head, const FVector& Chest)
    {
        const FVector To = Head - Eye;
        const double Off = To.Size();
        if (Off > Sight || (To | Dir) < Off * Edge) return false;
        // Свой транспорт взгляду не мешает.
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonMapSight), false, Me);
        Q.AddIgnoredActor(Who);
        if (Under) Q.AddIgnoredActor(Under);
        return !GetWorld()->LineTraceTestByChannel(Eye, Head, ECC_Visibility, Q) || !GetWorld()->LineTraceTestByChannel(Eye, Chest, ECC_Visibility, Q);
    };
    auto Mark = [&](const AActor* Who, FObolonSeen::ETone Tone) { Seen.Add(Who, {FVector2D(Who->GetActorLocation()) / 100, Now, Tone}); };
    for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It)
    {
        const AObolonGuard* G = *It;
        if (G->IsDead() || G->IsHidden()) { Seen.Remove(G); continue; }
        const FVector Head = G->GetPawnViewLocation();
        const bool bShoots = G->Arsenal->GetTimeSinceShot() < .6f && FVector::DistSquared(Head, Eye) < FMath::Square(ShotRange * 100);
        if (!bShoots && !Sees(G, Head, G->GetActorLocation())) continue;
        const AObolonGuardBrain* Brain = G->GetBrain();
        const AObolonGuardZone* Zone = G->GetZone();
        const bool bEnemy = bShoots || (Brain && (Brain->IsHostile() || Brain->GetMode() == EObolonGuardMode::Fight || Brain->GetMode() == EObolonGuardMode::Evade)) || (Zone && Zone->IsResentful());
        Mark(G, bEnemy ? FObolonSeen::ETone::Enemy : Brain && Brain->GetMode() == EObolonGuardMode::Warn ? FObolonSeen::ETone::Warns : FObolonSeen::ETone::Calm);
    }
    for (TActorIterator<AObolonVendor> It(GetWorld()); It; ++It)
        if (!It->IsHidden() && Sees(*It, It->GetActorLocation() + FVector(0, 0, 165), It->GetActorLocation() + FVector(0, 0, 110))) Mark(*It, FObolonSeen::ETone::Calm);
    for (auto It = Seen.CreateIterator(); It; ++It) if (!It.Key().IsValid() || Now - It.Value().Time > ForgetSeconds) It.RemoveCurrent();
}

void UObolonGuide::Learn(const FVector2D& Me)
{
    for (const FObolonPlace& P : Places)
    {
        if (P.Near > 0 && FVector2D::DistSquared(P.At, Me) < FMath::Square(double(P.Near))) State.Known.AddUnique(P.Id);
        if (!P.Zone.IsNone() && AObolonGuardZone::IsFree(this, P.Zone)) Cleared.Add(P.Id);
        else Cleared.Remove(P.Id);
    }
}

const FObolonPlace* UObolonGuide::NearestOutpost(const FVector2D& From) const
{
    const FObolonPlace* Best = nullptr;
    for (const FObolonPlace& P : Places)
        if (P.Kind == EObolonPlace::Outpost && Knows(P) && !IsCleared(P) && (!Best || FVector2D::DistSquared(P.At, From) < FVector2D::DistSquared(Best->At, From))) Best = &P;
    return Best;
}

FString UObolonGuide::GetGoalName() const
{
    const FObolonPlace* P = State.Place.IsNone() ? nullptr : FindPlace(State.Place);
    return P ? P->Name : FString();
}

void UObolonGuide::SetGoal(const FVector2D& At, FName Place)
{
    State.bGoal = true;
    State.Goal = At;
    State.Place = Place;
    Route = FObolonRoute();
    Tail.Reset();
    bStale = true;
    NextSearch = 0;
    if (const APlayerController* PC = Cast<APlayerController>(GetOwner()); PC && PC->GetPawn()) Left = FVector2D::Distance(FVector2D(PC->GetPawn()->GetActorLocation()) / 100, At);
}

void UObolonGuide::ClearGoal()
{
    State.bGoal = false;
    State.Place = NAME_None;
    Route = FObolonRoute();
    Tail.Reset();
    Left = 0;
}

void UObolonGuide::SetState(const FObolonGuideState& To)
{
    State = To;
    Seen.Reset();
    Route = FObolonRoute();
    Tail.Reset();
    bStale = true;
    NextSearch = 0;
}

double UObolonGuide::Project(const FVector2D& Me, bool bAll)
{
    const TArray<FVector2D>& L = Route.Line;
    double Best = 1e18;
    const int32 From = bAll ? 0 : FMath::Max(0, Leg - 2), To = bAll ? L.Num() - 1 : FMath::Min(L.Num() - 1, Leg + 40);
    for (int32 K = From; K < To; ++K)
    {
        const FVector2D D = L[K + 1] - L[K];
        const double Share = D.IsNearlyZero() ? 0 : FMath::Clamp(FVector2D::DotProduct(Me - L[K], D) / D.SizeSquared(), 0., 1.);
        const FVector2D Q = L[K] + D * Share;
        // Дорога может пройти рядом сама с собой: при равном расстоянии остаётся прежнее место.
        if (const double Off = FVector2D::DistSquared(Me, Q); Off < Best - .01) { Best = Off; Leg = K; On = Q; }
    }
    return FMath::Sqrt(Best);
}

void UObolonGuide::Lead(const FVector2D& Me)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Loading.IsValid() && Loading.IsReady()) { Ways = Loading.Consume(); bStale = true; }
    if (Search.IsValid() && Search.IsReady())
    {
        FObolonRoute Found = Search.Consume();
        // Пока искали, цель могли сменить или снять.
        if (State.bGoal && Asked == State.Goal)
        {
            Route = MoveTemp(Found);
            Tail.SetNumZeroed(Route.Line.Num());
            for (int32 K = Route.Line.Num() - 2; K >= 0; --K) Tail[K] = Tail[K + 1] + FVector2D::Distance(Route.Line[K], Route.Line[K + 1]);
            Leg = 0;
            UE_LOG(LogTemp, Verbose, TEXT("Route: %s, %d points, %.0f m, %.1f ms"), Route.bOk ? TEXT("found") : TEXT("none"), Route.Line.Num(), Route.Length, Route.Millis);
        }
    }
    if (!State.bGoal) return;
    // Цель в глубине дома: подойти можно только к концу пути.
    const bool bEnds = Route.bOk && Mode == EObolonWayMode::Foot && Route.Rest != INDEX_NONE && FVector2D::Distance(Route.Line[Route.Rest], State.Goal) < 40;
    if (FVector2D::Distance(Me, State.Goal) < ArriveRange || (bEnds && FVector2D::Distance(Me, Route.Line[Route.Rest]) < 3))
    {
        const FString Name = GetGoalName();
        ClearGoal();
        if (AObolonPlayer* P = Cast<AObolonPlayer>(GetOwner())) P->Say(FText::FromString(Name.IsEmpty() ? FString(TEXT("Цель достигнута")) : TEXT("Цель достигнута: ") + Name));
        return;
    }
    double Off = 0;
    if (Route.bOk)
    {
        Off = Project(Me, false);
        if (Off > OffRoute) Off = Project(Me, true);
        Left = Off + FVector2D::Distance(On, Route.Line[Leg + 1]) + Tail[Leg + 1];
    }
    else Left = FVector2D::Distance(Me, State.Goal);
    if (Search.IsValid()) return; // линия ещё старая: по ней нельзя судить, что путь снова пора искать
    if (Mode != AskedMode || Off > OffRoute) bStale = true;
    if (!bStale || !Ways || Now < NextSearch) return;
    bStale = false;
    NextSearch = Now + 1.5;
    Asked = State.Goal;
    AskedMode = Mode;
    ++Searches;
    Search = Async(EAsyncExecution::ThreadPool, [W = Ways, Me, To = State.Goal, M = Mode] { return W->Find(Me, To, M); });
}

void UObolonGuide::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function)
{
    Super::TickComponent(Dt, Type, Function);
    const APlayerController* PC = Cast<APlayerController>(GetOwner());
    const AObolonCity* City = AObolonCity::Get(this);
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn || !City || !City->IsLoaded() || City->IsHolding()) return;
    const AObolonCharacter* Who = Cast<AObolonCharacter>(Pawn);
    const IObolonMountable* Ride = Who && Who->Mount->IsMounted() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr;
    Mode = !Ride ? EObolonWayMode::Foot : Ride->GetKind() == EObolonMountKind::Car ? EObolonWayMode::Car : EObolonWayMode::Ride;
    const FVector2D Me = FVector2D(Pawn->GetActorLocation()) / 100;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now >= NextLook) { NextLook = Now + .2; Look(); }
    if (Now >= NextLearn) { NextLearn = Now + 1; Learn(Me); }
    Lead(Me);
}
