// Снимки города по списку видов и замер времени кадра. Работает только с ключом -ObolonShots (Tools\Shots.ps1).
// Виды: -Views=<файл> (по умолчанию Saved/Stage1Views.txt), строка «имя x_м y_м высота_м yaw pitch fov».
// Восьмое слово in: высота над уровнем моря, персонаж переносится к камере — помещение загружается, как при игроке внутри.
// Результат: -ShotDir=<папка>: <имя>.png и perf.csv (кадр, GPU, ячеек и треугольников в загруженных ячейках).
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "HAL/PlatformMisc.h"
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
    struct FView { FString Name; double X = 0, Y = 0, H = 0; float Yaw = 0, Pitch = 0, Fov = 70; bool bInside = false; };
    enum class EStep { Start, Route, Place, Settle, Measure, Shot, Done };
    TArray<FView> Views;
    TArray<FString> Perf;
    FString Dir;
    EStep Step = EStep::Start;
    int32 At = 0, Frames = 0;
    // -ShotFast: только картинки, без замера времени кадра и с короткой выдержкой.
    bool bFast = false;
    float Clock = 0, Waited = 0;
    double FrameMs = 0, GpuMs = 0, GameMs = 0, DrawMs = 0;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<ACameraActor> Cam;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonShots, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { return Step != EStep::Done && FParse::Param(FCommandLine::Get(), TEXT("ObolonShots")); }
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
            V.bInside = P.Num() > 7 && P[7] == TEXT("in");
            Views.Add(V);
        }
        Perf.Add(TEXT("view,frame_ms,gpu_ms,game_ms,render_ms,cells,triangles"));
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

    void Finish()
    {
        FFileHelper::SaveStringArrayToFile(Perf, *(Dir / TEXT("perf.csv")));
        Step = EStep::Done;
        FPlatformMisc::RequestExit(false);
    }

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
                Perf.Add(FString::Printf(TEXT("%s,%.2f,%.2f,%.2f,%.2f,%d,%lld"), *Views[At].Name, FrameMs / Frames, GpuMs / Frames, GameMs / Frames, DrawMs / Frames, Cells, Tris));
            }
            FScreenshotRequest::RequestScreenshot(Dir / Views[At].Name + TEXT(".png"), false, false);
            Step = EStep::Shot; Clock = 0;
            return;
        case EStep::Shot:
            if (Clock < (bFast ? .15f : .4f)) return;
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
