#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonCharge.h"
#include "ObolonCombat.h"
#include "ObolonDummy.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGear.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

/** Бой на тестовой площадке: Tools\MeasureJump.ps1 -Combat, отчёт в Saved/CombatProbe.txt. Клавиши настоящие, числа — из файлов оружия. */
namespace ObolonProbeCombat
{
    constexpr float Deck = 5000, Stand = -7000;
    FObolonStrike Blow(float Base, FName Bone, float Head = 2, EObolonHarm Harm = EObolonHarm::Bullet)
    {
        FObolonStrike S;
        S.Base = Base;
        S.HeadMultiplier = Head;
        S.Harm = Harm;
        S.Hit.BoneName = Bone;
        return S;
    }
    bool Near(float A, float B, float By = .01f) { return FMath::Abs(A - B) <= By; }
    UObolonWeapon* Gun(const TCHAR* Name) { return LoadObject<UObolonWeapon>(nullptr, *FString::Printf(TEXT("/Game/Weapons/DA_%s.DA_%s"), Name, Name)); }
    FVector FeetOf(const AObolonCharacter* C) { return C->GetActorLocation() - FVector(0, 0, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
    AStaticMeshActor* Wall(UWorld* W, const FVector& At, const FVector& Size)
    {
        AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>();
        A->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        A->SetActorScale3D(Size / 100);
        A->SetActorLocation(At);
        return A;
    }
    int32 Charges(UWorld* W) { int32 N = 0; for (TActorIterator<AObolonCharge> It(W); It; ++It) N += !It->IsHidden(); return N; }
}
using namespace ObolonProbeCombat;

void AObolonProbe::AddCombatChecks()
{
    ReportName = TEXT("CombatProbe.txt");
    Wait(.6f, [this] { Layout(0, 0); Dummy->SetActorLocation(FVector(-600, 1500, Deck)); Place(Stand); });
    AddDamageChecks();
    AddBleedChecks();
    AddInstanceChecks();
    AddCatalogueChecks();
    AddFlinchChecks();
    AddRespawnChecks();
}

// ---------------------------------------------------------------- A. Урон, зоны, броня

void AObolonProbe::AddDamageChecks()
{
    // Снаружи: обычные вызовы UE. Изнутри: то, что шлёт оружие. Итог обязан совпадать.
    Then([this]
    {
        auto Lost = [this](const FObolonStrike& S) { Me()->Stats->Refill(); UObolonCombatComponent::Strike(Me(), S, nullptr, nullptr); return 100 - Me()->Stats->GetHealth(); };
        auto Point = [this](AActor* A, float Base, FName Bone, UPrimitiveComponent* Part = nullptr)
        {
            FHitResult H;
            H.BoneName = Bone;
            H.Component = Part;
            UObolonStats* S = A->FindComponentByClass<UObolonStats>();
            S->Refill();
            UGameplayStatics::ApplyPointDamage(A, Base, FVector::ForwardVector, H, nullptr, nullptr, UDamageType::StaticClass());
            return S->MaxHealth - S->GetHealth();
        };
        const float Body = Lost(Blow(20, TEXT("spine_02"))), Head = Lost(Blow(20, TEXT("head"))), Arm = Lost(Blow(20, TEXT("lowerarm_l"))), Leg = Lost(Blow(20, TEXT("calf_r")));
        Check(TEXT("A. База 20: корпус, голова, рука, нога"), Near(Body, 20) && Near(Head, 40) && Near(Arm, 15) && Near(Leg, 15), FString::Printf(TEXT("%.1f, %.1f, %.1f, %.1f"), Body, Head, Arm, Leg));
        const float PBody = Point(Me(), 20, TEXT("spine_02")), PHead = Point(Me(), 20, TEXT("Head")), PArm = Point(Me(), 20, TEXT("hand_r"));
        Check(TEXT("A. То же через ApplyPointDamage, списание одно"), Near(PBody, 20) && Near(PHead, 40) && Near(PArm, 15), FString::Printf(TEXT("%.1f, %.1f, %.1f"), PBody, PHead, PArm));
        const float Tagged = Point(Dummy, 20, TEXT("bone_unknown"), Dummy->Head), Untagged = Point(Me(), 20, TEXT("bone_unknown"));
        Check(TEXT("A. Чужая кость: тег Head, без тега — корпус"), Near(Tagged, 40) && Near(Untagged, 20), FString::Printf(TEXT("%.1f, %.1f"), Tagged, Untagged));
        Me()->Stats->Refill();
        UGameplayStatics::ApplyDamage(Me(), 20, nullptr, nullptr, UDamageType::StaticClass());
        const float Plain = 100 - Me()->Stats->GetHealth();
        Check(TEXT("A. Урон без зоны: головы нет"), Near(Plain, 20) && Me()->Combat->GetLast().Zone == EObolonZone::None, FString::Printf(TEXT("%.1f"), Plain));

        // Взрыв UE: спад считает он, Combat — только броню.
        Dummy->Stats->Refill();
        TArray<AActor*> None;
        UGameplayStatics::ApplyRadialDamageWithFalloff(this, 80, 0, Dummy->GetActorLocation() + FVector(300, 0, 100), 0, 600, 1, UDamageType::StaticClass(), None, nullptr, nullptr, ECC_MAX);
        const FObolonWound& Far = Dummy->Combat->GetLast();
        Check(TEXT("A. Взрыв UE: спад один раз"), Near(Far.Lost, Far.Base) && Far.Base > 35 && Far.Base < 60 && Far.Zone == EObolonZone::None, FString::Printf(TEXT("в середине 80, за 3 м %.1f, списано %.1f"), Far.Base, Far.Lost));

        // Актор только со Stats, как в старых картах.
        AActor* Old = GetWorld()->SpawnActor<AActor>();
        auto* Stats = NewObject<UObolonStats>(Old);
        Stats->RegisterComponent();
        UGameplayStatics::ApplyDamage(Old, 20, nullptr, nullptr, UDamageType::StaticClass());
        const float OldPlain = 100 - Stats->GetHealth();
        Stats->Refill();
        const FObolonWound W = UObolonCombatComponent::Strike(Old, Blow(20, TEXT("head")), nullptr, nullptr);
        Check(TEXT("A. Старый актор только со Stats"), Near(OldPlain, 20) && Near(100 - Stats->GetHealth(), 40) && Near(W.Lost, 40), FString::Printf(TEXT("%.1f, в голову %.1f"), OldPlain, W.Lost));
        Old->Destroy();
        Me()->Stats->Refill();
        Dummy->Stats->Refill();
    }, [](float) { return true; });

    // Броня через сумку: взять, надеть, снять.
    Then([this]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        FString Why;
        auto Lost = [this](const FObolonStrike& S) { Me()->Stats->Refill(); UObolonCombatComponent::Strike(Me(), S, nullptr, nullptr); return 100 - Me()->Stats->GetHealth(); };
        P->Inventory->Add(TEXT("Vest_Light"));
        P->Inventory->Add(TEXT("Vest_Heavy"));
        P->Inventory->Add(TEXT("Helmet"));
        const bool bOn = Me()->UseItem(TEXT("Vest_Light"), Why) && P->Inventory->Has(TEXT("Vest_Light")) == 0;
        const float Body = Lost(Blow(20, TEXT("spine_02"))), Head = Lost(Blow(20, TEXT("head"))), Absorbed = (Lost(Blow(20, TEXT("spine_02"))), Me()->Combat->GetLast().Absorbed);
        Check(TEXT("A. Жилет 40 %: корпус 12, голова 40"), bOn && Near(Body, 12) && Near(Head, 40) && Near(Absorbed, 8), FString::Printf(TEXT("%.1f, %.1f, жилет взял %.1f"), Body, Head, Absorbed));
        const bool bSwap = Me()->UseItem(TEXT("Vest_Heavy"), Why) && P->Inventory->Has(TEXT("Vest_Light")) == 1 && P->Inventory->Has(TEXT("Vest_Heavy")) == 0;
        const float Heavy = Lost(Blow(20, TEXT("spine_02")));
        Me()->UseItem(TEXT("Helmet"), Why);
        const float Hat = Lost(Blow(20, TEXT("head"))), Blade = Lost(Blow(20, TEXT("spine_02"), 1, EObolonHarm::Blade));
        Check(TEXT("A. Второй жилет меняется с первым, шлем отдельно"), bSwap && Near(Heavy, 8) && Near(Hat, 22) && Near(Blade, 10), FString::Printf(TEXT("тяжёлый %.1f, голова в шлеме %.1f, клинок %.1f"), Heavy, Hat, Blade));
        const bool bOff = Me()->TakeOff(EObolonWear::Vest, Why) && Me()->TakeOff(EObolonWear::Helmet, Why) && !Me()->TakeOff(EObolonWear::Vest, Why);
        Check(TEXT("A. Снято в сумку, ничего не удвоилось"), bOff && Me()->Equipment->GetWorn().IsEmpty() && P->Inventory->Has(TEXT("Vest_Light")) == 1 && P->Inventory->Has(TEXT("Vest_Heavy")) == 1 && P->Inventory->Has(TEXT("Helmet")) == 1 && Near(Lost(Blow(20, TEXT("spine_02"))), 20), TEXT("по одной вещи"));
        FObolonArmor Full;
        Full.ItemID = TEXT("Test");
        Full.Covers = {EObolonZone::Torso};
        Full.Protection.Add(EObolonHarm::Bullet, 1);
        Me()->Equipment->Wear(Full);
        FObolonStrike S = Blow(50, TEXT("spine_02"));
        S.Bleed.Chance = 1;
        const float Zero = Lost(S);
        Check(TEXT("A. Полная защита: ни урона, ни крови"), Zero == 0 && Near(Me()->Combat->GetLast().Absorbed, 50) && !Me()->Status->IsBleeding(), FString::Printf(TEXT("%.1f"), Zero));
        Me()->Equipment->Clear();
        for (const TCHAR* I : {TEXT("Vest_Light"), TEXT("Vest_Heavy"), TEXT("Helmet")}) P->Inventory->Remove(I);
        Me()->Stats->Refill();
    }, [](float) { return true; });

    // Смертельный удар: одно событие, игрок на месте, мишень встаёт сама.
    Then([this]
    {
        Dummy->SetActorLocation(FVector(Stand + 300, 800, Deck));
        Dummy->Stats->Refill();
        Deaths = 0;
        Dummy->Stats->OnDied.AddDynamic(this, &AObolonProbe::CountDeath);
        FObolonStrike S = Blow(500, TEXT("none"));
        S.Bleed.Chance = 1;
        const FObolonWound W = UObolonCombatComponent::Strike(Dummy, S, nullptr, nullptr), Again = UObolonCombatComponent::Strike(Dummy, S, nullptr, nullptr);
        Bad = !W.bKill || !Near(W.Lost, 100) || Again.bAlive || Again.Lost != 0 || Dummy->Status->IsBleeding();
        Tries = Me()->GetUniqueID();
    }, [this](float T)
    {
        if (T < 3.6f) return false;
        Check(TEXT("A. Смертельный удар: одна смерть, игрок не возрождается, мишень встаёт"), !Bad && Deaths == 1 && int32(Me()->GetUniqueID()) == Tries && Dummy->Stats->GetHealth() == 100, FString::Printf(TEXT("смертей %d, здоровье мишени %.0f"), Deaths, Dummy->Stats->GetHealth()));
        Dummy->Stats->OnDied.RemoveDynamic(this, &AObolonProbe::CountDeath);
        return true;
    });
}

// ---------------------------------------------------------------- B. Кровь и лечение

void AObolonProbe::AddBleedChecks()
{
    static FObolonBleed How;
    How.Chance = 1;
    How.Period = .2f;
    How.Damage = 3;
    How.Duration = 1;
    Then([this] { Me()->Stats->Refill(); FObolonStrike S = Blow(10, TEXT("spine_02")); S.Bleed = How; UObolonCombatComponent::Strike(Me(), S, nullptr, nullptr); Bad = !Me()->Status->IsBleeding(); }, [this](float T)
    {
        if (T < 1.6f) return false;
        Check(TEXT("B. Рана: ровно пять капель"), !Bad && Near(100 - Me()->Stats->GetHealth(), 10 + 15) && !Me()->Status->IsBleeding(), FString::Printf(TEXT("потеря %.1f из 25"), 100 - Me()->Stats->GetHealth()));
        return true;
    });
    // Через две капли — вторая рана: счёт начинается заново, но кровь одна.
    Then([this] { Me()->Stats->Refill(); Me()->Status->Bleed(How); Count = 0; }, [this](float T)
    {
        if (!Count && Me()->Status->GetTicksLeft() == 3) { Me()->Status->Bleed(How); Count = 1; }
        if (T < 2.2f) return false;
        Check(TEXT("B. Повторная рана продлевает, а не складывается"), Count == 1 && Near(100 - Me()->Stats->GetHealth(), 21), FString::Printf(TEXT("потеря %.1f из 21"), 100 - Me()->Stats->GetHealth()));
        return true;
    });
    Then([this]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        FString Why;
        Me()->Stats->Refill();
        P->Inventory->Add(TEXT("Bandage"), 2);
        P->Inventory->Add(TEXT("Medkit"), 2);
        const bool bIdle = !Me()->UseItem(TEXT("Bandage"), Why) && !Me()->UseItem(TEXT("Medkit"), Why) && P->Inventory->Has(TEXT("Bandage")) == 2 && P->Inventory->Has(TEXT("Medkit")) == 2;
        Check(TEXT("B. Здоровому лечение не тратится"), bIdle, Why);
        Me()->Status->Bleed(How);
        const bool bWrap = Me()->UseItem(TEXT("Bandage"), Why) && !Me()->Status->IsBleeding() && P->Inventory->Has(TEXT("Bandage")) == 1;
        Me()->Combat->Drain(30);
        const bool bKit = Me()->UseItem(TEXT("Medkit"), Why) && Me()->Stats->GetHealth() == 100 && P->Inventory->Has(TEXT("Medkit")) == 1;
        Check(TEXT("B. Бинт останавливает кровь, аптечка лечит не выше предела"), bWrap && bKit, FString::Printf(TEXT("здоровье %.0f"), Me()->Stats->GetHealth()));
    }, [this](float T)
    {
        if (T < .6f) return false;
        Check(TEXT("B. После бинта не капает"), Me()->Stats->GetHealth() == 100, FString::Printf(TEXT("%.0f"), Me()->Stats->GetHealth()));
        return true;
    });
}

// ---------------------------------------------------------------- B. Смерть и чекпоинт

void AObolonProbe::AddRespawnChecks()
{
    struct FKit { TArray<FGuid> Ids; int32 Ammo = 0, Bandages = 0; FVector Bed = FVector::ZeroVector; TWeakObjectPtr<AObolonRestPoint> Rest; };
    const TSharedRef<FKit> Kit = MakeShared<FKit>();
    static FObolonBleed How;
    How.Period = .1f;
    How.Damage = 4;
    How.Duration = 30;
    // После возрождения: идёт, камера за спиной, старых таймеров нет.
    auto Alive = [this](const FString& Name, TFunction<bool(FString&)> Ok)
    {
        Then([this] { Key(EKeys::W, true); }, [this, Name, Ok](float T)
        {
            if (T < .8f) return false;
            const float Speed = Me()->GetVelocity().Size2D();
            FString Note;
            const bool bOk = Ok(Note);
            Check(Name, bOk && Speed > 400 && Me()->Stats->GetHealth() == 100 && Me()->Stats->GetStamina() == 100 && !Me()->Status->IsBleeding() && !Me()->Arsenal->IsReloading() && Me()->GetFigure()->IsShown(),
                FString::Printf(TEXT("%s, %.0f см/с, здоровье %.0f"), *Note, Speed, Me()->Stats->GetHealth()));
            ReleaseAll();
            return true;
        });
    };
    auto Die = [this](TFunction<void()> How2)
    {
        Then([this, How2] { Tries = Me()->GetUniqueID(); How2(); }, [this](float T) { return (Me() && int32(Me()->GetUniqueID()) != Tries && T > 1) || T > 12; });
    };
    Then([this] { AObolonPlayer::Get(this)->ClearCheckpoint(); Place(Stand); Me()->Arsenal->AddInstance(FObolonSlot::Make(Gun(TEXT("PM")), 16)); Me()->Stats->Refill(); }, [](float T) { return T > .3f; });
    Die([this] { Me()->Combat->Drain(95); Me()->Status->Bleed(How); Me()->Arsenal->Reload(); });
    Alive(TEXT("B. Смерть от крови без отдыха: штатный старт и набор"), [this](FString& Note)
    {
        const auto& S = Me()->Arsenal->GetSlots();
        Note = FString::Printf(TEXT("оружия %d, патронов %d"), S.Num(), Me()->Arsenal->GetAmmo());
        return S.Num() == 1 && S[0].Weapon->GetName() == TEXT("DA_Rifle") && S[0].Ammo == 30 && S[0].Reserve == 120;
    });

    // Отдых по-настоящему: место, сон, пробуждение.
    Then([this, Kit]
    {
        Place(Stand + 1500);
        FObolonCellObject O;
        O.ObjectId = TEXT("Test.Rest");
        O.Params.Add(TEXT("Mesh"), TEXT("/Game/Obolon/Interiors/Decorations/SM_Deco_Bedroll"));
        const FTransform At(FVector(Stand + 1500, 260, Deck));
        AObolonRestPoint* R = GetWorld()->SpawnActorDeferred<AObolonRestPoint>(AObolonRestPoint::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        R->Setup(O);
        R->FinishSpawning(At);
        Kit->Rest = R;
        Me()->Combat->Drain(20);
        R->Rest(Me(), 3);
        Bad = AObolonPlayer::Get(this)->GetCheckpoint() != nullptr; // ещё спит
    }, [this, Kit](float T)
    {
        if (T < 1.8f) return false;
        const FObolonCheckpoint* P = AObolonPlayer::Get(this)->GetCheckpoint();
        Check(TEXT("B. Чекпоинт после пробуждения"), !Bad && P && FVector::Dist2D(P->Feet, FeetOf(Me())) < 2, P ? P->Feet.ToCompactString() : TEXT("нет"));
        Kit->Bed = FeetOf(Me());
        return true;
    });
    for (int32 Round = 1; Round <= 2; ++Round)
    {
        Then([this, Kit, Round]
        {
            FString Why;
            AObolonPlayer* P = AObolonPlayer::Get(this);
            if (Round == 1)
            {
                Me()->Arsenal->AddInstance(FObolonSlot::Make(Gun(TEXT("PM")), 11));
                P->Inventory->Add(TEXT("Vest_Light"));
                Me()->UseItem(TEXT("Vest_Light"), Why);
            }
            Kit->Ids.Reset();
            for (const FObolonSlot& S : Me()->Arsenal->GetSlots()) Kit->Ids.Add(S.Id);
            Kit->Ammo = Me()->Arsenal->GetReserve();
            Kit->Bandages = P->Inventory->Has(TEXT("Bandage"));
            Place(Stand + 4000);
        }, [](float T) { return T > .4f; });
        Die([this, Round] { if (Round == 1) UObolonCombatComponent::Strike(Me(), Blow(900, TEXT("spine_02")), nullptr, nullptr); else { Me()->Combat->Drain(98); Me()->Status->Bleed(How); } });
        Then([this, Kit] { Mark = FVector2D(Me()->GetActorLocation()); }, [](float) { return true; });
        Alive(FString::Printf(TEXT("B. Смерть %d после отдыха: место отдыха, оружие и броня те же"), Round), [this, Kit](FString& Note)
        {
            bool bSame = Me()->Arsenal->GetSlots().Num() == Kit->Ids.Num() && Me()->Arsenal->GetReserve() == Kit->Ammo;
            for (const FGuid& Id : Kit->Ids) bSame &= Me()->Arsenal->FindInstance(Id) != INDEX_NONE;
            const double Off = FVector2D::Distance(Mark, FVector2D(Kit->Bed));
            Note = FString::Printf(TEXT("от места %.0f см, оружия %d, надето %d, бинтов %d"), Off, Me()->Arsenal->GetSlots().Num(), Me()->Equipment->GetWorn().Num(), AObolonPlayer::Get(this)->Inventory->Has(TEXT("Bandage")));
            return bSame && Off < 5 && Me()->Equipment->GetItems() == TArray<FName>{TEXT("Vest_Light")} && AObolonPlayer::Get(this)->Inventory->Has(TEXT("Vest_Light")) == 0 && AObolonPlayer::Get(this)->Inventory->Has(TEXT("Bandage")) == Kit->Bandages;
        });
    }
    // Место занято: обычный старт, но живой.
    Then([this, Kit]
    {
        Walls.Add(Wall(GetWorld(), Kit->Bed + FVector(20, 0, 150), FVector(50, 50, 300)));
        Place(Stand + 4000);
    }, [](float T) { return T > .3f; });
    Die([this] { Me()->Combat->Drain(500); });
    Then([this, Kit]
    {
        const double Off = FVector2D::Distance(FVector2D(Me()->GetActorLocation()), FVector2D(Kit->Bed));
        Check(TEXT("B. Место отдыха занято: безопасный старт"), Off > 200 && Me()->Stats->GetHealth() == 100, FString::Printf(TEXT("в %.1f м от него, место %s, герой %s"), Off / 100, *Kit->Bed.ToCompactString(), *Me()->GetActorLocation().ToCompactString()));
        for (AStaticMeshActor* A : Walls) A->Destroy();
        Walls.Reset();
        if (Kit->Rest.IsValid()) Kit->Rest->Destroy();
        AObolonPlayer::Get(this)->ClearCheckpoint();
        Place(Stand);
    }, [](float T) { return T > .3f; });
}

// ---------------------------------------------------------------- C. Экземпляры, моды, сохранение

void AObolonProbe::AddInstanceChecks()
{
    Then([this]
    {
        UObolonArsenal* A = Me()->Arsenal;
        AObolonPlayer* P = AObolonPlayer::Get(this);
        UObolonWeapon* PM = Gun(TEXT("PM"));
        FString Why;
        P->Inventory->Add(TEXT("Gun_PM"), 2);
        const bool bTwo = Me()->UseItem(TEXT("Gun_PM"), Why) && Me()->UseItem(TEXT("Gun_PM"), Why);
        const int32 I = A->GetSlots().Num() - 1;
        Check(TEXT("C. Два независимых ПМ из сумки"), bTwo && I == 2 && A->GetSlots()[1].Weapon == PM && A->GetSlots()[2].Weapon == PM && A->GetSlots()[1].Id != A->GetSlots()[2].Id && P->Inventory->Has(TEXT("Gun_PM")) == 0, FString::Printf(TEXT("оружия %d"), A->GetSlots().Num()));
        // Мод только на втором.
        P->Inventory->Add(TEXT("Mod_MagBig"));
        P->Inventory->Add(TEXT("Mod_SilencerP"));
        P->Inventory->Add(TEXT("Mod_SilencerR"));
        P->Inventory->Add(TEXT("Mod_Scope"));
        const bool bMod = Me()->UseItem(TEXT("Mod_MagBig"), Why) && Me()->UseItem(TEXT("Mod_SilencerP"), Why);
        const FObolonGunStats Mine = A->GetStats(), Other = FObolonGunStats::Of(A->GetSlots()[1]);
        const bool bAlien = !Me()->UseItem(TEXT("Mod_SilencerR"), Why) && !Me()->UseItem(TEXT("Mod_Scope"), Why) && P->Inventory->Has(TEXT("Mod_Scope")) == 1;
        Check(TEXT("C. Мод меняет только свой экземпляр, чужой не встаёт"), bMod && bAlien && Mine.MagazineSize == 12 && Other.MagazineSize == 8 && Mine.bSilenced && !Other.bSilenced && Near(Mine.ExtraLength, 14) && PM->MagazineSize == 8,
            FString::Printf(TEXT("магазины %d и %d, файл %d"), Mine.MagazineSize, Other.MagazineSize, PM->MagazineSize));
        Me()->Arsenal->Equip(2);
    }, [this](float T) { return T > .6f; });
    // Полный большой магазин снимается: лишнее не пропадает.
    Then([this] { Key(EKeys::R, true); }, [this](float T) { return !Me()->Arsenal->IsReloading() && T > .3f; });
    Then([this]
    {
        ReleaseAll();
        UObolonArsenal* A = Me()->Arsenal;
        AObolonPlayer* P = AObolonPlayer::Get(this);
        FString Why;
        const int32 Full = A->GetAmmo(), All = A->GetAmmo() + A->GetReserve();
        const bool bOff = Me()->RemoveMod(EObolonModSlot::Magazine, Why);
        const int32 Now = A->GetAmmo() + A->GetReserve() + P->Inventory->Has(TEXT("Ammo_918"));
        Check(TEXT("C. Магазин меньше: патроны вернулись"), Full == 12 && bOff && A->GetAmmo() == 8 && Now == All && P->Inventory->Has(TEXT("Mod_MagBig")) == 1, FString::Printf(TEXT("было %d в магазине и %d всего, стало %d и %d"), Full, All, A->GetAmmo(), Now));
        // Калибр: чужой не заряжается, свой — только сколько влезет.
        P->Inventory->Add(TEXT("Ammo_762"), 30);
        P->Inventory->Add(TEXT("Ammo_918"), 200);
        const int32 Was = A->GetReserve();
        const bool bWrong = !Me()->UseItem(TEXT("Ammo_762"), Why) && P->Inventory->Has(TEXT("Ammo_762")) == 30;
        const int32 Bag = P->Inventory->Has(TEXT("Ammo_918"));
        const bool bRight = Me()->UseItem(TEXT("Ammo_918"), Why) && A->GetReserve() == A->GetWeapon()->MaxReserve && P->Inventory->Has(TEXT("Ammo_918")) == Bag - (A->GetReserve() - Was);
        Check(TEXT("C. Патроны только своего калибра и до предела"), bWrong && bRight, FString::Printf(TEXT("запас %d -> %d"), Was, A->GetReserve()));
        // Порядок установки не меняет итог.
        FObolonSlot X = A->GetSlots()[1], Y = X;
        X.Mods.Add(EObolonModSlot::Grip, TEXT("Mod_Grip")); X.Mods.Add(EObolonModSlot::Barrel, TEXT("Mod_Barrel")); X.Mods.Add(EObolonModSlot::Muzzle, TEXT("Mod_SilencerP"));
        Y.Mods.Add(EObolonModSlot::Muzzle, TEXT("Mod_SilencerP")); Y.Mods.Add(EObolonModSlot::Barrel, TEXT("Mod_Barrel")); Y.Mods.Add(EObolonModSlot::Grip, TEXT("Mod_Grip"));
        const FObolonGunStats SX = FObolonGunStats::Of(X), SY = FObolonGunStats::Of(Y);
        X.Condition = 0;
        const FObolonGunStats Old = FObolonGunStats::Of(X);
        Check(TEXT("C. Итог не зависит от порядка модов, износ портит"), SX.Damage == SY.Damage && SX.RecoilUp == SY.RecoilUp && SX.BaseSpread == SY.BaseSpread && Old.Damage < SX.Damage && Old.BaseSpread > SX.BaseSpread, FString::Printf(TEXT("урон %.1f, изношенный %.1f"), SX.Damage, Old.Damage));
    }, [](float) { return true; });
    // Износ — раз за выстрел, хотя дробин много.
    Then([this] { Me()->Arsenal->AddInstance(FObolonSlot::Make(Gun(TEXT("Saiga")), 8)); PC->SetControlRotation(FRotator(-30, 0, 0)); }, [](float T) { return T > .9f; });
    Then([this] { Key(EKeys::LeftMouseButton, true); }, [](float T) { return T > .1f; });
    Then([this]
    {
        ReleaseAll();
        const FObolonSlot* S = Me()->Arsenal->GetSlot();
        Check(TEXT("C. Износ один раз за выстрел дробью"), S->Ammo == 7 && Near(1 - S->Condition, S->Weapon->WearPerAttack, 1e-5f), FString::Printf(TEXT("%.4f при %d дробинах"), 1 - S->Condition, S->Weapon->Pellets));
        // Бросить и поднять: E и касание вместе отдают один экземпляр.
        const FGuid Id = S->Id;
        AObolonPickup* Lying = Me()->DropWeapon(Id);
        const bool bGone = Me()->Arsenal->FindInstance(Id) == INDEX_NONE;
        Lying->OnUsed_Implementation(Me());
        Lying->NotifyActorBeginOverlap(Me());
        Lying->OnUsed_Implementation(Me());
        int32 N = 0;
        for (const FObolonSlot& X : Me()->Arsenal->GetSlots()) N += X.Id == Id;
        Check(TEXT("C. Брошенное поднимается один раз, тем же"), bGone && N == 1 && Me()->Arsenal->GetSlot()->Ammo == 7, FString::Printf(TEXT("экземпляров %d"), N));
    }, [](float T) { return T > .2f; });

    // Сохранение: настоящий файл в памяти.
    Then([this]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        UObolonArsenal* A = Me()->Arsenal;
        FString Why;
        P->Inventory->Add(TEXT("Helmet"));
        Me()->UseItem(TEXT("Helmet"), Why);
        A->Equip(2);
        FObolonSlot Extra;
        A->RemoveInstance(A->GetSlots().Last().Id, Extra);
        AObolonPickup::Put(GetWorld(), Extra, FTransform(FVector(Stand, -600, Deck + 4)));
        FObolonBleed Slow;
        Slow.Period = 5;
        Slow.Damage = 1;
        Slow.Duration = 40;
        Me()->Stats->Refill();
        Me()->Combat->Drain(37);
        Me()->Status->Bleed(Slow);
        auto* Save = NewObject<UObolonSave>(this);
        P->StoreGear(*Save);
        TArray<uint8> Bytes;
        UGameplayStatics::SaveGameToMemory(Save, Bytes);
        const TArray<FObolonSlot> Was = A->GetSlots();
        // Портим всё, что можно, и загружаем.
        A->SetSlots({}, 0, true);
        Me()->Equipment->Clear();
        Me()->Status->Stop();
        P->Inventory->SetItems({});
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) if (It->IsDropped()) It->Destroy();
        auto* Back = Cast<UObolonSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
        P->RestoreGear(*Back);
        P->RestoreGear(*Back); // дважды: ничего не удваивается
        bool bSame = Was.Num() == A->GetSlots().Num() && A->GetCurrent() == 2;
        for (int32 I = 0; bSame && I < Was.Num(); ++I)
        {
            const FObolonSlot &X = Was[I], &Y = A->GetSlots()[I];
            bSame = X.Id == Y.Id && X.Weapon == Y.Weapon && X.Ammo == Y.Ammo && X.Reserve == Y.Reserve && X.Condition == Y.Condition && X.Mods.OrderIndependentCompareEqual(Y.Mods) && X.Tweak.Spread == Y.Tweak.Spread;
        }
        int32 Lying = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) if (!It->IsActorBeingDestroyed() && It->IsDropped()) Lying += It->GetInstance()->Id == Extra.Id;
        Check(TEXT("C. Сохранение и загрузка: оружие, моды, износ, броня, рана, брошенное"), Back->Version == 2 && bSame && Lying == 1 && Me()->Equipment->GetItems() == TArray<FName>{TEXT("Helmet")} && Me()->Stats->GetHealth() == 63 && Me()->Status->GetTicksLeft() == 8 && P->Inventory->Has(TEXT("Mod_Scope")) == 1,
            FString::Printf(TEXT("%d байт, оружия %d, на земле %d, здоровье %.0f, капель %d"), Bytes.Num(), A->GetSlots().Num(), Lying, Me()->Stats->GetHealth(), Me()->Status->GetTicksLeft()));

        // Пропавшие из игры вещи не ломают остальное. Предупреждения в журнале ожидаемы.
        Back->Guns[1].Weapon = FSoftObjectPath(TEXT("/Game/Weapons/DA_Gone.DA_Gone"));
        Back->Guns[2].Mods.Add(EObolonModSlot::Grip, TEXT("Mod_Gone"));
        Back->Worn.Add(TEXT("Vest_Gone"));
        P->RestoreGear(*Back);
        Check(TEXT("C. Неизвестное оружие, мод и броня пропущены"), A->GetSlots().Num() == Was.Num() - 1 && A->FindInstance(Was[2].Id) != INDEX_NONE && !A->GetSlots()[A->FindInstance(Was[2].Id)].Mods.Contains(EObolonModSlot::Grip) && Me()->Equipment->GetWorn().Num() == 1, FString::Printf(TEXT("оружия %d"), A->GetSlots().Num()));

        // Файл версии 1: оружия в нём нет, предметы и здоровье есть. Рельеф по-прежнему переносится.
        auto* Old = NewObject<UObolonSave>(this);
        Old->Items.Add(TEXT("Water"), 2);
        Old->Health = 55;
        UGameplayStatics::SaveGameToMemory(Old, Bytes);
        auto* V1 = Cast<UObolonSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
        FObolonRelief::Migrate(*V1);
        P->RestoreGear(*V1);
        Check(TEXT("C. Файл версии 1: стартовый набор"), V1->Version == 1 && V1->Relief == FObolonRelief::Now && A->GetSlots().Num() == 1 && A->GetAmmo() == 30 && Me()->Stats->GetHealth() == 55 && !Me()->Status->IsBleeding() && Me()->Equipment->GetWorn().IsEmpty() && P->Inventory->Has(TEXT("Water")) == 2,
            FString::Printf(TEXT("оружия %d, здоровье %.0f"), A->GetSlots().Num(), Me()->Stats->GetHealth()));
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) if (It->IsDropped()) It->Destroy();
        P->Inventory->SetItems({{TEXT("Flashlight"), 1}});
        Me()->Stats->Refill();
    }, [](float T) { return T > .5f; });
    // Окно сумки: Tab, выбор стрелкой, E.
    Then([this] { AObolonPlayer::Get(this)->Inventory->SetItems({{TEXT("Knife_Kitchen"), 1}}); Key(EKeys::Tab, true); }, [this](float T) { if (T > .1f) Key(EKeys::Tab, false); return T > .2f; });
    Then([this] { Bad = !AObolonPlayer::Get(this)->IsPanelOpen(); Key(EKeys::E, true); }, [this](float T) { if (T > .1f) Key(EKeys::E, false); return T > .2f; });
    Then([this]
    {
        const UObolonWeapon* W = Me()->Arsenal->GetWeapon();
        Bad += !W || W->GetName() != TEXT("DA_KitchenKnife") || AObolonPlayer::Get(this)->Inventory->Has(TEXT("Knife_Kitchen"));
        Key(EKeys::Tab, true);
    }, [this](float T) { if (T > .1f) Key(EKeys::Tab, false); return T > .3f; });
    Then([this] { Check(TEXT("C. Сумка по Tab: E берёт нож в руки"), !Bad && !AObolonPlayer::Get(this)->IsPanelOpen(), FString::Printf(TEXT("ошибок %d"), Bad)); }, [](float) { return true; });
}

// ---------------------------------------------------------------- D. Каталог и режимы атаки

void AObolonProbe::AddCatalogueChecks()
{
    static const TCHAR* Names[] = {TEXT("Rifle"), TEXT("Shotgun"), TEXT("Colt"), TEXT("PM"), TEXT("C96"), TEXT("Beretta"), TEXT("AK47"), TEXT("Vulkan"), TEXT("Obrez"), TEXT("Saiga"), TEXT("Gopak"), TEXT("Kar98k"),
        TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife"), TEXT("Fists"), TEXT("Grenade"), TEXT("Charge")};
    Then([this]
    {
        const UObolonGear* G = UObolonGear::Get();
        const UObolonItemSet* Items = UObolonItemSet::Get();
        FString Wrong;
        TSet<FName> Seen;
        auto Expect = [&Wrong](bool bOk, const FString& What) { if (!bOk) Wrong += What + TEXT("; "); };
        auto Once = [&](FName Id) { bool bTwice = false; Seen.Add(Id, &bTwice); Expect(!bTwice, Id.ToString() + TEXT(" повторяется")); Expect(Items && Items->Find(Id), Id.ToString() + TEXT(" нет в DA_Items")); };
        Expect(G != nullptr, TEXT("нет DA_Gear"));
        if (G)
        {
            for (const UObolonWeapon* W : G->Weapons)
            {
                if (!W) { Expect(false, TEXT("пустая ссылка на оружие")); continue; }
                const FString N = W->GetName();
                Once(W->ItemID);
                const bool bShot = W->Attack == EObolonAttack::Shot, bBomb = W->Attack == EObolonAttack::Throw || W->Attack == EObolonAttack::Place;
                Expect(!W->DisplayName.IsEmpty() && W->Damage > 0 && W->RoundsPerMinute > 0 && W->Range >= 50 && W->Pellets >= 1 && (W->Attack != EObolonAttack::Melee || W->HitFrom < W->HitTo), N + TEXT(": числа"));
                Expect(W->Model || W->Parts.Num(), N + TEXT(": нет вида"));
                Expect(W->FireSound || W->FireSounds.Num(), N + TEXT(": нет звука"));
                Expect(!W->FireSounds.Contains(nullptr), N + TEXT(": пустой звук"));
                if (W->UsesAmmo()) Expect(Items && Items->Find(W->AmmoType) && W->MagazineSize > 0 && W->MaxReserve >= W->StartReserve && W->ReloadTime > 0, N + TEXT(": патроны"));
                if (bShot) Expect(W->Muzzle.X > 5 && W->ReloadKind != EObolonReload::None, N + TEXT(": дуло"));
                if (bBomb) Expect(W->Fuse > 0 && W->BlastRadius > W->BlastInner && W->BlastSound, N + TEXT(": взрыв"));
                for (const FObolonCue& C : W->ReloadCues) Expect(C.Sound != nullptr, N + TEXT(": звук перезарядки"));
            }
            for (const FObolonArmor& A : G->Armor) { Once(A.ItemID); Expect(A.Covers.Num() && A.Speed > 0, A.ItemID.ToString()); for (const auto& P : A.Protection) Expect(P.Value >= 0 && P.Value <= 1, A.ItemID.ToString() + TEXT(": защита")); }
            for (const FObolonMod& M : G->Mods) { Once(M.ItemID); Expect(M.Fits.Num() && M.Damage > 0 && M.Rate > 0 && M.Magazine > 0, M.ItemID.ToString()); }
            for (const FObolonTreatment& T : G->Treatments) Once(T.ItemID);
            // Всё это можно достать в самой игре, а не только в проверочном сундуке.
            TSet<FName> Sold;
            for (const FObolonSupply& S : G->Supplies) for (const auto& I : S.Items) { Expect(Items && Items->Find(I.Key), I.Key.ToString() + TEXT(" в Supplies")); if (S.ObjectId != TEXT("Test.Armory")) Sold.Add(I.Key); }
            for (const UObolonWeapon* W : G->Weapons) if (W) for (const FName Id : {W->ItemID, W->AmmoType}) if (!Id.IsNone() && Id != TEXT("Gun_Rifle") && Id != TEXT("Gun_Shotgun")) Expect(Sold.Contains(Id), Id.ToString() + TEXT(" нигде не взять"));
            for (const FObolonArmor& A : G->Armor) Expect(Sold.Contains(A.ItemID), A.ItemID.ToString() + TEXT(" нигде не взять"));
            for (const FObolonMod& M : G->Mods) Expect(Sold.Contains(M.ItemID), M.ItemID.ToString() + TEXT(" нигде не взять"));
        }
        for (const TCHAR* N : Names) Expect(Gun(N) != nullptr, FString(N) + TEXT(" не загрузился"));
        for (const TCHAR* N : {TEXT("PM"), TEXT("Colt"), TEXT("C96")}) { const UObolonWeapon* W = Gun(N); Expect(W && W->Model && W->Icon && W->FireSounds.Num() == 2 && W->Model->GetMaterial(0) && W->Model->GetMaterial(0)->GetName() == FString(TEXT("MI_")) + N, FString(N) + TEXT(": модель, иконка, материал, звуки")); }
        Check(TEXT("D. Каталог: ID, числа, ссылки, источники"), Wrong.IsEmpty(), Wrong.IsEmpty() ? FString::Printf(TEXT("%d видов, %d предметов"), G ? G->Weapons.Num() + 1 : 0, Seen.Num()) : Wrong);
        Place(Stand);
        Dummy->SetActorLocation(FVector(Stand + 105, 0, Deck));
    }, [](float T) { return T > .4f; });

    // Каждый вид: взять, применить кнопкой, увидеть расход и урон.
    for (const TCHAR* Name : Names)
    {
        Then([this, Name]
        {
            UObolonArsenal* A = Me()->Arsenal;
            FObolonSlot S = FObolonSlot::Make(Gun(Name), 4);
            A->SetSlots({S}, 0, false);
            Dummy->OnUsed_Implementation(nullptr); // поднять, если лежит
        
            Dummy->Status->Stop();
            Me()->LookAt(Dummy->GetActorLocation() + FVector(0, 0, 105));
            PC->SetControlRotation(PC->GetControlRotation());
        }, [this](float T) { Me()->LookAt(Dummy->GetActorLocation() + FVector(0, 0, 105)); return Me()->Arsenal->GetEquipLeft() <= 0 && T > .25f; });
        // Заряд ставят на поверхность, а не на живого.
        if (FCString::Strcmp(Name, TEXT("Charge")) == 0) Then([this] { PC->SetControlRotation(FRotator(-50, 90, 0)); }, [](float T) { return T > .2f; });
        Then([this] { Tries = Me()->Arsenal->GetAmmo(); Low = Dummy->Stats->GetHealth(); Key(EKeys::LeftMouseButton, true); }, [this](float T)
        {
            if (T > .05f && Held.Num()) Key(EKeys::LeftMouseButton, false);
            return T >= FMath::Clamp(Me()->Arsenal->GetWeapon()->GetInterval() + .05f, .12f, 1.5f);
        });
        Then([this, Name]
        {
            const UObolonArsenal* A = Me()->Arsenal;
            const UObolonWeapon* W = A->GetWeapon();
            const float Lost = Low - Dummy->Stats->GetHealth(), Want = FMath::Min(100.f, A->GetStats().Damage * W->Pellets);
            const bool bBomb = W->Attack == EObolonAttack::Throw || W->Attack == EObolonAttack::Place;
            const int32 Left = Charges(GetWorld()), All = A->GetAmmo() + A->GetReserve();
            const bool bOk = bBomb ? Left == 1 && All == FMath::Min(4, W->MaxReserve) : W->Attack == EObolonAttack::Melee ? Near(Lost, Want, 3) && A->GetAmmo() == 0 : Tries - A->GetAmmo() >= 1 && Lost > .6f * FMath::Min(Want, 60.f);
            Check(FString::Printf(TEXT("D. %s"), *W->DisplayName.ToString()), bOk, bBomb ? FString::Printf(TEXT("в мире %d, осталось %d"), Left, All) : FString::Printf(TEXT("урон %.0f, расход %d"), Lost, Tries - A->GetAmmo()));
            if (bBomb) for (TActorIterator<AObolonCharge> It(GetWorld()); It; ++It) It->Destroy();
        }, [](float) { return true; });
    }

    // Последний патрон, пустой щелчок, автоматическая перезарядка; смена посреди неё ничего не заряжает.
    Then([this]
    {
        FObolonSlot S = FObolonSlot::Make(Gun(TEXT("PM")), 5), Other = FObolonSlot::Make(Gun(TEXT("Colt")), 6);
        S.Ammo = 1;
        Me()->Arsenal->SetSlots({S, Other}, 0, false);
        PC->SetControlRotation(FRotator(-20, 90, 0));
    }, [](float T) { return T > .6f; });
    Then([this] { Key(EKeys::LeftMouseButton, true); }, [this](float T) { if (T > .05f && Held.Num()) Key(EKeys::LeftMouseButton, false); return T > .4f; });
    Then([this] { Bad = Me()->Arsenal->GetAmmo() != 0 || Me()->Arsenal->IsReloading(); Key(EKeys::LeftMouseButton, true); }, [this](float T) { if (T > .05f && Held.Num()) Key(EKeys::LeftMouseButton, false); return T > .8f; });
    Then([this] { Bad += !Me()->Arsenal->IsReloading(); Key(EKeys::Two, true); }, [this](float T) { return T > .3f; });
    Then([this] { ReleaseAll(); Bad += Me()->Arsenal->IsReloading() || Me()->Arsenal->GetSlots()[0].Ammo != 0 || Me()->Arsenal->GetSlots()[0].Reserve != 5; Key(EKeys::One, true); }, [](float T) { return T > .6f; });
    Then([this] { ReleaseAll(); Key(EKeys::R, true); }, [this](float T) { return T > .2f && !Me()->Arsenal->IsReloading(); });
    Then([this]
    {
        ReleaseAll();
        const FObolonSlot& S = Me()->Arsenal->GetSlots()[0];
        Check(TEXT("D. Последний патрон, смена посреди перезарядки, неполный запас"), !Bad && S.Ammo == 5 && S.Reserve == 0, FString::Printf(TEXT("ошибок %d, итог %d / %d"), Bad, S.Ammo, S.Reserve));
    }, [](float) { return true; });

    // Граната: один взрыв, спад, укрытие.
    struct FBoom { TWeakObjectPtr<AObolonCharge> C; TWeakObjectPtr<AObolonDummy> Shy; };
    const TSharedRef<FBoom> B = MakeShared<FBoom>();
    Then([this, B]
    {
        Place(Stand - 700);
        const FVector At(Stand + 1500, 0, Deck + 10);
        Dummy->SetActorLocation(At + FVector(300, 0, -10));
        Dummy->OnUsed_Implementation(nullptr);
        Dummy->Status->Stop();
        B->Shy = GetWorld()->SpawnActor<AObolonDummy>(At + FVector(0, 300, -10), FRotator::ZeroRotator);
        Walls.Add(Wall(GetWorld(), At + FVector(0, 150, 140), FVector(400, 20, 300)));
        const UObolonWeapon* W = Gun(TEXT("Grenade"));
        B->C = AObolonCharge::Launch(Me(), *W, W->Damage, At + FVector(0, 0, 60), At + FVector(1, 0, 60), FVector(0, 0, -1));
        if (B->C.IsValid()) B->C->SetActorLocation(At);
        Count = 0;
        Dummy->Combat->OnWounded.AddWeakLambda(this, [this](const FObolonWound&) { ++Count; });
    }, [](float T) { return T > .1f; });
    Then([this, B]
    {
        AObolonCharge* C = B->C.Get();
        if (C) { C->Explode(); C->Explode(); }
        const float Lost = 100 - Dummy->Stats->GetHealth(), Safe = B->Shy.IsValid() ? 100 - B->Shy->Stats->GetHealth() : -1;
        const float Want = C ? AObolonCharge::Falloff(125, 275, 170, 650) : 0;
        Check(TEXT("D. Граната: один взрыв, спад, укрытие держит"), C && Count == 1 && Lost > .75f * Want && Lost <= 100 && Safe == 0, FString::Printf(TEXT("ударов %d, урон %.0f, ждали около %.0f, за стеной %.0f"), Count, Lost, Want, Safe));
    }, [](float T) { return T > 3.4f; });
    Then([this, B]
    {
        Check(TEXT("D. Второго взрыва по запалу нет"), Count == 1 && Charges(GetWorld()) == 0 && !B->C.IsValid(), FString::Printf(TEXT("ударов %d"), Count));
        Dummy->Combat->OnWounded.RemoveAll(this);
        if (B->Shy.IsValid()) B->Shy->Destroy();
        // Удар ножом сквозь ту же стену.
        Place(Stand);
        Walls[0]->Destroy();
        Walls[0] = Wall(GetWorld(), FVector(Stand + 60, 0, Deck + 150), FVector(10, 400, 300));
        Dummy->SetActorLocation(FVector(Stand + 108, 0, Deck));
        Dummy->OnUsed_Implementation(nullptr);
        Me()->Arsenal->SetSlots({FObolonSlot::Make(Gun(TEXT("ArmyKnife")), 0)}, 0, false);
        PC->SetControlRotation(FRotator::ZeroRotator);
    }, [](float T) { return T > .5f; });
    Then([this] { Key(EKeys::LeftMouseButton, true); }, [this](float T) { if (T > .05f && Held.Num()) Key(EKeys::LeftMouseButton, false); return T > .8f; });
    Then([this]
    {
        Check(TEXT("D. Нож через стену не достаёт"), Dummy->Stats->GetHealth() == 100 && Me()->Arsenal->GetSwingCount() > 0, FString::Printf(TEXT("здоровье %.0f"), Dummy->Stats->GetHealth()));
        for (AStaticMeshActor* A : Walls) A->Destroy();
        Walls.Reset();
        // Две цели рядом, у каждой шесть тел столкновения: по одному удару каждой.
        Dummy->SetActorLocation(FVector(Stand + 100, -14, Deck));
        Dummy->OnUsed_Implementation(nullptr);
        Dummy->Status->Stop();
        Count = 0;
        Dummy->Combat->OnWounded.AddWeakLambda(this, [this](const FObolonWound&) { ++Count; });
        FObolonSlot S = FObolonSlot::Make(Gun(TEXT("ArmyKnife")), 0);
        S.Condition = 1;
        Me()->Arsenal->SetSlots({S}, 0, false);
        PC->SetControlRotation(FRotator(-8, 0, 0));
    }, [](float T) { return T > .4f; });
    Then([this] { Key(EKeys::LeftMouseButton, true); }, [this](float T) { if (T > .05f && Held.Num()) Key(EKeys::LeftMouseButton, false); return T > .55f; });
    Then([this]
    {
        Check(TEXT("D. Один взмах — одно попадание по цели"), Count == 1 && Near(1 - Me()->Arsenal->GetSlot()->Condition, .002f, 1e-5f), FString::Printf(TEXT("попаданий %d, износ %.4f"), Count, 1 - Me()->Arsenal->GetSlot()->Condition));
        Dummy->Combat->OnWounded.RemoveAll(this);
        Dummy->Status->Stop();
        Dummy->SetActorLocation(FVector(-600, 1500, Deck));
    }, [](float) { return true; });

    // Лошадь под прицелом: ни выстрела, ни удара, ни броска.
    const TSharedRef<TWeakObjectPtr<AObolonHorseCharacter>> Horse = MakeShared<TWeakObjectPtr<AObolonHorseCharacter>>();
    Then([this, Horse]
    {
        FActorSpawnParameters How;
        How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        *Horse = GetWorld()->SpawnActor<AObolonHorseCharacter>(FVector(Stand + 165, 0, Deck + 100), FRotator(0, 90, 0), How);
        Bad = 0;
        Place(Stand);
    }, [](float T) { return T > 1; });
    for (const TCHAR* Name : {TEXT("PM"), TEXT("ArmyKnife"), TEXT("Fists"), TEXT("Grenade"), TEXT("Charge")})
    {
        Then([this, Name] { FObolonSlot S = FObolonSlot::Make(Gun(Name), 3); Me()->Arsenal->SetSlots({S}, 0, false); }, [this, Horse](float T) { if (Horse->IsValid()) Me()->LookAt((*Horse)->GetActorLocation() + FVector(0, 0, 20)); return T > .6f; });
        Then([this] { Count = Me()->Arsenal->GetShotCount(); Bad += !Me()->Arsenal->IsFireBarred(); Key(EKeys::LeftMouseButton, true); }, [this](float T) { if (T > .05f && Held.Num()) Key(EKeys::LeftMouseButton, false); return T > .3f; });
        Then([this] { Bad += Me()->Arsenal->GetShotCount() != Count || Charges(GetWorld()) > 0; }, [](float) { return true; });
    }
    Then([this, Horse]
    {
        Check(TEXT("D. По лошади запрещены выстрел, удар, бросок, заряд"), !Bad && Horse->IsValid(), FString::Printf(TEXT("ошибок %d"), Bad));
        if (Horse->IsValid()) (*Horse)->Destroy();
        Me()->Arsenal->SetSlots({FObolonSlot::Make(Gun(TEXT("Rifle")), 120)}, 0, false);
    }, [](float T) { return T > .5f; });
}

// ---------------------------------------------------------------- E. Поверхности и реакции

void AObolonProbe::AddFlinchChecks()
{
    // Поверхность узнаётся по попаданию: физический материал, живая цель, иначе камень. Материал приходит самой трассировкой, как у пули.
    static const TPair<const TCHAR*, EObolonSurface> Want[] = {{TEXT("PM_Concrete"), EObolonSurface::Concrete}, {TEXT("PM_Metal"), EObolonSurface::Metal}, {TEXT("PM_Wood"), EObolonSurface::Wood}};
    const TSharedRef<FString> Wrong = MakeShared<FString>();
    auto Shoot = [this]
    {
        FCollisionQueryParams Q(TEXT("ObolonProbeSurface"), true, Me());
        Q.bReturnPhysicalMaterial = true;
        FHitResult H;
        GetWorld()->LineTraceSingleByChannel(H, FVector(Stand - 300, 0, Deck + 200), FVector(Stand - 300, 0, Deck - 200), ECC_Visibility, Q);
        return H;
    };
    for (const auto& W : Want)
    {
        Then([this, &W] { BlockA->GetStaticMeshComponent()->SetPhysMaterialOverride(LoadObject<UPhysicalMaterial>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Audio/%s.%s"), W.Key, W.Key))); }, [](float T) { return T > .1f; });
        Then([this, &W, Wrong, Shoot]
        {
            const FHitResult H = Shoot();
            AObolonFx::Get(this)->Impact(H, false, true);
            if (H.GetActor() != BlockA || AObolonFx::Get(this)->GetLastSurface() != W.Value) *Wrong += FString::Printf(TEXT("%s (%s, %s) "), W.Key, *GetNameSafe(H.GetActor()), *GetNameSafe(H.PhysMaterial.Get()));
        }, [](float) { return true; });
    }
    Then([this] { BlockA->GetStaticMeshComponent()->SetPhysMaterialOverride(nullptr); }, [](float T) { return T > .1f; });
    Then([this, Wrong, Shoot]
    {
        if (AObolonFx::SurfaceOf(Shoot(), false) != EObolonSurface::Concrete) *Wrong += TEXT("по умолчанию ");
        FHitResult H;
        H.Component = Dummy->Body;
        if (AObolonFx::SurfaceOf(H, true) != EObolonSurface::Living) *Wrong += TEXT("живое ");
        for (const TCHAR* K : {TEXT("Concrete"), TEXT("Metal"), TEXT("Wood"), TEXT("Flesh")}) for (int32 I = 1; I <= 3; ++I)
            if (!LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Sounds/S_Impact%s%d.S_Impact%s%d"), K, I, K, I))) *Wrong += FString(TEXT("звук ")) + K + TEXT(" ");
        Check(TEXT("E. Поверхности: бетон, металл, дерево, живое, по умолчанию"), Wrong->IsEmpty(), Wrong->IsEmpty() ? TEXT("все пять") : **Wrong);
    }, [](float) { return true; });

    // Реакция: направление, зона, сила; повтор не раскачивает; покой возвращается.
    struct FCase { const TCHAR* Name; float Base; FName Tag; FVector Dir; double Side; };
    static const FCase Cases[] = {{TEXT("слабо в корпус спереди"), 8, TEXT("Torso"), FVector(-1, 0, 0), 0}, {TEXT("сильно в корпус спереди"), 48, TEXT("Torso"), FVector(-1, 0, 0), 0}, {TEXT("в правую руку спереди"), 24, TEXT("Arm"), FVector(-1, 0, 0), 33},
        {TEXT("в голову сбоку"), 12, TEXT("Head"), FVector(0, 1, 0), 0}};
    struct FPeak { FVector2D Lean = FVector2D::ZeroVector, Nod = FVector2D::ZeroVector; double Twist = 0, Shift = 0; int32 Kind = 0; double Rest = 0; };
    const TSharedRef<TArray<FPeak>> Peaks = MakeShared<TArray<FPeak>>();
    for (const FCase& K : Cases)
        Then([this, &K, Peaks]
        {
            Dummy->SetActorLocationAndRotation(FVector(Stand + 400, 0, Deck), FRotator::ZeroRotator);
            Dummy->OnUsed_Implementation(nullptr);
            Peaks->AddDefaulted();
            FObolonStrike S = Blow(K.Base, NAME_None);
            UStaticMeshComponent* Part = K.Tag == TEXT("Head") ? Dummy->Head.Get() : K.Tag == TEXT("Arm") ? Dummy->Limbs[1].Get() : Dummy->Body.Get();
            S.Hit.Component = Part;
            S.Hit.ImpactPoint = Dummy->GetActorTransform().TransformPosition(FVector(0, K.Side, 110));
            S.Dir = K.Dir;
            UObolonCombatComponent::Strike(Dummy, S, nullptr, nullptr);
        }, [this, Peaks](float T)
        {
            const FObolonFlinch& F = Dummy->GetFlinch();
            FPeak& P = Peaks->Last();
            auto Most = [](double& A, double B) { if (FMath::Abs(B) > FMath::Abs(A)) A = B; };
            Most(P.Lean.X, F.GetLean().X); Most(P.Lean.Y, F.GetLean().Y); Most(P.Nod.X, F.GetNod().X); Most(P.Nod.Y, F.GetNod().Y); Most(P.Twist, F.GetTwist()); Most(P.Shift, F.GetShift().Size());
            P.Kind = FMath::Max(P.Kind, int32(F.GetKind()));
            P.Rest = F.GetLean().Size() + FMath::Abs(F.GetTwist()) + F.GetShift().Size();
            return T > 2.2f;
        });
    Then([this, Peaks]
    {
        const TArray<FPeak>& P = *Peaks;
        const bool bOk = P[0].Kind == FObolonFlinch::Twitch && P[0].Lean.X < -.5 && P[1].Kind == FObolonFlinch::Stagger && P[1].Lean.X < 2 * P[0].Lean.X && P[1].Shift > 5 && P[2].Kind == FObolonFlinch::Shoulder && P[2].Twist > 3 && P[3].Lean.Y > .5 && P[3].Nod.Y > 3;
        double Rest = 0;
        for (const FPeak& X : P) Rest = FMath::Max(Rest, X.Rest);
        Check(TEXT("E. Реакции: вздрагивает, шатается, плечо, голова"), bOk && Rest < .1, FString::Printf(TEXT("наклон %.1f° и %.1f°, шаг %.0f см, плечо %.1f°, кивок вбок %.1f°, в покое %.2f"), P[0].Lean.X, P[1].Lean.X, P[1].Shift, P[2].Twist, P[3].Nod.Y, Rest));
        // Одна и та же рана при 30 и 120 кадрах.
        FObolonWound W;
        W.Lost = 24;
        W.Zone = EObolonZone::Torso;
        W.Dir = FVector(-1, 0, 0);
        FObolonFlinch A, B;
        A.Hit(W, FTransform::Identity);
        B.Hit(W, FTransform::Identity);
        for (int32 I = 0; I < 6; ++I) A.Step(1 / 30.f);
        for (int32 I = 0; I < 24; ++I) B.Step(1 / 120.f);
        FObolonFlinch Many;
        double Top = 0;
        for (int32 I = 0; I < 120; ++I) { if (I % 6 == 0) Many.Hit(W, FTransform::Identity); Many.Step(1 / 60.f); Top = FMath::Max(Top, Many.GetLean().Size()); }
        Check(TEXT("E. Реакция одна при 30 и 120 кадрах, очередь не раскачивает"), FMath::Abs(A.GetLean().X - B.GetLean().X) < .05 && Top < 25, FString::Printf(TEXT("%.2f° и %.2f°, очередь до %.1f°"), A.GetLean().X, B.GetLean().X, Top));
        Dummy->SetActorLocation(FVector(-600, 1500, Deck));
    }, [](float) { return true; });
}
