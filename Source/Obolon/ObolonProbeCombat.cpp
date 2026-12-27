// Проверка этапа 5 настоящими клавишами: оружейная, бой и урон, смерть и контрольные точки, охрана.
// Части: -ProbePart=Armory | Combat | Death | Stealth (Tools\MeasureJump.ps1 -City -Only Armory,Combat,Death,Stealth).
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonArmory.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonCombat.h"
#include "ObolonCombatHud.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGuard.h"
#include "ObolonInteraction.h"
#include "ObolonInterior.h"
#include "ObolonMedicine.h"
#include "ObolonMelee.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonWeaponWheel.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonProbeArms
{
    static const FVector ArmoryAt(-5330, 4500, 650); // середина оружейной, см
    static AObolonWeaponRack* Rack(UWorld* W, const TCHAR* Name)
    {
        for (TActorIterator<AObolonWeaponRack> It(W); It; ++It) if (It->ActorHasTag(FName(*FString::Printf(TEXT("MKT.Armory.%s"), Name)))) return *It;
        return nullptr;
    }
    static FVector PointOf(const AObolonWeaponRack& R, int32 I) { return R.GetActorTransform().TransformPosition(R.GetSlots()[I].At.GetLocation()); }
    /** Где лежит каждый экземпляр: стойки, инвентарь игрока, земля, руки охраны. Больше одного места — удвоение. */
    static TMap<FGuid, int32> Census(UWorld* W)
    {
        TMap<FGuid, int32> All;
        for (TActorIterator<AObolonWeaponRack> It(W); It; ++It) for (const auto& S : It->GetSlots()) if (S.IsOccupied()) ++All.FindOrAdd(S.GetInstance());
        for (TActorIterator<AObolonPickup> It(W); It; ++It) if (It->Item.IsValid() && !It->IsActorBeingDestroyed()) ++All.FindOrAdd(It->Item.InstanceID);
        if (const AObolonPlayer* P = AObolonPlayer::Get(W)) { for (const auto& S : P->Inventory->GetWeapons()) ++All.FindOrAdd(S.Item.InstanceID); for (const auto& G : P->Inventory->GetGear()) ++All.FindOrAdd(G.InstanceID); }
        for (TActorIterator<AObolonCharacter> It(W); It; ++It)
        {
            for (const auto& G : It->Equipment->GetItems()) ++All.FindOrAdd(G.InstanceID);
            if (Cast<AObolonGuard>(*It)) for (const auto& S : It->Arsenal->GetSlots()) ++All.FindOrAdd(S.Item.InstanceID);
        }
        return All;
    }
    static int32 Doubles(const TMap<FGuid, int32>& All) { int32 N = 0; for (const auto& P : All) N += P.Value > 1; return N; }
    /** Состояние словами: по нему сравнивается «до» и «после». */
    static FString Describe(UWorld* W)
    {
        TArray<FString> Out;
        auto One = [](const FObolonWeaponInstance& I) { return FString::Printf(TEXT("%s:%.0f:%d:%s"), *I.WeaponID.ToString(), I.Durability, I.CurrentAmmo, *I.InstanceID.ToString().Left(6)); };
        for (TActorIterator<AObolonWeaponRack> It(W); It; ++It) for (const auto& S : It->GetSlots())
        {
            if (S.Weapon.IsValid()) Out.Add(S.SlotID.ToString() + TEXT("=") + One(S.Weapon));
            else if (S.Gear.IsValid()) Out.Add(S.SlotID.ToString() + TEXT("=") + S.Gear.GearID.ToString());
        }
        Out.Sort();
        TArray<FString> Bag;
        const AObolonPlayer* P = AObolonPlayer::Get(W);
        for (const auto& S : P->Inventory->GetWeapons()) Bag.Add(One(S.Item));
        for (const auto& R : P->Inventory->GetAllRounds()) if (R.Value) Bag.Add(FString::Printf(TEXT("%s=%d"), *R.Key.ToString(), R.Value));
        for (const auto& R : P->Inventory->GetItems()) Bag.Add(FString::Printf(TEXT("%s=%d"), *R.Key.ToString(), R.Value));
        if (const auto* Who = Cast<AObolonCharacter>(P->GetPawn())) for (const auto& G : Who->Equipment->GetItems()) Bag.Add(TEXT("worn ") + G.GearID.ToString());
        Bag.Sort();
        return FString::Join(Out, TEXT(" ")) + TEXT(" | ") + FString::Join(Bag, TEXT(" "));
    }
    /** Человек-мишень: тот же персонаж без контроллера. */
    static AObolonCharacter* Man(UWorld* W, const FVector& At, float Yaw)
    {
        FActorSpawnParameters S;
        S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AObolonCharacter* M = W->SpawnActor<AObolonCharacter>(At, FRotator(0, Yaw, 0), S);
        if (M) { M->Tags.Add(TEXT("ProbeMan")); M->Combat->BleedChance.Reset(); }
        return M;
    }
    static AObolonCharacter* TheMan(UWorld* W) { for (TActorIterator<AObolonCharacter> It(W); It; ++It) if (It->ActorHasTag(TEXT("ProbeMan")) && !It->IsActorBeingDestroyed()) return *It; return nullptr; }
    static FVector BoneAt(const AObolonCharacter* M, const TCHAR* Bone) { FTransform T; return M && M->GetFigure() && M->GetFigure()->FindBone(Bone, T) ? T.GetLocation() : FVector::ZeroVector; }
    static FObolonGearItem Wearable(const TCHAR* Id) { return FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(Id)); }
    struct FArmsMem { FString Text, Other; TMap<FGuid, int32> All; float A = 0, B = 0, C = 0; int32 N = 0, M = 0; FGuid Id; FVector At = FVector::ZeroVector; };
}
using namespace ObolonProbeArms;

// ---------------------------------------------------------------- Оружейная

void AObolonProbe::AddArmoryChecks()
{
    TSharedRef<FArmsMem> Mem = MakeShared<FArmsMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    auto Go = [this, Ready](FVector Feet, float Yaw) { Then([this, Feet, Yaw] { City->PlaceAt(Me(), Feet, FRotator(0, Yaw, 0)); }, Ready); };
    Go(ArmoryAt, 180);
    // Второй ремень — на разгрузке: без неё второе ружьё с места не взять.
    Then([this] { Me()->Equipment->SetItems({Wearable(TEXT("Rig")), Wearable(TEXT("BackpackLarge"))}); }, [](float) { return true; });
    Then([this, Mem]
    {
        int32 Racks = 0, Slots = 0, Full = 0, Shown = 0, Ticks = 0, Live = 0;
        for (TActorIterator<AObolonWeaponRack> It(GetWorld()); It; ++It)
        {
            if (!It->ActorHasTag(NAME_None)) ++Racks;
            Ticks += It->IsActorTickEnabled();
            for (const auto& S : It->GetSlots())
            {
                ++Slots;
                if (!S.IsOccupied()) continue;
                ++Full;
                if (S.Weapon.IsValid())
                {
                    Shown += S.Display && !S.Display->IsEmpty();
                    Ticks += S.Display && S.Display->IsComponentTickEnabled();
                    if (S.Display) for (UMeshComponent* C : S.Display->GetParts()) Live += C->IsSimulatingPhysics() || C->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
                }
                else Shown += S.GearParts.Num() > 0;
            }
        }
        Mem->All = Census(GetWorld());
        Check(TEXT("Оружейная: стойки и места"), Racks >= 10 && Slots >= 16, FString::Printf(TEXT("%d стоек, %d мест, занято %d"), Racks, Slots, Full));
        Check(TEXT("Оружейная: на каждом занятом месте модель"), Full > 8 && Shown == Full, FString::Printf(TEXT("%d из %d"), Shown, Full));
        Check(TEXT("Оружейная: модели стоят без Tick, физики и столкновений"), !Ticks && !Live, FString::Printf(TEXT("Tick %d, физика или столкновения %d"), Ticks, Live));
        Check(TEXT("Оружейная: у каждого экземпляра свой ID"), Doubles(Mem->All) == 0, FString::Printf(TEXT("%d экземпляров, повторов %d"), Mem->All.Num(), Doubles(Mem->All)));
    }, [](float) { return true; });

    // Взять настоящей кнопкой: подойти, посмотреть на место, нажать E.
    Go(FVector(-5440, 4805, 650), 90);
    Then([this, Mem]
    {
        AObolonWeaponRack* R = Rack(GetWorld(), TEXT("HomeStand"));
        Mem->N = INDEX_NONE;
        if (R) for (int32 I = 0; I < R->GetSlots().Num() && Mem->N < 0; ++I) if (R->GetSlots()[I].Weapon.IsValid()) Mem->N = I;
        if (Mem->N < 0) return;
        Mem->Id = R->GetSlots()[Mem->N].Weapon.InstanceID;
        Mem->M = Me()->Arsenal->GetSlots().Num();
        Me()->LookAt(PointOf(*R, Mem->N) + FVector(0, 0, 45));
    }, [](float T) { return T > .4f; });
    Then([this, Mem]
    {
        const AObolonWeaponRack* R = Rack(GetWorld(), TEXT("HomeStand"));
        const AActor* Under = Me()->FindUsable();
        Check(TEXT("Стойка под прицелом"), R && Under == R && Mem->N >= 0 && R->FindSlot(Me()) == Mem->N, Under ? Under->GetName() : TEXT("ничего"));
        Key(EKeys::E, true);
    }, [](float T) { return T > .15f; });
    Then([this] { Key(EKeys::E, false); }, [](float T) { return T > 1.4f; });
    Then([this, Mem]
    {
        const AObolonWeaponRack* R = Rack(GetWorld(), TEXT("HomeStand"));
        const bool bMine = Me()->Arsenal->GetSlots().Num() == Mem->M + 1 && AObolonPlayer::Get(this)->Inventory->IndexOf(Mem->Id) != INDEX_NONE;
        const bool bGone = R && Mem->N >= 0 && !R->GetSlots()[Mem->N].IsOccupied() && (!R->GetSlots()[Mem->N].Display || R->GetSlots()[Mem->N].Display->IsEmpty());
        Check(TEXT("E забирает оружие, со стойки оно исчезает"), bMine && bGone, FString::Printf(TEXT("в инвентаре: %s, место свободно: %s"), bMine ? TEXT("да") : TEXT("нет"), bGone ? TEXT("да") : TEXT("нет")));
        Check(TEXT("Взятое оружие одно"), Doubles(Census(GetWorld())) == 0, TEXT("повторов нет"));
    }, [](float) { return true; });
    // Положить обратно через окно стойки: E, выбрать строку, E.
    Then([this] { Key(EKeys::E, true); }, [](float T) { return T > .15f; });
    Then([this] { Key(EKeys::E, false); }, [](float T) { return T > .5f; });
    Then([this, Mem]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        AObolonWeaponRack* R = Rack(GetWorld(), TEXT("HomeStand"));
        const bool bPanel = P->IsPanelOpen();
        FObolonPanelPage Page;
        if (R) R->FillPage(Page);
        Check(TEXT("Свободное место открывает список подходящего"), bPanel && Page.Rows[0].Num() > 0, FString::Printf(TEXT("строк %d"), Page.Rows[0].Num()));
        if (R) R->Pick(0, FName(*Mem->Id.ToString()), false, Me());
        P->ClosePanel();
        const int32 I = R ? R->GetSlots().IndexOfByPredicate([&](const FObolonWeaponRackSlot& S) { return S.Weapon.InstanceID == Mem->Id; }) : INDEX_NONE;
        Check(TEXT("Положенное видно на стойке и ушло из инвентаря"), I >= 0 && P->Inventory->IndexOf(Mem->Id) == INDEX_NONE && R->GetSlots()[I].Display && !R->GetSlots()[I].Display->IsEmpty(), FString::Printf(TEXT("место %d"), I));
    }, [](float T) { return T > .5f; });
    Then([this, Mem]
    {
        // Что куда помещается, и обмен.
        AObolonWeaponRack* Long = Rack(GetWorld(), TEXT("LongRack")), *Small = Rack(GetWorld(), TEXT("Pistols"));
        AObolonPlayer* P = AObolonPlayer::Get(this);
        auto* Lib = UObolonGearLibrary::Get();
        FText Why;
        const bool bPistol = Long && Long->Fits(0, FObolonWeaponInstance::Make(Lib->FindWeapon(TEXT("Beretta"))), &Why);
        const bool bRifle = Small && Small->Fits(0, FObolonWeaponInstance::Make(Lib->FindWeapon(TEXT("AK47"))));
        Check(TEXT("Неподходящее место отказывает"), Long && Small && !bPistol && !bRifle, Why.ToString());
        const FGuid Mine = Me()->Arsenal->GetItemId();
        int32 Busy = INDEX_NONE;
        const FObolonWeaponInstance* My = Me()->Arsenal->GetItem();
        if (Long && My) for (int32 I = 0; I < Long->GetSlots().Num() && Busy < 0; ++I) if (Long->GetSlots()[I].Weapon.IsValid() && Long->Fits(I, *My)) Busy = I;
        const FGuid Theirs = Busy >= 0 ? Long->GetSlots()[Busy].Weapon.InstanceID : FGuid();
        const bool bPut = Busy >= 0 && Long->Put(Busy, Mine, Me());
        Check(TEXT("Обмен с занятым местом"), bPut && Long->GetSlots()[Busy].Weapon.InstanceID == Mine && P->Inventory->IndexOf(Theirs) != INDEX_NONE && P->Inventory->IndexOf(Mine) == INDEX_NONE, bPut ? TEXT("да") : TEXT("нет"));
        const int32 N = Census(GetWorld()).Num();
        Check(TEXT("После обмена ничего не пропало и не удвоилось"), N == Mem->All.Num() && Doubles(Census(GetWorld())) == 0, FString::Printf(TEXT("%d экземпляров, было %d"), N, Mem->All.Num()));
    }, [](float T) { return T > 1; });
    // Верстак: поставить модификацию, починить.
    Go(FVector(-5440, 4588, 650), 180);
    Then([this]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        AObolonWorkbench* Bench = nullptr;
        for (TActorIterator<AObolonWorkbench> It(GetWorld()); It; ++It) Bench = *It;
        const FGuid Id = Me()->Arsenal->GetItemId();
        const FObolonSlot* S = P->Inventory->FindWeapon(Id);
        P->Inventory->Add(TEXT("Metal"), 2);
        UObolonWeaponAttachment* Fit = nullptr;
        if (S) for (const EObolonAttachmentType Type : {EObolonAttachmentType::Sight, EObolonAttachmentType::Muzzle, EObolonAttachmentType::Magazine}) if (!Fit) for (UObolonWeaponAttachment* A : UObolonGearLibrary::Get()->GetFitting(S->Weapon, Type)) if (!S->Item.InstalledAttachments.Contains(A->AttachmentID)) { Fit = A; break; }
        if (Fit) P->Inventory->Add(Fit->AttachmentID, 1);
        const float Was = S ? S->Item.Durability : 0;
        Me()->Arsenal->SpendDurability(30);
        bool bFit = false;
        if (Bench && Fit)
        {
            Bench->OnUsed_Implementation(Me());
            Bench->Pick(0, FName(*Id.ToString()), false, Me());
            Bench->Pick(1, FName(*FString::Printf(TEXT("On.%s"), *Fit->AttachmentID.ToString())), false, Me());
            Bench->Pick(1, TEXT("Repair"), false, Me());
            S = P->Inventory->FindWeapon(Id);
            bFit = S && S->Item.InstalledAttachments.Contains(Fit->AttachmentID);
        }
        Check(TEXT("Верстак ставит модификацию"), bFit && Fit && !P->Inventory->Has(Fit->AttachmentID), Fit ? Fit->DisplayName.ToString() : TEXT("нет подходящей"));
        Check(TEXT("Верстак чинит"), S && S->Item.Durability > Was - 30 && P->Inventory->Has(TEXT("Metal")) >= 1, S ? FString::Printf(TEXT("%.0f %% после износа до %.0f %%"), S->Item.Durability, Was - 30) : TEXT(""));
        P->ClosePanel();
    }, [](float T) { return T > .5f; });
    // Сохранить, изменить, загрузить: стойки и инвентарь возвращаются вместе.
    Then([this, Mem]
    {
        Mem->Text = Describe(GetWorld());
        Mem->All = Census(GetWorld());
        Check(TEXT("Сохранение в оружейной"), AObolonPlayer::Get(this)->SaveGame(), TEXT("записано"));
        AObolonWeaponRack* R = Rack(GetWorld(), TEXT("Cabinet1"));
        int32 I = R ? R->GetSlots().IndexOfByPredicate([](const FObolonWeaponRackSlot& S) { return S.Weapon.IsValid(); }) : INDEX_NONE;
        if (I >= 0) R->Take(I, Me());
        Key(EKeys::J, true); // выбросить то, что в руках
    }, [](float T) { return T > .2f; });
    Then([this] { Key(EKeys::J, false); }, [](float T) { return T > 1.2f; });
    Then([this, Mem]
    {
        Mem->Other = Describe(GetWorld());
        Mem->N = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Mem->N += It->bDropped;
        Check(TEXT("Выброшенное лежит на полу, экземпляров столько же"), Mem->N == 1 && Census(GetWorld()).Num() == Mem->All.Num() && !Doubles(Census(GetWorld())), FString::Printf(TEXT("на полу %d"), Mem->N));
        AObolonPlayer::Get(this)->LoadGame();
    }, Ready);
    Then([this, Mem]
    {
        const FString Now = Describe(GetWorld());
        int32 Drops = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Drops += It->bDropped;
        if (Now != Mem->Text) UE_LOG(LogTemp, Warning, TEXT("ObolonProbe armory\nsaved  %s\nloaded %s"), *Mem->Text, *Now);
        Check(TEXT("Загрузка возвращает стойки и инвентарь"), Now == Mem->Text && Mem->Other != Mem->Text && !Drops && !Doubles(Census(GetWorld())), Now == Mem->Text ? TEXT("совпало") : TEXT("отличается, см. журнал"));
    }, [](float) { return true; });
    // Уйти, пока помещение не выгрузится, и вернуться.
    Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89); }, [this, Ready](float T)
    {
        int32 N = 0;
        for (TActorIterator<AObolonWeaponRack> It(GetWorld()); It; ++It) ++N;
        return (Ready(T) && !N) || Late(T);
    });
    Then([this]
    {
        int32 N = 0;
        for (TActorIterator<AObolonWeaponRack> It(GetWorld()); It; ++It) ++N;
        Check(TEXT("Вдали стоек в памяти нет"), !N, FString::Printf(TEXT("%d"), N));
    }, [](float) { return true; });
    Go(ArmoryAt, 180);
    Then([this, Mem]
    {
        const FString Now = Describe(GetWorld());
        if (Now != Mem->Text) UE_LOG(LogTemp, Warning, TEXT("ObolonProbe armory\nbefore %s\nafter  %s"), *Mem->Text, *Now);
        Check(TEXT("После выгрузки всё на своих местах"), Now == Mem->Text && !Doubles(Census(GetWorld())), Now == Mem->Text ? TEXT("совпало") : TEXT("отличается, см. журнал"));
    }, [](float) { return true; });
}

// ---------------------------------------------------------------- Бой

void AObolonProbe::AddCombatChecks()
{
    TSharedRef<FArmsMem> Mem = MakeShared<FArmsMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .5f) || Late(T); };
    // Пустая улица у места 1: стрелять можно, мимо никто не ходит. Рюкзак — чтобы хватило места лекарствам и гранатам.
    Then([this] { Me()->Equipment->SetItems({Wearable(TEXT("BackpackLarge"))}); City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89); }, Ready);
    auto Fresh = [this](float Metres)
    {
        if (AObolonCharacter* Old = TheMan(GetWorld())) Old->Destroy();
        const FVector At = Me()->GetActorLocation() + FRotator(0, -89, 0).Vector() * Metres * 100;
        const double Z = City->GroundZ(FVector2D(At) / 100);
        return Man(GetWorld(), FVector(At.X, At.Y, Z + 93), 91);
    };
    Then([this, Fresh] { Fresh(5); }, [](float T) { return T > .5f; });
    // Зоны: базовый урон 20 через единственный путь.
    Then([this]
    {
        AObolonCharacter* M = TheMan(GetWorld());
        TArray<FString> Out;
        bool bOk = M != nullptr;
        int32 Hits = 0;
        const TPair<EObolonHitZone, float> Rows[] = {{EObolonHitZone::Head, 2.f}, {EObolonHitZone::Neck, 1.5f}, {EObolonHitZone::Chest, 1.f}, {EObolonHitZone::Abdomen, 1.f}, {EObolonHitZone::Pelvis, .9f}, {EObolonHitZone::LeftArm, .65f}, {EObolonHitZone::RightLeg, .75f}, {EObolonHitZone::Hands, .5f}, {EObolonHitZone::Feet, .5f}};
        if (M) for (const auto& R : Rows)
        {
            M->Stats->Refill();
            const float Was = M->Stats->GetHealth();
            const int32 N = M->Combat->GetHits();
            FObolonStrike S;
            S.Damage = 20;
            S.Kind = EObolonDamageKind::Bullet;
            S.Zone = R.Key;
            S.Bleed = 0;
            const float Took = ObolonCombat::Deliver(M, S, Me());
            const float Wanted = 20 * M->Combat->GetZones()->GetMultiplier(R.Key);
            bOk &= FMath::IsNearlyEqual(Took, Wanted, .1f) && FMath::IsNearlyEqual(Was - M->Stats->GetHealth(), Took, .1f) && M->Combat->GetHits() == N + 1;
            ++Hits;
            Out.Add(FString::Printf(TEXT("%s %.1f"), *ObolonCombat::ZoneName(R.Key).ToString(), Took));
        }
        Check(TEXT("Зоны: урон один раз и с множителем зоны"), bOk && Hits == 9, FString::Join(Out, TEXT(", ")));
    }, [](float) { return true; });
    // Соседние капсулы не закрывают друг друга: голова, шея и грудь видны спереди, сбоку и сзади.
    Then([this]
    {
        const AObolonCharacter* M = TheMan(GetWorld());
        if (!M) return;
        const FVector Head = BoneAt(M, TEXT("head")), To = (M->GetActorLocation() - Me()->GetActorLocation()).GetSafeNormal2D();
        const UObolonHitZones* Zones = M->Combat->GetZones();
        FString Wrong;
        for (const float Yaw : {0.f, 90.f, 180.f})
            for (const TPair<float, EObolonHitZone>& Row : {TPair<float, EObolonHitZone>(10, EObolonHitZone::Head), TPair<float, EObolonHitZone>(-6, EObolonHitZone::Neck), TPair<float, EObolonHitZone>(-14, EObolonHitZone::Chest)})
            {
                if (Yaw == 90 && Row.Value == EObolonHitZone::Chest) continue; // сбоку грудь за рукой
                const FVector Way = To.RotateAngleAxis(Yaw, FVector::UpVector), P = Head + FVector(0, 0, Row.Key);
                FHitResult Hit;
                const EObolonHitZone Z = Zones->Trace(*M->GetFigure(), P - Way * 300, P + Way * 100, 0, Hit) ? Zones->Find(Hit) : EObolonHitZone::Unknown;
                if (Z != Row.Value) Wrong += FString::Printf(TEXT("%.0f град., %+.0f см: %s  "), Yaw, Row.Key, *ObolonCombat::ZoneName(Z).ToString());
            }
        Check(TEXT("Зоны: голова, шея и грудь не закрывают друг друга"), Wrong.IsEmpty(), Wrong);
    }, [](float) { return true; });
    // Настоящая пуля в голову и в ногу. Кость головы — у подбородка, на границе с шеей: целиться надо выше.
    auto AimAt = [this](const TCHAR* Bone) { return BoneAt(TheMan(GetWorld()), Bone) + FVector(0, 0, FString(Bone) == TEXT("head") ? 9 : 0); };
    for (const TCHAR* Bone : {TEXT("head"), TEXT("calf_l")})
    {
        Then([this, Bone, Mem, AimAt]
        {
            AObolonCharacter* M = TheMan(GetWorld());
            if (!M) return;
            M->Stats->Refill();
            Mem->N = M->Combat->GetHits();
            Me()->LookAt(AimAt(Bone));
            Key(EKeys::RightMouseButton, true);
        }, [](float T) { return T > .9f; });
        Then([this, Bone, AimAt] { Me()->LookAt(AimAt(Bone)); Key(EKeys::LeftMouseButton, true); }, [](float T) { return T > .05f; });
        Then([this, Bone, Mem]
        {
            ReleaseAll();
            const AObolonCharacter* M = TheMan(GetWorld());
            const EObolonHitZone Z = M ? M->Combat->GetLast().Zone : EObolonHitZone::Unknown;
            const bool bHead = FString(Bone) == TEXT("head");
            Check(FString::Printf(TEXT("Пуля: кость %s"), Bone), M && M->Combat->GetHits() > Mem->N && (bHead ? Z == EObolonHitZone::Head : Z == EObolonHitZone::LeftLeg || Z == EObolonHitZone::RightLeg || Z == EObolonHitZone::Feet), ObolonCombat::ZoneName(Z).ToString());
        }, [](float T) { return T > .5f; });
    }
    // Броня.
    Then([this]
    {
        AObolonCharacter* M = TheMan(GetWorld());
        const UObolonArmor* Vest = UObolonGearLibrary::Get()->FindArmor(TEXT("VestLight"));
        if (!M || !Vest) { Check(TEXT("Броня"), false, TEXT("нет данных")); return; }
        M->Equipment->Wear(FObolonGearItem::Make(Vest));
        FObolonStrike S;
        S.Damage = 40;
        S.Kind = EObolonDamageKind::Bullet;
        S.Zone = EObolonHitZone::Chest;
        S.Bleed = 0;
        M->Stats->Refill();
        const float First = ObolonCombat::Deliver(M, S, Me());
        const float Wear = M->Equipment->GetWorn(EObolonGearSlot::Torso)->Durability;
        S.Zone = EObolonHitZone::Head;
        S.Damage = 10;
        const float Skull = ObolonCombat::Deliver(M, S, Me());
        S.Zone = EObolonHitZone::Chest;
        S.Damage = 40;
        for (int32 I = 0; I < 12; ++I) { M->Stats->Refill(); ObolonCombat::Deliver(M, S, Me()); }
        M->Stats->Refill();
        const float Broken = ObolonCombat::Deliver(M, S, Me());
        Check(TEXT("Бронежилет держит 30 %, изнашивается и ломается"), FMath::IsNearlyEqual(First, 28.f, .6f) && Wear < Vest->MaxDurability && FMath::IsNearlyEqual(Broken, 40.f, .6f), FString::Printf(TEXT("новый: %.1f из 40, прочность %.0f; сломанный: %.1f"), First, Wear, Broken));
        Check(TEXT("Жилет не защищает голову"), FMath::IsNearlyEqual(Skull, 20.f, .6f), FString::Printf(TEXT("%.1f"), Skull));
    }, [](float) { return true; });
    // Пуля в надетый жилет: искры и звук брони, а не тела.
    Then([this]
    {
        AObolonCharacter* M = TheMan(GetWorld());
        if (!M) return;
        M->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("VestHeavy")))});
        M->Stats->Refill();
        Me()->LookAt(BoneAt(M, TEXT("spine_02")));
        Key(EKeys::RightMouseButton, true);
    }, [](float T) { return T > .9f; });
    Then([this] { Me()->LookAt(BoneAt(TheMan(GetWorld()), TEXT("spine_02"))); Key(EKeys::LeftMouseButton, true); }, [](float T) { return T > .05f; });
    Then([this]
    {
        ReleaseAll();
        const AObolonCharacter* M = TheMan(GetWorld());
        Check(TEXT("Пуля в жилет: отдельная реакция брони"), M && M->Combat->GetLast().Absorbed > 0 && AObolonFx::Get(this)->GetLastSurface() == EObolonSurface::Armor, M ? FString::Printf(TEXT("%s, удержано %.1f"), *ObolonCombat::ZoneName(M->Combat->GetLast().Zone).ToString(), M->Combat->GetLast().Absorbed) : TEXT("нет"));
    }, [](float T) { return T > .5f; });
    // Кровотечение, здоровье не растёт само, бинт клавишей V.
    Then([this, Mem]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        P->Inventory->SetItems({{TEXT("Bandage"), 2}, {TEXT("Medkit"), 1}, {TEXT("FirstAid"), 1}});
        Me()->Stats->Refill();
        Me()->Stats->Damage(20);
        Mem->A = Me()->Stats->GetHealth();
    }, [](float T) { return T > 3; });
    Then([this, Mem]
    {
        Check(TEXT("Здоровье само не восстанавливается"), FMath::IsNearlyEqual(Me()->Stats->GetHealth(), Mem->A, .01f), FString::Printf(TEXT("%.1f"), Me()->Stats->GetHealth()));
        Me()->Effects->Add(ObolonEffect::HeavyBleeding, TEXT("Probe"));
        Mem->A = Me()->Stats->GetHealth();
    }, [](float T) { return T > 3.05f; });
    Then([this, Mem]
    {
        const float Lost = Mem->A - Me()->Stats->GetHealth();
        Check(TEXT("Сильное кровотечение: 2 HP в секунду"), Lost > 3.9f && Lost < 8.1f && Me()->Effects->Has(ObolonEffect::HeavyBleeding), FString::Printf(TEXT("за 3 с — %.1f"), Lost));
        Me()->Effects->Clear();
        Me()->Effects->Add(ObolonEffect::Bleeding, TEXT("Probe"));
        Key(EKeys::V, true);
    }, [](float T) { return T > .1f; });
    Then([this, Mem] { Key(EKeys::V, false); Mem->N = Me()->Medicine->IsBusy(); Mem->M = AObolonPlayer::Get(this)->Inventory->Has(TEXT("Bandage")); }, [](float T) { return T > 2.4f; });
    Then([this, Mem]
    {
        const int32 Left = AObolonPlayer::Get(this)->Inventory->Has(TEXT("Bandage"));
        Check(TEXT("V: бинт за 2 секунды останавливает кровь"), Mem->N && !Me()->Effects->Has(ObolonEffect::Bleeding) && Left == Mem->M - 1, FString::Printf(TEXT("бинтов %d из %d"), Left, Mem->M));
        Me()->Medicine->Use(TEXT("Medkit"));
    }, [](float T) { return T > .8f; });
    Then([this, Mem]
    {
        Mem->N = Me()->Medicine->IsBusy();
        Key(EKeys::LeftMouseButton, true);
    }, [](float T) { return T > .1f; });
    Then([this, Mem]
    {
        ReleaseAll();
        Check(TEXT("Лечение отменяется, предмет остаётся"), Mem->N && !Me()->Medicine->IsBusy() && AObolonPlayer::Get(this)->Inventory->Has(TEXT("Medkit")) == 1, TEXT("да"));
        Me()->Stats->Refill();
        Me()->Stats->Damage(60);
        Mem->A = Me()->Stats->GetHealth();
        Me()->Medicine->Use(TEXT("Medkit"));
    }, [](float T) { return T > 3.6f; });
    Then([this, Mem] { Check(TEXT("Медицинский набор: 40 HP за 3 секунды"), FMath::IsNearlyEqual(Me()->Stats->GetHealth() - Mem->A, 40.f, 1.f), FString::Printf(TEXT("+%.0f"), Me()->Stats->GetHealth() - Mem->A)); }, [](float) { return true; });
    // Граната: укрытие спасает, на открытом месте ранит.
    Then([this, Fresh, Mem]
    {
        AObolonCharacter* M = Fresh(9);
        if (!M) return;
        const FVector Side = FRotator(0, -89, 0).RotateVector(FVector(0, 1, 0));
        Mem->At = M->GetActorLocation() + Side * 300 - FVector(0, 0, 85);
    }, [](float T) { return T > .6f; });
    Then([this, Mem]
    {
        AObolonCharacter* M = TheMan(GetWorld());
        if (!M) return;
        const float Full = M->Stats->GetHealth();
        ObolonCombat::Blast(GetWorld(), Mem->At + FVector(0, 0, 20), 130, 620, TEXT("GrenadeFrag"), Me());
        Mem->A = Full - M->Stats->GetHealth();
        M->Stats->Refill();
        FActorSpawnParameters S;
        S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* Wall = GetWorld()->SpawnActor<AStaticMeshActor>((M->GetActorLocation() + Mem->At) / 2 + FVector(0, 0, 40), (M->GetActorLocation() - Mem->At).GetSafeNormal2D().Rotation(), S);
        Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
        Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Wall->SetActorScale3D(FVector(.3, 4, 3.2));
        Walls.Add(Wall);
    }, [](float T) { return T > .2f; });
    Then([this, Mem]
    {
        AObolonCharacter* M = TheMan(GetWorld());
        if (!M) return;
        const float Was = M->Stats->GetHealth();
        ObolonCombat::Blast(GetWorld(), Mem->At + FVector(0, 0, 20), 130, 620, TEXT("GrenadeFrag"), Me());
        Check(TEXT("Взрыв ранит на открытом месте и не достаёт за стеной"), Mem->A > 20 && FMath::IsNearlyEqual(Was, M->Stats->GetHealth(), .01f), FString::Printf(TEXT("открыто %.0f, за стеной %.0f"), Mem->A, Was - M->Stats->GetHealth()));
        for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
        Walls.Reset();
        AObolonPlayer::Get(this)->Inventory->Add(TEXT("GrenadeFrag"), 2);
        Me()->Arsenal->EquipSpecial(UObolonGearLibrary::Get()->FindWeapon(TEXT("GrenadeFrag")));
        Me()->LookAt(M->GetActorLocation() + FVector(0, 0, 40));
    }, [](float T) { return T > 1.2f; });
    Then([this, Mem] { Mem->N = Me()->Throwing->GetThrows(); Key(EKeys::LeftMouseButton, true); }, [](float T) { return T > .5f; });
    Then([this, Mem]
    {
        Mem->M = Me()->Throwing->GetPath().Num();
        Key(EKeys::RightMouseButton, true);
    }, [](float T) { return T > .1f; });
    Then([this, Mem]
    {
        ReleaseAll();
        Check(TEXT("Граната: видна траектория, правая кнопка отменяет бросок"), Mem->M > 5 && Me()->Throwing->GetThrows() == Mem->N && AObolonPlayer::Get(this)->Inventory->Has(TEXT("GrenadeFrag")) == 2, FString::Printf(TEXT("точек %d"), Mem->M));
    }, [](float T) { return T > .5f; });
    // Целится так же, как игрок: водит взглядом, пока конец показанной дуги не ляжет у цели.
    Then([this] { Key(EKeys::LeftMouseButton, true); }, [this](float T)
    {
        const AObolonCharacter* M = TheMan(GetWorld());
        const TArray<FVector>& Path = Me()->Throwing->GetPath();
        if (T < .3f || !M || !Path.Num()) return T > 5;
        const FVector From = Me()->GetActorLocation();
        const double Miss = FVector::Dist2D(Path.Last(), From) - FVector::Dist2D(M->GetActorLocation(), From);
        if (FMath::Abs(Miss) < 120) return true;
        FRotator R = PC->GetControlRotation();
        R.Pitch = FRotator::NormalizeAxis(R.Pitch) - FMath::Clamp(Miss * .004, -.8, .8);
        PC->SetControlRotation(R);
        return T > 5;
    });
    Then([this, Mem]
    {
        Key(EKeys::LeftMouseButton, false);
        Mem->B = TheMan(GetWorld()) ? TheMan(GetWorld())->Stats->GetHealth() : 0;
    }, [this, Mem](float T)
    {
        for (TActorIterator<AObolonThrown> It(GetWorld()); It; ++It) if (const AObolonCharacter* M = TheMan(GetWorld())) Mem->C = FVector::Dist(It->GetActorLocation(), M->GetActorLocation());
        return T > 4.4f;
    });
    Then([this, Mem]
    {
        const AObolonCharacter* M = TheMan(GetWorld());
        const float Now = M ? M->Stats->GetHealth() : 0;
        Check(TEXT("Брошенная граната летит, взрывается и тратится"), Me()->Throwing->GetThrows() == Mem->N + 1 && AObolonPlayer::Get(this)->Inventory->Has(TEXT("GrenadeFrag")) == 1 && Now < Mem->B, FString::Printf(TEXT("мишень %.0f → %.0f, бросков %d, осталось %d, упала в %.0f см от мишени"), Mem->B, Now, Me()->Throwing->GetThrows() - Mem->N, AObolonPlayer::Get(this)->Inventory->Has(TEXT("GrenadeFrag")), Mem->C));
        Me()->Stats->Refill();
        Me()->Effects->Clear();
    }, [](float) { return true; });
    // Ближний бой: взмах — одно попадание.
    Then([this, Fresh]
    {
        Fresh(1.15f);
        AObolonPlayer::Get(this)->Inventory->AddWeapon(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("ArmyKnife"))));
        Me()->Arsenal->EquipPlace(EObolonWeaponPlace::Melee);
    }, [](float T) { return T > 1.2f; });
    Then([this, Mem]
    {
        AObolonCharacter* M = TheMan(GetWorld());
        if (M) { Me()->LookAt(M->GetChest()); Mem->N = M->Combat->GetHits(); Mem->A = M->Stats->GetHealth(); }
        Mem->M = Me()->Melee->GetStrikes();
        Key(EKeys::LeftMouseButton, true);
    }, [](float T) { return T > .08f; });
    Then([this] { ReleaseAll(); }, [](float T) { return T > 1.1f; });
    Then([this, Mem]
    {
        const AObolonCharacter* M = TheMan(GetWorld());
        const int32 Hits = M ? M->Combat->GetHits() - Mem->N : -1, Swings = Me()->Melee->GetStrikes() - Mem->M;
        Check(TEXT("Нож: один взмах — одно попадание"), Hits == 1 && Swings == 1, FString::Printf(TEXT("взмахов %d, попаданий %d, урон %.0f"), Swings, Hits, M ? Mem->A - M->Stats->GetHealth() : 0));
        Mem->A = Me()->Stats->GetStamina();
        Key(EKeys::LeftMouseButton, true); // удержание — сильный удар
    }, [](float T) { return T > .5f; });
    Then([this] { ReleaseAll(); }, [](float T) { return T > .9f; });
    Then([this, Mem]
    {
        Check(TEXT("Сильный удар тратит выносливость"), Me()->Melee->GetStrikes() >= Mem->M + 2 && Me()->Stats->GetStamina() < Mem->A, FString::Printf(TEXT("%.0f → %.0f"), Mem->A, Me()->Stats->GetStamina()));
        Me()->Melee->SetBlock(true);
        Me()->Stats->Refill();
    }, [](float T) { return T > .3f; });
    Then([this]
    {
        FObolonStrike S;
        S.Damage = 30;
        S.Kind = EObolonDamageKind::Blunt;
        S.Zone = EObolonHitZone::Chest;
        S.Bleed = 0;
        S.Direction = -Me()->GetActorForwardVector();
        const float Took = ObolonCombat::Deliver(Me(), S, TheMan(GetWorld()));
        Check(TEXT("Блок гасит удар спереди"), Took < 20 && Me()->Combat->GetLast().bBlocked, FString::Printf(TEXT("%.0f из 30"), Took));
        Me()->Melee->SetBlock(false);
        Me()->Stats->Refill();
    }, [](float T) { return T > .3f; });
    // Круговое меню.
    Then([this] { Key(EKeys::Tab, true); }, [](float T) { return T > .3f; });
    Then([this, Mem]
    {
        const bool bOpen = Me()->Wheel->IsOpen();
        const float Speed = UGameplayStatics::GetGlobalTimeDilation(this);
        TArray<FString> Out;
        for (int32 I = 0; I < 8; ++I) Out.Add(FString::FromInt(Me()->Wheel->GetEntries(I).Num()));
        Check(TEXT("Удержание Tab открывает круговое меню и замедляет игру"), bOpen && Speed > .1f && Speed < .3f, FString::Printf(TEXT("время ×%.2f, в секторах %s"), Speed, *FString::Join(Out, TEXT(" "))));
        // Мёртвая зона и запас у границы.
        using W = UObolonWeaponWheelComponent;
        const auto At = [](float Degrees, float R) { return FVector2D(FMath::Sin(FMath::DegreesToRadians(Degrees)), FMath::Cos(FMath::DegreesToRadians(Degrees))) * R; };
        const bool bDead = W::SectorOf(At(90, .2f), 3, .32f, 5) == 3;
        bool bAll = true;
        for (int32 I = 0; I < 8; ++I) bAll &= W::SectorOf(At(I * 45, .9f), (I + 4) % 8, .32f, 5) == I;
        const bool bSlack = W::SectorOf(At(22.5f + 3, .9f), 0, .32f, 5) == 0 && W::SectorOf(At(22.5f + 8, .9f), 0, .32f, 5) == 1;
        Check(TEXT("Секторы, мёртвая зона и запас у границы"), bDead && bAll && bSlack, FString::Printf(TEXT("%d %d %d"), bDead, bAll, bSlack));
        for (int32 I = 0; I < 8; ++I) if (Me()->Wheel->GetEntries(I).Num() && Me()->Wheel->GetEntries(I)[0].Weapon && Me()->Wheel->GetEntries(I)[0].Weapon->IsGun()) { Me()->Wheel->PointAt(At(I * 45, .9f)); break; }
    }, [](float T) { return T > .05f; });
    Then([this] { Key(EKeys::Tab, false); }, [](float T) { return T > 1.2f; });
    Then([this]
    {
        const float Speed = UGameplayStatics::GetGlobalTimeDilation(this);
        Check(TEXT("Отпускание Tab берёт выбранное, время снова обычное"), !Me()->Wheel->IsOpen() && FMath::IsNearlyEqual(Speed, 1.f, .001f) && Me()->Arsenal->IsGun(), Me()->Arsenal->GetWeapon()->DisplayName.ToString());
    }, [](float) { return true; });
    // Плечо, присед с прицелом.
    Then([this, Mem] { Mem->A = Me()->GetShoulder(); Key(EKeys::Z, true); }, [](float T) { return T > .1f; });
    Then([this] { Key(EKeys::Z, false); }, [](float T) { return T > .6f; });
    Then([this, Mem]
    {
        Check(TEXT("Z меняет плечо"), Mem->A * Me()->GetShoulder() < 0, FString::Printf(TEXT("%.1f → %.1f"), Mem->A, Me()->GetShoulder()));
        Me()->CameraArm->SwitchShoulder();
        if (AObolonCharacter* M = TheMan(GetWorld())) M->Destroy();
    }, [](float) { return true; });
    // Окно снаряжения: короткое нажатие Tab, выбор строк, закрытие.
    auto RowFor = [](const FObolonPanelPage& Page, int32 Column, const TCHAR* Part)
    {
        const auto* R = Page.Rows[Column].FindByPredicate([=](const FObolonPanelRow& X) { return X.Name.ToString().Contains(Part); });
        return R ? R->Id : NAME_None;
    };
    Then([this]
    {
        auto* P = AObolonPlayer::Get(this);
        P->Inventory->SetItems({});
        Me()->Equipment->SetItems({Wearable(TEXT("VestLight")), Wearable(TEXT("BackpackLarge"))});
        P->Inventory->AddGear(FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Helmet"))));
        P->Inventory->Add(TEXT("Bandage"), 1);
        Me()->Stats->Refill();
        Key(EKeys::Tab, true);
    }, [](float T) { return T > .08f; });
    Then([this] { Key(EKeys::Tab, false); }, [](float T) { return T > .4f; });
    Then([this, RowFor]
    {
        auto* P = AObolonPlayer::Get(this);
        FObolonPanelPage Page;
        const bool bOpen = P->IsPanelOpen() && P->GetPanelSource() == P;
        P->FillPage(Page);
        const FName Helmet = RowFor(Page, 1, *UObolonGearLibrary::Get()->FindArmor(TEXT("Helmet"))->DisplayName.ToString()), Vest = RowFor(Page, 0, *UObolonGearLibrary::Get()->FindArmor(TEXT("VestLight"))->DisplayName.ToString());
        const int32 Models = Me()->Equipment->CountGearMeshes();
        P->Pick(1, Helmet, false, Me());
        const bool bOn = Me()->Equipment->GetWorn(EObolonGearSlot::Head) && Me()->Equipment->CountGearMeshes() > Models && P->Inventory->GetGear().IsEmpty();
        P->Pick(0, Vest, false, Me());
        const bool bOff = !Me()->Equipment->GetWorn(EObolonGearSlot::Torso) && P->Inventory->GetGear().Num() == 1;
        P->Pick(1, Vest, true, Me());
        int32 Lying = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) if (It->GearID == TEXT("VestLight") && It->bDropped) { ++Lying; It->Destroy(); }
        Check(TEXT("Окно снаряжения: Tab, надеть, снять, положить на землю"), bOpen && bOn && bOff && Lying == 1 && P->Inventory->GetGear().IsEmpty(), FString::Printf(TEXT("открыто %d, шлем %d, жилет снят %d, на земле %d"), bOpen, bOn, bOff, Lying));
        Me()->Effects->Add(ObolonEffect::Bleeding);
        if (!P->Pick(1, TEXT("Bandage"), false, Me())) P->ClosePanel();
    }, [](float T) { return T > .2f; });
    Then([this]
    {
        auto* P = AObolonPlayer::Get(this);
        Check(TEXT("Окно снаряжения: лекарство применяется и окно закрыто"), !P->IsPanelOpen() && Me()->Medicine->IsBusy(), Me()->Medicine->GetCurrent().ToString());
        Me()->Medicine->Cancel();
        Me()->Effects->Remove(ObolonEffect::Bleeding);
        FObolonGearItem Hurt = FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("VestLight")));
        Hurt.Durability = 20;
        Me()->Equipment->SetItems({Hurt});
        const bool bFixed = Me()->Equipment->Repair(Hurt.InstanceID, 25);
        const auto* Worn = Me()->Equipment->GetWorn(EObolonGearSlot::Torso);
        Check(TEXT("Починка надетой брони"), bFixed && Worn && FMath::IsNearlyEqual(Worn->Durability, 45.f, .1f), Worn ? FString::SanitizeFloat(Worn->Durability) : TEXT("нет"));
        Me()->Equipment->SetItems({});
    }, [](float) { return true; });
}

// ---------------------------------------------------------------- Смерть и контрольные точки

void AObolonProbe::AddDeathChecks()
{
    TSharedRef<FArmsMem> Mem = MakeShared<FArmsMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    Then([this] { City->PlaceAt(Me(), ArmoryAt, FRotator(0, 180, 0)); }, Ready);
    Then([this, Mem]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        Me()->Equipment->SetItems({Wearable(TEXT("BackpackLarge"))});
        P->Inventory->SetItems({{TEXT("Bandage"), 3}, {TEXT("GrenadeFrag"), 2}});
        P->Inventory->AddWeapon(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("Revolver")), 61));
        P->Inventory->AddRounds(TEXT("AmmoMagnum"), 17, 200);
        Me()->Equipment->Wear(Wearable(TEXT("VestLight")));
        Me()->Stats->Refill();
        Me()->Stats->Damage(25);
        Me()->Effects->Add(ObolonEffect::Painkiller, TEXT("Probe"));
        Mem->Text = Describe(GetWorld());
        Mem->All = Census(GetWorld());
        auto* Points = UObolonCheckpointSubsystem::Get(this);
        const bool bOk = Points && Points->Reach(TEXT("Probe.Point"), FText::FromString(TEXT("Проверка")), false);
        Mem->At = Me()->GetActorLocation();
        Check(TEXT("Контрольная точка записана"), bOk && Points->Has(), Points ? Points->SlotName() : TEXT("нет"));
    }, [](float T) { return T > .3f; });
    // Погибнуть с открытым меню, зажатым огнём и начатой перезарядкой, с выброшенным оружием на полу.
    Then([this, Mem]
    {
        AObolonWeaponRack* R = Rack(GetWorld(), TEXT("Cabinet1"));
        const int32 I = R ? R->GetSlots().IndexOfByPredicate([](const FObolonWeaponRackSlot& S) { return S.Weapon.IsValid(); }) : INDEX_NONE;
        if (I >= 0) R->Take(I, Me());
        FObolonWeaponInstance Item;
        if (Me()->Arsenal->TakeInstance(AObolonPlayer::Get(this)->Inventory->GetWeapons().Last().Item.InstanceID, Item)) AObolonPickup::Drop(Me(), Item);
        Key(EKeys::Tab, true);
    }, [](float T) { return T > .3f; });
    Then([this, Mem]
    {
        Mem->N = Me()->Wheel->IsOpen();
        Key(EKeys::LeftMouseButton, true);
        FObolonStrike S;
        S.Damage = 1000;
        S.Kind = EObolonDamageKind::Blunt;
        S.Zone = EObolonHitZone::Chest;
        ObolonCombat::Deliver(Me(), S, nullptr);
    }, [](float T) { return T > .1f; });
    Then([this, Mem]
    {
        AObolonCharacter* W = Me();
        const bool bOk = W && !W->Wheel->IsOpen() && !W->Arsenal->IsTriggerDown() && !W->Arsenal->IsReloading() && W->Arsenal->IsBlocked() && W->Combat->GetDeaths() == 1 && FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), 1.f, .001f);
        Check(TEXT("Смерть: меню закрыто, огонь и перезарядка сняты, время обычное"), Mem->N && bOk, W ? FString::Printf(TEXT("было открыто %d, меню %d, огонь %d, перезарядка %d, блок %d, смертей %d, время %.2f"), Mem->N, W->Wheel->IsOpen(), W->Arsenal->IsTriggerDown(), W->Arsenal->IsReloading(), W->Arsenal->IsBlocked(), W->Combat->GetDeaths(), UGameplayStatics::GetGlobalTimeDilation(this)) : TEXT("нет"));
        ReleaseAll();
        Mem->At = W ? BoneAt(W, TEXT("head")) : FVector::ZeroVector;
    }, [](float T) { return T > 1.5f; });
    Then([this, Mem]
    {
        const FVector Head = BoneAt(Me(), TEXT("head"));
        Check(TEXT("Смерть: тело падает по физике"), Mem->At.Z - Head.Z > 60 || Head.Z < 700, FString::Printf(TEXT("голова опустилась на %.0f см"), Mem->At.Z - Head.Z));
    }, [this](float T) { return (UObolonCheckpointSubsystem::Get(this)->IsWaiting() && T > 1) || T > 5; });
    Then([this]
    {
        Check(TEXT("Экран смерти ждёт решения"), UObolonCheckpointSubsystem::Get(this)->IsWaiting() && Me() && Me()->Stats->IsDead(), TEXT("да"));
        Key(EKeys::E, true);
    }, [](float T) { return T > .15f; });
    Then([this] { Key(EKeys::E, false); }, Ready);
    Then([this, Mem]
    {
        const FString Now = Describe(GetWorld());
        if (Now != Mem->Text) UE_LOG(LogTemp, Warning, TEXT("ObolonProbe death\nsaved  %s\nloaded %s"), *Mem->Text, *Now);
        const AObolonCharacter* W = Me();
        const double Off = W ? FVector::Dist2D(W->GetActorLocation(), ArmoryAt) : 1e9;
        const float H = W ? W->Stats->GetHealth() : 0;
        Check(TEXT("E загружает точку: живой, на месте, здоровье то же"), W && !W->Stats->IsDead() && Off < 120 && FMath::IsNearlyEqual(H, 75.f, 1.f) && !UObolonCheckpointSubsystem::Get(this)->IsWaiting(), FString::Printf(TEXT("здоровье %.0f, до точки %.0f см"), H, Off));
        const TMap<FGuid, int32> All = Census(GetWorld());
        Check(TEXT("После смерти оружие, броня, патроны и стойки как в точке"), Now == Mem->Text, Now == Mem->Text ? TEXT("совпало") : TEXT("отличается, см. журнал"));
        Check(TEXT("После смерти ничего не удвоилось"), !Doubles(All) && All.Num() == Mem->All.Num(), FString::Printf(TEXT("%d экземпляров, было %d, повторов %d"), All.Num(), Mem->All.Num(), Doubles(All)));
        Check(TEXT("Эффекты из точки вернулись"), W && W->Effects->Has(ObolonEffect::Painkiller), TEXT("обезболивающее"));
        // Второй раз: очнуться у метро со своими вещами.
        Mem->N = AObolonPlayer::Get(this)->Inventory->GetWeapons().Num();
        Me()->Stats->Damage(1000);
    }, [this](float T) { return (UObolonCheckpointSubsystem::Get(this)->IsWaiting() && T > 2.6f) || T > 6; });
    Then([this] { Key(EKeys::R, true); }, [](float T) { return T > .15f; });
    Then([this] { Key(EKeys::R, false); }, Ready);
    Then([this, Mem]
    {
        const AObolonCharacter* W = Me();
        Check(TEXT("R: очнулся у метро со своим оружием и бронёй"), W && !W->Stats->IsDead() && FVector::Dist2D(W->GetActorLocation(), ArmoryAt) > 3000 && AObolonPlayer::Get(this)->Inventory->GetWeapons().Num() == Mem->N && W->Equipment->GetWorn(EObolonGearSlot::Torso) && !Doubles(Census(GetWorld())), FString::Printf(TEXT("оружия %d"), Mem->N));
        for (const FString& S : {AObolonPlayer::GetSlot(), UObolonCheckpointSubsystem::SlotName()}) UGameplayStatics::DeleteGameInSlot(S, 0);
    }, [](float) { return true; });
}
