// Проверка карты и маршрутов. Tools\MeasureJump.ps1 -City -Only Map — двести случайных путей, перестроение, цель, замеченные люди,
// мышь и геймпад. Линии пишутся в Saved/Routes.txt: их проверяет Tools\Env\ways.py --check Saved\Routes.txt.
// -Only Walk — герой проходит линию ногами от дома до рынка и до каждой заставы. Описание: Docs/World/Map.md.
#include "ObolonProbeStands.h"
#include "ObolonGuard.h"
#include "ObolonGuide.h"
#include "ObolonMap.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace ObolonProbeMap
{
    static FVector2D Flat(const AActor* A) { return FVector2D(A->GetActorLocation()) / 100; }
    static const TCHAR* ModeName(EObolonWayMode M) { return M == EObolonWayMode::Foot ? TEXT("foot") : M == EObolonWayMode::Ride ? TEXT("ride") : TEXT("car"); }
    struct FBulk { TArray<FString> Lines; int32 Asked = 0, Found = 0; double Worst = 0, Sum = 0; FString Lost; };
    struct FMem { TFuture<FBulk> Bulk; FBulk Got; int32 Searches = 0; double Slow = 0, Real = 0; FVector2D A, B; TWeakObjectPtr<AObolonGuard> Guard; bool bOk = false; float Zoom = 0; FObolonMapUse* Use = nullptr; };

    /** Случайные пары: обе точки свободны и стоят не дальше 40 м от сети, по которой можно ехать или идти. */
    static FBulk Search(TSharedPtr<const FObolonWays> W, int32 Pairs)
    {
        FBulk Out;
        FRandomStream R(20261228);
        FVector2f Lo(1e9f, 1e9f), Hi(-1e9f, -1e9f);
        for (const FVector2f& P : W->GetPoints()) { Lo = FVector2f(FMath::Min(Lo.X, P.X), FMath::Min(Lo.Y, P.Y)); Hi = FVector2f(FMath::Max(Hi.X, P.X), FMath::Max(Hi.Y, P.Y)); }
        for (int32 I = 0; I < Pairs; ++I)
        {
            const EObolonWayMode Mode = EObolonWayMode(I % 4 == 3 ? 2 : I % 4 == 2 ? 1 : 0); // половина пешком, по четверти верхом и в машине
            FVector2D E[2];
            for (FVector2D& P : E)
                for (int32 Try = 0; Try < 4000; ++Try) { P = FVector2D(R.FRandRange(Lo.X, Hi.X), R.FRandRange(Lo.Y, Hi.Y)); if (W->IsFree(P) && W->Off(P, Mode) < 40) break; }
            const FObolonRoute Way = W->Find(E[0], E[1], Mode);
            ++Out.Asked;
            // Пешком линия кончается у самой цели; транспорт может встать на дороге рядом, дальше пунктир.
            const bool bOk = Way.bOk && Way.Line.Num() > 1 && (Way.Rest == INDEX_NONE || FVector2D::Distance(Way.Line[Way.Rest], E[1]) < 60);
            Out.Found += bOk;
            if (!bOk) Out.Lost += FString::Printf(TEXT(" %s %.0f,%.0f-%.0f,%.0f;"), ModeName(Mode), E[0].X, E[0].Y, E[1].X, E[1].Y);
            Out.Worst = FMath::Max(Out.Worst, Way.Millis);
            Out.Sum += Way.Millis;
            FString L = ModeName(Mode);
            for (int32 K = Way.Head; K < (Way.Rest == INDEX_NONE ? Way.Line.Num() : Way.Rest + 1); ++K) L += FString::Printf(TEXT(" %.2f %.2f"), Way.Line[K].X, Way.Line[K].Y);
            Out.Lines.Add(L);
        }
        return Out;
    }
}
using namespace ObolonProbeMap;

void AObolonProbe::AddMapChecks()
{
    const TSharedRef<FMem> M = MakeShared<FMem>();
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    auto Guide = [this] { return UObolonGuide::Get(this); };
    auto Hud = [this] { return Cast<AObolonHUD>(PC->GetHUD()); };

    Then([] {}, [Guide](float T) { return (Guide() && Guide()->GetWays()) || T > 20; });
    Then([=, this]
    {
        const auto W = Guide() ? Guide()->GetWays() : nullptr;
        Check(TEXT("Сеть путей и места карты загружены"), W && W->NumEdges() > 20000 && Guide()->GetPlaces().Num() > 60, FString::Printf(TEXT("точек %d, отрезков %d, мест %d"), W ? W->NumPoints() : 0, W ? W->NumEdges() : 0, Guide()->GetPlaces().Num()));
        if (W) M->Bulk = Async(EAsyncExecution::Thread, [W] { return Search(W, 200); });
    }, [M](float T) { return !M->Bulk.IsValid() || M->Bulk.IsReady(); });
    Then([=, this]
    {
        if (!M->Bulk.IsValid()) return;
        M->Got = M->Bulk.Consume();
        const FBulk& B = M->Got;
        FFileHelper::SaveStringArrayToFile(B.Lines, *(FPaths::ProjectSavedDir() / TEXT("Routes.txt")));
        Check(TEXT("Двести случайных пар: путь находится всегда"), B.Asked == 200 && B.Found == B.Asked, FString::Printf(TEXT("%d из %d%s"), B.Found, B.Asked, *B.Lost.Left(400)));
        Check(TEXT("Поиск не дольше 20 мс"), B.Worst <= 20, FString::Printf(TEXT("в среднем %.1f мс, худший %.1f мс"), B.Sum / FMath::Max(1, B.Asked), B.Worst));
    }, Now);

    // Цель и линия в игре.
    Then([=, this] { City->SetHours(12); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 0); Guide()->ClearGoal(); }, Ready);
    Then([=, this]
    {
        M->A = Flat(Me());
        M->Searches = Guide()->GetSearches();
        const FObolonPlace* P = Guide()->FindPlace(TEXT("Market"));
        if (P) Guide()->SetGoal(P->At, P->Id);
        M->Slow = 0; M->Real = FPlatformTime::Seconds();
    }, [=, this](float T)
    {
        const double Was = M->Real;
        M->Real = FPlatformTime::Seconds();
        if (T > .05f) M->Slow = FMath::Max(M->Slow, M->Real - Was);
        return Guide()->GetRoute().bOk || T > 5;
    });
    Then([=, this]
    {
        const FObolonRoute& R = Guide()->GetRoute();
        Check(TEXT("Цель на рынке: линия от игрока до места"), R.bOk && FVector2D::Distance(R.Line[0], M->A) < 3 && Guide()->GetLeft() > 400 && Guide()->GetLeft() < 2500 && Guide()->GetMode() == EObolonWayMode::Foot,
            FString::Printf(TEXT("%.0f м, точек %d, осталось %.0f м, искали %d раз, поиск %.1f мс, кадр не дольше %.1f мс"), R.Length, R.Line.Num(), Guide()->GetLeft(), Guide()->GetSearches() - M->Searches, R.Millis, M->Slow * 1000));
        M->Searches = Guide()->GetSearches();
        M->B = Guide()->GetRoute().bOk ? Guide()->GetRoute().Line[FMath::Min(6, Guide()->GetRoute().Line.Num() - 1)] : M->A;
        City->PlaceOnFoot(Me(), M->B, 0);
    }, Ready);
    Then([=, this]
    {
        const bool bKept = Guide()->GetSearches() == M->Searches;
        // В сторону от линии на 60 м, где человек помещается.
        const auto W = Guide()->GetWays();
        FVector2D To = M->B;
        for (int32 K = 0; K < 72; ++K) { const FVector2D Q = Flat(Me()) + FVector2D(FMath::Cos(K * .35), FMath::Sin(K * .35)) * 60; double Off = 1e9; for (const FVector2D& P : Guide()->GetRoute().Line) Off = FMath::Min(Off, FVector2D::Distance(P, Q)); if (W->IsFree(Q) && Off > 35 && City->Allows(Q)) { To = Q; break; } }
        Check(TEXT("На линии путь не строится заново"), bKept, FString::Printf(TEXT("поисков %d"), Guide()->GetSearches() - M->Searches));
        M->B = To;
        City->PlaceOnFoot(Me(), To, 0);
    }, [=, this](float T) { return (!City->IsHolding() && T > 3 && !Guide()->IsSearching()) || Late(T); });
    Then([=, this]
    {
        const FObolonRoute& R = Guide()->GetRoute();
        Check(TEXT("Сошёл с линии дальше 25 м: путь построен заново от него"), Guide()->GetSearches() == M->Searches + 1 && R.bOk && FVector2D::Distance(R.Line[0], M->B) < 4, FString::Printf(TEXT("поисков %d, начало в %.1f м"), Guide()->GetSearches() - M->Searches, R.bOk ? FVector2D::Distance(R.Line[0], M->B) : -1));
        // Сохранение: цель на месте после загрузки.
        auto* Player = Cast<AObolonPlayer>(PC);
        M->bOk = Player && Player->SaveGame();
        Guide()->ClearGoal();
        M->bOk = M->bOk && !Guide()->HasGoal() && Player->LoadGame();
    }, [=, this](float T) { return (!City->IsHolding() && T > 3) || Late(T); });
    Then([=, this]
    {
        const FObolonPlace* P = Guide()->FindPlace(TEXT("Market"));
        Check(TEXT("Цель пережила сохранение и загрузку"), M->bOk && P && Guide()->HasGoal() && Guide()->GetGoal().Equals(P->At, .1) && Guide()->GetGoalName() == P->Name, Guide()->GetGoalName());
        // Дошёл: цель снята.
        Guide()->SetGoal(Flat(Me()) + FVector2D(12, 0));
    }, After(.5f));
    Then([=, this] { M->bOk = Guide()->HasGoal(); Guide()->SetGoal(Flat(Me()) + FVector2D(5, 0)); }, After(.5f));
    Then([=, this] { Check(TEXT("Цель снимается в восьми метрах"), M->bOk && !Guide()->HasGoal(), TEXT("за 12 м стоит, за 5 м снята")); }, Now);

    // Большая карта мышью.
    const FVector2D Mid(700, 500);
    Then([=, this] { Key(EKeys::M, true); }, After(.15f));
    Then([=, this]
    {
        Key(EKeys::M, false);
        M->Use = Hud() && Hud()->IsBigMapOpen() ? &Hud()->GetMapUse() : nullptr;
        if (!M->Use) return;
        M->Use->Hand = Mid;
        M->Zoom = M->Use->Zoom;
        M->A = M->Use->Centre;
    }, After(.1f));
    Then([=, this] { if (M->Use) Key(EKeys::MouseScrollUp, true); }, After(.05f));
    Then([=, this] { if (M->Use) { Key(EKeys::MouseScrollUp, false); M->bOk = M->Use->Zoom > M->Zoom * 1.2f; M->A = M->Use->Centre; M->Use->Hand = Mid; Key(EKeys::LeftMouseButton, true); } }, After(.05f));
    Then([=, this] { if (M->Use) M->Use->Hand = Mid + FVector2D(120, 40); }, After(.05f));
    Then([=, this] { if (M->Use) Key(EKeys::LeftMouseButton, false); }, After(.05f));
    Then([=, this]
    {
        const double Moved = M->Use ? FVector2D::Distance(M->Use->Centre, M->A) : 0;
        Check(TEXT("Мышь: колесо приближает, протяжка двигает и цели не ставит"), M->Use && M->bOk && Moved > 20 && !Guide()->HasGoal(), FString::Printf(TEXT("масштаб %.2f → %.2f, карта сдвинулась на %.0f м"), M->Zoom, M->Use ? M->Use->Zoom : 0, Moved));
        if (M->Use) { M->Use->Hand = Mid; Key(EKeys::LeftMouseButton, true); }
    }, After(.05f));
    Then([=, this] { if (M->Use) Key(EKeys::LeftMouseButton, false); }, After(.1f));
    Then([=, this] { M->bOk = Guide()->HasGoal(); if (M->Use) Key(EKeys::LeftMouseButton, true); }, After(.05f));
    Then([=, this] { if (M->Use) Key(EKeys::LeftMouseButton, false); }, After(.1f));
    Then([=, this] { Check(TEXT("Мышь: нажатие ставит цель, повторное снимает"), M->bOk && !Guide()->HasGoal(), FString::Printf(TEXT("поставлена %d, осталась %d"), M->bOk, Guide()->HasGoal())); }, Now);
    // Геймпад: стик двигает, крестовина выбирает строку, A ставит цель в середине.
    auto Axis = [this](const FKey& K, double V) { PC->InputKey(FInputKeyParams(K, V, 1.f / 60, 1)); };
    Then([=, this] { if (M->Use) { M->A = M->Use->Centre; M->Zoom = M->Use->Zoom; } }, [=](float T) { Axis(EKeys::Gamepad_LeftX, .9); return T > .4f; });
    Then([=, this] { Axis(EKeys::Gamepad_LeftX, 0); if (M->Use) M->B = M->Use->Centre; }, [=](float T) { Axis(EKeys::Gamepad_RightY, .9); return T > .4f; });
    Then([=, this] { Axis(EKeys::Gamepad_RightY, 0); Key(EKeys::Gamepad_FaceButton_Bottom, true); }, After(.1f));
    Then([=, this]
    {
        Key(EKeys::Gamepad_FaceButton_Bottom, false);
        const double Moved = FVector2D::Distance(M->A, M->B);
        Check(TEXT("Геймпад: левый стик двигает, правый приближает, A ставит цель"), M->Use && M->Use->bPad && Moved > 5 && M->Use->Zoom > M->Zoom * 1.2f && Guide()->HasGoal(), FString::Printf(TEXT("сдвиг %.0f м, масштаб %.2f → %.2f, цель %d"), Moved, M->Zoom, M->Use ? M->Use->Zoom : 0, Guide()->HasGoal()));
        Key(EKeys::Gamepad_DPad_Down, true);
    }, After(.1f));
    Then([=, this] { Key(EKeys::Gamepad_DPad_Down, false); M->bOk = Guide()->Shows(0); Key(EKeys::Gamepad_FaceButton_Left, true); }, After(.1f));
    Then([=, this]
    {
        Key(EKeys::Gamepad_FaceButton_Left, false);
        Check(TEXT("Геймпад: крестовина и X выключают строку списка"), M->bOk && !Guide()->Shows(0), FString::Printf(TEXT("строка %d"), M->Use ? M->Use->Row : -1));
        Guide()->Toggle(0);
        Guide()->ClearGoal();
        if (M->Use) M->Use->Hand.Reset();
        Key(EKeys::M, true);
    }, After(.1f));
    Then([=, this] { Key(EKeys::M, false); Check(TEXT("Карта закрылась, герой снова ходит"), Hud() && !Hud()->IsBigMapOpen() && !PC->IsLookInputIgnored() && Me()->InputEnabled(), TEXT("да")); }, After(.1f));

    // За спиной у охранника в десяти метрах, где его ничто не загораживает.
    auto Behind = [=, this]
    {
        const FVector G = M->Guard->GetActorLocation(), Back = -M->Guard->GetActorForwardVector();
        FVector2D To = FVector2D(G + Back * 1200) / 100;
        for (int32 K = 0; K < 24; ++K) { const FVector D = Back.RotateAngleAxis(K / 2 * (K % 2 ? 15.f : -15.f), FVector::UpVector); FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, G + FVector(0, 0, 60), G + D * 1100 + FVector(0, 0, 60), ECC_Visibility)) { To = FVector2D(G + D * 1000) / 100; break; } }
        City->PlaceOnFoot(Me(), To, 0);
    };
    // Люди: незамеченного нет, замеченный есть и гаснет через десять секунд, мёртвый пропадает сразу.
    Then([=, this] { City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 180); Me()->Arsenal->Stow(TEXT("Probe"), true); }, [=, this](float T) { int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) N += It->IsAwake(); return (!City->IsHolding() && N >= 5 && T > 14) || Late(T); });
    Then([=, this]
    {
        int32 N = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) N += FVector::Dist2D(It->GetActorLocation(), Me()->GetActorLocation()) < 6000;
        Check(TEXT("Охрана за забором, никого не видел: на карте пусто"), N >= 4 && Guide()->GetSeen().IsEmpty(), FString::Printf(TEXT("рядом %d, на карте %d"), N, Guide()->GetSeen().Num()));
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (It->GetId() == TEXT("WHS.Yard.Guard.Yard")) M->Guard = *It;
        if (!M->Guard.IsValid()) return;
        Behind();
    }, [=, this](float T)
    {
        if (M->Guard.IsValid()) PC->SetControlRotation((M->Guard->GetActorLocation() - Me()->GetPawnViewLocation()).Rotation());
        Me()->Stats->Refill();
        return Guide()->GetSeen().Num() > 0 || T > 6;
    });
    Then([=, this]
    {
        const FObolonSeen* S = M->Guard.IsValid() ? Guide()->GetSeen().Find(M->Guard) : nullptr;
        M->bOk = S != nullptr;
        Check(TEXT("Увидел охранника: он на карте там, где стоит"), S && FVector2D::Distance(S->At, Flat(M->Guard.Get())) < 1, FString::Printf(TEXT("на карте %d"), Guide()->GetSeen().Num()));
        City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 180);
        PC->SetControlRotation(FRotator(0, 180, 0));
    }, [this](float T) { PC->SetControlRotation(FRotator(0, 180, 0)); Me()->Stats->Refill(); return T > 6; });
    Then([=, this] { const bool bStill = M->Guard.IsValid() && Guide()->GetSeen().Contains(M->Guard); M->bOk = M->bOk && bStill; }, [this](float T) { PC->SetControlRotation(FRotator(0, 180, 0)); Me()->Stats->Refill(); return T > 6; });
    Then([=, this]
    {
        Check(TEXT("Без контакта метка держится, а через десять секунд гаснет"), M->bOk && Guide()->GetSeen().IsEmpty(), FString::Printf(TEXT("через 6 с была %d, через 12 с на карте %d"), M->bOk, Guide()->GetSeen().Num()));
        if (!M->Guard.IsValid()) return;
        Behind();
    }, [=, this](float T)
    {
        if (M->Guard.IsValid()) PC->SetControlRotation((M->Guard->GetActorLocation() - Me()->GetPawnViewLocation()).Rotation());
        Me()->Stats->Refill();
        return Guide()->GetSeen().Contains(M->Guard) || T > 6;
    });
    Then([=, this] { M->bOk = M->Guard.IsValid() && Guide()->GetSeen().Contains(M->Guard); if (M->Guard.IsValid()) M->Guard->Stats->Damage(1000); }, [this](float T) { Me()->Stats->Refill(); return T > .6f; });
    Then([=, this] { Check(TEXT("Убитый пропадает с карты"), M->bOk && !Guide()->GetSeen().Contains(M->Guard), FString::Printf(TEXT("был %d"), M->bOk)); Me()->Arsenal->Stow(TEXT("Probe"), false); }, Now);
}

/** Герой идёт по линии карты: до рынка и до каждой заставы. Застрял — место в отчёт, дальше по линии. */
void AObolonProbe::AddRouteWalks()
{
    struct FWalk { double Best = 0, Clock = 0, Total = 0, Off = 0, Start = 0; int32 Stuck = 0, Hops = 0; FString Where; bool bTried = false; };
    FString Only;
    FParse::Value(FCommandLine::Get(), TEXT("ProbePlace="), Only);
    for (const TCHAR* To : {TEXT("Market"), TEXT("OP1"), TEXT("OP2"), TEXT("OP3"), TEXT("OP4"), TEXT("OP5")})
    {
        if (!Only.IsEmpty() && Only != To) continue;
        const FName Id(To);
        const TSharedRef<FWalk> W = MakeShared<FWalk>();
        auto Guide = [this] { return UObolonGuide::Get(this); };
        Then([=, this]
        {
            ReleaseAll();
            const FObolonPlace* Home = Guide()->FindPlace(TEXT("Home"));
            City->SetHours(12);
            City->PlaceOnFoot(Me(), Home && Guide()->GetWays() && Guide()->GetWays()->IsFree(Home->At) ? Home->At : City->GetPlaces()[0], 0);
        }, [=, this](float T) { return (!City->IsHolding() && T > 1 && Guide()->GetWays()) || Late(T); });
        Then([=, this] { if (const FObolonPlace* P = Guide()->FindPlace(Id)) Guide()->SetGoal(P->At, P->Id); }, [=, this](float T) { return Guide()->GetRoute().bOk || T > 5; });
        Then([=, this] { W->Start = W->Best = Guide()->GetLeft(); W->Clock = GetWorld()->GetTimeSeconds(); W->Total = W->Clock; }, [=, this](float T)
        {
            UObolonGuide* G = Guide();
            if (!G->HasGoal() || T > 900 || !G->GetRoute().bOk) return true;
            if (City->IsHolding()) { W->Clock = GetWorld()->GetTimeSeconds(); return false; }
            Me()->Stats->Refill();
            const FObolonRoute& R = G->GetRoute();
            // Точка на линии в двух с половиной метрах впереди.
            auto Ahead = [&](double Far) { FVector2D P = G->GetOn(); for (int32 K = G->GetLeg() + 1; K < R.Line.Num(); ++K) { const double L = FVector2D::Distance(P, R.Line[K]); if (L >= Far) return P + (R.Line[K] - P) * (Far / L); Far -= L; P = R.Line[K]; } return P; };
            const FVector2D At = Flat(Me()), D = Ahead(2.5) - At;
            W->Off = FMath::Max(W->Off, FVector2D::Distance(At, G->GetOn()));
            PC->SetControlRotation(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0));
            Key(EKeys::W, true);
            Key(EKeys::LeftShift, true);
            const double Now = GetWorld()->GetTimeSeconds();
            if (G->GetLeft() < W->Best - 1) { W->Best = G->GetLeft(); W->Clock = Now; W->bTried = false; }
            Key(EKeys::SpaceBar, Now - W->Clock > 2 && Now - W->Clock < 2.2);
            if (Now - W->Clock > 2 && !W->bTried) { W->bTried = true; ++W->Hops; }
            if (Now - W->Clock > 7)
            {
                ++W->Stuck;
                W->Where += FString::Printf(TEXT(" %.1f,%.1f"), At.X, At.Y);
                UE_LOG(LogTemp, Warning, TEXT("Walk %s stuck at %.2f %.2f, on the line %.2f %.2f, left %.0f"), To, At.X, At.Y, G->GetOn().X, G->GetOn().Y, G->GetLeft());
                ReleaseAll();
                City->PlaceOnFoot(Me(), Ahead(6), PC->GetControlRotation().Yaw);
                W->Clock = Now + 1;
            }
            return false;
        });
        Then([=, this]
        {
            ReleaseAll();
            const bool bThere = !Guide()->HasGoal();
            const FString Title = FString::Printf(TEXT("По линии карты от дома до места %s"), To);
            Check(Title, bThere && !W->Stuck && W->Start > 100, FString::Printf(TEXT("%.0f м за %.0f с, дошёл %d, от линии не дальше %.1f м, перепрыгивал %d раз, застрял %d%s%s"), W->Start, GetWorld()->GetTimeSeconds() - W->Total, bThere, W->Off, W->Hops, W->Stuck, W->Stuck ? TEXT(":") : TEXT(""), *W->Where));
            Guide()->ClearGoal();
        }, [](float) { return true; });
    }
}
