// Записывает движения пешего героя и падения с лошади в окне игры. Работает только с ключом -ObolonWalkFilm (Tools\WalkFilm.bat).
// Результат: Saved/WalkFilm/<сцена>.mjpg — кадры JPEG подряд, 30 в секунду (открывается в VLC и ffmpeg).
// С ключом -FilmTrace вместо картинки пишет числа каждого кадра: <сцена>.trace, их разбирает Tools/Motion/Smooth.py.
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Obolon.h"
#include "ObolonArmory.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonHorse.h"
#include "ObolonMantle.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonProbe.h"
#include "ObolonRoll.h"
#include "ObolonScooter.h"
#include "ObolonSlide.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ObolonVan.h"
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
    bool bTrace = false;
    static constexpr float Yaw = -89;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonWalkFilm, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonWalkFilm")); return bOn && !bDone; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    AActor* Horse() const { const auto* R = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld()); return R ? R->GetCellObjectActor(TEXT("Film.Horse")) : nullptr; }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }
    void Mouse(float X) const { PC->InputKey(FInputKeyParams(EKeys::MouseX, double(X), 1.f / 60, 1)); }

    /** Начало дорожки. На пустой карте города нет: там площадка висит над началом координат. */
    FVector Zero() const { return City.IsValid() ? FVector(City->GetPlaces()[0] * 100, 0) : FVector::ZeroVector; }

    /** Клавиши по пройденному пути: At здесь — сантиметры от начала вдоль дорожки. */
    TFunction<void(float)> Along(const TArray<FPress>& Marks)
    {
        const TSharedRef<int32> Done = MakeShared<int32>(0);
        return [this, Marks, Done](float T)
        {
            if (T < .05f) *Done = 0;
            const double X = FRotator(0, Yaw, 0).UnrotateVector(Me()->GetActorLocation() - Zero()).X;
            for (; *Done < Marks.Num() && X >= Marks[*Done].At; ++*Done) Key(Marks[*Done].Key, Marks[*Done].bDown);
        };
    }

    /** Числа кадра, когда всё уже на своих местах: герой, камера, оружие, кости. Порядок знает Tools/Motion/Smooth.py. */
    void Write(UWorld* World, ELevelTick, float)
    {
        const AObolonCharacter* Man = Me();
        if (!bRuns || !File || !Man || World != GetTickableGameObjectWorld() || !Man->GetFigure() || !Man->GetFigure()->GetBody()) return;
        TArray<float, TInlineAllocator<256>> Row;
        auto Vector = [&Row](const FVector& V) { Row.Append({float(V.X), float(V.Y), float(V.Z)}); };
        auto Turn = [&Row](const FQuat& Q) { Row.Append({float(Q.X), float(Q.Y), float(Q.Z), float(Q.W)}); };
        const FVector Zero = this->Zero();
        const UCharacterMovementComponent* M = Man->GetCharacterMovement();
        const UObolonRiderFigure* F = Man->GetFigure();
        // В седле и на самокате видна фигура транспорта: пишем ту, что в кадре.
        if (const IObolonMountable* Ride = F->IsShown() ? nullptr : Cast<IObolonMountable>(Man->Mount->GetMount()))
            if (const UObolonRiderFigure* On = Ride->GetSeat()->GetFigure(); On && On->GetBody()) F = On;
        const auto& W = Man->GetWalk();
        const int32 Flags = int32(M->IsFalling()) | int32(Man->bIsCrouched) << 1 | int32(Man->Mantle->IsActive()) << 2 | int32(Man->Roll->IsActive()) << 3 | int32(Man->Slide->IsActive()) << 4 | int32(Man->HoldsThing()) << 5
            | int32(Man->IsSprinting()) << 6 | int32(Man->Arsenal->IsAiming()) << 7 | int32(W.IsFootDown(0)) << 8 | int32(W.IsFootDown(1)) << 9 | int32(Man->Mount->IsOnFoot()) << 10 | int32(F->IsShown()) << 11;
        Row.Append({Clock, float(Flags), float(Man->Mantle->GetKind()), Man->Mantle->GetTime(), Man->Roll->GetTime()});
        Vector(Man->GetActorLocation() - Zero);
        Row.Append({float(Man->GetActorRotation().Yaw), Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()});
        Vector(Man->GetVelocity());
        const APlayerCameraManager* Eye = PC->PlayerCameraManager;
        Vector(Eye->GetCameraLocation() - Zero);
        Row.Append({float(Eye->GetCameraRotation().Pitch), float(Eye->GetCameraRotation().Yaw), Eye->GetFOVAngle()});
        Row.Append({F->Mix.Part, F->Clip.Weight, Man->GetGunReady(), W.GetSink()});
        Vector(Man->GetGun()->GetComponentLocation() - Zero);
        Turn(Man->GetGun()->GetComponentQuat());
        for (int32 K = 0; K < FObolonRiderRig::LidTop + 2; ++K)
        {
            FTransform Place;
            const int32 Joint = K < FObolonRiderRig::LidTop ? K : FObolonRiderRig::Toes + K - FObolonRiderRig::LidTop;
            F->FindBone(FObolonRiderRig::NameOf(Joint), Place);
            Vector(Place.GetLocation() - Zero);
            Turn(Place.GetRotation());
        }
        File->Serialize(Row.GetData(), Row.Num() * sizeof(float));
    }

    /** Ровная площадка высоко над улицей: ни бордюров, ни кустов на пути. */
    void Pad()
    {
        const FVector Spot(Zero().X, Zero().Y, City.IsValid() ? Me()->GetActorLocation().Z + 2500 : 5095);
        Me()->GetCharacterMovement()->StopMovementImmediately();
        Me()->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
        Box(FVector(3000, 0, -53), FVector(8000, 3000, 100));
        Me()->SetActorLocation(Spot - FVector(0, 0, 2), false, nullptr, ETeleportType::TeleportPhysics);
        Me()->ResetView();
    }

    void Box(const FVector& Local, const FVector& Size, const TCHAR* Shape = TEXT("Cube"))
    {
        const FVector Feet(Zero().X, Zero().Y, Me()->GetActorLocation().Z - 90);
        AStaticMeshActor* A = GetTickableGameObjectWorld()->SpawnActor<AStaticMeshActor>();
        A->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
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
        // Связки движений на чистой площадке над городом. Клавиши — по месту героя вдоль дорожки, см: темп меняется, а кадр тот же.
        const FVector Far(60, -520, 110), Rear(-420, -160, 140);
        const TArray<TPair<const TCHAR*, FVector>> Eyes = {{TEXT("side"), Far}, {TEXT("back"), Rear}, {TEXT("game"), Game}};
        auto Course = [&](const FString& Name, float Seconds, const TArray<FPress>& Keys, const TArray<FPress>& Marks, TFunction<void()> Build, const TArray<FString>& Guns)
        {
            for (const auto& V : Eyes)
                Scenes.Add({Name + TEXT("_") + V.Key, Seconds, V.Value, Keys, [this, Build] { Pad(); if (Build) Build(); }, Along(Marks), Guns});
        };
        const TArray<FString> Bare = {TEXT("Fists")};
        // Спринт — низкий подъём — прыжок — захват края в полёте — бег — прыжок вниз — кувырок — спринт.
        const TArray<FPress> Chain = {{760, Jump, true}, {860, Jump, false}, {1360, Jump, true}, {1450, Jump, false}, {2260, Jump, true}, {2350, Jump, false}, {2830, Low, true}, {2920, Low, false}};
        auto Blocks = [this] { Box(FVector(1150, 0, 45), FVector(500, 700, 90)); Box(FVector(2000, 0, 125), FVector(600, 700, 250)); };
        Course(TEXT("flow"), 8.8f, {{.3f, W, true}, {.5f, Run, true}, {8.2f, Run, false}, {8.2f, W, false}}, Chain, Blocks, Bare);
        Course(TEXT("flowAK"), 8.8f, {{.3f, W, true}, {.5f, Run, true}, {8.2f, Run, false}, {8.2f, W, false}}, Chain, Blocks, {TEXT("AK47")});
        // Подъёмы на разную высоту с бега и с места.
        for (const float Rise : {55.f, 70.f, 90.f, 100.f, 115.f, 130.f, 160.f, 200.f, 210.f, 225.f, 240.f})
        {
            Course(FString::Printf(TEXT("climb%.0f"), Rise), 4, {{.3f, W, true}, {3.4f, W, false}}, {{390, Jump, true}, {460, Jump, false}}, [this, Rise] { Box(FVector(500 + 800, 0, Rise / 2), FVector(1600, 700, Rise)); }, Bare);
            Course(FString::Printf(TEXT("stand%.0f"), Rise), 3.6f, {{.4f, Jump, true}, {.5f, Jump, false}}, {}, [this, Rise] { Box(FVector(60 + 800, 0, Rise / 2), FVector(1600, 700, Rise)); }, Bare);
        }
        // Круглая тумба и захват с земли до самого предела.
        Course(TEXT("climbRound"), 4, {{.3f, W, true}, {2.2f, W, false}}, {{390, Jump, true}, {460, Jump, false}}, [this] { Box(FVector(560, 0, 60), FVector(130, 130, 120), TEXT("Cylinder")); }, Bare);
        // Кувырок после невысокого прыжка: выход в бег, потом — в присед.
        Course(TEXT("roll"), 6.4f, {{.3f, W, true}, {.4f, Run, true}, {5.6f, Run, false}, {5.6f, W, false}}, {{700, Jump, true}, {760, Jump, false}, {1120, Low, true}, {1180, Low, false}, {2300, Jump, true}, {2360, Jump, false}, {2720, Low, true}, {3300, Low, false}}, nullptr, Bare);
        // Подкат: короткий и дальше спринт, потом удержанный — до приседа. С автоматом — с прицелом и огнём.
        const TArray<FPress> Slides = {{900, Low, true}, {960, Low, false}, {2700, Low, true}}, Sprint = {{.3f, W, true}, {.4f, Run, true}, {6.2f, Run, false}, {6.2f, W, false}, {6.2f, Low, false}};
        Course(TEXT("slide"), 6.6f, Sprint, Slides, nullptr, Bare);
        Scenes.Add({TEXT("slide_front"), 6.6f, FVector(430, -200, 40), Sprint, [this] { Pad(); }, Along(Slides), Bare});
        Course(TEXT("slideBeam"), 4.4f, {{.3f, W, true}, {.4f, Run, true}, {3.9f, Run, false}, {3.9f, W, false}}, {{900, Low, true}, {960, Low, false}}, [this] { Box(FVector(1180, 0, 168), FVector(60, 700, 100)); }, Bare);
        Course(TEXT("slideAK"), 4.6f, {{.3f, W, true}, {.4f, Run, true}, {1.75f, Aim, true}, {1.95f, EKeys::LeftMouseButton, true}, {2.5f, EKeys::LeftMouseButton, false}, {2.9f, Aim, false}, {4.f, Run, false}, {4.f, W, false}}, {{900, Low, true}, {960, Low, false}}, nullptr, {TEXT("AK47")});
        // Подъёмы с автоматом: он уходит за спину и возвращается.
        for (const float Rise : {70.f, 115.f, 200.f})
            Course(FString::Printf(TEXT("climbAK%.0f"), Rise), 4.4f, {{.3f, W, true}, {3.2f, W, false}}, {{390, Jump, true}, {460, Jump, false}}, [this, Rise] { Box(FVector(500 + 800, 0, Rise / 2), FVector(1600, 700, Rise)); }, {TEXT("AK47")});
        // Долгий бег и спринт спереди и сзади: видно, как чередуются варианты и расставлены руки.
        for (const bool bFast : {false, true})
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("front"), FVector(400, -110, 60)}, {TEXT("back"), FVector(-400, 90, 70)}, {TEXT("side"), Far}, {TEXT("game"), Game}})
                Scenes.Add({FString(bFast ? TEXT("dash_") : TEXT("jog_")) + V.Key, 7.4f, V.Value, bFast ? TArray<FPress>{{.3f, W, true}, {.4f, Run, true}, {7.2f, Run, false}, {7.2f, W, false}} : TArray<FPress>{{.3f, W, true}, {7.2f, W, false}}, [this] { Pad(); }, nullptr, Bare});
        // Спрыгивает с тумбы разной высоты: сбегает с края и бежит дальше, сходит и останавливается, прыгает с места, сходит шагом. Высота — по числу в имени.
        for (const float High : {60.f, 120.f, 200.f, 300.f, 450.f, 700.f})
        {
            auto Tower = [this, High] { Box(FVector(0, 0, High / 2), FVector(400, 400, High)); Me()->SetActorLocation(Me()->GetActorLocation() + FVector(0, 0, High + 1), false, nullptr, ETeleportType::TeleportPhysics); };
            const FString H = FString::Printf(TEXT("%.0f"), High);
            Course(TEXT("dropRun") + H, 3.6f, {{.6f, W, true}, {3.3f, W, false}}, {}, Tower, Bare);
            Course(TEXT("dropStop") + H, 3.6f, {{.6f, W, true}}, {{250, W, false}}, Tower, Bare);
            Course(TEXT("dropHop") + H, 3.6f, {{.6f, W, true}}, {{130, Jump, true}, {150, W, false}, {190, Jump, false}}, Tower, Bare);
            Course(TEXT("dropDash") + H, 3.6f, {{.6f, W, true}, {.6f, Run, true}, {3.3f, W, false}, {3.3f, Run, false}}, {{150, Jump, true}, {250, Jump, false}}, Tower, Bare);
            Course(TEXT("dropStep") + H, 4.2f, {{.6f, EKeys::LeftAlt, true}, {.6f, W, true}, {4.f, W, false}, {4.f, EKeys::LeftAlt, false}}, {}, Tower, Bare);
        }
        // Темп: шаг — спринт — бег — шаг — стоп, короткий присед на ходу.
        const FKey Slow = EKeys::LeftAlt;
        Course(TEXT("tempo"), 9, {{.3f, Slow, true}, {.3f, W, true}, {2.6f, Slow, false}, {2.6f, Run, true}, {4.4f, Run, false}, {5.3f, Low, true}, {5.7f, Low, false}, {6.5f, Slow, true}, {8.f, W, false}, {8.f, Slow, false}}, {}, nullptr, Bare);
        Course(TEXT("ways"), 7.2f, {{.3f, W, true}, {1.3f, W, false}, {1.3f, D, true}, {2.4f, D, false}, {2.4f, S, true}, {3.5f, S, false}, {3.5f, A, true}, {4.6f, A, false}, {4.6f, W, true}, {4.6f, Run, true}, {5.4f, D, true}, {6.2f, D, false}, {6.6f, W, false}, {6.6f, Run, false}}, {}, nullptr, Bare);
        // Вираж на спринте: камера ведёт дугу.
        for (const auto& V : Eyes) Scenes.Add({FString(TEXT("curve_")) + V.Key, 5, V.Value, {{.3f, W, true}, {.4f, Run, true}, {4.4f, Run, false}, {4.4f, W, false}}, [this] { Pad(); }, [this](float T) { if (T > 1.2f && T < 2.4f) Mouse(9); else if (T > 2.6f && T < 3.8f) Mouse(-9); }, Bare});
        Course(TEXT("squat"), 5.6f, {{.4f, Low, true}, {2.2f, W, true}, {4.f, W, false}, {4.8f, Low, false}}, {}, nullptr, Bare);
        Course(TEXT("hop"), 5.2f, {{.4f, Jump, true}, {.5f, Jump, false}, {2.f, W, true}, {4.6f, W, false}}, {{250, Jump, true}, {300, Jump, false}, {640, Jump, true}, {690, Jump, false}}, nullptr, Bare);
        // Переходы подряд: трогается и встаёт, разворачивается, приседает, прыгает, целится и меняет оружие на ходу.
        const FKey First = EKeys::One, Third = EKeys::Three, Other = EKeys::Q;
        Course(TEXT("starts"), 9, {{.3f, W, true}, {.6f, W, false}, {1.4f, W, true}, {2.4f, W, false}, {3.2f, W, true}, {3.2f, Run, true}, {4.6f, W, false}, {4.6f, Run, false}, {5.6f, Slow, true}, {5.6f, W, true}, {6.8f, W, false}, {6.8f, Slow, false}, {7.6f, D, true}, {8.4f, D, false}}, {}, nullptr, Bare);
        Course(TEXT("flips"), 7, {{.3f, W, true}, {1.3f, W, false}, {1.3f, S, true}, {2.3f, S, false}, {2.3f, W, true}, {2.3f, Run, true}, {3.4f, W, false}, {3.4f, S, true}, {4.5f, S, false}, {4.5f, Run, false}, {4.5f, D, true}, {5.2f, D, false}, {5.2f, A, true}, {5.9f, A, false}, {5.9f, W, true}, {5.9f, A, true}, {6.6f, W, false}, {6.6f, A, false}}, {}, nullptr, Bare);
        const TArray<FPress> Lows = {{.4f, Low, true}, {.9f, Low, false}, {1.4f, W, true}, {2.2f, Low, true}, {3.f, Low, false}, {3.8f, Low, true}, {4.1f, Low, false}, {4.6f, W, false}, {4.7f, Low, true}, {5.3f, A, true}, {6.1f, A, false}, {6.1f, D, true}, {6.9f, D, false}, {7.f, Low, false}};
        Course(TEXT("lows"), 7.8f, Lows, {}, nullptr, Bare);
        const TArray<FPress> Hops = {{.4f, Jump, true}, {.5f, Jump, false}, {1.9f, W, true}, {5.6f, W, false}, {6.4f, Jump, true}, {6.45f, W, true}, {6.5f, Jump, false}, {7.6f, W, false}}, HopsAt = {{250, Jump, true}, {300, Jump, false}, {800, Jump, true}, {850, Jump, false}, {960, Low, true}, {1010, Low, false}};
        const TArray<FPress> Aims = {{.3f, W, true}, {1.1f, Aim, true}, {1.9f, Aim, false}, {2.6f, Aim, true}, {2.7f, W, false}, {2.7f, A, true}, {3.5f, A, false}, {3.5f, D, true}, {4.3f, D, false}, {4.4f, Aim, false}, {4.6f, W, true}, {4.6f, Run, true}, {5.6f, Aim, true}, {6.4f, Aim, false}, {7.f, Run, false}, {7.f, W, false}};
        for (const TCHAR* G : {TEXT("AK47"), TEXT("Makarov")})
        {
            Course(FString(TEXT("hops")) + G, 8.4f, Hops, HopsAt, nullptr, {G});
            Course(FString(TEXT("aims")) + G, 7.8f, Aims, {}, nullptr, {G});
            Course(FString(TEXT("lows")) + G, 7.8f, Lows, {}, nullptr, {G});
        }
        TArray<FPress> Arms3 = {{.3f, W, true}, {4.4f, Run, true}, {8.2f, Run, false}, {8.6f, W, false}};
        for (const TPair<float, FKey>& K : TArray<TPair<float, FKey>>{{.9f, Third}, {1.9f, First}, {2.9f, Other}, {3.9f, First}, {5.4f, Third}, {6.6f, First}, {9.4f, Third}, {10.4f, First}}) { Arms3.Add({K.Key, K.Value, true}); Arms3.Add({K.Key + .08f, K.Value, false}); }
        Course(TEXT("change"), 11.4f, Arms3, {}, nullptr, {TEXT("AK47"), TEXT("Makarov")});
        // Из пустых рук и обратно: автомат с бега и стоя, пистолет стоя. Оружие ждёт руку на своём месте.
        for (const auto& V : Eyes)
            Scenes.Add({FString(TEXT("bare_")) + V.Key, 8.4f, V.Value, {{.3f, W, true}, {2.2f, First, true}, {2.3f, First, false}, {4.4f, W, false}, {4.8f, Third, true}, {4.9f, Third, false}, {7.f, First, true}, {7.1f, First, false}}, [this] { Pad(); },
                [this](float T)
                {
                    const UObolonWeapon* Now = Me()->Arsenal->GetWeapon();
                    for (const float At : {1.f, 3.4f, 6.f}) if (T > At && T < At + .2f && Now && Now->WeaponCategory != EObolonWeaponCategory::Fists) Me()->Arsenal->EquipSpecial(nullptr);
                }, {TEXT("AK47"), TEXT("Makarov")}});
        // Арка на спринте: камера не проходит сквозь перемычку и не прыгает к спине.
        Course(TEXT("arch"), 4.4f, {{.3f, W, true}, {.4f, Run, true}, {3.8f, Run, false}, {3.8f, W, false}}, {}, [this] { Box(FVector(1200, 0, 290), FVector(80, 700, 140)); for (float Y : {-1.f, 1.f}) Box(FVector(1200, 230 * Y, 110), FVector(80, 240, 220)); }, Bare);
        Course(TEXT("rollArch"), 4.4f, {{.3f, W, true}, {.4f, Run, true}, {3.8f, Run, false}, {3.8f, W, false}}, {{500, Jump, true}, {560, Jump, false}, {900, Low, true}, {960, Low, false}}, [this] { Box(FVector(1300, 0, 290), FVector(80, 700, 140)); for (float Y : {-1.f, 1.f}) Box(FVector(1300, 230 * Y, 110), FVector(80, 240, 220)); }, Bare);
        // Косогор: одна стопа выше другой на ходу, стоя и в приседе.
        Course(TEXT("slope"), 5.4f, {{.3f, W, true}, {2.4f, W, false}, {3.6f, Low, true}, {4.9f, Low, false}}, {}, [this] { Box(FVector(1300, 0, -22), FVector(1600, 600, 100)); Props.Last()->SetActorRotation(FRotator(0, Yaw, 16)); }, Bare);
        Course(TEXT("stairs"), 4.6f, {{.3f, W, true}, {4.f, W, false}}, {}, [this] { for (int32 I = 0; I < 10; ++I) Box(FVector(420 + I * 34 + 500, 0, (I + 1) * 16 - 100), FVector(1000, 300, 200)); Box(FVector(760 + 900, 0, 60), FVector(1800, 300, 199)); }, Bare);
        // Падения глазами игрока: вперёд и назад, навстречу камере.
        for (const bool bBack : {false, true}) Scenes.Add({bBack ? TEXT("fall_back_game") : TEXT("fall_game"), 11.5f, Game,
            {{1.2f, W, true}, {1.6f, Run, true}, {1.8f, Run, false}, {2.f, Run, true}, {4.1f, Run, false}, {4.1f, W, false}, {9.4f, W, true}, {10.9f, W, false}},
            [this] { UObolonMountSubsystem::Get(GetTickableGameObjectWorld())->Put(TEXT("Film.Horse"), AObolonHorseCharacter::StaticClass(), City->GetPlaces()[0] + FVector2D(0, 0), Yaw); },
            [this, bBack](float T)
            {
                if (T > .8f && T < 1.f && Me()->Mount->IsOnFoot() && Horse()) Me()->Mount->Restore(Horse());
                if (T > 4.1f && Me()->Mount->IsMounted()) Me()->Mount->ThrowOff(FRotator(0, Yaw, 0).RotateVector(FVector(bBack ? -420 : 560, 0, 200)), true);
            }});
        // Садится и сходит: подошёл, сел, проехал, остановился, сошёл и пошёл дальше. Нужен город.
        for (const bool bScoot : {false, true}) Scenes.Add({bScoot ? TEXT("fall_scoot_game") : TEXT("fall_ride_game"), 11.5f, Game,
            {{1.f, EKeys::E, true}, {1.1f, EKeys::E, false}, {3.4f, W, true}, {5.6f, W, false}, {5.6f, EKeys::LeftControl, true}, {7.8f, EKeys::LeftControl, false}, {8.4f, EKeys::E, true}, {8.5f, EKeys::E, false}, {10.4f, W, true}, {11.4f, W, false}},
            [this, bScoot] { UObolonMountSubsystem::Get(GetTickableGameObjectWorld())->Put(TEXT("Film.Horse"), bScoot ? AObolonScooterPawn::StaticClass() : AObolonHorseCharacter::StaticClass(), City->GetPlaces()[0], Yaw); },
            nullptr, Bare});
        // Оружие: идёт, останавливается, поднимает, целится, стреляет, перезаряжает, опускает. С трёх сторон и глазами игрока.
        const FKey Fire = EKeys::LeftMouseButton, Load = EKeys::R;
        auto Click = [](TArray<FPress>& To, float T, const FKey& K) { To.Add({T, K, true}); To.Add({T + .07f, K, false}); };
        const FVector Right(60, 290, 75), Left(120, -280, 75), Face(330, 70, 75), Over(-150, 75, 75);
        static const TCHAR* Arms[] = {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("Beretta"), TEXT("SawedOff"), TEXT("AK47"), TEXT("Saiga"), TEXT("Kar98k"), TEXT("VulkanM"), TEXT("Hopak")};
        for (const TCHAR* G : Arms)
        {
            const UObolonWeapon* W0 = UObolonGearLibrary::Get()->FindWeapon(FName(G));
            TArray<FPress> Show = {{.2f, W, true}, {1.1f, W, false}, {1.6f, Aim, true}};
            for (float T : {2.3f, 2.8f, 3.4f}) Click(Show, T, Fire);
            Click(Show, 4.1f, Load);
            const float End = 4.1f + (W0 ? W0->ReloadTime : 2) + .3f;
            Click(Show, End, Fire);
            Show.Add({End + .7f, Aim, false});
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("left"), Left}, {TEXT("front"), Face}, {TEXT("game"), Game}, {TEXT("hands"), FVector(118, -92, 62)}, {TEXT("handsR"), FVector(70, 135, 62)}})
                Scenes.Add({FString::Printf(TEXT("gun%s_%s"), G, V.Key), End + 1.7f, V.Value, Show, nullptr, nullptr, {G}});
        }
        // Удары и броски: по три подряд. Трудные случаи: смена посреди перезарядки, рывок бегом, присед, взгляд вверх и вниз, выстрел с опущенного.
        for (const TCHAR* G : {TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife"), TEXT("Fists"), TEXT("GrenadeFrag"), TEXT("ChargeRemote")})
        {
            TArray<FPress> Show = {{.2f, W, true}, {.9f, W, false}, {1.2f, Aim, true}};
            for (int32 I = 0; I < 4; ++I) Click(Show, 1.8f + .75f * I * (FCString::Strcmp(G, TEXT("GrenadeFrag")) == 0 || FCString::Strcmp(G, TEXT("ChargeRemote")) == 0 ? 2.6f : 1), Fire);
            Show.Add({5.2f, Aim, false});
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("front"), Face}, {TEXT("game"), Game}}) Scenes.Add({FString::Printf(TEXT("melee%s_%s"), G, V.Key), 6, V.Value, Show, nullptr, nullptr, {G}});
        }
        TArray<FPress> Hard = {{.3f, W, true}, {.6f, Run, true}, {1.6f, Run, false}, {2.f, W, false}, {3.f, Aim, true}, {3.12f, Aim, false}, {4.4f, Low, true}, {4.7f, Aim, true}, {5.6f, D, true}, {6.4f, D, false}, {6.4f, Low, false}, {7.f, Aim, false}};
        Click(Hard, 2.3f, Fire);  // с опущенного
        Click(Hard, 3.6f, Load);
        Click(Hard, 4.1f, EKeys::One); // посреди перезарядки
        Click(Hard, 5.2f, EKeys::Three);
        for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("front"), Face}, {TEXT("game"), Game}}) Scenes.Add({FString::Printf(TEXT("hard_%s"), V.Key), 7.6f, V.Value, Hard, nullptr, nullptr, {TEXT("Makarov"), TEXT("AK47")}});
        // Взгляд медленно идёт мимо столбов: под прицелом то столб рядом, то даль, рука не должна дёргаться.
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("AK47")})
            Scenes.Add({FString::Printf(TEXT("sweep%s_game"), G), 6, Game, {}, [this] { for (int32 I = -2; I <= 2; ++I) Box(FRotator(0, I * 9, 0).RotateVector(FVector(I % 2 ? 600 : 300, 0, 150)), FVector(20, 22, 400)); },
                [this](float T) { Me()->Arsenal->SetAim(T > .3f); PC->SetControlRotation(FRotator(0, Yaw + 22 * FMath::Sin(FMath::Max(0.f, T - 1.2f) * 1.4f), 0)); }, {G}});
        // Перезарядка пистолета крупно, с тех же трёх сторон, что и на видео.
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("Beretta"), TEXT("Revolver"), TEXT("C96")})
        {
            TArray<FPress> Show = {{.2f, Aim, true}, {5.2f, Aim, false}};
            Click(Show, 1.f, Fire);
            Click(Show, 1.6f, Load);
            for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), FVector(45, 230, 95)}, {TEXT("left"), FVector(45, -230, 95)}, {TEXT("front"), FVector(280, 0, 95)}, {TEXT("near"), FVector(105, -85, 88)}, {TEXT("game"), Game}})
                Scenes.Add({FString::Printf(TEXT("load%s_%s"), G, V.Key), 5.8f, V.Value, Show, nullptr, nullptr, {G}});
        }
        // Редкие движения с пистолетом.
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96")})
            for (int32 K = 1; K <= 3; ++K)
                for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("front"), Face}, {TEXT("game"), Game}})
                {
                    const TSharedRef<bool> Done = MakeShared<bool>(false);
                    Scenes.Add({FString::Printf(TEXT("trick%s%d_%s"), G, K, V.Key), 3.4f, V.Value, {}, nullptr, [this, K, Done](float T) { if (T > .4f && !*Done) { *Done = true; Me()->ObolonTrick(K); } }, {G}});
                }
        TArray<FPress> Tall = {{.3f, Aim, true}};
        for (float T : {1.4f, 2.4f, 3.6f, 4.6f}) Click(Tall, T, Fire);
        for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("right"), Right}, {TEXT("game"), Game}}) Scenes.Add({FString::Printf(TEXT("pitch_%s"), V.Key), 5.5f, V.Value, Tall, nullptr, [this](float T) { FRotator R = PC->GetControlRotation(); R.Pitch = 62 * FMath::Sin(T * 1.3f); PC->SetControlRotation(R); }, {TEXT("Makarov")}});
        // Достаёт и убирает: draw_coat, draw_vest, draw_pack (две пары длинных), draw_hip (обрез), draw_belt (пистолеты и нож). Первое, убрал, второе, убрал, смена без паузы.
        {
            struct FKit { const TCHAR* Name; TArray<FString> Guns; TArray<FName> Gear; };
            const TArray<FKit> Kits = {{TEXT("coat"), {TEXT("AK47"), TEXT("Kar98k")}, {}}, {TEXT("vest"), {TEXT("Saiga"), TEXT("Hopak")}, {TEXT("VestLight"), TEXT("Helmet")}}, {TEXT("pack"), {TEXT("VulkanM"), TEXT("AK47")}, {TEXT("Backpack")}},
                {TEXT("hip"), {TEXT("SawedOff"), TEXT("Kar98k")}, {}}, {TEXT("belt"), {TEXT("Revolver"), TEXT("C96"), TEXT("ArmyKnife")}, {}}, {TEXT("belt2"), {TEXT("Makarov"), TEXT("Beretta"), TEXT("KitchenKnife")}, {TEXT("VestLight")}}};
            for (const FKit& K : Kits)
                for (const auto& V : TArray<TPair<const TCHAR*, FVector>>{{TEXT("back"), FVector(-250, 70, 60)}, {TEXT("front"), FVector(260, 60, 45)}, {TEXT("right"), FVector(20, 260, 45)}, {TEXT("left"), FVector(20, -260, 45)}, {TEXT("game"), Game}})
                {
                    auto Take_ = [this](const TArray<FString>& Ids, int32 I)
                    {
                        UObolonArsenal* A = Me()->Arsenal;
                        if (I < 0) { A->EquipSpecial(nullptr); return; }
                        for (const FObolonSlot& S : A->GetSlots()) if (Ids.IsValidIndex(I) && S.Item.WeaponID == FName(*Ids[I])) { A->EquipInstance(FGuid(S.Item.InstanceID)); return; }
                    };
                    const TSharedRef<int32> Step = MakeShared<int32>(0);
                    Scenes.Add({FString::Printf(TEXT("draw_%s_%s"), K.Name, V.Key), 7.6f, V.Value, {}, [this, K, Take_, Step]
                    {
                        *Step = 0;
                        TArray<FObolonGearItem> Items;
                        for (const FName G : K.Gear) if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(G)) Items.Add(FObolonGearItem::Make(A));
                        Me()->Equipment->SetItems(Items);
                        Take_(K.Guns, -1);
                    }, [K, Take_, Step](float T)
                    {
                        static const TPair<float, int32> Plan_[] = {{1.2f, 0}, {2.4f, -1}, {3.4f, 1}, {4.6f, 0}, {6.2f, 2}, {6.4f, -1}};
                        const bool bThree = K.Guns.Num() > 2;
                        if (*Step >= int32(UE_ARRAY_COUNT(Plan_)) || T < Plan_[*Step].Key) return;
                        const int32 I = Plan_[*Step].Value;
                        if (I != 2 || bThree) Take_(K.Guns, *Step == 5 && bThree ? 2 : I);
                        ++*Step;
                    }, K.Guns});
                }
        }
        // -FilmOnly=fall или -FilmOnly=gunMakarov_right+trickMakarov1: только сцены, в имени которых есть одно из этих слов.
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
        if (City.IsValid()) City->PlaceOnFoot(Me(), City->GetPlaces()[0] + Side, Yaw);
        else Pad();
        Me()->Stats->Refill();
        PC->SetControlRotation(FRotator(0, Yaw, 0));
        if (Scenes[At].Guns.Num()) ObolonArm(Me(), Scenes[At].Guns, 4);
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
            if (!PC.IsValid() || !Me() || (City.IsValid() ? City->IsHolding() || World->GetTimeSeconds() < 6 : World->GetTimeSeconds() < 1) || bCompiling) return;
            if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
            if (City.IsValid() && City->GetCar()) City->GetCar()->SetAt(City->GetPlaces()[1], 0);
            Cam = World->SpawnActor<ACameraActor>();
            Cam->GetCameraComponent()->bConstrainAspectRatio = false;
            Cam->GetCameraComponent()->SetFieldOfView(58);
            bTrace = FParse::Param(FCommandLine::Get(), TEXT("FilmTrace"));
            Plan();
            if (bTrace) FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FObolonWalkFilm::Write);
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
            if ((City.IsValid() && City->IsHolding()) || Clock < (City.IsValid() ? 1.2f : .5f) || bCompiling) return;
            bRuns = true;
            Clock = 0;
            File.Reset(IFileManager::Get().CreateFileWriter(*(FPaths::ProjectSavedDir() / TEXT("WalkFilm") / Now.Name + (bTrace ? TEXT(".trace") : TEXT(".mjpg")))));
            if (Now.Begin) Now.Begin();
        }
        for (; Next < Now.Keys.Num() && Clock >= Now.Keys[Next].At; ++Next) Key(Now.Keys[Next].Key, Now.Keys[Next].bDown);
        if (Now.Tick) Now.Tick(Clock);
        if (!Now.Eye.IsZero())
        {
            const FVector Mid = Me()->GetActorLocation() + Me()->GetVelocity() * Dt, Eye = Mid + FRotator(0, Yaw, 0).RotateVector(Now.Eye);
            // Крупный план: камера смотрит на кисти.
            const FVector Aimed = Now.Name.Contains(TEXT("_near")) ? Mid + FRotator(0, Yaw, 0).RotateVector(FVector(52, 6, 42)) : Now.Name.Contains(TEXT("hands")) ? Mid + FRotator(0, Yaw, 0).RotateVector(FVector(30, 0, 46)) : Mid + FVector(0, 0, Now.Name.StartsWith(TEXT("trick")) || Now.Name.StartsWith(TEXT("gun")) ? 18 : -5);
            Cam->SetActorLocationAndRotation(Eye, (Aimed - Eye).Rotation());
            if (PC->GetViewTarget() != Cam.Get()) PC->SetViewTarget(Cam.Get());
        }
        else if (PC->GetViewTarget() == Cam.Get()) PC->SetViewTarget(Me());
        // Игра идёт по 60 кадров в секунду, пишем каждый второй.
        if (++Beat % 2 == 0 && !bTrace) Shoot();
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
        FWorldDelegates::OnWorldPostActorTick.RemoveAll(this);
        if (File) File->Close();
        File.Reset();
        Jpeg.Reset();
        FPlatformMisc::RequestExit(false);
    }
};
FObolonWalkFilm GObolonWalkFilm;
}
