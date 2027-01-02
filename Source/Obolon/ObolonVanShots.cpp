// Снимки «Буханки»: снаружи, посадка по фазам, вид из салона. Работает только с ключом -ObolonVanShots (см. Tools\VanShots.ps1).
// Результат: Saved/VanShots/<имя>.png.
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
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
#include "ObolonDriver.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonHome.h"
#include "ObolonMount.h"
#include "ObolonInventory.h"
#include "ObolonMountComponent.h"
#include "ObolonSky.h"
#include "ObolonVan.h"
#include "ObolonVanCare.h"
#include "ObolonVanMove.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonVanShots : public FTickableGameObject
{
    struct FShot { float Wait; FString Name; FVector Eye, Look; TFunction<void()> Do; float Field = 58, Sync = -1, Share = -1, Open = -1; };
    TArray<FShot> Shots;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<ACameraActor> Cam;
    int32 At = 0;
    float Clock = 0;
    bool bReady = false, bDone = false, bBegun = false;
    FString Dir, Only;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonVanShots, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonVanShots")); return bOn && !bDone; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    AObolonVan* Car() const { return City->GetCar(); }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }
    bool Wanted(const TCHAR* Name) const { TArray<FString> L; Only.ParseIntoArray(L, TEXT(",")); return L.IsEmpty() || L.Contains(Name); }

    /** Машина во дворе или на проспекте, герой рядом; всё сначала. */
    void Fresh(bool bYard, float Hours, bool bGear, bool bFar = false)
    {
        for (const FKey& K : {EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::SpaceBar, EKeys::E}) Key(K, false);
        Me()->Mount->Abort();
        const auto& Home = UObolonHomeSettings::Get();
        const FVector2D P = bYard ? Home.CarAt : City->GetStops()[0];
        const float Yaw = bYard ? Home.CarYaw : -89;
        City->SetClock(false);
        City->SetHours(Hours);
        Car()->SetAt(P, Yaw);
        if (Car()->IsCabView()) Car()->SwitchView();
        const FVector2D F(FRotator(0, Yaw, 0).Vector());
        City->PlaceOnFoot(Me(), P + F * .8 + FVector2D(F.Y, -F.X) * (bFar ? -2.6 : 2.6), Yaw + (bFar ? -90 : 90));
        if (bGear)
        {
            TArray<FObolonGearItem> Gear;
            for (const TCHAR* Id : {TEXT("Backpack"), TEXT("Rig")}) if (UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(Id)) Gear.Add(FObolonGearItem::Make(A));
            Me()->Equipment->SetItems(Gear);
        }
    }
    void Rain(bool bOn) { City->GetSky()->Set(bOn ? TEXT("Rain") : TEXT("Fair")); City->SetHours(City->GetHours()); }

    void Board(const TCHAR* Name, float Hours, bool bRight, bool bGear)
    {
        const FString N(Name);
        const double O = bRight ? 1 : -1;
        const FVector Eye(-95, 330 * O, 205), Look(108, 92 * O, 112); // сзади сбоку: открытая дверь не закрывает героя
        Shots.Add({6, TEXT(""), Eye, Look, [this, Hours, bGear, bRight] { Fresh(true, Hours, bGear, bRight); }});
        Shots.Add({.05f, TEXT(""), Eye, Look, [this] { Car()->EnterVehicle(Me()); }});
        // Дальше — по часам самой посадки.
        for (const float T : {.05f, .35f, .6f, .88f, 1.02f, 1.15f, 1.25f, 1.4f, 1.6f, 1.8f, 2.f, 2.2f, 2.6f, 2.95f})
        {
            Shots.Add({0, FString::Printf(TEXT("%s_%03d"), Name, int32(T * 100)), Eye, Look, [] {}, 46, T});
        }
        // Изнутри, с пассажирской стороны.
        Shots.Add({1.8f, N + TEXT("_seat"), FVector(190, 62, 190), FVector(118, -40, 142), [] {}, 74});
        Shots.Add({.1f, TEXT(""), Eye, Look, [this] { Me()->Mount->TryDismount(); }, 46});
        // Высадка.
        for (const float T : {.4f, .8f, 1.1f, 1.4f, 1.8f, 2.2f}) Shots.Add({0, FString::Printf(TEXT("%s_out_%03d"), Name, int32(T * 100)), Eye, Look, [] {}, 46, T});
    }

    /** Машина на проспекте, герой у неё; место в осях машины. */
    void Near(const FObolonVanState& State, const FVector& Spot, float Hours = 13)
    {
        Fresh(false, Hours, true);
        Car()->SetState(State);
        City->PlaceOnFoot(Me(), FVector2D(FTransform(FRotator(0, -89, 0), Car()->GetActorLocation()).TransformPosition(Spot)) / 100, -89);
        auto* Bag = AObolonPlayer::Get(Me())->Inventory.Get();
        for (const TCHAR* Id : {TEXT("Canister"), TEXT("Metal"), TEXT("Tools")}) Bag->Add(Id, 1);
    }
    /** Снимок, когда дело дошло до этой секунды. */
    void Busy(const FString& Name, const FVector& Eye, const FVector& Look, float Field, float Share) { Shots.Add({.02f, Name, Eye, Look, [] {}, Field, -1, Share}); }
    static FObolonVanState State(float Engine, float Body, int32 Dents, float Trunk)
    {
        FObolonVanState S;
        S.Engine = Engine;
        S.Body = Body;
        S.bLeftOut = Body < 30;
        if (Trunk > 0) S.Trunk.Add(TEXT("Metal"), int32(Trunk));
        // Следы со всех сторон: борт водителя, нос, правый борт, корма.
        static const FObolonVanDent Some[] = {
            {FVector(20, -98, 92), FVector(0, -1, 0), 0, 52, 4}, {FVector(238, -42, 88), FVector(1, 0, 0), 4, 66, 8}, {FVector(-120, -98, 104), FVector(0, -1, 0), 5, 70, -6}, {FVector(238, 40, 96), FVector(1, 0, 0), 1, 50, 0},
            {FVector(-30, 98, 90), FVector(0, 1, 0), 2, 54, -5}, {FVector(-150, 98, 110), FVector(0, 1, 0), 6, 72, 10}, {FVector(95, -98, 84), FVector(0, -1, 0), 3, 48, 0}, {FVector(-236, 45, 92), FVector(-1, 0, 0), 7, 62, 0}};
        for (int32 I = 0; I < FMath::Min(Dents, int32(UE_ARRAY_COUNT(Some))); ++I) S.Dents.Add(Some[I]);
        return S;
    }

    void Plan()
    {
        const FVector None(0);
        if (Wanted(TEXT("Worn"))) for (const bool bWreck : {false, true})
        {
            const FString N = bWreck ? TEXT("worn_20") : TEXT("worn_50");
            Shots.Add({6, TEXT(""), FVector(520, -360, 190), FVector(20, -10, 115), [this, bWreck] { Near(State(bWreck ? 20 : 50, bWreck ? 20 : 50, bWreck ? 8 : 4, 0), FVector(-700, 0, 0)); }});
            Shots.Add({.5f, N + TEXT("_front"), FVector(470, -330, 180), FVector(40, -10, 115), [] {}, 46});
            Shots.Add({.4f, N + TEXT("_glass"), FVector(420, -50, 185), FVector(200, -10, 150), [] {}, 40});
            Shots.Add({.4f, N + TEXT("_left"), FVector(-60, -480, 165), FVector(-10, 0, 110), [] {}, 52});
            Shots.Add({.4f, N + TEXT("_right"), FVector(-60, 480, 165), FVector(-10, 0, 110), [] {}, 52});
        }
        if (Wanted(TEXT("Pour")))
        {
            const FVector Side(-215, -270, 190), Front(215, -235, 185), Look(44, -125, 112);
            Shots.Add({6, TEXT(""), Side, Look, [this] { Near(State(100, 100, 0, 0), FVector(-40, -190, 0)); }, 42});
            Shots.Add({.2f, TEXT(""), Side, Look, [this] { Car()->PickAction(Me(), TEXT("Fuel")); }, 42});
            for (const float T : {.05f, .14f, .25f, .6f}) { Busy(FString::Printf(TEXT("pour_side_%02d"), int32(T * 100)), Side, Look, 42, T); Busy(FString::Printf(TEXT("pour_front_%02d"), int32(T * 100)), Front, Look, 42, T + .03f); }
            Busy(TEXT("pour_hands_80"), FVector(-5, -300, 165), FVector(48, -115, 108), 22, .8f);
            Shots.Add({1.1f, TEXT("pour_after"), Side, Look, [] {}, 42});
        }
        if (Wanted(TEXT("Mend")))
        {
            const FVector Side(-60, -215, 150), Front(300, -185, 130), Look(118, -108, 72);
            Shots.Add({6, TEXT(""), Side, Look, [this] { Near(State(45, 45, 3, 0), FVector(-20, -190, 0)); }, 42});
            Shots.Add({.2f, TEXT(""), Side, Look, [this] { Car()->PickAction(Me(), TEXT("Engine")); }, 42});
            for (const float T : {.06f, .3f, .55f}) { Busy(FString::Printf(TEXT("mend_side_%02d"), int32(T * 100)), Side, Look, 42, T); Busy(FString::Printf(TEXT("mend_front_%02d"), int32(T * 100)), Front, Look, 42, T + .03f); }
            Busy(TEXT("mend_hands_75"), FVector(210, -165, 150), FVector(122, -108, 58), 40, .75f);
        }
        if (Wanted(TEXT("Trunk"))) for (const int32 Load : {0, 20, 2000})
        {
            const FString N = FString::Printf(TEXT("trunk_%d"), Load);
            const FVector Eye(-520, -230, 190), Look(-235, 0, 115);
            Shots.Add({6, TEXT(""), Eye, Look, [this, Load] { Near(State(100, 100, 0, Load), FVector(-380, 40, 0)); }, 48});
            Shots.Add({.1f, TEXT(""), Eye, Look, [this] { Car()->Care->Start(Me(), EObolonVanWork::Trunk); }, 48});
            if (!Load) for (const float T : {.3f, .5f, .75f, 1.f, 1.4f, 2.f}) Shots.Add({0, FString::Printf(TEXT("%s_go_%03d"), *N, int32(T * 100)), T < .7f ? FVector(-420, 230, 190) : Eye, Look, [] {}, 48, -1, -1, T});
            Shots.Add({.9f, TEXT(""), Eye, Look, [] {}, 48, -1, -1, 2.6f});
            Shots.Add({.1f, N + TEXT("_open"), Eye, Look, [] {}, 48});
            Shots.Add({.1f, N + TEXT("_inside"), FVector(-330, 45, 205), FVector(-120, 0, 95), [] {}, 60});
            Shots.Add({.1f, N + TEXT("_game"), None, None, [this] { AObolonPlayer::Get(Me())->ClosePanel(); }});
            if (!Load) Shots.Add({.5f, N + TEXT("_shut"), Eye, Look, [] {}, 48});
        }
        if (Wanted(TEXT("Look")))
        {
            Shots.Add({6, TEXT(""), FVector(560, -420, 200), FVector(0, 0, 120), [this] { Fresh(true, 13, false); }});
            Shots.Add({.5f, TEXT("look_front"), FVector(560, -420, 200), FVector(0, 0, 120), [] {}});
            Shots.Add({.5f, TEXT("look_right"), FVector(300, 560, 180), FVector(0, 0, 120), [] {}});
            Shots.Add({.5f, TEXT("look_back"), FVector(-560, 380, 220), FVector(0, 0, 120), [] {}});
            Shots.Add({.5f, TEXT("look_left"), FVector(-120, -620, 170), FVector(0, 0, 120), [] {}});
        }
        if (Wanted(TEXT("Board"))) Board(TEXT("board"), 13, false, true);
        if (Wanted(TEXT("BoardNight"))) Board(TEXT("night"), 23, false, true);
        if (Wanted(TEXT("BoardRight"))) Board(TEXT("right"), 13, true, true);
        if (Wanted(TEXT("Drive")))
        {
            Shots.Add({6, TEXT(""), None, None, [this] { Fresh(false, 13, true); }});
            Shots.Add({.6f, TEXT(""), None, None, [this] { Me()->Mount->Restore(Car()); }});
            Shots.Add({.1f, TEXT("drive_stand"), None, None, [this] { Key(EKeys::W, true); }});
            Shots.Add({9, TEXT("drive_fast"), None, None, [this] { Key(EKeys::D, true); }});
            Shots.Add({.9f, TEXT("drive_turn"), None, None, [this] { Key(EKeys::D, false); Key(EKeys::W, false); Key(EKeys::SpaceBar, true); }});
            Shots.Add({.8f, TEXT("drive_brake"), None, None, [this] { Key(EKeys::SpaceBar, false); }});
        }
        for (const TCHAR* When : {TEXT("Cab"), TEXT("CabNight"), TEXT("CabRain")}) if (Wanted(When))
        {
            const bool bNight = FCString::Strcmp(When, TEXT("CabNight")) == 0, bRain = FCString::Strcmp(When, TEXT("CabRain")) == 0;
            const FString N(When);
            Shots.Add({6, TEXT(""), None, None, [this, bNight, bRain] { Fresh(false, bNight ? 23 : 13, true); Rain(bRain); }});
            Shots.Add({.6f, TEXT(""), None, None, [this] { Me()->Mount->Restore(Car()); }});
            Shots.Add({.6f, TEXT(""), None, None, [this] { Key(EKeys::C, true); }});
            Shots.Add({.1f, TEXT(""), None, None, [this] { Key(EKeys::C, false); Key(EKeys::W, true); }});
            Shots.Add({4, N + TEXT("_ahead"), None, None, [this] { Key(EKeys::D, true); }});
            Shots.Add({.9f, N + TEXT("_steer"), None, None, [this] { Key(EKeys::D, false); Key(EKeys::W, false); Key(EKeys::SpaceBar, true); }});
            Shots.Add({2, TEXT(""), None, None, [this] { Key(EKeys::SpaceBar, false); PC->SetControlRotation(FRotator(-10, Car()->GetYaw() + 75, 0)); }});
            Shots.Add({.3f, N + TEXT("_right"), None, None, [this] { PC->SetControlRotation(FRotator(-10, Car()->GetYaw() - 75, 0)); }});
            Shots.Add({.3f, N + TEXT("_left"), None, None, [this] { PC->SetControlRotation(FRotator(-28, Car()->GetYaw(), 0)); }});
            Shots.Add({.3f, N + TEXT("_down"), None, None, [this, bRain] { if (bRain) Rain(false); }});
        }
    }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        const bool bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
        if (!bReady)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 6 || bCompiling) return;
            FParse::Value(FCommandLine::Get(), TEXT("VanOnly="), Only, false);
            Dir = FPaths::ProjectSavedDir() / TEXT("VanShots");
            if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
            Cam = W->SpawnActor<ACameraActor>();
            Cam->GetCameraComponent()->bConstrainAspectRatio = false;
            Plan();
            GAreScreenMessagesEnabled = false;
            bReady = true;
        }
        if (!Shots.IsValidIndex(At) || !Me()) { bDone = true; FPlatformMisc::RequestExit(false); return; }
        const FShot& S = Shots[At];
        // Камера в осях машины; нули — своя камера игры.
        if (!S.Eye.IsZero())
        {
            const FTransform T(FRotator(0, Car()->GetYaw(), 0), Car()->GetActorLocation());
            const FVector Eye = T.TransformPosition(S.Eye), Look = T.TransformPosition(S.Look);
            Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(S.Field);
            if (PC->GetViewTarget() != Cam.Get()) PC->SetViewTarget(Cam.Get());
        }
        else if (PC->GetViewTarget() == Cam.Get()) PC->SetViewTarget(Me()->Mount->IsOnFoot() ? static_cast<AActor*>(Me()) : Car());
        if (bCompiling && S.Wait > 3) return;
        Clock += Dt;
        if (City->IsHolding() || Clock < S.Wait) return;
        if (S.Sync >= 0 && Clock < 9 && (Me()->Mount->IsOnFoot() || Me()->Mount->GetClock() < S.Sync)) return;
        if (S.Share >= 0 && Clock < 14 && Car()->Care->IsBusy() && Car()->Care->GetShare() < S.Share) return;
        if (S.Open >= 0 && Clock < 14 && Car()->Care->IsBusy() && Car()->Care->GetTime() < S.Open) return;
        // Снимок просится за кадр до срока следующего шага: время посадки не сбивается.
        if (!S.Name.IsEmpty())
        {
            FTransform Head;
            if (const UObolonRiderFigure* Man = Me()->Mount->IsOnFoot() ? nullptr : Me()->Equipment->GetFigure(); Man && Man->FindBone(TEXT("head"), Head))
                UE_LOG(LogTemp, Display, TEXT("Van head %s in the van, hands miss %.1f cm"), *Car()->GetBone(TEXT("Body")).InverseTransformPosition(Head.GetLocation()).ToCompactString(), Man->GetMiss());
            FScreenshotRequest::RequestScreenshot(Dir / (S.Name + TEXT(".png")), false, false);
            UE_LOG(LogTemp, Display, TEXT("Van shot %s"), *S.Name);
        }
        Clock = S.Sync >= 0 || S.Share >= 0 || S.Open >= 0 ? 0 : Clock - S.Wait;
        S.Do();
        ++At;
    }
};
FObolonVanShots GObolonVanShots;
}
