#include "ObolonWeaponWheel.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInteraction.h"
#include "ObolonMelee.h"
#include "ObolonMountComponent.h"
#include "ObolonPen.h"
#include "ObolonPreload.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponIcon.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

using namespace ObolonPen;

namespace
{
    constexpr float SectorStep = 360.f / UObolonWeaponWheelComponent::Sectors;
    /** Направление сектора: 0 — вверх, дальше по часовой. */
    FPoint Dir(float Degrees) { const float A = FMath::DegreesToRadians(Degrees); return FPoint(FMath::Sin(A), -FMath::Cos(A)); }
    const FColor Paper(0xF2, 0xE7, 0xCE), InkColor(0x14, 0x15, 0x19), SmokeTone(0x8C, 0x5E, 0x3C);

    /** Знак категории в квадрате 24×24. */
    void Sign(FPen& P, EObolonWeaponCategory Kind, FPoint C, float S, FColor Col, float A)
    {
        auto L = [&](std::initializer_list<FPoint> Q, bool bClosed = false) { TArray<FPoint> Pts; for (const FPoint& O : Q) Pts.Add(C + O * S); P.Line(Pts, Col, 2.2f * S, bClosed, A); };
        auto F = [&](std::initializer_list<FPoint> Q) { TArray<FPoint> Pts; for (const FPoint& O : Q) Pts.Add(C + O * S); P.Fill(Pts, Col, A); };
        switch (Kind)
        {
        case EObolonWeaponCategory::Pistol: F({{-10, -6}, {10, -6}, {10, -1}, {-10, -1}}); F({{-10, -1}, {-3, -1}, {-5, 9}, {-11, 9}}); L({{-3, 3}, {2, 3}, {2, -1}}); break;
        case EObolonWeaponCategory::Automatic: F({{-12, -4}, {12, -4}, {12, -1}, {-12, 1}}); F({{-12, -4}, {-7, -4}, {-9, 5}, {-12, 5}}); F({{-1, 0}, {4, 0}, {7, 8}, {3, 9}}); F({{-6, 0}, {-3, 0}, {-4, 6}, {-7, 6}}); break;
        case EObolonWeaponCategory::Shotgun: F({{-4, -5}, {12, -5}, {12, -3}, {-4, -3}}); F({{-4, -2}, {12, -2}, {12, 0}, {-4, 0}}); F({{-4, -5}, {-4, 1}, {-12, 7}, {-12, 1}}); break;
        case EObolonWeaponCategory::Rifle: L({{-12, 5}, {-5, 0}, {12, -3}}); F({{-12, 2}, {-5, -2}, {-4, 2}, {-12, 8}}); L({{-3, -5}, {5, -6}}); break;
        case EObolonWeaponCategory::Throwable: P.Ring(C + FPoint(0, 3) * S, 7 * S, Col, 2.4f * S); F({{-3, -9}, {3, -9}, {3, -4}, {-3, -4}}); L({{3, -8}, {8, -5}, {8, 1}}); break;
        case EObolonWeaponCategory::Device: L({{-8, -3}, {8, -3}, {8, 9}, {-8, 9}}, true); L({{3, -3}, {3, -10}}); L({{-1, -8}, {3, -11}, {7, -8}}); F({{-4, 1}, {0, 1}, {0, 5}, {-4, 5}}); break;
        case EObolonWeaponCategory::Melee: F({{-3, 2}, {8, -10}, {11, -9}, {1, 5}}); L({{-5, 0}, {2, 7}}); L({{-3, 4}, {-10, 10}}); break;
        default: L({{-8, 8}, {-8, -3}, {-4, -7}, {7, -7}, {9, -3}, {9, 3}, {4, 8}}, true); L({{-3, -7}, {-3, 0}}); L({{1, -7}, {1, 0}}); L({{5, -7}, {5, 0}}); break;
        }
    }

    /** Сигарета с дымком — знак нижней ячейки. */
    void SmokeSign(FPen& P, FPoint C, float S, FColor Col, float A)
    {
        P.Fill({C + FPoint(-12, 3) * S, C + FPoint(5, 3) * S, C + FPoint(5, 7) * S, C + FPoint(-12, 7) * S}, Col, A);
        P.Fill({C + FPoint(7, 3) * S, C + FPoint(11, 3) * S, C + FPoint(11, 7) * S, C + FPoint(7, 7) * S}, Col, A);
        TArray<FPoint> Wisp;
        for (int32 K = 0; K <= 8; ++K) Wisp.Add(C + FPoint(9 + 3 * FMath::Sin(K * .8f), -K * 1.6f) * S);
        P.Line(Wisp, Col, 2 * S, false, A);
    }

    /** Пачка: три сигареты торчат из-под крышки, полоса и круг цвета марки. S — точек на условную единицу, высота 64. */
    void DrawPack(FPen& P, FPoint C, float S, FColor Tone)
    {
        const FColor Dark = (FLinearColor(Tone) * .45f).ToFColor(true);
        for (int32 K = 0; K < 3; ++K)
        {
            const FPoint At = C + FPoint(-13.f + 10 * K, -40.f + 3 * K) * S;
            P.Box(At - FPoint(1.5f, 1.5f) * S, FPoint(10, 20) * S, InkColor);
            P.Box(At, FPoint(7, 18) * S, FColor(0xD9, 0x9A, 0x55));
            P.Box(At + FPoint(0, 9) * S, FPoint(7, 9) * S, Paper);
        }
        ++P.Layer;
        P.Box(C + FPoint(-22.5f, -26.5f) * S, FPoint(45, 63) * S, InkColor);
        ++P.Layer;
        P.Box(C + FPoint(-19, -23) * S, FPoint(38, 56) * S, Paper);
        P.Box(C + FPoint(-19, -23) * S, FPoint(38, 15) * S, Tone);
        P.Box(C + FPoint(-19, 20) * S, FPoint(38, 13) * S, Tone);
        ++P.Layer;
        TArray<FPoint> Seal;
        for (int32 K = 0; K < 14; ++K) Seal.Add(C + FPoint(0, 6) * S + Dir(K * 360.f / 14) * 9.5f * S);
        P.Fill(Seal, Dark);
        ++P.Layer;
    }

    float Out(float T) { return 1 - FMath::Cube(1 - FMath::Clamp(T, 0.f, 1.f)); }
}

// ---------------------------------------------------------------- Выбор

UObolonWeaponWheelComponent::UObolonWeaponWheelComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
}

int32 UObolonWeaponWheelComponent::SectorFor(EObolonWeaponCategory Kind)
{
    switch (Kind)
    {
    case EObolonWeaponCategory::Throwable: return 5;
    case EObolonWeaponCategory::Melee: case EObolonWeaponCategory::Fists: return 6;
    case EObolonWeaponCategory::Device: return 7;
    default: return FMath::Clamp(int32(Kind), 0, 3);
    }
}

EObolonWeaponCategory UObolonWeaponWheelComponent::KindOf(int32 Index)
{
    static const EObolonWeaponCategory Kinds[Sectors] = {EObolonWeaponCategory::Pistol, EObolonWeaponCategory::Automatic, EObolonWeaponCategory::Shotgun, EObolonWeaponCategory::Rifle,
        EObolonWeaponCategory::Fists, EObolonWeaponCategory::Throwable, EObolonWeaponCategory::Melee, EObolonWeaponCategory::Device};
    return Kinds[FMath::Clamp(Index, 0, Sectors - 1)];
}

AObolonCharacter* UObolonWeaponWheelComponent::Who() const { return Cast<AObolonCharacter>(GetOwner()); }

int32 UObolonWeaponWheelComponent::SectorOf(const FVector2D& At, int32 Was, float Dead, float Slack)
{
    if (At.Size() < Dead) return Was;
    const double A = FMath::RadiansToDegrees(FMath::Atan2(At.X, At.Y)); // от верха по часовой
    if (Was >= 0 && FMath::Abs(FMath::FindDeltaAngleDegrees(double(Was * SectorStep), A)) < SectorStep / 2 + Slack) return Was;
    return (FMath::RoundToInt(A / SectorStep) + Sectors) % Sectors;
}

void UObolonWeaponWheelComponent::BeginPlay()
{
    Super::BeginPlay();
    if (FApp::CanEverRender()) GetWorld()->GetTimerManager().SetTimer(WarmTimer, this, &UObolonWeaponWheelComponent::Warm, .4f, true);
}

void UObolonWeaponWheelComponent::Warm()
{
    const AObolonCharacter* P = Who();
    APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr;
    if (!PC || !PC->IsLocalController() || bOpen) return;
    auto& Loader = UAssetManager::GetStreamableManager();
    if (!Widget)
    {
        if (!Looks)
        {
            TArray<FSoftObjectPath> Paths;
            for (const TCHAR* Name : {TEXT("WBP_WeaponWheel.WBP_WeaponWheel_C"), TEXT("WBP_WeaponWheelSegment.WBP_WeaponWheelSegment_C"), TEXT("WBP_WeaponWheelCenter.WBP_WeaponWheelCenter_C"),
                TEXT("MI_UI_WeaponWheelActive.MI_UI_WeaponWheelActive"), TEXT("MI_UI_WeaponWheelInactive.MI_UI_WeaponWheelInactive"), TEXT("M_UI_WeaponIcon.M_UI_WeaponIcon")})
                Paths.Emplace(FString(TEXT("/Game/Weapons/UI/")) + Name);
            if (!P->Arsenal->Fists.IsNull()) Paths.Add(P->Arsenal->Fists.ToSoftObjectPath());
            Looks = Loader.RequestAsyncLoad(Paths);
        }
        if (Looks && Looks->IsLoadingInProgress()) return;
        Widget = UObolonWeaponWheelWidget::Make(PC);
        if (Widget) Widget->SetVisibility(ESlateVisibility::Collapsed);
        else GetWorld()->GetTimerManager().ClearTimer(WarmTimer);
        return;
    }
    if (Picture && Picture->IsLoadingInProgress()) return;
    Picture.Reset();
    auto* Icons = UObolonWeaponIcons::Get(this);
    if (!Icons) return;
    // Только то, что у героя с собой, и не больше одной картинки за раз.
    Gather();
    for (const auto& Group : Entries)
        for (const FObolonWheelEntry& E : Group)
        {
            if (!E.Weapon || Icons->Has(E.Item)) continue;
            const FSoftObjectPath Path = E.Weapon->WeaponIcon.ToSoftObjectPath();
            if (Path.IsValid() && Path != Asked && !E.Weapon->WeaponIcon.Get()) { Asked = Path; Picture = Loader.RequestAsyncLoad(Path); if (Picture) return; }
            Icons->Find(E.Item);
            return;
        }
    WarmBag(*Icons);
}

// Первое открытие сумки снимало картинки вещей и читало шрифты: кадры в 30 и 126 мс. Одна вещь за раз, заранее.
void UObolonWeaponWheelComponent::WarmBag(UObolonWeaponIcons& Icons)
{
    const AObolonPlayer* P = Cast<AObolonPlayer>(Who()->GetController());
    if (!P || !P->Inventory || P->IsPanelOpen() || UObolonPreload::IsOld(TEXT("bag"))) return;
    if (!bFonts)
    {
        bFonts = true;
        // Заголовки окон и запасной шрифт для знаков, которых нет в Roboto.
        FPen::Measure(TEXT("Сумка \x4E00"), FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 20));
        return;
    }
    if (Icons.Num() > UObolonWeaponIcons::Limit * 3 / 4) return;
    TArray<FObolonPanelRow> Rows;
    TMap<FName, int32> Seen;
    for (const FObolonStack& S : P->Inventory->GetStacks()) if (UObolonInventory::Define(S.ItemID)) Rows.Add(ObolonGoods::Row(S, Seen));
    auto Add = [&Rows](const TArray<FObolonGearItem>& Gear) { for (const FObolonGearItem& G : Gear) if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(G.GearID)) Rows.Add(ObolonGoods::Row(G, *A)); };
    Add(P->Inventory->GetGear());
    Add(Who()->Equipment->GetItems());
    for (const FObolonPanelRow& R : Rows) if (!R.Mesh.IsNull() && !Icons.HasModel(R.Mesh, R.Cells > 1)) { Icons.FindModel(R.Mesh, R.Cells > 1, true); return; }
}

void UObolonWeaponWheelComponent::Press()
{
    bDown = true;
    Since = 0;
    SetComponentTickEnabled(true);
}

void UObolonWeaponWheelComponent::Release()
{
    if (!bDown) return;
    bDown = false;
    if (bOpen) Close(true);
    else if (Since < HoldTime) OnTap.Broadcast();
}

bool UObolonWeaponWheelComponent::CanStay() const
{
    const AObolonCharacter* P = Who();
    const AObolonPlayer* Player = P ? Cast<AObolonPlayer>(P->GetController()) : nullptr;
    const AObolonHUD* Hud = Player ? Cast<AObolonHUD>(Player->GetHUD()) : nullptr;
    return P && P->IsLocallyControlled() && P->Mount->IsOnFoot() && !P->Stats->IsDead() && !P->Effects->IsStunned() && !(Player && Player->IsPanelOpen()) && !(Hud && Hud->IsBigMapOpen());
}

bool UObolonWeaponWheelComponent::Open()
{
    if (bOpen || !CanStay()) return bOpen;
    AObolonCharacter* P = Who();
    Gather();
    bOpen = true;
    bHadFocus = FApp::HasFocus();
    Pointer = FVector2D::ZeroVector;
    P->ReleaseFire();
    if (P->Interaction->IsInteracting()) P->Interaction->CancelInteraction(EObolonInteractionCancel::Menu); // руки заняты выбором оружия
    P->Arsenal->SetBlocked(TEXT("Wheel"), true);
    if (GetNetMode() == NM_Standalone)
    {
        WasSpeed = UGameplayStatics::GetGlobalTimeDilation(this);
        UGameplayStatics::SetGlobalTimeDilation(this, WasSpeed * TimeScale);
        bSlowed = true;
    }
    if (!Widget) Widget = UObolonWeaponWheelWidget::Make(Cast<APlayerController>(P->GetController()));
    if (Widget) Widget->Show(this);
    SetComponentTickEnabled(true);
    return true;
}

void UObolonWeaponWheelComponent::Close(bool bConfirm)
{
    if (!bOpen) return;
    bOpen = false;
    if (bSlowed) UGameplayStatics::SetGlobalTimeDilation(this, WasSpeed);
    bSlowed = false;
    if (Widget) Widget->Hide();
    AObolonCharacter* P = Who();
    if (!P) return;
    P->Arsenal->SetBlocked(TEXT("Wheel"), false);
    const FObolonWheelEntry* E = bConfirm ? GetPick() : nullptr;
    if (!E) return;
    if (!E->Pack.IsNone()) { if (E->bPutOut) P->Smoking->ExtinguishCigarette(); else P->Smoking->LightUp(E->Pack); return; }
    if (!E->Weapon) return;
    P->Smoking->Interrupt(); // выбрал оружие — прикурит потом
    if (E->Item.InstanceID.IsValid()) P->Arsenal->EquipInstance(E->Item.InstanceID);
    else if (E->Weapon->WeaponCategory == EObolonWeaponCategory::Fists) P->Arsenal->Equip(INDEX_NONE);
    else P->Arsenal->EquipSpecial(E->Weapon);
}

void UObolonWeaponWheelComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    // Уровень меняется или персонаж исчез: скорость игры возвращается в любом случае.
    Close(false);
    if (Widget) Widget->RemoveFromParent();
    Super::EndPlay(Reason);
}

void UObolonWeaponWheelComponent::Gather()
{
    const AObolonCharacter* P = Who();
    for (auto& E : Entries) E.Reset();
    Held.Reset();
    auto Put = [this](UObolonWeapon* W, const FObolonWeaponInstance* Item, int32 Count)
    {
        FObolonWheelEntry& E = Entries[SectorFor(W->WeaponCategory)].AddDefaulted_GetRef();
        E.Weapon = W;
        if (Item) E.Item = *Item;
        else E.Item.WeaponID = W->GetWeaponID();
        E.Count = Count;
        Held.Add(W);
    };
    for (const FObolonSlot& S : P->Arsenal->GetSlots()) if (S.Weapon) Put(S.Weapon, &S.Item, -1);
    for (const auto& Pair : UObolonGearLibrary::Get()->GetWeapons())
        if (UObolonWeapon* W = Pair.Value; W && W->IsThrown())
            if (const int32 N = P->Throwing->GetCount(W); N > 0 || (W->Throw.Effect == EObolonThrowEffect::Remote && P->Throwing->CountCharges())) Put(W, nullptr, N);
    if (UObolonWeapon* F = P->Arsenal->Fists.LoadSynchronous()) Put(F, nullptr, -1);
    // Снизу — сигареты: горит — потушить, нет — пачки, что лежат в карманах.
    const AObolonPlayer* Player = Cast<AObolonPlayer>(P->GetController());
    for (const FObolonCigaretteBrand& B : P->Smoking->Brands)
    {
        const bool bLit = P->Smoking->HasCigarette();
        const int32 N = Player ? Player->Inventory->Has(B.ItemID) : 0;
        if (bLit ? P->Smoking->GetBrand() != B.ItemID : N <= 0) continue;
        FObolonWheelEntry& E = Entries[SmokeSector].AddDefaulted_GetRef();
        E.Pack = B.ItemID;
        E.Count = N;
        E.bPutOut = bLit;
    }
    // Открывается на том, что в руках.
    const UObolonWeapon* Now = P->Arsenal->GetWeapon();
    const FGuid Id = P->Arsenal->GetItemId();
    for (int32 I = 0; I < Sectors; ++I)
    {
        Chosen[I] = FMath::Clamp(Chosen[I], 0, FMath::Max(0, Entries[I].Num() - 1));
        const int32 K = Entries[I].IndexOfByPredicate([&](const FObolonWheelEntry& E) { return E.Weapon && (Id.IsValid() ? E.Item.InstanceID == Id : E.Weapon == Now); });
        if (K != INDEX_NONE) { Chosen[I] = K; Sector = I; }
    }
}

void UObolonWeaponWheelComponent::PointAt(const FVector2D& At)
{
    Pointer = At.Size() > 1 ? At.GetSafeNormal() : At;
    const int32 Was = Sector;
    Sector = SectorOf(Pointer, Sector, DeadZone, Hysteresis);
    if (Sector != Was) ObolonState::Play(GetOwner(), TEXT("Switch"), .16f);
}

void UObolonWeaponWheelComponent::Point(const FVector2D& Move) { if (bOpen) PointAt(Pointer + Move * Sensitivity * .045); }
void UObolonWeaponWheelComponent::SetSector(int32 Index) { if (bOpen && Index >= 0 && Index < Sectors) { Sector = Index; const FPoint D = Dir(Index * SectorStep); Pointer = FVector2D(D.X, -D.Y) * .8; } }

void UObolonWeaponWheelComponent::Scroll(int32 By)
{
    const int32 N = Entries[Sector].Num();
    if (!bOpen || N < 2) return;
    Chosen[Sector] = ((Chosen[Sector] + By) % N + N) % N;
    ObolonState::Play(GetOwner(), TEXT("Switch"), .16f);
}

UObolonWeapon* UObolonWeaponWheelComponent::GetThrowable() const
{
    const AObolonCharacter* P = Who();
    UObolonWeapon* First = nullptr;
    // Последнее выбранное в меню, если оно ещё есть, иначе первое, что найдётся.
    for (const int32 I : {SectorFor(EObolonWeaponCategory::Throwable), SectorFor(EObolonWeaponCategory::Device)})
        if (Entries[I].IsValidIndex(Chosen[I]) && P->Throwing->GetCount(Entries[I][Chosen[I]].Weapon) > 0) return Entries[I][Chosen[I]].Weapon;
    for (const auto& Pair : UObolonGearLibrary::Get()->GetWeapons()) if (UObolonWeapon* W = Pair.Value; W && W->IsThrown() && P->Throwing->GetCount(W) > 0 && (!First || W->WeaponCategory < First->WeaponCategory)) First = W;
    return First;
}

void UObolonWeaponWheelComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const float Real = float(FApp::GetDeltaTime()); // игра замедлена, меню — нет
    if (bDown && !bOpen && (Since += Real) >= HoldTime && Since - Real < HoldTime) Open();
    if (bOpen)
    {
        const bool bFocus = FApp::HasFocus();
        if (!CanStay() || (bHadFocus && !bFocus)) { Close(false); bDown = false; }
        else if (const APlayerController* PC = Cast<APlayerController>(Who()->GetController()))
        {
            const FVector2D Stick(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX), PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
            if (Stick.Size() > .3) PointAt(Stick);
        }
    }
    if (!bOpen && !bDown) SetComponentTickEnabled(false);
}

// ---------------------------------------------------------------- Вид

UObolonWeaponWheelWidget::UObolonWeaponWheelWidget(const FObjectInitializer& Init) : Super(Init)
{
    SegmentClass = UObolonWheelSegmentWidget::StaticClass();
    CenterClass = UObolonWheelCenterWidget::StaticClass();
}

UObolonWeaponWheelWidget* UObolonWeaponWheelWidget::Make(APlayerController* Owner) { return Create<UObolonWeaponWheelWidget>(Owner, TEXT("/Game/Weapons/UI/WBP_WeaponWheel.WBP_WeaponWheel_C"), 9); }

void UObolonWeaponWheelWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto Look = [this](FSlateBrush& B, const TCHAR* Path)
    {
        UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (M) { Looks.Add(M); B.SetResourceObject(M); }
        else B = *FCoreStyle::Get().GetBrush("GenericWhiteBox");
    };
    Look(ActiveBrush, TEXT("/Game/Weapons/UI/MI_UI_WeaponWheelActive.MI_UI_WeaponWheelActive"));
    Look(InactiveBrush, TEXT("/Game/Weapons/UI/MI_UI_WeaponWheelInactive.MI_UI_WeaponWheelInactive"));
    if (!WidgetTree || WidgetTree->RootWidget) return; // наследник собрал своё
    if (UClass* C = LoadClass<UObolonWheelSegmentWidget>(nullptr, TEXT("/Game/Weapons/UI/WBP_WeaponWheelSegment.WBP_WeaponWheelSegment_C"), nullptr, LOAD_NoWarn | LOAD_Quiet)) SegmentClass = C;
    if (UClass* C = LoadClass<UObolonWheelCenterWidget>(nullptr, TEXT("/Game/Weapons/UI/WBP_WeaponWheelCenter.WBP_WeaponWheelCenter_C"), nullptr, LOAD_NoWarn | LOAD_Quiet)) CenterClass = C;
    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
    WidgetTree->RootWidget = Root;
    auto Put = [Root](UUserWidget* W)
    {
        W->SetVisibility(ESlateVisibility::HitTestInvisible);
        UOverlaySlot* S = Root->AddChildToOverlay(W);
        S->SetHorizontalAlignment(HAlign_Fill);
        S->SetVerticalAlignment(VAlign_Fill);
    };
    auto* Back = WidgetTree->ConstructWidget<UObolonWheelBackWidget>();
    Back->Wheel = this;
    Put(Back);
    for (int32 I = 0; I < UObolonWeaponWheelComponent::Sectors; ++I)
    {
        auto* W = WidgetTree->ConstructWidget<UObolonWheelSegmentWidget>(SegmentClass);
        W->Index = I;
        W->Wheel = this;
        Put(W);
    }
    auto* C = WidgetTree->ConstructWidget<UObolonWheelCenterWidget>(CenterClass);
    C->Wheel = this;
    Put(C);
}

void UObolonWeaponWheelWidget::Show(const UObolonWeaponWheelComponent* From)
{
    Source = From;
    bShow = true;
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UObolonWeaponWheelWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt); // Slate считает настоящее время, а не замедленное
    Fade = FMath::FInterpConstantTo(Fade, bShow ? 1.f : 0.f, Dt, 1 / FMath::Max(.02f, OpenTime));
    if (!bShow && Fade <= 0 && GetVisibility() != ESlateVisibility::Collapsed) SetVisibility(ESlateVisibility::Collapsed);
}

int32 UObolonWheelBackWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out_, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    const auto* W = Wheel.Get();
    const float Fade = W ? W->GetFade() : 0;
    if (Fade <= 0) return Layer;
    const FVector2f Size = G.GetLocalSize();
    if (W->Blur > 0)
    {
        const float K = W->Blur * Fade;
        const FVector2f Screen = G.GetAbsoluteSize(); // ядро, сила, размер картинки в точках экрана
        FSlateDrawElement::MakePostProcessBlur(Out_, Layer++, G.ToPaintGeometry(), FVector4f(float(FMath::Max(3, FMath::CeilToInt(K * 3) | 1)), FMath::Max(.5f, K), FMath::RoundToFloat(Screen.X), FMath::RoundToFloat(Screen.Y)), 0);
    }
    FPen P{Out_, G, Layer, Fade};
    P.Box(FPoint(0, 0), Size, InkColor, W->Darkness);
    return P.Layer + 1;
}

void UObolonWheelSegmentWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt);
    const auto* W = Wheel.Get();
    const auto* From = W ? W->GetSource() : nullptr;
    Lift = FMath::FInterpTo(Lift, From && From->GetSector() == Index ? 1 : 0, Dt, 18);
}

int32 UObolonWheelSegmentWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out_, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    const auto* W = Wheel.Get();
    const auto* From = W ? W->GetSource() : nullptr;
    if (!From || W->GetFade() <= 0) return Layer;
    const FVector2f Size = G.GetLocalSize();
    const float S = UObolonWeaponWheelWidget::ScaleOf(Size), Fade = W->GetFade(), Grow = .82f + .18f * Out(Fade);
    const auto& List = From->GetEntries(Index);
    const bool bActive = From->GetSector() == Index, bEmpty = List.IsEmpty();
    const EObolonWeaponCategory Kind = UObolonWeaponWheelComponent::KindOf(Index);
    const bool bSmoke = Index == UObolonWeaponWheelComponent::SmokeSector;
    const FLinearColor Base = bSmoke ? FLinearColor(SmokeTone) : ObolonWeaponText::CategoryColor(Kind);
    const FPoint Axis = Dir(Index * SectorStep), C = Size * .5f + Axis * (13 * S * Lift);
    const float R0 = W->Inner * S * Grow, R1 = (W->Outer + 10 * Lift) * S * Grow, Half = SectorStep / 2 - 1.15f;
    FPen P{Out_, G, Layer, Fade};

    auto Mark = [&](FPoint At, float Big, FColor Col, float A) { if (bSmoke) SmokeSign(P, At, Big, Col, A); else Sign(P, Kind, At, Big, Col, A); };

    // Дуга чуть дрожит, как обведённая рукой; дрожь у каждого сектора своя и не меняется.
    FRandomStream Hand(Index * 71 + 5);
    constexpr int32 N = 14;
    TArray<FPoint> Inner, Outer;
    TArray<float> Along;
    for (int32 K = 0; K <= N; ++K)
    {
        const float T = float(K) / N, A = Index * SectorStep + FMath::Lerp(-Half, Half, T);
        const float Shake = K == 0 || K == N ? 0 : Hand.FRandRange(-2.f, 2.f) * S;
        Outer.Add(C + Dir(A) * (R1 + Shake));
        Inner.Add(C + Dir(A) * (R0 + Shake * .5f));
        Along.Add(T);
    }
    auto Band = [&](const FSlateBrush& Brush, FColor Color, float Alpha, FPoint Shift)
    {
        TArray<FSlateVertex> V;
        TArray<SlateIndex> I;
        const FSlateRenderTransform& T = G.GetAccumulatedRenderTransform();
        const FColor Paint = P.Of(Color, Alpha).ToFColor(true);
        for (int32 K = 0; K <= N; ++K)
        {
            V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Inner[K] + Shift, FVector2f(Along[K], 0), Paint));
            V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Outer[K] + Shift, FVector2f(Along[K], 1), Paint));
        }
        for (int32 K = 0; K < N; ++K) for (const int32 Q : {0, 1, 2, 2, 1, 3}) I.Add(SlateIndex(K * 2 + Q));
        FSlateDrawElement::MakeCustomVerts(Out_, P.Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush), V, I, nullptr, 0, 0);
    };
    const FSlateBrush& White = *FCoreStyle::Get().GetBrush("GenericWhiteBox");
    Band(White, FColor::Black, .5f, FPoint(5, 7) * S); // тень, как на плакате
    ++P.Layer;
    const FColor Fill = (bEmpty ? FMath::Lerp(Base.Desaturate(.75f) * .24f, Base * .3f, Lift) : bActive ? Base : Base * .52f).ToFColor(true);
    Band(bActive ? W->ActiveBrush : W->InactiveBrush, Fill, bEmpty ? .82f : .96f, FPoint(0, 0));
    ++P.Layer;
    TArray<FPoint> Edge = Outer;
    for (int32 K = N; K >= 0; --K) Edge.Add(Inner[K]);
    P.Line(Edge, InkColor, (bActive ? 8 : 6) * S, true);
    if (bActive) { ++P.Layer; P.Line(Outer, Paper, 3 * S); }
    ++P.Layer;

    const float Mid = (R0 + R1) / 2;
    const FPoint At = C + Axis * Mid;
    // Знак категории — у внешнего края.
    Mark(C + Axis * (R1 - 27 * S), (bEmpty ? 1.1f : .82f) * S, bActive && !bEmpty ? InkColor : Paper, bEmpty ? .45f : .85f);
    if (bEmpty) return P.Layer;

    const int32 Pick = FMath::Clamp(From->GetChosen(Index), 0, List.Num() - 1);
    const FObolonWheelEntry& E = List[Pick];
    const FPoint Picture = FPoint(172, 86) * S * (1 + .14f * Lift);
    auto* Icons = UObolonWeaponIcons::Get(From);
    const FObolonCigaretteBrand* Brand = E.Pack.IsNone() ? nullptr : From->Who()->Smoking->FindBrand(E.Pack);
    if (Brand) DrawPack(P, At - FPoint(0, 12) * S, S * (1.06f + .16f * Lift), Brand->Color);
    else if (const FSlateBrush* Icon = Icons ? Icons->Find(E.Item) : nullptr)
        FSlateDrawElement::MakeBox(Out_, P.Layer, G.ToPaintGeometry(Picture, FSlateLayoutTransform(At - Picture / 2 - FPoint(0, 10) * S)), Icon, ESlateDrawEffect::None, FLinearColor(1, 1, 1, Fade));
    else Mark(At - FPoint(0, 10) * S, 3 * S, Paper, .9f);
    ++P.Layer;

    // Под картинкой: патроны или количество, полоска состояния, точки экземпляров.
    auto Centered = [&](const FString& Text, FPoint Where, const FSlateFontInfo& F, FColor Color) { const FPoint M = FPen::Measure(Text, F); P.Text(Text, Where - FPoint(M.X / 2, 0), F, Color); };
    FString Line;
    const AObolonCharacter* Man = From->Who();
    if (E.bPutOut) Line = TEXT("Потушить");
    else if (E.Weapon && E.Weapon->IsGun()) Line = FString::Printf(TEXT("%d / %d"), E.Item.CurrentAmmo, Man->Arsenal->GetReserveOf(E.Weapon));
    else if (E.Count >= 0) Line = FString::Printf(TEXT("×%d"), E.Count);
    const FPoint Under = At + FPoint(0, Brand ? 33 : 30) * S;
    if (!Line.IsEmpty()) Centered(Line, Under, P.Font(TEXT("Bold"), 15 * S, InkColor, FMath::RoundToInt(2 * S)), Paper);
    if (E.Item.InstanceID.IsValid())
    {
        const float Part = E.Item.Durability / 100;
        const FPoint Bar = Under + FPoint(-34, 25) * S, Long = FPoint(68, 6) * S;
        P.Box(Bar - FPoint(2, 2) * S, Long + FPoint(4, 4) * S, InkColor);
        P.Box(Bar, FPoint(Long.X * Part, Long.Y), ObolonWeaponText::WearColor(E.Item.GetWear()).ToFColor(true));
    }
    if (List.Num() > 1)
        for (int32 K = 0; K < List.Num(); ++K)
        {
            const FPoint Dot = Under + FPoint((K - (List.Num() - 1) / 2.f) * 13, Brand ? 28 : 41) * S;
            P.Box(Dot - FPoint(5, 4) * S, FPoint(10, 8) * S, InkColor);
            P.Box(Dot - FPoint(3, 2) * S, FPoint(6, 4) * S, K == Pick ? Paper : FColor(0x77, 0x74, 0x6B));
        }
    return P.Layer;
}

int32 UObolonWheelCenterWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out_, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    const auto* W = Wheel.Get();
    const auto* From = W ? W->GetSource() : nullptr;
    if (!From || W->GetFade() <= 0) return Layer;
    const FVector2f Size = G.GetLocalSize();
    const float S = UObolonWeaponWheelWidget::ScaleOf(Size), R = (W->Inner - 14) * S * (.82f + .18f * Out(W->GetFade()));
    const FPoint C = Size * .5f;
    FPen P{Out_, G, Layer, W->GetFade()};
    TArray<FPoint> Disc;
    FRandomStream Hand(9);
    for (int32 K = 0; K < 30; ++K) Disc.Add(C + Dir(K * 12) * (R + Hand.FRandRange(-1.6f, 1.6f) * S));
    P.Fill(Disc, InkColor, .93f);
    ++P.Layer;
    const EObolonWeaponCategory Kind = UObolonWeaponWheelComponent::KindOf(From->GetSector());
    const bool bSmoke = From->GetSector() == UObolonWeaponWheelComponent::SmokeSector;
    const FColor Tint = bSmoke ? SmokeTone : ObolonWeaponText::CategoryColor(Kind).ToFColor(true);
    P.Line(Disc, Tint, 5 * S, true);
    // Куда показывает мышь.
    const FVector2D& At = From->GetPointer();
    if (At.Size() > .08)
    {
        const FPoint D(float(At.X), float(-At.Y)), Way = D.GetSafeNormal(), Side(-Way.Y, Way.X), Tip = C + Way * (R - 6 * S);
        P.Fill({Tip, Tip - Way * 15 * S + Side * 10 * S, Tip - Way * 15 * S - Side * 10 * S}, Tint, .35f + .65f * float(FMath::Min(1., At.Size() / FMath::Max(.05f, From->DeadZone))));
    }
    ++P.Layer;
    auto Centered = [&](const FString& Text, float Y, const TCHAR* Face, float Big, FColor Color, float Wide)
    {
        FSlateFontInfo F = P.Font(Face, Big * S, InkColor, 1);
        FPoint M = FPen::Measure(Text, F);
        if (M.X > Wide * S) { F = P.Font(Face, Big * S * Wide * S / M.X, InkColor, 1); M = FPen::Measure(Text, F); }
        P.Text(Text, C + FPoint(-M.X / 2, Y * S), F, Color);
    };
    const FColor Quiet(0xA6, 0xA0, 0x90);
    Centered((bSmoke ? FString(TEXT("Сигареты")) : ObolonWeaponText::Category(Kind).ToString()).ToUpper(), -103, TEXT("Bold"), 11, Tint, 190);
    const FObolonWheelEntry* E = From->GetPick();
    if (E && !E->Pack.IsNone())
    {
        const AObolonCharacter* Man = From->Who();
        const AObolonPlayer* Player = Cast<AObolonPlayer>(Man->GetController());
        Centered(ObolonText::Item(E->Pack).ToString(), -80, TEXT("Bold"), 20, Paper, 236);
        const int32 Brands = From->GetEntries(From->GetSector()).Num();
        if (E->bPutOut)
        {
            Centered(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(100 * (1 - Man->Smoking->CigaretteBurnProgress))), -26, TEXT("Bold"), 30, Paper, 200);
            Centered(TEXT("осталось"), 14, TEXT("Regular"), 13, Quiet, 200);
            Centered(TEXT("отпустить — потушить"), 45, TEXT("Regular"), 13, Quiet, 230);
            return P.Layer;
        }
        if (Brands > 1) Centered(FString::Printf(TEXT("%d из %d"), From->GetChosen(From->GetSector()) + 1, Brands), -44, TEXT("Regular"), 13, Quiet, 200);
        Centered(TEXT("В пачке"), -20, TEXT("Regular"), 12, Quiet, 200);
        Centered(FString::FromInt(E->Count), -4, TEXT("Bold"), 30, Paper, 200);
        const bool bFire = Player && Player->Inventory->Has(TEXT("Lighter")) > 0;
        Centered(bFire ? TEXT("отпустить — закурить") : TEXT("Нужна зажигалка"), 45, TEXT("Regular"), 13, bFire ? Quiet : FColor(0xE8, 0x9A, 0x4A), 230);
        if (Brands > 1) Centered(TEXT("колесо — другая марка"), 72, TEXT("Regular"), 10, Quiet, 180);
        return P.Layer;
    }
    if (!E || !E->Weapon) { Centered(TEXT("Пусто"), -16, TEXT("Bold"), 22, Quiet, 220); return P.Layer; }
    Centered(E->Weapon->DisplayName.ToString(), -80, TEXT("Bold"), 23, Paper, 236);
    const int32 Many = From->GetEntries(From->GetSector()).Num();
    if (Many > 1) Centered(FString::Printf(TEXT("%d из %d"), From->GetChosen(From->GetSector()) + 1, Many), -44, TEXT("Regular"), 13, Quiet, 200);
    const FObolonWeaponRuntimeStats Now = FObolonWeaponRuntimeStats::Compute(E->Weapon, E->Item);
    const int32 Pellets = E->Weapon->Pellets;
    Centered(TEXT("Урон"), -20, TEXT("Regular"), 12, Quiet, 200);
    Centered(Pellets > 1 ? FString::Printf(TEXT("%d × %d"), FMath::RoundToInt(Now.Damage), Pellets) : FString::FromInt(FMath::RoundToInt(Now.Damage)), -4, TEXT("Bold"), 30, Paper, 200);
    if (E->Item.InstanceID.IsValid())
        Centered(FString::Printf(TEXT("%s, %d%%"), *ObolonWeaponText::Wear(E->Item.GetWear()).ToString(), FMath::RoundToInt(E->Item.Durability)), 45, TEXT("Regular"), 13, ObolonWeaponText::WearColor(E->Item.GetWear()).ToFColor(true), 220);
    else if (E->Count >= 0) Centered(FString::Printf(TEXT("В запасе: %d"), E->Count), 45, TEXT("Regular"), 13, Quiet, 220);
    if (Many > 1) Centered(TEXT("колесо — другой"), 72, TEXT("Regular"), 10, Quiet, 180);
    return P.Layer;
}
