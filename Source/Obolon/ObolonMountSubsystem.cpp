#include "ObolonMountSubsystem.h"
#include "Obolon.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonScooter.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonMounts, Log, All);

const FName UObolonMountSubsystem::Category(TEXT("Mount"));

UObolonMountSubsystem* UObolonMountSubsystem::Get(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UObolonMountSubsystem>() : nullptr;
}

bool UObolonMountSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UObolonMountSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City || !City->IsLoaded()) return;
    int32 Good = 0;
    for (const FObolonMountSpot& S : Spots)
    {
        UClass* Class = S.Class.TryLoadClass<AActor>();
        if (Put(S.Id, Class, FVector2D(S.X, S.Y), S.Yaw)) ++Good;
        else UE_LOG(LogObolonMounts, Error, TEXT("Mount %s is not placed: class %s at %.1f %.1f"), *S.Id.ToString(), *S.Class.ToString(), S.X, S.Y);
    }
    UE_LOG(LogObolonMounts, Log, TEXT("Mounts placed: %d of %d"), Good, Spots.Num());
}

bool UObolonMountSubsystem::Put(FName Id, UClass* Class, FVector2D Metres, float Yaw)
{
    const AObolonCity* City = AObolonCity::Get(this);
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!City || !Registry || !Class || !Class->ImplementsInterface(UObolonMountable::StaticClass()) || !City->Allows(Metres)) return false;
    FObolonCellObject O;
    O.ObjectId = Id;
    O.Category = Category;
    O.ActorClass = Class;
    O.Transform = FTransform(FRotator(0, Yaw, 0), FVector(Metres * 100, City->GroundZ(Metres) + 90)); // точно на пол поставит UObolonMountSeat::Settle
    return Registry->RegisterCellObject(O);
}

void UObolonMountSubsystem::Restore(const TArray<FObolonCellObjectState>& Saved)
{
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!Registry) return;
    for (const FObolonCellObjectState& S : Saved)
    {
        FObolonMountSaveState Own;
        if (S.bRemoved || !S.bMoved || Registry->FindObject(S.ObjectId) || !ObolonState::Unpack(S, Own)) continue;
        UClass* Class = Own.Class.TryLoadClass<AActor>();
        if (!Class || !Class->ImplementsInterface(UObolonMountable::StaticClass())) continue; // дверь, ящик или удалённый класс
        FObolonCellObject O;
        O.ObjectId = S.ObjectId;
        O.Category = Category;
        O.ActorClass = Class;
        O.Transform = S.Transform;
        Registry->RegisterCellObject(O); // состояние уже в реестре, актор получит его сам
    }
}

#if !UE_BUILD_SHIPPING
// Для ручной проверки: ставит ещё один самокат или лошадь в трёх метрах перед игроком.
static void PutBefore(UWorld* World, UClass* Class, const TCHAR* Name)
{
    const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    const APawn* Who = PC ? PC->GetPawn() : nullptr;
    auto* Mounts = Who ? UObolonMountSubsystem::Get(Who) : nullptr;
    if (!Mounts) return;
    const FVector2D At = FVector2D(Who->GetActorLocation() + Who->GetActorForwardVector() * 300) / 100;
    Mounts->Put(FName(*FString::Printf(TEXT("%s.%s"), Name, *FGuid::NewGuid().ToString(EGuidFormats::Short))), Class, At, Who->GetActorRotation().Yaw + 90);
}
static FAutoConsoleCommandWithWorld ObolonPutScooter(TEXT("Obolon.Scooter"), TEXT("One more scooter in front of the player"),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { PutBefore(World, AObolonScooterPawn::StaticClass(), TEXT("Mount.Extra.Scooter")); }));
static FAutoConsoleCommandWithWorld ObolonPutHorse(TEXT("Obolon.Horse"), TEXT("One more horse in front of the player"),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { PutBefore(World, AObolonHorseCharacter::StaticClass(), TEXT("Mount.Extra.Horse")); }));
#endif
