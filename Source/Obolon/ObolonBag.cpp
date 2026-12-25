#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGear.h"
#include "ObolonInteract.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Engine/World.h"

// Окно сумки. Что умеет предмет, решают данные /Game/Weapons/DA_Gear; здесь — только перенос между сумкой, телом и оружием.
// Правило одно: предмет в каждый момент лежит в одном месте, и тратится только то, что действительно сработало.

static FText Words(const FString& S) { return FText::FromString(S); }

static UTexture2D* PictureOf(FName Item)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    const FObolonItemDefinition* D = Set ? Set->Find(Item) : nullptr;
    return D ? D->Icon.LoadSynchronous() : nullptr;
}

void AObolonCharacter::FillPage(FObolonPanelPage& Page) const
{
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    const UObolonGear* G = UObolonGear::Get();
    if (!P) return;
    const FObolonSlot* Held = Arsenal->GetSlot();
    Page.Title = Words(TEXT("Сумка"));
    FString Text = FString::Printf(TEXT("Здоровье %d/%.0f%s     "), FMath::CeilToInt(Stats->GetHealth()), Stats->MaxHealth, Status->IsBleeding() ? *FString::Printf(TEXT(", кровотечение %.0f с"), Status->GetTimeLeft()) : TEXT(""));
    for (const EObolonZone Z : {EObolonZone::Torso, EObolonZone::Head})
        Text += FString::Printf(TEXT("%s: пули %.0f %%, клинок %.0f %%, взрыв %.0f %%     "), *ObolonText::Zone(Z), Equipment->GetProtection(Z, EObolonHarm::Bullet) * 100, Equipment->GetProtection(Z, EObolonHarm::Blade) * 100, Equipment->GetProtection(Z, EObolonHarm::Blast) * 100);
    if (Held) Text += TEXT("\n") + ObolonText::Weapon(*Held);
    Page.Text = Words(Text);
    Page.Heads[0] = Words(FString::Printf(TEXT("Вещи %d/%d"), P->Inventory->GetItems().Num(), P->Inventory->Slots));
    Page.Heads[1] = Words(TEXT("На себе и в руках"));
    Page.Verb = Words(TEXT("Применить"));
    Page.AllVerb = Words(TEXT("Бросить оружие"));

    for (const auto& I : P->Inventory->GetItems())
    {
        FString Note;
        if (G)
        {
            if (G->FindArmor(I.Key)) Note = TEXT("надеть");
            else if (const FObolonMod* M = G->FindMod(I.Key)) Note = ObolonText::ModSlot(M->Place);
            else if (G->FindTreatment(I.Key)) Note = TEXT("лечение");
            else if (G->FindWeapon(I.Key)) Note = TEXT("в руки");
            else if (G->IsAmmo(I.Key)) Note = Held && Held->Weapon->AmmoType == I.Key ? TEXT("зарядить") : TEXT("патроны");
        }
        Page.Rows[0].Add({I.Key, ObolonText::Item(I.Key, I.Value), Words(Note), true, PictureOf(I.Key)});
    }
    for (const auto& W : Equipment->GetWorn())
        Page.Rows[1].Add({FName(*FString::Printf(TEXT("Wear:%d"), int32(W.Key))), ObolonText::Item(W.Value.ItemID), Words(ObolonText::Armor(W.Value)), true, PictureOf(W.Value.ItemID)});
    for (const FObolonSlot& S : Arsenal->GetSlots())
    {
        const bool bHeld = &S == Held;
        const FString Note = S.Weapon->UsesAmmo() ? FString::Printf(TEXT("%d / %d  ·  %d %%"), S.Ammo, S.Reserve, FMath::CeilToInt(S.Condition * 100)) : FString::Printf(TEXT("%d %%"), FMath::CeilToInt(S.Condition * 100));
        Page.Rows[1].Add({FName(*(TEXT("Gun:") + S.Id.ToString())), Words((bHeld ? TEXT("▸ ") : TEXT("")) + S.Weapon->DisplayName.ToString()), Words(Note), true, S.Weapon->Icon});
        if (bHeld) for (const auto& M : S.Mods)
            Page.Rows[1].Add({FName(*FString::Printf(TEXT("Mod:%d"), int32(M.Key))), Words(TEXT("      ") + ObolonText::Item(M.Value).ToString()), Words(TEXT("снять")), true, PictureOf(M.Value)});
    }
    Page.Rows[1].Add({TEXT("Fists"), Words(Arsenal->IsBare() ? TEXT("▸ Кулаки") : TEXT("Кулаки")), Words(TEXT("V"))});
}

bool AObolonCharacter::Pick(int32 Column, FName Row, bool bAll, AActor*)
{
    FString Why, Kind, Rest;
    bool bOk = false;
    if (Column == 0) bOk = UseItem(Row, Why);
    else if (Row == TEXT("Fists")) { ToggleFists(); bOk = true; }
    else if (Row.ToString().Split(TEXT(":"), &Kind, &Rest))
    {
        if (Kind == TEXT("Wear")) bOk = TakeOff(EObolonWear(FCString::Atoi(*Rest)), Why);
        else if (Kind == TEXT("Mod")) bOk = RemoveMod(EObolonModSlot(FCString::Atoi(*Rest)), Why);
        else if (Kind == TEXT("Gun"))
        {
            FGuid Id;
            FGuid::Parse(Rest, Id);
            if (bAll) bOk = DropWeapon(Id) != nullptr;
            else if (const int32 I = Arsenal->FindInstance(Id); I != INDEX_NONE) { Arsenal->Equip(I); bOk = true; }
        }
    }
    if (!bOk)
    {
        if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Say(Words(Why.IsEmpty() ? FString(TEXT("Не получилось")) : Why));
        ObolonState::Play(this, TEXT("Deny"), .5f);
    }
    return true;
}

void AObolonCharacter::PanelClosed()
{
    if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->HideInventory();
}

bool AObolonCharacter::UseItem(FName Id, FString& Why)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    const UObolonGear* G = UObolonGear::Get();
    UObolonInventory* Bag = P ? P->Inventory.Get() : nullptr;
    if (!Bag || !G || Bag->Has(Id) <= 0 || Stats->IsDead()) { Why = TEXT("Этого в сумке нет"); return false; }
    auto Done = [&](const FString& Text) { ObolonState::Play(this, ObolonText::ItemSound(Id), .7f); P->Say(Words(Text)); return true; };

    if (const FObolonArmor* A = G->FindArmor(Id))
    {
        // Сначала место для старой вещи, потом обмен: ни одна не пропадёт и не удвоится.
        const FObolonArmor* Old = Equipment->GetWorn().Find(A->Place);
        const FName Back = Old ? Old->ItemID : NAME_None;
        if (Back == Id) { Why = TEXT("Уже надето"); return false; }
        Bag->Remove(Id);
        if (!Back.IsNone() && !Bag->Room(Back)) { Bag->Add(Id); Why = TEXT("Нет места для снятой вещи"); return false; }
        Equipment->Wear(*A);
        if (!Back.IsNone()) Bag->Add(Back);
        return Done(TEXT("Надето: ") + ObolonText::Item(Id).ToString());
    }
    if (const FObolonTreatment* T = G->FindTreatment(Id))
    {
        const bool bBlood = T->bStopsBleeding && Status->IsBleeding(), bHurt = T->Heal > 0 && Stats->GetHealth() < Stats->MaxHealth;
        if (!bBlood && !bHurt) { Why = T->Heal > 0 ? TEXT("Здоровье полное") : TEXT("Кровь не идёт"); return false; }
        Bag->Remove(Id);
        if (bBlood) Status->Stop();
        const float Before = Stats->GetHealth();
        if (bHurt) Stats->Heal(T->Heal);
        return Done(bHurt ? FString::Printf(TEXT("Здоровье +%.0f"), Stats->GetHealth() - Before) : FString(TEXT("Кровь остановлена")));
    }
    if (const FObolonMod* M = G->FindMod(Id))
    {
        FName Old;
        int32 Spill = 0;
        const UObolonWeapon* W = Arsenal->GetWeapon();
        const FObolonSlot* S = Arsenal->GetSlot();
        const FName* There = S ? S->Mods.Find(M->Place) : nullptr;
        if (There && *There == Id) { Why = TEXT("Уже стоит"); return false; }
        if (There && !Bag->Room(*There)) { Why = TEXT("Нет места для снятой детали"); return false; }
        if (!Arsenal->SetMod(M->Place, Id, W ? Bag->Room(W->AmmoType) : 0, Old, Spill, Why)) return false;
        Bag->Remove(Id);
        if (!Old.IsNone()) Bag->Add(Old);
        if (Spill > 0) Bag->Add(W->AmmoType, Spill);
        return Done(TEXT("Установлено: ") + ObolonText::Item(Id).ToString());
    }
    if (UObolonWeapon* W = G->FindWeapon(Id))
    {
        // Взрывчатка — и предмет, и свой же боеприпас: следующая ложится к первой.
        const bool bOwnAmmo = W->AmmoType == Id;
        const int32 There = Arsenal->GetSlots().IndexOfByPredicate([W](const FObolonSlot& S) { return S.Weapon == W; });
        if (bOwnAmmo && There != INDEX_NONE)
        {
            Arsenal->Equip(There);
            const int32 N = Arsenal->AddAmmo(Id, Bag->Has(Id));
            if (N <= 0) { Why = TEXT("Больше не унести"); return false; }
            Bag->Remove(Id, N);
            Arsenal->Reload();
            return Done(ObolonText::Item(Id, N).ToString());
        }
        FObolonSlot S = FObolonSlot::Make(W, bOwnAmmo ? 0 : W->StartReserve);
        if (bOwnAmmo) S.Ammo = 1;
        Bag->Remove(Id);
        Arsenal->AddInstance(S);
        return Done(TEXT("В руках: ") + W->DisplayName.ToString());
    }
    if (G->IsAmmo(Id))
    {
        const UObolonWeapon* W = Arsenal->GetWeapon();
        if (!W || W->AmmoType != Id) { Why = TEXT("К этому оружию не подходят"); return false; }
        const int32 N = Arsenal->AddAmmo(Id, Bag->Has(Id));
        if (N <= 0) { Why = TEXT("Запас полон"); return false; }
        Bag->Remove(Id, N);
        return Done(FString::Printf(TEXT("Патроны +%d"), N));
    }
    Why = TEXT("Это не применить");
    return false;
}

bool AObolonCharacter::TakeOff(EObolonWear Place, FString& Why)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    const FObolonArmor* A = Equipment->GetWorn().Find(Place);
    if (!P || !A) { Why = TEXT("Здесь ничего не надето"); return false; }
    const FName Id = A->ItemID;
    if (P->Inventory->Add(Id) <= 0) { Why = TEXT("Нет места в сумке"); return false; }
    Equipment->TakeOff(Place);
    return true;
}

bool AObolonCharacter::RemoveMod(EObolonModSlot Place, FString& Why)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    const FObolonSlot* S = Arsenal->GetSlot();
    const FName* There = S ? S->Mods.Find(Place) : nullptr;
    if (!P || !There) { Why = TEXT("Здесь ничего не стоит"); return false; }
    if (!P->Inventory->Room(*There)) { Why = TEXT("Нет места в сумке"); return false; }
    FName Old;
    int32 Spill = 0;
    const FName Ammo = S->Weapon->AmmoType;
    if (!Arsenal->SetMod(Place, NAME_None, P->Inventory->Room(Ammo), Old, Spill, Why)) return false;
    P->Inventory->Add(Old);
    if (Spill > 0) P->Inventory->Add(Ammo, Spill);
    return true;
}

AObolonPickup* AObolonCharacter::DropWeapon(const FGuid& Id)
{
    FObolonSlot S;
    if (!Arsenal->RemoveInstance(Id, S)) return nullptr;
    const FVector Ahead = GetActorLocation() + GetActorForwardVector() * 80;
    FHitResult Wall, Floor;
    FCollisionQueryParams Q(TEXT("ObolonDrop"), true, this);
    const FVector Spot = GetWorld()->LineTraceSingleByChannel(Wall, GetActorLocation(), Ahead, ECC_Visibility, Q) ? Wall.ImpactPoint + Wall.ImpactNormal * 20 : Ahead;
    const FVector At = GetWorld()->LineTraceSingleByChannel(Floor, Spot, Spot - FVector(0, 0, 300), ECC_Visibility, Q) ? Floor.ImpactPoint + FVector(0, 0, 4) : GetFeet() + FVector(0, 0, 4);
    return AObolonPickup::Put(GetWorld(), S, FTransform(FRotator(0, GetActorRotation().Yaw + 60, 0), At));
}

// Быстрая помощь себе: кровь важнее, потом здоровье.
void AObolonCharacter::Treat()
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    const UObolonGear* G = UObolonGear::Get();
    if (!P || !G) return;
    FString Why = TEXT("Лечить нечем");
    for (const bool bBlood : {true, false})
        for (const FObolonTreatment& T : G->Treatments)
            if (P->Inventory->Has(T.ItemID) && (bBlood ? T.bStopsBleeding && Status->IsBleeding() : T.Heal > 0) && UseItem(T.ItemID, Why)) return;
    P->Say(Words(Why));
}
