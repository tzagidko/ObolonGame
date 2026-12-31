// Замер на одинаковом маршруте: один прогревочный проход и три измеренных. Работает только с ключом -ObolonPerf (Tools\Env\Perf.ps1).
//   -PerfRoutes=<файл>  маршруты с именем на drive идут со скоростью машины, на tour — с предельной (104 км/ч), прогрев и один проход; строка «имя x_м y_м z_м  x y z ...», z — высота пола; камера идёт на 1,6 м выше со скоростью бега
//   -PerfOut=<файл>     csv: маршрут, проход, кадров, медиана и 95-й процентиль кадра, GPU, игрового и рендер-потока, вызовы отрисовки, треугольники, рывки
//   -PerfFps=30         предел частоты кадров: успевает ли город строиться на медленном компьютере
//   -PerfLayers         вместо трёх проходов: поиск причины. На восьми точках маршрута камера стоит, группа слоя скрывается (no_) или теряет тени (shadow_)
//                       и возвращается обратно; в отчёте разница с соседними кадрами полного слоя, поэтому дрейф частот процессора и видеокарты не мешает
// Ключ -ObolonNoEnv даёт замер «до»: тот же город, то же место, тот же маршрут без слоя окружения.
#include "CoreMinimal.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMemory.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "Tickable.h"

namespace
{
struct FObolonPerf : public FTickableGameObject
{
    struct FWay { FString Name; TArray<FVector> P; TArray<double> S; };
    enum class EStep { Start, Arrive, Run, Stay, Done };
    TArray<FWay> Ways;
    TArray<FString> Out;
    FString File;
    EStep Step = EStep::Start;
    int32 At = 0, Pass = 0;
    double Along = 0, ArriveAt = 0, ReadyAt = 0, FirstReady = 0, Speed = 700;
    double Hole = 9999, Plain = 9999; // метры до ближайшей недостроенной ячейки за проход
    float Longest = 0; // самый долгий кадр после переноса в начало маршрута
    TArray<FString> Cuts;
    static constexpr int32 Spots = 8, Settle = 30, Take = 40;
    int32 Spot = 0, Slot = 0, Tick0 = 0;
    TArray<TArray<FVector2f>> Seen; // по точкам: полный слой, вырез, полный слой, вырез, ... — кадр и GPU
    TArray<float> Frame, Gpu, Game, Draw, Calls, Tris;
    TArray<FVector2f> Hitches; // кадры дольше 16,7 мс: место на маршруте, мс
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<APlayerController> PC;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonPerf, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonPerf")); return bOn && Step != EStep::Done; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    ACharacter* Me() const { return PC.IsValid() ? Cast<ACharacter>(PC->GetPawn()) : nullptr; }

    bool Load()
    {
        FString From;
        TArray<FString> Rows;
        if (!FParse::Value(FCommandLine::Get(), TEXT("PerfOut="), File) || !FParse::Value(FCommandLine::Get(), TEXT("PerfRoutes="), From)) return false;
        FFileHelper::LoadFileToStringArray(Rows, *From);
        for (const FString& Row : Rows)
        {
            TArray<FString> W;
            Row.ParseIntoArrayWS(W);
            if (W.Num() < 7) continue;
            FWay& Q = Ways.Emplace_GetRef();
            Q.Name = W[0];
            for (int32 J = 1; J + 2 < W.Num(); J += 3)
            {
                Q.P.Emplace(FCString::Atod(*W[J]) * 100, FCString::Atod(*W[J + 1]) * 100, FCString::Atod(*W[J + 2]) * 100);
                Q.S.Add(Q.P.Num() < 2 ? 0 : Q.S.Last() + FVector::Dist(Q.P.Last(), Q.P.Last(1)));
            }
        }
        Out.Add(TEXT("route,pass,frames,frame_median_ms,frame_p95_ms,frame_max_ms,gpu_median_ms,gpu_p95_ms,game_median_ms,game_p95_ms,render_median_ms,draw_calls_median,triangles_median,frames_over_33ms,used_mb"));
        if (FParse::Param(FCommandLine::Get(), TEXT("PerfLayers")))
        {
            Cuts = {TEXT("no_trees"), TEXT("no_plants"), TEXT("no_litter"), TEXT("no_props"), TEXT("no_lights"), TEXT("no_decals"), TEXT("shadow_trees"), TEXT("shadow_plants"), TEXT("shadow_props"), TEXT("no_all")};
            Seen.SetNum(Spots);
        }
        return Ways.Num() > 0;
    }

    /** Группа сетки слоя окружения по папке ассета; пусто — сетка исходного города. */
    static FString Group(const UInstancedStaticMeshComponent* C)
    {
        const FString P = C->GetStaticMesh() ? C->GetStaticMesh()->GetPathName() : FString();
        if (!P.StartsWith(TEXT("/Game/Obolon/"))) return FString();
        if (P.Contains(TEXT("/Trees/")) || P.Contains(TEXT("SM_Dead_Tree"))) return TEXT("trees");
        if (P.Contains(TEXT("/Vegetation/"))) return TEXT("plants");
        if (P.Contains(TEXT("/Garbage/")) || P.Contains(TEXT("/Debris/"))) return TEXT("litter");
        return TEXT("props");
    }
    /** «no_x» скрывает группу x, «shadow_x» выключает её тени; остальное возвращается как было. */
    void Cut(UWorld* W, const FString& What)
    {
        static TSet<TWeakObjectPtr<UPrimitiveComponent>> Muted;
        for (const auto& C : Muted) if (C.IsValid()) C->SetCastShadow(true);
        Muted.Reset();
        for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
        {
            if (It->GetWorld() != W) continue;
            const FString G = Group(*It);
            if (G.IsEmpty()) continue;
            It->SetVisibility(What != TEXT("no_all") && What != TEXT("no_") + G);
            if (What == TEXT("shadow_") + G && It->CastShadow) { It->SetCastShadow(false); Muted.Add(*It); }
        }
        for (TObjectIterator<ULocalLightComponent> It; It; ++It) if (It->GetWorld() == W) It->SetVisibility(What != TEXT("no_all") && What != TEXT("no_lights"));
        for (TObjectIterator<UDecalComponent> It; It; ++It) if (It->GetWorld() == W) It->SetVisibility(What != TEXT("no_all") && What != TEXT("no_decals"));
    }

    static FVector Point(const FWay& W, double D)
    {
        int32 K = 1;
        while (K < W.P.Num() - 1 && W.S[K] < D) ++K;
        const double L = W.S[K] - W.S[K - 1];
        return FMath::Lerp(W.P[K - 1], W.P[K], L > 0 ? FMath::Clamp((D - W.S[K - 1]) / L, 0., 1.) : 1.);
    }
    void Stand(const FWay& W, double D)
    {
        const FVector P = Point(W, D), A = Point(W, D + 350);
        ACharacter* C = Me();
        C->SetActorLocation(P + FVector(0, 0, 92), false, nullptr, ETeleportType::TeleportPhysics);
        FRotator R = (A - P).Rotation();
        if ((A - P).Size() < 10) R = PC->GetControlRotation();
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), FRotator(FMath::Clamp(R.Pitch * .5, -20., 20.), R.Yaw, 0), FApp::GetDeltaTime(), 4.f));
    }
    void Jump(double Now)
    {
        City->PlaceOnFoot(Cast<AObolonCharacter>(Me()), FVector2D(Ways[At].P[0]) / 100, 0);
        ArriveAt = Now;
        ReadyAt = 0;
        Longest = 0;
        Hole = Plain = 9999;
        Step = EStep::Arrive;
    }
    static float Of(TArray<float>& A, double Q) { if (A.IsEmpty()) return 0; A.Sort(); return A[FMath::Clamp(FMath::CeilToInt32(Q * A.Num()) - 1, 0, A.Num() - 1)]; }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        const double Now = FPlatformTime::Seconds();
        const bool bShaders = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
        switch (Step)
        {
        case EStep::Start:
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || bShaders) return;
            if (!FirstReady) { if (!City->IsEnvironmentReady()) return; FirstReady = Now - GStartTime; }
            if (!Load()) { Step = EStep::Done; FPlatformMisc::RequestExit(false); return; }
            if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
            if (float Fps = 0; FParse::Value(FCommandLine::Get(), TEXT("PerfFps="), Fps)) GEngine->SetMaxFPS(Fps); // медленный компьютер: успевает ли город строиться
            Me()->SetActorEnableCollision(false);
            Me()->GetCharacterMovement()->DisableMovement();
            Jump(Now);
            return;
        case EStep::Arrive:
            // Перенос и поездка считаются отдельно: проход начинается, когда всё вокруг загружено.
            if (Now - ArriveAt > .001) Longest = FMath::Max(Longest, float(FApp::GetDeltaTime() * 1000));
            if (City->IsHolding() || !City->IsEnvironmentReady() || bShaders) { ReadyAt = 0; return; }
            if (!ReadyAt) ReadyAt = Now;
            if (Now - ArriveAt < 4) return;
            Me()->SetActorEnableCollision(false);
            Me()->GetCharacterMovement()->DisableMovement();
            if (Out.Num() == 1) Out.Add(FString::Printf(TEXT("# first place ready %.1f s after start"), FirstReady));
            Out.Add(FString::Printf(TEXT("# %s,%s: jump to the start, ready in %.2f s, longest frame %.0f ms"), *Ways[At].Name, Pass ? *FString::FromInt(Pass) : TEXT("warm"), ReadyAt - ArriveAt, Longest));
            Step = Cuts.Num() ? EStep::Stay : EStep::Run;
            Slot = Tick0 = 0;
            Along = 0;
            Stand(Ways[At], 0);
            Frame.Reset(); Gpu.Reset(); Game.Reset(); Draw.Reset(); Calls.Reset(); Tris.Reset(); Hitches.Reset();
            return;
        case EStep::Stay:
        {
            FWay& Q = Ways[At];
            Stand(Q, Q.S.Last() * (Spot + .5) / Spots);
            if (!Tick0++) Cut(W, Slot % 2 ? Cuts[Slot / 2] : FString());
            if (Tick0 > Settle + (Slot ? 0 : 60)) { Frame.Add(FApp::GetDeltaTime() * 1000); Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))); }
            if (Frame.Num() < Take) return;
            Seen[Spot].Emplace(Of(Frame, .5), Of(Gpu, .5));
            Frame.Reset(); Gpu.Reset(); Tick0 = 0;
            if (++Slot <= Cuts.Num() * 2) return;
            Slot = 0;
            if (++Spot < Spots) return;
            Out.Add(TEXT("cut,frame_saved_median_ms,frame_saved_max_ms,gpu_saved_median_ms,gpu_saved_max_ms"));
            for (int32 K = 0; K < Cuts.Num(); ++K)
            {
                TArray<float> F, G;
                for (const auto& V : Seen) { const FVector2f D = (V[K * 2] + V[K * 2 + 2]) * .5f - V[K * 2 + 1]; F.Add(D.X); G.Add(D.Y); }
                Out.Add(FString::Printf(TEXT("%s,%.2f,%.2f,%.2f,%.2f"), *Cuts[K], Of(F, .5), Of(F, 1), Of(G, .5), Of(G, 1)));
            }
            TArray<float> Drift;
            for (const auto& V : Seen) for (int32 K = 0; K < Cuts.Num(); ++K) Drift.Add(FMath::Abs(V[K * 2 + 2].X - V[K * 2].X));
            Out.Add(FString::Printf(TEXT("# noise between two neighbouring full measurements: median %.2f ms, 95 %% %.2f ms"), Of(Drift, .5), Of(Drift, .95)));
            FFileHelper::SaveStringArrayToFile(Out, *File);
            Step = EStep::Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        case EStep::Run:
        {
            FWay& Q = Ways[At];
            const bool bTour = Q.Name.StartsWith(TEXT("tour"));
            const double V = bTour ? 2900 : Q.Name.StartsWith(TEXT("drive")) ? 2000 : Speed; // drive — 72 км/ч, tour — предел машины на дороге
            Along += FMath::Min(Dt, .1f) * (Pass ? V : V * 2); // прогрев быстрее, он не измеряется
            Stand(Q, Along);
            const FVector2D Here = FVector2D(Me()->GetActorLocation()) / 100;
            Hole = FMath::Min(Hole, City->NearestUnbuilt(Here));
            Plain = FMath::Min(Plain, City->NearestPlain(Here));
            if (Along > Speed * .3) // первые кадры после разворота в начало не считаются
            {
                Frame.Add(FApp::GetDeltaTime() * 1000);
                if (Frame.Last() > 16.7f) Hitches.Emplace(Along / 100, Frame.Last());
                Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
                Game.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
                Draw.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
                Calls.Add(GNumDrawCallsRHI[0]);
                Tris.Add(GNumPrimitivesDrawnRHI[0]);
            }
            if (Along < Q.S.Last()) return;
            int32 Slow = 0;
            for (float F : Frame) Slow += F > 33.3f;
            const int32 N = Frame.Num();
            Out.Add(FString::Printf(TEXT("%s,%s,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.0f,%.0f,%d,%.0f"), *Q.Name, Pass ? *FString::FromInt(Pass) : TEXT("warm"), N, Of(Frame, .5), Of(Frame, .95), Of(Frame, 1), Of(Gpu, .5), Of(Gpu, .95), Of(Game, .5), Of(Game, .95), Of(Draw, .5), Of(Calls, .5), Of(Tris, .5), Slow, FPlatformMemory::GetStats().UsedPhysical / 1048576.));
            {
                FString Row = FString::Printf(TEXT("# %s,%s: 99 %% of frames under %.2f ms, over 16.7 ms %d:"), *Q.Name, Pass ? *FString::FromInt(Pass) : TEXT("warm"), Of(Frame, .99), Hitches.Num());
                for (const FVector2f& H : Hitches) Row += FString::Printf(TEXT(" %.0f@%.0fm"), H.Y, H.X);
                Out.Add(Row);
                // Плавность не должна достаться ценой дыр: насколько близко игрок подъезжал к тому, что ещё не построено.
                auto Near = [](double D) { return D < 9999 ? FString::Printf(TEXT("%.0f m"), D) : FString(TEXT("none")); };
                Out.Add(FString::Printf(TEXT("# %s,%s: nearest cell not built yet %s, nearest cell without its small things %s"), *Q.Name, Pass ? *FString::FromInt(Pass) : TEXT("warm"), *Near(Hole), *Near(Plain)));
            }
            if (++Pass > (bTour ? 1 : 3)) { Pass = 0; ++At; }
            if (Ways.IsValidIndex(At)) { Jump(Now); return; }
            int32 Meshes = 0, Drawn = 0;
            int64 Instances = 0;
            for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It) if (It->GetWorld() == W) { ++Meshes; Instances += It->GetInstanceCount(); }
            for (TObjectIterator<UPrimitiveComponent> It; It; ++It) if (It->GetWorld() == W && It->IsRegistered()) ++Drawn;
            const FPlatformMemoryStats M = FPlatformMemory::GetStats();
            Out.Add(FString::Printf(TEXT("# instanced components %d, instances %lld, primitive components %d, peak memory %.0f MB, used %.0f MB"), Meshes, Instances, Drawn, M.PeakUsedPhysical / 1048576., M.UsedPhysical / 1048576.));
            FFileHelper::SaveStringArrayToFile(Out, *File);
            Step = EStep::Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        default: return;
        }
    }
};
FObolonPerf ObolonPerf;
}
