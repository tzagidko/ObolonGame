#include "ObolonVendor.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonInteractPrivate.h"
#include "ObolonInterior.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonDrunk.h"
#include "ObolonPreload.h"
#include "ObolonRider.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonWeaponIcon.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"

using namespace ObolonObj;

const FName AObolonVendor::Money(TEXT("Coupon"));

// ---------------------------------------------------------------- Цены

float UObolonVendorPrices::PriceOf(FName ID) const
{
    if (const float* P = Prices.Find(ID)) return *P;
    if (const FObolonItemDefinition* D = UObolonInventory::Define(ID)) return float(D->Price);
    if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(ID)) return float(A->Price);
    return 0;
}

int32 UObolonVendorPrices::Pay(FName Item, int32 Count) const
{
    const FObolonItemDefinition* D = UObolonInventory::Define(Item);
    const float One = PriceOf(Item);
    if (!D || One <= 0 || Count <= 0 || Item == AObolonVendor::Money || Refuses.Contains(D->Category)) return 0;
    const float* Own = ShareOf.Find(D->Category);
    // Мелочь поштучно может не стоить и талона: тогда ноль, а стопкой — берёт.
    return FMath::RoundToInt32(One * Count * (Own ? *Own : Share));
}

int32 UObolonVendorPrices::Pay(const FObolonWeaponInstance& W) const
{
    const float One = PriceOf(W.WeaponID);
    if (One <= 0) return 0;
    float Sum = One * Share * (.3f + .7f * W.Durability / 100);
    for (const FName A : W.InstalledAttachments) Sum += PriceOf(A) * Share;
    return FMath::Max(1, FMath::FloorToInt32(Sum));
}

int32 UObolonVendorPrices::Pay(const FObolonGearItem& G) const
{
    const float One = PriceOf(G.GearID);
    return One <= 0 ? 0 : FMath::Max(1, FMath::FloorToInt32(One * Share * (.3f + .7f * G.GetShare())));
}

// ---------------------------------------------------------------- Торговец

AObolonVendor::AObolonVendor()
{
    PrimaryActorTick.bCanEverTick = true;
    // Стоит на полу: начало актора — между ступнями.
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Feet")));
    Body = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
    Body->SetupAttachment(GetRootComponent());
    Body->InitCapsuleSize(28, 90);
    Body->SetRelativeLocation(FVector(0, 0, 91));
    Body->SetCollisionProfileName(TEXT("BlockAll"));
    Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Body->SetCanEverAffectNavigation(false);
    ObolonUse::Mark(Body);
}

void AObolonVendor::Setup(const FObolonCellObject& O) { VendorID = O.ObjectId; }

void AObolonVendor::BeginPlay()
{
    Super::BeginPlay();
    Time = FMath::FRand() * 20;
    if (GetNetMode() == NM_DedicatedServer) return;
    Figure = NewObject<UObolonRiderFigure>(this);
    Figure->SetupAttachment(GetRootComponent());
    Figure->RegisterComponent();
    Figure->Build(Profile && !Profile->Body.IsNull() ? Profile->Body : GetDefault<UObolonMountSeat>()->RiderMesh);
    Figure->Hide(); // новая фигура считается видимой; покажет её Tick, когда герой рядом
    Look = GetActorRotation();
    ShowGoods();
    if (!Profile) return;
    if (UStaticMesh* Mesh = Profile->Hatch.LoadSynchronous())
    {
        // Без столкновений: сквозь закрытое окошко по-прежнему видно, что здесь торгуют, и почему закрыто.
        Hatch = NewObject<UStaticMeshComponent>(this);
        Hatch->SetStaticMesh(Mesh);
        Hatch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Hatch->SetMobility(EComponentMobility::Movable);
        Hatch->SetupAttachment(GetRootComponent());
        Hatch->SetRelativeTransform(Profile->HatchAt);
        Hatch->SetRelativeScale3D(FVector(1, 1, .07));
        Hatch->RegisterComponent();
    }
    // Одежда: те же модели на тех же точках тела, что у героя и охраны.
    TArray<FObolonGearPart> Parts = Profile->Look;
    for (const FName Id : Profile->Wears) if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(Id)) Parts.Append(A->Parts);
    const auto& Points = GetDefault<UObolonEquipmentComponent>()->Points;
    for (const FObolonGearPart& Part : Parts)
    {
        UStaticMesh* Mesh = Part.Mesh.LoadSynchronous();
        const FObolonBodyPoint* At = Points.Find(Part.Point);
        if (!Mesh || !At) continue;
        auto* C = NewObject<UStaticMeshComponent>(this);
        C->SetStaticMesh(Mesh);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetMobility(EComponentMobility::Movable);
        if (!Figure->Carry(C, At->Bone, At->At)) { C->DestroyComponent(); continue; }
        C->RegisterComponent();
        C->SetCustomPrimitiveDataFloat(0, .35f);
        C->SetCustomPrimitiveDataVector4(2, FVector4(1, 1, 1, 0));
    }
}

const FObolonStockRow* AObolonVendor::FindRow(FName ID) const
{
    return Profile && Profile->Stock ? Profile->Stock->Rows.FindByPredicate([ID](const FObolonStockRow& R) { return R.ID == ID; }) : nullptr;
}

int32 AObolonVendor::GetLeft(const FObolonStockRow& R) const
{
    if (R.Count <= 0) return -1;
    const int32* N = Left.Find(R.ID);
    const int32* Day = R.Restock > 0 ? SoldOn.Find(R.ID) : nullptr;
    return N && !(Day && Today() - *Day >= R.Restock) ? *N : R.Count;
}

int32 AObolonVendor::Today() const
{
    const AObolonCity* City = AObolonCity::Get(this);
    return City && City->GetSky() ? City->GetSky()->GetState().Days : 0;
}

void AObolonVendor::ShowGoods()
{
    for (USceneComponent* C : Goods) if (IsValid(C)) C->DestroyComponent();
    Goods.Reset();
    ShownDay = Today();
    if (!Profile || !Profile->Stock || GetNetMode() == NM_DedicatedServer) return;
    for (const FObolonStockRow& R : Profile->Stock->Rows)
    {
        const int32 Many = GetLeft(R), N = Many < 0 ? R.Places.Num() : FMath::Min(Many, R.Places.Num());
        for (int32 I = 0; I < N; ++I)
        {
            if (R.Kind == EObolonGoodsKind::Weapon)
            {
                const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(R.ID);
                if (!W) continue;
                auto* D = NewObject<UObolonWeaponDisplayComponent>(this, NAME_None, RF_Transient);
                D->DetailDistance = 900;
                D->SetupAttachment(GetRootComponent());
                D->RegisterComponent();
                D->Show(FObolonWeaponInstance::Make(W, R.Durability));
                // Точка — середина оружия по длине: рукояти у всех в разных местах.
                const FVector C = D->GetBox().GetCenter();
                D->SetRelativeTransform(FTransform(FVector(-C.X, -C.Y, W->IsMelee() ? 0 : -3)) * R.Places[I]);
                Goods.Add(D);
                continue;
            }
            TSoftObjectPtr<UStaticMesh> Soft;
            if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(R.ID)) Soft = A->ShelfMesh.IsNull() && A->Parts.Num() ? A->Parts[0].Mesh : A->ShelfMesh;
            else if (const FObolonItemDefinition* D = UObolonInventory::Define(R.ID)) Soft = D->Mesh;
            UStaticMesh* Mesh = Soft.LoadSynchronous();
            if (!Mesh) continue;
            auto* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
            C->SetStaticMesh(Mesh);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetMobility(EComponentMobility::Movable);
            C->SetCachedMaxDrawDistance(2600);
            C->SetupAttachment(GetRootComponent());
            const FBox B = Mesh->GetBoundingBox();
            C->SetRelativeTransform(FTransform(FVector(-B.GetCenter().X, -B.GetCenter().Y, -B.Min.Z)) * R.Places[I]);
            C->RegisterComponent();
            C->SetCustomPrimitiveDataVector4(2, FVector4(1, 1, 1, 0));
            Goods.Add(C);
        }
    }
}

void AObolonVendor::Warm()
{
    // Первое открытие окна снимало картинки товара и грузило модели: кадр в 35 мс. Одна картинка за четыре кадра незаметна.
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    auto* Icons = UObolonWeaponIcons::Get(this);
    if (!Icons || !P || P->IsPanelOpen() || !Profile || !Profile->Stock || UObolonPreload::IsOld(TEXT("vendor"))) return;
    if (!Profile->Stock->Rows.IsValidIndex(WarmRow) || Icons->Num() > UObolonWeaponIcons::Limit * 3 / 4 || ++WarmWait % 4) return;
    const FObolonStockRow& S = Profile->Stock->Rows[WarmRow];
    bool bDone = true;
    if (S.Kind == EObolonGoodsKind::Weapon)
    {
        if (const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(S.ID)) Icons->Find(FObolonWeaponInstance::Make(W, S.Durability));
    }
    else
    {
        TMap<FName, int32> Seen;
        FObolonPanelRow R;
        if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(S.ID)) R = ObolonGoods::Row(FObolonGearItem::Make(A), *A);
        else if (UObolonInventory::Define(S.ID)) R = ObolonGoods::Row({S.ID, S.Pack, EObolonPocket::None}, Seen);
        bDone = R.Mesh.IsNull() || Icons->FindModel(R.Mesh, R.Cells > 1, true) || !Icons->IsWaiting();
    }
    if (bDone) ++WarmRow;
}

// ---------------------------------------------------------------- Поведение

void AObolonVendor::Tick(float Dt)
{
    Super::Tick(Dt);
    const APawn* Who = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
    const FVector To = Who ? Who->GetActorLocation() + FVector(0, 0, 60) - (GetActorLocation() + FVector(0, 0, 162)) : FVector(1e6);
    const float Off = To.Size();
    // Издалека его не видно: рынок закрыт стенами.
    const bool bNear = Off < 4500;
    if (ShownDay != Today()) ShowGoods(); // за ночь привезли товар
    SetActorTickInterval(bNear ? 0.f : .5f);
    if (Figure)
    {
        if (bNear && !Figure->IsShown()) Figure->Show(this, [this](FObolonRiderPose& P) { return PoseBody(P); });
        else if (!bNear && Figure->IsShown()) Figure->Hide();
    }
    if (!bNear) return;
    if (Off < 1500) Warm();
    Watch(Cast<AObolonCharacter>(Who), Off, Dt);
    Time += Dt;
    const FRotator Way = GetActorRotation();
    const FRotator Want = To.Rotation();
    const float Side = FMath::FindDeltaAngleDegrees(Way.Yaw, Want.Yaw);
    const bool bSees = Off < 750 && FMath::Abs(Side) < 95;
    // Никого нет — опирается на прилавок и посматривает по сторонам. Подошли — выпрямляется и смотрит на покупателя.
    Lean = FMath::FInterpTo(Lean, bTrading || (bSees && Off < 420) ? 0.f : 1.f, Dt, 2.2f);
    const FRotator At = bSees ? FRotator(FMath::Clamp(Want.Pitch, -35.f, 25.f), Way.Yaw + FMath::Clamp(Side, -72.f, 72.f), 0)
                              : FRotator(-9 + 5 * FMath::Sin(Time * .23f), Way.Yaw + 38 * FMath::Sin(Time * .17f) * FMath::Abs(FMath::Sin(Time * .11f)), 0);
    Look = FMath::RInterpTo(Look, At, Dt, bSees ? 5.f : 2.f);
    HandTime = FMath::Max(0.f, HandTime - Dt);
    Hand = FMath::FInterpTo(Hand, HandTime > 0 ? 1.f : 0.f, Dt, 7);
}

FText AObolonVendor::Line(FName What)
{
    const FObolonVendorLines* L = Profile ? Profile->Lines.Find(What) : nullptr;
    if (!L || L->Lines.IsEmpty()) return FText();
    int32& Was = LastLine.FindOrAdd(What, INDEX_NONE);
    int32 I = FMath::RandRange(0, L->Lines.Num() - 1);
    if (I == Was) I = (I + 1) % L->Lines.Num();
    Was = I;
    return L->Lines[I];
}

void AObolonVendor::Talk(FName What)
{
    const FText Text = Line(What);
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (Text.IsEmpty() || !P) return;
    Spoken = What;
    Silent = 0;
    P->Say(FText::Format(FText::FromString(TEXT("{0}: «{1}»")), Profile->Title, Text));
}

FName AObolonVendor::MoodOf(const AObolonCharacter* Who) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (Who && Who->Drunk->GetShown() >= 3 && Profile && Profile->Lines.Contains(TEXT("Drunk"))) return TEXT("Drunk");
    if (Who && Who->Mount->IsRiding()) return TEXT("Mounted");
    return City && (City->GetHours() > 21.5f || City->GetHours() < 5.5f) ? TEXT("Night") : TEXT("Hello");
}

FText AObolonVendor::WhyClosed() const
{
    if (bDark) return T(TEXT("Света нет: заведите генератор"));
    if (bArmed || Shut > .5f) return T(TEXT("Окошко закрыто: уберите оружие"));
    return FText();
}

// Ток, окошко и слова. Всё, чего в профиле нет, его не касается: у торговца на рынке ни генератора, ни окошка.
void AObolonVendor::Watch(const AObolonCharacter* Who, float Off, float Dt)
{
    if (!Profile) return;
    Silent += Dt;
    if (!Profile->Power.IsNone() && (PowerIn -= Dt) <= 0)
    {
        PowerIn = .25f;
        const auto* Rooms = UObolonInteriorSubsystem::Get(this);
        const bool bWas = bDark;
        bDark = Rooms && !Rooms->HasPower(Profile->Power);
        if (bDark != bWas && Off < 1400) { bGreeted = true; Talk(bDark ? TEXT("Dark") : TEXT("Light")); }
    }
    if (Hatch)
    {
        // Достал оружие рядом — ставня вниз сразу. Убрал — подождёт полторы секунды: вдруг снова.
        const UObolonWeapon* W = Who ? Who->Arsenal->GetHandWeapon() : nullptr;
        const bool bGun = W && W->WeaponCategory != EObolonWeaponCategory::Fists && !(W->IsThrown() && W->Throw.Effect == EObolonThrowEffect::None) && Off < 900; // кулаки и пустая бутылка её не пугают
        Calm = bGun ? 0 : Calm + Dt;
        const bool bWas = bArmed;
        bArmed = bGun || (bArmed && Calm < 1.5f);
        if (bArmed != bWas)
        {
            ObolonState::Play(this, bArmed ? TEXT("KioskWindowShut") : TEXT("KioskWindowOpen"), .8f);
            if (bArmed || Off < 900) { bGreeted = true; Talk(bArmed ? TEXT("Armed") : TEXT("Calm")); }
        }
        const float To = bArmed || bDark ? 1.f : 0.f;
        if (Shut != To)
        {
            Shut = FMath::FInterpConstantTo(Shut, To, Dt, 2.4f);
            Hatch->SetRelativeScale3D(FVector(1, 1, FMath::Lerp(.07f, 1.f, FMath::SmoothStep(0.f, 1.f, Shut))));
        }
        if (bTrading && !WhyClosed().IsEmpty()) if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->ClosePanel();
    }
    // Поздоровается один раз; ушёл на полминуты дальше пятнадцати метров — поздоровается снова.
    Away = Off < 1500 ? 0 : Away + Dt;
    if (Away > 30) bGreeted = false;
    if (Who && !bGreeted && Off < 450 && Silent > 2) { bGreeted = true; Talk(bDark ? FName(TEXT("Dark")) : MoodOf(Who)); }
}

bool AObolonVendor::PoseBody(FObolonRiderPose& P) const
{
    const FTransform Feet = GetActorTransform();
    const float Yaw = Feet.Rotator().Yaw, Breath = FMath::Sin(Time * 1.4f);
    P = ObolonRider::Stand(Feet.GetLocation(), Yaw);
    P.Hips += Feet.TransformVectorNoScale(FVector(0, 1.6 * FMath::Sin(Time * .29f), .25 * Breath));
    P.Body.Pitch += .5f * Breath;
    const FVector Edge = Profile ? Profile->Counter : FVector(46, 0, 100);
    ObolonRider::LeanOver(P, FTransform(Feet.Rotator(), Feet.TransformPosition(Edge)), Time, Lean);
    // Рука к прилавку: взял деньги, подал товар.
    ObolonRider::Reach(P, Feet.TransformPosition(Edge + FVector(14, 16, 8)), Yaw, Hand);
    const float Side = FMath::FindDeltaAngleDegrees(Yaw, Look.Yaw);
    P.Body.Yaw += Side * .3f * (1 - Lean);
    P.Head = FRotator(Look.Pitch, Look.Yaw, 0);
    return true;
}

void AObolonVendor::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    // Между ним и покупателем прилавок, поэтому достаёт дальше обычного.
    Base(D, VendorID, Profile ? Profile->Title : T(TEXT("Торговец")), S.PriorityTrade, S.UsualDistance + 60);
    ObolonUse::Fill(D, TEXT("Trade.Open"), EObolonInteractionType::Trade, T(TEXT("Торговать")));
    if (!Profile || !Profile->Stock || !Profile->Prices) ObolonUse::Deny(D, T(TEXT("Закрыто")));
    else if (const FText Why = WhyClosed(); !Why.IsEmpty()) ObolonUse::Deny(D, Why);
}

void AObolonVendor::OnUsed_Implementation(AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P || !Profile || !Profile->Stock || !Profile->Prices) return;
    if (const FText Why = WhyClosed(); !Why.IsEmpty()) { Deny(Why); if (bDark) Talk(TEXT("Dark")); return; }
    Said = Line(MoodOf(Cast<AObolonCharacter>(User)));
    if (Said.IsEmpty()) Said = Profile->Hello;
    bGreeted = true;
    Bulk = 0;
    Tab = 0;
    bTrading = true;
    ObolonState::Play(this, TEXT("Trade"), .7f);
    P->OpenPanel(this);
}

void AObolonVendor::PanelClosed() { bTrading = false; }

// ---------------------------------------------------------------- Окно

FText AObolonVendor::NameOf(EObolonGoodsKind Kind)
{
    static const TCHAR* Names[] = {TEXT("Оружие"), TEXT("Боеприпасы"), TEXT("Медицина"), TEXT("Сигареты"), TEXT("Рюкзаки"), TEXT("Экипировка"), TEXT("Модификации"), TEXT("Еда"), TEXT("Инструменты"), TEXT("Напитки"), TEXT("Корм лошади")};
    return T(Names[FMath::Clamp(int32(Kind), 0, int32(UE_ARRAY_COUNT(Names)) - 1)]);
}

TArray<int32> AObolonVendor::GetTabs() const
{
    TArray<int32> Out;
    if (Profile && Profile->Stock) for (const FObolonStockRow& R : Profile->Stock->Rows) Out.AddUnique(int32(R.Kind));
    Out.Sort();
    if (Bought.Stacks.Num() || Bought.Weapons.Num() || Bought.Gear.Num()) Out.Add(-1);
    return Out;
}

void AObolonVendor::SetTab(int32 To) { Tab = FMath::Clamp(To, 0, FMath::Max(0, GetTabs().Num() - 1)); }

void AObolonVendor::FillPage(FObolonPanelPage& Page) const
{
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    const auto* Who = P ? Cast<AObolonCharacter>(P->GetPawn()) : nullptr;
    if (!Who || !Profile || !Profile->Stock || !Profile->Prices) return;
    const UObolonInventory& Bag = *P->Inventory;
    const UObolonVendorPrices& Cost = *Profile->Prices;
    const int32 Have = Bag.Has(Money);
    auto Tag = [](int32 N) { return N > 0 ? FText::AsNumber(N) : FText(); };
    auto Of = [](int32 N) { return FString::Printf(TEXT("%s тал."), *FText::AsNumber(N).ToString()); };
    Page.Title = Profile->Title;
    Page.Text = FText::FromString(Said.ToString() + TEXT("\n") + ObolonGoods::Load(Bag, *Who->Stats).ToString());
    Page.Foot = FText::FromString(FString::Printf(TEXT("Талонов: %s"), *FText::AsNumber(Have).ToString()));
    Page.Heads[0] = T(TEXT("На прилавке"));
    Page.Heads[1] = T(TEXT("С собой: за сколько возьмёт"));
    Page.MoveVerb = T(TEXT("Следующий раздел"));
    const TArray<int32> Tabs = GetTabs();
    for (const int32 K : Tabs) Page.Tabs.Add(K < 0 ? T(TEXT("Проданное")) : NameOf(EObolonGoodsKind(K)));
    Page.Tab = Tabs.IsValidIndex(Tab) ? Tab : 0;
    const int32 Now = Tabs.IsValidIndex(Page.Tab) ? Tabs[Page.Tab] : 0;
    const bool bBack = Now < 0;
    Page.Verb = bBack ? T(TEXT("Выкупить")) : T(TEXT("Купить"));
    const bool bPiece = Now == int32(EObolonGoodsKind::Weapon) || Now == int32(EObolonGoodsKind::Backpack) || Now == int32(EObolonGoodsKind::Gear) || Now == int32(EObolonGoodsKind::Mods);
    Page.AllVerb = bBack || bPiece ? FText() : T(TEXT("Купить пять"));
    Page.OtherVerb = T(TEXT("Продать"));
    Page.OtherAllVerb = T(TEXT("Продать всю стопку"));

    auto& Shelf = Page.Rows[0];
    FObolonPanelGroup Group;
    Group.Title = Page.Tabs.IsValidIndex(Page.Tab) ? Page.Tabs[Page.Tab] : FText();
    Group.Cells = 0;
    if (bBack) Group.Note = T(TEXT("за те же деньги"));
    Page.Groups[0].Add(Group);
    if (bBack)
    {
        TMap<FName, int32> Seen;
        for (const FObolonWeaponInstance& W : Bought.Weapons) if (const UObolonWeapon* K = W.GetWeapon())
        {
            FObolonPanelRow& R = Shelf.AddDefaulted_GetRef();
            R.Id = ObolonRow::Of(W.InstanceID); R.Name = K->DisplayName; R.Look = W; R.Cells = FMath::Max(1, UObolonInventory::SizeOf(K));
            const int32 N = Cost.Pay(W);
            R.Tag = Tag(N); R.bEnabled = Have >= N; R.Info = FText::FromString(FString::Printf(TEXT("%s · %.0f %% · %s"), *K->DisplayName.ToString(), W.Durability, *Of(N)));
        }
        for (const FObolonGearItem& G : Bought.Gear) if (const UObolonArmor* A = G.GetArmor())
        {
            FObolonPanelRow& R = Shelf.Add_GetRef(ObolonGoods::Row(G, *A));
            const int32 N = Cost.Pay(G);
            R.Tag = Tag(N); R.bEnabled = Have >= N; R.Info = FText::FromString(R.Info.ToString() + TEXT(" · ") + Of(N));
        }
        for (const FObolonStack& S : Bought.Stacks)
        {
            FObolonPanelRow& R = Shelf.Add_GetRef(ObolonGoods::Row(S, Seen));
            const int32 N = Cost.Pay(S.ItemID, S.Count);
            R.Tag = Tag(N); R.bEnabled = Have >= N; R.Info = FText::FromString(ObolonText::Item(S.ItemID, S.Count).ToString() + TEXT(" · ") + Of(N));
        }
    }
    else for (const FObolonStockRow& S : Profile->Stock->Rows)
    {
        const int32 Many = GetLeft(S), N = Cost.Ask(S.ID, S.Pack);
        if (int32(S.Kind) != Now || !Many || N <= 0) continue;
        FObolonPanelRow R;
        if (S.Kind == EObolonGoodsKind::Weapon)
        {
            const UObolonWeapon* K = UObolonGearLibrary::Get()->FindWeapon(S.ID);
            if (!K) continue;
            R.Name = K->DisplayName;
            R.Look = FObolonWeaponInstance::Make(K, S.Durability);
            R.Look.InstanceID = FGuid::NewDeterministicGuid(S.ID.ToString());
            R.Cells = FMath::Max(1, UObolonInventory::SizeOf(K));
            R.Info = FText::FromString(FString::Printf(TEXT("%s · состояние %.0f %% · %s"), *K->DisplayName.ToString(), S.Durability, *ObolonWeaponText::Ammo(K->AmmoType).ToString()));
        }
        else if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(S.ID)) R = ObolonGoods::Row(FObolonGearItem::Make(A), *A);
        else if (UObolonInventory::Define(S.ID)) { TMap<FName, int32> Seen; R = ObolonGoods::Row({S.ID, S.Pack, EObolonPocket::None}, Seen); }
        else continue;
        R.Id = S.ID;
        R.Count = S.Pack;
        R.Tag = Tag(N);
        R.bEnabled = Have >= N;
        R.Info = FText::FromString(Of(N) + (Many > 0 ? FString::Printf(TEXT(" · осталось %d"), Many) : FString()) + TEXT(" · ") + R.Info.ToString());
        Shelf.Add(R);
    }
    // Своё: сверху то, что надето и висит на ремнях, ниже — карманы и рюкзак.
    ObolonGoods::Body(Bag, *Who, Page, 1, false);
    ObolonGoods::Fill(Bag, Page, 1);
    for (FObolonPanelRow& R : Page.Rows[1])
    {
        const FGuid Id = ObolonRow::Id(R.Id);
        int32 N = 0;
        if (Id.IsValid())
        {
            if (const int32 I = Bag.IndexOf(Id); I != INDEX_NONE) N = Cost.Pay(Bag.GetWeapons()[I].Item);
            else if (const FObolonGearItem* G = Bag.GetGear().FindByPredicate([&](const FObolonGearItem& X) { return X.InstanceID == Id; })) N = Cost.Pay(*G);
            else for (const EObolonGearSlot Slot : UObolonEquipmentComponent::Wearable()) if (const FObolonGearItem* On = Who->Equipment->GetWorn(Slot); On && On->InstanceID == Id) N = Cost.Pay(*On);
        }
        else if (const FObolonStack* S = ObolonGoods::Find(Bag, R.Id)) N = Cost.Pay(S->ItemID, S->Count);
        R.bEnabled = N > 0;
        R.Tag = Tag(N);
        if (N > 0 && Page.Groups[1][R.Group].Cells < 0) R.Note = FText::FromString(R.Note.ToString() + TEXT(" · ") + Of(N));
        if (!R.Info.IsEmpty()) R.Info = FText::FromString((N > 0 ? TEXT("Даст ") + Of(N) : FString(TEXT("Не возьмёт"))) + TEXT(" · ") + R.Info.ToString());
    }
}

// ---------------------------------------------------------------- Обмен

bool AObolonVendor::Deny(const FText& Why) const
{
    Say(this, Why);
    ObolonState::Play(this, TEXT("Deny"), .5f);
    return false;
}

void AObolonVendor::Done(const FText& Text)
{
    bTouched = true;
    Said = Text;
    HandTime = .55f;
    ObolonState::Play(this, TEXT("Trade"), .45f);
}

bool AObolonVendor::Pick(int32 Column, FName Row, bool bAll, AActor* User)
{
    if (Column) Sell(Row, bAll, User);
    else if (const TArray<int32> Tabs = GetTabs(); Tabs.IsValidIndex(Tab) && Tabs[Tab] < 0) BuyBack(Row, User);
    else Buy(Row, bAll ? 5 : 1, User);
    SetTab(Tab); // выкупили последнее — раздел исчез
    return true;
}

bool AObolonVendor::Give(const FObolonStockRow& R, AObolonCharacter& Who)
{
    UObolonInventory* Bag = BagOf(this);
    if (R.Kind == EObolonGoodsKind::Weapon)
    {
        const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(R.ID);
        return W && (Who.Arsenal->AddInstance(FObolonWeaponInstance::Make(W, R.Durability), false) || Deny(T(TEXT("Нет свободного крепления для этого оружия"))));
    }
    if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(R.ID))
    {
        FObolonGearItem G = FObolonGearItem::Make(A);
        G.Durability = A->MaxDurability * R.Durability / 100;
        return (!Who.Equipment->GetWorn(A->Slot) ? Who.Equipment->Wear(G) : Bag->AddGear(G)) || Deny(T(TEXT("Нет места: это уже надето, а в рюкзак не помещается")));
    }
    if (Bag->Room(R.ID) < R.Pack) return Deny(Bag->WhyNot(R.ID));
    return Bag->Add(R.ID, R.Pack) == R.Pack;
}

bool AObolonVendor::Buy(FName ID, int32 Times, AActor* User)
{
    auto* Who = Cast<AObolonCharacter>(User);
    UObolonInventory* Bag = BagOf(this);
    const FObolonStockRow* R = FindRow(ID);
    if (!Who || !Bag || !R || !Profile->Prices) return false;
    const int32 Cost = Profile->Prices->Ask(ID, R->Pack);
    int32 N = 0;
    for (; Cost > 0 && N < Times && GetLeft(*R); ++N)
    {
        if (Bag->Has(Money) < Cost)
        {
            if (N) break;
            if (const FText Own = Line(TEXT("Poor")); !Own.IsEmpty()) Said = Own;
            return Deny(T(TEXT("Не хватает талонов")));
        }
        // Сначала товар: не поместился — талоны остаются.
        if (!Give(*R, *Who)) { if (const FText Own = N ? FText() : Line(TEXT("Full")); !Own.IsEmpty()) Said = Own; break; }
        verify(Bag->Remove(Money, Cost));
        if (const int32 Many = GetLeft(*R); Many > 0) { Left.Add(ID, Many - 1); SoldOn.Add(ID, Today()); }
    }
    if (!N) return false;
    ObolonState::Play(this, ObolonText::ItemSound(ID), .6f);
    Bulk += N;
    const FText Own = Line(Bulk >= 6 ? TEXT("Bulk") : TEXT("Buy"));
    const FString Paid = FString::Printf(TEXT("Куплено за %d. "), Cost * N);
    Done(FText::FromString(Paid + (Own.IsEmpty() ? FString(TEXT("Ещё что-нибудь?")) : Own.ToString())));
    if (R->Count > 0) ShowGoods();
    return true;
}

bool AObolonVendor::Sell(FName Row, bool bAll, AActor* User)
{
    auto* Who = Cast<AObolonCharacter>(User);
    UObolonInventory* Bag = BagOf(this);
    const UObolonVendorPrices* Cost = Profile ? Profile->Prices.Get() : nullptr;
    if (!Who || !Bag || !Cost) return false;
    int32 Sum = 0;
    const FText No = T(TEXT("Этого торговец не возьмёт"));
    if (const FGuid Id = ObolonRow::Id(Row); Id.IsValid())
    {
        FObolonWeaponInstance W;
        FObolonGearItem G;
        if (const FObolonSlot* S = Bag->FindWeapon(Id))
        {
            Sum = Cost->Pay(S->Item);
            if (!Sum) return Deny(No);
            if (!Who->Arsenal->TakeInstance(Id, W)) return Deny(T(TEXT("Сейчас это оружие не отдать")));
            Bought.Weapons.Add(W);
        }
        else if (Bag->RemoveGear(Id, G))
        {
            Sum = Cost->Pay(G);
            if (!Sum || G.Inside.Num()) { Bag->AddGear(G); return Deny(Sum ? T(TEXT("Сначала выньте вещи")) : No); }
            Bought.Gear.Add(G);
        }
        else
        {
            for (const EObolonGearSlot Slot : UObolonEquipmentComponent::Wearable())
            {
                const FObolonGearItem* On = Who->Equipment->GetWorn(Slot);
                if (!On || On->InstanceID != Id) continue;
                Sum = Cost->Pay(*On);
                if (!Sum) return Deny(No);
                if (!Who->Equipment->TakeOff(Slot, G)) return false;
                // Рюкзак с вещами не продаётся: вместе с ним ушло бы всё, что внутри.
                if (G.Inside.Num()) { Who->Equipment->Wear(G); return Deny(T(TEXT("Сначала выньте из него вещи"))); }
                Bought.Gear.Add(G);
                break;
            }
            if (!Sum) return false;
        }
    }
    else
    {
        const FObolonStack* S = ObolonGoods::Find(*Bag, Row);
        if (!S) return false;
        const FName Item = S->ItemID;
        // Патроны поштучно не продают.
        const int32 N = bAll || UObolonInventory::IsAmmo(Item) ? S->Count : 1;
        Sum = Cost->Pay(Item, N);
        if (!Sum) return Deny(Cost->Pay(Item, S->Count) ? T(TEXT("Поштучно не берёт: продайте всю стопку")) : No);
        if (!Bag->Remove(Item, N)) return false;
        Bought.Add(Item, N);
    }
    Bag->Add(Money, Sum);
    const FText Own = Line(TEXT("Sell"));
    Done(Own.IsEmpty() ? FText::FromString(FString::Printf(TEXT("Взял. Держи %d."), Sum)) : FText::Format(Own, FText::AsNumber(Sum)));
    return true;
}

bool AObolonVendor::BuyBack(FName Row, AActor* User)
{
    auto* Who = Cast<AObolonCharacter>(User);
    UObolonInventory* Bag = BagOf(this);
    const UObolonVendorPrices* Cost = Profile ? Profile->Prices.Get() : nullptr;
    if (!Who || !Bag || !Cost) return false;
    const FText Poor = T(TEXT("Не хватает талонов"));
    int32 Sum = 0;
    if (const FGuid Id = ObolonRow::Id(Row); Id.IsValid())
    {
        if (const int32 I = Bought.Weapons.IndexOfByPredicate([&](const FObolonWeaponInstance& W) { return W.InstanceID == Id; }); I != INDEX_NONE)
        {
            Sum = Cost->Pay(Bought.Weapons[I]);
            if (Bag->Has(Money) < Sum) return Deny(Poor);
            if (!Who->Arsenal->AddInstance(Bought.Weapons[I], false)) return Deny(T(TEXT("Нет свободного крепления для этого оружия")));
            Bought.Weapons.RemoveAt(I);
        }
        else if (const int32 K = Bought.Gear.IndexOfByPredicate([&](const FObolonGearItem& G) { return G.InstanceID == Id; }); K != INDEX_NONE)
        {
            const UObolonArmor* A = Bought.Gear[K].GetArmor();
            Sum = Cost->Pay(Bought.Gear[K]);
            if (Bag->Has(Money) < Sum) return Deny(Poor);
            if (!A || !(!Who->Equipment->GetWorn(A->Slot) ? Who->Equipment->Wear(Bought.Gear[K]) : Bag->AddGear(Bought.Gear[K]))) return Deny(T(TEXT("Нет места")));
            Bought.Gear.RemoveAt(K);
        }
        else return false;
    }
    else
    {
        FString Name = Row.ToString(), Number;
        const FName Item(*(Name.Split(TEXT("#"), &Name, &Number) ? Name : Row.ToString()));
        int32 Skip = FCString::Atoi(*Number);
        const int32 I = Bought.Stacks.IndexOfByPredicate([&](const FObolonStack& S) { return S.ItemID == Item && Skip-- <= 0; });
        if (I == INDEX_NONE) return false;
        const int32 N = Bought.Stacks[I].Count;
        Sum = Cost->Pay(Item, N);
        if (Bag->Has(Money) < Sum) return Deny(Poor);
        if (Bag->Room(Item) < N || Bag->Add(Item, N) != N) return Deny(Bag->WhyNot(Item));
        Bought.Stacks.RemoveAt(I);
    }
    verify(Bag->Remove(Money, Sum));
    Done(FText::FromString(FString::Printf(TEXT("Забирай обратно. С тебя %d."), Sum)));
    return true;
}

// ---------------------------------------------------------------- Запись

void AObolonVendor::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonVendorSaveState S;
    if (ObolonState::Unpack(Saved, S)) { bTouched = true; Left = S.Left; SoldOn = S.SoldOn; Bought = S.Bought; }
    else { bTouched = false; Left.Reset(); SoldOn.Reset(); Bought = FObolonStashState(); }
    if (HasActorBegunPlay()) ShowGoods();
}

void AObolonVendor::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonVendorSaveState S;
    S.VendorID = VendorID;
    S.Left = Left;
    S.SoldOn = SoldOn;
    S.Bought = Bought;
    ObolonState::Pack(S, Saved);
}
