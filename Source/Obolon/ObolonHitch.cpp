// Запись рывков в обычной игре и на готовом маршруте. Отвечает на три вопроса: где, сколько, что в этот миг грузилось.
//   -ObolonHitches=<файл>   csv: кадры дольше -HitchOver (16,7 мс) — секунда, место, шаг маршрута, длительность, потоки, уборка памяти, загруженные ассеты
//   -ObolonRoute            герой сам идёт от дома через рынок и заставу до набережной по линии карты, стреляет, открывает окна; потом игра закрывается
//   -RouteLegs=<список>     только эти отрезки: Home,Yard,Market,OP1,River
//   -RouteCut=<имена>       что выключить ради сравнения: sky, capture, moon, ink (AObolonCity::Cut); остальное — консольными переменными
// Запуск: Tools\Hitches.ps1. Описание: Docs/Tests/CombatTests.md. Езда по городу — ObolonPerf.cpp, бой — ObolonPerfArms.cpp.
#include "CoreMinimal.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonGuide.h"
#include "ObolonHome.h"
#include "ObolonInventory.h"
#include "ObolonStats.h"
#include "ObolonVendor.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UnrealClient.h"
#include "UObject/UObjectGlobals.h"

namespace
{
struct FObolonHitch : public FTickableGameObject
{
    // ---- Запись
    FString File;
    TArray<FString> Out;
    TArray<float> Frames;
    /** Что грузилось с прошлого кадра. Загрузки бывают и из других потоков. */
    FCriticalSection Lock;
    TArray<FString> Loads;
    TAtomic<int32> Waits{0};
    double GcFrom = 0, GcMs = 0, Last = 0, Started = 0;
    float Over = 16.7f;
    int32 Slow16 = 0, Slow33 = 0, StepFrom = 0;
    /** Время потоков и видеокарты в кадре: игра, отрисовка, RHI, видеокарта. Движок обновляет эти числа посреди кадра, поэтому долгий кадр ждёт следующего. */
    struct FTimes { float T[4]; };
    TArray<FTimes> Times;
    FString Head, Tail;
    FTimes Late;
    bool bHooked = false;

    // ---- Маршрут
    struct FStep { FString Name; TFunction<void()> Begin; TFunction<bool(float)> Until; bool bCount = true; };
    TArray<FStep> Plan;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    int32 At = -1, Fired = 0;
    double Since = 0, Best = 0, BestAt = 0, NextAct = 0, Quiet = 0;
    int32 Stuck = 0, Act = 0;
    bool bRoute = false, bDone = false, bHeld = false;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonHitch, STATGROUP_Tickables); }
    virtual bool IsTickable() const override
    {
        static const bool bOn = FCString::Strifind(FCommandLine::Get(), TEXT("-ObolonHitches=")) != nullptr;
        return bOn && !bDone;
    }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    AObolonPlayer* Player() const { return Cast<AObolonPlayer>(PC.Get()); }
    UObolonGuide* Guide() const { return UObolonGuide::Get(PC.Get()); }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }
    void Release() { for (const FKey& K : {EKeys::W, EKeys::LeftShift, EKeys::SpaceBar, EKeys::LeftMouseButton, EKeys::RightMouseButton}) Key(K, false); bHeld = false; }

    void Hook()
    {
        bHooked = true;
        Started = Last = FPlatformTime::Seconds();
        FParse::Value(FCommandLine::Get(), TEXT("ObolonHitches="), File);
        FParse::Value(FCommandLine::Get(), TEXT("HitchOver="), Over);
        bRoute = FParse::Param(FCommandLine::Get(), TEXT("ObolonRoute"));
        FCoreDelegates::OnSyncLoadPackage.AddLambda([this](const FString& Name) { FScopeLock L(&Lock); Loads.Add(TEXT("!") + Name); });
        FCoreDelegates::GetOnAsyncLoadPackage().AddLambda([this](FStringView Name) { FScopeLock L(&Lock); Loads.Add(FString(Name)); });
        FCoreDelegates::OnAsyncLoadingFlush.AddLambda([this] { ++Waits; });
        FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddLambda([this] { GcFrom = FPlatformTime::Seconds(); });
        FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([this] { GcMs += (FPlatformTime::Seconds() - GcFrom) * 1000; });
        Out.Add(TEXT("second,step,x_m,y_m,frame_ms,game_ms,render_ms,rhi_ms,gpu_ms,gc_ms,waits,sync_loads,async_loads,what"));
    }

    void Write(const FString& Step)
    {
        const double Now = FPlatformTime::Seconds();
        const float Ms = float((Now - Last) * 1000);
        Last = Now;
        TArray<FString> Got;
        { FScopeLock L(&Lock); Swap(Got, Loads); }
        const int32 Waited = Waits.Exchange(0);
        const double Gc = GcMs;
        GcMs = 0;
        const uint32 Cycles[] = {GGameThreadTime, GRenderThreadTime, GRHIThreadTime, RHIGetGPUFrameCycles(0)};
        FTimes Now4;
        for (int32 I = 0; I < 4; ++I) Now4.T[I] = FPlatformTime::ToMilliseconds(Cycles[I]);
        Flush(Now4);
        Times.Add(Now4);
        Frames.Add(Ms);
        Slow16 += Ms > 16.7f;
        Slow33 += Ms > 33.3f;
        if (Ms <= Over)
        {
            // Загрузка в кадре, которая в этот раз обошлась: завтра на другом диске она станет рывком.
            FString Names;
            for (const FString& G : Got) if (G.StartsWith(TEXT("!"))) Names += TEXT(" ") + G.Mid(1).Replace(TEXT("/Game/"), TEXT(""));
            if (!Names.IsEmpty()) Out.Add(FString::Printf(TEXT("# load %.2f s, %s, %.1f ms:%s"), Now - Started, *Step, Ms, *Names));
            return;
        }
        int32 Sync = 0;
        FString What;
        for (int32 I = 0; I < Got.Num(); ++I)
        {
            Sync += Got[I].StartsWith(TEXT("!"));
            if (I < 12) What += (I ? TEXT(" ") : TEXT("")) + Got[I].Replace(TEXT("/Game/"), TEXT(""));
        }
        if (Got.Num() > 12) What += FString::Printf(TEXT(" +%d"), Got.Num() - 12);
        const FVector P = Me() ? Me()->GetActorLocation() / 100 : FVector::ZeroVector;
        Head = FString::Printf(TEXT("%.2f,%s,%.0f,%.0f,%.1f"), Now - Started, *Step, P.X, P.Y, Ms);
        Tail = FString::Printf(TEXT("%.1f,%d,%d,%d,%s"), Gc, Waited, Sync, Got.Num() - Sync, *What);
        Late = Now4;
        // Обычную игру закрывает человек: файл пишется по ходу дела.
        if (!bRoute) Save(false);
    }
    void Flush(const FTimes& Next)
    {
        if (Head.IsEmpty()) return;
        FString Mid;
        for (int32 I = 0; I < 4; ++I) Mid += FString::Printf(TEXT(",%.1f"), FMath::Max(Late.T[I], Next.T[I]));
        Out.Add(Head + Mid + TEXT(",") + Tail);
        Head.Reset();
    }
    static float Of(TArray<float> A, double Q) { if (A.IsEmpty()) return 0; A.Sort(); return A[FMath::Clamp(FMath::CeilToInt32(Q * A.Num()) - 1, 0, A.Num() - 1)]; }
    void Save(bool bEnd)
    {
        TArray<FString> All = Out;
        if (bEnd)
        {
            double Sum = 0;
            for (float F : Frames) Sum += F;
            All.Add(FString::Printf(TEXT("# frames %d in %.0f s, median %.2f ms, 95%% %.2f, 99%% %.2f, longest %.1f, over 16.7 ms %d, over 33 ms %d, stuck %d, memory %.0f MB"),
                Frames.Num(), Sum / 1000, Of(Frames, .5), Of(Frames, .95), Of(Frames, .99), Of(Frames, 1), Slow16, Slow33, Stuck, FPlatformMemory::GetStats().UsedPhysical / 1048576.));
        }
        FFileHelper::SaveStringArrayToFile(All, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    // ---- Шаги маршрута
    void Walk(const TCHAR* Name, FName Place, FVector2D To = FVector2D::ZeroVector)
    {
        Plan.Add({FString(Name), [this, Place, To]
        {
            const FObolonPlace* P = Place.IsNone() ? nullptr : Guide()->FindPlace(Place);
            Guide()->SetGoal(P ? P->At : To, Place);
            Best = 1e9;
            BestAt = FPlatformTime::Seconds();
            NextAct = BestAt + 8;
        }, [this](float T)
        {
            UObolonGuide* G = Guide();
            Me()->Stats->Refill();
            if (T < 1.5f || G->IsSearching()) return false;
            if (!G->HasGoal() || !G->GetRoute().bOk || T > 420) { Release(); G->ClearGoal(); return true; }
            const FObolonRoute& R = G->GetRoute();
            auto Ahead = [&](double Far) { FVector2D P = G->GetOn(); for (int32 K = G->GetLeg() + 1; K < R.Line.Num(); ++K) { const double L = FVector2D::Distance(P, R.Line[K]); if (L >= Far) return P + (R.Line[K] - P) * (Far / L); Far -= L; P = R.Line[K]; } return P; };
            const FVector2D Here = FVector2D(Me()->GetActorLocation()) / 100, D = Ahead(2.5) - Here;
            const double Now = FPlatformTime::Seconds();
            // Голову поворачивает не рывком: так смотрит и человек, и тени успевают.
            PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), FRotator(-4, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0), FApp::GetDeltaTime(), 6));
            Key(EKeys::W, true);
            Key(EKeys::LeftShift, true);
            if (G->GetLeft() < Best - 1) { Best = G->GetLeft(); BestAt = Now; }
            Key(EKeys::SpaceBar, Now - BestAt > 2 && Now - BestAt < 2.2);
            if (Now - BestAt > 7) { ++Stuck; City->PlaceOnFoot(Me(), Ahead(6), PC->GetControlRotation().Yaw); BestAt = Now + 1; }
            Busy(Now);
            return false;
        }});
    }
    /** По дороге: выстрел, перезарядка, смена оружия, сумка, карта. */
    void Busy(double Now)
    {
        if (bHeld) { Key(EKeys::LeftMouseButton, false); bHeld = false; }
        if (Now < NextAct) return;
        UObolonArsenal* A = Me()->Arsenal;
        NextAct = Now + 2.5;
        switch (Act++ % 12)
        {
        case 0: Key(EKeys::One, true); Key(EKeys::One, false); break;
        case 1: case 2: case 6: Key(EKeys::LeftMouseButton, true); bHeld = true; NextAct = Now + .6; break;
        case 3: Key(EKeys::R, true); Key(EKeys::R, false); NextAct = Now + 4; break;
        case 4: Player()->ToggleInventory(); NextAct = Now + 1.5; break;
        case 5: if (Player()->IsPanelOpen()) Player()->ClosePanel(); break;
        case 7: Key(EKeys::Two, true); Key(EKeys::Two, false); break;
        case 8: Key(EKeys::M, true); Key(EKeys::M, false); NextAct = Now + 1.5; break;
        case 9: Key(EKeys::M, true); Key(EKeys::M, false); break;
        case 10: A->Stow(TEXT("Route"), false); break;
        default: NextAct = Now + 12;
        }
    }
    void Stand(const TCHAR* Name, float Time, TFunction<void()> Begin, TFunction<void(float)> Every = [](float) {}) { Plan.Add({FString(Name), MoveTemp(Begin), [Time, Every](float T) { Every(T); return T > Time; }}); }
    /** Перенос: загрузка места — не рывок. */
    void Jump(const TCHAR* Name, TFunction<void()> Begin) { Plan.Add({FString(Name), MoveTemp(Begin), [this](float T) { return T > 60 || (T > 4 && !City->IsHolding() && City->IsEnvironmentReady()); }, false}); }

    void Lay()
    {
        FString Only;
        FParse::Value(FCommandLine::Get(), TEXT("RouteLegs="), Only, false);
        auto Has = [&Only](const TCHAR* Leg) { return Only.IsEmpty() || (TEXT(",") + Only + TEXT(",")).Contains(FString(TEXT(",")) + Leg + TEXT(",")); };
        auto From = [this](FName Id) { return [this, Id] { if (const FObolonPlace* P = Guide()->FindPlace(Id)) City->PlaceOnFoot(Me(), Guide()->GetWays() && Guide()->GetWays()->IsFree(P->At) ? P->At : P->At + FVector2D(6, 0), 0); }; };
        auto Look = [this](float T) { PC->SetControlRotation(FRotator(-5, T * 60, 0)); };
        const FVector2D River(521, 150);
        if (Has(TEXT("Home")))
        {
            Jump(TEXT("to_home"), [this] { const auto& H = UObolonHomeSettings::Get(); City->PlaceAt(Me(), H.Feet, FRotator(-4, H.Yaw, 0)); });
            Stand(TEXT("home"), 7, [] {}, Look);
        }
        if (Has(TEXT("Yard")) || Has(TEXT("Home")))
        {
            Jump(TEXT("to_yard"), From(TEXT("Home")));
            Stand(TEXT("yard"), 6, [] {}, Look);
        }
        if (Has(TEXT("Market")))
        {
            if (!Has(TEXT("Yard"))) Jump(TEXT("to_yard"), From(TEXT("Home")));
            Walk(TEXT("walk_market"), TEXT("Market"));
            auto Seller = [this]() -> AObolonVendor* { for (TActorIterator<AObolonVendor> It(GetTickableGameObjectWorld()); It; ++It) if (It->Profile && It->Profile->Power.IsNone()) return *It; return nullptr; }; // прилавок на рынке, а не ларёк
            Jump(TEXT("to_counter"), [this, Seller] { if (AObolonVendor* V = Seller()) City->PlaceAt(Me(), V->GetActorTransform().TransformPosition(FVector(700, 0, 0)), FRotator(0, V->GetActorRotation().Yaw + 180, 0)); });
            Stand(TEXT("counter_walk"), 1.6f, [this] { Release(); Key(EKeys::W, true); });
            Stand(TEXT("vendor_open"), 3, [this, Seller] { Release(); if (AObolonVendor* V = Seller()) IObolonUsable::Execute_OnUsed(V, Me()); });
            Stand(TEXT("vendor_tabs"), 4, [this] { Fired = 0; }, [this, Seller](float T) { if (T > .4f * (Fired + 1)) { ++Fired; if (AObolonVendor* V = Seller()) V->Shift(0, NAME_None, Me()); } });
            Stand(TEXT("vendor_close"), 1, [this] { Player()->ClosePanel(); });
            // Ларёк тем же порядком, что прилавок: кадр у него не должен быть дольше.
            auto Kiosk = [this]() -> AObolonVendor* { for (TActorIterator<AObolonVendor> It(GetTickableGameObjectWorld()); It; ++It) if (It->Profile && !It->Profile->Power.IsNone()) return *It; return nullptr; };
            Stand(TEXT("counter_look"), 6, [] {}, Look);
            Jump(TEXT("to_kiosk"), [this, Kiosk] { const FObolonCellObject* O = UObolonWorldRegistrySubsystem::Get(City.Get())->FindObject(TEXT("KSK.Vendor")); if (O) City->PlaceAt(Me(), O->Transform.TransformPosition(FVector(700, 0, 0)), FRotator(0, O->Transform.Rotator().Yaw + 180, 0)); });
            Stand(TEXT("kiosk_walk"), 1.6f, [this] { Release(); Key(EKeys::W, true); });
            Stand(TEXT("kiosk_open"), 3, [this, Kiosk] { Release(); if (AObolonVendor* V = Kiosk()) IObolonUsable::Execute_OnUsed(V, Me()); });
            Stand(TEXT("kiosk_close"), 1, [this] { Player()->ClosePanel(); });
            Stand(TEXT("kiosk_look"), 6, [] {}, Look);
            Jump(TEXT("to_street"), From(TEXT("Metro.n10726000863")));
        }
        if (Has(TEXT("OP1")))
        {
            if (!Has(TEXT("Market"))) Jump(TEXT("to_street"), From(TEXT("Metro.n10726000863")));
            Walk(TEXT("walk_outpost"), TEXT("OP1"));
            Stand(TEXT("outpost_fight"), 25, [this] { Key(EKeys::One, true); Key(EKeys::One, false); }, [this](float T)
            {
                Me()->Stats->Refill();
                PC->SetControlRotation(FRotator(0, PC->GetControlRotation().Yaw + 40 * FApp::GetDeltaTime(), 0));
                const bool bWant = FMath::Fmod(T, .5f) < .25f;
                if (bWant != bHeld) { Key(EKeys::LeftMouseButton, bWant); bHeld = bWant; }
                if (Me()->Arsenal->GetAmmo() <= 0 && !Me()->Arsenal->IsReloading()) { Key(EKeys::R, true); Key(EKeys::R, false); }
            });
        }
        if (Has(TEXT("River")))
        {
            Jump(TEXT("to_sobor"), From(TEXT("Sobor")));
            Walk(TEXT("walk_river"), NAME_None, River);
            Stand(TEXT("river"), 6, [this] { Release(); }, Look);
        }
    }

    void Cut()
    {
        FString What;
        if (!FParse::Value(FCommandLine::Get(), TEXT("RouteCut="), What)) return;
        City->Cut(What);
        Out.Add(TEXT("# cut: ") + What);
    }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        if (!bHooked) Hook();
        if (!PC.IsValid()) PC = W->GetFirstPlayerController();
        if (!City.IsValid()) City = AObolonCity::Get(W);
        if (!bRoute)
        {
            if (!Me() || !City.IsValid() || City->IsHolding()) { Skip(); return; }
            Write(TEXT("play"));
            return;
        }
        if (At < 0)
        {
            Skip();
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || !City->IsEnvironmentReady() || W->GetTimeSeconds() < 5 || !Guide() || !Guide()->GetWays() || (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())) return;
            float Hour = 12;
            FParse::Value(FCommandLine::Get(), TEXT("ObolonHour="), Hour);
            City->SetHours(Hour);
            Player()->Inventory->bUnlimited = true; // меряется скорость, а не вместимость
            for (const TCHAR* Id : {TEXT("AK47"), TEXT("Makarov")})
                if (UObolonWeapon* Gun = UObolonGearLibrary::Get()->FindWeapon(FName(Id)))
                {
                    Me()->Arsenal->AddInstance(FObolonWeaponInstance::Make(Gun, 100), false);
                    Player()->Inventory->AddRounds(Gun->AmmoType, 300, 300);
                }
            Cut();
            // Без этой строки два замера не сравнить: у окна без фокуса и у окна другого размера кадр другой.
            const FIntPoint Size = GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
            static const auto Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
            Out.Add(FString::Printf(TEXT("# window %dx%d, scale %.0f %%, focus %s"), Size.X, Size.Y, Scale ? Scale->GetFloat() : 0.f, FApp::HasFocus() ? TEXT("yes") : TEXT("no")));
            Lay();
            Next();
            return;
        }
        if (FAudioDevice* D = W->GetAudioDeviceRaw()) D->SetTransientPrimaryVolume(.001f); // звуки играют и стоят своего, но колонки молчат
        FStep& S = Plan[At];
        if (!Me()) { End(); return; }
        if (S.bCount) Write(S.Name); else Skip();
        if (S.Until(float(FPlatformTime::Seconds() - Since))) Next();
    }
    void Skip() { Last = FPlatformTime::Seconds(); FScopeLock L(&Lock); Loads.Reset(); GcMs = 0; Waits = 0; }
    void Next()
    {
        Release();
        if (Plan.IsValidIndex(At) && Plan[At].bCount && Frames.Num() > StepFrom)
        {
            const TArray<float> Own(Frames.GetData() + StepFrom, Frames.Num() - StepFrom);
            if (Times.Num()) Flush(Times.Last());
            float Mid[4];
            for (int32 I = 0; I < 4; ++I)
            {
                TArray<float> Part;
                for (int32 F = StepFrom; F < Times.Num(); ++F) Part.Add(Times[F].T[I]);
                Mid[I] = Of(MoveTemp(Part), .5);
            }
            Out.Add(FString::Printf(TEXT("# step %s: frames %d, median %.2f ms, 95%% %.2f, longest %.1f; game %.1f, render %.1f, rhi %.1f, gpu %.1f"), *Plan[At].Name, Own.Num(), Of(Own, .5), Of(Own, .95), Of(Own, 1), Mid[0], Mid[1], Mid[2], Mid[3]));
        }
        StepFrom = Frames.Num();
        if (!Plan.IsValidIndex(++At)) { End(); return; }
        Since = FPlatformTime::Seconds();
        Out.Add(FString::Printf(TEXT("# %.1f s: %s"), Since - Started, *Plan[At].Name));
        Plan[At].Begin();
    }
    void End()
    {
        Save(true);
        bDone = true;
        FPlatformMisc::RequestExit(false);
    }
};
FObolonHitch GObolonHitch;
}
