#include "ObolonStash.h"
#include "ObolonCharacter.h"
#include "ObolonInteractPrivate.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"

using namespace ObolonObj;

const FName AObolonStash::Home(TEXT("PRY.Home.Stash"));

// ---------------------------------------------------------------- Содержимое

void FObolonStashState::Add(FName Item, int32 Count)
{
    const int32 Stack = UObolonInventory::SizeOf(Item) > 0 ? UObolonInventory::StackOf(Item) : 9999;
    for (FObolonStack& S : Stacks)
    {
        if (S.ItemID != Item || Count <= 0) continue;
        const int32 N = FMath::Clamp(Stack - S.Count, 0, Count);
        S.Count += N;
        Count -= N;
    }
    for (; Count > 0; Count -= Stack) Stacks.Add({Item, FMath::Min(Count, Stack), EObolonPocket::None});
}

void FObolonStashState::Add(const FObolonPacked& P)
{
    if (!P.ItemID.IsNone()) Add(P.ItemID, P.Count);
    else if (P.Weapon.IsValid()) Weapons.Add(P.Weapon);
    else if (!P.GearID.IsNone())
    {
        FObolonGearItem& G = Gear.AddDefaulted_GetRef();
        G.GearID = P.GearID;
        G.InstanceID = P.GearInstance.IsValid() ? P.GearInstance : FGuid::NewGuid();
        G.Durability = P.Durability;
    }
}

int32 FObolonStashState::CountCells() const
{
    int32 N = 0;
    for (const FObolonStack& S : Stacks) N += UObolonInventory::SizeOf(S.ItemID);
    for (const FObolonWeaponInstance& W : Weapons) N += FMath::Max(4, UObolonInventory::SizeOf(W.GetWeapon()));
    for (const FObolonGearItem& G : Gear) if (const UObolonArmor* A = G.GetArmor()) N += A->ItemSize + (G.Inside.Num() ? A->ExtraSlots : 0);
    return N;
}

// ---------------------------------------------------------------- Шкаф

AObolonStash::AObolonStash()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    RootComponent = Body;
    Solid(Body);
    Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
    Lid->SetupAttachment(Body);
    Touchable(Lid);
}

void AObolonStash::Setup(const FObolonCellObject& O)
{
    StashID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Lid->SetStaticMesh(MeshOf(O.Param(TEXT("Lid"))));
    LidAt = VectorOf(O.Param(TEXT("LidAt")));
    LidMove = VectorOf(O.Param(TEXT("LidMove")));
    LidTurn = RotatorOf(O.Param(TEXT("LidTurn")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Шкаф")));
    SoundName = O.Param(TEXT("Sound"), TEXT("Storage"));
    Slots = FMath::Max(1, FMath::RoundToInt32(O.Number(TEXT("Slots"), 160)));
    for (const auto& P : ItemsOf(O.Param(TEXT("Items")))) Inside.Add(P.Key, P.Value);
    int32 N = 0;
    for (const FName Id : NamesOf(O.Param(TEXT("Gear"))))
        if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(Id))
        {
            FObolonGearItem G = FObolonGearItem::Make(A);
            G.InstanceID = FGuid::NewDeterministicGuid(O.ObjectId.ToString() + FString::FromInt(N++));
            Inside.Gear.Add(G);
        }
    SetOpen(false);
}

void AObolonStash::SetOpen(bool bOpen) { Lid->SetRelativeLocationAndRotation(bOpen ? LidAt + LidMove : LidAt, bOpen ? LidTurn : FRotator::ZeroRotator); }

void AObolonStash::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, StashID, Title, S.PriorityStorage, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Stash.Open"), EObolonInteractionType::Storage, T(TEXT("Открыть")));
}

void AObolonStash::OnUsed_Implementation(AActor*)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P) return;
    SetOpen(true);
    ObolonState::Play(this, SoundName, .8f);
    P->OpenPanel(this);
}

void AObolonStash::FillPage(FObolonPanelPage& Page) const
{
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    const auto* Who = P ? Cast<AObolonCharacter>(P->GetPawn()) : nullptr;
    if (!Who) return;
    Page.Title = Title;
    Page.Text = ObolonGoods::Load(*P->Inventory, *Who->Stats);
    Page.Verb = T(TEXT("Переложить"));
    Page.AllVerb = T(TEXT("Всё из этого отделения"));
    Page.Heads[0] = T(TEXT("С собой"));
    Page.Heads[1] = FText::FromString(FString::Printf(TEXT("В шкафу: занято %d из %d"), Inside.CountCells(), Slots));
    ObolonGoods::Body(*P->Inventory, *Who, Page, 0, false);
    ObolonGoods::Fill(*P->Inventory, Page, 0);
    TMap<FName, int32> Seen;
    for (const FObolonGearItem& G : Inside.Gear) if (const UObolonArmor* A = G.GetArmor()) { FObolonPanelRow& R = Page.Rows[1].Add_GetRef(ObolonGoods::Row(G, *A)); R.Note = ObolonGoods::About(G, *A); }
    for (const FObolonWeaponInstance& W : Inside.Weapons) if (const UObolonWeapon* K = W.GetWeapon()) Page.Rows[1].Add({ObolonRow::Of(W.InstanceID), K->DisplayName, FText::FromString(FString::Printf(TEXT("%.0f %%"), W.Durability))});
    for (const FObolonStack& S : Inside.Stacks) { FObolonPanelRow& R = Page.Rows[1].Add_GetRef(ObolonGoods::Row(S, Seen)); R.Name = ObolonText::Item(S.ItemID, S.Count); R.Note = FText(); }
}

bool AObolonStash::Pick(int32 Column, FName Row, bool bAll, AActor* User)
{
    const bool bDone = Column ? Take(Row, User) : Put(Row, bAll, User);
    if (bDone) bTouched = true;
    ObolonState::Play(this, bDone ? TEXT("Take") : TEXT("Deny"), .6f);
    return true;
}

bool AObolonStash::Put(FName Row, bool bAll, AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    auto* Who = Cast<AObolonCharacter>(User);
    UObolonInventory* Bag = P ? P->Inventory.Get() : nullptr;
    if (!Bag || !Who) return false;
    auto Full = [this] { Say(this, T(TEXT("Шкаф полон"))); return false; };
    const FGuid Id = ObolonRow::Id(Row);
    if (Id.IsValid())
    {
        FObolonWeaponInstance W;
        FObolonGearItem G;
        if (Bag->FindWeapon(Id)) { if (GetFree() < 4) return Full(); if (Who->Arsenal->TakeInstance(Id, W)) { Inside.Weapons.Add(W); return true; } }
        if (Bag->RemoveGear(Id, G)) { if (GetFree() < 6) { Bag->AddGear(G); return Full(); } Inside.Gear.Add(G); return true; }
        for (const EObolonGearSlot S : UObolonEquipmentComponent::Wearable())
        {
            const FObolonGearItem* On = Who->Equipment->GetWorn(S);
            if (!On || On->InstanceID != Id) continue;
            if (GetFree() < 20) return Full();
            if (Who->Equipment->TakeOff(S, G)) { Inside.Gear.Add(G); return true; }
        }
        return false;
    }
    const FObolonStack* S = ObolonGoods::Find(*Bag, Row);
    if (!S) return false;
    // Номера стопок сдвигаются, пока их убирают, поэтому сначала список.
    const FObolonStack First = *S;
    TArray<FObolonStack> List;
    if (bAll) { for (const FObolonStack& X : Bag->GetStacks()) if (X.Pocket == First.Pocket) List.Add(X); } else List.Add(First);
    bool bAny = false;
    for (const FObolonStack& X : List)
    {
        if (GetFree() < UObolonInventory::SizeOf(X.ItemID)) return bAny || Full();
        if (!Bag->Remove(X.ItemID, X.Count)) continue;
        Inside.Add(X.ItemID, X.Count);
        bAny = true;
    }
    return bAny;
}

bool AObolonStash::Take(FName Row, AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    auto* Who = Cast<AObolonCharacter>(User);
    UObolonInventory* Bag = P ? P->Inventory.Get() : nullptr;
    if (!Bag || !Who) return false;
    if (const FGuid Id = ObolonRow::Id(Row); Id.IsValid())
    {
        if (const int32 I = Inside.Weapons.IndexOfByPredicate([&](const FObolonWeaponInstance& W) { return W.InstanceID == Id; }); I != INDEX_NONE)
        {
            if (!Who->Arsenal->AddInstance(Inside.Weapons[I], false)) { Say(this, T(TEXT("Нет свободного крепления"))); return false; }
            Inside.Weapons.RemoveAt(I);
            return true;
        }
        const int32 I = Inside.Gear.IndexOfByPredicate([&](const FObolonGearItem& G) { return G.InstanceID == Id; });
        const UObolonArmor* A = I == INDEX_NONE ? nullptr : Inside.Gear[I].GetArmor();
        if (!A) return false;
        // Пустое место на теле — сразу надеть.
        const bool bOn = !Who->Equipment->GetWorn(A->Slot);
        if (bOn ? !Who->Equipment->Wear(Inside.Gear[I]) : !Bag->AddGear(Inside.Gear[I])) { Say(this, T(Inside.Gear[I].Inside.Num() ? TEXT("С вещами внутри — только на себя: снимите то, что надето") : TEXT("Нет места"))); return false; }
        Inside.Gear.RemoveAt(I);
        return true;
    }
    FString Name = Row.ToString(), Number;
    const FName Item(*(Name.Split(TEXT("#"), &Name, &Number) ? Name : Row.ToString()));
    int32 Skip = FCString::Atoi(*Number);
    for (int32 I = 0; I < Inside.Stacks.Num(); ++I)
    {
        FObolonStack& S = Inside.Stacks[I];
        if (S.ItemID != Item || Skip-- > 0) continue;
        const int32 N = Bag->Add(Item, S.Count);
        if (N <= 0) { Say(this, Bag->WhyNot(Item)); return false; }
        if ((S.Count -= N) <= 0) Inside.Stacks.RemoveAt(I);
        return true;
    }
    return false;
}

void AObolonStash::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonStashState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bTouched = true;
    if (S.bWhole) { Inside = S; return; }
    for (const FObolonStack& X : S.Stacks) Inside.Add(X.ItemID, X.Count);
    Inside.Weapons.Append(S.Weapons);
    Inside.Gear.Append(S.Gear);
}

void AObolonStash::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonStashState S = Inside;
    S.StashID = StashID;
    S.bWhole = true;
    ObolonState::Pack(S, Saved);
}

void AObolonStash::Send(AObolonPlayer* Who, const TArray<FObolonPacked>& Things)
{
    if (!Who || Things.IsEmpty()) return;
    auto* Registry = UObolonWorldRegistrySubsystem::Get(Who);
    if (!Registry || !Registry->FindObject(Home))
    {
        const APawn* Pawn = Who->GetPawn();
        for (int32 I = 0; Pawn && I < Things.Num(); ++I)
        {
            FHitResult Hit;
            FVector At = Pawn->GetActorLocation() + FRotator(0, I * 47, 0).Vector() * (70 + I * 4);
            if (Pawn->GetWorld()->LineTraceSingleByChannel(Hit, At, At - FVector(0, 0, 400), ECC_Pawn, FCollisionQueryParams(TEXT("ObolonSpill"), false, Pawn))) At = Hit.ImpactPoint;
            AObolonPickup::Lay(Pawn->GetWorld(), FTransform(FRotator(0, I * 47, 0), At), Things[I], {});
        }
        return;
    }
    Who->Say(FText::FromString(FString::Printf(TEXT("Не поместилось и ждёт дома в шкафу: %d"), Things.Num())));
    if (auto* Live = Cast<AObolonStash>(Registry->GetCellObjectActor(Home)))
    {
        for (const FObolonPacked& P : Things) Live->Inside.Add(P);
        Live->bTouched = true;
        return;
    }
    FObolonCellObjectState Saved;
    FObolonStashState S;
    Registry->GetCellObjectState(Home, Saved);
    ObolonState::Unpack(Saved, S);
    for (const FObolonPacked& P : Things) S.Add(P);
    ObolonState::Pack(S, Saved);
    Registry->SetCellObjectState(Saved);
}
