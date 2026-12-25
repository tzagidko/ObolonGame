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
#include "ObolonWeapon.h"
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
    struct FScene { FString Name; float Seconds; FVector Eye; TArray<FPress> Keys; TFunction<void()> Begin; TFunction<void(float)> Tick; TArray<FString> Guns; };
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
        Scenes.Add({TEXT("idle_front"), 5, Front, {}, nullptr, nullptr, {}});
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
        // Оружие: идёт, останавливается, поднимает, целится, стреляет, перезаряжает, опускает. С трёх сторон и глазами игрока.
        const FKey Fire = EKeys::LeftMouseButton, Load = EKeys::R;
        auto Click = [](TArray<FPress>& To, float T, const FKey& K) { To.Add({T, K, true}); To.Add({T + .07f, K, false}); };
        const FVector Right(60, 290, 75), Left(120, -280, 75), Face(330, 70, 75), Over(-150, 75, 75);
        static const TPair<const TCHAR*, float> Arms[] = {{TEXT("PM"), 2.1f}, {TEXT("Colt"), 3.2f}, {TEXT("C96"), 2.7f}, {TEXT("Beretta"), 1.9f}, {TEXT("Obrez"), 2.2f}, {TEXT("Rifle"), 1.8f}, {TEXT("AK47"), 2.1f}, {TEXT("Saiga"), 2.5f}, {TEXT("Shotgun"), 2.4f}, {TEXT("Kar98k"), 2.9f}, {TEXT("Vulkan"), 2.4f}, {TEXT("Gopak"), 2.4f}};
        for (const auto& G : Arms)
        {
            TArray<FPress> Show = {{.2f, W, true}, {1.1f, W, false}, {1.6f, Aim, true}};
            for (float T : {2.3f, 2.8f, 3.4f}) Click(Show, T, Fire);
            Click(Show, 4.1f, Load);
            const float End = 4.1f + G.Value + .3f;
            Click(Show, End, Fire);
            Show.Add({End + .7f, Aim, false});
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("left"), Left}, {TEXT("front"), Face}, {TEXT("game"), Game}, {TEXT("hands"), FVector(118, -92, 62)}, {TEXT("handsR"), FVector(70, 135, 62)}})
                Scenes.Add({FString::Printf(TEXT("gun%s_%s"), G.Key, V.Key), End + 1.7f, V.Value, Show, nullptr, nullptr, {G.Key}});
        }
        // Удары и броски: по три подряд. Трудные случаи: смена посреди перезарядки, рывок бегом, присед, взгляд вверх и вниз, выстрел с опущенного.
        for (const TCHAR* G : {TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife"), TEXT("Fists"), TEXT("Grenade"), TEXT("Charge")})
        {
            TArray<FPress> Show = {{.2f, W, true}, {.9f, W, false}, {1.2f, Aim, true}};
            for (int32 I = 0; I < 4; ++I) Click(Show, 1.8f + .75f * I * (FCString::Strcmp(G, TEXT("Grenade")) == 0 || FCString::Strcmp(G, TEXT("Charge")) == 0 ? 2.6f : 1), Fire);
            Show.Add({5.2f, Aim, false});
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("front"), Face}, {TEXT("game"), Game}}) Scenes.Add({FString::Printf(TEXT("melee%s_%s"), G, V.Key), 6, V.Value, Show, nullptr, nullptr, {G}});
        }
        TArray<FPress> Hard = {{.3f, W, true}, {.6f, Run, true}, {1.6f, Run, false}, {2.f, W, false}, {3.f, Aim, true}, {3.12f, Aim, false}, {4.4f, Low, true}, {4.7f, Aim, true}, {5.6f, D, true}, {6.4f, D, false}, {6.4f, Low, false}, {7.f, Aim, false}};
        Click(Hard, 2.3f, Fire);  // с опущенного
        Click(Hard, 3.6f, Load);
        Click(Hard, 4.1f, EKeys::Two); // посреди перезарядки
        Click(Hard, 5.2f, EKeys::One);
        for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("front"), Face}, {TEXT("game"), Game}}) Scenes.Add({FString::Printf(TEXT("hard_%s"), V.Key), 7.6f, V.Value, Hard, nullptr, nullptr, {TEXT("PM"), TEXT("Colt")}});
        // Взгляд медленно идёт мимо столбов: под прицелом то столб рядом, то даль, рука не должна дёргаться.
        for (const TCHAR* G : {TEXT("PM"), TEXT("Colt"), TEXT("Rifle")})
            Scenes.Add({FString::Printf(TEXT("sweep%s_game"), G), 6, Game, {}, [this] { for (int32 I = -2; I <= 2; ++I) Box(FRotator(0, I * 9, 0).RotateVector(FVector(I % 2 ? 600 : 300, 0, 150)), FVector(20, 22, 400)); },
                [this](float T) { Me()->Arsenal->SetAim(T > .3f); PC->SetControlRotation(FRotator(0, Yaw + 22 * FMath::Sin(FMath::Max(0.f, T - 1.2f) * 1.4f), 0)); }, {G}});
        // Перезарядка крупно, с тех же трёх сторон, что и на видео: из прицела и с опущенного.
        for (const TCHAR* G : {TEXT("PM"), TEXT("Beretta"), TEXT("Colt"), TEXT("C96")})
        {
            TArray<FPress> Show = {{.2f, Aim, true}, {5.2f, Aim, false}};
            Click(Show, 1.f, Fire);
            Click(Show, 1.6f, Load);
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), FVector(45, 230, 95)}, {TEXT("left"), FVector(45, -230, 95)}, {TEXT("front"), FVector(280, 0, 95)}, {TEXT("game"), Game}})
                Scenes.Add({FString::Printf(TEXT("load%s_%s"), G, V.Key), 5.8f, V.Value, Show, nullptr, nullptr, {G}});
        }
        // Редкие движения с пистолетом.
        for (const TCHAR* G : {TEXT("PM"), TEXT("Colt"), TEXT("C96")})
            for (int32 K = 1; K <= 3; ++K)
                for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("front"), Face}, {TEXT("game"), Game}})
                {
                    const TSharedRef<bool> Done = MakeShared<bool>(false);
                    Scenes.Add({FString::Printf(TEXT("trick%s%d_%s"), G, K, V.Key), 3.4f, V.Value, {}, nullptr, [this, K, Done](float T) { if (T > .4f && !*Done) { *Done = true; Me()->ObolonTrick(K); } }, {G}});
                }
        TArray<FPress> Tall = {{.3f, Aim, true}};
        for (float T : {1.4f, 2.4f, 3.6f, 4.6f}) Click(Tall, T, Fire);
        for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("game"), Game}}) Scenes.Add({FString::Printf(TEXT("pitch_%s"), V.Key), 5.5f, V.Value, Tall, nullptr, [this](float T) { FRotator R = PC->GetControlRotation(); R.Pitch = 62 * FMath::Sin(T * 1.3f); PC->SetControlRotation(R); }, {TEXT("PM")}});
        // -FilmOnly=fall или -FilmOnly=gunPM_right+trickPM1: только сцены, в имени которых есть одно из этих слов.
        if (FString Only; FParse::Value(FCommandLine::Get(), TEXT("FilmOnly="), Only)) {
            TArray<FString> Words;
            Only.ParseIntoArray(Words, TEXT("+"));
            Scenes.RemoveAll([&Words](const FScene& Scene) { return !Words.ContainsByPredicate([&](const FString& Word) { return Scene.Name.Contains(Word); }); });
        }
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
        PC->SetControlRotation(FRotator(0, Yaw, 0));
        TArray<FObolonSlot> Slots;
        for (const FString& G : Scenes[At].Guns)
            if (UObolonWeapon* W = LoadObject<UObolonWeapon>(nullptr, *FString::Printf(TEXT("/Game/Weapons/DA_%s.DA_%s"), *G, *G))) { Slots.Add(FObolonSlot::Make(W, 60)); Slots.Last().Ammo = FMath::Min(Slots.Last().Ammo, 4); if (W->Attack != EObolonAttack::Shot) Slots.Last().Ammo = 1; }
        if (Slots.Num()) Me()->Arsenal->SetSlots(Slots, 0, false);
        Clock = 0;
        Next = 0;
        Scenes[At].Keys.StableSort([](const FPress& A, const FPress& B) { return A.At < B.At; });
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
            // Крупный план: камера смотрит на кисти.
            const FVector Aimed = Now.Name.Contains(TEXT("hands")) ? Mid + FRotator(0, Yaw, 0).RotateVector(FVector(30, 0, 46)) : Mid + FVector(0, 0, Now.Name.StartsWith(TEXT("trick")) || Now.Name.StartsWith(TEXT("gun")) ? 18 : -5);
            Cam->SetActorLocationAndRotation(Eye, (Aimed - Eye).Rotation());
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
