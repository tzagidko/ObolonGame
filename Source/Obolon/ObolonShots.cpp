// Снимки города по списку видов и замер времени кадра. Работает только с ключом -ObolonShots (Tools\Shots.ps1).
// Виды: -Views=<файл> (по умолчанию Saved/Stage1Views.txt), строка «имя x_м y_м высота_м yaw pitch fov».
// Восьмое слово in: высота над уровнем моря, персонаж переносится к камере — помещение загружается, как при игроке внутри.
// Ещё слова в любом порядке: h=23 — час суток этого вида (без него — час прошлого вида), torch — героя с включённым фонариком ставят
// под камеру, man=15 — охранник в стольких метрах перед камерой, стоит и не действует.
// -ShotTurn: камера на месте обходит круг за 24 поворота; exposure.csv — на сколько ступеней при этом гуляет экспозиция.
// Результат: -ShotDir=<папка>: <имя>.png и perf.csv (кадр, GPU, ячеек и треугольников в загруженных ячейках).
// -ShotFlicker: ещё и рябь (Tools\Flicker.ps1). Камера стоит, потом медленно едет и поворачивается; flicker.csv — доля пикселей, которые за два кадра
// подряд резко сменили яркость туда и обратно (в движении это рябь, а не смена картинки), <имя>_flicker.png — где именно. -NoInk: без туши.
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ObolonExposure.h"
#include "ObolonSky.h"
#include "ObolonGuard.h"
#include "ObolonMotion.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Obolon.h"
#include "ObolonInterior.h"
#include "ObolonCharacter.h"
#include "ProceduralMeshComponent.h"
#include "RenderTimer.h"
#include "ShaderCompiler.h"
#include "RHI.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonShots : public FTickableGameObject
{
    struct FView { FString Name; double X = 0, Y = 0, H = 0; float Yaw = 0, Pitch = 0, Fov = 70; bool bInside = false, bTorch = false; float Hour = -1, Man = 0; FName Sky; };
    enum class EStep { Start, Route, Place, Settle, Measure, Shot, Turn, Still, Ride, Done };
    TArray<FView> Views;
    TArray<FString> Perf, Ripple, Stops;
    FString Dir;
    EStep Step = EStep::Start;
    int32 At = 0, Frames = 0;
    // -ShotFast: только картинки, без замера времени кадра и с короткой выдержкой.
    bool bFast = false, bFlicker = false, bTurn = false;
    // Поворот на месте: экспозиция каждого направления в ступенях.
    static constexpr int32 Sides = 24, Hold = 30;
    TArray<float> Ev;
    TWeakObjectPtr<AObolonGuard> Man;
    // Рябь: яркость двух прошлых кадров, счётчик скачков по пикселям и итог неподвижной части.
    static constexpr int32 Warm = 40, Watch = 60, Jump = 20;
    TArray<uint8> Luma[3];
    TArray<uint16> Hits;
    FIntPoint Size = FIntPoint::ZeroValue;
    int64 Jumps = 0, Turns = 0, Pixels = 0;
    int32 Taken = 0;
    FDelegateHandle Catch;
    FString Still;
    float Clock = 0, Waited = 0;
    double FrameMs = 0, GpuMs = 0, GameMs = 0, DrawMs = 0;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<ACameraActor> Cam;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonShots, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonShots")); return bOn && Step != EStep::Done; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }

    bool Load()
    {
        FString File = FPaths::ProjectSavedDir() / TEXT("Stage1Views.txt");
        FParse::Value(FCommandLine::Get(), TEXT("Views="), File);
        FParse::Value(FCommandLine::Get(), TEXT("ShotDir="), Dir);
        TArray<FString> Rows;
        if (Dir.IsEmpty() || !FFileHelper::LoadFileToStringArray(Rows, *File)) return false;
        for (const FString& Row : Rows)
        {
            TArray<FString> P;
            Row.ParseIntoArrayWS(P);
            if (P.Num() < 7) continue;
            FView V;
            V.Name = P[0]; V.X = FCString::Atod(*P[1]); V.Y = FCString::Atod(*P[2]); V.H = FCString::Atod(*P[3]);
            V.Yaw = FCString::Atof(*P[4]); V.Pitch = FCString::Atof(*P[5]); V.Fov = FCString::Atof(*P[6]);
            for (int32 I = 7; I < P.Num(); ++I)
            {
                if (P[I] == TEXT("in")) V.bInside = true;
                else if (P[I] == TEXT("torch")) V.bTorch = true;
                else if (P[I].StartsWith(TEXT("h="))) V.Hour = FCString::Atof(*P[I].Mid(2));
                else if (P[I].StartsWith(TEXT("sky="))) V.Sky = FName(*P[I].Mid(4));
                else if (P[I].StartsWith(TEXT("man="))) V.Man = FCString::Atof(*P[I].Mid(4));
            }
            Views.Add(V);
        }
        Perf.Add(TEXT("view,frame_ms,gpu_ms,game_ms,render_ms,cells,triangles,people"));
        return Views.Num() > 0;
    }

    /** Ближайшая к точке клетка, где можно стоять. */
    FVector2D Stand(FVector2D P) const
    {
        for (int32 R = 0; R < 60; R += 2)
            for (int32 A = 0; A < 16; ++A)
            {
                const FVector2D Q = P + FVector2D(FMath::Cos(A * PI / 8), FMath::Sin(A * PI / 8)) * R;
                if (City->Allows(Q)) return Q;
            }
        return City->GetPlaces()[0];
    }

    /** Человек для вида: стоит на земле лицом к камере, ничего не видит и не делает. */
    AObolonGuard* StandMan(UWorld* W, FVector2D P, float Yaw) const
    {
        FObolonCellObject O;
        O.ObjectId = TEXT("Shots.Man");
        O.Params = {{TEXT("Npc"), TEXT("Sentry")}, {TEXT("Look"), TEXT("0 0")}};
        O.Transform = FTransform(FRotator(0, Yaw, 0), FVector(P.X * 100, P.Y * 100, City->GroundZ(P) + 88));
        AObolonGuard* G = W->SpawnActorDeferred<AObolonGuard>(AObolonGuard::StaticClass(), O.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        G->AutoPossessAI = EAutoPossessAI::Disabled;
        G->Setup(O);
        G->FinishSpawning(O.Transform);
        G->Appear(true); // без зоны охранник спит и не виден
        G->SetActorLocationAndRotation(O.Transform.GetLocation(), O.Transform.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
        G->Motion->Load();
        return G;
    }

    void Finish()
    {
        FFileHelper::SaveStringArrayToFile(Perf, *(Dir / TEXT("perf.csv")));
        if (bTurn) FFileHelper::SaveStringArrayToFile(Stops, *(Dir / TEXT("exposure.csv")));
        if (bFlicker) FFileHelper::SaveStringArrayToFile(Ripple, *(Dir / TEXT("flicker.csv")));
        Step = EStep::Done;
        FPlatformMisc::RequestExit(false);
    }

    void Restart()
    {
        Frames = Taken = 0;
        Jumps = Turns = Pixels = 0;
        for (TArray<uint8>& L : Luma) L.Reset();
    }

    /** Готовый кадр от движка: сравнивает его с двумя прошлыми. Вне отрисовки картинку окна прочитать нельзя, поэтому через снимок. */
    void Compare(int32 Wide, int32 High, const TArray<FColor>& Now)
    {
        if (Step != EStep::Still && Step != EStep::Ride) return;
        ++Taken;
        if (Size != FIntPoint(Wide, High) || Hits.Num() != Now.Num()) { Size = FIntPoint(Wide, High); Hits.Init(0, Now.Num()); for (TArray<uint8>& L : Luma) L.Reset(); }
        Luma[0] = MoveTemp(Luma[1]);
        Luma[1] = MoveTemp(Luma[2]);
        Luma[2].SetNumUninitialized(Now.Num());
        for (int32 I = 0; I < Now.Num(); ++I) Luma[2][I] = uint8((Now[I].R * 54 + Now[I].G * 183 + Now[I].B * 19) >> 8);
        if (Luma[0].Num() != Now.Num()) return;
        for (int32 I = 0; I < Now.Num(); ++I)
        {
            const int32 A = int32(Luma[1][I]) - Luma[0][I], B = int32(Luma[2][I]) - Luma[1][I];
            Jumps += FMath::Abs(B) > Jump;
            if (FMath::Abs(A) > Jump && FMath::Abs(B) > Jump && (A > 0) != (B > 0)) { ++Turns; ++Hits[I]; }
        }
        Pixels += Now.Num();
    }

    FString Share() const { return Pixels == 0 ? FString(TEXT("none,none")) : FString::Printf(TEXT("%.4f,%.4f"), 100. * Jumps / FMath::Max<int64>(1, Pixels), 100. * Turns / FMath::Max<int64>(1, Pixels)); }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        Clock += Dt;
        switch (Step)
        {
        case EStep::Start:
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 5) return;
            if (!Load()) { UE_LOG(LogTemp, Error, TEXT("ObolonShots: no views or no -ShotDir")); Finish(); return; }
            bFast = FParse::Param(FCommandLine::Get(), TEXT("ShotFast"));
            bFlicker = FParse::Param(FCommandLine::Get(), TEXT("ShotFlicker"));
            bTurn = FParse::Param(FCommandLine::Get(), TEXT("ShotTurn"));
            Stops.Add(TEXT("view,hour,middle_ev,range_ev"));
            FObolonExposure::Watch();
            Ripple.Add(TEXT("view,still_jump_pct,still_flicker_pct,ride_jump_pct,ride_flicker_pct"));
            if (FParse::Param(FCommandLine::Get(), TEXT("NoInk")))
                City->ForEachComponent<UPostProcessComponent>(false, [](UPostProcessComponent* C) { C->bEnabled = C->GetName() == TEXT("Eye"); });
            if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
            // -ShotRain: мокрые материалы (MPC_ObolonWorld.Wetness = 1), без смены света.
            if (FParse::Param(FCommandLine::Get(), TEXT("ShotRain")))
                if (UMaterialParameterCollection* Weather = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/CityMaterials/MPC_ObolonWorld.MPC_ObolonWorld"), nullptr, LOAD_NoWarn | LOAD_Quiet))
                    UKismetMaterialLibrary::SetScalarParameterValue(W, Weather, TEXT("Wetness"), 1.f);
            Me()->SetActorHiddenInGame(true);
            Cam = W->SpawnActor<ACameraActor>();
            Cam->GetCameraComponent()->bConstrainAspectRatio = false;
            Step = EStep::Route; Clock = 0;
            return;
        case EStep::Route:
            // Проходим маршрут, чтобы оранжевый столб следующей точки не попадал в кадр.
            if (City->IsHolding() || Clock < 0.2f) return;
            if (City->GetStops().IsValidIndex(City->GetNextStop())) { City->PlaceOnFoot(Me(), City->GetStops()[City->GetNextStop()], 0); Clock = 0; return; }
            Step = EStep::Place;
            return;
        case EStep::Place:
        {
            if (!Views.IsValidIndex(At)) { Finish(); return; }
            const FView& V = Views[At];
            if (!V.bInside) { Me()->SetActorEnableCollision(true); City->PlaceOnFoot(Me(), Stand(FVector2D(V.X, V.Y)), V.Yaw); }
            else
            {
                Me()->GetCharacterMovement()->DisableMovement();
                Me()->SetActorEnableCollision(false);
                Me()->SetActorLocation(FVector(V.X, V.Y, V.H) * 100, false, nullptr, ETeleportType::TeleportPhysics);
            }
            const double Z = V.bInside ? V.H * 100 : City->GroundZ(FVector2D(V.X, V.Y)) + V.H * 100;
            Cam->SetActorLocationAndRotation(FVector(V.X * 100, V.Y * 100, Z), FRotator(V.Pitch, V.Yaw, 0));
            Cam->GetCameraComponent()->SetFieldOfView(V.Fov);
            PC->SetViewTarget(Cam.Get());
            // Вид без своей погоды снимается в той, с которой запустили игру: дождь соседнего вида на него не переходит.
            static const FName First = City->GetSky() ? City->GetSky()->GetState().Now : NAME_None;
            const FName Sky = V.Sky.IsNone() ? First : V.Sky;
            if (City->GetSky() && City->GetSky()->GetState().Now != Sky) City->SetWeather(Sky);
            if (V.Hour >= 0) City->SetHours(V.Hour);
            Me()->SetTorch(V.bTorch);
            Me()->SetActorHiddenInGame(!V.bTorch);
            if (V.bTorch && !V.bInside)
            {
                // Герой прямо под камерой: фонарик на груди светит туда же, куда смотрит вид, а тела в кадре нет.
                Me()->SetActorLocation(FVector(V.X * 100, V.Y * 100, Me()->GetActorLocation().Z) - FRotator(0, V.Yaw, 0).Vector() * 35, false, nullptr, ETeleportType::TeleportPhysics);
                PC->SetControlRotation(FRotator(V.Pitch, V.Yaw, 0));
            }
            if (Man.IsValid()) Man->Destroy();
            if (V.Man > 0) Man = StandMan(W, FVector2D(V.X, V.Y) + FVector2D(FRotator(0, V.Yaw, 0).Vector()) * V.Man, V.Yaw + 180);
            Step = EStep::Settle; Clock = Waited = 0;
            return;
        }
        case EStep::Settle:
            // Дольше обычного: в журнале видно, чего ждёт камера.
            if ((Waited += Dt) > 20)
            {
                const auto* Inside = UObolonInteriorSubsystem::Get(W);
                Waited = 0;
                UE_LOG(LogTemp, Warning, TEXT("ObolonShots: %s waits: player held %d, surroundings ready %d, rooms quiet %d, shaders %d; %s"), *Views[At].Name, City->IsHolding(), City->IsEnvironmentReady(),
                    !Inside || Inside->IsQuiet(), GShaderCompilingManager && GShaderCompilingManager->IsCompiling(), *City->DescribeWork());
            }
            // Пока шейдеры компилируются, материалы показаны запасными: ждём.
            if (const auto* Rooms = UObolonInteriorSubsystem::Get(W); Rooms && !Rooms->IsQuiet()) { Clock = FMath::Min(Clock, bFast ? .2f : 2.f); return; }
            if (City->IsHolding() || Clock < (bFast ? 1.4f : 3.5f) || !City->IsEnvironmentReady() || (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())) return;
            PC->SetViewTarget(Cam.Get());
            Step = EStep::Measure; Frames = 0; FrameMs = GpuMs = GameMs = DrawMs = 0;
            return;
        case EStep::Measure:
            FrameMs += FApp::GetDeltaTime() * 1000;
            GpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
            GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
            DrawMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
            if (++Frames < (bFast ? 6 : 90)) return;
            {
                int32 Cells = 0;
                int64 Tris = 0;
                for (TActorIterator<AObolonCell> It(W); It; ++It)
                {
                    ++Cells;
                    It->ForEachComponent<UProceduralMeshComponent>(false, [&Tris](UProceduralMeshComponent* C) { for (int32 S = 0; S < C->GetNumSections(); ++S) Tris += C->GetProcMeshSection(S)->ProcIndexBuffer.Num() / 3; });
                }
                int32 People = 0; // проснувшиеся: для цены на одного
                for (TActorIterator<AObolonGuard> It(W); It; ++It) People += It->IsAwake();
                Perf.Add(FString::Printf(TEXT("%s,%.2f,%.2f,%.2f,%.2f,%d,%lld,%d"), *Views[At].Name, FrameMs / Frames, GpuMs / Frames, GameMs / Frames, DrawMs / Frames, Cells, Tris, People));
            }
            FScreenshotRequest::RequestScreenshot(Dir / Views[At].Name + TEXT(".png"), false, false);
            Step = EStep::Shot; Clock = 0;
            return;
        case EStep::Shot:
            if (Clock < (bFast ? .15f : .4f)) return;
            if (bFlicker)
            {
                Hits.Reset(); Restart(); Step = EStep::Still;
                Catch = UGameViewportClient::OnScreenshotCaptured().AddLambda([this](int32 Wide, int32 High, const TArray<FColor>& Now) { Compare(Wide, High, Now); });
                return;
            }
            if (bTurn) { Ev.Reset(); Frames = 0; Step = EStep::Turn; return; }
            ++At;
            Step = EStep::Place;
            return;
        case EStep::Turn:
        {
            // У каждой стороны глазу дают Hold кадров, потом записывают, к чему он пришёл.
            const FView& V = Views[At];
            Cam->SetActorRotation(FRotator(V.Pitch, V.Yaw + 360.f * Ev.Num() / Sides, 0));
            if (++Frames < Hold) return;
            Frames = 0;
            Ev.Add(FObolonExposure::Get());
            if (Ev.Num() < Sides) return;
            const float Low = FMath::Min(Ev), High = FMath::Max(Ev);
            Stops.Add(FString::Printf(TEXT("%s,%.2f,%.3f,%.3f"), *V.Name, City->GetHours(), (Low + High) / 2, High - Low));
            ++At;
            Step = EStep::Place;
            return;
        }
        case EStep::Still:
        case EStep::Ride:
            if (Step == EStep::Ride)
            {
                // Полтора метра и два градуса в секунду: шаг идущего человека.
                const FView& V = Views[At];
                const float T = Frames * Dt;
                const FVector From(V.X * 100, V.Y * 100, City->GroundZ(FVector2D(V.X, V.Y)) + V.H * 100);
                Cam->SetActorLocationAndRotation(From + FRotator(0, V.Yaw, 0).Vector() * 150 * T, FRotator(V.Pitch, V.Yaw + 2 * T, 0));
            }
            if (++Frames <= Warm) return;
            if (Taken < Watch && Frames < Warm + Watch * 3) { FScreenshotRequest::RequestScreenshot(false); return; }
            if (Step == EStep::Still) { Still = Share(); Restart(); Step = EStep::Ride; return; }
            Ripple.Add(Views[At].Name + TEXT(",") + Still + TEXT(",") + Share());
            UGameViewportClient::OnScreenshotCaptured().Remove(Catch);
            if (Luma[2].Num() == Hits.Num() && Hits.Num() > 0)
            {
                TArray<FColor> Map;
                Map.SetNumUninitialized(Hits.Num());
                for (int32 I = 0; I < Hits.Num(); ++I) { const uint8 K = uint8(FMath::Min(255, Hits[I] * 12)), L = Luma[2][I] / 4; Map[I] = FColor(FMath::Max(K, L), L, L); }
                TArray64<uint8> Png;
                FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Map, Png);
                FFileHelper::SaveArrayToFile(Png, *(Dir / Views[At].Name + TEXT("_flicker.png")));
            }
            ++At;
            Step = EStep::Place;
            return;
        default:
            return;
        }
    }
};
FObolonShots GObolonShots;
}
