// Записывает движения пешего героя и падения с лошади в окне игры. Работает только с ключом -ObolonWalkFilm (Tools\WalkFilm.bat).
// Результат: Saved/WalkFilm/<сцена>.mjpg — кадры JPEG подряд, 30 в секунду (открывается в VLC и ffmpeg).
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonHorse.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonStats.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonWalkFilm : public FTickableGameObject
{
    struct FPress { float At; FKey Key; bool bDown; };
    /** Eye — откуда смотрит камера от героя, в осях начала сцены, см; ноль — камера самой игры. */
    struct FScene { FString Name; float Seconds; FVector Eye; TArray<FPress> Keys; TFunction<void()> Begin; TFunction<void(float)> Tick; };
    TArray<FScene> Scenes;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<ACameraActor> Cam;
    TArray<TWeakObjectPtr<AActor>> Props;
    TUniquePtr<FArchive> File;
    TSharedPtr<IImageWrapper> Jpeg;
    int32 At = -1, Next = 0, Beat = 0;
    float Clock = 0;
    bool bReady = false, bRuns = false, bDone = false;
    static constexpr float Yaw = -89;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonWalkFilm, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { return !bDone && FParse::Param(FCommandLine::Get(), TEXT("ObolonWalkFilm")); }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    AActor* Horse() const { const auto* R = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld()); return R ? R->GetCellObjectActor(TEXT("Film.Horse")) : nullptr; }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }
    void Mouse(float X) const { PC->InputKey(FInputKeyParams(EKeys::MouseX, double(X), 1.f / 60, 1)); }

    void Box(const FVector& Local, const FVector& Size)
    {
        const FVector Feet(City->GetPlaces()[0] * 100, Me()->GetActorLocation().Z - 90);
        AStaticMeshActor* A = GetTickableGameObjectWorld()->SpawnActor<AStaticMeshActor>();
        A->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        A->SetActorScale3D(Size / 100);
        A->SetActorLocationAndRotation(Feet + FRotator(0, Yaw, 0).RotateVector(Local), FRotator(0, Yaw, 0));
        Props.Add(A);
    }

    void Plan()
    {
        const FKey W = EKeys::W, S = EKeys::S, A = EKeys::A, D = EKeys::D, Run = EKeys::LeftShift, Jump = EKeys::SpaceBar, Low = EKeys::C, Aim = EKeys::RightMouseButton;
        const FVector Side(0, 400, 40), Front(380, 170, 60), Back(-400, 60, 90), Game(0, 0, 0);
        auto Orbit = [this](float Until, float Speed) { return [this, Until, Speed](float T) { if (T < Until) Mouse(Speed); }; };
        const TArray<FPress> Paces = {{.8f, W, true}, {2.4f, Run, true}, {4.f, Jump, true}, {4.1f, Jump, false}, {5.4f, Run, false}, {6.3f, W, false}};
        const TArray<FPress> Crouch = {{.5f, W, true}, {1.4f, W, false}, {1.8f, Low, true}, {2.8f, W, true}, {4.6f, W, false}, {5.2f, Low, false}};
        const TArray<FPress> Around = {{.5f, A, true}, {1.7f, A, false}, {1.7f, D, true}, {3.3f, D, false}, {3.3f, S, true}, {4.6f, S, false}, {4.6f, W, true}, {4.6f, D, true}, {5.8f, D, false}, {5.8f, A, true}, {7.f, A, false}, {7.f, W, false}};
        Scenes.Add({TEXT("idle_front"), 5, Front, {}, nullptr, nullptr});
        Scenes.Add({TEXT("paces_side"), 7.4f, Side, Paces, nullptr, nullptr});
        Scenes.Add({TEXT("paces_front"), 7.4f, Front, Paces, nullptr, nullptr});
        Scenes.Add({TEXT("paces_game"), 7.4f, Game, Paces, nullptr, nullptr});
        Scenes.Add({TEXT("crouch_side"), 6.2f, Side, Crouch, nullptr, nullptr});
        Scenes.Add({TEXT("crouch_front"), 6.2f, Front, Crouch, nullptr, nullptr});
        Scenes.Add({TEXT("around_front"), 8, Front, Around, nullptr, nullptr});
        Scenes.Add({TEXT("around_back"), 8, Back, Around, nullptr, nullptr});
        Scenes.Add({TEXT("aim_side"), 5, Front, {{.4f, Aim, true}, {1.f, W, true}, {2.f, W, false}, {2.f, A, true}, {3.f, A, false}, {3.f, D, true}, {4.f, D, false}, {4.4f, Aim, false}}, nullptr, nullptr});
        TArray<FPress> Swap;
        for (int32 I = 0; I < 12; ++I) { Swap.Add({.5f + .3f * I, I % 2 ? D : A, true}); Swap.Add({.8f + .3f * I, I % 2 ? D : A, false}); }
        const TArray<FPress> LowAim = {{.4f, Low, true}, {1.f, Aim, true}, {2.f, W, true}, {3.f, W, false}, {3.f, A, true}, {4.f, A, false}, {4.f, D, true}, {5.f, D, false}, {5.6f, Aim, false}};
        Scenes.Add({TEXT("swap_back"), 5, Back, Swap, nullptr, nullptr});
        Scenes.Add({TEXT("swap_game"), 5, Game, Swap, nullptr, nullptr});
        Scenes.Add({TEXT("lowaim_side"), 6.2f, Side, LowAim, nullptr, nullptr});
        Scenes.Add({TEXT("lowaim_game"), 6.2f, Game, LowAim, nullptr, nullptr});
        // Камера обходит героя, потом W: он идёт туда, куда она смотрит.
        Scenes.Add({TEXT("camera_90"), 4, Game, {{1.4f, W, true}, {3.2f, W, false}}, nullptr, Orbit(.32f, 30)});
        Scenes.Add({TEXT("camera_180"), 4.4f, Game, {{1.6f, W, true}, {3.4f, W, false}}, nullptr, Orbit(.62f, 30)});
        Scenes.Add({TEXT("turn_180_side"), 4, Side, {{1.6f, W, true}, {3.f, W, false}}, nullptr, Orbit(.62f, 30)});
        Scenes.Add({TEXT("stairs_side"), 5.5f, Side, {{.5f, W, true}, {3.4f, W, false}}, [this] { for (int32 I = 0; I < 12; ++I) Box(FVector(420 + I * 32 + 500, 0, (I + 1) * 15 - 100), FVector(1000, 300, 200)); }, nullptr});
        // Падения глазами игрока: вперёд и назад, навстречу камере.
        for (const bool bBack : {false, true}) Scenes.Add({bBack ? TEXT("fall_back_game") : TEXT("fall_game"), 11.5f, Game,
            {{1.2f, W, true}, {1.6f, Run, true}, {1.8f, Run, false}, {2.f, Run, true}, {4.1f, Run, false}, {4.1f, W, false}, {9.4f, W, true}, {10.9f, W, false}},
            [this] { UObolonMountSubsystem::Get(GetTickableGameObjectWorld())->Put(TEXT("Film.Horse"), AObolonHorseCharacter::StaticClass(), City->GetPlaces()[0] + FVector2D(0, 0), Yaw); },
            [this, bBack](float T)
            {
                if (T > .8f && T < 1.f && Me()->Mount->IsOnFoot() && Horse()) Me()->Mount->Restore(Horse());
                if (T > 4.1f && Me()->Mount->IsMounted()) Me()->Mount->ThrowOff(FRotator(0, Yaw, 0).RotateVector(FVector(bBack ? -420 : 560, 0, 200)), true);
            }});
        // -FilmOnly=fall: только сцены, в имени которых есть это слово.
        if (FString Only; FParse::Value(FCommandLine::Get(), TEXT("FilmOnly="), Only)) Scenes.RemoveAll([&Only](const FScene& Scene) { return !Scene.Name.Contains(Only); });
    }

    void Start()
    {
        for (const auto& P : Props) if (P.IsValid()) P->Destroy();
        Props.Reset();
        if (auto* R = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld())) R->UnregisterCellObject(TEXT("Film.Horse"));
        const bool bRides = Scenes[At].Name.StartsWith(TEXT("fall"));
        const FVector2D Side = FVector2D(FRotator(0, Yaw + 90, 0).Vector()) * (bRides ? -1.9 : 0);
        City->PlaceOnFoot(Me(), City->GetPlaces()[0] + Side, Yaw);
        Me()->Stats->Refill();
        Clock = 0;
        Next = 0;
        bRuns = false;
    }

    virtual void Tick(float Dt) override
    {
        UWorld* World = GetTickableGameObjectWorld();
        if (!World) return;
        const bool bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
        if (!bReady)
        {
            PC = World->GetFirstPlayerController();
            City = AObolonCity::Get(World);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || World->GetTimeSeconds() < 6 || bCompiling) return;
            if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
            if (City->GetCar()) City->GetCar()->SetAt(City->GetPlaces()[1], 0);
            Cam = World->SpawnActor<ACameraActor>();
            Cam->GetCameraComponent()->bConstrainAspectRatio = false;
            Cam->GetCameraComponent()->SetFieldOfView(58);
            Plan();
            Jpeg = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper")).CreateImageWrapper(EImageFormat::JPEG);
            UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FObolonWalkFilm::Take);
            if (Scenes.IsEmpty()) { Finish(); return; }
            bReady = true;
            At = 0;
            Start();
            return;
        }
        if (!Me()) { Finish(); return; }
        FScene& Now = Scenes[At];
        Clock += Dt;
        if (!bRuns)
        {
            // Герой встал на землю, ячейка достроена.
            if (City->IsHolding() || Clock < 1.2f || bCompiling) return;
            bRuns = true;
            Clock = 0;
            File.Reset(IFileManager::Get().CreateFileWriter(*(FPaths::ProjectSavedDir() / TEXT("WalkFilm") / Now.Name + TEXT(".mjpg"))));
            if (Now.Begin) Now.Begin();
        }
        for (; Next < Now.Keys.Num() && Clock >= Now.Keys[Next].At; ++Next) Key(Now.Keys[Next].Key, Now.Keys[Next].bDown);
        if (Now.Tick) Now.Tick(Clock);
        if (!Now.Eye.IsZero())
        {
            const FVector Mid = Me()->GetActorLocation() + Me()->GetVelocity() * Dt, Eye = Mid + FRotator(0, Yaw, 0).RotateVector(Now.Eye);
            Cam->SetActorLocationAndRotation(Eye, (Mid + FVector(0, 0, -5) - Eye).Rotation());
            if (PC->GetViewTarget() != Cam.Get()) PC->SetViewTarget(Cam.Get());
        }
        else if (PC->GetViewTarget() == Cam.Get()) PC->SetViewTarget(Me());
        // Игра идёт по 60 кадров в секунду, пишем каждый второй.
        if (++Beat % 2 == 0) Shoot();
        if (Clock < Now.Seconds) return;
        if (File) File->Close();
        File.Reset();
        for (const FPress& K : Now.Keys) if (!K.bDown) Key(K.Key, false);
        if (++At >= Scenes.Num()) { Finish(); return; }
        Start();
    }

    /** Кадр отдаёт сам движок в конце отрисовки: раньше картинки ещё нет. */
    void Shoot() { FScreenshotRequest::RequestScreenshot(false); }

    void Take(int32 Wide, int32 Tall, const TArray<FColor>& Pixels)
    {
        if (bDone || !File || !Jpeg || Pixels.Num() != Wide * Tall) return;
        if (!Jpeg->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(FColor), Wide, Tall, ERGBFormat::BGRA, 8)) return;
        TArray64<uint8> Data = Jpeg->GetCompressed(72);
        File->Serialize(Data.GetData(), Data.Num());
    }

    void Finish()
    {
        bDone = true;
        UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
        if (File) File->Close();
        File.Reset();
        Jpeg.Reset();
        FPlatformMisc::RequestExit(false);
    }
};
FObolonWalkFilm GObolonWalkFilm;
}
