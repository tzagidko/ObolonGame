// Проверка помещений обычным персонажем: он сам ходит (W, Shift), нажимает E, F6, F7. Ни полёта, ни отключённых коллизий.
// Ключ -ObolonRooms=<сценарий> (Tools\Interiors\Check.ps1), отчёт: -RoomsOut=<файл>. Сценарии пишет Tools/Interiors/route.py.
// Строки сценария, метры и имена через пробел:
//   start x y z yaw            поставить на пол; только в начале или после restart
//   step текст                 заголовок части в отчёте
//   go x y z                   дойти прямо; z — высота пола в этой точке. run / walk — бег или шаг дальше
//   use ID                     повернуться, проверить, что объект под прицелом, нажать E и дождаться конца движения
//   is ID Состояние            дверь: Open, Locked… контейнер: Open, Empty… предмет: Taken
//   give Предмет               положить в сумку, если его там нет (только для сплошной проверки, sweep.py); empty — пустая сумка
//   has Предмет n | found ID | room ID Состояние | cell i j 0/1
//   save | load                F6, F7
//   wait с | jump | look yaw pitch | shot имя yaw pitch | torch
#include "CoreMinimal.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonInterior.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonRooms : public FTickableGameObject
{
    TArray<TArray<FString>> Script;
    TArray<FString> Report;
    FString OutFile, Title;
    int32 At = -1, Fails = 0, Phase = 0, Steps = 0, Hitches = 0;
    bool bReady = false, bDone = false, bRun = false, bStepBad = false;
    float Clock = 0, Stuck = 0, Total = 0, StepTime = 0, Walked = 0;
    double Best = 0, MaxRise = 0, WorstMs = 0, Calm = 0;
    TArray<float> Frame, Gpu, Calls; // замер по частям сценария: только в окне (-Render)
    FVector LastL = FVector::ZeroVector;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;

    static bool Asked() { static const bool b = FString(FCommandLine::Get()).Contains(TEXT("-ObolonRooms=")); return b; }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonRooms, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { return !bDone && Asked(); }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    void Key(FKey K, bool bDown) { if (PC.IsValid()) PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0.)); }
    double Feet() const { return Me()->GetActorLocation().Z - Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
    FString Here() const { const FVector L = Me()->GetActorLocation() / 100; return FString::Printf(TEXT("(%.2f, %.2f, %.2f)"), L.X, L.Y, Feet() / 100); }

    void EndStep()
    {
        if (Title.IsEmpty()) return;
        ++Steps;
        Report.Add(FString::Printf(TEXT("%s%s: %.0f с, пройдено %.0f м, наибольший рывок по высоте %.0f см"), bStepBad ? TEXT("FAIL  ") : TEXT("OK    "), *Title, StepTime, Walked, MaxRise));
        if (Frame.Num() > 30)
        {
            auto Part = [](TArray<float>& A, float Q) { A.Sort(); return A[FMath::Min(A.Num() - 1, int32(A.Num() * Q))]; };
            int32 Long = 0;
            for (const float F : Frame) Long += F > 33;
            Report.Add(FString::Printf(TEXT("ЗАМЕР кадров %d; кадр, мс: медиана %.2f, 95%% %.2f, наибольший %.2f, дольше 33 мс: %d; GPU %.2f; вызовов отрисовки %.0f; память %.0f МБ"),
                Frame.Num(), Part(Frame, .5f), Part(Frame, .95f), Part(Frame, 1), Long, Part(Gpu, .5f), Part(Calls, .5f), FPlatformMemory::GetStats().UsedPhysical / 1048576.));
        }
        Frame.Reset(); Gpu.Reset(); Calls.Reset();
        Title.Reset(); bStepBad = false; StepTime = Walked = 0; MaxRise = 0;
    }
    void Bad(const FString& Why) { ++Fails; bStepBad = true; Report.Add(FString::Printf(TEXT("      ! строка %d «%s»: %s, персонаж в %s"), At + 1, *FString::Join(Script[At], TEXT(" ")), *Why, *Here())); }
    void Next() { ++At; Clock = 0; Phase = 0; Stuck = 0; Best = MAX_dbl; Key(EKeys::W, false); Key(EKeys::E, false); }
    /** Дальше идти некуда: продолжить со следующего места, куда персонажа ставит сам сценарий. */
    void Skip()
    {
        for (int32 I = At + 1; I < Script.Num(); ++I)
            if (Script[I][0] == TEXT("start"))
            {
                Next();
                At = I > 0 && Script[I - 1][0] == TEXT("step") ? I - 1 : I;
                return;
            }
        Finish();
    }
    void Finish()
    {
        EndStep();
        Report.Add(FString::Printf(TEXT("ИТОГ  ошибок %d, частей %d, время в игре %.0f с, самый долгий кадр %.1f мс, кадров дольше 33 мс: %d"), Fails, Steps, Total, WorstMs, Hitches));
        FFileHelper::SaveStringArrayToFile(Report, *OutFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        bDone = true;
        FPlatformMisc::RequestExit(false);
    }

    /** Прицел на объект: середина его видимых размеров, а у открытой двери — сама створка. */
    static FVector Aim(const AActor* A) { FVector C, E; A->GetActorBounds(true, C, E, false); return E.IsNearlyZero() ? A->GetActorLocation() + FVector(0, 0, 100) : C; }
    FString StateOf(FName Id) const
    {
        auto* Registry = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld());
        if (const AActor* A = Registry->GetCellObjectActor(Id))
        {
            if (const auto* D = Cast<AObolonDoor>(A)) return StaticEnum<EObolonDoorState>()->GetNameStringByValue(int64(D->GetState()));
            if (const auto* C = Cast<AObolonLootContainer>(A)) return StaticEnum<EObolonContainerState>()->GetNameStringByValue(int64(C->GetState()));
            if (const auto* W = Cast<AObolonSwitch>(A)) return W->IsOn() ? TEXT("On") : TEXT("Off");
            return TEXT("Here");
        }
        const FObolonCellObjectState* S = Registry->PeekState(Id);
        return S && S->bRemoved ? TEXT("Taken") : TEXT("Absent");
    }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        Clock += Dt;
        if (!bReady)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 3) return;
            FString File;
            TArray<FString> Rows;
            FParse::Value(FCommandLine::Get(), TEXT("ObolonRooms="), File);
            FParse::Value(FCommandLine::Get(), TEXT("RoomsOut="), OutFile);
            if (OutFile.IsEmpty() || !FFileHelper::LoadFileToStringArray(Rows, *File)) { UE_LOG(LogTemp, Error, TEXT("ObolonRooms: no script or no -RoomsOut")); bDone = true; FPlatformMisc::RequestExit(false); return; }
            for (const FString& R : Rows) { TArray<FString> P; R.ParseIntoArrayWS(P); if (P.Num() && !P[0].StartsWith(TEXT("#"))) Script.Add(P); }
            bReady = true;
            LastL = Me()->GetActorLocation();
            Next();
            return;
        }
        Total += Dt; StepTime += Dt;
        const double Ms = FApp::GetDeltaTime() * 1000;
        if (Total > 3 && !City->IsHolding()) { WorstMs = FMath::Max(WorstMs, Ms); Hitches += Ms > 33; }
        if (!Me()) return;
        if (!Script.IsValidIndex(At)) { Finish(); return; }
        const TArray<FString>& P = Script[At];
        const FString& Do = P[0];
        Calm = Do == TEXT("shot") || Do == TEXT("start") || Do == TEXT("load") || City->IsHolding() ? 0 : Calm + Dt; // снимок сам держит кадр
        if (Calm > .7 && FApp::CanEverRender()) { Frame.Add(Ms); Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))); Calls.Add(GNumDrawCallsRHI[0]); }
        auto Num = [&P](int32 I) { return P.IsValidIndex(I) ? FCString::Atod(*P[I]) : 0.; };
        AObolonCharacter* Who = Me();
        const FVector L = Who->GetActorLocation();
        auto* Rooms = UObolonInteriorSubsystem::Get(W);
        auto* Registry = UObolonWorldRegistrySubsystem::Get(W);
        const AObolonPlayer* Player = AObolonPlayer::Get(W);
        if (Do != TEXT("start") && Do != TEXT("load") && FVector::Dist2D(L, LastL) < 60) { Walked += FVector::Dist2D(L, LastL) / 100; if (Who->GetCharacterMovement()->IsMovingOnGround()) MaxRise = FMath::Max(MaxRise, FMath::Abs(L.Z - LastL.Z)); }
        LastL = L;

        if (Do == TEXT("step")) { EndStep(); TArray<FString> T = P; T.RemoveAt(0); Title = FString::Join(T, TEXT(" ")); Next(); }
        else if (Do == TEXT("run")) { bRun = true; Next(); }
        else if (Do == TEXT("walk")) { bRun = false; Next(); }
        else if (Do == TEXT("start"))
        {
            if (Phase == 0) { City->PlaceAt(Who, FVector(Num(1), Num(2), Num(3)) * 100, FRotator(0, Num(4), 0)); Phase = 1; Clock = 0; return; }
            if (Clock > 25) { Bad(TEXT("место старта не загрузилось")); Skip(); return; }
            if (Clock < .6f || City->IsHolding() || !Who->GetCharacterMovement()->IsMovingOnGround()) return;
            if (FVector::Dist2D(L, FVector(Num(1), Num(2), 0) * 100) > 150) Bad(TEXT("персонаж поставлен в другое место"));
            Next();
        }
        else if (Do == TEXT("go"))
        {
            const FVector To = FVector(Num(1), Num(2), Num(3)) * 100;
            const FVector2D Dir = FVector2D(To - L);
            const double Left = Dir.Size();
            if (Left < (bRun ? 45 : 22))
            {
                if (Who->GetCharacterMovement()->IsFalling() && Clock < 6) return; // спрыгнул: судить о высоте после приземления
                if (const double Off = FMath::Abs(Feet() - To.Z); Off > 42) { Bad(FString::Printf(TEXT("пол на %.0f см не там, где должен"), Feet() - To.Z)); if (Off > 150) { Skip(); return; } }
                Key(EKeys::LeftShift, false);
                Next();
                return;
            }
            PC->SetControlRotation(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), 0));
            Key(EKeys::W, true);
            if (bRun) Key(EKeys::LeftShift, true);
            if (Left < Best - 2) { Best = Left; Stuck = 0; } else Stuck += Dt;
            if (Stuck > 2.2f && !City->IsHolding())
            {
                FHitResult Hit;
                FCollisionQueryParams Q(TEXT("ObolonRooms"), false, Who);
                W->SweepSingleByChannel(Hit, L, L + FVector(Dir.GetSafeNormal() * 60, 0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30, 70), Q);
                const auto* Inst = Cast<UStaticMeshComponent>(Hit.GetComponent());
                Bad(FString::Printf(TEXT("застрял, осталось %.1f м, мешает %s %s"), Left / 100, *GetNameSafe(Hit.GetActor()), Inst ? *GetNameSafe(Inst->GetStaticMesh()) : *GetNameSafe(Hit.GetComponent())));
                Skip();
            }
        }
        else if (Do == TEXT("use"))
        {
            const FName Id(*P[1]);
            AActor* A = Registry->GetCellObjectActor(Id);
            if (Phase == 0)
            {
                if (!A) { if (Clock > 8) { Bad(TEXT("объекта нет")); Next(); } return; }
                // Прицел: середина, затем точки вокруг неё — как водит мышью игрок.
                const FVector Eye = Who->Camera->GetComponentLocation();
                FVector C, E;
                A->GetActorBounds(true, C, E, false);
                const int32 Try = int32(Clock / .05f);
                FVector To = Aim(A);
                if (Try > 0) To += FVector(FMath::Sin(Try * 2.4f) * E.X, FMath::Cos(Try * 2.4f) * E.Y, FMath::Sin(Try * 1.1f) * E.Z) * FMath::Min(.85f, Try * .06f);
                PC->SetControlRotation((To - Eye).Rotation());
                if (Who->FindUsable() != A)
                {
                    if (Clock > 2.5f) { FHitResult Hit; FCollisionQueryParams Q(TEXT("ObolonRooms"), false, Who); W->LineTraceSingleByChannel(Hit, Eye, Aim(A), ECC_Visibility, Q); Bad(FString::Printf(TEXT("не попадает под прицел: до него %.1f м, на луче %s"), FVector::Dist(Eye, Aim(A)) / 100, *GetNameSafe(Hit.GetActor()))); Next(); }
                    return;
                }
                Key(EKeys::E, true);
                Phase = 1; Clock = 0;
                return;
            }
            if (Clock > .06f) Key(EKeys::E, false);
            if (Clock < .35f) return;
            if (Clock > 14) { Bad(TEXT("действие не закончилось")); Next(); return; }
            if (const auto* D = Cast<AObolonDoor>(A); D && (D->GetState() == EObolonDoorState::Opening || D->GetState() == EObolonDoorState::Closing)) return;
            if (const auto* D = Cast<AObolonDoor>(A)) { const auto* In = Registry->FindObject(Id); if (const FString* Way = In ? In->Params.Find(TEXT("Entrance")) : nullptr) if (const auto* Gate = Rooms->FindEntrance(FName(**Way)); Gate && Gate->IsBusy()) return; }
            if (const auto* Gate = Cast<AObolonInteriorEntrance>(A); Gate && (Gate->IsBusy() || Clock < 1.2f)) return;
            Next();
        }
        else if (Do == TEXT("is")) { const FString S = StateOf(FName(*P[1])); if (S != P[2]) Bad(TEXT("на самом деле ") + S); Next(); }
        else if (Do == TEXT("has")) { const int32 N = Player ? Player->Inventory->Has(FName(*P[1])) : 0; if (N < int32(Num(2))) Bad(FString::Printf(TEXT("в инвентаре %d"), N)); Next(); }
        else if (Do == TEXT("give")) { if (auto* Mine = AObolonPlayer::Get(W)) if (!Mine->Inventory->Has(FName(*P[1]))) Mine->Inventory->Add(FName(*P[1]), 1); Next(); } // ключ для сплошной проверки замков
        else if (Do == TEXT("empty")) { if (auto* Mine = AObolonPlayer::Get(W)) Mine->Inventory->SetItems({}); Next(); }
        else if (Do == TEXT("found")) { if (!Player || !Player->Discovery->Knows(FName(*P[1]))) Bad(TEXT("место не открыто")); Next(); }
        else if (Do == TEXT("room"))
        {
            const FString S = StaticEnum<EObolonInteriorState>()->GetNameStringByValue(int64(Rooms->GetState(FName(*P[1]))));
            if (S == P[2]) Next(); else if (Clock > (P[2] == TEXT("Unloaded") ? 25 : 8)) { Bad(TEXT("на самом деле ") + S); Next(); }
        }
        else if (Do == TEXT("cell")) { const bool b = Registry->IsCellLoaded(FIntPoint(int32(Num(1)), int32(Num(2)))); if (b == (Num(3) > 0)) Next(); else if (Clock > 12) { Bad(b ? TEXT("загружена") : TEXT("не загружена")); Next(); } }
        else if (Do == TEXT("save") || Do == TEXT("load"))
        {
            if (Phase == 0) { Key(Do == TEXT("save") ? EKeys::F6 : EKeys::F7, true); Phase = 1; Clock = 0; return; }
            Key(Do == TEXT("save") ? EKeys::F6 : EKeys::F7, false);
            if (Clock < 1 || City->IsHolding()) { if (Clock > 25) { Bad(TEXT("не закончилось")); Next(); } return; }
            Next();
        }
        else if (Do == TEXT("wait")) { if (Clock > Num(1)) Next(); }
        else if (Do == TEXT("jump")) { if (Phase == 0) { Key(EKeys::SpaceBar, true); Phase = 1; } else if (Clock > .2f) { Key(EKeys::SpaceBar, false); if (Clock > 1) Next(); } }
        else if (Do == TEXT("torch")) { if (Phase == 0) { Key(EKeys::F, true); Phase = 1; } else { Key(EKeys::F, false); if (Clock > .3f) Next(); } }
        else if (Do == TEXT("look")) { PC->SetControlRotation(FRotator(Num(2), Num(1), 0)); if (Clock > .3f) Next(); }
        else if (Do == TEXT("shot"))
        {
            FString Dir;
            if (!FApp::CanEverRender() || !FParse::Value(FCommandLine::Get(), TEXT("RoomsShots="), Dir)) { Next(); return; }
            if (P.Num() > 3) PC->SetControlRotation(FRotator(Num(3), Num(2), 0));
            if (Phase == 0 && Clock > 1.6f && !(GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) && Rooms->IsQuiet()) { FScreenshotRequest::RequestScreenshot(Dir / P[1] + TEXT(".png"), true, false); Phase = 1; Clock = 0; }
            else if (Phase == 1 && Clock > .4f) Next();
        }
        else { Bad(TEXT("нет такой команды")); Next(); }
    }
};
FObolonRooms GObolonRooms;
}
