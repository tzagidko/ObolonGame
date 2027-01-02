#include "ObolonExplore.h"
#include "GameFramework/PlayerInput.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonDrunk.h"
#include "ObolonCheckpoint.h"
#include "ObolonCombat.h"
#include "ObolonGuard.h"
#include "ObolonMedicine.h"
#include "ObolonMenu.h"
#include "ObolonThrow.h"
#include "ObolonFx.h"
#include "ObolonInterior.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonSmoking.h"
#include "ObolonStash.h"
#include "ObolonPreload.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonExplore, Log, All);

// ---------------------------------------------------------------- Предметы

const FObolonItemDefinition* UObolonItemSet::Find(FName Id) const
{
    // Cache indices only. Editor changes can move rows or reallocate the array.
    if (const int32* Index = ById.Find(Id))
        if (Items.IsValidIndex(*Index) && Items[*Index].ItemID == Id) return &Items[*Index];
    const int32 Index = Items.IndexOfByPredicate([Id](const FObolonItemDefinition& Row) { return Row.ItemID == Id; });
    if (Index != INDEX_NONE)
    {
        ById.Add(Id, Index);
        return &Items[Index];
    }
    return nullptr;
}

const UObolonItemSet* UObolonItemSet::Get()
{
    static TWeakObjectPtr<UObolonItemSet> Cached;
    if (UObolonItemSet* Set = Cached.Get()) return Set;
    Cached = LoadObject<UObolonItemSet>(nullptr, TEXT("/Game/Obolon/Interiors/Data/DA_Items.DA_Items"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    return Cached.Get();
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
    const FString Name = D ? D->DisplayName.ToString() : Id.ToString().StartsWith(TEXT("Ammo")) ? ObolonWeaponText::Ammo(Id).ToString() : Id.ToString();
    return FText::FromString(Count > 1 ? FString::Printf(TEXT("%s ×%d"), *Name, Count) : Name);
}

FString ObolonText::ItemSound(FName Id)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Id) : nullptr;
    return D && !D->Sound.IsNone() ? D->Sound.ToString() : FString(TEXT("Take"));
}

// ---------------------------------------------------------------- Игрок

AObolonPlayer::AObolonPlayer()
{
    Discovery = CreateDefaultSubobject<UObolonDiscoveryComponent>(TEXT("Discovery"));
    Inventory = CreateDefaultSubobject<UObolonInventory>(TEXT("Inventory"));
    Guide = CreateDefaultSubobject<UObolonGuide>(TEXT("Guide"));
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

void AObolonPlayer::Stow(const FObolonGearItem& Gear)
{
    if (!Gear.IsValid() || Inventory->AddGear(Gear)) return;
    AObolonPickup::DropGear(GetPawn(), Gear);
    Say(FText::FromString(Gear.Inside.Num() ? TEXT("С вещами внутри в рюкзак не кладётся: лежит рядом") : TEXT("Нет места: лежит рядом")));
}

void AObolonPlayer::Spill(FName ItemID, int32 Count)
{
    if (Count > 0 && AObolonPickup::DropItem(GetPawn(), ItemID, Count)) Say(FText::FromString(TEXT("Нет места: лежит рядом")));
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
    // Окно строится заранее, когда всё для него прочитано, а не по первому нажатию.
    if (!Panel && IsLocalController() && !UObolonPreload::IsOld(TEXT("preload"))) if (const auto* Ready = GetWorld()->GetSubsystem<UObolonPreload>(); Ready && Ready->IsReady() && GetWorld()->GetTimeSeconds() > 1) Panel = UObolonPanelWidget::Make(this);
    Super::PlayerTick(Dt);
    ReturnToSaddle();
    if (auto* Points = UObolonCheckpointSubsystem::Get(this); Points && Points->IsWaiting()) { Points->Run(this); return; }
    if (bPanel) { RunPanel(); return; }
    if (const AObolonHUD* Hud = GetHUD<AObolonHUD>(); Hud && Hud->TakesKeys()) return; // Esc закрывает карту, а не открывает меню
    // Esc закрывает панель на ПКМ, а не открывает меню.
    if (const auto* Hero = Cast<AObolonCharacter>(GetPawn()); Hero && Hero->Interaction->IsCardOpen() && UObolonInteractionSettings::JustPressed(this, UObolonInteractionSettings::Get().CancelKeys)) { Hero->Interaction->CloseCard(); return; }
    // В редакторе Esc останавливает игру, поэтому меню там на F10.
    if (WasInputKeyJustPressed(EKeys::F10) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right) || (!GIsEditor && WasInputKeyJustPressed(EKeys::Escape))) { OpenPanel(AObolonMenu::Get(GetWorld())); return; }
    // Пешком Tab — у кругового меню: короткое нажатие оно возвращает сюда (UObolonWeaponWheelComponent::OnTap).
    const AObolonCharacter* Walker = Cast<AObolonCharacter>(GetPawn());
    if (WasInputKeyJustPressed(EKeys::Tab) && !(Walker && Walker->Mount->IsOnFoot())) ToggleInventory();
    if (WasInputKeyJustPressed(EKeys::F6)) Say(FText::FromString(SaveGame() ? TEXT("Игра сохранена") : TEXT("Сейчас сохранить нельзя")));
    if (WasInputKeyJustPressed(EKeys::F7) && !LoadGame()) Say(FText::FromString(TEXT("Сохранения нет")));
}

void AObolonPlayer::ToggleInventory()
{
    if (const auto* Who = Cast<AObolonCharacter>(GetPawn()); Who && Who->Mount->IsOnFoot())
    {
        bInventory = false;
        if (auto* Hands = UObolonInteractionComponent::Get(this); Hands && Hands->IsInteracting()) Hands->CancelInteraction(EObolonInteractionCancel::Menu);
        if (!Who->Medicine->IsBusy()) OpenPanel(this);
        return;
    }
    bInventory = !bInventory;
    // Руки заняты сумкой: начатое удержание прерывается.
    if (auto* Hands = bInventory ? UObolonInteractionComponent::Get(this) : nullptr; Hands && Hands->IsInteracting()) Hands->CancelInteraction(EObolonInteractionCancel::Menu);
}

void AObolonPlayer::ReturnToSaddle()
{
    if (Saddle.IsNone()) return;
    const AObolonCity* City = AObolonCity::Get(this);
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!City || !Who || !Registry || Who->Stats->IsDead() || GetWorld()->GetTimeSeconds() > SaddleUntil) { Saddle = NAME_None; return; }
    if (City->IsHolding()) return;
    AActor* Target = Saddle == AObolonVan::CarId ? static_cast<AActor*>(City->GetCar()) : Registry->GetCellObjectActor(Saddle);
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
    if (AObolonCity* City = AObolonCity::Get(this)) City->QuietMoment();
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
    RefreshPanel();
}

void AObolonPlayer::RefreshPanel()
{
    const IObolonPanelSource* S = Cast<IObolonPanelSource>(PanelSource.Get());
    if (!bPanel || !S || !Panel) return;
    FObolonPanelPage Page;
    S->FillPage(Page);
    Panel->SetPage(Page);
}

void AObolonPlayer::RunPanel()
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    const AActor* Source = PanelSource.Get();
    // Объект выгружен, игрок умер или его перенесли: окно закрывается само.
    if (!Source || !Who || Who != PanelPawn.Get() || Who->Stats->IsDead() || (Source != this && !Source->IsA<AObolonMenu>() && FVector::DistSquared(Who->GetActorLocation(), Source->GetActorLocation()) > FMath::Square(600))) { ClosePanel(); return; }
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
        const FVector2D Mouse = FVector2D(X, Y) / FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this));
        if (const int32 Tab = bClick ? Panel->PointTab(Mouse) : INDEX_NONE; Tab != INDEX_NONE) { Cast<IObolonPanelSource>(PanelSource.Get())->SetTab(Tab); RefreshPanel(); return; }
        const bool bOver = Panel->Point(Mouse);
        if (bClick && bOver) { PickRow(IsInputKeyDown(EKeys::LeftShift)); return; }
    }
    if (Set.JustPressed(this, Set.InteractKeys) || Any({EKeys::Enter})) PickRow(false);
    else if (Set.JustPressed(this, Set.AlternateKeys)) PickRow(true);
    else if (Any({EKeys::F, EKeys::Gamepad_RightShoulder}) && !Panel->GetPage().MoveVerb.IsEmpty() && (!Panel->GetRow().IsNone() || Panel->GetPage().Tabs.Num()))
    {
        Cast<IObolonPanelSource>(PanelSource.Get())->Shift(Panel->GetColumn(), Panel->GetRow(), GetPawn());
        RefreshPanel();
    }
}

FString AObolonPlayer::GetSlot()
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

bool AObolonPlayer::SaveGame() { return SaveTo(GetSlot()); }
bool AObolonPlayer::LoadGame() { return LoadFrom(GetSlot()); }

void AObolonPlayer::Revive()
{
    AObolonCharacter* Dead = Cast<AObolonCharacter>(GetPawn());
    AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
    if (!Mode || (Dead && !Dead->Stats->IsDead())) return;
    // Оружие и вещи лежат у контроллера, а надетое — на самом персонаже: оно переходит к новому и нигде не остаётся вторым.
    const TArray<FObolonGearItem> Worn = Dead ? Dead->Equipment->GetItems() : TArray<FObolonGearItem>();
    if (Dead) Dead->Destroy();
    Mode->RestartPlayer(this);
    if (const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn())) Who->Equipment->SetItems(Worn);
}

bool AObolonPlayer::SaveTo(const FString& Slot, FName Checkpoint, const FText& Name, bool bQuiet)
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    const AObolonCity* City = AObolonCity::Get(this);
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    if (!Who || !City || !Registry || !Rooms || City->IsHolding() || Who->Stats->IsDead() || Who->Drunk->IsOut()) return false;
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
    if (Ride) Save->RidingMount = Ride->GetKind() == EObolonMountKind::Car ? AObolonVan::CarId : Ride->GetSeat()->GetObjectId();
    Save->Relief = FObolonRelief::Now;
    Save->Feet = Stand - FVector(0, 0, Half);
    Save->View = GetControlRotation();
    Save->ExitFeet = Rooms->GetLastExit().GetLocation();
    Save->ExitYaw = Rooms->GetLastExit().Rotator().Yaw;
    Save->Health = Who->Stats->GetHealth();
    if (const AObolonVan* Car = City->GetCar()) { Save->CarAt = Car->GetXY(); Save->CarYaw = Car->GetYaw(); Save->CarLevel = Car->GetLevel(); Save->Van = Car->GetState(); }
    Save->Hours = City->GetHours();
    Save->Clock = City->IsClockOn();
    if (const UObolonSky* Sky = City->GetSky()) Save->Sky = Sky->GetState();
    Save->Guide = Guide->GetState();
    Save->bArms = true;
    Save->Weapons = Inventory->GetWeapons();
    Save->bCells = true;
    Save->Stacks = Inventory->GetStacks();
    Save->Gear = Inventory->GetGear();
    Save->Worn = Who->Equipment->GetItems();
    Save->InHand = Who->Arsenal->GetItemId();
    Save->Stamina = Who->Stats->GetStamina();
    Save->Effects = Who->Effects->GetEffects();
    if (const UObolonSmokingComponent* Smoke = Who->Smoking; Smoke->HasCigarette() && (Smoke->bIsSmoking || Smoke->bCigaretteAlreadyConsumed))
    {
        Save->Cigarette = Smoke->GetBrand();
        Save->CigaretteBurnt = Smoke->bIsSmoking ? Smoke->CigaretteBurnProgress : -1;
    }
    Save->Checkpoint = Checkpoint;
    Save->CheckpointName = Name.ToString();
    for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It)
        if (It->bDropped && !It->IsActorBeingDestroyed()) { FObolonDropSave& D = Save->Dropped.AddDefaulted_GetRef(); D.At = It->GetActorTransform(); D.What = It->Describe(); D.Inside = It->Inside; }
    bool bOk = true;
    if (bQuiet) UGameplayStatics::AsyncSaveGameToSlot(Save, Slot, 0);
    else bOk = UGameplayStatics::SaveGameToSlot(Save, Slot, 0);
    UE_LOG(LogObolonExplore, Display, TEXT("Save %s %s: %d objects, %d discoveries, %d stacks, %d weapons, %d dropped"), *Slot, bOk ? TEXT("ok") : TEXT("FAILED"), Save->Objects.Num(), Save->Discoveries.Num(), Save->Stacks.Num(), Save->Weapons.Num(), Save->Dropped.Num());
    return bOk;
}

// Всё своё — разом: оружие, броня, патроны, эффекты и то, что лежит на земле. Нынешнее при этом исчезает целиком, поэтому повториться нечему.
void AObolonPlayer::LoadArms(const UObolonSave& Save, AObolonCharacter& Who)
{
    UWorld* World = GetWorld();
    Who.ReleaseKeys();
    Who.Medicine->Cancel();
    Who.Arsenal->CancelReload();
    for (TActorIterator<AObolonThrown> It(World); It; ++It) It->Destroy();
    for (TActorIterator<AObolonPickup> It(World); It; ++It) if (It->bDropped) It->Destroy();
    for (TActorIterator<AObolonGuard> It(World); It; ++It) It->Recall();
    for (TActorIterator<AObolonCigaretteProjectile> It(World); It; ++It) It->Destroy();
    Who.Smoking->Restore(NAME_None, 0);
    Who.Effects->Clear();
    FObolonStatsState Now = Who.Stats->GetState();
    Now.Health = FMath::Clamp(Save.Health, 1.f, Now.MaxHealth);
    Now.Stamina = Save.bArms ? Save.Stamina : Now.MaxStamina;
    if (Save.bArms)
    {
        Who.Equipment->SetItems(Save.Worn); // первым: рюкзак добавляет ячейки
        if (Save.bCells)
        {
            Inventory->SetStacks(Save.Stacks);
            Inventory->SetArms(Save.Weapons, Save.Gear);
        }
        else if (TArray<FObolonPacked> Left; true)
        {
            // Запись, где всё лежало в одной большой сумке: по ячейкам столько не унести. Лишнее ждёт дома в шкафу.
            Inventory->Adopt(Save.Items, Save.Rounds, Save.Weapons, Save.Gear, Left);
            AObolonStash::Send(this, Left);
        }
        Who.Arsenal->EquipInstance(Save.InHand);
        Who.Effects->SetEffects(Save.Effects);
        for (const FObolonDropSave& D : Save.Dropped)
        {
            FObolonPacked What = D.What;
            if (D.Weapon.IsValid()) What.Weapon = D.Weapon;
            if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(D.GearID)) { What.GearID = D.GearID; What.GearInstance = FGuid::NewGuid(); What.Durability = A->MaxDurability * D.GearShare; }
            AObolonPickup::Lay(World, D.At, What, D.Inside);
        }
    }
    else
    {
        // Запись старше оружия: стойки в ней нетронуты, значит взятое с них у игрока оставаться не должно.
        Who.Equipment->SetItems({});
        TArray<FObolonPacked> Left;
        Inventory->Adopt(Save.Items, {}, {}, {}, Left);
        AObolonStash::Send(this, Left);
        Who.Arsenal->Arm(true);
    }
    Who.Stats->SetState(Now);
    if (Save.Cigarette.IsNone()) return;
    if (Save.CigaretteBurnt >= 0) Who.Smoking->Restore(Save.Cigarette, Save.CigaretteBurnt);
    else Inventory->Add(Save.Cigarette);
}

bool AObolonPlayer::LoadFrom(const FString& Slot)
{
    AObolonCity* City = AObolonCity::Get(this);
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    AObolonCharacter* Who = Cast<AObolonCharacter>(GetPawn());
    if (!City || !Registry || !Rooms || !Who || !UGameplayStatics::DoesSaveGameExist(Slot, 0)) return false;
    UObolonSave* Save = Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
    if (!Save || Save->Version != 1) return false;
    if (Who->Stats->IsDead())
    {
        Revive();
        Who = Cast<AObolonCharacter>(GetPawn());
        if (!Who) return false;
    }
    FObolonRelief::Migrate(*Save);
    ClosePanel();
    Who->Interaction->CancelInteraction(EObolonInteractionCancel::PlayerState);
    Who->Interaction->ClearFocusedObject();
    Who->Mount->Abort(); // транспорт сейчас переедет на сохранённое место
    Who->Drunk->Abort();
    Registry->SetAllStates(Save->Objects);
    if (auto* Mounts = UObolonMountSubsystem::Get(this)) Mounts->Restore(Save->Objects);
    TMap<FName, int32> Visits;
    for (const auto& S : Save->Interiors) Visits.Add(S.InteriorID, S.Visits);
    Rooms->SetVisits(Visits);
    Rooms->SetLastExit(FTransform(FRotator(0, Save->ExitYaw, 0), Save->ExitFeet));
    Rooms->RefreshPower();
    Discovery->Load(Save->Discoveries);
    LoadArms(*Save, *Who);
    if (AObolonVan* Car = City->GetCar())
    {
        if (!Save->CarAt.IsZero()) Car->SetAt(Save->CarAt, Save->CarYaw, Save->CarLevel);
        Car->SetState(Save->Van); // в старом сохранении записи нет: целая, в баке десять литров
    }
    if (Save->Sky.Seed && !AObolonCity::IsStaged()) City->LoadWeather(Save->Sky);
    if (Save->Hours >= 0) City->SetHours(Save->Hours);
    if (Save->Clock >= 0 && !AObolonCity::IsStaged()) City->SetClock(Save->Clock != 0);
    Guide->SetState(Save->Guide);
    City->PlaceAt(Who, Save->Feet, Save->View);
    Saddle = Save->RidingMount;
    SaddleUntil = GetWorld()->GetTimeSeconds() + 60;
    UE_LOG(LogObolonExplore, Display, TEXT("Load ok: %d objects, %d discoveries, %d stacks"), Save->Objects.Num(), Save->Discoveries.Num(), Inventory->GetStacks().Num());
    Say(FText::FromString(TEXT("Игра загружена")));
    return true;
}
