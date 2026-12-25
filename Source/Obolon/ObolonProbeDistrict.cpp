// Автопроверка района Obolon_District: пути ИИ, помещения, крыши, укрытия стрельбой, видимость башни,
// проезд машины, граница и игра ботом. Данные района — Content/District/District.json (пишет Tools/UE_District.py).
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonDummy.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Algo/Reverse.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

struct FObolonDistrict
{
    struct FPoint { FString Name, Kind; FVector P; };
    struct FCover { FString Site, Name; FVector P, Threat; float H = 0; };
    struct FSite { FString Name, Key; FVector C; float R = 0; int32 Listed = 0; };
    struct FStop { FVector P; FString Do, Note; };
    struct FRoom { FString Name; FVector Door, Inside, Top; };
    struct FRoad { FString Name; bool bAlongY = false; float C = 0, From = 0, To = 0; int32 Lanes = 2; };
    struct FZone { FString Key, Name; FBox2D Rect; };
    struct FClimb { FString Name; FVector Start; TArray<FVector> Path; };
    struct FTask { int32 Kind = 0, Index = 0; };   // 0 — точка, 1 — бой у места, 2 — маршрут по крышам

    TArray<FPoint> Pois, Landmarks, Dummies;      // у мишеней Kind — буква места боя
    TArray<FCover> Covers;
    TArray<FSite> Sites;
    TArray<FStop> Route;
    TArray<FRoom> Rooms;
    TArray<FClimb> Climbs;
    TArray<FRoad> Roads;
    TArray<FZone> Zones;
    FVector Start = FVector::ZeroVector, Tower = FVector::ZeroVector;
    float StartYaw = 0, G = 17;

    // Ходьба бота: путь по сетке навигации или напрямик.
    TArray<FVector> Path;
    FVector Goal = FVector::ZeroVector, From = FVector::ZeroVector;
    FString GoalName;
    int32 At = 0, Replans = 0;
    float Limit = 0, Elapsed = 0, BestLeft = 0, SinceBetter = 0, SpaceLeft = 0, HopWait = 0, Length = 0, Straight = 0;
    bool bNav = true, bEdgeJump = false, bJumped = false;

    // Общие счётчики проверок.
    float T0 = 0, T1 = 0, Low = 0, Health0 = 0;
    bool bOk = true;
    int32 Fails = 0;
    FString Note;
    TWeakObjectPtr<AObolonDummy> Target;

    // Игра ботом.
    TArray<FTask> Tasks;
    TArray<TWeakObjectPtr<AObolonDummy>> Targets;
    int32 TaskAt = 0, Phase = 0, RouteAt = 0, TargetAt = 0;
    bool bWalking = false;
    FKey TapKey;
    float PlayTime = 0, PlayLimit = 0, PhaseTime = 0, ShootTime = 0, TapLeft = 0, Closer = 0;
    float SampleWait = 0, Air = 0, Blind = 0, BlindMax = 0, Walked = 0;
    FVector BlindAt = FVector::ZeroVector, LastPos = FVector::ZeroVector;
    int32 Seen = 0, SeenTower = 0, SeenAny = 0, Legs = 0, Fights = 0, Roofs = 0, Kills = 0, Missed = 0;
    int32 Stuck = 0, Unreached = 0, Falls = 0, Detours = 0, Shots0 = 0;
    TMap<FString, float> ZoneTime;
    TArray<FString> Events;
};

namespace ObolonDistrictProbe
{
    constexpr float StandHalf = 90;   // полувысота капсулы стоя

    FVector Vec(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
    {
        const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
        if (!O.IsValid() || !O->TryGetArrayField(Field, A) || A->Num() < 2) return FVector::ZeroVector;
        return FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), A->Num() > 2 ? (*A)[2]->AsNumber() : 0.0) * 100;
    }

    FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
    {
        FString S;
        if (O.IsValid()) O->TryGetStringField(Field, S);
        return S;
    }

    FString Metres(const FVector& P) { return FString::Printf(TEXT("(%.0f, %.0f, %.1f)"), P.X / 100, P.Y / 100, P.Z / 100); }

    FString Label(const AActor* A)
    {
        if (!A) return TEXT("?");
#if WITH_EDITOR
        return A->GetActorLabel();
#else
        return A->GetName();
#endif
    }

    bool Load(FObolonDistrict& D)
    {
        FString Text;
        if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("District/District.json")))) return false;
        TSharedPtr<FJsonObject> J;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid()) return false;
        auto List = [&J](const TCHAR* Field)
        {
            TArray<TSharedPtr<FJsonObject>> Out;
            const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
            if (J->TryGetArrayField(Field, A)) for (const TSharedPtr<FJsonValue>& V : *A) Out.Add(V->AsObject());
            return Out;
        };
        D.G = J->GetNumberField(TEXT("g")) * 100;
        for (const auto& O : List(TEXT("pois"))) D.Pois.Add({Str(O, TEXT("name")), Str(O, TEXT("kind")), Vec(O, TEXT("p"))});
        for (const auto& O : List(TEXT("landmarks"))) D.Landmarks.Add({Str(O, TEXT("name")), Str(O, TEXT("zone")), Vec(O, TEXT("p"))});
        for (const auto& O : List(TEXT("dummies"))) D.Dummies.Add({FString(), Str(O, TEXT("site")), Vec(O, TEXT("p"))});
        for (const auto& O : List(TEXT("covers")))
            D.Covers.Add({Str(O, TEXT("site")), Str(O, TEXT("name")), Vec(O, TEXT("p")), Vec(O, TEXT("threat")), float(O->GetNumberField(TEXT("h")) * 100)});
        for (const auto& O : List(TEXT("sites")))
        {
            FObolonDistrict::FSite S;
            S.Name = Str(O, TEXT("name"));
            S.Key = S.Name.StartsWith(TEXT("Бой ")) ? S.Name.Mid(4, 1) : FString();
            S.C = Vec(O, TEXT("c"));
            S.C.Z = D.G;
            S.R = O->GetNumberField(TEXT("r")) * 100;
            S.Listed = O->GetArrayField(TEXT("approaches")).Num();
            D.Sites.Add(S);
        }
        for (const auto& O : List(TEXT("route"))) D.Route.Add({Vec(O, TEXT("p")), Str(O, TEXT("do")), Str(O, TEXT("note"))});
        for (const auto& O : List(TEXT("climbs")))
        {
            FObolonDistrict::FClimb C{Str(O, TEXT("name")), Vec(O, TEXT("start"))};
            for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("path")))
            {
                const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray();
                C.Path.Add(FVector(P[0]->AsNumber(), P[1]->AsNumber(), P[2]->AsNumber()) * 100);
            }
            D.Climbs.Add(C);
        }
        for (const auto& O : List(TEXT("interiors"))) D.Rooms.Add({Str(O, TEXT("name")), Vec(O, TEXT("door")), Vec(O, TEXT("inside")), Vec(O, TEXT("top"))});
        for (const auto& O : List(TEXT("roads")))
            D.Roads.Add({Str(O, TEXT("name")), Str(O, TEXT("axis")) == TEXT("Y"), float(O->GetNumberField(TEXT("c")) * 100),
                float(O->GetNumberField(TEXT("from")) * 100), float(O->GetNumberField(TEXT("to")) * 100), int32(O->GetNumberField(TEXT("lanes")))});
        for (const auto& Pair : J->GetObjectField(TEXT("zones"))->Values)
        {
            const TSharedPtr<FJsonObject> Z = Pair.Value->AsObject();
            const TArray<TSharedPtr<FJsonValue>>& R = Z->GetArrayField(TEXT("rect"));
            D.Zones.Add({Pair.Key, Str(Z, TEXT("name")), FBox2D(FVector2D(R[0]->AsNumber(), R[2]->AsNumber()) * 100, FVector2D(R[1]->AsNumber(), R[3]->AsNumber()) * 100)});
        }
        const TSharedPtr<FJsonObject> Start = J->GetObjectField(TEXT("start"));
        D.Start = Vec(Start, TEXT("p"));
        D.StartYaw = Start->GetNumberField(TEXT("yaw"));
        const TSharedPtr<FJsonObject> Tower = J->GetObjectField(TEXT("tower"));
        D.Tower = Vec(Tower, TEXT("p"));
        D.Tower.Z = Tower->GetNumberField(TEXT("top")) * 100 - 4000;   // середина зелёной короны, под шпилем
        return D.Pois.Num() > 0 && D.Route.Num() > 1;
    }

    FString ZoneOf(const FObolonDistrict& D, const FVector& P)
    {
        for (const auto& Z : D.Zones) if (Z.Rect.IsInside(FVector2D(P))) return Z.Key;
        return TEXT("edge");
    }

    FString ZoneName(const FObolonDistrict& D, const FString& Key)
    {
        for (const auto& Z : D.Zones) if (Z.Key == Key) return Z.Name;
        return TEXT("окраина");
    }

    /** Видна ли корона башни: луч доходит до неё или упирается в саму башню выше 100 м. */
    bool SeesTower(const UWorld* W, const FObolonDistrict& D, const FVector& Eye, const AActor* Ignore)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeTower), true, Ignore);
        FHitResult H;
        if (!W->LineTraceSingleByChannel(H, Eye, D.Tower, ECC_Visibility, Q)) return true;
        return FVector::Dist2D(H.ImpactPoint, D.Tower) < 2000 && H.ImpactPoint.Z > 10000;
    }

    /** Виден ли верх ориентира (метр ниже верхней точки). */
    bool SeesMark(const UWorld* W, const FVector& Eye, const FVector& Mark, const AActor* Ignore)
    {
        const FVector To = Mark - FVector(0, 0, 100);
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeMark), true, Ignore);
        FHitResult H;
        return !W->LineTraceSingleByChannel(H, Eye, To, ECC_Visibility, Q) || FVector::Dist(H.ImpactPoint, To) < 800;
    }

    bool SeesAnyMark(const UWorld* W, const FObolonDistrict& D, const FVector& Eye, const AActor* Ignore)
    {
        if (SeesTower(W, D, Eye, Ignore)) return true;
        for (const auto& L : D.Landmarks) if (SeesMark(W, Eye, L.P, Ignore)) return true;
        return false;
    }
}
namespace ODP = ObolonDistrictProbe;

// ---------------------------------------------------------------- Ходьба бота

void AObolonProbe::Teleport(const FVector& Feet, float Yaw)
{
    ReleaseAll();
    AObolonCharacter* P = Me();
    if (P->bIsCrouched) P->UnCrouch();
    P->GetCharacterMovement()->StopMovementImmediately();
    P->SetActorLocation(Feet + FVector(0, 0, ODP::StandHalf + 3), false, nullptr, ETeleportType::TeleportPhysics);
    PC->SetControlRotation(FRotator(0, Yaw, 0));
    P->FaceRotation(FRotator(0, Yaw, 0));
    P->ResetView();
    P->Stats->Refill();
    if (District) District->LastPos = P->GetActorLocation();
}

void AObolonProbe::Halt() { ReleaseAll(); }

bool AObolonProbe::CanSee(const FVector& From, const FVector& To, const AActor* Ignore) const
{
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeSee), true, Me());
    if (Ignore) Q.AddIgnoredActor(Ignore);
    FHitResult H;
    return !GetWorld()->LineTraceSingleByChannel(H, From, To, ECC_Visibility, Q);
}

/** Прокладывает путь. bNav — по сетке навигации (как пойдёт ИИ), иначе напрямик. Возвращает false, если полного пути нет. */
bool AObolonProbe::Walk(const FVector& To, float Limit, bool bNav, bool bEdgeJump)
{
    FObolonDistrict& D = *District;
    const FVector From = Me()->GetActorLocation();
    D.Path.Reset();
    D.Goal = To;
    D.From = From - FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    D.At = D.Replans = 0;
    D.Elapsed = D.SinceBetter = D.HopWait = 0;
    D.BestLeft = 1e12f;
    D.Limit = Limit;
    D.bNav = bNav;
    D.bEdgeJump = bEdgeJump;
    D.bJumped = false;
    D.Straight = D.Length = FVector::Dist2D(From, To);
    bool bFull = true;
    if (bNav)
    {
        FVector Goal = To + FVector(0, 0, 50);
        FNavLocation OnMesh;
        UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
        if (NavSys && NavSys->ProjectPointToNavigation(Goal, OnMesh, FVector(300, 300, 250))) Goal = OnMesh.Location;
        UNavigationPath* Nav = UNavigationSystemV1::FindPathToLocationSynchronously(this, From, Goal, Me());
        bFull = Nav && Nav->IsValid() && !Nav->IsPartial() && Nav->PathPoints.Num() > 1;
        if (Nav && Nav->IsValid() && Nav->PathPoints.Num() > 1)
        {
            D.Path = Nav->PathPoints;
            D.Path.RemoveAt(0);
            D.Length = Nav->GetPathLength();
        }
    }
    if (D.Path.IsEmpty() || FVector::Dist2D(D.Path.Last(), To) > 150) D.Path.Add(To);   // остаток — напрямик
    if (D.Straight < 150 && FMath::Abs(From.Z - To.Z) < 200) bFull = true;            // уже на месте
    UE_LOG(LogTemp, Log, TEXT("ObolonProbe walk %s -> %s: %s, %d points, last %s"), *ODP::Metres(From), *ODP::Metres(To),
        !bNav ? TEXT("straight") : bFull ? TEXT("full") : TEXT("PARTIAL"), D.Path.Num(), *ODP::Metres(D.Path.Last()));
    return bFull;
}

/** Один кадр ходьбы, как у игрока: W, Shift на прямых, прыжок у края (bEdgeJump) и когда упёрся. 1 — дошёл, -1 — сдался. */
int32 AObolonProbe::Steer(float Dt)
{
    FObolonDistrict& D = *District;
    AObolonCharacter* P = Me();
    UCharacterMovementComponent* Move = P->GetCharacterMovement();
    const FVector Pos = P->GetActorLocation();
    const float Feet = Pos.Z - P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    D.Elapsed += Dt;
    if (D.SpaceLeft > 0 && (D.SpaceLeft -= Dt) <= 0) Key(EKeys::SpaceBar, false);

    // Идём по отрезку от прошлой точки к следующей: цель в 80 см впереди своей проекции на отрезок,
    // так бот не срезает углы у перил и не путает этажи на лестнице.
    FVector2D A, AB;
    float Len = 0, Along = 0;
    auto Segment = [&]
    {
        A = FVector2D(D.At == 0 ? D.From : D.Path[D.At - 1]);
        AB = FVector2D(D.Path[D.At]) - A;
        Len = AB.Size();
        Along = Len > 1 ? FVector2D::DotProduct(FVector2D(Pos) - A, AB) / Len : Len;
    };
    Segment();
    while (D.At < D.Path.Num() - 1 && (Len - Along < 40 || FVector::Dist2D(Pos, D.Path[D.At]) < 60) && FMath::Abs(Feet - D.Path[D.At].Z) < 100)
    {
        ++D.At;
        Segment();
    }
    if (D.At == D.Path.Num() - 1 && FVector::Dist2D(Pos, D.Path[D.At]) < 120 && FMath::Abs(Feet - D.Path[D.At].Z) < 100 && Move->IsMovingOnGround()) return 1;

    const FVector2D Carrot = A + (Len > 1 ? AB / Len : FVector2D::ZeroVector) * FMath::Min(Len, FMath::Max(Along, 0.f) + 80);
    FVector Dir(Carrot - FVector2D(Pos), 0);
    if (Dir.SizeSquared() < 1) Dir = FVector(FVector2D(D.Path[D.At]) - FVector2D(Pos), 0);
    PC->SetControlRotation(FRotator(0, Dir.Rotation().Yaw, 0));
    if (!Held.Contains(EKeys::W)) Key(EKeys::W, true);
    const bool bSprint = FVector::Dist2D(Pos, D.Path[D.At]) > 300 && !P->bIsCrouched;
    if (bSprint != Held.Contains(EKeys::LeftShift)) Key(EKeys::LeftShift, bSprint);

    if (D.bEdgeJump && !D.bJumped && Move->IsMovingOnGround())
    {
        // Под ногами в 60 см впереди пусто — толкаемся.
        const FVector Ahead = Pos + Dir.GetSafeNormal() * 60;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeEdge), false, P);
        FHitResult H;
        if (!GetWorld()->LineTraceSingleByChannel(H, FVector(Ahead.X, Ahead.Y, Feet + 30), FVector(Ahead.X, Ahead.Y, Feet - 300), ECC_Visibility, Q))
        {
            Key(EKeys::SpaceBar, true);
            D.SpaceLeft = 0.15f;
            D.bJumped = true;
        }
    }

    float Left = FVector::Dist(FVector(Pos.X, Pos.Y, Feet), D.Path[D.At]);
    for (int32 I = D.At; I + 1 < D.Path.Num(); ++I) Left += FVector::Dist(D.Path[I], D.Path[I + 1]);
    if (Left < D.BestLeft - 40) { D.BestLeft = Left; D.SinceBetter = 0; }
    else D.SinceBetter += Dt;
    D.HopWait -= Dt;
    if (D.SinceBetter > 1.2f && D.HopWait <= 0 && Move->IsMovingOnGround())
    {
        Key(EKeys::SpaceBar, true);   // упёрся — подпрыгнуть, как сделал бы игрок
        D.SpaceLeft = 0.15f;
        D.HopWait = 1.2f;
    }
    if (D.SinceBetter > 6)
    {
        UE_LOG(LogTemp, Warning, TEXT("ObolonProbe stuck at %s, point %d/%d %s, goal %s"), *ODP::Metres(Pos), D.At + 1, D.Path.Num(), *ODP::Metres(D.Path[D.At]), *ODP::Metres(D.Goal));
        if (!D.bNav || D.Replans >= 2) return -1;
        const int32 Replans = D.Replans + 1;
        const float Elapsed = D.Elapsed;
        Walk(D.Goal, D.Limit, true, D.bEdgeJump);
        D.Replans = Replans;
        D.Elapsed = Elapsed;
        return 0;
    }
    return D.Elapsed > D.Limit ? -1 : 0;
}

void AObolonProbe::AddLeg(TFunction<FVector()> To, float Limit, bool bNav, bool bEdgeJump, TFunction<void(int32)> Done)
{
    Then([this, To, Limit, bNav, bEdgeJump] { Walk(To(), Limit, bNav, bEdgeJump); },
        [this, Done](float)
        {
            const int32 R = Steer(GetWorld()->GetDeltaSeconds());
            if (R == 0) return false;
            Halt();
            if (Done) Done(R);
            return true;
        });
}

// ---------------------------------------------------------------- Проверки района

void AObolonProbe::AddDistrictChecks()
{
    District = MakeShared<FObolonDistrict>();
    ReportName = TEXT("DistrictProbe.txt");
    FObolonDistrict& Data = *District;
    if (!ODP::Load(Data))
    {
        Then([this] { Check(TEXT("Район: Content/District/District.json"), false, TEXT("не прочитан, соберите район Tools/UE_District.py")); }, [](float) { return true; });
        return;
    }
    auto Feet = [this] { return Me()->GetActorLocation() - FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); };

    // Загрузка и старт.
    Wait(1.0f, [] {});
    Then([this, Feet]
    {
        FObolonDistrict& D = *District;
        int32 Blocks = 0, Dummies = 0, Guns = 0, Tiles = 0, Placed = 0;
        for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) ++Blocks;
        for (TActorIterator<AObolonDummy> It(GetWorld()); It; ++It) ++Dummies;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) ++Guns;
        for (TActorIterator<ARecastNavMesh> It(GetWorld()); It; ++It) Tiles += It->GetNavMeshTilesCount();
        for (const auto& P : D.Dummies)
            for (TActorIterator<AObolonDummy> It(GetWorld()); It; ++It)
                if (FVector::Dist2D(It->GetActorLocation(), P.P) < 100) { ++Placed; break; }
        Check(TEXT("Район загружен"), Blocks > 800 && Guns == 3 && Tiles > 0,
            FString::Printf(TEXT("деталей %d, оружия %d, плиток навигации %d"), Blocks, Guns, Tiles));
        Check(TEXT("Мишени на местах боёв"), Dummies == D.Dummies.Num() && Placed == D.Dummies.Num() && Placed >= 12, FString::Printf(TEXT("%d из %d"), Placed, D.Dummies.Num()));
        const FVector F = Feet();
        const float Turn = FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - D.StartYaw);
        Check(TEXT("Старт у метро лицом к башне"), FVector::Dist2D(F, D.Start) < 150 && FMath::Abs(F.Z - D.Start.Z) < 30 && FMath::Abs(Turn) < 3 && Me()->GetCharacterMovement()->IsMovingOnGround(),
            FString::Printf(TEXT("%s, поворот %.1f°"), *ODP::Metres(F), Turn));
        Check(TEXT("Башня видна со старта"), ODP::SeesTower(GetWorld(), D, Me()->GetPawnViewLocation(), Me()), TEXT("корона в прямой видимости"));
    }, [](float) { return true; });

    // Миникарта: контуры района загружены, M открывает большую карту и закрывает её.
    Then([this]
    {
        const AObolonHUD* Hud = Cast<AObolonHUD>(PC->GetHUD());
        District->Low = Hud ? Hud->GetMapShapes() : 0;
        Key(EKeys::M, true);
    }, [](float T) { return T > 0.2f; });
    Then([this]
    {
        Key(EKeys::M, false);
        const AObolonHUD* Hud = Cast<AObolonHUD>(PC->GetHUD());
        District->bOk = Hud && Hud->IsBigMapOpen();
    }, [](float T) { return T > 0.2f; });
    Then([this] { Key(EKeys::M, true); }, [](float T) { return T > 0.2f; });
    Then([this]
    {
        Key(EKeys::M, false);
        const AObolonHUD* Hud = Cast<AObolonHUD>(PC->GetHUD());
        const bool bClosed = Hud && !Hud->IsBigMapOpen();
        const int32 Shapes = int32(District->Low);
        Check(TEXT("Миникарта и большая карта на M"), Shapes > 800 && District->bOk && bClosed,
            FString::Printf(TEXT("контуров %d, M открывает: %s, M закрывает: %s"), Shapes, District->bOk ? TEXT("да") : TEXT("нет"), bClosed ? TEXT("да") : TEXT("нет")));
    }, [](float) { return true; });

    // Сетка навигации: пути от старта ко всем точкам и подходы к местам боя.
    Then([this]
    {
        FObolonDistrict& D = *District;
        int32 Good = 0, Need = 0;
        FString Missing, Jump;
        for (const auto& P : D.Pois)
        {
            UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, D.Start + FVector(0, 0, 90), P.P + FVector(0, 0, 50));
            const bool bOk = FVector::Dist2D(D.Start, P.P) < 150 || (Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() > 0
                && FVector::Dist2D(Path->PathPoints.Last(), P.P) < 150 && FMath::Abs(Path->PathPoints.Last().Z - P.P.Z) < 150);
            if (P.Kind == TEXT("jump")) { Jump += P.Name + (bOk ? TEXT(" (есть и пешком)") : TEXT("")) + TEXT("; "); continue; }
            ++Need;
            if (bOk) ++Good;
            else Missing += P.Name + TEXT("; ");
        }
        Check(TEXT("NavMesh: пути от старта ко всем точкам"), Good == Need, FString::Printf(TEXT("%d из %d%s%s"), Good, Need, Missing.IsEmpty() ? TEXT("") : TEXT(", нет пути: "), *Missing));
        if (!Jump.IsEmpty()) Report.Add(TEXT("--    только прыжками, ИИ туда не ходит: ") + Jump);

        UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
        for (const auto& S : D.Sites)
        {
            if (S.Key.IsEmpty() || !Nav) continue;
            FNavLocation Centre;
            if (!Nav->ProjectPointToNavigation(S.C + FVector(0, 0, 50), Centre, FVector(800, 800, 100)))   // земля, не крыши киосков
            {
                Check(S.Name + TEXT(": несколько подходов"), false, TEXT("центр не на сетке"));
                continue;
            }
            TSet<int32> Sides;
            for (int32 K = 0; K < 24; ++K)
            {
                const float A = FMath::DegreesToRadians(K * 15.f);
                FNavLocation From;
                if (!Nav->ProjectPointToNavigation(S.C + FVector(FMath::Cos(A), FMath::Sin(A), 0) * (S.R + 3000) + FVector(0, 0, 50), From, FVector(1500, 1500, 300))) continue;
                UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, From.Location, Centre.Location);
                if (!Path || !Path->IsValid() || Path->IsPartial()) continue;
                const TArray<FVector>& Pts = Path->PathPoints;
                for (int32 I = 1; I < Pts.Num(); ++I)
                {
                    if (FVector::Dist2D(Pts[I], S.C) > S.R) continue;
                    FVector E = Pts[I];
                    for (int32 J = 0; J <= 20; ++J)
                    {
                        const FVector Q = FMath::Lerp(Pts[I - 1], Pts[I], J / 20.f);
                        if (FVector::Dist2D(Q, S.C) <= S.R) { E = Q; break; }
                    }
                    Sides.Add(FMath::FloorToInt((FMath::RadiansToDegrees(FMath::Atan2(E.Y - S.C.Y, E.X - S.C.X)) + 180.f) / 45.f) % 8);
                    break;
                }
            }
            UE_LOG(LogTemp, Log, TEXT("ObolonProbe site %s centre %s"), *S.Name, *ODP::Metres(Centre.Location));
            Check(S.Name + TEXT(": несколько подходов"), Sides.Num() >= 3, FString::Printf(TEXT("ИИ входит с %d сторон из 8, по плану подходов %d"), Sides.Num(), S.Listed));
        }
    }, [](float) { return true; });

    // Помещения: войти с улицы и подняться наверх ногами, по сетке навигации.
    for (int32 I = 0; I < Data.Rooms.Num(); ++I)
    {
        Then([this, I]
        {
            FObolonDistrict& D = *District;
            Teleport(D.Rooms[I].Door, (D.Rooms[I].Inside - D.Rooms[I].Door).Rotation().Yaw);
            D.bOk = true;
            D.T0 = D.T1 = 0;
        }, [](float T) { return T > 0.5f; });
        AddLeg([this, I] { return District->Rooms[I].Inside; }, 40, true, false, [this](int32 R) { District->bOk &= R > 0; District->T0 = District->Elapsed; });
        AddLeg([this, I] { return District->Rooms[I].Top; }, 60, true, false, [this, I, Feet](int32 R)
        {
            FObolonDistrict& D = *District;
            D.bOk &= R > 0;
            Check(FString::Printf(TEXT("Помещение «%s»: вход и подъём"), *D.Rooms[I].Name), D.bOk,
                FString::Printf(TEXT("внутрь %.1f с, наверх %.1f с, высота %.1f м"), D.T0, D.Elapsed, (Feet().Z - D.G) / 100));
        });
    }

    // Маршрут по крышам: подъезд, прыжок, доски, пожарная лестница.
    Then([this]
    {
        FObolonDistrict& D = *District;
        Teleport(D.Route[0].P, (D.Route[1].P - D.Route[0].P).Rotation().Yaw);
        D.bOk = true;
        D.T0 = 0;
        D.Note.Empty();
    }, [](float T) { return T > 0.5f; });
    for (int32 I = 1; I < Data.Route.Num(); ++I)
    {
        const FString Do = Data.Route[I - 1].Do;
        AddLeg([this, I] { return District->Route[I].P; }, 60, Do == TEXT("stairs"), Do == TEXT("jump"), [this, I](int32 R)
        {
            FObolonDistrict& D = *District;
            D.T0 += D.Elapsed;
            if (R > 0) return;
            D.bOk = false;
            D.Note += FString::Printf(TEXT("не дошёл до точки %d %s %s; "), I, *ODP::Metres(D.Route[I].P), *D.Route[I].Note);
            Teleport(D.Route[I].P, 0);
        });
    }
    Then([this]
    {
        FObolonDistrict& D = *District;
        Check(TEXT("Маршрут по крышам: подъезд, прыжок 2.5 м, две доски, пожарная лестница"), D.bOk,
            D.bOk ? FString::Printf(TEXT("%d участков за %.0f с"), D.Route.Num() - 1, D.T0) : D.Note);
    }, [](float) { return true; });

    // Подъёмы по ящикам: дойти до ящиков, запрыгнуть, пройти наверху по точкам.
    for (int32 I = 0; I < Data.Climbs.Num(); ++I)
    {
        Then([this, I]
        {
            FObolonDistrict& D = *District;
            const auto& C = D.Climbs[I];
            Teleport(C.Start, (C.Path[0] - C.Start).Rotation().Yaw);
            D.bOk = true;
            D.T0 = 0;
            D.Note.Empty();
        }, [](float T) { return T > 0.5f; });
        for (int32 K = 0; K < Data.Climbs[I].Path.Num(); ++K)
            AddLeg([this, I, K] { return District->Climbs[I].Path[K]; }, 25, false, false, [this, I, K](int32 R)
            {
                FObolonDistrict& D = *District;
                D.T0 += D.Elapsed;
                if (R > 0 || !D.bOk) return;
                D.bOk = false;
                D.Note = FString::Printf(TEXT("не забрался к точке %d %s, остановился на %s"), K + 1, *ODP::Metres(D.Climbs[I].Path[K]),
                    *ODP::Metres(Me()->GetActorLocation() - FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())));
                Teleport(D.Climbs[I].Path[K], 0);
            });
        Then([this, I]
        {
            FObolonDistrict& D = *District;
            Check(FString::Printf(TEXT("Подъём по ящикам %s"), *D.Climbs[I].Name), D.bOk, D.bOk ? FString::Printf(TEXT("%.0f с"), D.T0) : D.Note);
        }, [](float) { return true; });
    }

    // Укрытия: в приседе скрыт и пули уходят в укрытие, стоя — попадаю по мишени на месте угрозы.
    Then([this] { District->Target = GetWorld()->SpawnActor<AObolonDummy>(FVector(0, 0, -20000), FRotator::ZeroRotator); }, [](float) { return true; });
    for (int32 I = 0; I < Data.Covers.Num(); ++I)
    {
        Then([this, I]
        {
            FObolonDistrict& D = *District;
            const auto& C = D.Covers[I];
            Teleport(C.P, (C.Threat - C.P).Rotation().Yaw);
            AObolonDummy* T = D.Target.Get();
            T->SetActorLocationAndRotation(C.Threat, FRotator(0, (C.P - C.Threat).Rotation().Yaw, 0));
            T->Stats->Refill();
            UObolonArsenal* Gun = Me()->Arsenal;
            if (Gun->GetAmmo() < 6) { Gun->Give(Gun->GetWeapon(), 60); Key(EKeys::R, true); }
            // Высота укрытия: самый высокий верх в 2.5 м перед игроком.
            const FVector Dir = (C.Threat - C.P).GetSafeNormal2D();
            FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeCover), false, Me());
            Q.AddIgnoredActor(T);
            D.Low = 0;
            for (float S = 30; S <= 250; S += 10)
            {
                FHitResult H;
                const FVector P = C.P + Dir * S;
                if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 300), P - FVector(0, 0, 50), ECC_Visibility, Q)) D.Low = FMath::Max(D.Low, float(H.ImpactPoint.Z - C.P.Z));
            }
        }, [this](float T)
        {
            if (T > 0.1f && Held.Contains(EKeys::R)) Key(EKeys::R, false);
            return T > 0.4f && !Me()->Arsenal->IsReloading();
        });
        Wait(0.1f, [this] { Key(EKeys::C, true); });
        Wait(0.7f, [] {});
        Then([this]
        {
            FObolonDistrict& D = *District;
            AObolonDummy* T = D.Target.Get();
            const FVector Head = T->GetActorLocation() + FVector(0, 0, 163);
            const FVector Eye = Me()->GetPawnViewLocation();
            const FVector Crown = Me()->GetActorLocation() + FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 12);
            D.bOk = Me()->bIsCrouched && !CanSee(Head, Eye, T) && !CanSee(Head, Crown, T);
            D.Note = FString::Printf(TEXT("высота %.0f см, в приседе %s"), D.Low, D.bOk ? TEXT("скрыт") : TEXT("ВИДЕН"));
            Me()->LookAt(Head); // камера мишень видит, а ствол за укрытием
            D.Health0 = T->Stats->GetHealth();
            Key(EKeys::LeftMouseButton, true);
        }, [this](float T) { if (T > 0.06f && Held.Contains(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton, false); return T > 0.3f; });
        Then([this]
        {
            FObolonDistrict& D = *District;
            const bool bSafe = D.Target->Stats->GetHealth() == D.Health0;
            D.bOk &= bSafe;
            D.Note += bSafe ? TEXT(", выстрел из приседа уходит в укрытие") : TEXT(", выстрел из приседа ПОПАЛ в мишень");
            Key(EKeys::C, false);
        }, [](float T) { return T > 0.7f; });
        Then([this]
        {
            FObolonDistrict& D = *District;
            AObolonDummy* T = D.Target.Get();
            const bool bSee = CanSee(Me()->GetPawnViewLocation(), T->GetActorLocation() + FVector(0, 0, 110), T);
            D.bOk &= !Me()->bIsCrouched && bSee;
            if (!bSee) D.Note += TEXT(", стоя мишень НЕ ВИДНА");
            D.Health0 = T->Stats->GetHealth();
            Key(EKeys::RightMouseButton, true);
        }, [this](float T)
        {
            AObolonDummy* Tg = District->Target.Get();
            Me()->LookAt(Tg->GetActorLocation() + FVector(0, 0, 160)); // в голову: ствол у плеча, на ладонь ниже глаз, и через укрытие по грудь должен смотреть поверх
            const float Phase = T - 0.5f;   // полсекунды на прицел, потом три одиночных
            const bool bDown = Phase > 0 && Phase < 0.9f && FMath::Fmod(Phase, 0.3f) < 0.06f;
            if (bDown != Held.Contains(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton, bDown);
            return T > 1.6f;
        });
        Then([this, I]
        {
            FObolonDistrict& D = *District;
            const auto& C = D.Covers[I];
            const float Lost = D.Health0 - D.Target->Stats->GetHealth();
            const bool bHeight = FMath::Abs(D.Low - C.H) <= 12;
            Check(FString::Printf(TEXT("Укрытие %s «%s», %s"), *C.Site, *C.Name, C.H < 120 ? TEXT("по пояс") : TEXT("по грудь")), D.bOk && Lost > 0 && bHeight,
                D.Note + FString::Printf(TEXT(", стоя попал: урон %.0f"), Lost) + (bHeight ? FString() : FString::Printf(TEXT(", по плану %.0f см"), C.H)));
            ReleaseAll();
            D.Target->Stats->Refill();
        }, [](float T) { return T > 0.1f; });
    }
    Then([this] { if (District->Target.IsValid()) District->Target->Destroy(); }, [](float) { return true; });

    // Башня и ориентиры: сетка 8 м по улицам и дворам, глаза на 1.62 м.
    Then([this]
    {
        FObolonDistrict& D = *District;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeGround), false, Me());
        int32 All = 0, Tower = 0, Any = 0;
        TMap<FString, FIntVector> PerZone;   // X — точек, Y — видна башня, Z — виден хоть один ориентир
        TArray<FString> Blind;
        for (float X = -21600; X <= 21600; X += 800)
            for (float Y = -21600; Y <= 23200; Y += 800)
            {
                FHitResult H;
                if (!GetWorld()->LineTraceSingleByChannel(H, FVector(X, Y, 5000), FVector(X, Y, -500), ECC_Visibility, Q) || H.ImpactPoint.Z > 60) continue;
                const FVector Eye = H.ImpactPoint + FVector(0, 0, 162);
                const bool bTower = ODP::SeesTower(GetWorld(), D, Eye, Me());
                const bool bAny = bTower || ODP::SeesAnyMark(GetWorld(), D, Eye, Me());
                FIntVector& Z = PerZone.FindOrAdd(ODP::ZoneOf(D, Eye), FIntVector(0, 0, 0));
                ++All; ++Z.X;
                Tower += bTower; Z.Y += bTower;
                Any += bAny; Z.Z += bAny;
                if (!bAny && Blind.Num() < 10) Blind.Add(ODP::Metres(H.ImpactPoint));
            }
        FString Per;
        for (const auto& Z : D.Zones)
            if (const FIntVector* V = PerZone.Find(Z.Key)) Per += FString::Printf(TEXT(", %s %.0f%%"), *Z.Name, 100.f * V->Y / FMath::Max(1, V->X));
        const float PT = 100.f * Tower / FMath::Max(1, All), PA = 100.f * Any / FMath::Max(1, All);
        Check(TEXT("Башню видно с улиц и дворов"), PT >= 60, FString::Printf(TEXT("%.0f%% из %d точек%s"), PT, All, *Per));
        Check(TEXT("Отовсюду виден хоть один ориентир"), PA >= 90, FString::Printf(TEXT("%.0f%%%s%s"), PA, Blind.IsEmpty() ? TEXT("") : TEXT(", ни одного не видно у "), *FString::Join(Blind, TEXT(" "))));
    }, [](float) { return true; });

    // Машина: коробка 4.5 x 2.12 x 1.4 м на 10 см над асфальтом проходит по каждой полосе и по правым поворотам.
    Then([this]
    {
        FObolonDistrict& D = *District;
        const FVector HalfBox(225, 106, 70);
        const float Z = 2 + 10 + 70;
        const float Radius = 800 + 187.5f;   // бордюр 8 м плюс полполосы
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeCar), false, Me());
        int32 Lanes = 0, Turns = 0, Blocked = 0;
        TArray<FString> Notes;
        auto Sweep = [&](const FVector2D& A, const FVector2D& B, const FString& What)
        {
            const FVector2D Dir = B - A;
            const FQuat Rot = FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), 0).Quaternion();
            FHitResult H;
            if (!GetWorld()->SweepSingleByObjectType(H, FVector(A, Z), FVector(B, Z), Rot, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(HalfBox), Q)) return true;
            ++Blocked;
            if (Notes.Num() < 8) Notes.Add(FString::Printf(TEXT("%s: %s у %s"), *What, *ODP::Label(H.GetActor()), *ODP::Metres(H.ImpactPoint)));
            return false;
        };
        for (const auto& R : D.Roads)
        {
            const float W = R.Lanes * 375;
            const float From = FMath::Max(R.From, -26500.f) + 500, To = R.To - 500;   // на -281 м шлагбаум блокпоста
            for (int32 L = 0; L < R.Lanes; ++L)
            {
                const float Off = -W / 2 + 187.5f + L * 375;
                ++Lanes;
                Sweep(R.bAlongY ? FVector2D(R.C + Off, From) : FVector2D(From, R.C + Off), R.bAlongY ? FVector2D(R.C + Off, To) : FVector2D(To, R.C + Off),
                    FString::Printf(TEXT("%s, полоса %d"), *R.Name, L + 1));
            }
        }
        for (const auto& A : D.Roads)
        {
            if (A.bAlongY) continue;   // A идёт вдоль X
            for (const auto& B : D.Roads)
            {
                if (!B.bAlongY) continue;   // B идёт вдоль Y
                if (B.C < A.From - 100 || B.C > A.To + 100 || A.C < B.From - 100 || A.C > B.To + 100) continue;
                const float WA = A.Lanes * 187.5f, WB = B.Lanes * 187.5f;
                for (int32 SX : {-1, 1})
                    for (int32 SY : {-1, 1})
                    {
                        if ((SX > 0 ? A.To - B.C : B.C - A.From) < WB + 1000) continue;
                        if ((SY > 0 ? B.To - A.C : A.C - B.From) < WA + 1000) continue;
                        const FVector2D O(B.C + SX * (WB + 800), A.C + SY * (WA + 800));
                        const float S = SY > 0 ? -90.f : 90.f, E = SX > 0 ? 180.f : 0.f;
                        const float Span = FMath::FindDeltaAngleDegrees(S, E);
                        auto On = [&](float Deg) { return O + FVector2D(FMath::Cos(FMath::DegreesToRadians(Deg)), FMath::Sin(FMath::DegreesToRadians(Deg))) * Radius; };
                        const FString What = FString::Printf(TEXT("поворот %s — %s"), *A.Name, *B.Name);
                        ++Turns;
                        bool bOk = Sweep(On(S) + FVector2D(SX * 800, 0), On(S), What);
                        for (int32 K = 0; K < 12 && bOk; ++K) bOk = Sweep(On(S + Span * K / 12), On(S + Span * (K + 1) / 12), What);
                        if (bOk) Sweep(On(E), On(E) + FVector2D(0, SY * 800), What);
                    }
            }
        }
        Check(TEXT("Машина: полосы и повороты свободны"), Blocked == 0, FString::Printf(TEXT("%d полос, %d поворотов радиусом %.1f м, препятствий %d%s%s"),
            Lanes, Turns, Radius / 100, Blocked, Notes.IsEmpty() ? TEXT("") : TEXT(": "), *FString::Join(Notes, TEXT("; "))));
    }, [](float) { return true; });

    // Граница: бежать с прыжками на холмы и к реке — стены не выпускают.
    Then([this] { District->Fails = 0; District->Note.Empty(); }, [](float) { return true; });
    struct FPush { float X, Y, Yaw, Max; const TCHAR* Name; };
    static const FPush Pushes[] = {{22200, 5000, 0, 28550, TEXT("север")}, {-22200, 5000, 180, 28550, TEXT("юг")}, {5000, -22200, -90, 28550, TEXT("запад")}, {5000, 22500, 90, 23650, TEXT("река")}};
    for (const FPush& P : Pushes)
    {
        Then([this, P]
        {
            FHitResult H;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeEdge), false, Me());
            const float Z = GetWorld()->LineTraceSingleByChannel(H, FVector(P.X, P.Y, 5000), FVector(P.X, P.Y, -2000), ECC_Visibility, Q) ? H.ImpactPoint.Z : 0;
            Teleport(FVector(P.X, P.Y, Z), P.Yaw);
            District->Low = -1e9f;
            Key(EKeys::W, true);
            Key(EKeys::LeftShift, true);
        }, [this, P](float T)
        {
            const FVector L = Me()->GetActorLocation();
            const FVector2D Out(FMath::Cos(FMath::DegreesToRadians(P.Yaw)), FMath::Sin(FMath::DegreesToRadians(P.Yaw)));
            District->Low = FMath::Max(District->Low, float(FVector2D::DotProduct(FVector2D(L), Out)));
            const bool bPress = FMath::Fmod(T, 1.f) < 0.15f;
            if (bPress != Held.Contains(EKeys::SpaceBar)) Key(EKeys::SpaceBar, bPress);
            if (T < 12) return false;
            ReleaseAll();
            District->Fails += District->Low < P.Max ? 0 : 1;
            District->Note += FString::Printf(TEXT("%s%s %.1f м"), District->Note.IsEmpty() ? TEXT("") : TEXT(", "), P.Name, District->Low / 100);
            return true;
        });
    }
    Then([this] { Check(TEXT("Граница района держит"), District->Fails == 0, TEXT("дальше всего: ") + District->Note); }, [](float) { return true; });
}

// ---------------------------------------------------------------- Игра ботом

void AObolonProbe::AddDistrictPlay(float Seconds, int32 Seed)
{
    District = MakeShared<FObolonDistrict>();
    ReportName = FString::Printf(TEXT("DistrictPlay_%d.txt"), Seed);
    FObolonDistrict& Data = *District;
    if (!ODP::Load(Data))
    {
        Then([this] { Check(TEXT("Район: Content/District/District.json"), false, TEXT("не прочитан")); }, [](float) { return true; });
        return;
    }
    Random.Initialize(Seed);
    Data.PlayLimit = Seconds;

    // Сюжет: все точки по порядку (у чётного бота — в обратном), бой после ближайшей к месту боя точки, крыши после двора.
    auto Nearest = [&Data](const FVector& P)
    {
        int32 Best = 0;
        for (int32 I = 0; I < Data.Pois.Num(); ++I)
            if (Data.Pois[I].Kind == TEXT("walk") && FVector::Dist2D(Data.Pois[I].P, P) < FVector::Dist2D(Data.Pois[Best].P, P)) Best = I;
        return Best;
    };
    TArray<int32> Order;
    for (int32 I = 0; I < Data.Pois.Num(); ++I) if (Data.Pois[I].Kind != TEXT("jump")) Order.Add(I);
    if (Seed % 2 == 0) Algo::Reverse(Order);
    const int32 RoofAfter = Nearest(Data.Route[0].P);
    for (int32 I : Order)
    {
        Data.Tasks.Add({0, I});
        for (int32 S = 0; S < Data.Sites.Num(); ++S)
            if (!Data.Sites[S].Key.IsEmpty() && Nearest(Data.Sites[S].C) == I) Data.Tasks.Add({1, S});
        if (I == RoofAfter) Data.Tasks.Add({2, 0});
    }

    Wait(1.0f, [] {});
    Then([this]
    {
        District->LastPos = Me()->GetActorLocation();
        District->Shots0 = Me()->Arsenal->GetShotCount();
    }, [this](float) { return PlayTick(GetWorld()->GetDeltaSeconds()); });
    Then([this, Seed]
    {
        FObolonDistrict& D = *District;
        Report.Add(FString::Printf(TEXT("--    Бот %d: %.1f мин игры, пройдено %.2f км, точек %d, боёв %d, маршрутов по крышам %d"),
            Seed, D.PlayTime / 60, D.Walked / 100000, D.Legs, D.Fights, D.Roofs));
        Check(TEXT("Бот не застревал"), D.Stuck == 0, FString::Printf(TEXT("застреваний %d"), D.Stuck));
        Check(TEXT("Полные пути ко всем точкам"), D.Unreached == 0, FString::Printf(TEXT("без полного пути %d"), D.Unreached));
        Check(TEXT("Мишени поражены"), D.Missed == 0, FString::Printf(TEXT("убито %d, не поражено %d, выстрелов %d"), D.Kills, D.Missed, Me()->Arsenal->GetShotCount() - D.Shots0));
        Report.Add(FString::Printf(TEXT("--    На улице: башня видна %.0f%% времени, хоть один ориентир %.0f%%, дольше всего без ориентиров %.1f с у %s"),
            100.f * D.SeenTower / FMath::Max(1, D.Seen), 100.f * D.SeenAny / FMath::Max(1, D.Seen), D.BlindMax, *ODP::Metres(D.BlindAt)));
        FString Zones;
        for (const auto& Pair : D.ZoneTime) Zones += FString::Printf(TEXT("%s%s %.0f%%"), Zones.IsEmpty() ? TEXT("") : TEXT(", "), *ODP::ZoneName(D, Pair.Key), 100.f * Pair.Value / FMath::Max(1.f, D.PlayTime));
        Report.Add(TEXT("--    Время по зонам: ") + Zones);
        Report.Add(FString::Printf(TEXT("--    Падений с высоты %d, обходов длиннее прямой в 1.8 раза %d"), D.Falls, D.Detours));
        for (const FString& E : D.Events) Report.Add(TEXT("--    * ") + E);
    }, [](float) { return true; });
}

bool AObolonProbe::PlayTick(float Dt)
{
    FObolonDistrict& D = *District;
    D.PlayTime += Dt;
    if (D.TapLeft > 0 && (D.TapLeft -= Dt) <= 0) Key(D.TapKey, false);
    Sample(Dt);
    if (D.PlayTime >= D.PlayLimit) { ReleaseAll(); return true; }
    UObolonArsenal* Gun = Me()->Arsenal;
    if (Gun->GetWeapon() && Gun->GetReserve() < 30) Gun->Give(Gun->GetWeapon(), 60);

    auto Next = [&D] { ++D.TaskAt; D.Phase = 0; };
    if (D.Phase == 0)
    {
        while (!D.Tasks.IsValidIndex(D.TaskAt))
        {
            const int32 I = Random.RandRange(0, D.Pois.Num() - 1);
            if (D.Pois[I].Kind != TEXT("jump")) D.Tasks.Add({0, I});
        }
        const FObolonDistrict::FTask T = D.Tasks[D.TaskAt];
        if (T.Kind == 0)
        {
            const auto& P = D.Pois[T.Index];
            D.GoalName = P.Name;
            const bool bFull = Walk(P.P, 150);
            if (!bFull && P.Kind != TEXT("jump"))
            {
                ++D.Unreached;
                D.Events.Add(FString::Printf(TEXT("нет полного пути к «%s» от %s"), *P.Name, *ODP::Metres(Me()->GetActorLocation())));
            }
            const bool bGround = FMath::Abs(Me()->GetActorLocation().Z - ODP::StandHalf - D.G) < 100 && FMath::Abs(P.P.Z - D.G) < 100;
            if (bGround && D.Straight > 3000 && D.Length > 1.8f * D.Straight)
            {
                ++D.Detours;
                D.Events.Add(FString::Printf(TEXT("обход к «%s» от %s: %.0f м вместо %.0f м по прямой"), *P.Name, *ODP::Metres(Me()->GetActorLocation()), D.Length / 100, D.Straight / 100));
            }
            D.Phase = 1;
        }
        else if (T.Kind == 1)
        {
            D.Targets.Reset();
            for (const auto& P : D.Dummies)
                for (TActorIterator<AObolonDummy> It(GetWorld()); It; ++It)
                    if (P.Kind == D.Sites[T.Index].Key && FVector::Dist2D(It->GetActorLocation(), P.P) < 100) { D.Targets.Add(*It); break; }
            D.TargetAt = 0;
            D.Phase = 2;
            D.bWalking = false;
            D.PhaseTime = 0;
            D.GoalName = D.Sites[T.Index].Name;
            Key(EKeys::One, true);   // автомат
            D.TapKey = EKeys::One;
            D.TapLeft = 0.08f;
        }
        else
        {
            D.RouteAt = 0;
            D.GoalName = TEXT("маршрут по крышам");
            Walk(D.Route[0].P, 150);
            D.Phase = 4;
        }
        return false;
    }
    if (D.Phase == 1 || D.Phase == 4)
    {
        const int32 R = Steer(Dt);
        if (R == 0) return false;
        ReleaseAll();
        if (R < 0)
        {
            ++D.Stuck;
            D.Events.Add(FString::Printf(TEXT("застрял у %s по пути к «%s» (%s, %.0f с)"), *ODP::Metres(Me()->GetActorLocation()), *D.GoalName,
                D.bNav ? TEXT("по сетке") : TEXT("напрямик"), D.Elapsed));
            Teleport(D.Goal, PC->GetControlRotation().Yaw);
        }
        if (D.Phase == 1) { ++D.Legs; Next(); return false; }
        if (++D.RouteAt >= D.Route.Num()) { ++D.Roofs; Next(); return false; }
        const FString& Do = D.Route[D.RouteAt - 1].Do;
        D.GoalName = FString::Printf(TEXT("крыши, точка %d %s"), D.RouteAt, *D.Route[D.RouteAt].Note);
        Walk(D.Route[D.RouteAt].P, 60, Do == TEXT("stairs"), Do == TEXT("jump"));
        return false;
    }
    Fight(Dt);
    return false;
}

/** Бой у места: подойти до прямой видимости (не дальше 45 м), прицелиться и стрелять очередями до падения мишени. */
void AObolonProbe::Fight(float Dt)
{
    FObolonDistrict& D = *District;
    while (D.Targets.IsValidIndex(D.TargetAt) && !D.Targets[D.TargetAt].IsValid()) ++D.TargetAt;
    if (!D.Targets.IsValidIndex(D.TargetAt))
    {
        ReleaseAll();
        ++D.Fights;
        ++D.TaskAt;
        D.Phase = 0;
        return;
    }
    AObolonDummy* T = D.Targets[D.TargetAt].Get();
    const FVector Aim = T->GetActorLocation() + FVector(0, 0, 110);
    const FVector Eye = Me()->GetPawnViewLocation();
    // Стрелять есть смысл, когда цель открыта и глазам, и стволу: он у груди.
    const bool bSee = FVector::Dist(Eye, Aim) < 4500 && CanSee(Eye, Aim, T) && CanSee(Me()->GetChest(), Aim, T);
    D.PhaseTime += Dt;
    auto Done = [&](bool bKilled, const TCHAR* Why)
    {
        ReleaseAll();
        if (bKilled) ++D.Kills;
        else
        {
            ++D.Missed;
            D.Events.Add(FString::Printf(TEXT("%s: мишень у %s (%s)"), Why, *ODP::Metres(T->GetActorLocation()), *D.GoalName));
        }
        ++D.TargetAt;
        D.Phase = 2;
        D.bWalking = false;
        D.PhaseTime = D.Closer = 0;
    };
    if (T->Stats->IsDead()) { Done(true, TEXT("")); return; }
    if (D.PhaseTime > 90) { Done(false, TEXT("не поразил за 90 с")); return; }
    if (D.Phase == 2)
    {
        if (bSee && (D.Closer -= Dt) <= 0) { ReleaseAll(); D.Phase = 3; D.ShootTime = 0; return; }
        if (!D.bWalking) { Walk(T->GetActorLocation(), 80); D.bWalking = true; }
        const int32 R = Steer(Dt);
        if (R < 0) { ++D.Stuck; Done(false, TEXT("застрял по пути к мишени")); }
        else if (R > 0) D.bWalking = false;
        return;
    }
    D.ShootTime += Dt;
    if (!bSee) { ReleaseAll(); D.Phase = 2; return; }
    if (!Held.Contains(EKeys::RightMouseButton)) Key(EKeys::RightMouseButton, true);
    Me()->LookAt(Aim);
    // Ствол в правой руке и у косяка упирается в него, хотя прицел на мишени: пули бьют в косяк. Игрок в таком случае подходит ближе.
    if (D.ShootTime > .4f && !CanSee(Me()->GetMuzzle(), Aim, T)) { ReleaseAll(); D.Phase = 2; D.Closer = .5f; return; }
    UObolonArsenal* Gun = Me()->Arsenal;
    if (Gun->GetAmmo() == 0 && !Gun->IsReloading() && D.TapLeft <= 0)
    {
        if (Held.Contains(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton, false);
        Key(EKeys::R, true);
        D.TapKey = EKeys::R;
        D.TapLeft = 0.08f;
    }
    const bool bFire = D.ShootTime > 0.4f && Gun->GetAmmo() > 0 && !Gun->IsReloading() && FMath::Fmod(D.ShootTime, 0.5f) < 0.3f;
    if (bFire != Held.Contains(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton, bFire);
}

/** Учёт игры: путь, время по зонам, падения, видимость башни и ориентиров с улицы раз в полсекунды. */
void AObolonProbe::Sample(float Dt)
{
    FObolonDistrict& D = *District;
    const FVector Pos = Me()->GetActorLocation();
    D.Walked += FVector::Dist2D(Pos, D.LastPos);
    D.LastPos = Pos;
    D.ZoneTime.FindOrAdd(ODP::ZoneOf(D, Pos)) += Dt;
    if (Me()->GetCharacterMovement()->IsFalling()) D.Air += Dt;
    else
    {
        if (D.Air > 1.6f)
        {
            ++D.Falls;
            D.Events.Add(FString::Printf(TEXT("падение %.1f с у %s, цель «%s»"), D.Air, *ODP::Metres(Pos), *D.GoalName));
        }
        D.Air = 0;
    }
    if ((D.SampleWait -= Dt) > 0) return;
    D.SampleWait = 0.5f;
    const FVector Eye = Me()->GetPawnViewLocation();
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ObolonProbeSky), false, Me());
    FHitResult H;
    if (GetWorld()->LineTraceSingleByChannel(H, Eye, Eye + FVector(0, 0, 5000), ECC_Visibility, Q)) { D.Blind = 0; return; }   // под крышей
    ++D.Seen;
    const bool bTower = ODP::SeesTower(GetWorld(), D, Eye, Me());
    const bool bAny = bTower || ODP::SeesAnyMark(GetWorld(), D, Eye, Me());
    D.SeenTower += bTower;
    D.SeenAny += bAny;
    D.Blind = bAny ? 0 : D.Blind + 0.5f;
    if (D.Blind > D.BlindMax) { D.BlindMax = D.Blind; D.BlindAt = Pos; }
}
