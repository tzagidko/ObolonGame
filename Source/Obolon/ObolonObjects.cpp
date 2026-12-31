#include "ObolonInteract.h"
#include "ObolonInteractPrivate.h"
#include "ObolonStealth.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonDrunk.h"
#include "ObolonFx.h"
#include "ObolonGuard.h"
#include "ObolonInterior.h"
#include "ObolonStats.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

using namespace ObolonObj;

namespace
{
    /** Состояние источника питания нужно и тем, чья ячейка не загружена, поэтому оно сразу идёт в реестр. */
    template<class A> void Publish(const A* Me, FName Id)
    {
        auto* Registry = UObolonWorldRegistrySubsystem::Get(Me);
        if (!Registry) return;
        FObolonCellObjectState S;
        Registry->GetCellObjectState(Id, S);
        Registry->SetCellObjectState(S);
        if (auto* Rooms = UObolonInteriorSubsystem::Get(Me)) Rooms->NotifyPower(Id);
    }
    UStaticMeshComponent* PartOf(AActor* A, const TCHAR* Name, USceneComponent* To)
    {
        auto* C = A->CreateDefaultSubobject<UStaticMeshComponent>(Name);
        C->SetupAttachment(To);
        Touchable(C);
        return C;
    }
    UStaticMeshComponent* BodyOf(AActor* A)
    {
        auto* C = A->CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
        A->SetRootComponent(C);
        Solid(C);
        return C;
    }
    /** Лампочка на корпусе: шар в несколько сантиметров. */
    void Bulb(UStaticMeshComponent* C, const FVector& At)
    {
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        C->SetRelativeLocation(At);
        C->SetRelativeScale3D(FVector(.045f));
        C->SetCastShadow(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    void Loop(UAudioComponent* C, const FString& Name, bool bOn, float Volume)
    {
        if (C->GetNetMode() == NM_DedicatedServer) return;
        if (!bOn) { if (C->IsPlaying()) C->FadeOut(.35f, 0); return; }
        if (!C->Sound) C->SetSound(ObolonState::Sound(Name));
        if (!C->Sound) return;
        if (const AObolonFx* Fx = AObolonFx::Get(C)) C->AttenuationSettings = Fx->GetNear();
        C->SetVolumeMultiplier(Volume);
        C->Play();
    }
    UAudioComponent* HumOf(AActor* A, USceneComponent* To)
    {
        auto* C = A->CreateDefaultSubobject<UAudioComponent>(TEXT("Hum"));
        C->SetupAttachment(To);
        C->bAutoActivate = false;
        return C;
    }
}

// ---------------------------------------------------------------- Выключатель, кнопка, щит

AObolonSwitch::AObolonSwitch()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false; // только пока поворачивается рукоятка
    Body = BodyOf(this);
    Handle = PartOf(this, TEXT("Handle"), Body);
    Lamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lamp"));
    Lamp->SetupAttachment(Body);
    Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AObolonSwitch::Setup(const FObolonCellObject& O)
{
    SwitchID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Handle->SetStaticMesh(MeshOf(O.Param(TEXT("Handle"))));
    Handle->SetRelativeLocation(VectorOf(O.Param(TEXT("HandleAt"))));
    HandleTurn = RotatorOf(O.Param(TEXT("HandleTurn")));
    Type = O.Param(TEXT("Type"), TEXT("Switch"));
    Needs = FName(*O.Param(TEXT("Needs")));
    Power = FName(*O.Param(TEXT("Power")));
    Targets = NamesOf(O.Param(TEXT("Targets")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Рубильник")));
    What = FText::FromString(O.Param(TEXT("Verb")));
    Hold = O.Number(TEXT("Hold"), Type == TEXT("Panel") ? UObolonInteractionSettings::Get().HoldMechanism : Type == TEXT("Lever") ? .6f : 0);
    bLamp = O.Params.Contains(TEXT("Lamp"));
    if (bLamp) Bulb(Lamp, VectorOf(O.Param(TEXT("Lamp"))));
    bOn = O.Param(TEXT("On")) == TEXT("1");
}

void AObolonSwitch::BeginPlay()
{
    Super::BeginPlay();
    At = IsActive() ? 1 : 0;
    Handle->SetRelativeRotation(HandleTurn * At);
    Show();
}

bool AObolonSwitch::HasSource() const
{
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    return Power.IsNone() || !Rooms || Rooms->HasPower(Power);
}

bool AObolonSwitch::IsActive() const { return IsButton() && Targets.Num() ? ObolonState::IsOperated(this, Targets[0]) : bOn; }

void AObolonSwitch::Show()
{
    if (bLamp) Lamp->SetMaterial(0, MaterialOf(!HasSource() ? TEXT("MI_LampOff") : bOn || IsButton() ? TEXT("MI_LampGreen") : TEXT("MI_LampRed")));
}

void AObolonSwitch::GetHighlightParts(TArray<UMeshComponent*>& Parts) const { Parts.Add(Body); Parts.Add(Handle); }

void AObolonSwitch::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    const bool bNow = IsActive();
    Base(D, SwitchID, Title, S.PrioritySwitch, S.UsualDistance);
    // Verb: «Включить свет|Выключить свет»; без него — просто «Включить» и «Выключить».
    FString On, Off;
    FText Word = bNow ? T(TEXT("Выключить")) : T(TEXT("Включить"));
    if (What.ToString().Split(TEXT("|"), &On, &Off)) Word = FText::FromString(bNow ? Off : On);
    ObolonUse::Fill(D, bNow ? TEXT("Switch.Off") : TEXT("Switch.On"), bNow ? EObolonInteractionType::SwitchOff : EObolonInteractionType::SwitchOn, Word, Hold);
    if (!bOn && !bTouched && !Needs.IsNone())
    {
        D.RequiredItemID = Needs;
        if (!Has(this, Needs)) { ObolonUse::Deny(D, ObolonObj::Needs(Needs), Needs); return; }
    }
    if (!HasSource()) ObolonUse::Deny(D, T(TEXT("Нет питания")));
}

void AObolonSwitch::OnUsed_Implementation(AActor* User)
{
    if (!HasSource()) { RefuseInteraction(User); return; }
    if (!bOn && !bTouched && !Needs.IsNone())
    {
        UObolonInventory* Bag = BagOf(this);
        if (!Bag || !Bag->Remove(Needs)) { RefuseInteraction(User); return; }
    }
    bOn = !IsActive();
    bTouched = true;
    ObolonState::Play(this, Type == TEXT("Panel") || Type == TEXT("Lever") ? TEXT("Lever") : TEXT("Switch"), .9f);
    Publish(this, SwitchID);
    for (const FName Id : Targets) ObolonState::Operate(this, Id, bOn, User);
    Show();
    SetActorTickEnabled(true);
}

void AObolonSwitch::Tick(float Dt)
{
    Super::Tick(Dt);
    // Кнопка отскакивает назад, рычаг остаётся в новом положении.
    const float To = IsButton() ? 0 : bOn ? 1 : 0;
    if (IsButton() && At <= 0) At = 1;
    At = FMath::FInterpConstantTo(At, To, Dt, 6);
    Handle->SetRelativeRotation(HandleTurn * At);
    if (At == To) SetActorTickEnabled(false);
}

void AObolonSwitch::LoadCellState(const FObolonCellObjectState& Saved)
{
    const FString* On = Saved.Values.Find(TEXT("On"));
    if (!On) return;
    const bool bNow = *On == TEXT("1");
    bTouched = true;
    if (bNow == bOn) return;
    bOn = bNow;
    if (HasActorBegunPlay()) { Show(); SetActorTickEnabled(!IsButton()); }
}

void AObolonSwitch::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (bTouched) Saved.Values.Add(TEXT("On"), bOn ? TEXT("1") : TEXT("0"));
}

// ---------------------------------------------------------------- Генератор

AObolonGenerator::AObolonGenerator()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = BodyOf(this);
    Lamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lamp"));
    Lamp->SetupAttachment(Body);
    Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    Light->SetupAttachment(Body);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensityUnits(ELightUnits::Candelas); // как лампы комнат
    Light->SetIntensity(.3f); // это индикатор, комнату он не освещает
    Light->SetAttenuationRadius(120);
    Light->SetCastShadows(false);
    Light->SetVisibility(false);
    Hum = HumOf(this, Body);
}

void AObolonGenerator::Setup(const FObolonCellObject& O)
{
    GeneratorID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Генератор")));
    SoundName = O.Param(TEXT("Sound"), TEXT("GeneratorRun"));
    Fuel = FName(*O.Param(TEXT("Fuel")));
    Repair = FName(*O.Param(TEXT("Repair")));
    Hold = O.Number(TEXT("Hold"), UObolonInteractionSettings::Get().HoldGenerator);
    const FString First = O.Param(TEXT("State"));
    if (!First.IsEmpty()) State = EObolonGeneratorState(FMath::Max<int64>(0, StaticEnum<EObolonGeneratorState>()->GetValueByNameString(First)));
    const FVector P = VectorOf(O.Param(TEXT("Lamp"), TEXT("0 0 90")));
    Bulb(Lamp, P);
    Light->SetRelativeLocation(P + FVector(12, 0, 8));
}

void AObolonGenerator::BeginPlay()
{
    Super::BeginPlay();
    Show();
    // Ячейка ушла, пока он заводился: теперь работает, и ток есть.
    if (const auto* Rooms = UObolonInteriorSubsystem::Get(this); State == EObolonGeneratorState::Running && Rooms && !Rooms->HasPower(GeneratorID))
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this] { Publish(this, GeneratorID); }));
}

void AObolonGenerator::Show()
{
    const bool bRun = State == EObolonGeneratorState::Running;
    Lamp->SetMaterial(0, MaterialOf(bRun ? TEXT("MI_LampGreen") : State == EObolonGeneratorState::Starting ? TEXT("MI_LampAmber") : State == EObolonGeneratorState::Off ? TEXT("MI_LampOff") : TEXT("MI_LampRed")));
    Light->SetVisibility(bRun || State == EObolonGeneratorState::Starting);
    Light->SetLightColor(bRun ? FLinearColor(.25f, 1, .35f) : FLinearColor(1, .6f, .15f));
    Loop(Hum, SoundName, bRun, .75f);
}

void AObolonGenerator::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    using K = EObolonInteractionType;
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, GeneratorID, Title, S.PrioritySwitch, S.UsualDistance);
    switch (State)
    {
    case EObolonGeneratorState::Off: ObolonUse::Fill(D, TEXT("Generator.Start"), K::Activate, T(TEXT("Запустить")), Hold); break;
    case EObolonGeneratorState::Running: ObolonUse::Fill(D, TEXT("Generator.Stop"), K::Deactivate, T(TEXT("Заглушить")), .7f); break;
    case EObolonGeneratorState::Starting: ObolonUse::Fill(D, TEXT("Generator.Wait"), K::Activate, FText()); ObolonUse::Deny(D, T(TEXT("Запускается…"))); break;
    case EObolonGeneratorState::NoFuel:
        ObolonUse::Fill(D, TEXT("Generator.Fuel"), K::Repair, T(TEXT("Заправить")), Hold);
        D.RequiredItemID = Fuel;
        if (!Has(this, Fuel)) ObolonUse::Deny(D, Fuel.IsNone() ? T(TEXT("Нет топлива")) : FText::FromString(FString(TEXT("Нет топлива. Требуется: ")) + ObolonText::Item(Fuel).ToString()), Fuel);
        break;
    case EObolonGeneratorState::Damaged:
        ObolonUse::Fill(D, TEXT("Generator.Repair"), K::Repair, T(TEXT("Починить")), Hold);
        D.RequiredItemID = Repair;
        if (!Has(this, Repair)) ObolonUse::Deny(D, Repair.IsNone() ? T(TEXT("Сломан")) : FText::FromString(FString(TEXT("Сломан. Требуется: ")) + ObolonText::Item(Repair).ToString()), Repair);
        break;
    default: ObolonUse::Fill(D, TEXT("Generator.None"), K::Activate, FText()); ObolonUse::Deny(D, T(TEXT("Не работает"))); break;
    }
}

void AObolonGenerator::OnUsed_Implementation(AActor* User)
{
    UObolonInventory* Bag = BagOf(this);
    switch (State)
    {
    case EObolonGeneratorState::Off:
        SetState(EObolonGeneratorState::Starting);
        ObolonState::Play(this, TEXT("GeneratorStart"), .9f);
        ObolonNoise::Make(this, GetActorLocation(), 70, TEXT("Generator"));
        GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this] { SetState(EObolonGeneratorState::Running); }), 2.2f, false);
        break;
    case EObolonGeneratorState::Running: SetState(EObolonGeneratorState::Off); ObolonState::Play(this, TEXT("GeneratorStop"), .9f); break;
    case EObolonGeneratorState::NoFuel: case EObolonGeneratorState::Damaged:
        if (const FName Item = State == EObolonGeneratorState::NoFuel ? Fuel : Repair; Bag && !Item.IsNone() && Bag->Remove(Item))
        {
            ObolonState::Play(this, TEXT("TakeMetal"), .8f);
            ObolonState::Play(this, TEXT("Success"), .5f); // заправлен или починен: теперь его можно запустить
            SetState(EObolonGeneratorState::Off);
            break;
        }
    default: RefuseInteraction(User); break;
    }
}

void AObolonGenerator::SetState(EObolonGeneratorState To)
{
    State = To;
    bTouched = true;
    Show();
    Publish(this, GeneratorID);
}

void AObolonGenerator::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonGeneratorSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    if (State == EObolonGeneratorState::Starting && S.State == EObolonGeneratorState::Running) { bTouched = true; return; } // запись о самом себе во время запуска
    bTouched = true;
    if (State == S.State) return;
    GetWorldTimerManager().ClearTimer(Timer);
    State = S.State;
    if (HasActorBegunPlay()) Show();
}

void AObolonGenerator::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonGeneratorSaveState S;
    S.GeneratorID = GeneratorID;
    S.State = State == EObolonGeneratorState::Starting ? EObolonGeneratorState::Running : State; // ушли, не дождавшись: заведётся
    ObolonState::Pack(S, Saved);
    // Ток есть, только когда двигатель уже работает.
    Saved.Values.Add(TEXT("On"), State == EObolonGeneratorState::Running ? TEXT("1") : TEXT("0"));
}

// ---------------------------------------------------------------- Лампа, вентилятор, вывеска, радио

AObolonDevice::AObolonDevice()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    Body = BodyOf(this);
    Part = PartOf(this, TEXT("Part"), Body);
    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    Light->SetupAttachment(Body);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetCastShadows(false);
    Light->SetVisibility(false);
    Hum = HumOf(this, Body);
}

void AObolonDevice::Setup(const FObolonCellObject& O)
{
    DeviceID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Part->SetStaticMesh(MeshOf(O.Param(TEXT("Part"))));
    Part->SetRelativeLocation(VectorOf(O.Param(TEXT("PartAt"))));
    Title = FText::FromString(O.Param(TEXT("Name")));
    Power = FName(*O.Param(TEXT("Power")));
    SoundName = O.Param(TEXT("Sound"));
    Spin = O.Number(TEXT("Spin"));
    bUse = O.Number(TEXT("Use")) != 0;
    bGlow = O.Number(TEXT("Glow")) != 0;
    bOn = O.Number(TEXT("On")) != 0;
    Noise = O.Number(TEXT("Noise"));
    Bright = O.Number(TEXT("Light"));
    bFlame = O.Number(TEXT("Flicker")) != 0;
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetIntensity(Bright);
    Light->SetAttenuationRadius(O.Number(TEXT("Radius"), 700));
    Light->SetLightColor(FLinearColor(FColor::FromHex(O.Param(TEXT("Color"), TEXT("ffd9a0")))));
    Light->SetRelativeLocation(VectorOf(O.Param(TEXT("LightAt"))));
    // Лампа под потолком действия не ждёт: подсказка у неё не нужна.
    if (!bUse) for (UStaticMeshComponent* C : {Body.Get(), Part.Get()}) C->SetCollisionResponseToChannel(ObolonUse::Target, ECR_Ignore);
}

void AObolonDevice::BeginPlay() { Super::BeginPlay(); Rate = IsWorking() ? 1 : 0; Show(); }

bool AObolonDevice::IsWorking() const
{
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    return bOn && (Power.IsNone() || !Rooms || Rooms->HasPower(Power));
}

void AObolonDevice::Show()
{
    const bool bWork = IsWorking();
    Light->SetVisibility(bWork && Light->Intensity > 0);
    if (bGlow) for (UStaticMeshComponent* C : {Body.Get(), Part.Get()}) C->SetOverlayMaterial(bWork ? MaterialOf(TEXT("MI_LampWarm")) : nullptr);
    if (!SoundName.IsEmpty()) Loop(Hum, SoundName, bWork, .5f);
    if (Spin != 0) SetActorTickEnabled(true);
    if (bFlame)
    {
        Part->SetVisibility(bWork);
        // Дрожит редко и только рядом с игроком: издали этого не видно.
        PrimaryActorTick.UpdateTickIntervalAndCoolDown(.07f);
        SetActorTickEnabled(bWork);
    }
    if (Noise <= 0) return;
    FTimerManager& Timers = GetWorldTimerManager();
    if (!bWork) Timers.ClearTimer(Howl);
    else if (!Timers.IsTimerActive(Howl)) Timers.SetTimer(Howl, FTimerDelegate::CreateWeakLambda(this, [this] { ObolonNoise::Make(this, GetActorLocation(), Noise, TEXT("Alarm")); }), 3, true, .2f);
}

void AObolonDevice::Tick(float Dt)
{
    Super::Tick(Dt);
    if (bFlame)
    {
        const APlayerController* PC = GetWorld()->GetFirstPlayerController();
        if (!PC || !PC->PlayerCameraManager || FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) > FMath::Square(4500.)) return;
        const float Now = float(GetWorld()->GetTimeSeconds()) + float(GetUniqueID() % 97), Wave = FMath::PerlinNoise1D(Now * 3.1f);
        Light->SetIntensity(Bright * (1 + .22f * Wave));
        Part->SetRelativeScale3D(FVector(1 + .08f * Wave, 1 - .08f * Wave, 1 + .16f * FMath::PerlinNoise1D(Now * 4.3f + 11)));
        Part->SetRelativeRotation(FRotator(0, 0, 5 * Wave));
        return;
    }
    const bool bWork = IsWorking();
    Rate = FMath::FInterpTo(Rate, bWork ? 1.f : 0.f, Dt, bWork ? 1.2f : .7f); // разгон и выбег
    Turn = FMath::Fmod(Turn + Spin * Rate * Dt, 360.f);
    Part->SetRelativeRotation(FRotator(0, 0, Turn));
    if (!bWork && Rate < .01f) SetActorTickEnabled(false);
}

void AObolonDevice::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    if (!bUse) return;
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, DeviceID, Title, S.PrioritySwitch, S.UsualDistance);
    ObolonUse::Fill(D, bOn ? TEXT("Device.Off") : TEXT("Device.On"), bOn ? EObolonInteractionType::SwitchOff : EObolonInteractionType::SwitchOn, bOn ? T(TEXT("Выключить")) : T(TEXT("Включить")));
    if (!bOn && !Power.IsNone()) if (const auto* Rooms = UObolonInteriorSubsystem::Get(this); Rooms && !Rooms->HasPower(Power)) ObolonUse::Deny(D, T(TEXT("Нет питания")));
}

void AObolonDevice::OnUsed_Implementation(AActor* User) { ObolonState::Play(this, TEXT("Switch"), .6f); Operate(!bOn, User); }
void AObolonDevice::Operate(bool bInOn, AActor*) { bOn = bInOn; bTouched = true; Show(); }
void AObolonDevice::OperateSaved(const FObolonCellObject&, FObolonCellObjectState& Saved, bool bNow) const { Saved.Values.Add(TEXT("On"), bNow ? TEXT("1") : TEXT("0")); }
bool AObolonDevice::IsOperated(const FObolonCellObject& O, const FObolonCellObjectState& Saved) const { const FString* On = Saved.Values.Find(TEXT("On")); return On ? *On == TEXT("1") : O.Number(TEXT("On")) != 0; }

void AObolonDevice::LoadCellState(const FObolonCellObjectState& Saved)
{
    const FString* On = Saved.Values.Find(TEXT("On"));
    if (!On) return;
    bOn = *On == TEXT("1");
    bTouched = true;
    if (HasActorBegunPlay()) Show();
}

void AObolonDevice::SaveCellState(FObolonCellObjectState& Saved) const { if (bTouched) Saved.Values.Add(TEXT("On"), bOn ? TEXT("1") : TEXT("0")); }

// ---------------------------------------------------------------- Торговая точка

static const FName Money(TEXT("Coupon"));

AObolonTradePoint::AObolonTradePoint() { PrimaryActorTick.bCanEverTick = false; Body = BodyOf(this); }

void AObolonTradePoint::Setup(const FObolonCellObject& O)
{
    PointID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Торговля")));
    ShopType = FName(*O.Param(TEXT("ShopType"), TEXT("General")));
    Shop = TSoftObjectPtr<UDataAsset>(FSoftObjectPath(O.Param(TEXT("Shop"))));
    Stock = ItemsOf(O.Param(TEXT("Items")));
    bAvailable = O.Number(TEXT("Closed")) == 0;
    After = FName(*O.Param(TEXT("After")));
}

void AObolonTradePoint::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, PointID, Title, S.PriorityTrade, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Trade.Open"), EObolonInteractionType::Trade, T(TEXT("Торговать")));
    if (!bAvailable) ObolonUse::Deny(D, T(TEXT("Закрыто")));
    else if (!AObolonGuardZone::IsFree(this, After)) ObolonUse::Deny(D, T(TEXT("Торговать здесь пока не с кем")));
}

void AObolonTradePoint::OnUsed_Implementation(AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!bAvailable || !P || !AObolonGuardZone::IsFree(this, After)) { RefuseInteraction(User); return; }
    ObolonState::Play(this, TEXT("Trade"), .7f);
    P->OpenPanel(this);
}

void AObolonTradePoint::FillPage(FObolonPanelPage& Page) const
{
    const UObolonInventory* Bag = BagOf(this);
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const int32 Have = Bag ? Bag->Has(Money) : 0;
    Page.Title = Title;
    Page.Text = T(TEXT("Припасы за талоны"));
    Page.Foot = FText::FromString(FString::Printf(TEXT("Талонов: %d"), Have));
    Page.Verb = T(TEXT("Взять"));
    Page.Heads[0] = T(TEXT("Товар"));
    for (const auto& P : Stock)
    {
        const FObolonItemDefinition* D = Set ? Set->Find(P.Key) : nullptr;
        const int32 Price = D ? D->Price : 0;
        Page.Rows[0].Add({P.Key, ObolonText::Item(P.Key, P.Value), FText::AsNumber(Price), Price > 0 && Have >= Price && P.Value > 0});
    }
}

bool AObolonTradePoint::Pick(int32, FName Row, bool, AActor*) { Buy(Row); return true; }

bool AObolonTradePoint::Buy(FName Item)
{
    UObolonInventory* Bag = BagOf(this);
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Item) : nullptr;
    int32* Left = Stock.Find(Item);
    if (!bAvailable || !Bag || !D || D->Price <= 0 || !Left || *Left <= 0) return false;
    if (Bag->Has(Money) < D->Price) { Say(this, T(TEXT("Не хватает талонов"))); ObolonState::Play(this, TEXT("Deny"), .5f); return false; }
    // Сначала товар: если для него нет места, талоны не тратятся.
    if (!Bag->Add(Item, 1)) { Say(this, T(TEXT("Нет места"))); ObolonState::Play(this, TEXT("Deny"), .5f); return false; }
    verify(Bag->Remove(Money, D->Price));
    if (--*Left <= 0) Stock.Remove(Item);
    bTouched = true;
    ObolonState::Play(this, ObolonText::ItemSound(Item), .7f);
    return true;
}

void AObolonTradePoint::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonStoreSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bTouched = true;
    bAvailable = S.bAvailable;
    Stock = S.Items;
}

void AObolonTradePoint::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonStoreSaveState S;
    S.StoreID = PointID;
    S.bAvailable = bAvailable;
    S.Items = Stock;
    ObolonState::Pack(S, Saved);
}

// ---------------------------------------------------------------- Хранилище

AObolonStorage::AObolonStorage()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = BodyOf(this);
    Lid = PartOf(this, TEXT("Lid"), Body);
}

void AObolonStorage::Setup(const FObolonCellObject& O)
{
    StorageID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Lid->SetStaticMesh(MeshOf(O.Param(TEXT("Lid"))));
    LidAt = VectorOf(O.Param(TEXT("LidAt")));
    LidMove = VectorOf(O.Param(TEXT("LidMove")));
    LidTurn = RotatorOf(O.Param(TEXT("LidTurn")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Хранилище")));
    SoundName = O.Param(TEXT("Sound"), TEXT("Storage"));
    Slots = FMath::Max(1, FMath::RoundToInt32(O.Number(TEXT("Slots"), 40)));
    Items = ItemsOf(O.Param(TEXT("Items")));
    bAmmo = O.Number(TEXT("Ammo"), 0) > 0;
    After = FName(*O.Param(TEXT("After")));
    Lid->SetRelativeLocation(LidAt);
}

void AObolonStorage::SetOpen(bool bOpen) { Lid->SetRelativeLocationAndRotation(bOpen ? LidAt + LidMove : LidAt, bOpen ? LidTurn : FRotator::ZeroRotator); }

void AObolonStorage::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, StorageID, Title, S.PriorityStorage, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Storage.Open"), EObolonInteractionType::Storage, T(TEXT("Открыть хранилище")));
    if (!AObolonGuardZone::IsFree(this, After)) ObolonUse::Deny(D, T(TEXT("Сначала зачистить место")));
}

void AObolonStorage::OnUsed_Implementation(AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P) return;
    if (!AObolonGuardZone::IsFree(this, After)) { RefuseInteraction(User); return; }
    SetOpen(true);
    ObolonState::Play(this, SoundName, .8f);
    P->OpenPanel(this);
}

void AObolonStorage::FillPage(FObolonPanelPage& Page) const
{
    const UObolonInventory* Bag = BagOf(this);
    Page.Title = Title;
    if (bAmmo)
    {
        Page.Heads[0] = T(TEXT("С собой"));
        Page.Heads[1] = T(TEXT("В ящике"));
        Page.Verb = T(TEXT("Переложить 10"));
        Page.AllVerb = T(TEXT("Все"));
        auto Line = [](const TPair<FName, int32>& P) { return FObolonPanelRow{P.Key, FText::FromString(FString::Printf(TEXT("%s ×%d"), *ObolonWeaponText::Ammo(P.Key).ToString(), P.Value)), FText()}; };
        if (Bag) for (const auto& P : Bag->GetAllRounds()) if (P.Value > 0) Page.Rows[0].Add(Line(P));
        for (const auto& P : Items) Page.Rows[1].Add(Line(P));
        return;
    }
    Page.Heads[0] = FText::FromString(FString::Printf(TEXT("С собой: занято %d из %d"), Bag ? Bag->GetSlotsUsed() : 0, Bag ? Bag->GetSlotCount() : 0));
    Page.Heads[1] = FText::FromString(FString::Printf(TEXT("Хранилище %d/%d"), Items.Num(), Slots));
    Page.Verb = T(TEXT("Переложить"));
    Page.AllVerb = T(TEXT("Всю стопку"));
    if (Bag) for (const auto& P : Bag->GetItems()) Page.Rows[0].Add({P.Key, ObolonText::Item(P.Key, P.Value), FText()});
    for (const auto& P : Items) Page.Rows[1].Add({P.Key, ObolonText::Item(P.Key, P.Value), FText()});
}

bool AObolonStorage::Pick(int32 Column, FName Row, bool bAll, AActor*)
{
    const int32 N = bAll ? MAX_int32 : bAmmo ? 10 : 1;
    if ((Column ? Take(Row, N) : Put(Row, N)) > 0) ObolonState::Play(this, ObolonText::ItemSound(Row), .6f);
    else { Say(this, Column && !bAmmo && BagOf(this) ? BagOf(this)->WhyNot(Row) : T(TEXT("Нет места"))); ObolonState::Play(this, TEXT("Deny"), .5f); }
    return true;
}

int32 AObolonStorage::Put(FName Item, int32 Count)
{
    UObolonInventory* Bag = BagOf(this);
    if (!Bag || Item.IsNone()) return 0;
    if (bAmmo)
    {
        Count = Bag->TakeRounds(Item, Count);
        if (Count > 0) { Items.FindOrAdd(Item) += Count; bTouched = true; }
        return Count;
    }
    Count = FMath::Min(Count, Bag->Has(Item));
    if (Count <= 0 || (!Items.Contains(Item) && Items.Num() >= Slots) || !Bag->Remove(Item, Count)) return 0;
    Items.FindOrAdd(Item) += Count;
    bTouched = true;
    return Count;
}

int32 AObolonStorage::Take(FName Item, int32 Count)
{
    UObolonInventory* Bag = BagOf(this);
    int32* Left = Items.Find(Item);
    if (!Bag || !Left || Count <= 0) return 0;
    const int32 N = bAmmo ? Bag->AddRounds(Item, FMath::Min(Count, *Left), 999) : Bag->Add(Item, FMath::Min(Count, *Left)); // ровно столько, сколько поместилось
    if ((*Left -= N) <= 0) Items.Remove(Item);
    bTouched |= N > 0;
    return N;
}

void AObolonStorage::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonStoreSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bTouched = true;
    Items = S.Items;
}

void AObolonStorage::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonStoreSaveState S;
    S.StoreID = StorageID;
    S.Items = Items;
    ObolonState::Pack(S, Saved);
}

// ---------------------------------------------------------------- Место отдыха

AObolonRestPoint::AObolonRestPoint() { PrimaryActorTick.bCanEverTick = false; Body = BodyOf(this); }

void AObolonRestPoint::Setup(const FObolonCellObject& O)
{
    PointID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Место отдыха")));
    Heal = O.Number(TEXT("Heal"), 12);
    bSafe = O.Number(TEXT("Safe"), 1) != 0;
    After = FName(*O.Param(TEXT("After")));
    Hold = O.Number(TEXT("Hold"), UObolonInteractionSettings::Get().HoldRest);
}

void AObolonRestPoint::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, PointID, Title, S.PriorityRest, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Rest.Open"), EObolonInteractionType::Rest, T(TEXT("Отдохнуть")), Hold);
    if (!AObolonGuardZone::IsFree(this, After)) ObolonUse::Deny(D, T(TEXT("Спать здесь опасно: вокруг охрана")));
}

void AObolonRestPoint::OnUsed_Implementation(AActor*) { if (AObolonPlayer* P = AObolonPlayer::Get(this); P && AObolonGuardZone::IsFree(this, After)) P->OpenPanel(this); }

void AObolonRestPoint::FillPage(FObolonPanelPage& Page) const
{
    Page.Title = Title;
    Page.Text = bSafe ? T(TEXT("Здесь спокойно.")) : T(TEXT("Место открытое, спать тревожно."));
    Page.Verb = T(TEXT("Отдохнуть"));
    Page.Heads[0] = T(TEXT("Сколько отдыхать"));
    for (const TCHAR* H : {TEXT("1"), TEXT("3"), TEXT("6")})
        Page.Rows[0].Add({FName(H), FText::FromString(FString::Printf(TEXT("%s ч"), H)), FText::FromString(FString::Printf(TEXT("здоровье +%.0f"), FMath::Min(100.f, Heal * FCString::Atof(H))))});
}

bool AObolonRestPoint::Pick(int32, FName Row, bool, AActor* User) { Rest(User, FCString::Atof(*Row.ToString())); return false; }

bool AObolonRestPoint::Rest(AActor* User, float Hours)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    APlayerController* PC = Who ? Cast<APlayerController>(Who->GetController()) : nullptr;
    if (!PC || Sleeper.IsValid() || Who->Stats->IsDead() || Hours <= 0) return false;
    Sleeper = Who;
    Asleep = FMath::Min(Hours, 24.f);
    PC->SetIgnoreMoveInput(true);
    if (auto* Hands = UObolonInteractionComponent::Get(this)) Hands->SetBlocked(true, EObolonInteractionCancel::PlayerState);
    if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0, 1, .6f, FLinearColor::Black, false, true);
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonRestPoint::Wake, 1.5f, false);
    return true;
}

void AObolonRestPoint::Wake()
{
    AObolonCharacter* Who = Sleeper.Get();
    Sleeper = nullptr;
    GetWorldTimerManager().ClearTimer(Timer);
    if (!Who) return;
    if (APlayerController* PC = Cast<APlayerController>(Who->GetController()))
    {
        PC->SetIgnoreMoveInput(false);
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1, 0, .8f, FLinearColor::Black, false, false);
    }
    if (auto* Hands = Who->FindComponentByClass<UObolonInteractionComponent>()) Hands->SetBlocked(false);
    if (Who->Stats->IsDead()) return;
    const float Before = Who->Stats->GetHealth();
    Who->Stats->Heal(Heal * Asleep);
    Who->Stats->Recover(Who->Stats->MaxStamina);
    Who->Drunk->Sleep();
    if (AObolonCity* City = AObolonCity::Get(this)) City->AddHours(Asleep);
    Say(this, FText::FromString(FString::Printf(TEXT("Отдых: %.0f ч. Здоровье +%.0f, силы восстановлены"), Asleep, Who->Stats->GetHealth() - Before)));
    OnRested.Broadcast(Who, Asleep);
}

void AObolonRestPoint::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Sleeper.IsValid() && Reason == EEndPlayReason::Destroyed) Wake(); // место ушло вместе с ячейкой: управление вернуть
    Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- Предмет обстановки

AObolonNotice::AObolonNotice() { PrimaryActorTick.bCanEverTick = false; Body = BodyOf(this); }

void AObolonNotice::Setup(const FObolonCellObject& O)
{
    NoticeID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name")));
    Text = FText::FromString(O.Param(TEXT("Text")).Replace(TEXT("|"), TEXT("\n")));
    Type = O.Param(TEXT("Type"), TEXT("Inspect"));
    Act = FText::FromString(O.Param(TEXT("Verb"), Type == TEXT("Read") ? TEXT("Прочитать") : Type == TEXT("Use") ? TEXT("Проверить") : TEXT("Осмотреть")));
    SoundName = O.Param(TEXT("Sound"), Type == TEXT("Read") ? TEXT("Paper") : TEXT("Handle"));
    bFound = O.Number(TEXT("Found")) != 0;
}

void AObolonNotice::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, NoticeID, Title, S.PriorityRest + 10, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Notice"), Type == TEXT("Read") ? EObolonInteractionType::Read : Type == TEXT("Use") ? EObolonInteractionType::Use : EObolonInteractionType::Inspect, Act);
}

void AObolonNotice::OnUsed_Implementation(AActor*)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P) return;
    bRead = true;
    ObolonState::Play(this, SoundName, .7f);
    if (bFound) P->Discovery->Discover(NoticeID, EObolonDiscoveryType::Container, FText());
    if (Type == TEXT("Read")) P->OpenPanel(this); else P->Say(Text);
}

void AObolonNotice::FillPage(FObolonPanelPage& Page) const { Page.Title = Title; Page.Text = Text; }
void AObolonNotice::LoadCellState(const FObolonCellObjectState& Saved) { bRead = Saved.Values.Contains(TEXT("Read")); }
void AObolonNotice::SaveCellState(FObolonCellObjectState& Saved) const { if (bRead) Saved.Values.Add(TEXT("Read"), TEXT("1")); }

// ---------------------------------------------------------------- Падает с грохотом

AObolonLoose::AObolonLoose()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(RootComponent);
    Solid(Body);
}

void AObolonLoose::Setup(const FObolonCellObject& O)
{
    LooseID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name")));
    Verb = FText::FromString(O.Param(TEXT("Verb"), TEXT("Столкнуть")));
    SoundName = O.Param(TEXT("Sound"), TEXT("TinCan"));
    Noise = O.Number(TEXT("Noise"), 60);
    Lies = FTransform(RotatorOf(O.Param(TEXT("Turn"), TEXT("88 20 0"))), VectorOf(O.Param(TEXT("Fall"), TEXT("45 0 -80"))));
}

void AObolonLoose::Push()
{
    if (bDown) return;
    bDown = true;
    Time = 0;
    SetActorTickEnabled(true);
    Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); // под ноги не бросается
}

void AObolonLoose::Tick(float Dt)
{
    Super::Tick(Dt);
    const FVector To = Lies.GetLocation();
    const float Full = FMath::Sqrt(2 * FMath::Max(5.f, float(-To.Z)) / 980);
    const float A = FMath::Min(1.f, (Time += Dt) / Full);
    Body->SetRelativeLocationAndRotation(FVector(To.X * A, To.Y * A, To.Z * A * A), FQuat::Slerp(FQuat::Identity, Lies.GetRotation(), A));
    if (A < 1) return;
    SetActorTickEnabled(false);
    ObolonState::Play(this, SoundName, 1);
    ObolonNoise::Make(this, Body->GetComponentLocation(), Noise, TEXT("Fall"));
}

void AObolonLoose::OnUsed_Implementation(AActor*) { Push(); }
float AObolonLoose::TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* Causer) { Push(); return Super::TakeDamage(Damage, Event, By, Causer); }

void AObolonLoose::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    if (bDown) return;
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, LooseID, Title, S.PriorityItem - 5, S.ItemDistance);
    ObolonUse::Fill(D, TEXT("Loose.Push"), EObolonInteractionType::Use, Verb);
}

void AObolonLoose::LoadCellState(const FObolonCellObjectState& Saved)
{
    if (!Saved.Values.Contains(TEXT("Down"))) return;
    bDown = true;
    SetActorTickEnabled(false);
    Body->SetRelativeTransform(Lies);
    Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void AObolonLoose::SaveCellState(FObolonCellObjectState& Saved) const { if (bDown) Saved.Values.Add(TEXT("Down"), TEXT("1")); }
