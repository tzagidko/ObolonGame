// Проверка ларька во дворе: генератор и свет, второй торговец, ставня, покупка, подъезд верхом, сохранение.
// Часть: -ProbePart=Kiosk (Tools\MeasureJump.ps1 -City -Only Kiosk).
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonGuide.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInterior.h"
#include "ObolonInventory.h"
#include "ObolonRider.h"
#include "ObolonMount.h"
#include "ObolonVendor.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonProbeKiosk
{
    const FName TraderId(TEXT("KSK.Vendor")), PowerId(TEXT("KSK.Generator"));
    struct FMem { int32 Beer = 0, Money = 0; };
    template <class T> static T* Find(const UObject* W, FName Id) { return Cast<T>(UObolonWorldRegistrySubsystem::Get(W)->GetCellObjectActor(Id)); }
    static AObolonVendor* Trader(const UObject* W) { return Find<AObolonVendor>(W, TraderId); }
    /** Пустые карманы, рюкзак и столько талонов. */
    static UObolonInventory* Empty(AObolonCharacter* Who, int32 Coupons, const TCHAR* Gun = nullptr)
    {
        UObolonInventory* Bag = AObolonPlayer::Get(Who)->Inventory;
        TArray<FGuid> Guns;
        for (const FObolonSlot& S : Bag->GetWeapons()) Guns.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : Guns) Who->Arsenal->TakeInstance(Id, Out);
        Bag->Clear();
        Who->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Backpack")))});
        Bag->Add(AObolonVendor::Money, Coupons);
        if (Gun) if (const auto* W = UObolonGearLibrary::Get()->FindWeapon(Gun)) Bag->AddWeapon(FObolonWeaponInstance::Make(W, 100));
        Who->Arsenal->EquipSpecial(nullptr);
        return Bag;
    }
    static int32 Lamps(const UObject* W)
    {
        int32 N = 0;
        for (const TCHAR* Id : {TEXT("KSK.Light"), TEXT("KSK.Sign"), TEXT("KSK.Fridge.L"), TEXT("KSK.Fridge.R")}) if (const auto* D = Find<AObolonDevice>(W, Id)) N += D->IsWorking();
        return N;
    }
}

void AObolonProbe::AddKioskChecks()
{
    using namespace ObolonProbeKiosk;
    const TSharedRef<FMem> Mem = MakeShared<FMem>();
    auto Now = [](float) { return true; };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1.2f) || Late(T); };
    /** Место перед окошком, метры от бабки: вперёд и вбок. */
    auto Front = [this](double X, double Y = 0) { const FTransform& At = UObolonWorldRegistrySubsystem::Get(this)->FindObject(TraderId)->Transform; return At.TransformPosition(FVector(X * 100, Y * 100, 0)); };
    auto Stand = [this, Front](double X, double Y = 0) { City->PlaceAt(Me(), Front(X, Y) + FVector(0, 0, 30), FRotator(-9, UObolonWorldRegistrySubsystem::Get(this)->FindObject(TraderId)->Transform.Rotator().Yaw + 180, 0)); }; // камера выше окошка: смотрят в него чуть вниз

    Then([this, Stand]
    {
        const bool bHas = UObolonWorldRegistrySubsystem::Get(this)->FindObject(TraderId) != nullptr;
        Check(TEXT("Бабка есть в реестре города"), bHas, TEXT(""));
        Empty(Me(), 100);
        if (bHas) Stand(1.9);
    }, Ready);
    Then([] {}, [](float T) { return T > 2; });
    Then([this]
    {
        AObolonVendor* V = Trader(this);
        if (!V || !V->Profile || !V->Profile->Stock || !V->Profile->Prices) { Check(TEXT("Бабка на месте"), false, V ? TEXT("нет данных") : TEXT("нет актора")); return; }
        FTransform Head;
        const bool bBody = V->GetFigure() && V->GetFigure()->IsShown() && V->GetFigure()->FindBone(TEXT("head"), Head);
        const FVector Eye = Me()->GetPawnViewLocation();
        FHitResult Hit;
        FCollisionQueryParams Q(TEXT("ObolonKiosk"), false, Me());
        Q.AddIgnoredActor(V);
        const bool bOpen = !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Head.GetLocation(), ECC_Visibility, Q);
        Check(TEXT("Бабка в окошке: голову видно от прилавка"), bBody && bOpen, FString::Printf(TEXT("фигура %d, голова на %.0f см от земли героя, мешает %s"), bBody, Head.GetLocation().Z - Me()->GetFeet().Z, *GetNameSafe(Hit.GetActor())));
        const auto* G = Find<AObolonGenerator>(this, PowerId);
        Check(TEXT("Генератор работает с начала игры, свет и холодильники горят"), G && G->GetState() == EObolonGeneratorState::Running && Lamps(this) == 4 && !V->IsDark(), FString::Printf(TEXT("генератор %d, ламп %d из 4"), G ? int32(G->GetState()) : -1, Lamps(this)));
        Check(TEXT("Окошко открыто, бабка поздоровалась"), V->GetShut() <= 0 && V->WhyClosed().IsEmpty() && !V->GetSpoken().IsNone(), V->GetSpoken().ToString());
        FString Bad;
        for (const FObolonStockRow& R : V->Profile->Stock->Rows)
        {
            const int32 Ask = V->Profile->Prices->Ask(R.ID, R.Pack), Pay = FMath::Max(V->Profile->Prices->Pay(R.ID, R.Pack), V->Profile->Prices->Pay(R.ID, 1) * R.Pack);
            if (!UObolonInventory::Define(R.ID) || Ask <= 0 || Pay > Ask) Bad += FString::Printf(TEXT("%s: просит %d, даёт %d; "), *R.ID.ToString(), Ask, Pay);
        }
        Check(TEXT("У всего товара есть цена, перепродать с выгодой нельзя"), Bad.IsEmpty() && V->Profile->Stock->Rows.Num() >= 10, Bad.IsEmpty() ? FString::FromInt(V->Profile->Stock->Rows.Num()) : Bad);
        int32 Said = 0;
        for (const auto& L : V->Profile->Lines) Said += L.Value.Lines.Num();
        Check(TEXT("Реплик не меньше пятнадцати"), Said >= 15, FString::Printf(TEXT("%d на %d поводов"), Said, V->Profile->Lines.Num()));
        FObolonInteractionData D;
        FVector At;
        const AActor* Seen = Me()->Interaction->FindInteractionTarget(&D, &At);
        FString Under;
        if (Seen != V)
        {
            FVector From, Dir;
            Me()->GetLookRay(From, Dir);
            TArray<FHitResult> All;
            GetWorld()->LineTraceMultiByObjectType(All, From, From + Dir * 700, FCollisionObjectQueryParams::AllObjects, Q);
            for (const FHitResult& H : All) Under += FString::Printf(TEXT("; %.0f см %s.%s"), H.Distance, *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()));
            Under += FString::Printf(TEXT("; взгляд %s от %s, до бабки %.0f"), *Dir.ToCompactString(), *From.ToCompactString(), FVector::Dist(Eye, V->GetActorLocation()));
        }
        Check(TEXT("От прилавка до бабки достать можно"), Seen == V && D.bEnabled, GetNameSafe(Seen) + TEXT(" ") + D.FailureText.ToString() + Under);
    }, Now);
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        if (!V) return;
        UObolonInventory* Bag = Empty(Me(), 3);
        Check(TEXT("Без талонов не продаёт"), !V->Buy(TEXT("Beer"), 1, Me()) && Bag->Has(AObolonVendor::Money) == 3 && !Bag->Has(TEXT("Beer")), TEXT(""));
        Bag = Empty(Me(), 100);
        const UObolonVendorPrices& Cost = *V->Profile->Prices;
        const FObolonStockRow* Row = V->FindRow(TEXT("Beer"));
        const int32 Had = Row ? V->GetLeft(*Row) : -9;
        int32 Must = 100;
        FString Bad;
        for (const TCHAR* Id : {TEXT("Beer"), TEXT("Ryvok"), TEXT("Canned"), TEXT("Apple"), TEXT("CigObrii")})
        {
            const FObolonStockRow* R = V->FindRow(Id);
            if (!R || !V->Buy(Id, 1, Me()) || Bag->Has(Id) != R->Pack) { Bad += FString(Id) + TEXT("; "); continue; }
            Must -= Cost.Ask(Id, R->Pack);
        }
        Check(TEXT("Покупка: пиво, «Ривок», консервы, яблоко, сигареты"), Bad.IsEmpty() && Bag->Has(AObolonVendor::Money) == Must && Row && V->GetLeft(*Row) == Had - 1, Bad + FString::Printf(TEXT("осталось %d, должно %d"), Bag->Has(AObolonVendor::Money), Must));
        Bag->Add(TEXT("BottleEmpty"), 1);
        const int32 Was = Bag->Has(AObolonVendor::Money);
        Check(TEXT("Пустую бутылку принимает"), V->Sell(TEXT("BottleEmpty"), false, Me()) && Bag->Has(AObolonVendor::Money) > Was, FString::Printf(TEXT("+%d"), Bag->Has(AObolonVendor::Money) - Was));
        while (Bag->Add(TEXT("Metal"), 1) == 1) {}
        const int32 Before = Bag->Has(AObolonVendor::Money), Beer = Bag->Has(TEXT("Beer"));
        Check(TEXT("Полные карманы: не продаёт, талоны на месте"), !V->Buy(TEXT("Beer"), 1, Me()) && Bag->Has(AObolonVendor::Money) == Before && Bag->Has(TEXT("Beer")) == Beer, FString::Printf(TEXT("талонов %d"), Before));
        Mem->Beer = Row ? V->GetLeft(*Row) : 0;
    }, Now);

    // ---- Оружие в руках: ставня вниз, убрал — вверх.
    Then([this] { Empty(Me(), 50, TEXT("AK47")); if (Me()->Arsenal->GetSlots().Num()) Me()->Arsenal->EquipInstance(FGuid(Me()->Arsenal->GetSlots()[0].Item.InstanceID)); }, [this](float T) { return T > 6 || (T > .6f && Trader(this) && Trader(this)->GetShut() >= 1); });
    Then([this]
    {
        AObolonVendor* V = Trader(this);
        FObolonInteractionData D;
        if (V) V->GetInteractionData(Me(), D);
        Check(TEXT("Достал автомат: окошко закрылось, торговли нет"), V && V->GetShut() >= 1 && !D.bEnabled && V->GetSpoken() == TEXT("Armed"), V ? FString::Printf(TEXT("ставня %.1f, %s, %s"), V->GetShut(), *D.FailureText.ToString(), *V->GetSpoken().ToString()) : TEXT(""));
        Me()->Arsenal->EquipSpecial(nullptr);
    }, [this](float T) { return T > 8 || (T > 1 && Trader(this) && Trader(this)->GetShut() <= 0); });
    Then([this] { AObolonVendor* V = Trader(this); Check(TEXT("Убрал автомат: окошко открылось"), V && V->GetShut() <= 0 && V->WhyClosed().IsEmpty() && V->GetSpoken() == TEXT("Calm"), V ? V->GetSpoken().ToString() : FString()); }, Now);

    // ---- Генератор заглушен: темно и не торгует; состояние и товар сохраняются.
    Then([this] { if (auto* G = Find<AObolonGenerator>(this, PowerId)) G->OnUsed_Implementation(Me()); }, [](float T) { return T > 2.5f; });
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        FObolonInteractionData D;
        if (V) V->GetInteractionData(Me(), D);
        Check(TEXT("Генератор заглушен: темно, бабка ругается и не торгует"), V && V->IsDark() && Lamps(this) == 0 && !D.bEnabled && V->GetSpoken() == TEXT("Dark"), V ? FString::Printf(TEXT("ламп %d, %s, %s"), Lamps(this), *D.FailureText.ToString(), *V->GetSpoken().ToString()) : TEXT(""));
        Mem->Money = Bag->Has(AObolonVendor::Money);
        Check(TEXT("Ларёк: запись"), AObolonPlayer::Get(this)->SaveGame(), TEXT(""));
        if (auto* G = Find<AObolonGenerator>(this, PowerId)) G->OnUsed_Implementation(Me());
    }, [this](float T) { return T > 12 || (T > 2 && Lamps(this) == 4 && Trader(this) && Trader(this)->GetShut() <= 0); });
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        Check(TEXT("Завёл снова: свет есть, окошко открыто"), V && !V->IsDark() && Lamps(this) == 4 && V->WhyClosed().IsEmpty() && V->GetSpoken() == TEXT("Light"), V ? V->GetSpoken().ToString() : FString());
        if (V) V->Buy(TEXT("Beer"), 2, Me());
        AObolonPlayer::Get(this)->LoadGame();
    }, Ready);
    Then([] {}, [](float T) { return T > 1.5f; });
    Then([this, Mem]
    {
        AObolonVendor* V = Trader(this);
        const FObolonStockRow* R = V ? V->FindRow(TEXT("Beer")) : nullptr;
        const auto* G = Find<AObolonGenerator>(this, PowerId);
        Check(TEXT("После загрузки: генератор стоит, пиво и талоны как в записи"), G && G->GetState() != EObolonGeneratorState::Running && V && V->IsDark() && R && V->GetLeft(*R) == Mem->Beer && AObolonPlayer::Get(this)->Inventory->Has(AObolonVendor::Money) == Mem->Money,
            FString::Printf(TEXT("генератор %d, пива %d (%d), талонов %d (%d)"), G ? int32(G->GetState()) : -1, R ? V->GetLeft(*R) : -1, Mem->Beer, AObolonPlayer::Get(this)->Inventory->Has(AObolonVendor::Money), Mem->Money));
        UGameplayStatics::DeleteGameInSlot(AObolonPlayer::GetSlot(), 0);
        if (auto* On = Find<AObolonGenerator>(this, PowerId)) On->OnUsed_Implementation(Me());
    }, [](float T) { return T > 3; });

    // ---- Подойти и подъехать: от окошка на восемь метров вперёд ни человеку, ни лошади ничего не мешает. Метка на карте.
    Then([this, Front]
    {
        FString Bad;
        FCollisionQueryParams Q(TEXT("ObolonKiosk"), false, Me());
        for (const bool bHorse : {false, true})
        {
            const float Radius = bHorse ? 55 : 34, Half = bHorse ? 100 : 88;
            for (double X = bHorse ? 1.9 : 1.35; X < 8; X += .5)
            {
                FVector At = Front(X);
                FHitResult Floor, Hit;
                if (GetWorld()->LineTraceSingleByChannel(Floor, At + FVector(0, 0, 250), At - FVector(0, 0, 300), ECC_Visibility, Q)) At.Z = Floor.ImpactPoint.Z;
                TArray<FOverlapResult> In;
                if (GetWorld()->OverlapMultiByChannel(In, At + FVector(0, 0, Half + 25), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Q))
                    for (const FOverlapResult& O : In) if (O.bBlockingHit) { Bad += FString::Printf(TEXT("%s %.1f м: %s; "), bHorse ? TEXT("верхом") : TEXT("пешком"), X, *GetNameSafe(O.GetComponent())); break; }
            }
        }
        Check(TEXT("К окошку можно подойти и подъехать"), Bad.IsEmpty(), Bad);
        const auto* Map = UObolonGuide::Get(this);
        bool bMark = false;
        if (Map) bMark = Map->FindPlace(TEXT("Kiosk")) != nullptr;
        Check(TEXT("Ларёк отмечен на карте"), bMark, TEXT(""));
    }, Now);
}
