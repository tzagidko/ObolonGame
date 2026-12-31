#include "ObolonMountSubsystem.h"
#include "Obolon.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonScabbard.h"
#include "ObolonScooter.h"
#include "ObolonStand.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonMounts, Log, All);

const FName UObolonMountSubsystem::Category(TEXT("Mount"));
const FName UObolonMountSubsystem::StandCategory(TEXT("Stand"));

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
    PlaceStands();
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    int32 Good = 0;
    for (const FObolonMountSpot& S : Spots)
    {
        UClass* Class = S.Class.TryLoadClass<AActor>();
        FVector2D At(S.X, S.Y);
        float Yaw = S.Yaw;
        FTransform Place;
        const FObolonCellObject* Post = Registry && !S.Stand.IsNone() ? Registry->FindObject(S.Stand) : nullptr;
        const bool bHome = Post && AObolonMountStand::PlaceOf(*Post, S.Slot, Place);
        if (!S.Stand.IsNone() && !bHome) UE_LOG(LogObolonMounts, Warning, TEXT("Mount %s: no place %d at %s"), *S.Id.ToString(), S.Slot, *S.Stand.ToString());
        if (bHome) { At = FVector2D(Place.GetLocation()) / 100; Yaw = Place.Rotator().Yaw; }
        if (Put(S.Id, Class, At, Yaw, bHome ? S.Stand : NAME_None, S.Slot, LookOf(S))) ++Good;
        else UE_LOG(LogObolonMounts, Error, TEXT("Mount %s is not placed: class %s at %.1f %.1f"), *S.Id.ToString(), *S.Class.ToString(), S.X, S.Y);
    }
    UE_LOG(LogObolonMounts, Log, TEXT("Mounts placed: %d of %d"), Good, Spots.Num());
}

const FObolonHorseCoat* UObolonMountSubsystem::FindCoat(FName Name) const
{
    const FObolonHorseCoat* C = Coats.FindByPredicate([Name](const FObolonHorseCoat& X) { return X.Name == Name; });
    return C ? C : Coats.Num() ? &Coats[0] : nullptr;
}

UObolonMountSubsystem::FLook UObolonMountSubsystem::LookOf(const FObolonMountSpot& S)
{
    FLook Out;
    if (S.Coat.IsNone()) return Out;
    Out.Add(TEXT("Coat"), S.Coat.ToString());
    Out.Add(TEXT("Size"), FString::SanitizeFloat(S.Size));
    Out.Add(TEXT("Marks"), FString::Printf(TEXT("%.2f %.2f %.2f"), S.Marks.X, S.Marks.Y, S.Marks.Z));
    if (!S.Name.IsEmpty()) Out.Add(TEXT("Name"), S.Name);
    if (!S.Breed.IsEmpty()) Out.Add(TEXT("Breed"), S.Breed);
    return Out;
}

UObolonMountSubsystem::FLook UObolonMountSubsystem::LookOf(FName Id) const
{
    if (!Coats.Num()) return {};
    FRandomStream R(int32(FCrc::StrCrc32(*Id.ToString())));
    FObolonMountSpot S;
    S.Coat = Coats[R.RandHelper(Coats.Num())].Name;
    static const float Sizes[] = {.92f, 1, 1.08f};
    S.Size = Sizes[R.RandHelper(3)];
    for (int32 I = 0; I < 3; ++I) S.Marks[I] = R.FRand() < .45f ? R.FRandRange(.25f, .85f) : 0;
    return LookOf(S);
}

int32 UObolonMountSubsystem::PlaceStands()
{
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    const FString File = FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/Stands.json");
    FString Text;
    TArray<FObolonCellObject> List;
    if (!Registry || !FFileHelper::LoadFileToString(Text, *File) || !FJsonObjectConverter::JsonArrayStringToUStruct(Text, &List))
    {
        UE_LOG(LogObolonMounts, Warning, TEXT("%s: not read, no hitching posts and no scooter parking"), *File);
        return 0;
    }
    int32 Good = 0;
    for (const FObolonCellObject& O : List) Good += Registry->RegisterCellObject(O);
    UE_LOG(LogObolonMounts, Log, TEXT("Stands placed: %d of %d"), Good, List.Num());
    return Good;
}

FName UObolonMountSubsystem::FindAt(FName Stand, int32 Slot, FName Except) const
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    const FObolonCellObject* Post = Registry ? Registry->FindObject(Stand) : nullptr;
    if (!Post) return NAME_None;
    for (const FName Id : Registry->GetObjects(Category))
    {
        FTransform At;
        // Кто дальше двадцати метров от стойки, тот в ней не стоит: его запись можно не читать.
        if (Id == Except || !Registry->GetObjectPlace(Id, At) || FVector::DistSquared2D(At.GetLocation(), Post->Transform.GetLocation()) > FMath::Square(2000.)) continue;
        if (const IObolonMountable* M = Cast<IObolonMountable>(Registry->GetCellObjectActor(Id)))
        {
            if (M->GetSeat() && M->GetSeat()->GetStand() == Stand && M->GetSeat()->GetStandSlot() == Slot) return Id;
            continue;
        }
        const FObolonCellObjectState* S = Registry->PeekState(Id);
        FObolonMountSaveState Own;
        if (S && S->bRemoved) continue;
        if (!S || !S->bMoved) // нетронутый: стоит там, где его поставило начало игры
        {
            const FObolonCellObject* O = Registry->FindObject(Id);
            if (O && FName(*O->Param(TEXT("Stand"))) == Stand && FCString::Atoi(*O->Param(TEXT("Slot"))) == Slot) return Id;
        }
        else if (ObolonState::Unpack(*S, Own) && Own.Stand() == Stand && Own.Slot() == Slot) return Id;
    }
    return NAME_None;
}

bool UObolonMountSubsystem::IsArmed(FName Id) const
{
    // Записи разбираются словами, поэтому список живёт секунду, а не считается заново для каждого значка карты.
    const double Now = GetWorld()->GetRealTimeSeconds();
    if (const auto* Registry = Now - ArmedAt > 1 ? UObolonWorldRegistrySubsystem::Get(this) : nullptr)
    {
        ArmedAt = Now;
        Armed.Reset();
        for (const FName Each : Registry->GetObjects(Category))
        {
            FObolonMountSaveState Own;
            if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Registry->GetCellObjectActor(Each))) { if (Horse->GetCase() && !Horse->GetCase()->IsEmpty()) Armed.Add(Each); }
            else if (const FObolonCellObjectState* S = Registry->PeekState(Each); S && !S->bRemoved && S->bMoved && ObolonState::Unpack(*S, Own) && Own.Scabbard.IsValid()) Armed.Add(Each);
        }
    }
    return Armed.Contains(Id);
}

bool UObolonMountSubsystem::Put(FName Id, UClass* Class, FVector2D Metres, float Yaw, FName Stand, int32 Slot, const FLook& Look)
{
    const AObolonCity* City = AObolonCity::Get(this);
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!City || !Registry || !Class || !Class->ImplementsInterface(UObolonMountable::StaticClass()) || !City->Allows(Metres)) return false;
    FObolonCellObject O;
    O.ObjectId = Id;
    O.Category = Category;
    O.ActorClass = Class;
    O.Params = Look;
    O.Transform = FTransform(FRotator(0, Yaw, 0), FVector(Metres * 100, City->GroundZ(Metres) + 90)); // точно на пол поставит UObolonMountSeat::Settle
    if (!Stand.IsNone()) { O.Params.Add(TEXT("Stand"), Stand.ToString()); O.Params.Add(TEXT("Slot"), FString::FromInt(Slot)); }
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
        O.Params = LookOf(S.ObjectId);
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
    const FName Id(*FString::Printf(TEXT("%s.%s"), Name, *FGuid::NewGuid().ToString(EGuidFormats::Short)));
    Mounts->Put(Id, Class, At, Who->GetActorRotation().Yaw + 90, NAME_None, 0, Mounts->LookOf(Id));
}
static FAutoConsoleCommandWithWorld ObolonPutScooter(TEXT("Obolon.Scooter"), TEXT("One more scooter in front of the player"),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { PutBefore(World, AObolonScooterPawn::StaticClass(), TEXT("Mount.Extra.Scooter")); }));
static FAutoConsoleCommandWithWorld ObolonPutHorse(TEXT("Obolon.Horse"), TEXT("One more horse in front of the player"),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { PutBefore(World, AObolonHorseCharacter::StaticClass(), TEXT("Mount.Extra.Horse")); }));
#endif
