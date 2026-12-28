// Инвентарь по ячейкам: карманы, рюкзак, разгрузка, вес. Правила и числа: Docs/Inventory/Inventory.md.
#include "ObolonInventory.h"
#include "ObolonInteriorTypes.h"
#include "ObolonWeapon.h"

namespace
{
    constexpr EObolonPocket PocketOrder[] = {EObolonPocket::Trousers, EObolonPocket::Jacket, EObolonPocket::Pack, EObolonPocket::Rig};
    /** Пистолет, который не в кобуре. Нож в сумке — одна ячейка. */
    constexpr int32 PistolSize = 3;
}

const FObolonItemDefinition* UObolonInventory::Define(FName Id)
{
    const UObolonItemSet* Set = UObolonItemSet::Get();
    return Set ? Set->Find(Id) : nullptr;
}

int32 UObolonInventory::SizeOf(FName Id) { const FObolonItemDefinition* D = Define(Id); return D ? D->ItemSize : 1; }
int32 UObolonInventory::StackOf(FName Id) { const FObolonItemDefinition* D = Define(Id); return D ? FMath::Max(1, D->MaxStack) : 1; }
bool UObolonInventory::IsAmmo(FName Id) { return Id.ToString().StartsWith(TEXT("Ammo")); }

int32 UObolonInventory::SizeOf(const UObolonWeapon* W)
{
    if (!W) return 0;
    return W->WeaponCategory == EObolonWeaponCategory::Pistol ? PistolSize : W->WeaponCategory == EObolonWeaponCategory::Melee ? 1 : 0;
}

bool UObolonInventory::Fits(FName Id, EObolonPocket P)
{
    const FObolonItemDefinition* D = Define(Id);
    if (P == EObolonPocket::None || !D) return P == EObolonPocket::Trousers || P == EObolonPocket::Jacket || P == EObolonPocket::Pack;
    if (D->bBulky) return P == EObolonPocket::Pack;
    return P != EObolonPocket::Rig || D->bRig;
}

FText UObolonInventory::PocketName(EObolonPocket P)
{
    static const TCHAR* Names[] = {TEXT("Карманы брюк"), TEXT("Карманы куртки"), TEXT("Рюкзак"), TEXT("Разгрузка"), TEXT("")};
    return FText::FromString(Names[FMath::Min(int32(P), 4)]);
}

// ---------------------------------------------------------------- Ячейки

int32 UObolonInventory::GetUsed(EObolonPocket P) const
{
    int32 N = 0;
    for (const FObolonStack& S : Stacks) if (S.Pocket == P) N += SizeOf(S.ItemID);
    for (const FObolonSlot& W : Weapons) if (W.Place == EObolonWeaponPlace::Pack && W.Pocket == P) N += SizeOf(W.Weapon);
    for (const FObolonGearItem& G : Gear) if (G.Pocket == P) if (const UObolonArmor* A = G.GetArmor()) N += A->ItemSize;
    return N;
}

EObolonPocket UObolonInventory::FindPocket(int32 Size, bool bBulky, bool bRig) const
{
    using P = EObolonPocket;
    if (bBulky) return GetFree(P::Pack) >= Size ? P::Pack : P::None;
    if (bRig && GetFree(P::Rig) >= Size) return P::Rig;
    // Мелочь — под руку, в карманы; крупное — в рюкзак, а карманы оставить мелочи.
    static const P Small[] = {P::Jacket, P::Trousers, P::Pack}, Big[] = {P::Pack, P::Trousers, P::Jacket};
    for (const P Where : Size > 1 ? Big : Small) if (GetFree(Where) >= Size) return Where;
    return P::None;
}

int32 UObolonInventory::Room(FName Id) const
{
    if (Id.IsNone()) return 0;
    const FObolonItemDefinition* D = Define(Id);
    const int32 Size = D ? D->ItemSize : 1, Stack = D ? FMath::Max(1, D->MaxStack) : 1;
    if (Size <= 0) return FMath::Max(0, 9999 - Has(Id));
    if (bUnlimited) return 9999;
    int32 N = 0;
    for (const FObolonStack& S : Stacks) if (S.ItemID == Id) N += FMath::Max(0, Stack - S.Count);
    for (const EObolonPocket P : PocketOrder) if (D && D->bBulky ? P == EObolonPocket::Pack : P != EObolonPocket::Rig || (D && D->bRig)) N += GetFree(P) / Size * Stack;
    return N;
}

int32 UObolonInventory::Put(FName Id, int32 Count)
{
    const FObolonItemDefinition* D = Define(Id);
    const int32 Size = D ? D->ItemSize : 1;
    const int32 Stack = Size > 0 ? (D ? FMath::Max(1, D->MaxStack) : 1) : 9999;
    int32 Left = Count;
    for (FObolonStack& S : Stacks)
    {
        if (Left <= 0) break;
        if (S.ItemID != Id) continue;
        const int32 N = FMath::Clamp(Stack - S.Count, 0, Left);
        S.Count += N;
        Left -= N;
    }
    while (Left > 0)
    {
        const EObolonPocket P = Size > 0 ? FindPocket(Size, D && D->bBulky, D && D->bRig) : EObolonPocket::None;
        if (Size > 0 && P == EObolonPocket::None) break;
        if (Size <= 0 && Stacks.ContainsByPredicate([=](const FObolonStack& S) { return S.ItemID == Id; })) break;
        const int32 N = FMath::Min(Left, Stack);
        Stacks.Add({Id, N, P});
        Left -= N;
    }
    return Count - Left;
}

int32 UObolonInventory::Pull(FName Id, int32 Count)
{
    int32 Left = Count;
    // Сначала неполные стопки: так быстрее освобождается ячейка.
    while (Left > 0)
    {
        int32 At = INDEX_NONE;
        for (int32 I = 0; I < Stacks.Num(); ++I) if (Stacks[I].ItemID == Id && (At == INDEX_NONE || Stacks[I].Count < Stacks[At].Count)) At = I;
        if (At == INDEX_NONE) break;
        const int32 N = FMath::Min(Left, Stacks[At].Count);
        Left -= N;
        if ((Stacks[At].Count -= N) <= 0) Stacks.RemoveAt(At);
    }
    return Count - Left;
}

void UObolonInventory::Recount()
{
    Items.Reset();
    for (auto& R : Rounds) R.Value = 0;
    for (const FObolonStack& S : Stacks) (IsAmmo(S.ItemID) ? Rounds : Items).FindOrAdd(S.ItemID) += S.Count;
}

int32 UObolonInventory::Add(FName Id, int32 Count)
{
    if (Id.IsNone() || Count <= 0) return 0;
    const int32 N = Put(Id, Count);
    if (N <= 0) return 0;
    Recount();
    if (IsAmmo(Id)) OnArms.Broadcast();
    OnChanged.Broadcast();
    return N;
}

bool UObolonInventory::Remove(FName Id, int32 Count)
{
    if ((IsAmmo(Id) ? GetRounds(Id) : Has(Id)) < Count || Count <= 0) return false;
    Pull(Id, Count);
    Recount();
    if (IsAmmo(Id)) OnArms.Broadcast();
    OnChanged.Broadcast();
    return true;
}

FText UObolonInventory::WhyNot(FName Id) const
{
    const FObolonItemDefinition* D = Define(Id);
    return FText::FromString(D && D->bBulky && GetCells(EObolonPocket::Pack) < D->ItemSize ? TEXT("Нужен рюкзак") : TEXT("Нет места"));
}

int32 UObolonInventory::SetItems(const TMap<FName, int32>& In)
{
    Stacks.RemoveAll([](const FObolonStack& S) { return !IsAmmo(S.ItemID); });
    int32 Lost = 0;
    for (const auto& P : In) if (P.Value > 0) Lost += P.Value - Put(P.Key, P.Value);
    Recount();
    OnChanged.Broadcast();
    return Lost;
}

void UObolonInventory::SetCells(EObolonPocket P, int32 Count)
{
    if (P == EObolonPocket::None) return;
    if (P == EObolonPocket::Jacket && Count <= 0) Count = JacketCells;
    Cells[int32(EObolonPocket::Trousers)] = TrouserCells;
    Cells[int32(P)] = FMath::Max(0, Count);
    if (P == EObolonPocket::Rig)
    {
        bSecondMounts = Count > 0;
        // Без разгрузки второго ремня и второй кобуры нет: лишнее снимает тот, кто снимает разгрузку (AObolonPlayer::Undress).
        if (!bSecondMounts) for (FObolonSlot& W : Weapons)
        {
            const bool bBack = W.Place == EObolonWeaponPlace::Secondary, bSide = W.Place == EObolonWeaponPlace::HolsterLeft;
            if (bBack && !FindAt(EObolonWeaponPlace::Primary)) W.Place = EObolonWeaponPlace::Primary;
            else if (bSide && !FindAt(EObolonWeaponPlace::HolsterRight)) W.Place = EObolonWeaponPlace::HolsterRight;
        }
    }
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

bool UObolonInventory::IsEmpty(EObolonPocket P) const
{
    return !Stacks.ContainsByPredicate([=](const FObolonStack& S) { return S.Pocket == P; })
        && !Weapons.ContainsByPredicate([=](const FObolonSlot& S) { return S.Place == EObolonWeaponPlace::Pack && S.Pocket == P; })
        && !Gear.ContainsByPredicate([=](const FObolonGearItem& G) { return G.Pocket == P; });
}

void UObolonInventory::PackUp(EObolonPocket P, TArray<FObolonPacked>& Out)
{
    if (P == EObolonPocket::None) return;
    for (int32 I = 0; I < Stacks.Num(); ++I)
    {
        if (Stacks[I].Pocket != P) continue;
        Out.AddDefaulted_GetRef().ItemID = Stacks[I].ItemID;
        Out.Last().Count = Stacks[I].Count;
        Stacks.RemoveAt(I--);
    }
    for (int32 I = 0; I < Weapons.Num(); ++I)
    {
        if (Weapons[I].Place != EObolonWeaponPlace::Pack || Weapons[I].Pocket != P) continue;
        Out.AddDefaulted_GetRef().Weapon = Weapons[I].Item;
        Weapons.RemoveAt(I--);
    }
    for (int32 I = 0; I < Gear.Num(); ++I)
    {
        if (Gear[I].Pocket != P) continue;
        FObolonPacked& K = Out.AddDefaulted_GetRef();
        K.GearID = Gear[I].GearID;
        K.GearInstance = Gear[I].InstanceID;
        K.Durability = Gear[I].Durability;
        Gear.RemoveAt(I--);
    }
    Recount();
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

void UObolonInventory::Unpack(EObolonPocket P, const TArray<FObolonPacked>& In)
{
    for (const FObolonPacked& K : In)
    {
        if (!K.ItemID.IsNone() && K.Count > 0) Stacks.Add({K.ItemID, K.Count, P});
        else if (K.Weapon.IsValid() && K.Weapon.GetWeapon() && IndexOf(K.Weapon.InstanceID) == INDEX_NONE)
        {
            FObolonSlot& S = Weapons.AddDefaulted_GetRef();
            S.Weapon = K.Weapon.GetWeapon();
            S.Item = K.Weapon;
            S.Pocket = P;
        }
        else if (!K.GearID.IsNone())
        {
            FObolonGearItem& G = Gear.AddDefaulted_GetRef();
            G.GearID = K.GearID;
            G.InstanceID = K.GearInstance;
            G.Durability = K.Durability;
            G.Pocket = P;
        }
    }
    Recount();
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

EObolonPocket UObolonInventory::NextPocket(FName Id, const FGuid& Inst, EObolonPocket Now) const
{
    int32 Size = SizeOf(Id);
    bool bBulky = false, bGear = false;
    if (Inst.IsValid())
    {
        const int32 W = IndexOf(Inst);
        const FObolonGearItem* G = Gear.FindByPredicate([&](const FObolonGearItem& X) { return X.InstanceID == Inst; });
        const UObolonArmor* A = G ? G->GetArmor() : nullptr;
        if (W == INDEX_NONE && !A) return EObolonPocket::None;
        Size = A ? A->ItemSize : SizeOf(Weapons[W].Weapon);
        bBulky = A && A->ItemSize > 2;
        bGear = true;
    }
    for (int32 K = 1; K < Pockets; ++K)
    {
        const EObolonPocket P = EObolonPocket((int32(Now) + K) % Pockets);
        if (GetFree(P) < Size || (bGear ? P == EObolonPocket::Rig || (bBulky && P != EObolonPocket::Pack) : !Fits(Id, P))) continue;
        return P;
    }
    return EObolonPocket::None;
}

bool UObolonInventory::Move(const FObolonStack& What, EObolonPocket To)
{
    FObolonStack* S = Stacks.FindByPredicate([&](const FObolonStack& X) { return X.ItemID == What.ItemID && X.Count == What.Count && X.Pocket == What.Pocket; });
    if (!S || To == S->Pocket || !Fits(S->ItemID, To) || GetFree(To) < SizeOf(S->ItemID)) return false;
    S->Pocket = To;
    OnChanged.Broadcast();
    return true;
}

bool UObolonInventory::MoveInstance(const FGuid& Id, EObolonPocket To)
{
    if (FObolonSlot* W = FindWeapon(Id); W && W->Place == EObolonWeaponPlace::Pack && To != EObolonPocket::Rig && GetFree(To) >= SizeOf(W->Weapon)) { W->Pocket = To; OnChanged.Broadcast(); return true; }
    FObolonGearItem* G = Gear.FindByPredicate([&](const FObolonGearItem& X) { return X.InstanceID == Id; });
    const UObolonArmor* A = G ? G->GetArmor() : nullptr;
    if (!A || To == EObolonPocket::Rig || GetFree(To) < A->ItemSize || (A->ItemSize > 2 && To != EObolonPocket::Pack)) return false;
    G->Pocket = To;
    OnChanged.Broadcast();
    return true;
}

float UObolonInventory::GetWeight() const
{
    float Kg = 0;
    for (const FObolonStack& S : Stacks) if (const FObolonItemDefinition* D = Define(S.ItemID)) Kg += D->Weight * S.Count;
    for (const FObolonSlot& W : Weapons) if (W.Weapon) Kg += W.Weapon->Weight;
    for (const FObolonGearItem& G : Gear) if (const UObolonArmor* A = G.GetArmor()) Kg += A->Mass;
    return Kg;
}

// ---------------------------------------------------------------- Оружие

TArray<EObolonWeaponPlace> UObolonInventory::PlacesFor(const UObolonWeapon* W)
{
    using P = EObolonWeaponPlace;
    if (!W) return {};
    switch (W->WeaponCategory)
    {
    case EObolonWeaponCategory::Pistol: return {P::HolsterRight, P::HolsterLeft};
    case EObolonWeaponCategory::Automatic: case EObolonWeaponCategory::Shotgun: case EObolonWeaponCategory::Rifle: return {P::Primary, P::Secondary};
    case EObolonWeaponCategory::Melee: return {P::Melee};
    default: return {};
    }
}

bool UObolonInventory::HasMount(EObolonWeaponPlace P) const
{
    return P != EObolonWeaponPlace::Pack && (bSecondMounts || bUnlimited || (P != EObolonWeaponPlace::Secondary && P != EObolonWeaponPlace::HolsterLeft));
}

// Ответ — номер EObolonWeaponPlace: Pack вместе с карманом или место на теле. −1 — некуда.
int32 UObolonInventory::FindPlaceFor(const UObolonWeapon* W, EObolonPocket& Pocket) const
{
    Pocket = EObolonPocket::None;
    if (!W) return -1;
    for (const EObolonWeaponPlace P : PlacesFor(W)) if (HasMount(P) && !FindAt(P)) return int32(P);
    // Автомат, дробовик и винтовка ни в карман, ни в рюкзак не лезут.
    const int32 Size = SizeOf(W);
    if (Size > 0) Pocket = FindPocket(Size, false, false);
    if (bUnlimited && Pocket == EObolonPocket::None) Pocket = EObolonPocket::Pack;
    return Pocket == EObolonPocket::None ? -1 : int32(EObolonWeaponPlace::Pack);
}

int32 UObolonInventory::AddWeapon(const FObolonWeaponInstance& Item)
{
    UObolonWeapon* W = Item.GetWeapon();
    EObolonPocket Pocket;
    const int32 Place = FindPlaceFor(W, Pocket);
    if (!W || !Item.IsValid() || Place < 0 || IndexOf(Item.InstanceID) != INDEX_NONE) return INDEX_NONE;
    FObolonSlot S;
    S.Weapon = W;
    S.Item = Item;
    S.Place = EObolonWeaponPlace(Place);
    S.Pocket = Pocket;
    const int32 I = Weapons.Add(S);
    OnArms.Broadcast();
    OnChanged.Broadcast();
    return I;
}

bool UObolonInventory::RemoveWeapon(const FGuid& Id, FObolonWeaponInstance& Out)
{
    const int32 I = IndexOf(Id);
    if (I == INDEX_NONE) return false;
    Out = Weapons[I].Item;
    Weapons.RemoveAt(I);
    OnArms.Broadcast();
    OnChanged.Broadcast();
    return true;
}

void UObolonInventory::PlaceWeapon(const FGuid& Id)
{
    FObolonSlot* S = FindWeapon(Id);
    if (!S || S->Place != EObolonWeaponPlace::Pack) return;
    const TArray<EObolonWeaponPlace> Fit = PlacesFor(S->Weapon).FilterByPredicate([this](EObolonWeaponPlace P) { return HasMount(P); });
    if (Fit.IsEmpty()) return;
    const EObolonWeaponPlace* Free = Fit.FindByPredicate([this](EObolonWeaponPlace P) { return !FindAt(P); });
    const EObolonWeaponPlace To = Free ? *Free : Fit[0];
    // Меняются местами: снятое ложится в те же ячейки.
    for (FObolonSlot& Old : Weapons) if (Old.Place == To) { Old.Place = EObolonWeaponPlace::Pack; Old.Pocket = S->Pocket; }
    S->Place = To;
    S->Pocket = EObolonPocket::None;
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

int32 UObolonInventory::AddRounds(FName Type, int32 Count, int32 Max)
{
    const int32 N = Put(Type, FMath::Clamp(Count, 0, FMath::Max(0, Max - GetRounds(Type))));
    if (N) { Recount(); OnArms.Broadcast(); OnChanged.Broadcast(); }
    return N;
}

int32 UObolonInventory::TakeRounds(FName Type, int32 Count)
{
    const int32 N = Pull(Type, FMath::Clamp(Count, 0, GetRounds(Type)));
    if (N) { Recount(); OnArms.Broadcast(); OnChanged.Broadcast(); }
    return N;
}

// ---------------------------------------------------------------- Снятая экипировка

bool UObolonInventory::AddGear(const FObolonGearItem& Item)
{
    const UObolonArmor* A = Item.GetArmor();
    if (!A || !Item.IsValid() || Item.Inside.Num() || Gear.ContainsByPredicate([&](const FObolonGearItem& G) { return G.InstanceID == Item.InstanceID; })) return false;
    const EObolonPocket P = bUnlimited ? EObolonPocket::Pack : FindPocket(A->ItemSize, A->ItemSize > 2, false);
    if (P == EObolonPocket::None) return false;
    Gear.Add_GetRef(Item).Pocket = P;
    OnChanged.Broadcast();
    return true;
}

bool UObolonInventory::RemoveGear(const FGuid& Id, FObolonGearItem& Out)
{
    const int32 I = Gear.IndexOfByPredicate([&](const FObolonGearItem& G) { return G.InstanceID == Id; });
    if (I == INDEX_NONE) return false;
    Out = Gear[I];
    Out.Pocket = EObolonPocket::None;
    Gear.RemoveAt(I);
    OnChanged.Broadcast();
    return true;
}

// ---------------------------------------------------------------- Загрузка

void UObolonInventory::SetArms(const TArray<FObolonSlot>& InWeapons, const TArray<FObolonGearItem>& InGear)
{
    Weapons.Reset();
    TSet<FGuid> Seen;
    for (FObolonSlot S : InWeapons)
    {
        // Модель могли удалить из игры, а испорченное сохранение — повторить один экземпляр дважды.
        S.Weapon = S.Item.GetWeapon();
        bool bTwice = false;
        Seen.Add(S.Item.InstanceID, &bTwice);
        if (!S.Weapon || bTwice || !S.Item.IsValid()) continue;
        if (S.Place != EObolonWeaponPlace::Pack && FindAt(S.Place)) { S.Place = EObolonWeaponPlace::Pack; S.Pocket = EObolonPocket::Pack; }
        Weapons.Add(S);
    }
    Gear = InGear;
    bArmed = true;
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

void UObolonInventory::SetStacks(const TArray<FObolonStack>& In)
{
    Stacks = In;
    Stacks.RemoveAll([](const FObolonStack& S) { return S.ItemID.IsNone() || S.Count <= 0; });
    Rounds.Reset();
    Recount();
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

void UObolonInventory::Clear()
{
    Stacks.Reset();
    Weapons.Reset();
    Gear.Reset();
    Rounds.Reset();
    Recount();
    OnArms.Broadcast();
    OnChanged.Broadcast();
}

void UObolonInventory::Adopt(const TMap<FName, int32>& OldItems, const TMap<FName, int32>& OldRounds, const TArray<FObolonSlot>& OldWeapons, const TArray<FObolonGearItem>& OldGear, TArray<FObolonPacked>& Left)
{
    Clear();
    // Первым — то, что висело на теле: ему крепления нужнее.
    TArray<FObolonSlot> Order = OldWeapons;
    Order.StableSort([](const FObolonSlot& A, const FObolonSlot& B) { return (A.Place == EObolonWeaponPlace::Pack ? 99 : int32(A.Place)) < (B.Place == EObolonWeaponPlace::Pack ? 99 : int32(B.Place)); });
    for (const FObolonSlot& S : Order) if (S.Item.IsValid() && S.Item.GetWeapon() && IndexOf(S.Item.InstanceID) == INDEX_NONE && AddWeapon(S.Item) == INDEX_NONE) Left.AddDefaulted_GetRef().Weapon = S.Item;
    auto Keep = [&](const TMap<FName, int32>& From)
    {
        for (const auto& P : From)
        {
            const int32 N = P.Value > 0 ? P.Value - Put(P.Key, P.Value) : 0;
            if (N <= 0) continue;
            Left.AddDefaulted_GetRef().ItemID = P.Key;
            Left.Last().Count = N;
        }
    };
    Keep(OldRounds);
    Keep(OldItems);
    Recount();
    for (const FObolonGearItem& G : OldGear)
    {
        if (!G.IsValid() || AddGear(G)) continue;
        FObolonPacked& K = Left.AddDefaulted_GetRef();
        K.GearID = G.GearID;
        K.GearInstance = G.InstanceID;
        K.Durability = G.Durability;
    }
    bArmed = true;
    OnArms.Broadcast();
    OnChanged.Broadcast();
}
