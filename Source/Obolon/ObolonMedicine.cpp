#include "ObolonMedicine.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonDrunk.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonWeapon.h"

UObolonMedicineComponent::UObolonMedicineComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // только пока лечится
    auto Row = [this](const TCHAR* Id, float Seconds, float Heal, bool bBlood, bool bHeavy, bool bPain)
    {
        FObolonMedicine& M = Table.AddDefaulted_GetRef();
        M.ItemID = Id;
        M.Seconds = Seconds;
        M.Heal = Heal;
        M.bStopsBleeding = bBlood;
        M.bStopsHeavyBleeding = bHeavy;
        M.bEasesPain = bPain;
    };
    Row(TEXT("Bandage"), 2, 0, true, false, false);
    Row(TEXT("Medkit"), 3, 40, true, true, false);      // медицинский набор
    Row(TEXT("FirstAid"), 5, 70, true, true, false);    // аптечка
    Row(TEXT("Painkiller"), 1.5f, 0, false, false, true);
    auto Drink = [&](const TCHAR* Id, float Seconds, float Bottles, bool bRush, const TCHAR* Leaves)
    {
        Row(Id, Seconds, 0, false, false, false);
        Table.Last().Bottles = Bottles;
        Table.Last().bRush = bRush;
        Table.Last().Leaves = Leaves;
    };
    Drink(TEXT("Beer"), 5, 1, false, TEXT("BottleEmpty"));
    Drink(TEXT("Ryvok"), 3.4f, 0, true, TEXT(""));
    Drink(TEXT("Water"), 3.6f, -1, false, TEXT(""));
}

AObolonCharacter* UObolonMedicineComponent::Who() const { return Cast<AObolonCharacter>(GetOwner()); }

void UObolonMedicineComponent::BeginPlay()
{
    Super::BeginPlay();
    if (UObolonCombatComponent* C = UObolonCombatComponent::Of(GetOwner())) C->OnDamaged.AddDynamic(this, &UObolonMedicineComponent::Hurt);
}

bool UObolonMedicineComponent::Helps(FName ItemID, FText* Why) const
{
    const AObolonCharacter* P = Who();
    const FObolonMedicine* M = Find(ItemID);
    if (!P || !M || P->Stats->IsDead()) return false;
    const auto* E = P->Effects.Get();
    if (M->IsDrink())
    {
        // Пьёт только герой. В бою не до того; вода помогает, пока есть от чего.
        const TCHAR* No = !P->IsPlayerControlled() || P->Drunk->IsOut() ? TEXT("Сейчас нельзя") : P->Drunk->IsFight() ? TEXT("Не в бою") : M->bRush && E->Has(ObolonEffect::Rush) ? TEXT("Ещё действует") : M->Bottles < 0 && P->Drunk->GetLevel() <= 0 ? TEXT("Пить не хочется") : nullptr;
        if (No && Why) *Why = FText::FromString(No);
        return !No;
    }
    if (M->Heal > 0 && P->Stats->GetHealth() < P->Stats->MaxHealth) return true;
    if (M->bStopsBleeding && (E->Has(ObolonEffect::Bleeding) || E->Has(ObolonEffect::HeavyBleeding))) return true;
    if (M->bEasesPain && !E->Has(ObolonEffect::Painkiller) && (E->Has(ObolonEffect::Slow) || E->Has(ObolonEffect::Unsteady) || E->Has(ObolonEffect::Weakness) || E->Has(ObolonEffect::Exhaustion))) return true;
    if (Why) *Why = FText::FromString(M->Heal > 0 ? TEXT("Здоровье полное") : M->bStopsBleeding ? TEXT("Кровотечения нет") : TEXT("Обезболивающее не нужно"));
    return false;
}

bool UObolonMedicineComponent::Use(FName ItemID)
{
    AObolonCharacter* P = Who();
    // Лечится и охрана, из своих запасов. Говорит с экрана только герой.
    UObolonInventory* Bag = P ? P->Arsenal->GetBag() : nullptr;
    AObolonPlayer* Player = P ? Cast<AObolonPlayer>(P->GetController()) : nullptr;
    const FObolonMedicine* M = Find(ItemID);
    if (!P || !Bag || !M || IsBusy() || !P->Mount->IsOnFoot() || P->Stats->IsDead() || P->Effects->IsStunned()) return false;
    if (Bag->Has(ItemID) <= 0) { if (Player) Player->Say(FText::FromString(TEXT("Нет: ") + ObolonText::Item(ItemID).ToString())); return false; }
    FText Why;
    if (!Helps(ItemID, &Why)) { if (Player) Player->Say(Why); return false; }
    Current = Last = ItemID;
    Time = 0;
    Full = M->Seconds;
    P->Arsenal->Stow(TEXT("Medicine"));
    SetComponentTickEnabled(true);
    ObolonState::Play(P, ObolonText::ItemSound(ItemID), .5f);
    return true;
}

bool UObolonMedicineComponent::UseBest()
{
    const AObolonCharacter* P = Who();
    AObolonPlayer* Player = AObolonPlayer::Get(this);
    if (!P || !Player || IsBusy()) return false;
    auto Try = [&](std::initializer_list<const TCHAR*> Ids)
    {
        for (const TCHAR* Id : Ids) if (Player->Inventory->Has(Id) > 0 && Helps(Id)) return Use(Id);
        return false;
    };
    const float Lost = P->Stats->MaxHealth - P->Stats->GetHealth();
    if (P->Effects->Has(ObolonEffect::HeavyBleeding) && Try({TEXT("Medkit"), TEXT("FirstAid"), TEXT("Bandage")})) return true;
    if (P->Effects->Has(ObolonEffect::Bleeding) && Lost < 35 && Try({TEXT("Bandage")})) return true;
    if (Lost > 55 && Try({TEXT("FirstAid"), TEXT("Medkit")})) return true;
    if (Lost > 15 && Try({TEXT("Medkit"), TEXT("FirstAid")})) return true;
    if (Try({TEXT("Bandage"), TEXT("Painkiller")})) return true;
    Player->Say(FText::FromString(Lost < 1 && P->Effects->GetEffects().IsEmpty() ? TEXT("Лечение не нужно") : TEXT("Нет подходящего лекарства")));
    return false;
}

void UObolonMedicineComponent::Hurt(const FObolonDamageReport& Report)
{
    if (IsBusy() && Report.Kind != EObolonDamageKind::Bleeding && Report.Final >= InterruptDamage) Cancel();
}

void UObolonMedicineComponent::Cancel() { if (IsBusy()) Stop(false); }

void UObolonMedicineComponent::Stop(bool bDone)
{
    const FName Was = Current;
    Current = NAME_None;
    if (AObolonCharacter* P = Who()) P->Arsenal->Unstow(TEXT("Medicine"));
    OnFinished.Broadcast(Was, bDone);
}

void UObolonMedicineComponent::Finish()
{
    AObolonCharacter* P = Who();
    UObolonInventory* Bag = P ? P->Arsenal->GetBag() : nullptr;
    const FObolonMedicine* M = Find(Current);
    if (!P || !Bag || !M || !Bag->Remove(Current)) { Stop(false); return; }
    if (M->bStopsBleeding) P->Effects->Remove(ObolonEffect::Bleeding, true);
    if (P->Effects->Has(ObolonEffect::HeavyBleeding) && M->bStopsBleeding)
    {
        P->Effects->Remove(ObolonEffect::HeavyBleeding, true);
        if (!M->bStopsHeavyBleeding) P->Effects->Add(ObolonEffect::Bleeding, Current); // бинт держит, но сочится
    }
    if (M->bEasesPain) P->Effects->Add(ObolonEffect::Painkiller, Current);
    P->Stats->Heal(M->Heal);
    const FObolonMedicine Row = *M;
    Stop(true);
    if (Row.bRush) P->Drunk->Rush();
    if (Row.Bottles != 0) P->Drunk->Drink(Row.Bottles);
    // Пустая бутылка остаётся в сумке: её можно бросить или сдать. Нет места — падает рядом.
    if (!Row.Leaves.IsNone() && Bag->Add(Row.Leaves) <= 0) AObolonPickup::DropItem(P, Row.Leaves, 1);
}

void UObolonMedicineComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const AObolonCharacter* P = Who();
    if (IsBusy() && P)
    {
        // Помешали: сел на транспорт, упал, оглушён.
        if (!P->Mount->IsOnFoot() || P->Stats->IsDead() || P->Effects->IsStunned()) Cancel();
        // Сначала руки освобождаются от оружия. Пока одна заканчивает его убирать, другая уже достаёт бинт.
        else if ((!P->Arsenal->IsStowing() || P->Arsenal->GetStow() > .5f) && (Time += Dt) >= Full && P->Arsenal->GetEquipLeft() <= 0) Finish();
    }
    const bool bHands = IsBusy() && P && !P->Arsenal->IsStowing();
    Weight = FMath::FInterpConstantTo(Weight, bHands ? 1.f : 0.f, Dt, 5);
    if (!IsBusy() && Weight <= 0) SetComponentTickEnabled(false);
}
