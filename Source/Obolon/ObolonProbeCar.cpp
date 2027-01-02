// «Буханка»: -City -Only Car. Езда на площадке в небе, двор дома, ворота, круг по городу; посадка и хозяйство.
// -Scene Track|Yard|Gates|Lap — одна часть; Motor, Tank, Hits, Mend, Trunk, Save — ObolonProbeVan.cpp. Повторы на 30 и 120 кадрах: -Fps 30 -Tag 30.
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonGuard.h"
#include "ObolonGuide.h"
#include "ObolonHome.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonVan.h"
#include "ObolonVanMove.h"
#include "ObolonWays.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
/** Записи одного заезда. */
struct FTrip
{
    TArray<FVector2D> Line;
    int32 At = 0, Hits = 0, Backs = 0, Lost = 0, Frames = 0, Roads = 0;
    double Way = 0, Time = 0, Stuck = 0, Back = 0, Since = 0, To60 = 0, Brake = 0, Worst = 0, Left = 0;
    float Top = 0, HitKmh = 0, MaxRoll = 0, MaxPitch = 0, MaxHeave = 0, Jolt = 0;
    FVector2D Was = FVector2D::ZeroVector, WorstAt = FVector2D::ZeroVector;
    FString Log;
    int32 BackSide = 1;
};
/** Целая, с полным баком. */
void Mended(AObolonVan* Car) { FObolonVanState S = Car->GetState(); S.Fuel = 40; S.Engine = S.Body = 100; S.bLeftOut = S.bRightOut = false; S.Dents.Reset(); Car->SetState(S); }
TAutoConsoleVariable<int32> CVarCarTrace(TEXT("Obolon.CarTrace"), 0, TEXT("Проверка машины пишет в журнал, где застряла"));
}

void AObolonProbe::LiftGuards(const AActor* But) const
{
    for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It)
    {
        if (*It == But || !It->IsShown() || It->GetActorLocation().Z > 4000) continue; // спящий на посту тоже держит створку
        It->GetCharacterMovement()->DisableMovement();
        It->SetActorLocation(It->GetActorLocation() + FVector(0, 0, 6000), false, nullptr, ETeleportType::TeleportPhysics);
    }
}

void AObolonProbe::AddCarChecks()
{
    using FCar = AObolonVan;
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Settled = [this](float T) { return (!City->IsHolding() && T > .5f) || Late(T); };
    auto Car = [this]() -> FCar* { return City->GetCar(); };
    auto Mine = [this, Car] { return Me() && Me()->Mount->GetMount() == Car() && Me()->Mount->IsMounted(); };
    FString Only;
    FParse::Value(FCommandLine::Get(), TEXT("ProbePlace="), Only);
    auto Wanted = [Only](const TCHAR* Name) { return Only.IsEmpty() || Only == Name; };
    const TSharedRef<FTrip> R = MakeShared<FTrip>();

    Then([this, R, Car]
    {
        City->SetHours(12);
        City->SetClock(false);
        Car()->Movement->OnHit.AddLambda([R](float Kmh, const FVector&, const FVector& At, AActor* Who)
        {
            ++R->Hits;
            R->HitKmh = FMath::Max(R->HitKmh, Kmh);
            R->Log += FString::Printf(TEXT("; удар %.0f км/ч о %s в (%.1f, %.1f)"), Kmh, *GetNameSafe(Who), At.X / 100, At.Y / 100);
        });
    }, Now);

    // ---------------------------------------------------------------- Площадка в небе: 260 на 60 м
    /** Машина на отметке X, герой за рулём. */
    auto Seat = [this, R, Car, After, Now](double X, double Y, float Turn = 0, double Z = 0)
    {
        Then([this, R, Car, X, Y, Z, Turn]
        {
            ReleaseAll();
            Me()->Mount->Abort();
            const FVector P = Track(X, Y, Z);
            Car()->SetActorLocationAndRotation(P, FRotator(0, -89 + Turn, 0), false, nullptr, ETeleportType::TeleportPhysics);
            Car()->HaltMount();
            Mended(Car());
            Me()->SetActorLocation(Track(X, Y - 3, Z + 1), false, nullptr, ETeleportType::TeleportPhysics);
        }, After(.3f));
        Then([this, R, Car] { bAir = Me()->Mount->Restore(Car()); *R = FTrip(); R->Was = Car()->GetXY(); }, After(.4f));
    };
    auto Along = [this, Car] { return ((Car()->GetActorLocation() - Track(0, 0)) | FRotator(0, -89, 0).Vector()) / 100; };
    auto Aside = [this, Car] { const FVector D = FRotator(0, -89, 0).Vector(); return ((Car()->GetActorLocation() - Track(0, 0)) | FVector(-D.Y, D.X, 0)) / 100; };
    auto Rise = [this, Car] { return Car()->GetActorLocation().Z - Track(0, 0).Z; };
    auto Watch = [R, Car]
    {
        const float Dt = Car()->GetWorld()->GetDeltaSeconds();
        const FVector2D P = Car()->GetXY();
        const auto* M = Car()->Movement.Get();
        R->Way += FVector2D::Distance(P, R->Was);
        R->Was = P;
        R->Time += Dt;
        R->Top = FMath::Max(R->Top, FMath::Abs(Car()->GetKmh()));
        ++R->Frames;
        R->Roads += M->IsOnRoad();
        R->MaxHeave = FMath::Max(R->MaxHeave, float(FMath::Abs(M->GetSway().X)));
        R->MaxPitch = FMath::Max(R->MaxPitch, float(FMath::Abs(M->GetSway().Y)));
        R->MaxRoll = FMath::Max(R->MaxRoll, float(FMath::Abs(M->GetSway().Z)));
        R->Jolt = FMath::Max(R->Jolt, M->GetJolt());
    };
    if (Wanted(TEXT("Track")))
    {
        Then([this]
        {
            City->PlaceOnFoot(Me(), City->GetPlaces()[0], -89);
        }, Settled);
        Then([this]
        {
            Brick(-30, 290, -40, 40, 0);
            Brick(60, 62, 20, 30, .12);    // бордюр
            Brick(70, 72, 20, 30, .24);    // высокий, но по силам
            Brick(90, 92, 20, 30, .36);    // не по силам
        }, After(.3f));

        // Разгон до 60 и торможение с 60.
        Seat(0, 0);
        Then([this] { Key(EKeys::W, true); }, [this, R, Car, Watch](float T)
        {
            Watch();
            if (!R->To60 && Car()->GetKmh() >= 60) R->To60 = R->Time;
            return R->To60 > 0 || T > 25;
        });
        Then([this, R, Along] { Key(EKeys::W, false); Key(EKeys::SpaceBar, true); R->Left = Along(); }, [Car, Watch](float T) { Watch(); return Car()->GetKmh() < .5f || T > 8; });
        Then([this, R, Along, Aside]
        {
            const double Stop = Along() - R->Left;
            Check(TEXT("Машина: до 60 км/ч за 14 с"), bAir && FMath::Abs(R->To60 - 14) < 1, FString::Printf(TEXT("%.1f с, по дороге %d%% кадров"), R->To60, R->Frames ? 100 * R->Roads / R->Frames : 0));
            Check(TEXT("Машина: тормозит с 60 за 20 м, прямо"), FMath::Abs(Stop - 20) < 2 && FMath::Abs(Aside()) < .2, FString::Printf(TEXT("%.1f м, клевок %.1f°, ушла вбок на %.2f м"), Stop, R->MaxPitch, Aside()));
            ReleaseAll();
        }, Now);

        // Полный круг на вывернутых колёсах.
        Seat(40, -15);
        Then([this] { Key(EKeys::W, true); Key(EKeys::D, true); }, [this, R, Car, Watch](float T)
        {
            Watch();
            Key(EKeys::W, Car()->GetKmh() < 9);
            if (T < 4) { R->Left = 0; R->Since = Car()->GetYaw(); R->Way = 0; return false; }
            R->Left += FMath::Abs(FMath::FindDeltaAngleDegrees(float(R->Since), Car()->GetYaw()));
            R->Since = Car()->GetYaw();
            return R->Left >= 360 || T > 40;
        });
        Then([this, R] { Check(TEXT("Машина: разворот радиусом 6,6 м"), FMath::Abs(R->Way / UE_TWO_PI - 7.0) < .5, FString::Printf(TEXT("середина машины идёт по кругу %.1f м"), R->Way / UE_TWO_PI)); ReleaseAll(); }, Now);

        // Бордюры: 12 и 24 см переезжает, 36 — нет.
        Seat(48, 25);
        Then([this] { Key(EKeys::W, true); }, [this, R, Car, Along, Watch](float T) { Watch(); Key(EKeys::W, Car()->GetKmh() < 18); return Along() > 84.5 || R->Hits || T > 16; });
        Then([this, R, Along] { Check(TEXT("Машина: бордюры 12 и 24 см переезжает"), Along() > 84 && !R->Hits, FString::Printf(TEXT("%.1f м, качнуло на %.0f см и %.1f°%s"), Along(), R->MaxHeave, R->MaxPitch, *R->Log)); }, [Car](float T) { return T > 5; });
        Then([this, R, Along, Car] { Check(TEXT("Машина: в ступень 36 см упирается"), Along() < 90 && FMath::Abs(Car()->GetKmh()) < 1, FString::Printf(TEXT("%.1f м, ударов %d"), Along(), R->Hits)); ReleaseAll(); }, Now);

        // Горка 12° вверх и вниз.
        Then([this] { Brick(110, 130, -30, -20, 20 * FMath::Sin(FMath::DegreesToRadians(12.)) / 2, 12); Brick(129.5, 150, -30, -20, 20 * FMath::Sin(FMath::DegreesToRadians(12.))); }, After(.3f));
        Seat(95, -25);
        Then([this] { Key(EKeys::W, true); }, [this, R, Car, Along, Watch](float T) { Watch(); Key(EKeys::W, Car()->GetKmh() < 20); return Along() > 138 || T > 16; });
        Then([this, R, Along, Rise] { Check(TEXT("Машина: въезжает на горку 12°"), Along() > 137 && Rise() > 380 && !R->Hits, FString::Printf(TEXT("%.1f м, высота %.0f см%s"), Along(), Rise(), *R->Log)); ReleaseAll(); Key(EKeys::SpaceBar, true); }, After(2));
        Then([this, R, Along] { Key(EKeys::SpaceBar, false); R->Left = Along(); Key(EKeys::W, true); }, [this, Car, Along](float T) { Key(EKeys::W, Car()->GetKmh() < 15); return Along() > 148 || T > 12; });
        Then([this, Along, Rise, Car] { Check(TEXT("Машина: с обрыва 4 м не съезжает"), Along() < 149.5 && Rise() > 380, FString::Printf(TEXT("%.1f м, высота %.0f см"), Along(), Rise())); ReleaseAll(); }, After(3));

        // Стена на 35 км/ч: удар один, скорость пропала, машина не вошла в стену.
        Then([this] { Brick(200, 201, -40, 40, 3); }, After(.2f));
        Seat(150, 5);
        Then([this] { Key(EKeys::W, true); }, [this, R, Car, Watch](float T) { Watch(); Key(EKeys::W, Car()->GetKmh() < 35 && !R->Hits); return (R->Hits && FMath::Abs(Car()->GetKmh()) < .5f) || T > 20; });
        Then([this, R, Along] { Check(TEXT("Машина: стена останавливает, удар один"), R->Hits == 1 && R->HitKmh > 30 && Along() < 198 && Along() > 196, FString::Printf(TEXT("%.1f м, ударов %d, %.0f км/ч"), Along(), R->Hits, R->HitKmh)); ReleaseAll(); }, Now);
        Then([this] { Key(EKeys::S, true); }, After(3));
        Then([this, Along] { Check(TEXT("Машина: от стены отъезжает назад"), Along() < 194, FString::Printf(TEXT("%.1f м"), Along())); ReleaseAll(); }, Now);

        // Один и тот же заезд: итог сравнивается на 30, 60 и 120 кадрах.
        Seat(-20, 0);
        Then([this] { Key(EKeys::W, true); }, [Watch](float T) { Watch(); return T >= 8; });
        Then([this] { Key(EKeys::D, true); }, [Watch](float T) { Watch(); return T >= 1.5f; });
        Then([this] { Key(EKeys::D, false); Key(EKeys::A, true); }, [Watch](float T) { Watch(); return T >= 3; });
        Then([this] { Key(EKeys::A, false); }, [Watch](float T) { Watch(); return T >= 1; });
        Then([this] { Key(EKeys::W, false); Key(EKeys::SpaceBar, true); }, [Watch](float T) { Watch(); return T >= 5; });
        Then([this, R, Along, Aside, Car]
        {
            Check(TEXT("Машина: один и тот же заезд"), bAir && R->Way > 60, FString::Printf(TEXT("путь %.2f м, стоит в (%.2f, %.2f), курс %.1f°, крен до %.1f°, клевок до %.1f°"), R->Way, Along(), Aside(), FMath::FindDeltaAngleDegrees(-89.f, Car()->GetYaw()), R->MaxRoll, R->MaxPitch));
            ReleaseAll();
            Me()->Mount->Abort();
            for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
            Walls.Reset();
        }, Now);
    }

    // ---------------------------------------------------------------- Водитель-автомат: едет по линии теми же клавишами
    auto Steer = [this, R, Car](double Most)
    {
        FTrip& G = *R;
        const float Dt = GetWorld()->GetDeltaSeconds(), Kmh = Car()->GetKmh(), V = FMath::Abs(Kmh) / 3.6f;
        const FVector2D P = Car()->GetXY();
        // Ближайшая точка линии впереди и точка, на которую смотрит водитель.
        for (int32 I = G.At; I < FMath::Min(G.At + 60, G.Line.Num()); ++I) if (FVector2D::DistSquared(G.Line[I], P) < FVector2D::DistSquared(G.Line[G.At], P) + 1e-3) G.At = I;
        auto Ahead = [&](double Metres) { int32 I = G.At; while (I + 1 < G.Line.Num() && FVector2D::Distance(G.Line[I], P) < Metres) ++I; return I; };
        const FVector2D To = G.Line[Ahead(FMath::Clamp(3.5 + V * .75, 5., 16.))] - P;
        const float Err = FMath::FindDeltaAngleDegrees(Car()->GetYaw(), float(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X))));
        if (G.Back > 0)
        {
            G.Back -= Dt;
            Key(EKeys::W, false); Key(EKeys::SpaceBar, false); Key(EKeys::S, true);
            Key(EKeys::A, G.BackSide > 0); Key(EKeys::D, G.BackSide < 0);
            if (G.Back <= 0) { Key(EKeys::S, false); G.Stuck = 0; }
            return G.Line.Num() - G.At;
        }
        // Колёса выворачивает ровно настолько, сколько нужно дуге.
        const float Want = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(2 * 2.52f * FMath::Sin(FMath::DegreesToRadians(FMath::Clamp(Err, -90.f, 90.f))) / FMath::Max(3.f, float(To.Size())))), -21.f, 21.f), Has = Car()->Movement->GetWheel();
        Key(EKeys::D, Want > Has + .6f); Key(EKeys::A, Want < Has - .6f);
        // Перед поворотом сбрасывает: боковое ускорение не больше трёх.
        double Limit = Most;
        FVector2D Dir = To.GetSafeNormal();
        double Seen = 0;
        for (int32 I = G.At; I + 2 < G.Line.Num() && Seen < 6 + V * V / 5; ++I)
        {
            Seen += FVector2D::Distance(G.Line[I], G.Line[I + 1]);
            const int32 J = Ahead(Seen + 7);
            const FVector2D A = (G.Line[FMath::Min(I + 1, G.Line.Num() - 1)] - G.Line[I]).GetSafeNormal(), B = (G.Line[J] - G.Line[I]).GetSafeNormal();
            const double Turn = FMath::Acos(FMath::Clamp(A | B, -1., 1.));
            if (Turn < .12) continue;
            const double Curve = FMath::Max(6.6, 7 / (2 * FMath::Sin(Turn) + 1e-3));
            Limit = FMath::Min(Limit, 3.6 * FMath::Sqrt(3 * Curve + 2 * 3 * FMath::Max(0., Seen - 4)));
        }
        if (FMath::Abs(Err) > 50) Limit = FMath::Min(Limit, 9.);
        const double Left = FVector2D::Distance(G.Line.Last(), P);
        if (G.Line.Num() - G.At < 20) Limit = FMath::Min(Limit, 5 + Left * 2.2);
        Key(EKeys::S, false);
        Key(EKeys::W, Kmh < Limit);
        Key(EKeys::SpaceBar, Kmh > Limit + 4);
        G.Stuck = V < .4 && !City->IsHolding() ? G.Stuck + Dt : 0;
        if (G.Stuck > 1.5)
        {
            ++G.Backs;
            G.Back = 2.2 + .5 * (G.Backs % 3);
            G.BackSide = (Err > 0) == (G.Backs % 4 != 3) ? 1 : -1;
            G.Log += FString::Printf(TEXT("; сдаёт назад в (%.1f, %.1f)"), P.X, P.Y);
        }
        return G.Line.Num() - G.At;
    };
    /** Линия дорог от машины до точки, шаг около метра. */
    auto Path = [this, R, Car](const FVector2D& To, FVector2D From = FVector2D(0))
    {
        const auto* Guide = UObolonGuide::Get(this);
        if (!Guide || !Guide->GetWays()) return false;
        const FObolonRoute Way = Guide->GetWays()->Find(From.IsZero() ? Car()->GetXY() : From, To, EObolonWayMode::Car);
        const int32 End = Way.Rest == INDEX_NONE ? Way.Line.Num() : Way.Rest + 1;
        for (int32 I = 0; I + 1 < End; ++I)
        {
            const int32 N = FMath::Max(1, FMath::RoundToInt(FVector2D::Distance(Way.Line[I], Way.Line[I + 1])));
            for (int32 K = 0; K < N; ++K) R->Line.Add(FMath::Lerp(Way.Line[I], Way.Line[I + 1], double(K) / N));
        }
        return Way.bOk;
    };

    // ---------------------------------------------------------------- Двор дома: стоит свободно, дверь открывается, выезжает на улицу
    const auto& Home = UObolonHomeSettings::Get();
    if (Wanted(TEXT("Yard")))
    {
        Then([this, Car, &Home]
        {
            City->PlaceOnFoot(Me(), Home.CarAt + FVector2D(FRotator(0, Home.CarYaw, 0).Vector()) * 3.9, Home.CarYaw + 180);
            Car()->SetAt(Home.CarAt, Home.CarYaw);
        }, Settled);
        Then([this, Car, &Home]
        {
            const FTransform At(FRotator(Car()->Movement->GetSlope().Pitch, Car()->GetYaw(), Car()->Movement->GetSlope().Roll), Car()->GetActorLocation());
            TArray<FVector> Doors;
            Car()->FindExits(Doors);
            Check(TEXT("Машина: во дворе стоит свободно, обе двери открываются"), Car()->Movement->Fits(At, 0, Me()) && Doors.Num() == 2, FString::Printf(TEXT("место %s, дверей %d, наклон %.1f° и %.1f°, в %.1f м от точки"),
                Car()->Movement->Fits(At, 0, Me()) ? TEXT("свободно") : TEXT("занято"), Doors.Num(), Car()->Movement->GetSlope().Pitch, Car()->Movement->GetSlope().Roll, FVector2D::Distance(Car()->GetXY(), Home.CarAt)));
        }, Now);
        // -DumpGrid: план двора по столкновениям, клетка 25 см, Saved/CarYard.txt.
        if (FParse::Param(FCommandLine::Get(), TEXT("DumpGrid"))) Then([this, Car, &Home]
        {
            FString Out;
            FCollisionQueryParams Q = Car()->GetSeat()->Query(TEXT("CarYard"));
            Q.AddIgnoredActor(Me());
            for (double Y = -60; Y <= 60; Y += .25)
            {
                for (double X = -60; X <= 60; X += .25)
                {
                    const FVector2D P = Home.CarAt + FVector2D(X, Y);
                    const double Z = City->GroundZ(P);
                    const bool bWall = (City->ReadGrid(P) & 0x2000) != 0, bHit = GetWorld()->OverlapBlockingTestByChannel(FVector(P * 100, Z + 140), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(FVector(12, 12, 90)), Q);
                    Out += bWall ? TEXT("#") : bHit ? TEXT("x") : (City->ReadGrid(P) & 4096) ? TEXT(":") : TEXT(".");
                }
                Out += TEXT("\n");
            }
            FFileHelper::SaveStringToFile(Out, *(FPaths::ProjectSavedDir() / TEXT("CarYard.txt")));
        }, Now);
        Then([this] { Me()->LookAt(City->GetCar()->GetActorLocation() + FVector(0, 0, 130)); }, After(.5f));
        Then([this, Car] { Check(TEXT("Машина: кнопка у машины"), Me()->FindUsable() == Car(), GetNameSafe(Me()->FindUsable())); Key(EKeys::E, true); }, After(.1f));
        Then([this, R] { Key(EKeys::E, false); R->Since = GetWorld()->GetTimeSeconds(); }, [Mine](float T) { return Mine() || T > 14; });
        Then([this, R, Mine, Car] { Check(TEXT("Машина: от E до руля"), Mine(), FString::Printf(TEXT("%.1f с вместе с подходом"), GetWorld()->GetTimeSeconds() - R->Since)); if (!Mine()) Me()->Mount->Restore(Car()); }, After(.3f));
        Then([this, R, Car, Path] { *R = FTrip(); R->Was = Car()->GetXY(); bAir = Path(City->GetPlaces()[3]); }, [this, R, Steer, Watch](float T)
        {
            if (R->Line.Num() < 2) return true;
            Watch();
            return Steer(25) < 3 || R->Way > 260 || T > 120;
        });
        Then([this, R, Car]
        {
            Check(TEXT("Машина: выезжает со двора на улицу"), R->Way > 250 && R->Backs < 4, FString::Printf(TEXT("%.0f м за %.0f с, сдавала назад %d, ударов %d%s"), R->Way, R->Time, R->Backs, R->Hits, *R->Log));
            ReleaseAll();
        }, After(.5f));
    }

    // ---------------------------------------------------------------- Ворота: закрытые держат, открытые пропускают
    if (Wanted(TEXT("Gates"))) for (const TCHAR* Id : {TEXT("WHS.Gate.Barrier"), TEXT("WRK.Gate.Yard"), TEXT("OP1.Gate"), TEXT("OP5.Gate")})
    {
        const FName Gate(Id);
        auto Find = [this, Gate] { return Cast<AObolonDoor>(UObolonWorldRegistrySubsystem::Get(this)->GetCellObjectActor(Gate)); };
        const FString N = FString::Printf(TEXT("Машина, ворота %s: "), Id);
        Then([this, Gate]
        {
            ReleaseAll();
            Me()->Mount->Abort();
            FTransform At;
            bAir = UObolonWorldRegistrySubsystem::Get(this)->GetObjectPlace(Gate, At);
            City->PlaceOnFoot(Me(), FVector2D(At.GetLocation() + At.GetRotation().GetForwardVector() * 900) / 100, 0, At.GetLocation().Z);
        }, Settled);
        Then([] {}, [Find](float T) { return (T > 1 && Find()) || T > 15; });
        for (const bool bOpen : {false, true})
        {
            Then([this, Find, Car, bOpen, R]
            {
                *R = FTrip();
                // Охрана идёт на удар в ворота и встаёт в проезде: машина перед человеком тормозит, створка ждёт. Здесь меряется проезд.
                LiftGuards();
                AObolonDoor* D = Find();
                if (!D) return;
                if (bOpen) D->OpenFor(Me()); else D->Shut();
                // С той стороны, где машине есть место.
                float Width = 0;
                const FVector Mid = D->GetMiddle(Width);
                R->Left = 0;
                for (const double Side : {1., -1.}) for (const double Far : {900., 750., 620.})
                {
                    if (R->Left) break;
                    const FVector Out = D->GetActorForwardVector() * Side;
                    Me()->Mount->Abort();
                    Car()->SetAt(FVector2D(Mid + Out * Far) / 100, float((-Out).Rotation().Yaw), Mid.Z);
                    if (!Car()->Movement->Fits(FTransform(Car()->GetActorRotation(), Car()->GetActorLocation() + FVector(0, 0, 8)), 4, Me())) continue;
                    R->Left = Side;
                    R->Since = Far / 100;
                }
                // Сошедший герой остался бы у самых ворот, и створка не пошла бы на него.
                Me()->SetActorLocation(Car()->GetActorLocation() + Car()->GetActorRightVector() * 260 + FVector(0, 0, 110), false, nullptr, ETeleportType::TeleportPhysics);
            }, [this](float T) { LiftGuards(); return T > 3.5f; });
            Then([this, Car, R] { Me()->SetActorLocation(Car()->GetActorLocation() + Car()->GetActorRightVector() * 260 + FVector(0, 0, 110), false, nullptr, ETeleportType::TeleportPhysics); bAir = Me()->Mount->Restore(Car()); R->Was = Car()->GetXY(); }, After(.3f));
            Then([this] { Key(EKeys::W, true); }, [this, R, Car, Watch](float T) { Watch(); LiftGuards(); Key(EKeys::W, Car()->GetKmh() < 14); return R->Way > R->Since + 2.8 || R->Hits || T > 9; });
            Then([this, N, R, bOpen, Find]
            {
                ReleaseAll();
                const bool bThere = Find() && R->Left != 0 && bAir;
                const float Nose = R->Since - R->Way - 2.51;
                Check(N + (bOpen ? TEXT("открытые пропускают") : TEXT("закрытые держат")), bThere && (bOpen ? R->Way > R->Since + 2.6 : Nose > -.3f), FString::Printf(TEXT("%sпроехала %.1f м, ворота в %.1f м, открыты на %.0f%%%s"),
                    bThere ? TEXT("") : TEXT("не встала; "), R->Way, R->Since, Find() ? Find()->GetAlpha() * 100 : -1.f, *R->Log));
            }, After(.3f));
        }
    }

    // ---------------------------------------------------------------- Круг по городу
    if (Wanted(TEXT("Lap")))
    {
        Then([this, Car]
        {
            ReleaseAll();
            Me()->Mount->Abort();
            City->PlaceOnFoot(Me(), City->GetStops()[0] + FVector2D(0, 5), 0);
            Car()->SetAt(City->GetStops()[0], -89);
        }, Settled);
        Then([this, R, Car, Path, &Home]
        {
            Mended(Car());
            bAir = Me()->Mount->Restore(Car());
            *R = FTrip();
            R->Was = Car()->GetXY();
            FVector2D From = R->Was;
            for (int32 I = 1; I < City->GetStops().Num(); ++I) { Path(City->GetStops()[I], From); if (R->Line.Num()) From = R->Line.Last(); }
            Path(Home.CarAt, From);
            UE_LOG(LogTemp, Display, TEXT("Car lap: %d points"), R->Line.Num());
        }, After(.5f));
        Then([] {}, [this, R, Steer, Watch, Car](float T)
        {
            if (R->Line.Num() < 2) return true;
            Watch();
            if (Car()->GetState().Engine < 100) Mended(Car()); // круг проверяет дорогу, а не ремонт
            const int32 Was = R->Backs;
            const int32 Rest = Steer(60);
            if (R->Backs != Was && CVarCarTrace.GetValueOnGameThread()) UE_LOG(LogTemp, Display, TEXT("Car stuck at %s yaw %.0f"), *Car()->GetXY().ToString(), Car()->GetYaw());
            // Шесть попыток на месте: дальше переставляет на линию, это провал участка.
            if (R->Way - R->Worst > 15) { R->Worst = R->Way; R->Lost = 0; } else if (R->Backs != Was && ++R->Lost > 6)
            {
                R->Lost = 0;
                ++Bad;
                R->At = FMath::Min(R->At + 15, R->Line.Num() - 2);
                const FVector2D D = R->Line[R->At + 1] - R->Line[R->At];
                Car()->SetAt(R->Line[R->At], float(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X))));
                R->Log += TEXT("; переставлена");
            }
            return Rest < 4 || T > 1500;
        });
        Then([this, R]
        {
            Check(TEXT("Машина: круг по городу"), R->Line.Num() - R->At < 5 && R->Way > 2000 && R->Backs <= 6 && !Bad, FString::Printf(TEXT("%.0f из %d м за %.0f с, до %.0f км/ч, по дороге %d%%, качка до %.0f см, крен %.1f°, клевок %.1f°, сдавала назад %d, переставляли %d, ударов %d%s"),
                R->Way, R->Line.Num(), R->Time, R->Top, R->Frames ? 100 * R->Roads / R->Frames : 0, R->MaxHeave, R->MaxRoll, R->MaxPitch, R->Backs, Bad, R->Hits, *R->Log.Left(900)));
            ReleaseAll();
            Me()->Mount->Abort();
        }, Now);
    }
    AddCarCareChecks();
}
