// Проверка торговца Минского рынка (этап 7.5): ассортимент, цены, покупка, продажа, выкуп, товар на прилавке, сохранение.
// Часть: -ProbePart=Trade (Tools\MeasureJump.ps1 -City -Only Trade).
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonVendor.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonProbeTrade
{
    const FName TraderId(TEXT("MKT.Vendor"));
    struct FTradeMem { FGuid Id; int32 Money = 0, Shown = 0, Left = 0; };
    static AObolonVendor* Trader(const UObject* W) { return Cast<AObolonVendor>(W->GetWorld()->GetSubsystem<UObolonWorldRegistrySubsystem>()->GetCellObjectActor(TraderId)); }
    static UObolonInventory* Empty(AObolonCharacter* Who, int32 Coupons)
    {
        UObolonInventory* Bag = AObolonPlayer::Get(Who)->Inventory;
        TArray<FGuid> Guns;
        for (const FObolonSlot& S : Bag->GetWeapons()) Guns.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : Guns) Who->Arsenal->TakeInstance(Id, Out);
        Bag->Clear();
        Who->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Backpack")))});
        Bag->Add(AObolonVendor::Money, Coupons);
        return Bag;
    }
}

void AObolonProbe::AddTradeChecks()
{
    using namespace ObolonProbeTrade;
    TSharedRef<FTradeMem> Mem = MakeShared<FTradeMem>();
    auto Now = [](float) { return true; };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1.2f) || Late(T); };
    Then([this]
    {
        const FTransform* At = nullptr;
        const FObolonCellObject* O = GetWorld()->GetSubsystem<UObolonWorldRegistrySubsystem>()->FindObject(TraderId);
        if (O) At = &O->Transform;
        Check(TEXT("Торговец есть в реестре города"), At != nullptr, At ? At->GetLocation().ToCompactString() : TEXT("нет"));
        if (At) City->PlaceAt(Me(), At->TransformPosition(FVector(160, 0, 0)), FRotator(0, At->Rotator().Yaw + 180, 0));
    }, Ready);
    Then([this]
    {
        AObolonVendor* V = Trader(this);
        if (!V || !V->Profile || !V->Profile->Stock || !V->Profile->Prices) { Check(TEXT("Торговец на месте"), false, V ? TEXT("нет данных") : TEXT("нет актора")); return; }
        int32 Many = 0;
        for (TActorIterator<AObolonVendor> It(GetWorld()); It; ++It) Many += FVector::Dist(It->GetActorLocation(), V->GetActorLocation()) < 3000; // бабка в ларьке — своя, во дворе
        // Не только «показан»: голова там, где у стоящего за прилавком человека.
        FTransform Head;
        const bool bBody = V->GetFigure() && V->GetFigure()->IsShown() && V->GetFigure()->FindBone(TEXT("head"), Head);
        const FVector Off = Head.GetLocation() - V->GetActorLocation();
        Check(TEXT("Торговец один, стоит за прилавком и виден"), Many == 1 && bBody && Off.Size2D() < 60 && Off.Z > 120 && Off.Z < 185, FString::Printf(TEXT("%d, голова %s"), Many, *Off.ToCompactString()));
        // Своя модель на скелете героя: другой скелет сломал бы позы.
        const auto* Own = V->GetFigure() && V->GetFigure()->GetBody() ? Cast<USkeletalMesh>(V->GetFigure()->GetBody()->GetSkinnedAsset()) : nullptr;
        const USkeletalMesh* Hero = GetDefault<UObolonMountSeat>()->RiderMesh.LoadSynchronous();
        Check(TEXT("Торговец — отдельная модель на скелете героя"), Own && Hero && Own != Hero && Own->GetSkeleton() == Hero->GetSkeleton() && Own->GetMaterials().Num() == 2, Own ? Own->GetPathName() : TEXT("модели нет"));
        const UObolonVendorPrices& Cost = *V->Profile->Prices;
        TSet<EObolonGoodsKind> Kinds;
        FString Bad;
        auto* Lib = UObolonGearLibrary::Get();
        for (const FObolonStockRow& R : V->Profile->Stock->Rows)
        {
            Kinds.Add(R.Kind);
            const int32 Ask = Cost.Ask(R.ID, R.Pack);
            const bool bGun = R.Kind == EObolonGoodsKind::Weapon;
            int32 Pay = 0;
            if (bGun) { if (const auto* W = Lib->FindWeapon(R.ID)) Pay = Cost.Pay(FObolonWeaponInstance::Make(W, 100)); else Bad += R.ID.ToString() + TEXT(" нет такого; "); }
            else if (const auto* A = Lib->FindArmor(R.ID)) Pay = Cost.Pay(FObolonGearItem::Make(A));
            else if (UObolonInventory::Define(R.ID)) Pay = FMath::Max(Cost.Pay(R.ID, R.Pack), Cost.Pay(R.ID, 1) * R.Pack);
            else Bad += R.ID.ToString() + TEXT(" нет такого; ");
            if (Ask <= 0) Bad += R.ID.ToString() + TEXT(" без цены; ");
            // Купить и тут же продать дороже нельзя.
            if (Pay > Ask) Bad += FString::Printf(TEXT("%s: просит %d, даёт %d; "), *R.ID.ToString(), Ask, Pay);
        }
        Check(TEXT("Ассортимент: все девять разделов, у всего есть цена, перепродать с выгодой нельзя"), Bad.IsEmpty() && Kinds.Num() == 9, Bad.IsEmpty() ? FString::Printf(TEXT("%d разделов, %d строк"), Kinds.Num(), V->Profile->Stock->Rows.Num()) : Bad);
        Check(TEXT("Товар лежит на прилавке и висит на стене"), V->CountShown() >= 40, FString::FromInt(V->CountShown()));
    }, Now);
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        if (!V) return;
        UObolonInventory* Bag = Empty(Me(), 3);
        const bool bPoor = !V->Buy(TEXT("AmmoRifle"), 1, Me()) && Bag->Has(AObolonVendor::Money) == 3 && !Bag->GetRounds(TEXT("AmmoRifle"));
        Check(TEXT("Покупка: без денег ничего не продаёт"), bPoor, FString::Printf(TEXT("талонов %d"), Bag->Has(AObolonVendor::Money)));
        Bag = Empty(Me(), 500);
        const UObolonVendorPrices& Cost = *V->Profile->Prices;
        int32 Must = 500;
        FString Bad;
        for (const TCHAR* Id : {TEXT("AmmoRifle"), TEXT("CigObrii"), TEXT("Bandage"), TEXT("Lighter"), TEXT("Canned")})
        {
            const FObolonStockRow* R = V->FindRow(Id);
            auto Count = [Bag](FName What) { return UObolonInventory::IsAmmo(What) ? Bag->GetRounds(What) : Bag->Has(What); };
            const int32 Had = Count(Id);
            const bool bGot = R && V->Buy(Id, 1, Me());
            if (!bGot || Count(Id) != Had + R->Pack) Bad += FString::Printf(TEXT("%s: было %d, стало %d; "), Id, Had, Count(Id));
            if (R) Must -= Cost.Ask(Id, R->Pack);
        }
        Check(TEXT("Покупка: патроны, сигареты, бинт, зажигалка, консервы"), Bad.IsEmpty() && Bag->Has(AObolonVendor::Money) == Must, Bad + FString::Printf(TEXT("осталось %d, должно %d"), Bag->Has(AObolonVendor::Money), Must));
        Mem->Shown = V->CountShown();
        const FObolonStockRow* Gun = V->FindRow(TEXT("Makarov"));
        const bool bFirst = Gun && V->Buy(TEXT("Makarov"), 1, Me());
        Mem->Left = Gun ? V->GetLeft(*Gun) : -9;
        Mem->Id = Bag->GetWeapons().Num() ? Bag->GetWeapons()[0].Item.InstanceID : FGuid();
        Check(TEXT("Покупка: пистолет ушёл со стены к герою"), bFirst && Mem->Id.IsValid() && Mem->Left == Gun->Count - 1 && V->CountShown() == Mem->Shown - 1, FString::Printf(TEXT("осталось %d, моделей %d → %d"), Mem->Left, Mem->Shown, V->CountShown()));
        // Места нет — деньги остаются.
        while (Bag->Add(TEXT("Metal"), 1) == 1) {}
        const int32 Before = Bag->Has(AObolonVendor::Money), Packs = Bag->Has(TEXT("FirstAid"));
        Check(TEXT("Покупка: в полную сумку не продаёт, талоны на месте"), !V->Buy(TEXT("FirstAid"), 1, Me()) && Bag->Has(AObolonVendor::Money) == Before && Bag->Has(TEXT("FirstAid")) == Packs, FString::Printf(TEXT("талонов %d"), Before));
        Bag->Remove(TEXT("Metal"), Bag->Has(TEXT("Metal")));
    }, Ready);
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        if (!V) return;
        UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        const UObolonVendorPrices& Cost = *V->Profile->Prices;
        auto Money = [Bag] { return Bag->Has(AObolonVendor::Money); };
        // Находка.
        Bag->Add(TEXT("Watch"), 1);
        int32 Was = Money();
        const bool bWatch = V->Sell(TEXT("Watch"), false, Me()) && !Bag->Has(TEXT("Watch")) && Money() == Was + Cost.Pay(TEXT("Watch"), 1) && Money() > Was;
        Check(TEXT("Продажа: часы за деньги"), bWatch, FString::Printf(TEXT("+%d"), Money() - Was));
        // Ключи и сами деньги не берёт.
        Bag->Add(TEXT("KeyMarket"), 1);
        Was = Money();
        Check(TEXT("Продажа: ключи и талоны не берёт"), !V->Sell(TEXT("KeyMarket"), false, Me()) && !V->Sell(AObolonVendor::Money, true, Me()) && Bag->Has(TEXT("KeyMarket")) == 1 && Money() == Was, TEXT("да"));
        // Оружие: тот же экземпляр туда и обратно за те же деньги.
        const FName Row(*Mem->Id.ToString(EGuidFormats::Digits));
        FObolonWeaponInstance Gun = Bag->GetWeapons().Num() ? Bag->GetWeapons()[0].Item : FObolonWeaponInstance();
        Was = Money();
        const bool bSold = V->Sell(Row, false, Me()) && !Bag->GetWeapons().Num() && V->GetBought().Weapons.Num() == 1;
        const int32 Got = Money() - Was;
        FObolonPanelPage Page;
        V->SetTab(99);
        V->FillPage(Page);
        const bool bListed = Page.Rows[0].ContainsByPredicate([Row](const FObolonPanelRow& R) { return R.Id == Row; });
        const bool bBack = V->Pick(0, Row, false, Me()) && Bag->GetWeapons().Num() == 1 && Bag->GetWeapons()[0].Item == Gun && Money() == Was && !V->GetBought().Weapons.Num();
        Check(TEXT("Продажа и выкуп: тот же пистолет, те же деньги"), bSold && bListed && bBack && Got > 0, FString::Printf(TEXT("+%d, в списке %d, вернулся %d"), Got, int32(bListed), int32(bBack)));
        // Рюкзак с вещами.
        const FObolonGearItem* Pack = Me()->Equipment->GetWorn(EObolonGearSlot::Back);
        const FName PackRow = Pack ? FName(*Pack->InstanceID.ToString(EGuidFormats::Digits)) : NAME_None;
        while (Bag->GetUsed(EObolonPocket::Pack) < 1 && Bag->Add(TEXT("Metal"), 1) == 1) {}
        const int32 Things = Bag->Has(TEXT("Metal")) + Bag->GetRounds(TEXT("AmmoRifle"));
        Was = Money();
        Check(TEXT("Продажа: рюкзак с вещами не берёт, вещи целы"), !V->Sell(PackRow, false, Me()) && Me()->Equipment->GetWorn(EObolonGearSlot::Back) && Money() == Was && Things == Bag->Has(TEXT("Metal")) + Bag->GetRounds(TEXT("AmmoRifle")), FString::Printf(TEXT("вещей %d"), Things));
        // Патроны уходят всей стопкой.
        Was = Money();
        Check(TEXT("Продажа: патроны стопкой"), V->Sell(TEXT("AmmoRifle"), false, Me()) && !Bag->GetRounds(TEXT("AmmoRifle")) && Money() == Was + Cost.Pay(TEXT("AmmoRifle"), 30), FString::Printf(TEXT("+%d"), Money() - Was));
        // Одна сигарета ничего не стоит, пачка — стоит.
        Was = Money();
        const int32 Cigs = Bag->Has(TEXT("CigObrii"));
        const bool bOne = !V->Sell(TEXT("CigObrii"), false, Me()) && Bag->Has(TEXT("CigObrii")) == Cigs, bAll = V->Sell(TEXT("CigObrii"), true, Me()) && !Bag->Has(TEXT("CigObrii"));
        Check(TEXT("Продажа: сигареты только стопкой"), bOne && bAll && Money() > Was, FString::Printf(TEXT("+%d"), Money() - Was));
        Mem->Money = Money();
        Mem->Shown = V->CountShown();
        Check(TEXT("Торговля: запись"), AObolonPlayer::Get(this)->SaveGame(), TEXT("да"));
        Bag->Add(AObolonVendor::Money, 900);
        V->Buy(TEXT("Makarov"), 1, Me());
        V->Buy(TEXT("AK47"), 1, Me());
    }, Now);
    Then([this] { AObolonPlayer::Get(this)->LoadGame(); }, Ready);
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        const FObolonStockRow* Gun = V ? V->FindRow(TEXT("Makarov")) : nullptr;
        const FObolonStockRow* Rifle = V ? V->FindRow(TEXT("AK47")) : nullptr;
        const bool bOk = Gun && Rifle && V->GetLeft(*Gun) == Mem->Left && V->GetLeft(*Rifle) == Rifle->Count && V->CountShown() == Mem->Shown && V->GetBought().Stacks.Num() > 0 && AObolonPlayer::Get(this)->Inventory->Has(AObolonVendor::Money) == Mem->Money;
        Check(TEXT("Торговля: после загрузки прилавок и деньги как в записи"), bOk, V && Gun ? FString::Printf(TEXT("пистолетов %d (%d), моделей %d (%d), талонов %d (%d)"), V->GetLeft(*Gun), Mem->Left, V->CountShown(), Mem->Shown, AObolonPlayer::Get(this)->Inventory->Has(AObolonVendor::Money), Mem->Money) : TEXT("нет торговца"));
        // Канистра у него одна, к следующему дню появляется снова; остальное — нет.
        const FObolonStockRow* Can = V ? V->FindRow(TEXT("Canister")) : nullptr;
        UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        TArray<FObolonGearItem> Gear;
        if (UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(TEXT("Backpack"))) Gear.Add(FObolonGearItem::Make(A));
        Me()->Equipment->SetItems(Gear);
        Bag->Add(AObolonVendor::Money, 300);
        const bool bBuys = Can && V->Buy(TEXT("Canister"), 1, Me()) && V->GetLeft(*Can) == 0 && !V->Buy(TEXT("Canister"), 1, Me());
        const int32 Guns = Gun ? V->GetLeft(*Gun) : -9;
        City->AddHours(24);
        Check(TEXT("Торговля: канистру привозят за сутки, пистолет — нет"), bBuys && V->GetLeft(*Can) == Can->Count && V->GetLeft(*Gun) == Guns, FString::Printf(TEXT("куплена %d, на полке %d, пистолетов %d"), bBuys, Can ? V->GetLeft(*Can) : -9, Guns));
        UGameplayStatics::DeleteGameInSlot(AObolonPlayer::GetSlot(), 0);
    }, Ready);
}
