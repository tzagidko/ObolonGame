#include "ObolonExplore.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonFx.h"
#include "ObolonInterior.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonStats.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonExplore, Log, All);

// ---------------------------------------------------------------- Предметы

const UObolonItemSet* UObolonItemSet::Get()
{
    return LoadObject<UObolonItemSet>(nullptr, TEXT("/Game/Obolon/Interiors/Data/DA_Items.DA_Items"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

const UObolonLootTable* UObolonLootTable::Get(FName Name)
{
    return LoadObject<UObolonLootTable>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Data/LT_%s.LT_%s"), *Name.ToString(), *Name.ToString()), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

TMap<FName, int32> UObolonLootTable::Roll(int32 Seed) const
{
    FRandomStream Rng(Seed);
    TMap<FName, int32> Out;
    float Total = 0;
    for (const FObolonLootRow& R : Rows) Total += FMath::Max(0.f, R.Weight);
    if (Total <= 0) return Out;
    for (int32 Left = Rng.RandRange(MinRolls, FMath::Max(MinRolls, MaxRolls)); Left > 0; --Left)
    {
        float At = Rng.FRand() * Total;
        for (const FObolonLootRow& R : Rows)
        {
            if ((At -= FMath::Max(0.f, R.Weight)) > 0) continue;
            Out.FindOrAdd(R.ItemID) += Rng.RandRange(R.Min, FMath::Max(R.Min, R.Max));
            break;
        }
    }
    return Out;
}

int32 UObolonInventory::Add(FName Id, int32 Count)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Id) : nullptr;
    if (Id.IsNone() || Count <= 0 || (!Items.Contains(Id) && Items.Num() >= Slots)) return 0;
    const int32 Now = Items.FindRef(Id), Fits = FMath::Clamp((D ? D->MaxStack : 99) - Now, 0, Count);
    if (Fits <= 0) return 0;
    Items.Add(Id, Now + Fits);
    OnChanged.Broadcast();
    return Fits;
}

bool UObolonInventory::Remove(FName Id, int32 Count)
{
    int32* Now = Items.Find(Id);
    if (!Now || *Now < Count) return false;
    if ((*Now -= Count) <= 0) Items.Remove(Id);
    OnChanged.Broadcast();
    return true;
}

// ---------------------------------------------------------------- Обнаружения

bool UObolonDiscoveryComponent::Discover(FName Id, EObolonDiscoveryType Type, const FText& Title)
{
    if (Id.IsNone() || Known.Contains(Id)) return false;
    FObolonDiscoverySaveState& S = Known.Add(Id);
    S.DiscoveryID = Id;
    S.Type = Type;
    S.Order = Known.Num();
    OnDiscovered.Broadcast(Id, Type, Title);
    return true;
}

int32 UObolonDiscoveryComponent::Count(EObolonDiscoveryType Type) const
{
    int32 N = 0;
    for (const auto& P : Known) N += P.Value.Type == Type;
    return N;
}

void UObolonDiscoveryComponent::Save(TArray<FObolonDiscoverySaveState>& Out) const { Known.GenerateValueArray(Out); }

void UObolonDiscoveryComponent::Load(const TArray<FObolonDiscoverySaveState>& In)
{
    Known.Reset();
    for (const FObolonDiscoverySaveState& S : In) if (!S.DiscoveryID.IsNone()) Known.Add(S.DiscoveryID, S);
}

// ---------------------------------------------------------------- Надписи

FText ObolonText::Prompt(EObolonPrompt P)
{
    static const TCHAR* Names[] = {TEXT(""), TEXT("Войти"), TEXT("Выйти"), TEXT("Открыть"), TEXT("Закрыть"), TEXT("Осмотреть"), TEXT("Забрать"), TEXT("Заперто"), TEXT("Заблокировано"),
        TEXT("Требуется ключ"), TEXT("Нет питания"), TEXT("Загрузка"), TEXT("Включить"), TEXT("Выключить"), TEXT("Подняться"), TEXT("Спуститься"), TEXT("Сесть"), TEXT("Занято")};
    return FText::FromString(Names[FMath::Min(int32(P), int32(UE_ARRAY_COUNT(Names)) - 1)]);
}

FText ObolonText::Discovery(EObolonDiscoveryType T)
{
    static const TCHAR* Names[] = {TEXT("Новое место"), TEXT("Новое помещение"), TEXT("Крыша"), TEXT("Скрытая комната"), TEXT("Скрытый проход"), TEXT("Тайник"), TEXT("Находка"), TEXT("Особое место")};
    return FText::FromString(Names[FMath::Min(int32(T), int32(UE_ARRAY_COUNT(Names)) - 1)]);
}

FText ObolonText::Item(FName Id, int32 Count)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Id) : nullptr;
    const FString Name = D ? D->DisplayName.ToString() : Id.ToString();
    return FText::FromString(Count > 1 ? FString::Printf(TEXT("%s ×%d"), *Name, Count) : Name);
}

// ---------------------------------------------------------------- Игрок

AObolonPlayer::AObolonPlayer()
{
    Discovery = CreateDefaultSubobject<UObolonDiscoveryComponent>(TEXT("Discovery"));
    Inventory = CreateDefaultSubobject<UObolonInventory>(TEXT("Inventory"));
    Discovery->OnDiscovered.AddDynamic(this, &AObolonPlayer::ShowDiscovery);
}

AObolonPlayer* AObolonPlayer::Get(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    return World ? Cast<AObolonPlayer>(World->GetFirstPlayerController()) : nullptr;
}

void AObolonPlayer::Say(const FText& Text)
{
    Line.Text = Text;
    Line.Until = GetWorld()->GetTimeSeconds() + 3;
}

void AObolonPlayer::ShowDiscovery(FName, EObolonDiscoveryType Type, FText Title)
{
    if (Title.IsEmpty()) return;
    const double Now = GetWorld()->GetTimeSeconds();
    Toasts.RemoveAll([Now](const FToast& T) { return T.Until < Now; });
    if (Toasts.Num() >= 3) Toasts.RemoveAt(0);
    Toasts.Add({ObolonText::Discovery(Type), Title, Now + 5});
    if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Obolon/Interiors/Audio/S_Discover.S_Discover"), nullptr, LOAD_NoWarn | LOAD_Quiet)) UGameplayStatics::PlaySound2D(this, S, .5f);
}

void AObolonPlayer::PlayerTick(float Dt)
{
    Super::PlayerTick(Dt);
    ReturnToSaddle();
    if (WasInputKeyJustPressed(EKeys::Tab)) bInventory = !bInventory;
    if (WasInputKeyJustPressed(EKeys::F6)) Say(FText::FromString(SaveGame() ? TEXT("Игра сохранена") : TEXT("Сейчас сохранить нельзя")));
    if (WasInputKeyJustPressed(EKeys::F7) && !LoadGame()) Say(FText::FromString(TEXT("Сохранения нет")));
}

void AObolonPlayer::ReturnToSaddle()
{
    if (Saddle.IsNone()) return;
    const AObolonCity* City = AObolonCity::Get(this);
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!City || !Who || !Registry || Who->Stats->IsDead() || GetWorld()->GetTimeSeconds() > SaddleUntil) { Saddle = NAME_None; return; }
    if (City->IsHolding()) return;
    AActor* Target = Registry->GetCellObjectActor(Saddle);
    const IObolonMountable* Ride = Cast<IObolonMountable>(Target);
    if (!Ride || !Ride->GetSeat()->Settle()) return;
    Who->Mount->Restore(Target);
    Saddle = NAME_None; // не вышло — игрок стоит рядом и сядет сам
}

static FString SlotName()
{
    FString Name;
    return FParse::Value(FCommandLine::Get(), TEXT("ObolonSlot="), Name) ? Name : FString(TEXT("Obolon"));
}

bool AObolonPlayer::SaveGame()
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    const AObolonCity* City = AObolonCity::Get(this);
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (!Who || !City || !Registry || !Rooms || City->IsHolding() || Who->Stats->IsDead()) return false;
    const float Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FVector Stand = Who->GetActorLocation();
    // В поездке сохраняется и место рядом с транспортом: если седло после загрузки занять не выйдет, игрок останется там.
    if (!Who->Mount->IsOnFoot() && !Who->Mount->IsMounted()) return false; // садится, сходит или падает
    const IObolonMountable* Ride = Who->Mount->IsMounted() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr;
    if (Ride && !Who->Mount->FindDismountSpot(Stand)) Stand = Ride->GetSeat()->GetGround() + FVector(0, 0, Half);
    auto* Save = NewObject<UObolonSave>(this);
    Registry->GetAllStates(Save->Objects);
    // Нетронутые объекты в файл не идут: их начальное состояние известно из Objects.json.
    Save->Objects.RemoveAll([](const FObolonCellObjectState& S) { return !S.bRemoved && !S.bMoved && S.Values.IsEmpty(); });
    for (const auto& P : Rooms->GetVisits()) { auto& S = Save->Interiors.AddDefaulted_GetRef(); S.InteriorID = P.Key; S.Visits = P.Value; }
    Discovery->Save(Save->Discoveries);
    Save->Items = Inventory->GetItems();
    if (Ride) Save->RidingMount = Ride->GetSeat()->GetObjectId();
    Save->Feet = Stand - FVector(0, 0, Half);
    Save->View = GetControlRotation();
    Save->ExitFeet = Rooms->GetLastExit().GetLocation();
    Save->ExitYaw = Rooms->GetLastExit().Rotator().Yaw;
    Save->Health = Who->Stats->GetHealth();
    const bool bOk = UGameplayStatics::SaveGameToSlot(Save, SlotName(), 0);
    UE_LOG(LogObolonExplore, Display, TEXT("Save %s: %d objects, %d discoveries, %d items"), bOk ? TEXT("ok") : TEXT("FAILED"), Save->Objects.Num(), Save->Discoveries.Num(), Save->Items.Num());
    return bOk;
}

bool AObolonPlayer::LoadGame()
{
    AObolonCity* City = AObolonCity::Get(this);
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    if (!City || !Registry || !Rooms || !Who || Who->Stats->IsDead() || !UGameplayStatics::DoesSaveGameExist(SlotName(), 0)) return false;
    const UObolonSave* Save = Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
    if (!Save || Save->Version != 1) return false;
    Who->Mount->Abort(); // транспорт сейчас переедет на сохранённое место
    Registry->SetAllStates(Save->Objects);
    if (auto* Mounts = UObolonMountSubsystem::Get(this)) Mounts->Restore(Save->Objects);
    TMap<FName, int32> Visits;
    for (const auto& S : Save->Interiors) Visits.Add(S.InteriorID, S.Visits);
    Rooms->SetVisits(Visits);
    Rooms->SetLastExit(FTransform(FRotator(0, Save->ExitYaw, 0), Save->ExitFeet));
    Rooms->RefreshPower();
    Discovery->Load(Save->Discoveries);
    Inventory->SetItems(Save->Items);
    Who->Stats->Refill();
    if (Save->Health < Who->Stats->MaxHealth) Who->Stats->Damage(Who->Stats->MaxHealth - Save->Health);
    City->PlaceAt(Who, Save->Feet, Save->View);
    Saddle = Save->RidingMount;
    SaddleUntil = GetWorld()->GetTimeSeconds() + 60;
    UE_LOG(LogObolonExplore, Display, TEXT("Load ok: %d objects, %d discoveries, %d items"), Save->Objects.Num(), Save->Discoveries.Num(), Save->Items.Num());
    Say(FText::FromString(TEXT("Игра загружена")));
    return true;
}
