// Проверка инвентаря этапа 7: ячейки, стопки, рюкзаки, разгрузка, вес, вещи на земле, сохранение и старые записи.
// Часть: -ProbePart=Bag (Tools\MeasureJump.ps1 -City -Only Bag).
#include "ObolonProbe.h"
#include "ObolonCheckpoint.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonHome.h"
#include "ObolonInteriorTypes.h"
#include "ObolonInventory.h"
#include "ObolonStash.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonProbeBag
{
    using P = EObolonPocket;
    struct FBagMem { TMap<FName, int32> Things; float A = 0, B = 0; int32 N = 0; FGuid Id; FVector At = FVector::ZeroVector; };

    static FObolonGearItem Piece(const TCHAR* Id) { return FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(Id)); }
    static FObolonWeaponInstance Gun(const TCHAR* Id) { return FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(Id)); }
    /** Герой в обычной одежде с пустыми карманами. */
    static UObolonInventory* Bare(AObolonCharacter* Who)
    {
        UObolonInventory* Bag = AObolonPlayer::Get(Who)->Inventory;
        TArray<FGuid> All;
        for (const FObolonSlot& S : Bag->GetWeapons()) All.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : All) Who->Arsenal->TakeInstance(Id, Out);
        Bag->Clear();
        Who->Equipment->SetItems({});
        return Bag;
    }
    static void Sweep(UWorld* W) { for (TActorIterator<AObolonPickup> It(W); It; ++It) if (It->bDropped) It->Destroy(); }
    static AObolonPickup* Lying(UWorld* W, FName Gear) { for (TActorIterator<AObolonPickup> It(W); It; ++It) if (It->bDropped && It->GearID == Gear && !It->IsActorBeingDestroyed()) return *It; return nullptr; }
    static void Count(const FObolonPacked& K, TMap<FName, int32>& Out)
    {
        if (!K.ItemID.IsNone()) Out.FindOrAdd(K.ItemID) += K.Count;
        else if (K.Weapon.IsValid()) ++Out.FindOrAdd(K.Weapon.WeaponID);
        else if (!K.GearID.IsNone()) ++Out.FindOrAdd(K.GearID);
    }
    static bool Waiting(const UObject* World, FObolonStashState& Out)
    {
        auto* R = UObolonWorldRegistrySubsystem::Get(World);
        FObolonCellObjectState Saved;
        return R && R->GetCellObjectState(AObolonStash::Home, Saved) && ObolonState::Unpack(Saved, Out);
    }
    /** Всё, что есть у героя, на земле и в домашнем шкафу: ничего не должно пропасть и удвоиться. */
    static TMap<FName, int32> Census(AObolonCharacter* Who)
    {
        TMap<FName, int32> Out;
        const UObolonInventory* Bag = AObolonPlayer::Get(Who)->Inventory;
        for (const FObolonStack& S : Bag->GetStacks()) Out.FindOrAdd(S.ItemID) += S.Count;
        for (const FObolonSlot& S : Bag->GetWeapons()) ++Out.FindOrAdd(S.Item.WeaponID);
        auto Gear = [&](const FObolonGearItem& G) { ++Out.FindOrAdd(G.GearID); for (const FObolonPacked& K : G.Inside) Count(K, Out); };
        for (const FObolonGearItem& G : Bag->GetGear()) Gear(G);
        for (const FObolonGearItem& G : Who->Equipment->GetItems()) Gear(G);
        for (TActorIterator<AObolonPickup> It(Who->GetWorld()); It; ++It) if (It->bDropped && !It->IsActorBeingDestroyed()) { Count(It->Describe(), Out); for (const FObolonPacked& K : It->Inside) Count(K, Out); }
        auto Stash = [&](const auto& In)
        {
            for (const FObolonStack& S : In.Stacks) Out.FindOrAdd(S.ItemID) += S.Count;
            for (const auto& W : In.Weapons) ++Out.FindOrAdd(W.WeaponID);
            for (const auto& G : In.Gear) Gear(G);
        };
        for (TActorIterator<AObolonStash> It(Who->GetWorld()); It; ++It) Stash(It->GetInside());
        const auto* Registry = UObolonWorldRegistrySubsystem::Get(Who);
        const bool bHome = Registry && Registry->GetCellObjectActor(AObolonStash::Home);
        // Дом далеко и не загружен: отложенное лежит в записанном состоянии шкафа.
        if (FObolonStashState Far; !bHome && Waiting(Who, Far)) Stash(Far);
        for (auto It = Out.CreateIterator(); It; ++It) if (It->Value <= 0) It.RemoveCurrent();
        return Out;
    }
    static FString Differs(const TMap<FName, int32>& A, const TMap<FName, int32>& B)
    {
        FString Out;
        TSet<FName> Keys;
        for (const auto& X : A) Keys.Add(X.Key);
        for (const auto& X : B) Keys.Add(X.Key);
        for (const FName K : Keys) if (A.FindRef(K) != B.FindRef(K)) Out += FString::Printf(TEXT("%s: %d → %d; "), *K.ToString(), A.FindRef(K), B.FindRef(K));
        return Out;
    }
}
using namespace ObolonProbeBag;

void AObolonProbe::AddBagChecks()
{
    TSharedRef<FBagMem> Mem = MakeShared<FBagMem>();
    auto Now = [](float) { return true; };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89); }, Ready);
    Then([this]
    {
        // Числа из ТЗ 7.2: сколько ячеек и сколько штук в стопке.
        static const struct { const TCHAR* Id; int32 Size, Stack; } Table[] = {
            {TEXT("Bandage"), 1, 3}, {TEXT("Medkit"), 2, 1}, {TEXT("Painkiller"), 1, 5}, {TEXT("Water"), 2, 1}, {TEXT("Canned"), 1, 2}, {TEXT("AmmoPistol"), 1, 30}, {TEXT("AmmoRifle"), 1, 30},
            {TEXT("AmmoShell"), 1, 10}, {TEXT("GrenadeFrag"), 1, 1}, {TEXT("Tools"), 4, 1}, {TEXT("Coupon"), 0, 9999}, {TEXT("KeyMarket"), 0, 1}};
        FString Bad;
        for (const auto& T : Table)
            if (!UObolonInventory::Define(T.Id)) Bad += FString(T.Id) + TEXT(" нет; ");
            else if (UObolonInventory::SizeOf(T.Id) != T.Size || UObolonInventory::StackOf(T.Id) != T.Stack) Bad += FString::Printf(TEXT("%s %d/%d вместо %d/%d; "), T.Id, UObolonInventory::SizeOf(T.Id), UObolonInventory::StackOf(T.Id), T.Size, T.Stack);
        auto* Lib = UObolonGearLibrary::Get();
        if (UObolonInventory::SizeOf(Lib->FindWeapon(TEXT("Beretta"))) != 3) Bad += TEXT("пистолет не 3; ");
        if (const auto* V = Lib->FindArmor(TEXT("VestLight")); !V || V->ItemSize != 6) Bad += TEXT("бронежилет не 6; ");
        int32 Sights = 0;
        for (const FObolonItemDefinition& D : UObolonItemSet::Get()->Items) if (Lib->FindAttachment(D.ItemID) && D.ItemID != TEXT("Flashlight")) { ++Sights; if (D.ItemSize != 1 || D.MaxStack != 1) Bad += D.ItemID.ToString() + TEXT(" не 1/1; "); }
        Check(TEXT("Сумка: размеры и стопки как в ТЗ"), Bad.IsEmpty() && Sights > 0, Bad.IsEmpty() ? FString::Printf(TEXT("%d вещей и %d модификаций"), int32(UE_ARRAY_COUNT(Table)), Sights) : Bad);
        // Патрон каждого оружия — вещь с весом.
        FString NoAmmo;
        for (const auto& Pair : Lib->GetWeapons()) if (const UObolonWeapon* W = Pair.Value; W && W->IsGun() && !W->AmmoType.IsNone()) { const auto* D = UObolonInventory::Define(W->AmmoType); if (!D || D->Weight <= 0 || !UObolonInventory::IsAmmo(W->AmmoType)) NoAmmo += W->WeaponID.ToString() + TEXT(" "); }
        Check(TEXT("Сумка: патроны каждого оружия лежат в ячейках"), NoAmmo.IsEmpty(), NoAmmo.IsEmpty() ? TEXT("все") : NoAmmo);
    }, Now);
    Then([this]
    {
        UObolonInventory* Bag = Bare(Me());
        FString Got;
        bool bOk = Bag->GetSlotCount() == 6 && Bag->GetCells(P::Trousers) == 4 && Bag->GetCells(P::Jacket) == 2;
        Got = FString::Printf(TEXT("без рюкзака %d"), Bag->GetSlotCount());
        for (const auto& K : {TPair<const TCHAR*, int32>(TEXT("BackpackSmall"), 12), {TEXT("Backpack"), 16}, {TEXT("BackpackLarge"), 20}})
        {
            Me()->Equipment->SetItems({Piece(K.Key)});
            bOk &= Bag->GetSlotCount() == K.Value;
            Got += FString::Printf(TEXT(", %s %d"), K.Key, Bag->GetSlotCount());
        }
        Me()->Equipment->SetItems({Piece(TEXT("BackpackLarge")), Piece(TEXT("Jacket")), Piece(TEXT("Rig"))});
        bOk &= Bag->GetSlotCount() == 20 && Bag->GetCells(P::Rig) == 4;
        Check(TEXT("Сумка: 6 ячеек без рюкзака, 12, 16 и не больше 20 с рюкзаком"), bOk, Got + FString::Printf(TEXT(", с курткой и разгрузкой %d + %d"), Bag->GetSlotCount(), Bag->GetCells(P::Rig)));
    }, Now);
    Then([this]
    {
        UObolonInventory* Bag = Bare(Me());
        const int32 Bandages = Bag->Add(TEXT("Bandage"), 4), Cells = Bag->GetSlotsUsed();
        const int32 Water = Bag->Add(TEXT("Water"), 5), Full = Bag->GetSlotsUsed();
        Check(TEXT("Сумка: стопки и место кончаются"), Bandages == 4 && Cells == 2 && Water == 2 && Full == 6 && Bag->Add(TEXT("Canned"), 1) == 0, FString::Printf(TEXT("4 бинта в %d ячейках, воды вошло %d из 5, занято %d"), Cells, Water, Full));
        const bool bLoose = Bag->Add(TEXT("Coupon"), 250) == 250 && Bag->Add(TEXT("KeyMarket"), 1) == 1 && Bag->GetSlotsUsed() == 6;
        Check(TEXT("Сумка: деньги и ключи отдельно, места не занимают"), bLoose, FString::Printf(TEXT("занято %d"), Bag->GetSlotsUsed()));
        const bool bTools = Bag->Add(TEXT("Tools"), 1) == 0;
        Bag->SetItems({});
        const bool bPocket = Bag->Add(TEXT("Tools"), 1) == 0;
        Me()->Equipment->SetItems({Piece(TEXT("BackpackSmall"))});
        const bool bPack = Bag->Add(TEXT("Tools"), 1) == 1;
        Check(TEXT("Сумка: набор инструментов только в рюкзак"), bTools && bPocket && bPack, Bag->WhyNot(TEXT("Tools")).ToString());
    }, Now);
    Then([this]
    {
        UObolonInventory* Bag = Bare(Me());
        const bool bOne = Bag->AddWeapon(Gun(TEXT("AK47"))) != INDEX_NONE, bPistol = Bag->AddWeapon(Gun(TEXT("Beretta"))) != INDEX_NONE;
        const bool bTwo = Bag->AddWeapon(Gun(TEXT("Saiga"))) != INDEX_NONE;
        Me()->Equipment->SetItems({Piece(TEXT("BackpackSmall"))});
        const bool bInPack = Bag->AddWeapon(Gun(TEXT("Saiga"))) != INDEX_NONE;
        Me()->Equipment->SetItems({Piece(TEXT("BackpackSmall")), Piece(TEXT("Rig"))});
        const bool bSecond = Bag->AddWeapon(Gun(TEXT("Saiga"))) != INDEX_NONE, bThird = Bag->AddWeapon(Gun(TEXT("AK47"))) != INDEX_NONE;
        const bool bSide = Bag->AddWeapon(Gun(TEXT("Beretta"))) != INDEX_NONE;
        const int32 Used = Bag->GetSlotsUsed();
        const bool bCells = Bag->AddWeapon(Gun(TEXT("Beretta"))) != INDEX_NONE && Bag->GetSlotsUsed() == Used + 3;
        Check(TEXT("Сумка: одно оружие на спине, дробовик не лезет в рюкзак, второе — с разгрузкой"), bOne && bPistol && !bTwo && !bInPack && bSecond && !bThird,
            FString::Printf(TEXT("первое %d, второе без разгрузки %d, в рюкзак %d, с разгрузкой %d, третье %d"), bOne, bTwo, bInPack, bSecond, bThird));
        Check(TEXT("Сумка: пистолет в кобуре, третий занимает 3 ячейки"), bSide && bCells, FString::Printf(TEXT("занято %d → %d"), Used, Bag->GetSlotsUsed()));
        FObolonGearItem Off;
        Me()->Equipment->TakeOff(EObolonGearSlot::Rig, Off);
        int32 Long = 0;
        for (const FObolonSlot& S : Bag->GetWeapons()) Long += UObolonInventory::SizeOf(S.Weapon) == 0;
        int32 Floor = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Floor += It->bDropped && It->Item.IsValid() && !It->IsActorBeingDestroyed();
        Check(TEXT("Сумка: сняли разгрузку — второе оружие лежит рядом, а не пропало"), Long == 1 && Floor >= 1, FString::Printf(TEXT("длинных на спине %d, на земле %d"), Long, Floor));
        Sweep(GetWorld());
    }, Now);
    // Полный рюкзак: снять, поднять, сменить.
    Then([this, Mem]
    {
        UObolonInventory* Bag = Bare(Me());
        Me()->Equipment->SetItems({Piece(TEXT("Backpack"))});
        Bag->Add(TEXT("Water"), 3);
        Bag->Add(TEXT("Canned"), 4);
        Mem->Things = Census(Me());
        Mem->N = Bag->GetUsed(P::Pack);
        AObolonPlayer* Player = AObolonPlayer::Get(this);
        const FGuid Id = Me()->Equipment->GetWorn(EObolonGearSlot::Back)->InstanceID;
        Player->Pick(0, FName(*Id.ToString()), false, Me());
        const AObolonPickup* On = Lying(GetWorld(), TEXT("Backpack"));
        const FString Lost = Differs(Mem->Things, Census(Me()));
        Check(TEXT("Сумка: снятый полный рюкзак лежит на земле со всем содержимым"), On && On->Inside.Num() > 0 && Bag->GetSlotCount() == 6 && Lost.IsEmpty(), FString::Printf(TEXT("внутри %d стопок. %s"), On ? On->Inside.Num() : 0, *Lost));
        Mem->Id = Id;
    }, Now);
    Then([this, Mem]
    {
        AObolonPickup* On = Lying(GetWorld(), TEXT("Backpack"));
        if (On) IObolonUsable::Execute_OnUsed(On, Me());
    }, [](float T) { return T > .4f; });
    Then([this, Mem]
    {
        UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        const FString Lost = Differs(Mem->Things, Census(Me()));
        const auto* Back = Me()->Equipment->GetWorn(EObolonGearSlot::Back);
        Check(TEXT("Сумка: поднятый рюкзак снова надет, вещи в нём"), Back && Back->InstanceID == Mem->Id && Bag->GetUsed(P::Pack) == Mem->N && Lost.IsEmpty() && !Lying(GetWorld(), TEXT("Backpack")), FString::Printf(TEXT("в рюкзаке %d ячеек. %s"), Bag->GetUsed(P::Pack), *Lost));
        // Полный рюкзак внутрь другого не кладётся, пустой — можно.
        FObolonGearItem Full = Piece(TEXT("BackpackSmall")), Empty = Piece(TEXT("BackpackSmall"));
        FObolonPacked K;
        K.ItemID = TEXT("Water");
        K.Count = 1;
        Full.Inside.Add(K);
        const bool bFull = Bag->AddGear(Full), bEmpty = Bag->AddGear(Empty);
        Check(TEXT("Сумка: полный рюкзак в рюкзак не лезет, пустой — лезет"), !bFull && bEmpty, FString::Printf(TEXT("полный %d, пустой %d"), bFull, bEmpty));
        FObolonGearItem Out;
        Bag->RemoveGear(Empty.InstanceID, Out);
        // Одежда хранит своё: куртка с вещами в карманах.
        Me()->Equipment->SetItems({Piece(TEXT("Jacket"))});
        Bag->Clear();
        Bag->Add(TEXT("Painkiller"), 5);
        const bool bInJacket = Bag->GetUsed(P::Jacket) == 1;
        FObolonGearItem Coat;
        Me()->Equipment->TakeOff(EObolonGearSlot::Jacket, Coat);
        const bool bKept = Coat.Inside.Num() == 1 && Bag->Has(TEXT("Painkiller")) == 0;
        Me()->Equipment->Wear(Coat);
        Check(TEXT("Сумка: снятая куртка хранит вещи в карманах"), bInJacket && bKept && Bag->Has(TEXT("Painkiller")) == 5, FString::Printf(TEXT("в куртке %d, после надевания %d"), Coat.Inside.Num(), Bag->Has(TEXT("Painkiller"))));
    }, [](float T) { return T > .4f; });
    // Вес: ступени и настоящий бег.
    Then([this]
    {
        UObolonStats* S = Me()->Stats;
        const auto* Bag = AObolonPlayer::Get(this)->Inventory.Get();
        Me()->WeighLoad();
        const float Want = Bag->GetWeight() + [this] { float Kg = 0; for (const auto& G : Me()->Equipment->GetItems()) if (const auto* A = G.GetArmor()) Kg += A->Mass; return Kg; }();
        Check(TEXT("Вес: всё, что несёт и носит герой"), FMath::IsNearlyEqual(S->GetCarryWeight(), Want, .05f), FString::Printf(TEXT("%.2f кг, ожидалось %.2f"), S->GetCarryWeight(), Want));
        FString Text;
        TArray<float> Cost, Speed;
        TArray<bool> Run;
        for (const float Kg : {5.f, 14.f, 20.f, 27.f, 31.f})
        {
            S->SetCarryWeight(Kg);
            Cost.Add(S->GetEncumbranceMultiplier());
            Speed.Add(S->GetCarrySpeed());
            Run.Add(S->CanSprint());
            Text += FString::Printf(TEXT("%.0f кг ×%.2f шаг %.2f%s; "), Kg, Cost.Last(), Speed.Last(), Run.Last() ? TEXT("") : TEXT(" без спринта"));
        }
        const bool bOk = Cost[0] == 1 && Cost[1] > 1 && Cost[2] > Cost[1] && Cost[3] >= Cost[2] && Speed[0] == 1 && Speed[1] == 1 && Speed[2] == 1 && Speed[3] < 1 && Speed[4] <= Speed[3] && Run[3] && !Run[4];
        Check(TEXT("Вес: ступени 10, 18, 25 и 30 кг"), bOk, Text);
        Me()->WeighLoad();
    }, Now);
    for (const bool bHeavy : {false, true})
    {
        Then([this, bHeavy]
        {
            UObolonInventory* Bag = Bare(Me());
            Bag->bUnlimited = true;
            if (bHeavy) for (int32 I = 0; I < 60 && Bag->GetWeight() < 32; ++I) Bag->Add(TEXT("Water"), 1);
            Bag->bUnlimited = false;
            Me()->WeighLoad();
            Me()->Stats->Refill();
            City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89);
        }, Ready);
        Then([this] { Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [](float T) { return T > 1.6f; });
        Then([this, Mem, bHeavy]
        {
            (bHeavy ? Mem->B : Mem->A) = Me()->GetVelocity().Size2D();
            ReleaseAll();
            if (!bHeavy) return;
            Check(TEXT("Вес: с 32 кг герой идёт и не спринтует"), Mem->A > 450 && Mem->B > 100 && Mem->B < Mem->A * .75f, FString::Printf(TEXT("налегке %.0f см/с, с грузом %.0f см/с (%.1f кг)"), Mem->A, Mem->B, Me()->Stats->GetCarryWeight()));
            Bare(Me());
        }, [](float T) { return T > .5f; });
    }
    // Окно: Tab, F перекладывает, X кладёт на землю, деньги не выбрасываются.
    Then([this]
    {
        UObolonInventory* Bag = Bare(Me());
        Me()->Equipment->SetItems({Piece(TEXT("BackpackSmall"))});
        Bag->Add(TEXT("Canned"), 2);
        Bag->Add(TEXT("Coupon"), 40);
        Key(EKeys::Tab, true);
    }, [](float T) { return T > .08f; });
    Then([this] { Key(EKeys::Tab, false); }, [](float T) { return T > .5f; });
    Then([this]
    {
        AObolonPlayer* Player = AObolonPlayer::Get(this);
        UObolonInventory* Bag = Player->Inventory;
        FObolonPanelPage Page;
        Player->FillPage(Page);
        bool bGroups = Page.Groups[0].Num() == 1 && Page.Groups[1].Num() == 4;
        const P Was = Bag->GetStacks().Num() ? Bag->GetStacks()[0].Pocket : P::None;
        Player->Shift(1, TEXT("Canned"), Me());
        const P Became = Bag->GetStacks().Num() ? Bag->GetStacks()[0].Pocket : P::None;
        Player->Pick(1, TEXT("Coupon"), true, Me());
        const bool bMoney = Bag->Has(TEXT("Coupon")) == 40;
        Player->Pick(1, TEXT("Canned"), true, Me());
        int32 Cans = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) if (It->bDropped && It->ItemId == TEXT("Canned")) Cans += It->Count;
        Check(TEXT("Окно: разделы, переложить, на землю"), Player->IsPanelOpen() && bGroups && Was != Became && bMoney && Cans == 2 && !Bag->Has(TEXT("Canned")),
            FString::Printf(TEXT("разделов %d и %d, место %d → %d, деньги остались %d, на земле банок %d"), Page.Groups[0].Num(), Page.Groups[1].Num(), int32(Was), int32(Became), bMoney, Cans));
        Player->ClosePanel();
        Sweep(GetWorld());
    }, Now);
    // Сохранение: ячейки, содержимое, вещи на земле.
    Then([this, Mem]
    {
        AObolonPlayer* Player = AObolonPlayer::Get(this);
        UObolonInventory* Bag = Bare(Me());
        Me()->Equipment->SetItems({Piece(TEXT("BackpackLarge")), Piece(TEXT("Jacket")), Piece(TEXT("Rig"))});
        Bag->AddWeapon(Gun(TEXT("AK47")));
        Bag->AddRounds(TEXT("AmmoRifle"), 75);
        Bag->Add(TEXT("Water"), 2);
        Bag->Add(TEXT("Bandage"), 5);
        Bag->Add(TEXT("Coupon"), 33);
        FObolonGearItem Full = Piece(TEXT("BackpackSmall"));
        FObolonPacked K;
        K.ItemID = TEXT("Canned");
        K.Count = 2;
        Full.Inside.Add(K);
        AObolonPickup::DropGear(Me(), Full);
        Mem->Things = Census(Me());
        TArray<FString> Cells;
        for (const FObolonStack& S : Bag->GetStacks()) Cells.Add(FString::Printf(TEXT("%s%d%d"), *S.ItemID.ToString(), S.Count, int32(S.Pocket)));
        Mem->N = GetTypeHash(FString::Join(Cells, TEXT(",")));
        const bool bSaved = Player->SaveGame();
        Bare(Me());
        Sweep(GetWorld());
        Check(TEXT("Сумка: запись"), bSaved && Player->LoadGame(), TEXT("сохранено и загружено"));
    }, Ready);
    Then([this, Mem]
    {
        TArray<FString> Cells;
        for (const FObolonStack& S : AObolonPlayer::Get(this)->Inventory->GetStacks()) Cells.Add(FString::Printf(TEXT("%s%d%d"), *S.ItemID.ToString(), S.Count, int32(S.Pocket)));
        const FString Lost = Differs(Mem->Things, Census(Me()));
        Check(TEXT("Сумка: после загрузки всё на своих местах"), Lost.IsEmpty() && Mem->N == int32(GetTypeHash(FString::Join(Cells, TEXT(",")))), Lost.IsEmpty() ? FString::Join(Cells, TEXT(",")) : Lost);
        // Запись до этапа 7: одна большая сумка, патроны отдельно, четыре ствола.
        const FString Slot = AObolonPlayer::GetSlot();
        UObolonSave* Old = Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
        if (!Old) { Check(TEXT("Старая запись"), false, TEXT("не прочиталась")); return; }
        Old->bCells = false;
        Old->Stacks.Reset();
        Old->Dropped.Reset();
        Old->Items = {{TEXT("Water"), 9}, {TEXT("Canned"), 11}, {TEXT("Bandage"), 7}, {TEXT("Metal"), 14}, {TEXT("Coupon"), 120}, {TEXT("Tools"), 1}, {TEXT("KeyMarket"), 1}};
        Old->Rounds = {{TEXT("AmmoRifle"), 240}, {TEXT("AmmoShell"), 33}, {TEXT("AmmoPistol"), 90}};
        Old->Weapons.Reset();
        for (const TCHAR* Id : {TEXT("AK47"), TEXT("Saiga"), TEXT("Beretta"), TEXT("Revolver")})
        {
            FObolonSlot& S = Old->Weapons.AddDefaulted_GetRef();
            S.Item = Gun(Id);
            S.Weapon = S.Item.GetWeapon();
            S.Place = EObolonWeaponPlace::Pack;
        }
        Old->InHand = Old->Weapons[0].Item.InstanceID;
        Old->Gear = {Piece(TEXT("Helmet"))};
        Old->Worn = {Piece(TEXT("Backpack")), Piece(TEXT("VestLight"))};
        Mem->Things = Old->Items;
        Mem->Things.Append(Old->Rounds);
        for (const FObolonSlot& S : Old->Weapons) ++Mem->Things.FindOrAdd(S.Item.WeaponID);
        for (const FObolonGearItem& G : Old->Gear) ++Mem->Things.FindOrAdd(G.GearID);
        for (const FObolonGearItem& G : Old->Worn) ++Mem->Things.FindOrAdd(G.GearID);
        Sweep(GetWorld());
        Check(TEXT("Старая запись открывается"), UGameplayStatics::SaveGameToSlot(Old, Slot, 0) && AObolonPlayer::Get(this)->LoadGame(), TEXT("да"));
    }, Ready);
    Then([this, Mem]
    {
        const UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        const FString Lost = Differs(Mem->Things, Census(Me()));
        bool bOver = false;
        for (const P Where : {P::Trousers, P::Jacket, P::Pack, P::Rig}) bOver |= Bag->GetUsed(Where) > Bag->GetCells(Where);
        Check(TEXT("Старая запись: ничего не пропало и не удвоилось, лишнее отложено"), Lost.IsEmpty() && !bOver && Me()->Arsenal->GetItemId().IsValid(), Lost.IsEmpty() ? FString::Printf(TEXT("в сумке занято %d из %d"), Bag->GetSlotsUsed(), Bag->GetSlotCount()) : Lost);
        Bare(Me());
        Sweep(GetWorld());
        UGameplayStatics::DeleteGameInSlot(AObolonPlayer::GetSlot(), 0);
        Mem->Things.Reset();
        if (FObolonStashState Far; Waiting(this, Far)) for (const FObolonStack& S : Far.Stacks) Mem->Things.FindOrAdd(S.ItemID) += S.Count;
        const auto* Home = GetDefault<UObolonHomeSettings>();
        City->PlaceAt(Me(), Home->Feet, FRotator(0, Home->Yaw, 0));
    }, Ready);
    // Герой пришёл домой: в настоящем шкафу и отложенное, и то, что было там с начала игры.
    Then([] {}, [this](float T) { return Cast<AObolonStash>(UObolonWorldRegistrySubsystem::Get(this)->GetCellObjectActor(AObolonStash::Home)) || T > 25; });
    Then([this, Mem]
    {
        const auto* Live = Cast<AObolonStash>(UObolonWorldRegistrySubsystem::Get(this)->GetCellObjectActor(AObolonStash::Home));
        TMap<FName, int32> Have;
        if (Live) for (const FObolonStack& S : Live->GetInside().Stacks) Have.FindOrAdd(S.ItemID) += S.Count;
        TMap<FName, int32> Want = Mem->Things;
        for (const auto& X : TMap<FName, int32>{{TEXT("AmmoRifle"), 60}, {TEXT("Bandage"), 2}, {TEXT("Canned"), 2}, {TEXT("Water"), 2}, {TEXT("CigObrii"), 20}, {TEXT("Lighter"), 1}}) Want.FindOrAdd(X.Key) += X.Value;
        const FString Lost = Differs(Want, Have);
        Check(TEXT("Старая запись: дома в шкафу лежит отложенное и то, что было там сначала"), Live && Mem->Things.Num() && Lost.IsEmpty() && Live->GetInside().Gear.Num() >= 2, Lost.IsEmpty() ? FString::Printf(TEXT("видов отложено %d"), Mem->Things.Num()) : Lost);
    }, Ready);
}

void AObolonProbe::AddOldSaveChecks()
{
    TSharedRef<FBagMem> Mem = MakeShared<FBagMem>();
    TSharedRef<FVector> Feet = MakeShared<FVector>(FVector::ZeroVector);
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1.5f) || Late(T); };
    const FString File = UObolonCheckpointSubsystem::SlotName();
    Then([this, Mem, Feet, File]
    {
        const auto* Save = Cast<UObolonSave>(UGameplayStatics::LoadGameFromSlot(File, 0));
        if (!Save) { Check(TEXT("Запись игрока читается"), false, File); return; }
        auto Gear = [&](const FObolonGearItem& G) { ++Mem->Things.FindOrAdd(G.GearID); for (const FObolonPacked& K : G.Inside) ObolonProbeBag::Count(K, Mem->Things); };
        for (const FObolonStack& S : Save->Stacks) Mem->Things.FindOrAdd(S.ItemID) += S.Count;
        for (const FObolonSlot& S : Save->Weapons) ++Mem->Things.FindOrAdd(S.Item.WeaponID);
        for (const FObolonGearItem& G : Save->Gear) Gear(G);
        for (const FObolonGearItem& G : Save->Worn) Gear(G);
        Mem->N = Save->Dropped.Num();
        *Feet = Save->Feet;
        Check(TEXT("Запись игрока открывается"), Save->bCells && UObolonCheckpointSubsystem::Get(this)->Load(), FString::Printf(TEXT("предметов города %d, стволов %d, стопок %d, надето %d, брошено %d"),
            Save->Objects.Num(), Save->Weapons.Num(), Save->Stacks.Num(), Save->Worn.Num(), Save->Dropped.Num()));
    }, Ready);
    Then([this, Mem, Feet]
    {
        TMap<FName, int32> Have;
        const UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        auto Gear = [&](const FObolonGearItem& G) { ++Have.FindOrAdd(G.GearID); for (const FObolonPacked& K : G.Inside) ObolonProbeBag::Count(K, Have); };
        for (const FObolonStack& S : Bag->GetStacks()) Have.FindOrAdd(S.ItemID) += S.Count;
        for (const FObolonSlot& S : Bag->GetWeapons()) ++Have.FindOrAdd(S.Item.WeaponID);
        for (const FObolonGearItem& G : Bag->GetGear()) Gear(G);
        for (const FObolonGearItem& G : Me()->Equipment->GetItems()) Gear(G);
        int32 Lying = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Lying += It->bDropped && !It->IsActorBeingDestroyed();
        const FString Lost = Differs(Mem->Things, Have);
        Check(TEXT("Запись игрока: все вещи на месте"), Lost.IsEmpty() && Lying == Mem->N, Lost.IsEmpty() ? FString::Printf(TEXT("видов %d, на земле %d из %d"), Have.Num(), Lying, Mem->N) : Lost);
        const double Off = FVector::Dist(Me()->GetFeet(), *Feet);
        Check(TEXT("Запись игрока: герой там, где сохранился"), Off < 100 && !Me()->Stats->IsDead(), FString::Printf(TEXT("%.0f см"), Off));
        Mem->Things = Census(Me());
        Check(TEXT("Запись игрока: сохраняется заново и открывается"), AObolonPlayer::Get(this)->SaveGame() && AObolonPlayer::Get(this)->LoadGame(), TEXT("да"));
    }, Ready);
    Then([this, Mem]
    {
        const FString Lost = Differs(Mem->Things, Census(Me()));
        Check(TEXT("Запись игрока: во второй раз ничего не пропало"), Lost.IsEmpty(), Lost.IsEmpty() ? FString::Printf(TEXT("видов %d"), Mem->Things.Num()) : Lost);
    }, Ready);
}
