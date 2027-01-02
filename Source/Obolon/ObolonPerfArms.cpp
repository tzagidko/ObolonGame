// Замер боя: одна и та же улица, потом стрельба, круговое меню, взрывы, оружейная, двор с охраной, уход и возврат.
//   -ObolonPerfArms=<файл>   csv: сцена, кадров, кадр, GPU, игровой и рендер-поток, вызовы отрисовки, долгие кадры, память
// Обычная езда и сравнение с прежней сборкой — ObolonPerf.cpp. Описание: Docs/Tests/CombatTests.md.
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMemory.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Obolon.h"
#include "ObolonArmory.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGuard.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonVan.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonWeaponWheel.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UObject/UObjectIterator.h"

namespace
{
struct FObolonPerfArms : public FTickableGameObject
{
    /** Begin — один раз, Every — каждый кадр. Кадры считаются после Settle секунд, Take секунд подряд. */
    struct FScene { FString Name; float Settle = 1.5f, Take = 5; TFunction<void()> Begin = [] {}; TFunction<void(float)> Every = [](float) {}; };
    TArray<FScene> Scenes;
    TArray<FString> Out;
    TArray<float> Frame, Gpu, Game, Draw, Calls;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    FString File;
    int32 At = -1;
    double Since = 0, ReadyAt = 0;
    float Longest = 0, Beat = 0;
    bool bPlaced = false, bDone = false, bHeld = false;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonPerfArms, STATGROUP_Tickables); }
    virtual bool IsTickable() const override
    {
        static const bool bOn = FCString::Strifind(FCommandLine::Get(), TEXT("-ObolonPerfArms=")) != nullptr;
        return bOn && !bDone;
    }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }
    static float Of(TArray<float>& A, double Q) { if (A.IsEmpty()) return 0; A.Sort(); return A[FMath::Clamp(FMath::CeilToInt32(Q * A.Num()) - 1, 0, A.Num() - 1)]; }

    void Hold(const TCHAR* Id) const
    {
        UObolonArsenal* A = Me()->Arsenal;
        AObolonPlayer::Get(Me())->Inventory->bUnlimited = true; // меряется скорость, а не вместимость
        TArray<FGuid> All;
        for (const FObolonSlot& S : A->GetSlots()) All.Add(S.Item.InstanceID);
        FObolonWeaponInstance Old;
        for (const FGuid& G : All) A->TakeInstance(G, Old);
        UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(Id));
        A->AddInstance(FObolonWeaponInstance::Make(W, 100), true);
        AObolonPlayer::Get(Me())->Inventory->AddRounds(W->AmmoType, 200, 200);
    }
    /** Очередь без остановки: пустой магазин перезаряжается, как у игрока. */
    void Fire(bool bAuto, float Dt)
    {
        UObolonArsenal* A = Me()->Arsenal;
        if (A->GetAmmo() <= 0 || A->IsReloading())
        {
            if (bHeld) { Key(EKeys::LeftMouseButton, false); bHeld = false; }
            if (!A->IsReloading()) { Key(EKeys::R, true); Key(EKeys::R, false); }
            return;
        }
        if ((Beat += Dt) < (bAuto ? .05f : .12f)) return;
        Beat = 0;
        if (bAuto && bHeld) return;
        bHeld = !bHeld;
        Key(EKeys::LeftMouseButton, bHeld);
    }
    void Release() { for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::W}) Key(K, false); bHeld = false; Beat = 0; }

    /** Все места всех стоек заняты: оружие по категориям, манекены — бронёй. */
    int32 FillRacks() const
    {
        static const TCHAR* Ids[] = {TEXT("AK47"), TEXT("VulkanM"), TEXT("Saiga"), TEXT("SawedOff"), TEXT("Hopak"), TEXT("Kar98k"), TEXT("Makarov"), TEXT("Beretta"), TEXT("Revolver"), TEXT("C96"), TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife")};
        UObolonGearLibrary* Lib = UObolonGearLibrary::Get();
        int32 N = 0, Next = 0;
        for (TActorIterator<AObolonWeaponRack> It(GetTickableGameObjectWorld()); It; ++It)
            for (int32 I = 0; I < It->GetSlots().Num(); ++I)
            {
                if (!It->GetSlots()[I].IsOccupied() && !It->GetSlots()[I].bGear)
                    for (int32 K = 0; K < int32(UE_ARRAY_COUNT(Ids)); ++K)
                    {
                        const FObolonWeaponInstance Item = FObolonWeaponInstance::Make(Lib->FindWeapon(Ids[(Next + K) % UE_ARRAY_COUNT(Ids)]), 90);
                        if (!It->Fits(I, Item)) continue;
                        Me()->Arsenal->AddInstance(Item, false);
                        FObolonWeaponInstance Back;
                        if (!It->Put(I, Item.InstanceID, Me())) Me()->Arsenal->TakeInstance(Item.InstanceID, Back);
                        ++Next;
                        break;
                    }
                N += It->GetSlots()[I].IsOccupied();
            }
        return N;
    }
    FString Racks() const
    {
        int32 N = 0, All = 0;
        for (TActorIterator<AObolonWeaponRack> It(GetTickableGameObjectWorld()); It; ++It) for (const FObolonWeaponRackSlot& S : It->GetSlots()) { ++All; N += S.IsOccupied(); }
        return FString::Printf(TEXT("%d of %d places"), N, All);
    }

    void Plan()
    {
        auto Street = [this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0], 180); };
        auto Room = [this] { City->PlaceAt(Me(), FVector(-5230, 4520, 647), FRotator(0, 0, 0)); };
        auto Yard = [this] { City->PlaceOnFoot(Me(), FVector2D(101, 24), 0); };
        // Прогрев: всё, что стреляет, взрывается и открывается, один раз — без замера.
        Scenes.Add({TEXT("warm_rifle"), 1, 4, [this, Street] { Street(); Hold(TEXT("AK47")); }, [this](float Dt) { Fire(true, Dt); }});
        Scenes.Add({TEXT("warm_shotgun"), 1, 3, [this] { Hold(TEXT("Saiga")); }, [this](float Dt) { Fire(false, Dt); }});
        Scenes.Add({TEXT("warm_blast"), 0, 4, [this] { Boom(); }});
        Scenes.Add({TEXT("warm_wheel"), 0, 2, [this] { Me()->Wheel->Open(); }});
        Scenes.Add({TEXT("street_stand"), 2, 6, [this, Street] { Me()->Wheel->Close(false); Street(); Hold(TEXT("AK47")); }});
        Scenes.Add({TEXT("street_run"), 1, 6, [this] { Key(EKeys::W, true); }});
        Scenes.Add({TEXT("rifle_fire"), 1.5f, 8, Street, [this](float Dt) { Fire(true, Dt); }});
        Scenes.Add({TEXT("shotgun_fire"), 1.5f, 8, [this] { Hold(TEXT("Saiga")); }, [this](float Dt) { Fire(false, Dt); }});
        Scenes.Add({TEXT("blasts"), 0, 8, [this] { Beat = 2; }, [this](float Dt) { if ((Beat += Dt) > 2) { Beat = 0; Boom(); } }});
        Scenes.Add({TEXT("wheel_open"), .5f, 5, [this]
        {
            for (const TCHAR* Id : {TEXT("AK47"), TEXT("SawedOff"), TEXT("Kar98k"), TEXT("Makarov"), TEXT("Beretta"), TEXT("ArmyKnife")}) Me()->Arsenal->AddInstance(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(FName(Id)), 80), false);
            Me()->Wheel->Open();
        }});
        // Осмотр оружия у лица.
        Scenes.Add({TEXT("inspect"), 1.5f, 8, [this] { Me()->Wheel->Close(false); Hold(TEXT("AK47")); }, [this](float) { if (!Me()->GetInspect().IsOn()) Me()->ObolonInspect(); }});
        Scenes.Add({TEXT("armory_start"), 2, 5, [this, Room] { Me()->Wheel->Close(false); Room(); }});
        Scenes.Add({TEXT("armory_full"), 2, 5, [this] { FillRacks(); }});
        // Два магазина «Сайги» подряд в стену комнаты.
        Scenes.Add({TEXT("wall_fire"), 1, 10, [this] { Hold(TEXT("Saiga")); }, [this](float Dt) { Fire(false, Dt); }});
        Scenes.Add({TEXT("yard_patrol"), 4, 6, [this, Yard] { Hold(TEXT("AK47")); Yard(); }});
        Scenes.Add({TEXT("yard_fight"), 2, 10, [this]
        {
            for (TActorIterator<AObolonGuard> It(GetTickableGameObjectWorld()); It; ++It)
            {
                FObolonStrike S;
                S.Damage = 1;
                S.Bleed = 0;
                S.Direction = (It->GetActorLocation() - Me()->GetActorLocation()).GetSafeNormal();
                ObolonCombat::Deliver(*It, S, Me());
            }
        }, [this](float Dt) { FObolonStatsState S = Me()->Stats->GetState(); S.Health = S.MaxHealth; Me()->Stats->SetState(S); Fire(true, Dt); }});
        // Ячейки двора и рынка выгружаются и строятся снова.
        Scenes.Add({TEXT("far_away"), 2, 4, [this] { City->PlaceOnFoot(Me(), City->GetPlaces()[4], 0); }});
        Scenes.Add({TEXT("yard_again"), 4, 6, Yard});
        Scenes.Add({TEXT("street_again"), 2, 6, [this, Street] { Street(); }});
        // За рулём «Буханки»: стоит с заведённым мотором, едет, то же из салона.
        Scenes.Add({TEXT("van_idle"), 3, 5, [this]
        {
            City->PlaceOnFoot(Me(), City->GetPlaces()[0], -89);
            City->GetCar()->SetAt(City->GetStops()[0], -89);
            Me()->Mount->Restore(City->GetCar());
        }});
        Scenes.Add({TEXT("van_drive"), 1, 5, [] {}, [this](float) { Key(EKeys::W, true); }});
        Scenes.Add({TEXT("van_cab"), 2, 4, [this] { Key(EKeys::C, true); Key(EKeys::C, false); }});
    }
    void Boom() const { AObolonFx::Get(Me())->Blast(Me()->GetActorLocation() + Me()->GetActorForwardVector() * 900 - FVector(0, 0, 85), 500); }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        const double Now = FPlatformTime::Seconds();
        const float Ms = float(FApp::GetDeltaTime() * 1000);
        const bool bBusy = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
        if (At < 0)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || !City->IsEnvironmentReady() || W->GetTimeSeconds() < 5 || bBusy) return;
            FParse::Value(FCommandLine::Get(), TEXT("ObolonPerfArms="), File);
            City->SetHours(12);
            Plan();
            Out.Add(TEXT("scene,frames,frame_median_ms,frame_p95_ms,frame_max_ms,gpu_median_ms,game_median_ms,game_p95_ms,render_median_ms,draw_calls_median,frames_over_16ms,frames_over_33ms,ready_s,longest_after_jump_ms,used_mb,note"));
            Next(Now);
            return;
        }
        if (!Me()) { Finish(); return; }
        FScene& S = Scenes[At];
        if (!bPlaced)
        {
            if (Now - Since > .001) Longest = FMath::Max(Longest, Ms);
            if (City->IsHolding() || !City->IsEnvironmentReady() || bBusy) { if (Now - Since < 60) return; }
            bPlaced = true;
            ReadyAt = Now;
        }
        S.Every(Dt);
        if (Now - ReadyAt < S.Settle) { Longest = FMath::Max(Longest, Ms); return; }
        Frame.Add(Ms);
        Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
        Game.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
        Draw.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
        Calls.Add(GNumDrawCallsRHI[0]);
        if (Now - ReadyAt < S.Settle + S.Take) return;
        int32 Over16 = 0, Over33 = 0;
        for (float F : Frame) { Over16 += F > 16.7f; Over33 += F > 33.3f; }
        FString Note;
        if (S.Name.StartsWith(TEXT("armory"))) Note = Racks();
        if (S.Name.StartsWith(TEXT("yard"))) { int32 N = 0, Hot = 0; for (TActorIterator<AObolonGuard> It(W); It; ++It) { N += It->IsAwake(); const AObolonGuardBrain* B = Cast<AObolonGuardBrain>(It->GetController()); Hot += B && B->GetMode() == EObolonGuardMode::Fight; } Note = FString::Printf(TEXT("guards awake %d fighting %d"), N, Hot); }
        if (S.Name.EndsWith(TEXT("fire"))) Note = FString::Printf(TEXT("ammo left %d"), Me()->Arsenal->GetAmmo());
        const int32 N = Frame.Num();
        Out.Add(FString::Printf(TEXT("%s,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.0f,%d,%d,%.2f,%.0f,%.0f,%s"), *S.Name, N, Of(Frame, .5), Of(Frame, .95), Of(Frame, 1), Of(Gpu, .5), Of(Game, .5), Of(Game, .95), Of(Draw, .5), Of(Calls, .5),
            Over16, Over33, ReadyAt - Since, Longest, FPlatformMemory::GetStats().UsedPhysical / 1048576., *Note));
        Release();
        Next(Now);
    }
    void Next(double Now)
    {
        Frame.Reset(); Gpu.Reset(); Game.Reset(); Draw.Reset(); Calls.Reset();
        if (!Scenes.IsValidIndex(++At)) { Finish(); return; }
        bPlaced = false;
        Longest = 0;
        Since = Now;
        Scenes[At].Begin();
    }
    void Finish()
    {
        const FPlatformMemoryStats M = FPlatformMemory::GetStats();
        Out.Add(FString::Printf(TEXT("# peak memory %.0f MB, used %.0f MB, scenes %d"), M.PeakUsedPhysical / 1048576., M.UsedPhysical / 1048576., At));
        FFileHelper::SaveStringArrayToFile(Out, *File);
        bDone = true;
        FPlatformMisc::RequestExit(false);
    }
};
FObolonPerfArms GObolonPerfArms;
}
