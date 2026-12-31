// Окно «Снаряжение»: слева то, что надето и висит на креплениях, справа карманы, рюкзак и разгрузка по ячейкам.
// Tab — открыть и закрыть, E — надеть, снять, взять в руки или применить, X — положить на землю, F — переложить в другое место.
// Окно рисует UObolonPanelWidget, правила живут в UObolonInventory, UObolonEquipmentComponent и UObolonMedicineComponent. Описание: Docs/Inventory/Inventory.md.
#include "ObolonExplore.h"
#include "ObolonCharacter.h"
#include "ObolonInteract.h"
#include "ObolonMedicine.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"

namespace
{
    FText Txt(const FString& S) { return FText::FromString(S); }
    FString Kilo(float Kg) { return FString::Printf(TEXT("%.1f"), Kg).Replace(TEXT("."), TEXT(",")); }

    FString State(const FObolonSlot& S)
    {
        const FString Text = S.Weapon->IsGun() ? FString::Printf(TEXT("%d патр. · "), S.Item.CurrentAmmo) : FString();
        return Text + FString::Printf(TEXT("%.0f %%"), S.Item.Durability);
    }
}

// ---------------------------------------------------------------- Общее для окон

FText ObolonGoods::About(const FObolonGearItem& G, const UObolonArmor& A)
{
    if (A.ExtraSlots > 0) return Txt(G.Inside.Num() ? FString::Printf(TEXT("ячеек %d · внутри %d"), A.ExtraSlots, G.Inside.Num()) : FString::Printf(TEXT("ячеек %d"), A.ExtraSlots));
    if (A.MaxDurability <= 0) return Txt(ObolonGearText::Slot(A.Slot).ToString().ToLower());
    return Txt(FString::Printf(TEXT("%.0f %% · %d/%d"), A.Protection * 100, FMath::RoundToInt(G.Durability), FMath::RoundToInt(A.MaxDurability)));
}

FObolonPanelRow ObolonGoods::Row(const FObolonGearItem& G, const UObolonArmor& A)
{
    FObolonPanelRow R;
    R.Id = ObolonRow::Of(G.InstanceID);
    R.Name = A.DisplayName;
    R.Cells = A.ItemSize;
    R.Mesh = A.ShelfMesh.IsNull() && A.Parts.Num() ? A.Parts[0].Mesh : A.ShelfMesh;
    R.Info = Txt(FString::Printf(TEXT("%s · %s · %s кг"), *A.DisplayName.ToString(), *About(G, A).ToString(), *Kilo(A.Mass)));
    return R;
}

FObolonPanelRow ObolonGoods::Row(const FObolonStack& S, TMap<FName, int32>& Seen)
{
    int32& N = Seen.FindOrAdd(S.ItemID);
    FObolonPanelRow R;
    R.Id = N ? FName(*FString::Printf(TEXT("%s#%d"), *S.ItemID.ToString(), N)) : S.ItemID;
    ++N;
    R.Name = ObolonText::Item(S.ItemID);
    R.Count = S.Count;
    R.Cells = FMath::Max(1, UObolonInventory::SizeOf(S.ItemID));
    if (const FObolonItemDefinition* D = UObolonInventory::Define(S.ItemID))
    {
        R.Mesh = D->Mesh;
        R.Info = Txt(FString::Printf(TEXT("%s · %s кг · %s"), *ObolonText::Item(S.ItemID, S.Count).ToString(), *Kilo(D->Weight * S.Count), *D->Description.ToString()));
    }
    return R;
}

const FObolonStack* ObolonGoods::Find(const UObolonInventory& Bag, FName Row)
{
    FString Name = Row.ToString(), Number;
    if (!Name.Split(TEXT("#"), &Name, &Number)) Name = Row.ToString();
    int32 Skip = FCString::Atoi(*Number);
    const FName Item(*Name);
    // Тот же порядок, что в Fill: место за местом.
    for (int32 P = 0; P <= int32(EObolonPocket::None); ++P)
        for (const FObolonStack& S : Bag.GetStacks()) if (S.ItemID == Item && int32(S.Pocket) == P && Skip-- <= 0) return &S;
    return nullptr;
}

FText ObolonGoods::Load(const UObolonInventory& Bag, const UObolonStats& Stats)
{
    return Txt(FString::Printf(TEXT("Ячеек занято %d из %d · Вес %s кг из %s: %s"), Bag.GetSlotsUsed(), Bag.GetSlotCount(), *Kilo(Stats.GetCarryWeight()), *Kilo(Stats.MaximumCarryWeight), *Stats.GetCarryText().ToString()));
}

void ObolonGoods::Fill(const UObolonInventory& Bag, FObolonPanelPage& Page, int32 Column)
{
    using P = EObolonPocket;
    TMap<FName, int32> Seen;
    auto Section = [&](P Where)
    {
        const int32 Cells = Bag.GetCells(Where);
        if (Where != P::None && Cells <= 0 && Bag.IsEmpty(Where)) return;
        const int32 G = Page.Groups[Column].Num();
        FObolonPanelGroup& Group = Page.Groups[Column].AddDefaulted_GetRef();
        Group.Title = Txt(Where == P::None ? TEXT("Деньги, ключи и фонарик") : UObolonInventory::PocketName(Where).ToString());
        Group.Cells = Where == P::None ? 0 : FMath::Min(Cells, 60);
        if (Where != P::None) Group.Note = Txt(FString::Printf(TEXT("%d/%d"), Bag.GetUsed(Where), Cells));
        for (const FObolonStack& S : Bag.GetStacks()) if (S.Pocket == Where) { FObolonPanelRow& R = Page.Rows[Column].Add_GetRef(Row(S, Seen)); R.Group = G; if (Where == P::None) R.Cells = 1; }
        for (const FObolonSlot& W : Bag.GetWeapons())
        {
            if (W.Place != EObolonWeaponPlace::Pack || W.Pocket != Where || !W.Weapon) continue;
            FObolonPanelRow& R = Page.Rows[Column].AddDefaulted_GetRef();
            R.Id = ObolonRow::Of(W.Item.InstanceID);
            R.Name = W.Weapon->DisplayName;
            R.Group = G;
            R.Cells = FMath::Max(1, UObolonInventory::SizeOf(W.Weapon));
            R.Look = W.Item;
            R.Info = Txt(FString::Printf(TEXT("%s · %s · %s кг"), *W.Weapon->DisplayName.ToString(), *State(W), *Kilo(W.Weapon->Weight)));
        }
        for (const FObolonGearItem& I : Bag.GetGear()) if (I.Pocket == Where) if (const UObolonArmor* A = I.GetArmor()) Page.Rows[Column].Add_GetRef(Row(I, *A)).Group = G;
    };
    for (const P Where : {P::Trousers, P::Jacket, P::Pack, P::Rig, P::None}) Section(Where);
}

void ObolonGoods::Body(const UObolonInventory& Bag, const AObolonCharacter& Who, FObolonPanelPage& Page, int32 Column, bool bEmpty)
{
    using W = EObolonWeaponPlace;
    const int32 G = Page.Groups[Column].Num();
    FObolonPanelGroup Group;
    Group.Title = Txt(TEXT("На себе"));
    Page.Groups[Column].Add(Group);
    auto& Rows = Page.Rows[Column];
    const FGuid Held = Who.Arsenal->GetItemId();
    static const struct { W Place; const TCHAR *Name, *Free; } Mounts[] = {{W::Primary, TEXT("Спина"), TEXT("свободно")}, {W::Secondary, TEXT("Второй ремень"), TEXT("свободно")}, {W::HolsterRight, TEXT("Кобура"), TEXT("пусто")}, {W::HolsterLeft, TEXT("Вторая кобура"), TEXT("пусто")}, {W::Melee, TEXT("Пояс"), TEXT("ножа нет")}};
    for (const auto& M : Mounts)
    {
        const FObolonSlot* S = Bag.FindAt(M.Place);
        if (S && S->Weapon)
        {
            FObolonPanelRow& R = Rows.AddDefaulted_GetRef();
            R.Id = ObolonRow::Of(S->Item.InstanceID);
            R.Name = Txt((S->Item.InstanceID == Held ? TEXT("▸ ") : TEXT("")) + FString(M.Name) + TEXT(": ") + S->Weapon->DisplayName.ToString());
            R.Note = Txt(State(*S));
            R.Group = G;
            R.Info = Txt(FString::Printf(TEXT("%s · %s · %s кг"), *S->Weapon->DisplayName.ToString(), *State(*S), *Kilo(S->Weapon->Weight)));
        }
        else if (bEmpty && Bag.HasMount(M.Place)) { FObolonPanelRow& R = Rows.AddDefaulted_GetRef(); R.Name = Txt(M.Name); R.Note = Txt(M.Free); R.bEnabled = false; R.Group = G; }
    }
    for (const EObolonGearSlot Slot : UObolonEquipmentComponent::Wearable())
    {
        const FObolonGearItem* On = Who.Equipment->GetWorn(Slot);
        const UObolonArmor* A = On ? On->GetArmor() : nullptr;
        const FString Name = Slot == EObolonGearSlot::Back ? FString(TEXT("Рюкзак")) : ObolonGearText::Slot(Slot).ToString();
        if (A)
        {
            FObolonPanelRow& R = Rows.Add_GetRef(Row(*On, *A));
            R.Name = Txt(Name + TEXT(": ") + A->DisplayName.ToString());
            R.Note = About(*On, *A);
            R.Group = G;
        }
        else if (bEmpty && (Slot == EObolonGearSlot::Back || Slot == EObolonGearSlot::Jacket || Slot == EObolonGearSlot::Torso || Slot == EObolonGearSlot::Rig))
        {
            FObolonPanelRow& R = Rows.AddDefaulted_GetRef();
            R.Name = Txt(Name);
            R.Note = Txt(Slot == EObolonGearSlot::Jacket ? TEXT("обычная, 2 кармана") : TEXT("нет"));
            R.bEnabled = false;
            R.Group = G;
        }
    }
}

// ---------------------------------------------------------------- Окно героя

void AObolonPlayer::FillPage(FObolonPanelPage& Page) const
{
    const auto* Who = Cast<AObolonCharacter>(GetPawn());
    if (!Who) return;
    Page.Title = Txt(TEXT("Снаряжение"));
    Page.Text = ObolonGoods::Load(*Inventory, *Who->Stats);
    Page.Verb = Txt(TEXT("Надеть, снять, применить"));
    Page.AllVerb = Txt(TEXT("На землю"));
    Page.MoveVerb = Txt(TEXT("Переложить"));
    Page.Heads[0] = Txt(TEXT("Экипировка"));
    Page.Heads[1] = Txt(FString::Printf(TEXT("Карманы и рюкзак: %d/%d"), Inventory->GetSlotsUsed(), Inventory->GetSlotCount()));
    ObolonGoods::Body(*Inventory, *Who, Page, 0, true);
    ObolonGoods::Fill(*Inventory, Page, 1);
    for (FObolonPanelRow& R : Page.Rows[1])
    {
        const FObolonStack* S = ObolonGoods::Find(*Inventory, R.Id);
        FText Why;
        if (!S || !Who->Medicine->Find(S->ItemID)) continue;
        const bool bHelps = Who->Medicine->Helps(S->ItemID, &Why);
        R.Info = Txt(R.Info.ToString() + TEXT(" · ") + (bHelps ? FString(Who->Medicine->Find(S->ItemID)->IsDrink() ? TEXT("выпить") : TEXT("применить")) : Why.ToString()));
    }
}

bool AObolonPlayer::Pick(int32 Column, FName Row, bool bAll, AActor*)
{
    auto* Who = Cast<AObolonCharacter>(GetPawn());
    if (!Who) return false;
    const FGuid Id = ObolonRow::Id(Row);
    FObolonGearItem G;
    bool bDone = false;
    if (Id.IsValid() && Inventory->FindWeapon(Id))
    {
        FObolonWeaponInstance Item;
        if (!bAll) Who->Arsenal->EquipInstance(Id);
        else if (Who->Arsenal->TakeInstance(Id, Item)) AObolonPickup::Drop(Who, Item);
        bDone = true;
    }
    else if (Column == 0)
    {
        for (const EObolonGearSlot Slot : UObolonEquipmentComponent::Wearable())
        {
            const FObolonGearItem* On = Who->Equipment->GetWorn(Slot);
            if (!On || On->InstanceID != Id || !Who->Equipment->TakeOff(Slot, G)) continue;
            // Полный рюкзак в карман не сложить: он ложится рядом вместе с вещами.
            if (bAll) AObolonPickup::DropGear(Who, G); else Stow(G);
            bDone = true;
            break;
        }
    }
    else if (Id.IsValid())
    {
        if (Inventory->RemoveGear(Id, G))
        {
            FObolonGearItem Old;
            if (bAll) AObolonPickup::DropGear(Who, G);
            else if (Who->Equipment->Wear(G, &Old)) Stow(Old);
            else Stow(G);
            bDone = true;
        }
    }
    else if (const FObolonStack* Found = ObolonGoods::Find(*Inventory, Row))
    {
        const FObolonStack S = *Found;
        if (bAll)
        {
            // Деньги и ключи не выбрасывают: потерять их насовсем слишком легко.
            if (UObolonInventory::IsLoose(S.ItemID)) Say(Txt(TEXT("Это лучше оставить при себе")));
            else if (Inventory->Remove(S.ItemID, S.Count)) { AObolonPickup::DropItem(Who, S.ItemID, S.Count); bDone = true; }
        }
        else if (Who->Medicine->Find(S.ItemID)) { if (Who->Medicine->Use(S.ItemID)) return false; } // руки заняты лечением: окно закрывается
        else if (UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(S.ItemID); W && W->IsThrown()) { Who->Arsenal->EquipSpecial(W); return false; }
        else if (UObolonGearLibrary::Get()->FindAttachment(S.ItemID)) Say(Txt(TEXT("Ставится на верстаке")));
    }
    ObolonState::Play(Who, bDone ? TEXT("Take") : TEXT("Deny"), .6f);
    return true;
}

void AObolonPlayer::Shift(int32 Column, FName Row, AActor*)
{
    const FGuid Id = ObolonRow::Id(Row);
    bool bDone = false;
    if (Column == 1 && Id.IsValid())
    {
        const FObolonSlot* W = Inventory->FindWeapon(Id);
        const FObolonGearItem* G = Inventory->GetGear().FindByPredicate([&](const FObolonGearItem& X) { return X.InstanceID == Id; });
        const EObolonPocket Now = W ? W->Pocket : G ? G->Pocket : EObolonPocket::None;
        if (const EObolonPocket To = Inventory->NextPocket(NAME_None, Id, Now); To != EObolonPocket::None) bDone = Inventory->MoveInstance(Id, To);
    }
    else if (const FObolonStack* S = Column == 1 ? ObolonGoods::Find(*Inventory, Row) : nullptr; S && !UObolonInventory::IsLoose(S->ItemID))
    {
        const FObolonStack What = *S;
        if (const EObolonPocket To = Inventory->NextPocket(What.ItemID, FGuid(), What.Pocket); To != EObolonPocket::None) bDone = Inventory->Move(What, To);
    }
    if (!bDone) Say(Txt(TEXT("Больше некуда")));
    ObolonState::Play(GetPawn(), bDone ? TEXT("Take") : TEXT("Deny"), .5f);
}
