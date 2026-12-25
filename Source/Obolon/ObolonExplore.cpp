#include "ObolonExplore.h"
#include "GameFramework/PlayerInput.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonFx.h"
#include "ObolonGear.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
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

int32 UObolonInventory::Room(FName Id) const
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Id) : nullptr;
    if (Id.IsNone() || (!Items.Contains(Id) && Items.Num() >= Slots)) return 0;
    return FMath::Max(0, (D ? D->MaxStack : 99) - Items.FindRef(Id));
}

int32 UObolonInventory::Add(FName Id, int32 Count)
{
    const int32 Now = Items.FindRef(Id), Fits = FMath::Min(Room(Id), Count);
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
        TEXT("Требуется ключ"), TEXT("Нет питания"), TEXT("Загрузка"), TEXT("Включить"), TEXT("Выключить"), TEXT("Подняться"), TEXT("Спуститься")};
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

FString ObolonText::ItemSound(FName Id)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Id) : nullptr;
    return D && !D->Sound.IsNone() ? D->Sound.ToString() : FString(TEXT("Take"));
}

UTexture2D* ObolonText::Picture(FName Id)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Id) : nullptr;
    return D ? D->Icon.LoadSynchronous() : nullptr;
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
    if (bPanel) { RunPanel(); return; }
    if (WasInputKeyJustPressed(EKeys::Tab))
    {
        bInventory = !bInventory;
        // Руки заняты сумкой: начатое удержание прерывается.
        if (auto* Hands = bInventory ? UObolonInteractionComponent::Get(this) : nullptr; Hands && Hands->IsInteracting()) Hands->CancelInteraction(EObolonInteractionCancel::Menu);
        // Пешком сумка — окно с действиями. Верхом и в машине остаётся список: руки заняты.
        AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
        if (bInventory && Who && Who->Mount->IsOnFoot()) OpenPanel(Who);
    }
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

bool AObolonPlayer::InputKey(const FInputKeyParams& Params)
{
    if (Params.Event == IE_Pressed) bGamepad = Params.Key.IsGamepadKey();
    return Super::InputKey(Params);
}

// ---------------------------------------------------------------- Окно

void AObolonPlayer::OpenPanel(AActor* Source)
{
    const IObolonPanelSource* S = Cast<IObolonPanelSource>(Source);
    AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    if (!S || !Who || Who->Stats->IsDead()) return;
    if (bPanel) ClosePanel();
    if (!Panel) Panel = UObolonPanelWidget::Make(this);
    bPanel = true;
    PanelSource = Source;
    PanelPawn = Who;
    PanelFrame = GFrameCounter; // нажатие, которое открыло окно, в нём ничего не выбирает
    Who->ReleaseKeys();
    Who->DisableInput(this);
    Who->Interaction->SetBlocked(true);
    SetShowMouseCursor(true);
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false);
    SetInputMode(Mode);
    FObolonPanelPage Page;
    S->FillPage(Page);
    if (Panel) Panel->Open(Page);
}

void AObolonPlayer::ClosePanel()
{
    if (!bPanel) return;
    bPanel = false;
    if (Panel) Panel->Close();
    if (IObolonPanelSource* S = Cast<IObolonPanelSource>(PanelSource.Get())) S->PanelClosed();
    PanelSource = nullptr;
    SetShowMouseCursor(false);
    SetInputMode(FInputModeGameOnly());
    if (AObolonCharacter* Who = Cast<AObolonCharacter>(PanelPawn.Get()))
    {
        if (!Who->Stats->IsDead()) Who->EnableInput(this);
        Who->Interaction->SetBlocked(false);
    }
    PanelPawn = nullptr;
}

void AObolonPlayer::PickRow(bool bAll)
{
    IObolonPanelSource* S = Cast<IObolonPanelSource>(PanelSource.Get());
    if (!S || !Panel || Panel->GetRow().IsNone()) return;
    if (!S->Pick(Panel->GetColumn(), Panel->GetRow(), bAll, GetPawn())) { ClosePanel(); return; }
    if (!bPanel) return;
    FObolonPanelPage Page;
    S->FillPage(Page);
    Panel->SetPage(Page);
}

void AObolonPlayer::RunPanel()
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    const AActor* Source = PanelSource.Get();
    // Объект выгружен, игрок умер или его перенесли: окно закрывается само.
    if (!Source || !Who || Who != PanelPawn.Get() || Who->Stats->IsDead() || FVector::DistSquared(Who->GetActorLocation(), Source->GetActorLocation()) > FMath::Square(600)) { ClosePanel(); return; }
    if (GFrameCounter == PanelFrame || !Panel) return;
    const auto& Set = UObolonInteractionSettings::Get();
    auto Any = [this](std::initializer_list<FKey> List) { for (const FKey& K : List) if (WasInputKeyJustPressed(K)) return true; return false; };
    if (Set.JustPressed(this, Set.CancelKeys) || Any({EKeys::Tab})) { ClosePanel(); return; }
    Panel->Move(int32(Any({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right})) - int32(Any({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left})),
        int32(Any({EKeys::Down, EKeys::S, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down})) - int32(Any({EKeys::Up, EKeys::W, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up})));
    float X, Y, DX, DY;
    GetInputMouseDelta(DX, DY);
    const bool bClick = Any({EKeys::LeftMouseButton});
    if ((bClick || DX != 0 || DY != 0) && GetMousePosition(X, Y))
    {
        const bool bOver = Panel->Point(FVector2D(X, Y) / FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this)));
        if (bClick && bOver) { PickRow(IsInputKeyDown(EKeys::LeftShift)); return; }
    }
    if (Set.JustPressed(this, Set.InteractKeys) || Any({EKeys::Enter})) PickRow(false);
    else if (Set.JustPressed(this, Set.AlternateKeys)) PickRow(true);
}

static FString SlotName()
{
    FString Name;
    return FParse::Value(FCommandLine::Get(), TEXT("ObolonSlot="), Name) ? Name : FString(TEXT("Obolon"));
}

double FObolonRelief::Shift(int32 From, const FVector& At)
{
    struct FMap { int32 Side = 0; float Step = 1; TArray<int16> Cm; };
    static TMap<int32, FMap> Maps;
    double Sum = 0;
    for (int32 K = FMath::Max(From, 0); K < Now; ++K)
    {
        FMap* M = Maps.Find(K);
        if (!M)
        {
            M = &Maps.Add(K);
            const FString File = FPaths::ProjectContentDir() / FString::Printf(TEXT("Obolon/Runtime/ReliefShift_%d.bin"), K);
            TArray<uint8> Bytes;
            int32 Head[4] = {};
            if (FFileHelper::LoadFileToArray(Bytes, *File) && Bytes.Num() > 16) FMemory::Memcpy(Head, Bytes.GetData(), 16);
            if (Head[0] == 0x5352424F && Head[1] == K && Head[2] > 0 && Bytes.Num() == 16 + 2 * Head[2] * Head[2])
            {
                M->Side = Head[2];
                FMemory::Memcpy(&M->Step, Bytes.GetData() + 12, 4);
                M->Cm.SetNumUninitialized(Head[2] * Head[2]);
                FMemory::Memcpy(M->Cm.GetData(), Bytes.GetData() + 16, 2 * Head[2] * Head[2]);
            }
            else UE_LOG(LogObolonExplore, Warning, TEXT("%s: not read, heights of old saves stay as they are"), *File);
        }
        if (!M->Side) continue;
        FVector2D Corner;
        double Side = 1;
        int32 Count = 0;
        AObolonCity::GetCells(Corner, Side, Count);
        const FVector2D G = (FVector2D(At) / 100 - Corner) / M->Step;
        const int32 X = FMath::FloorToInt32(G.X), Y = FMath::FloorToInt32(G.Y);
        if (X >= 0 && Y >= 0 && X < M->Side && Y < M->Side) Sum += M->Cm[Y * M->Side + X];
    }
    return Sum;
}

int32 FObolonRelief::Migrate(UObolonSave& Save)
{
    if (Save.Relief >= Now) return 0;
    int32 N = 0;
    auto Move = [&](FVector& P) { if (!P.IsNearlyZero()) { P.Z += Shift(Save.Relief, P); ++N; } };
    Move(Save.Feet);
    Move(Save.ExitFeet);
    if (Save.Checkpoint.bSet) Move(Save.Checkpoint.Feet);
    for (FObolonGunSave& G : Save.Dropped)
    {
        FVector P = G.At.GetLocation();
        Move(P);
        G.At.SetLocation(P);
    }
    if (Save.CarLevel < 1e8) { Save.CarLevel += Shift(Save.Relief, FVector(Save.CarAt * 100, 0)); ++N; }
    for (FObolonCellObjectState& S : Save.Objects) if (S.bMoved)
    {
        FVector P = S.Transform.GetLocation();
        Move(P);
        S.Transform.SetLocation(P);
    }
    UE_LOG(LogObolonExplore, Display, TEXT("Save of relief %d brought to relief %d: %d heights"), Save.Relief, Now, N);
    Save.Relief = Now;
    return N;
}

FObolonGunSave FObolonGunSave::From(const FObolonSlot& S)
{
    FObolonGunSave G;
    G.Weapon = FSoftObjectPath(S.Weapon.Get());
    G.Id = S.Id;
    G.Ammo = S.Ammo;
    G.Reserve = S.Reserve;
    G.Condition = S.Condition;
    G.Mods = S.Mods;
    G.Tweak = S.Tweak;
    return G;
}

bool FObolonGunSave::To(FObolonSlot& Out) const
{
    UObolonWeapon* W = FPackageName::DoesPackageExist(Weapon.GetLongPackageName()) ? Cast<UObolonWeapon>(Weapon.TryLoad()) : nullptr;
    if (!W || !Id.IsValid()) { UE_LOG(LogObolonExplore, Warning, TEXT("Save: weapon %s is not in the game any more, skipped"), *Weapon.ToString()); return false; }
    Out.Weapon = W;
    Out.Id = Id;
    Out.Condition = FMath::Clamp(Condition, 0.f, 1.f);
    Out.Tweak = Tweak;
    Out.Mods.Reset();
    const UObolonGear* Gear = UObolonGear::Get();
    for (const auto& M : Mods)
        if (Gear && Gear->FindMod(M.Value)) Out.Mods.Add(M.Key, M.Value);
        else UE_LOG(LogObolonExplore, Warning, TEXT("Save: modification %s is not in the game any more, skipped"), *M.Value.ToString());
    // Магазин мог стать меньше с тех пор: лишнее уходит в запас.
    const int32 Most = W->UsesAmmo() ? FObolonGunStats::Of(Out).MagazineSize : 0;
    Out.Ammo = FMath::Clamp(Ammo, 0, Most);
    Out.Reserve = FMath::Clamp(Reserve + FMath::Max(0, Ammo - Most), 0, W->MaxReserve);
    return true;
}

void AObolonPlayer::SetCheckpoint(const AObolonCharacter& Who)
{
    Checkpoint.bSet = true;
    Checkpoint.Map = FName(*UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()));
    Checkpoint.Feet = Who.GetActorLocation() - FVector(0, 0, Who.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    Checkpoint.View = FRotator(0, Who.GetActorRotation().Yaw, 0);
}

const FObolonCheckpoint* AObolonPlayer::GetCheckpoint() const
{
    return Checkpoint.bSet && Checkpoint.Map == FName(*UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName())) ? &Checkpoint : nullptr;
}

void AObolonPlayer::StoreGear(UObolonSave& Save) const
{
    Save.Version = UObolonSave::Latest;
    Save.Items = Inventory->GetItems();
    Save.Checkpoint = Checkpoint;
    for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It)
        if (const FObolonSlot* S = It->IsDropped() ? It->GetInstance() : nullptr) { Save.Dropped.Add(FObolonGunSave::From(*S)); Save.Dropped.Last().At = It->GetActorTransform(); }
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    if (!Who) return;
    Save.Health = Who->Stats->GetHealth();
    for (const FObolonSlot& S : Who->Arsenal->GetSlots()) Save.Guns.Add(FObolonGunSave::From(S));
    if (Who->Arsenal->GetSlots().IsValidIndex(Who->Arsenal->GetCurrent())) Save.Held = Who->Arsenal->GetSlots()[Who->Arsenal->GetCurrent()].Id;
    Save.bBare = Who->Arsenal->IsBare();
    Save.Worn = Who->Equipment->GetItems();
    Save.Bleed = Who->Status->GetBleed();
    Save.BleedTicks = Who->Status->GetTicksLeft();
}

void AObolonPlayer::RestoreGear(const UObolonSave& Save)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    if (!Who) return;
    Who->Arsenal->Halt();
    Who->Status->Stop(); // таймер старой раны сохранённое здоровье не тронет
    Inventory->SetItems(Save.Items);
    TArray<AObolonPickup*> Lying;
    for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) if (It->IsDropped()) Lying.Add(*It);
    for (AObolonPickup* P : Lying) P->Destroy();
    TArray<FObolonSlot> Guns;
    int32 Held = 0;
    if (Save.Version < 2)
    {
        // Старый файл об оружии не знает: штатный стартовый набор.
        for (const TSoftObjectPtr<UObolonWeapon>& W : Who->Arsenal->StartWeapons) if (UObolonWeapon* Loaded = W.LoadSynchronous()) Guns.Add(FObolonSlot::Make(Loaded, Loaded->StartReserve));
    }
    for (const FObolonGunSave& G : Save.Guns)
    {
        FObolonSlot S;
        if (!G.To(S)) continue;
        if (S.Id == Save.Held) Held = Guns.Num();
        Guns.Add(S);
    }
    Who->Arsenal->SetSlots(Guns, Held, Save.bBare);
    for (const FObolonGunSave& G : Save.Dropped)
    {
        FObolonSlot S;
        if (G.To(S) && Who->Arsenal->FindInstance(S.Id) == INDEX_NONE) AObolonPickup::Put(GetWorld(), S, G.At);
    }
    Who->Equipment->Clear();
    const UObolonGear* Gear = UObolonGear::Get();
    for (const FName Id : Save.Worn)
        if (const FObolonArmor* A = Gear ? Gear->FindArmor(Id) : nullptr) Who->Equipment->Wear(*A);
        else UE_LOG(LogObolonExplore, Warning, TEXT("Save: armour %s is not in the game any more, skipped"), *Id.ToString());
    Checkpoint = Save.Checkpoint;
    Who->Stats->Refill();
    Who->Stats->Restore(Save.Health);
    if (Save.BleedTicks > 0) Who->Status->Resume(Save.Bleed, Save.BleedTicks);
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
    StoreGear(*Save);
    if (Ride) Save->RidingMount = Ride->GetSeat()->GetObjectId();
    Save->Relief = FObolonRelief::Now;
    Save->Feet = Stand - FVector(0, 0, Half);
    Save->View = GetControlRotation();
    Save->ExitFeet = Rooms->GetLastExit().GetLocation();
    Save->ExitYaw = Rooms->GetLastExit().Rotator().Yaw;
    if (const AObolonPawn* Car = City->GetCar()) { Save->CarAt = Car->GetXY(); Save->CarYaw = Car->GetYaw(); Save->CarLevel = Car->GetLevel(); }
    Save->Hours = City->GetHours();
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
    UObolonSave* Save = Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
    if (!Save || Save->Version < 1 || Save->Version > UObolonSave::Latest) return false; // файл из более новой игры не трогаем
    FObolonRelief::Migrate(*Save);
    ClosePanel();
    Who->Interaction->CancelInteraction(EObolonInteractionCancel::PlayerState);
    Who->Interaction->ClearFocusedObject();
    Who->Mount->Abort(); // транспорт сейчас переедет на сохранённое место
    Registry->SetAllStates(Save->Objects);
    if (auto* Mounts = UObolonMountSubsystem::Get(this)) Mounts->Restore(Save->Objects);
    TMap<FName, int32> Visits;
    for (const auto& S : Save->Interiors) Visits.Add(S.InteriorID, S.Visits);
    Rooms->SetVisits(Visits);
    Rooms->SetLastExit(FTransform(FRotator(0, Save->ExitYaw, 0), Save->ExitFeet));
    Rooms->RefreshPower();
    Discovery->Load(Save->Discoveries);
    RestoreGear(*Save);
    if (AObolonPawn* Car = City->GetCar(); Car && !Save->CarAt.IsZero()) Car->SetAt(Save->CarAt, Save->CarYaw, Save->CarLevel);
    if (Save->Hours >= 0) City->SetHours(Save->Hours);
    City->PlaceAt(Who, Save->Feet, Save->View);
    Saddle = Save->RidingMount;
    SaddleUntil = GetWorld()->GetTimeSeconds() + 60;
    UE_LOG(LogObolonExplore, Display, TEXT("Load ok: %d objects, %d discoveries, %d items"), Save->Objects.Num(), Save->Discoveries.Num(), Save->Items.Num());
    Say(FText::FromString(TEXT("Игра загружена")));
    return true;
}
