// Окно «Сумка и снаряжение»: слева то, что на герое, справа содержимое сумки. Tab — открыть и закрыть, E — надеть, снять, взять в руки или применить, R — положить на землю.
// Окно рисует UObolonPanelWidget, правила живут в UObolonInventory, UObolonEquipmentComponent и UObolonMedicineComponent. Описание: Docs/Combat/Armor.md.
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
    FName RowOf(const FGuid& Id) { return FName(*Id.ToString(EGuidFormats::Digits)); }
    FGuid GuidOf(FName Row) { FGuid Id; FGuid::Parse(Row.ToString(), Id); return Id; }

    FString About(const FObolonGearItem& G, const UObolonArmor& A)
    {
        if (A.MaxDurability <= 0) return A.ExtraSlots > 0 ? FString::Printf(TEXT("мест +%d"), A.ExtraSlots) : ObolonGearText::Slot(A.Slot).ToString().ToLower();
        return FString::Printf(TEXT("%.0f %% · %d/%d"), A.Protection * 100, FMath::RoundToInt(G.Durability), FMath::RoundToInt(A.MaxDurability));
    }

    FString About(const FObolonSlot& S)
    {
        static const TCHAR* Places[] = {TEXT("в рюкзаке"), TEXT("на спине"), TEXT("на спине"), TEXT("в кобуре"), TEXT("в кобуре"), TEXT("в ножнах")}; // порядок EObolonWeaponPlace
        FString Text = S.Weapon->IsGun() ? FString::Printf(TEXT("%d патр. · "), S.Item.CurrentAmmo) : FString();
        Text += FString::Printf(TEXT("%.0f %%"), S.Item.Durability);
        return Text + TEXT(" · ") + Places[FMath::Min(int32(S.Place), 5)];
    }
}

void AObolonPlayer::FillPage(FObolonPanelPage& Page) const
{
    const auto* Who = Cast<AObolonCharacter>(GetPawn());
    if (!Who) return;
    Page.Title = Txt(TEXT("Сумка и снаряжение"));
    const float Mass = Who->Equipment->GetMass();
    Page.Text = Txt(FString::Printf(TEXT("Вес защиты %.1f кг: скорость %.0f %%. Мест занято %d из %d"), Mass, Who->Equipment->GetMoveScale() * 100, Inventory->GetItems().Num(), Inventory->GetSlotCount()));
    Page.Verb = Txt(TEXT("Надеть, снять, применить"));
    Page.AllVerb = Txt(TEXT("Положить на землю"));
    Page.Heads[0] = Txt(TEXT("На себе: защита и прочность, оружие"));
    Page.Heads[1] = Txt(TEXT("В сумке"));
    for (int32 I = 0; I <= int32(EObolonGearSlot::Legs); ++I)
        if (const FObolonGearItem* G = Who->Equipment->GetWorn(EObolonGearSlot(I))) if (const UObolonArmor* A = G->GetArmor()) Page.Rows[0].Add({RowOf(G->InstanceID), A->DisplayName, Txt(About(*G, *A))});
    const FGuid Held = Who->Arsenal->GetItemId();
    for (const FObolonSlot& S : Inventory->GetWeapons())
        if (S.Weapon) Page.Rows[0].Add({RowOf(S.Item.InstanceID), Txt((S.Item.InstanceID == Held ? TEXT("▸ ") : TEXT("")) + S.Weapon->DisplayName.ToString()), Txt(About(S))});
    for (const FObolonGearItem& G : Inventory->GetGear()) if (const UObolonArmor* A = G.GetArmor()) Page.Rows[1].Add({RowOf(G.InstanceID), A->DisplayName, Txt(About(G, *A))});
    // Лекарства выше остального: за ними сюда и приходят.
    for (const bool bCure : {true, false})
        for (const auto& I : Inventory->GetItems())
        {
            if ((Who->Medicine->Find(I.Key) != nullptr) != bCure) continue;
            FText Why;
            const bool bHelps = bCure && Who->Medicine->Helps(I.Key, &Why);
            Page.Rows[1].Add({I.Key, ObolonText::Item(I.Key, I.Value), bHelps ? Txt(TEXT("применить")) : Why, bHelps});
        }
}

bool AObolonPlayer::Pick(int32 Column, FName Row, bool bAll, AActor*)
{
    auto* Who = Cast<AObolonCharacter>(GetPawn());
    if (!Who) return false;
    const FGuid Id = GuidOf(Row);
    FObolonGearItem G;
    bool bDone = false;
    if (Column == 0 && Inventory->FindWeapon(Id))
    {
        FObolonWeaponInstance Item;
        if (!bAll) Who->Arsenal->EquipInstance(Id);
        else if (Who->Arsenal->TakeInstance(Id, Item)) AObolonPickup::Drop(Who, Item);
        bDone = true;
    }
    else if (Column == 0)
    {
        for (int32 I = 0; I <= int32(EObolonGearSlot::Legs) && !bDone; ++I)
        {
            const FObolonGearItem* On = Who->Equipment->GetWorn(EObolonGearSlot(I));
            if (!On || On->InstanceID != Id || !Who->Equipment->TakeOff(EObolonGearSlot(I), G)) continue;
            if (bAll) AObolonPickup::DropGear(Who, G.GearID, G.GetShare());
            else if (!Inventory->AddGear(G)) { Who->Equipment->Wear(G); Say(Txt(TEXT("В сумке нет места"))); break; }
            bDone = true;
        }
    }
    else if (Id.IsValid())
    {
        if (Inventory->RemoveGear(Id, G))
        {
            FObolonGearItem Old;
            if (bAll) AObolonPickup::DropGear(Who, G.GearID, G.GetShare());
            else if (Who->Equipment->Wear(G, &Old)) { if (Old.IsValid()) Inventory->AddGear(Old); }
            else Inventory->AddGear(G);
            bDone = true;
        }
    }
    else if (!bAll && Who->Medicine->Find(Row))
    {
        if (Who->Medicine->Use(Row)) return false; // руки заняты лечением: окно закрывается
    }
    ObolonState::Play(Who, bDone ? TEXT("Take") : TEXT("Deny"), .6f);
    return true;
}
