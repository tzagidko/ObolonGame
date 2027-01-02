// Снимки всадника на самокате и лошади: посадка, езда, прыжок, удар о стену, подъём. Работает только с ключом -ObolonRiderShots (Tools\\RiderShots.bat).
// Результат: Saved/RiderShots/<имя>.png.
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonHorse.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonScooter.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ObolonVan.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonRiderShots : public FTickableGameObject
{
    /** Через Wait секунд после начала шага (меньше нуля — когда всадник вылетит) — снимок (если есть имя) и действие. Eye и Look — откуда и куда смотрит камера, в осях транспорта от земли, см. */
    struct FShot { float Wait; const TCHAR* Name; FVector Eye, Look; TFunction<void()> Then; };
    TArray<FShot> Shots;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<ACameraActor> Cam;
    TWeakObjectPtr<AStaticMeshActor> Wall;
    TFunction<void()> Next;
    int32 At = 0;
    float Clock = 0;
    bool bReady = false, bDone = false;
    FString Dir;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonRiderShots, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonRiderShots")); return bOn && !bDone; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    AActor* Find(const TCHAR* Id) const { const auto* R = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld()); return R ? R->GetCellObjectActor(FName(Id)) : nullptr; }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }

    /** Стена высотой с дом поперёк пути, в Metres от транспорта. */
    void Build(double Metres)
    {
        const AActor* Ride = Me()->Mount->GetMount();
        if (!Ride) return;
        const FVector Way = Ride->GetActorForwardVector();
        Wall = GetTickableGameObjectWorld()->SpawnActor<AStaticMeshActor>();
        Wall->SetMobility(EComponentMobility::Movable);
        Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Wall->SetActorScale3D(FVector(1, 12, 9));
        Wall->SetActorLocationAndRotation(Ride->GetActorLocation() + Way * (Metres * 100 + 50), Way.Rotation());
    }

    void Plan()
    {
        const FVector Left(-20, -330, 170), Front(330, -170, 190), Back(-300, -190, 260), Body(0, 0, 130), Rider(0, 0, 165);
        auto Nothing = [] {};
        auto Put = [this](const TCHAR* Id, UClass* Class, double Side)
        {
            const FVector2D P = City->GetPlaces()[0];
            if (City->GetCar()) City->GetCar()->SetAt(City->GetPlaces()[1], 0); // машина города стоит на этом же месте
            City->PlaceOnFoot(Me(), P - FVector2D(Side, 0), 0);
            UObolonMountSubsystem::Get(GetTickableGameObjectWorld())->Put(FName(Id), Class, P, -89);
        };
        Shots.Add({.1f, nullptr, Left, Body, [Put] { Put(TEXT("Shots.Scooter"), AObolonScooterPawn::StaticClass(), 1.2); }});
        Shots.Add({4, nullptr, Front, Body, [this] { Me()->Mount->TryMount(Find(TEXT("Shots.Scooter"))); }});
        Shots.Add({.3f, TEXT("scooter_1_mount"), Front, Body, Nothing});
        Shots.Add({1.5f, TEXT("scooter_2_idle"), Front, Body, Nothing});
        Shots.Add({.3f, TEXT("scooter_3_back"), Back, Body, [this] { Key(EKeys::W, true); Key(EKeys::LeftShift, true); }});
        Shots.Add({1.6f, TEXT("scooter_4_ride"), Left, Body, [this] { Key(EKeys::D, true); }});
        Shots.Add({.45f, TEXT("scooter_5_turn"), Front, Body, [this] { Key(EKeys::D, false); Build(5); }});
        const FVector Aside(-120, -430, 210), Low(40, 0, 80);
        Shots.Add({-1, nullptr, Aside, Low, [this] { for (const FKey& K : {EKeys::W, EKeys::LeftShift}) Key(K, false); }});
        Shots.Add({.12f, TEXT("scooter_6_hit"), Aside, Low, Nothing});
        Shots.Add({.22f, TEXT("scooter_7_bounce"), Aside, Low, Nothing});
        Shots.Add({.5f, TEXT("scooter_8_falls"), Aside, Low, Nothing});
        Shots.Add({4.5f, nullptr, Aside, Low, [this] { if (Wall.IsValid()) Wall->Destroy(); UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld())->UnregisterCellObject(TEXT("Shots.Scooter")); }});
        Shots.Add({.5f, nullptr, Left, Body, [Put] { Put(TEXT("Shots.Horse"), AObolonHorseCharacter::StaticClass(), 1.9); }});
        const FVector Near(120, -420, 230), Nose(420, -260, 240), Tail(-380, -300, 280);
        Shots.Add({4, nullptr, Near, Rider, [this] { Me()->Mount->TryMount(Find(TEXT("Shots.Horse"))); }});
        Shots.Add({.36f, TEXT("horse_1_stirrup"), Tail, Rider, Nothing});
        Shots.Add({.28f, TEXT("horse_2_swing"), Tail, Rider, Nothing});
        Shots.Add({.24f, TEXT("horse_3_over"), Tail, Rider, Nothing});
        const FVector Head(330, -190, 215), Bridle(70, 0, 180);
        Shots.Add({1.2f, TEXT("horse_4_bridle"), Head, Bridle, Nothing});
        Shots.Add({.3f, TEXT("horse_4_reins"), FVector(-60, -190, 300), FVector(60, 0, 170), Nothing});
        Shots.Add({1.5f, TEXT("horse_4_idle"), Near, Rider, Nothing});
        Shots.Add({.3f, TEXT("horse_5_front"), Nose, Rider, [this] { Key(EKeys::W, true); Key(EKeys::LeftShift, true); }});
        Shots.Add({.15f, nullptr, Near, Rider, [this] { Key(EKeys::LeftShift, false); }});
        Shots.Add({1.6f, TEXT("horse_6_trot"), Near, Rider, [this] { Key(EKeys::LeftShift, true); }});
        Shots.Add({.15f, nullptr, Near, Rider, [this] { Key(EKeys::LeftShift, false); }});
        Shots.Add({1.9f, TEXT("horse_7_gallop"), Near, Rider, Nothing});
        Shots.Add({.2f, TEXT("horse_8_gallop"), Nose, Rider, [this] { Key(EKeys::SpaceBar, true); }});
        Shots.Add({.3f, TEXT("horse_9_jump"), Near, Rider, [this] { Key(EKeys::SpaceBar, false); }});
        Shots.Add({1.1f, nullptr, Near, Rider, [this] { Build(19); }});
        const FVector Side(-60, -560, 240), Scene(70, 0, 100);
        Shots.Add({-1, nullptr, Side, Scene, Nothing});
        static const TCHAR* Names[] = {TEXT("horse_a_hit"), TEXT("horse_b_wall"), TEXT("horse_c_bounce"), TEXT("horse_d_falls"), TEXT("horse_e_down"), TEXT("horse_f_lies"), TEXT("horse_g_rises"), TEXT("horse_h_stands")};
        static const float Waits[] = {.08f, .14f, .16f, .25f, .45f, .8f, .9f, 2.4f};
        for (int32 I = 0; I < 8; ++I) Shots.Add({Waits[I], Names[I], Side, Scene, [this, I] { if (I == 0) Key(EKeys::W, false); }});
        Shots.Add({1.5f, TEXT("horse_i_nose"), Side, Scene, Nothing});
        Shots.Add({.3f, nullptr, Side, Scene, Nothing});
    }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        if (!bReady)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 6 || (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())) return;
            if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
            Dir = FPaths::ProjectSavedDir() / TEXT("RiderShots");
            Cam = W->SpawnActor<ACameraActor>();
            Cam->GetCameraComponent()->bConstrainAspectRatio = false;
            Cam->GetCameraComponent()->SetFieldOfView(62);
            Plan();
            bReady = true;
        }
        if (!Shots.IsValidIndex(At) || !Me()) { bDone = true; FPlatformMisc::RequestExit(false); return; }
        if (Next) { const TFunction<void()> Now = MoveTemp(Next); Next = nullptr; Now(); } // после снимка прошлого шага: он снимается в конце кадра
        const FShot& S = Shots[At];
        const bool bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
        if (!bCompiling) Clock += Dt;
        // Камера держится транспорта, на котором едет или рядом с которым лежит игрок.
        AActor* Ride = Find(TEXT("Shots.Horse"));
        if (!Ride) Ride = Find(TEXT("Shots.Scooter"));
        if (const IObolonMountable* M = Cast<IObolonMountable>(Ride))
        {
            const FTransform Base(FRotator(0, Ride->GetActorRotation().Yaw, 0), M->GetSeat()->GetGround() + Ride->GetVelocity() * Dt);
            const FVector Eye = Base.TransformPosition(S.Eye), Look = Base.TransformPosition(S.Look);
            Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
            PC->SetViewTarget(Cam.Get());
        }
        if (S.Wait < 0 ? Me()->Mount->IsMounted() && Clock < 8 : Clock < S.Wait) return;
        if (S.Name) FScreenshotRequest::RequestScreenshot(Dir / S.Name + TEXT(".png"), false, false);
        Clock = 0;
        Next = S.Then;
        ++At;
    }
};
FObolonRiderShots GObolonRiderShots;
}
