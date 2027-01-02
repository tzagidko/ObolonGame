// Проверка рельефа (этап 4): перенос сохранений, сделанных до него, и посадка транспорта на новую землю.
// Часть проверки города: Tools\MeasureJump.ps1 -City -Only Terrain, отчёт Saved/CityProbe_Terrain.txt.
// Пандусы, лестницы и склоны проходит сценарий: Tools\Interiors\Check.ps1 -Only T.
#include "ObolonProbeStands.h"
#include "ObolonInterior.h"
#include "ObolonStats.h"
#include "ObolonVan.h"
#include "Components/CapsuleComponent.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"

void AObolonProbe::AddTerrainChecks()
{
    using namespace ObolonProbeStand;
    FString Slot;
    if (!FParse::Value(FCommandLine::Get(), TEXT("ObolonSlot="), Slot)) return; // сохранение игрока не трогаем
    auto Now = [](float) { return true; };
    auto Settled = [this](float T) { return (!City->IsHolding() && T > 2.5f) || Late(T); };
    // Настоящие сохранения этапа 3 (Tools/Terrain/OldSaves): улица, комната на первом этаже, квартира выше, подземный переход.
    // «Крыша» собрана из комнаты: точка у выхода на крышу Obolon Residences.
    struct FCase { const TCHAR* File; const TCHAR* Name; bool bRoom; };
    static const FCase Cases[] = {{TEXT("Street"), TEXT("улица"), false}, {TEXT("Room"), TEXT("комната на первом этаже"), true}, {TEXT("Flat"), TEXT("квартира на пятом этаже"), true},
        {TEXT("Underpass"), TEXT("подземный переход"), true}, {TEXT("Roof"), TEXT("крыша"), false}};
    for (const FCase& C : Cases)
    {
        const FString N = FString::Printf(TEXT("Старое сохранение, %s: "), C.Name);
        Then([this, Slot, C]
        {
            ReleaseAll();
            Me()->Mount->Abort();
            const bool bRoof = FCString::Strcmp(C.File, TEXT("Roof")) == 0;
            const FString From = FPaths::ProjectDir() / TEXT("Tools/Terrain/OldSaves") / (bRoof ? FString(TEXT("Room")) : FString(C.File)) + TEXT(".sav");
            bAir = IFileManager::Get().Copy(*(FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav")), *From) == COPY_OK;
            auto* Old = bAir ? Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0)) : nullptr;
            bAir = Old && Old->Relief == 0;
            if (!bAir) return;
            if (bRoof) { Old->Feet = FVector(4430, -7415, 2255); UGameplayStatics::SaveGameToSlot(Old, Slot, 0); }
            Mark = FVector2D(Old->Feet);
            PeakZ = Old->Feet.Z;
            StartZ = Old->Feet.Z + FObolonRelief::Shift(0, Old->Feet);
            auto* Player = Cast<AObolonPlayer>(PC);
            bAir = Player && Player->LoadGame();
        }, Settled);
        Then([this, C, N]
        {
            const AObolonCharacter* Who = Me();
            const IObolonMountable* Ride = Who->Mount->IsMounted() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr; // сохранился в седле
            const float Feet = Ride ? Ride->GetSeat()->GetGround().Z : Who->GetActorLocation().Z - Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const double Off = FVector2D::Distance(Mark, FVector2D(Who->GetActorLocation()));
            const FName Room = UObolonInteriorSubsystem::Get(this)->InteriorAt(Who->GetActorLocation());
            const bool bStands = Who->Mount->IsMounted() || OnFeet();
            Check(N + TEXT("игрок на своём этаже, не под землёй и не в воздухе"), bAir && bStands && Off < 220 && FMath::Abs(Feet - StartZ) < 45 && (!C.bRoom || !Room.IsNone()) && !Who->Stats->IsDead(),
                FString::Printf(TEXT("был на %.2f м, стоит на %.2f м (земля сместилась на %.2f м), в сторону %.0f см, помещение: %s"), PeakZ / 100, Feet / 100, (StartZ - PeakZ) / 100, Off, *Room.ToString()));
            // Транспорт и машина из сохранения: на земле, а не на старой высоте.
            int32 Live = 0, Wrong = 0;
            FString Say;
            for (TActorIterator<APawn> It(GetWorld()); It; ++It)
            {
                const IObolonMountable* M = Cast<IObolonMountable>(*It);
                if (!M || !M->GetSeat()->Settle()) continue;
                ++Live;
                double Z = 0;
                const FVector G = M->GetSeat()->GetGround();
                if (M->GetSeat()->FindFloor(G, 40, 40, Z) && FMath::Abs(Z - G.Z) < 12) continue;
                ++Wrong;
                Say += TEXT(" ") + M->GetSeat()->GetObjectId().ToString();
            }
            const AObolonVan* Car = City->GetCar();
            const double Under = Car ? FMath::Abs(Car->GetActorLocation().Z - City->GroundZ(Car->GetXY())) : 0;
            Check(N + TEXT("транспорт стоит на новой земле"), !Wrong && Under < 200, FString::Printf(TEXT("рядом %d, не на земле %d%s; машина от земли %.0f см"), Live, Wrong, *Say, Under));
        }, Now);
    }
    Then([this, Slot]
    {
        auto* Player = Cast<AObolonPlayer>(PC);
        bAir = Player && Player->SaveGame();
        const auto* Fresh = Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
        Check(TEXT("Новое сохранение помечено нынешним рельефом и больше не сдвигается"), bAir && Fresh && Fresh->Relief == FObolonRelief::Now, Fresh ? FString::FromInt(Fresh->Relief) : FString(TEXT("нет файла")));
    }, Now);
}
