// Проверка курения (этап 7.8–7.17): закурил из кругового меню, затяжки, оружие, прицел, стрельба и перезарядка с сигаретой в
// зубах, броски без оружия и с ним, ровно один пункт урона, поверхности, смерть. Часть: -ProbePart=Smoke (Tools\MeasureJump.ps1 -City -Only Smoke).
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonGuard.h"
#include "ObolonInventory.h"
#include "ObolonMedicine.h"
#include "ObolonMount.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponWheel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"

namespace ObolonProbeSmoke
{
    struct FSmokeMem { float A = 0, B = 0; int32 N = 0, M = 0; bool bOk = false, bAll = true; FVector At = FVector::ZeroVector; FHitResult Aimed; TWeakObjectPtr<AObolonCigaretteProjectile> Butt; };
    const FName Brand(TEXT("CigKashtan")), Fire(TEXT("Lighter")), Mark(TEXT("ProbeSmoker"));
    static AObolonCharacter* Target(UWorld* W) { for (TActorIterator<AObolonCharacter> It(W); It; ++It) if (It->ActorHasTag(Mark) && !It->IsActorBeingDestroyed()) return *It; return nullptr; }
    static FString Say(const AObolonCharacter* P)
    {
        const auto* S = P->Smoking.Get();
        return FString::Printf(TEXT("%s, %s, сгорело %.1f%%"), *StaticEnum<EObolonCigaretteLocation>()->GetNameStringByValue(int64(S->GetLocation())), *StaticEnum<EObolonSmokeMove>()->GetNameStringByValue(int64(S->GetMove())), 100 * S->CigaretteBurnProgress);
    }
    static bool InTeeth(const AObolonCharacter* P) { return P->Smoking->bIsSmoking && P->Smoking->bCigaretteInMouth && !P->Smoking->bCigaretteInHand; }
    /** Насколько модель сигареты далека от губ. */
    static float ToLips(const AObolonCharacter* P) { FTransform M; return P->Smoking->GetModel() && P->Smoking->FindMouth(M) ? float(FVector::Dist(M.GetLocation(), P->Smoking->GetModel()->GetComponentLocation())) : 1000; }
    static UObolonInventory* Pack(AObolonCharacter* Who, int32 Cigarettes, bool bLighter)
    {
        UObolonInventory* Bag = AObolonPlayer::Get(Who)->Inventory;
        TArray<FGuid> Guns;
        for (const FObolonSlot& S : Bag->GetWeapons()) Guns.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : Guns) Who->Arsenal->TakeInstance(Id, Out);
        Bag->Clear();
        Who->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Backpack")))});
        if (Cigarettes) Bag->Add(Brand, Cigarettes);
        if (bLighter) Bag->Add(Fire);
        return Bag;
    }
}

void AObolonProbe::AddSmokeChecks()
{
    using namespace ObolonProbeSmoke;
    TSharedRef<FSmokeMem> Mem = MakeShared<FSmokeMem>();
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1.f) || Late(T); };
    auto Tap = [this, After](FKey K, float Hold, float Rest) { Then([this, K] { Key(K, true); }, After(Hold)); Then([this, K] { Key(K, false); }, After(Rest)); };
    // Мишень перед героем: полное здоровье, без кровотечения.
    auto Place = [this](double Far, bool bArmour)
    {
        if (AObolonCharacter* Old = Target(GetWorld())) Old->Destroy();
        FActorSpawnParameters S;
        S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Ahead = Me()->GetActorForwardVector();
        AObolonCharacter* M = GetWorld()->SpawnActor<AObolonCharacter>(Me()->GetActorLocation() + Ahead * Far, (-Ahead).Rotation(), S);
        if (!M) return;
        M->Tags.Add(ObolonProbeSmoke::Mark);
        if (bArmour) M->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Helmet"))), FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("PlateCarrier")))});
    };
    auto LookBone = [this](const TCHAR* Bone) { FTransform T; if (AObolonCharacter* M = Target(GetWorld()); M && M->GetFigure() && M->GetFigure()->FindBone(Bone, T)) Me()->LookAt(T.GetLocation()); else if (M) Check(FString::Printf(TEXT("Кость %s есть у цели"), Bone), false, TEXT("нет")); };
    /** Снова с сигаретой: без закуривания, оно проверено отдельно. */
    auto Lit = [this] { Me()->Smoking->Restore(Brand, .05f); };

    Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89); }, Ready);
    // ---- Затяжка по описанию: 1,5 с — 60 % дыма, 65 % огонька, 4 % расхода.
    Then([this]
    {
        using C = UObolonSmokingComponent;
        Check(TEXT("Затяжка 1,5 с: дым 60 %, огонёк 65 %, расход 4 %"), FMath::IsNearlyEqual(C::SmokeOf(1.5f), .6f, .01f) && FMath::IsNearlyEqual(C::GlowOf(1.5f), .65f, .01f) && FMath::IsNearlyEqual(C::BurnOf(1.5f), .04f, .001f),
            FString::Printf(TEXT("%.0f%%, %.0f%%, %.1f%%"), 100 * C::SmokeOf(1.5f), 100 * C::GlowOf(1.5f), 100 * C::BurnOf(1.5f)));
        // Нет зажигалки, надета маска.
        Pack(Me(), 5, false);
        const bool bNoFire = !Me()->Smoking->LightUp(Brand);
        UObolonInventory* Bag = Pack(Me(), 0, true);
        const bool bNoPack = !Me()->Smoking->LightUp(Brand);
        Bag->Add(Brand, 5);
        Me()->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Mask")))});
        const bool bMask = !Me()->Smoking->LightUp(Brand);
        Check(TEXT("Без зажигалки, без пачки и в маске не закурить"), bNoFire && bNoPack && bMask && Bag->Has(Brand) == 5, FString::Printf(TEXT("%d %d %d"), bNoFire, bNoPack, bMask));
        Pack(Me(), 10, true);
        for (const TCHAR* Id : {TEXT("CigObrii"), TEXT("CigTuman")}) AObolonPlayer::Get(this)->Inventory->Add(Id, 3);
        Me()->Arsenal->Give(UObolonGearLibrary::Get()->FindWeapon(TEXT("AK47")), 90);
    }, After(1.6f));
    // ---- Круговое меню: нижняя ячейка, три марки.
    Then([this] { Key(EKeys::Tab, true); }, After(.3f));
    Then([this, Mem]
    {
        auto* W = Me()->Wheel.Get();
        W->PointAt(FVector2D(0, -.9));
        const auto& List = W->GetEntries(UObolonWeaponWheelComponent::SmokeSector);
        Check(TEXT("Внизу круга — сигареты трёх марок"), W->IsOpen() && W->GetSector() == UObolonWeaponWheelComponent::SmokeSector && List.Num() == 3, FString::Printf(TEXT("сектор %d, марок %d"), W->GetSector(), List.Num()));
        for (int32 I = 0; I < 3 && W->GetPick() && W->GetPick()->Pack != Brand; ++I) W->Scroll(1);
        Check(TEXT("Колесо мыши перебирает марки"), W->GetPick() && W->GetPick()->Pack == Brand, W->GetPick() ? W->GetPick()->Pack.ToString() : TEXT("ничего"));
    }, After(.05f));
    Then([this] { Key(EKeys::Tab, false); }, After(.4f));
    Then([this] { Check(TEXT("Отпустил Tab — руки освобождаются, герой закуривает"), Me()->Smoking->IsLighting(), Say(Me())); Key(EKeys::W, true); }, After(.5f));
    Then([this, Mem]
    {
        Mem->A = Me()->GetVelocity().Size2D();
        Check(TEXT("Закуривая, идёт медленно, но идёт"), Mem->A > 80 && Mem->A < Me()->WalkSpeed * .7f, FString::Printf(TEXT("%.0f см/с"), Mem->A));
        Key(EKeys::W, false);
    }, [this](float T) { return Me()->Smoking->GetLocation() == EObolonCigaretteLocation::InRightHand || T > 4; });
    Then([this]
    {
        const int32 N = AObolonPlayer::Get(this)->Inventory->Has(Brand);
        Check(TEXT("Сигарета вынута из пачки: одна"), N == 9 && Me()->Smoking->bCigaretteAlreadyConsumed && !Me()->Smoking->bIsSmoking, FString::Printf(TEXT("осталось %d, %s"), N, *Say(Me())));
        // Помешали до огня: вернулась в пачку.
        Key(EKeys::LeftMouseButton, true);
    }, After(.1f));
    Then([this]
    {
        Key(EKeys::LeftMouseButton, false);
        Check(TEXT("Помешали прикурить — сигарета вернулась в пачку"), AObolonPlayer::Get(this)->Inventory->Has(Brand) == 10 && !Me()->Smoking->HasCigarette() && !Me()->Smoking->IsLighting(), Say(Me()));
    }, After(1.4f));
    Then([this] { Me()->Smoking->LightUp(Brand); }, [this](float T) { return (Me()->Smoking->bIsSmoking && !Me()->Smoking->IsLighting() && Me()->Arsenal->GetEquipLeft() <= 0) || T > 8; });
    Then([this] {}, After(.4f));
    Then([this]
    {
        Check(TEXT("Закурил: автомат снова в руках, сигарета в зубах"), InTeeth(Me()) && Me()->Arsenal->IsGun() && AObolonPlayer::Get(this)->Inventory->Has(Brand) == 9, Say(Me()));
        Check(TEXT("Фильтр у губ"), ToLips(Me()) < 2, FString::Printf(TEXT("%.1f см"), ToLips(Me())));
        Me()->Arsenal->Equip(INDEX_NONE);
    }, After(3.2f));
    // ---- Без оружия: между пальцев; рука, зубы, движение.
    Then([this]
    {
        const auto* F = Me()->GetFigure();
        const double Off = Me()->Smoking->GetModel() ? FVector::Dist(Me()->Smoking->GetModel()->GetComponentLocation(), F->GetPalm(1).GetLocation()) : 1000;
        Check(TEXT("Руки свободны — сигарета между пальцев"), Me()->Smoking->GetLocation() == EObolonCigaretteLocation::InRightHand && Off < 16, FString::Printf(TEXT("%s, от ладони %.0f см"), *Say(Me()), Off));
        Key(EKeys::LeftAlt, true);
        Key(EKeys::W, true);
    }, After(1.2f));
    Then([this]
    {
        Check(TEXT("Шагом — в руке"), Me()->Smoking->bCigaretteInHand && Me()->GetVelocity().Size2D() > 120, FString::Printf(TEXT("%.0f см/с, %s"), Me()->GetVelocity().Size2D(), *Say(Me())));
        Key(EKeys::LeftAlt, false);
        Key(EKeys::LeftShift, true);
    }, After(1.2f));
    Then([this]
    {
        Check(TEXT("Спринт: в зубах, курит дальше"), InTeeth(Me()) && Me()->IsSprinting(), FString::Printf(TEXT("%.0f см/с, %s"), Me()->GetVelocity().Size2D(), *Say(Me())));
        Key(EKeys::SpaceBar, true);
    }, After(.35f));
    Then([this] { Key(EKeys::SpaceBar, false); Check(TEXT("Прыжок: в зубах, курит дальше"), InTeeth(Me()), Say(Me())); }, After(.9f));
    Then([this] { ReleaseAll(); }, After(.6f));
    Then([this] { Key(EKeys::C, true); }, After(.9f)); // присед держат
    Then([this] { Check(TEXT("Присед курить не мешает"), Me()->bIsCrouched && Me()->Smoking->bIsSmoking, Say(Me())); Key(EKeys::C, false); }, After(2.4f));
    // ---- Затяжка клавишей: рука идёт к губам сама.
    Then([this, Mem] { Mem->A = Me()->Smoking->CigaretteBurnProgress; Mem->N = Me()->Smoking->GetPuffs(); Key(EKeys::X, true); }, [this](float T) { return Me()->Smoking->bIsTakingPuff || T > 1; });
    Then([this, Mem] { Mem->B = Me()->Smoking->CigaretteBurnProgress; }, After(1.5f));
    Then([this, Mem]
    {
        const auto* S = Me()->Smoking.Get();
        Check(TEXT("Держит X — затягивается, огонёк ярче"), S->bIsTakingPuff && S->GetGlow() > .55f && ToLips(Me()) < 4.5f, FString::Printf(TEXT("%.1f с, огонёк %.0f%%, от губ %.1f см"), S->PuffDuration, 100 * S->GetGlow(), ToLips(Me())));
        const float Spent = S->CigaretteBurnProgress - Mem->B;
        Check(TEXT("Затяжка жжёт быстрее"), Spent > .038f && Spent < .056f, FString::Printf(TEXT("%.1f%% за 1,5 с"), 100 * Spent));
        Key(EKeys::X, false);
    }, After(.35f));
    Then([this, Mem] { Check(TEXT("Отпустил X — выдох"), Me()->Smoking->bIsExhaling && !Me()->Smoking->bIsTakingPuff && Me()->Smoking->GetPuffs() == Mem->N + 1, Say(Me())); }, After(1.8f));
    // ---- Оружие: рука сначала отдаёт сигарету губам.
    Then([this, Mem] { Mem->bOk = Me()->Smoking->bCigaretteInHand; Key(EKeys::One, true); }, After(.12f));
    Then([this, Mem]
    {
        Key(EKeys::One, false);
        const auto* S = Me()->Smoking.Get();
        Check(TEXT("Берёт оружие: сначала сигарета к губам"), Mem->bOk && Me()->Arsenal->GetEquipLeft() > 0 && (S->GetMove() == EObolonSmokeMove::HandToMouth || S->bCigaretteInMouth), Say(Me()));
    }, [this](float T) { return (Me()->Arsenal->GetEquipLeft() <= 0 && T > .3f) || T > 4; });
    Then([this] { Check(TEXT("Автомат в руках, сигарета в зубах"), InTeeth(Me()) && Me()->Arsenal->IsGun(), Say(Me())); Key(EKeys::RightMouseButton, true); }, After(.5f));
    // ---- Прицел, огонь, затяжка и перезарядка одновременно.
    Then([this, Mem] { Mem->N = Me()->Arsenal->GetAmmo(); Key(EKeys::LeftMouseButton, true); Key(EKeys::X, true); }, After(.5f));
    Then([this, Mem]
    {
        const bool bAll = Me()->Arsenal->IsAiming() && Me()->Arsenal->IsTriggerDown() && Me()->Smoking->bIsTakingPuff && InTeeth(Me());
        Check(TEXT("Целится, стреляет и затягивается сразу"), bAll && Me()->Arsenal->GetAmmo() < Mem->N, FString::Printf(TEXT("патронов %d из %d, %s"), Me()->Arsenal->GetAmmo(), Mem->N, *Say(Me())));
        ReleaseAll();
    }, After(.6f));
    Then([this] { Key(EKeys::R, true); }, After(.15f));
    Then([this, Mem] { Key(EKeys::R, false); Mem->bOk = Me()->Arsenal->IsReloading(); Me()->Smoking->StartPuff(); }, After(.6f));
    Then([this, Mem] { Mem->bOk &= Me()->Smoking->bIsTakingPuff && Me()->Arsenal->IsReloading(); Me()->Smoking->EndPuff(); }, [this](float T) { return (!Me()->Arsenal->IsReloading() && T > .4f) || T > 6; });
    Then([this, Mem] { Check(TEXT("Перезаряжает с сигаретой в зубах и может затянуться"), Mem->bOk && InTeeth(Me()) && Me()->Arsenal->GetAmmo() >= Mem->N, FString::Printf(TEXT("патронов %d, %s"), Me()->Arsenal->GetAmmo(), *Say(Me()))); }, Now);
    Then([this] { Me()->Stats->Refill(); Me()->Stats->Damage(12); }, After(.4f));
    Then([this] { Check(TEXT("Обычный удар курить не мешает"), InTeeth(Me()) && Me()->Stats->GetHealth() < 95, Say(Me())); Key(EKeys::H, true); }, After(.15f));
    Then([this] { Key(EKeys::H, false); Check(TEXT("H лечит и с сигаретой, V занята броском"), Me()->Smoking->bIsSmoking && AObolonPlayer::Get(this)->Inventory->Has(TEXT("Bandage")) == 0, Say(Me())); Me()->Stats->Refill(); }, After(.3f));
    // ---- Бросок с автоматом: ровно один пункт, оружие в руке.
    Then([this, Place] { Place(230, false); }, After(1.f));
    Then([this, LookBone, Mem] { LookBone(TEXT("spine_03")); Mem->N = Me()->Smoking->GetThrows(); Mem->M = Me()->Arsenal->GetAmmo(); }, After(.4f));
    Then([this] { Key(EKeys::V, true); }, After(.1f));
    Then([this, Mem]
    {
        // Огонь, нажатый во время броска двуручным, бросок отменяет.
        Key(EKeys::LeftMouseButton, true);
        Mem->bOk = Me()->Smoking->bIsThrowingCigarette;
    }, After(.06f));
    Then([this, Mem] { Mem->bOk &= !Me()->Smoking->bIsThrowingCigarette && Me()->Smoking->HasCigarette(); }, After(.5f));
    Then([this, Mem]
    {
        Check(TEXT("Огонь до отпускания отменяет бросок: сигарета в зубах, автомат стреляет"), Mem->bOk && InTeeth(Me()) && Me()->Arsenal->GetAmmo() < Mem->M && Me()->Smoking->GetThrows() == Mem->N, FString::Printf(TEXT("патронов %d из %d, %s"), Me()->Arsenal->GetAmmo(), Mem->M, *Say(Me())));
        ReleaseAll();
        if (AObolonCharacter* M = Target(GetWorld())) M->Destroy();
    }, After(.6f));
    Then([this, Place] { Place(230, false); }, After(.9f));
    Then([this, LookBone, Mem] { LookBone(TEXT("spine_03")); Mem->M = Me()->Arsenal->GetAmmo(); }, After(.4f));
    Then([this] { Key(EKeys::V, true); }, After(.08f));
    Then([this] { Key(EKeys::V, false); }, [this, Mem](float T) { Mem->bAll &= Me()->Arsenal->IsGun(); return T > 1.5f; });
    Then([this, Mem]
    {
        const AObolonCharacter* M = Target(GetWorld());
        const auto* C = Me()->Smoking->GetLast();
        const float Lost = M ? M->Stats->MaxHealth - M->Stats->GetHealth() : -1;
        Check(TEXT("Бросок с автоматом: враг теряет ровно 1 HP"), M && FMath::IsNearlyEqual(Lost, 1.f, .001f) && C && C->GetStruck() == M, FString::Printf(TEXT("−%.3f, %s"), Lost, *Say(Me())));
        Check(TEXT("Автомат всё это время в руке, сигареты больше нет"), Mem->bAll && !Me()->Smoking->bIsSmoking && !Me()->Smoking->HasCigarette(), Say(Me()));
        if (M) Mem->A = M->Stats->GetHealth();
    }, After(1.5f));
    Then([this, Mem] { const AObolonCharacter* M = Target(GetWorld()); Check(TEXT("Упавшая больше никого не ранит"), M && M->Stats->GetHealth() == Mem->A && Me()->Stats->GetHealth() == Me()->Stats->MaxHealth, TEXT("да")); }, Now);
    // ---- В голову, в шлем и броню — тоже 1.
    Then([this, Place, Lit] { Place(230, true); Lit(); }, After(.9f));
    Then([this, LookBone, Mem] { LookBone(TEXT("head")); Mem->A = 0; if (const AObolonCharacter* M = Target(GetWorld())) for (const auto& G : M->Equipment->GetItems()) Mem->A += G.Durability; }, After(.4f));
    Tap(EKeys::V, .08f, 1.4f);
    Then([this, Mem]
    {
        const AObolonCharacter* M = Target(GetWorld());
        const auto* C = Me()->Smoking->GetLast();
        const float Lost = M ? M->Stats->MaxHealth - M->Stats->GetHealth() : -1;
        float Gear = 0;
        if (M) for (const auto& G : M->Equipment->GetItems()) Gear += G.Durability;
        Check(TEXT("В голову, шлем и бронежилет: всё равно 1 HP, броня цела"), M && C && C->GetStruck() == M && FMath::IsNearlyEqual(Lost, 1.f, .001f) && Gear == Mem->A, FString::Printf(TEXT("−%.3f, прочность %.0f из %.0f"), Lost, Gear, Mem->A));
    }, Now);
    // ---- С пистолетом: свободная рука; добивает противника с одним пунктом.
    Then([this, Place, Lit]
    {
        Me()->Arsenal->Give(UObolonGearLibrary::Get()->FindWeapon(TEXT("Beretta")), 30);
        Place(230, false);
        Lit();
    }, After(1.8f));
    Then([this, LookBone, Mem]
    {
        if (AObolonCharacter* M = Target(GetWorld())) M->Stats->Damage(M->Stats->GetHealth() - 1);
        LookBone(TEXT("spine_03"));
        Mem->bOk = Me()->Arsenal->GetWeapon() && Me()->Arsenal->GetWeapon()->WeaponCategory == EObolonWeaponCategory::Pistol;
        Mem->M = Me()->Arsenal->GetAmmo();
    }, After(.4f));
    Then([this] { Key(EKeys::V, true); }, After(.08f));
    Then([this, Mem] { Key(EKeys::V, false); Mem->bOk &= !Me()->Smoking->HoldsFire(); }, After(1.4f));
    Then([this, Mem] { const AObolonCharacter* M = Target(GetWorld()); Check(TEXT("С пистолетом: добил противника с 1 HP, пистолет стрелять не переставал"), Mem->bOk && M && M->Stats->IsDead(), FString::Printf(TEXT("осталось %.1f"), M ? M->Stats->GetHealth() : -1)); if (AObolonCharacter* Gone = Target(GetWorld())) Gone->Destroy(); Me()->Arsenal->Equip(INDEX_NONE); }, After(1.f));
    // ---- Без оружия: короткий щелчок, 2–3 метра.
    Then([this, Lit] { Lit(); Me()->GetController()->SetControlRotation(FRotator(-3, Me()->GetActorRotation().Yaw, 0)); }, After(2.6f));
    Then([this, Mem] { Mem->bOk = Me()->Smoking->bCigaretteInHand; Mem->At = Me()->GetFeet(); }, Now);
    Tap(EKeys::V, .08f, 2.8f);
    Then([this, Mem]
    {
        const auto* C = Me()->Smoking->GetLast();
        const double Far = C ? FVector::Dist2D(C->GetFirst(), Mem->At) : 0;
        Check(TEXT("Быстрый бросок из руки: 2–3 метра"), Mem->bOk && C && Far > 180 && Far < 330, FString::Printf(TEXT("упала в %.0f см, лежит в %.0f"), Far, C ? FVector::Dist2D(C->GetActorLocation(), Mem->At) : 0));
        Check(TEXT("Лежит и тлеет, пролежит 30–60 секунд"), C && C->IsResting() && C->bIsBurning && C->GetLife() >= 30 && C->GetLife() <= 60 && Me()->Smoking->GetLocation() == EObolonCigaretteLocation::OnGround, C ? FString::Printf(TEXT("%.0f с, %s"), C->GetLife(), *Say(Me())) : TEXT("нет"));
        Mem->Butt = Me()->Smoking->GetLast();
    }, Now);
    // ---- Прицельный: дуга и отметка, не дальше шести метров, падает где показано.
    Then([this, Lit] { Lit(); Me()->GetController()->SetControlRotation(FRotator(2, Me()->GetActorRotation().Yaw, 0)); }, After(2.4f));
    Then([this, Mem] { Mem->At = Me()->GetFeet(); Key(EKeys::V, true); }, After(.9f));
    Then([this, Mem]
    {
        const auto* S = Me()->Smoking.Get();
        Mem->Aimed = S->GetTarget();
        const double Far = FVector::Dist2D(Mem->Aimed.ImpactPoint, Mem->At);
        Check(TEXT("Держит V: дуга и место падения, не дальше 6 м"), S->bIsAimingCigaretteThrow && S->GetPath().Num() > 6 && Mem->Aimed.bBlockingHit && Far > 420 && Far < 660, FString::Printf(TEXT("точек %d, %.0f см"), S->GetPath().Num(), Far));
        Key(EKeys::V, false);
    }, After(3.f));
    Then([this, Mem]
    {
        const auto* C = Me()->Smoking->GetLast();
        const double Miss = C ? FVector::Dist(C->GetFirst(), Mem->Aimed.ImpactPoint) : 1000;
        Check(TEXT("Прицельный бросок падает туда, где отметка"), C && Miss < 12, FString::Printf(TEXT("мимо на %.0f см"), Miss));
        const double Far = C ? FVector::Dist2D(C->GetActorLocation(), C->GetStart()) : 0;
        Check(TEXT("Дальше шести метров от руки не улетает"), C && Far < 615, FString::Printf(TEXT("лежит в %.0f см"), Far));
    }, Now);
    // ---- Под ноги: самого себя не ранит.
    Then([this, Lit] { Lit(); Me()->GetController()->SetControlRotation(FRotator(-75, Me()->GetActorRotation().Yaw, 0)); }, After(2.4f));
    Tap(EKeys::V, .08f, 1.6f);
    Then([this] { Check(TEXT("Бросок под ноги: себя не ранит"), Me()->Stats->GetHealth() == Me()->Stats->MaxHealth && Me()->Smoking->GetLast(), FString::Printf(TEXT("%.0f HP"), Me()->Stats->GetHealth())); Me()->GetController()->SetControlRotation(FRotator(0, Me()->GetActorRotation().Yaw, 0)); }, Now);
    // ---- Поверхности.
    Then([this]
    {
        const auto& Set = UObolonCigaretteThrowSettings::Get();
        using S = EObolonSurface;
        const bool bOk = Set.Damage == 1 && Set.MaxThrowDistance == 600 && Set.Of(S::Asphalt).Bounce > Set.Of(S::Metal).Bounce && Set.Of(S::Ground).Bounce < .1f && Set.Of(S::Ground).Ash > Set.Of(S::Asphalt).Ash && Set.Of(S::Water).Smoulder == 0 && Set.Snow.Smoulder < 2;
        Check(TEXT("Настройки броска из DA_CigaretteThrowSettings"), bOk && !Set.HasAnyFlags(RF_ClassDefaultObject), Set.GetPathName());
        Check(TEXT("BP_CigaretteProjectile и дым на месте"), Set.Projectile.LoadSynchronous() && Set.Smoke.LoadSynchronous(), TEXT("да"));
        // Плитка «воды» и стена рядом с героем: сигарета падает на неё сверху.
        auto Slab = [this](const TCHAR* Mesh, const TCHAR* Material, const FVector& At, const FVector& Scale)
        {
            AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
            A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
            A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
            if (Material) A->GetStaticMeshComponent()->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Material));
            A->SetActorScale3D(Scale);
            Walls.Add(A);
        };
        const FVector Side = Me()->GetFeet() + Me()->GetActorRightVector() * 160;
        Slab(TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Game/CityMaterials/M_River.M_River"), Side + FVector(0, 0, 40), FVector(.8, .8, .2));
        Slab(TEXT("/Game/Obolon/Interiors/Locations/Pryrichna19/SM_Pryrichna19_Ashtray.SM_Pryrichna19_Ashtray"), nullptr, Side + Me()->GetActorForwardVector() * 160 + FVector(0, 0, 2), FVector(1));
    }, After(.3f));
    Then([this, Mem]
    {
        const FVector Side = Me()->GetFeet() + Me()->GetActorRightVector() * 160;
        Mem->Butt = AObolonCigaretteProjectile::Launch(Me(), FTransform(Side + FVector(0, 0, 120)), FVector(0, 0, -50), .3f, true);
    }, After(1.2f));
    Then([this, Mem]
    {
        const auto* C = Mem->Butt.Get();
        Check(TEXT("Вода гасит сразу"), C && C->GetSurface() == EObolonSurface::Water && !C->bIsBurning && C->Location == EObolonCigaretteLocation::Extinguished, C ? FString::Printf(TEXT("поверхность %d, горит %d"), int32(C->GetSurface()), C->bIsBurning) : TEXT("нет"));
        const FVector Side = Me()->GetFeet() + Me()->GetActorRightVector() * 160 + Me()->GetActorForwardVector() * 160;
        Mem->Butt = AObolonCigaretteProjectile::Launch(Me(), FTransform(Side + FVector(0, 0, 90)), FVector(0, 0, -50), .3f, true);
    }, After(1.2f));
    Then([this, Mem]
    {
        const auto* C = Mem->Butt.Get();
        const FVector Side = Me()->GetFeet() + Me()->GetActorRightVector() * 160 + Me()->GetActorForwardVector() * 160;
        Check(TEXT("В пепельнице и остаётся"), C && C->IsInside() && C->IsResting() && FVector::Dist2D(C->GetActorLocation(), Side) < 9, C ? FString::Printf(TEXT("в %.0f см от середины"), FVector::Dist2D(C->GetActorLocation(), Side)) : TEXT("нет"));
        for (AActor* W : Walls) if (W) W->Destroy();
        Walls.Reset();
    }, Now);
    // ---- Стекло, металл, асфальт: каждая плитка узнаётся, сигарета отскакивает и тлеет дальше.
    static const TPair<const TCHAR*, EObolonSurface> Tiles[] = {{TEXT("/Game/CityMaterials/M_Glass.M_Glass"), EObolonSurface::Glass}, {TEXT("/Game/CityMaterials/MI_Church_Metal.MI_Church_Metal"), EObolonSurface::Metal}, {TEXT("/Game/CityMaterials/M_Asphalt.M_Asphalt"), EObolonSurface::Asphalt}};
    for (const auto& Tile : Tiles)
    {
        Then([this, Mem, Tile]
        {
            const FVector Side = Me()->GetFeet() + Me()->GetActorRightVector() * 160;
            AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Side + FVector(0, 0, 40), FRotator::ZeroRotator);
            A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
            A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
            A->GetStaticMeshComponent()->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Tile.Key));
            A->SetActorScale3D(FVector(1.2, 1.2, .2));
            Walls.Add(A);
        }, After(.15f));
        Then([this, Mem] { Mem->Butt = AObolonCigaretteProjectile::Launch(Me(), FTransform(Me()->GetFeet() + Me()->GetActorRightVector() * 160 + FVector(0, 0, 130)), FVector(0, 0, -50), .3f, true); }, After(1.f));
        Then([this, Mem, Tile]
        {
            const auto* C = Mem->Butt.Get();
            Check(FString::Printf(TEXT("Поверхность %d: узнана, тлеет дальше"), int32(Tile.Value)), C && C->GetSurface() == Tile.Value && C->bIsBurning && C->IsResting(), C ? FString::Printf(TEXT("поверхность %d, горит %d, лежит %d"), int32(C->GetSurface()), C->bIsBurning, C->IsResting()) : TEXT("нет"));
            for (AActor* W : Walls) if (W) W->Destroy();
            Walls.Reset();
        }, Now);
    }
    // ---- Потушить из меню, сгорает сама, окурков не больше предела.
    Then([this, Lit] { Lit(); }, After(.3f));
    Then([this] { Key(EKeys::Tab, true); }, After(.3f));
    Then([this]
    {
        auto* W = Me()->Wheel.Get();
        W->PointAt(FVector2D(0, -.9));
        Check(TEXT("Горит — в меню «Потушить»"), W->GetPick() && W->GetPick()->bPutOut, TEXT("да"));
        Key(EKeys::Tab, false);
    }, After(1.8f));
    Then([this, Lit] { Check(TEXT("Потушил из меню"), !Me()->Smoking->bIsSmoking && Me()->Smoking->GetLast() && !Me()->Smoking->GetLast()->bIsBurning, Say(Me())); Lit(); Me()->Smoking->CigaretteBurnProgress = .995f; }, After(3.f));
    Then([this]
    {
        Check(TEXT("Догорела до фильтра — выпала окурком"), !Me()->Smoking->bIsSmoking && Me()->Smoking->GetLast(), Say(Me()));
        for (int32 I = 0; I < 24; ++I) AObolonCigaretteProjectile::Launch(Me(), FTransform(Me()->GetActorLocation() + FVector(0, 0, 60)), FVector(I * 9 - 100, 100, 100), .7f, false);
        int32 N = 0;
        for (TActorIterator<AObolonCigaretteProjectile> It(GetWorld()); It; ++It) N += !It->IsActorBeingDestroyed();
        Check(TEXT("Окурков не больше предела"), N <= UObolonCigaretteThrowSettings::Get().MaxButts, FString::FromInt(N));
    }, Now);
    // ---- Урна: внутри и гаснет.
    Then([this, Mem]
    {
        for (TActorIterator<AObolonCigaretteProjectile> It(GetWorld()); It; ++It) It->Destroy();
        AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Me()->GetFeet() + Me()->GetActorRightVector() * 170, FRotator::ZeroRotator);
        A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Obolon/Props/Street/SM_Street_Bin_A.SM_Street_Bin_A")));
        Walls.Add(A);
        Mem->At = A->GetActorLocation() + FVector(0, 0, 190);
    }, After(.3f));
    Then([this, Mem] { Mem->Butt = AObolonCigaretteProjectile::Launch(Me(), FTransform(Mem->At), FVector(0, 0, -40), .3f, true); }, After(1.4f));
    Then([this, Mem]
    {
        const auto* C = Mem->Butt.Get();
        Check(TEXT("В урне: внутри, погасла, снаружи не видна"), C && C->IsInside() && !C->bIsBurning && C->IsHidden(), C ? FString::Printf(TEXT("внутри %d, горит %d"), C->IsInside(), C->bIsBurning) : TEXT("нет"));
        for (AActor* W : Walls) if (W) W->Destroy();
        Walls.Reset();
    }, Now);
    // ---- Спиной к стене: прислоняется, стронулся — отходит.
    Then([this, Lit]
    {
        AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Me()->GetActorLocation() - Me()->GetActorForwardVector() * 60, Me()->GetActorRotation());
        A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        A->SetActorScale3D(FVector(.3, 3, 4));
        Walls.Add(A);
        Me()->Arsenal->Equip(INDEX_NONE);
        Lit();
    }, After(5.5f));
    Then([this] { Check(TEXT("Спиной к стене — прислоняется и курит"), Me()->Smoking->GetWall() > .95f, FString::Printf(TEXT("%.2f"), Me()->Smoking->GetWall())); Key(EKeys::W, true); }, After(1.f));
    Then([this]
    {
        Check(TEXT("Пошёл — от стены отошёл"), Me()->Smoking->GetWall() <= 0 && Me()->GetVelocity().Size2D() > 100, FString::Printf(TEXT("%.2f"), Me()->Smoking->GetWall()));
        ReleaseAll();
        for (AActor* W : Walls) if (W) W->Destroy();
        Walls.Reset();
        Me()->Smoking->Restore(NAME_None, 0);
    }, After(.8f));
    // ---- Сохранение: зажжённая горит дальше, вынутая, но не зажжённая возвращается в пачку.
    Then([this, Mem] { Mem->N = AObolonPlayer::Get(this)->Inventory->Has(Brand); Me()->Smoking->LightUp(Brand); }, [this](float T) { return Me()->Smoking->bCigaretteAlreadyConsumed || T > 5; });
    Tap(EKeys::F6, .1f, .3f);
    Tap(EKeys::F7, .1f, 1.5f);
    Then([] {}, Ready);
    Then([this, Mem, Lit]
    {
        const int32 N = AObolonPlayer::Get(this)->Inventory->Has(Brand);
        Check(TEXT("Сохранился, не успев прикурить: сигарета снова в пачке"), N == Mem->N && !Me()->Smoking->HasCigarette(), FString::Printf(TEXT("%d из %d"), N, Mem->N));
        Lit();
        Me()->Smoking->CigaretteBurnProgress = .4f;
    }, After(.4f));
    Tap(EKeys::F6, .1f, .3f);
    Then([this] { Me()->Smoking->DropCigarette(); }, After(.4f));
    Tap(EKeys::F7, .1f, 1.5f);
    Then([] {}, Ready);
    Then([this]
    {
        int32 N = 0;
        for (TActorIterator<AObolonCigaretteProjectile> It(GetWorld()); It; ++It) N += !It->IsActorBeingDestroyed();
        const float Burnt = Me()->Smoking->CigaretteBurnProgress;
        Check(TEXT("Сохранение: сигарета горит с того же места, лишней на земле нет"), Me()->Smoking->bIsSmoking && Burnt > .39f && Burnt < .46f && !N, FString::Printf(TEXT("сгорело %.0f%%, на земле %d"), 100 * Burnt, N));
    }, Now);
    // ---- Настоящая охрана: ровно один пункт и тревога.
    Then([this] { City->SetHours(12); City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0); }, Ready);
    Then([] {}, [this](float T) { int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) N += It->IsAwake(); return (N >= 5 && T > 1) || Late(T); });
    Then([] {}, [this, Went = MakeShared<TSet<FName>>()](float T)
    {
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It)
            if (It->GetVelocity().Size2D() > 30) Went->Add(It->GetId());
            else if (Went->Contains(It->GetId()) && It->GetVelocity().Size2D() < 3) return true;
        return T > 25;
    });
    Then([this, Lit, Mem]
    {
        // Только что остановившийся: по идущему быстрый бросок может и промахнуться.
        AObolonGuard* Near = nullptr;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (!It->IsDead() && It->GetVelocity().Size2D() < 3 && (!Near || FVector::Dist(It->GetActorLocation(), Me()->GetActorLocation()) < FVector::Dist(Near->GetActorLocation(), Me()->GetActorLocation()))) Near = *It;
        if (!Near) return;
        Mem->bOk = false;
        Near->Tags.AddUnique(ObolonProbeSmoke::Mark);
        Near->Stats->Refill();
        Mem->A = Near->Stats->GetHealth();
        // Сзади на расстоянии броска, а если там забор или бочка — сбоку: где свободно и охранник виден.
        const FVector To = Near->GetActorLocation();
        FCollisionQueryParams Q(TEXT("ObolonProbe"), false, Me());
        Q.AddIgnoredActor(Near);
        for (const float Turn : {180.f, 155.f, -155.f, 130.f, -130.f, 105.f, -105.f})
        {
            const FVector At = To + FRotator(0, Near->GetActorRotation().Yaw + Turn, 0).Vector() * 230 + FVector(0, 0, 12);
            if (GetWorld()->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(38, 88), Q)) continue;
            FHitResult Hit;
            if (GetWorld()->SweepSingleByChannel(Hit, At + FVector(0, 0, 40), To + FVector(0, 0, 40), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(12), Q)) continue;
            Me()->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
            Mem->bOk = true;
            break;
        }
        Lit();
    }, After(.25f));
    Then([this, LookBone] { LookBone(TEXT("spine_03")); Key(EKeys::V, true); }, After(.08f));
    Then([this, LookBone] { LookBone(TEXT("spine_03")); Key(EKeys::V, false); }, [this, LookBone](float T) { if (Me()->Smoking->HasCigarette()) LookBone(TEXT("spine_03")); return (Me()->Smoking->GetLast() && Me()->Smoking->GetLast()->GetStruck()) || T > 2; });
    // Для разбора промаха: где кто стоит и куда улетело, относительно героя.
    auto Where = [this]
    {
        const AObolonCharacter* M = Target(GetWorld());
        const auto* C = Me()->Smoking->GetLast();
        const FVector O = Me()->GetActorLocation();
        auto Off = [&](const FVector& P) { return FString::Printf(TEXT("%.0f см курс %.0f выше %.0f"), FVector::Dist2D(P, O), (P - O).Rotation().Yaw, P.Z - O.Z); };
        return FString::Printf(TEXT("враг %s, скорость %.0f; взгляд %.0f; старт %s; упала %s; шёл бросок %d, задето %s"), M ? *Off(M->GetActorLocation()) : TEXT("нет"), M ? M->GetVelocity().Size2D() : 0, Me()->GetControlRotation().Yaw,
            C ? *Off(C->GetStart()) : TEXT("нет"), C ? *Off(C->GetFirst()) : TEXT("нет"), Me()->Smoking->GetThrows(), C && C->GetStruck() ? *C->GetStruck()->GetName() : TEXT("никого"));
    };
    Then([this, Mem, Where]
    {
        const AObolonCharacter* M = Target(GetWorld());
        const float Lost = M ? Mem->A - M->Stats->GetHealth() : -1;
        Check(TEXT("Охранник: теряет ровно 1 HP и вздрагивает"), M && FMath::IsNearlyEqual(Lost, 1.f, .001f), FString::Printf(TEXT("−%.3f, место %d, %s"), Lost, Mem->bOk, *Where()));
        Mem->B = M ? float(M->Combat->GetFlinch().Size()) : 0;
    }, After(.05f));
    Then([this, Mem] { const AObolonCharacter* M = Target(GetWorld()); Check(TEXT("Короткая реакция на попадание"), M && M->Combat->GetFlinch().Size() > .02, M ? FString::Printf(TEXT("%.2f"), M->Combat->GetFlinch().Size()) : TEXT("нет")); }, After(1.2f));
    Then([this]
    {
        const auto* G = Cast<AObolonGuard>(Target(GetWorld()));
        Check(TEXT("Охранник настороже"), G && G->GetBrain() && G->GetBrain()->GetMode() != EObolonGuardMode::Patrol, G && G->GetBrain() ? FString::FromInt(int32(G->GetBrain()->GetMode())) : TEXT("нет"));
        Me()->Stats->Refill();
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (!It->IsDead()) It->Recall();
        City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89);
    }, Ready);
    // ---- Смерть.
    Then([this, Lit, Mem] { Lit(); }, After(.5f));
    Then([this] { Me()->Stats->Damage(1000); }, After(1.4f));
    Then([this]
    {
        const AObolonCharacter* P = Me();
        Check(TEXT("Смерть: сигарета выпала"), P && !P->Smoking->bIsSmoking && P->Smoking->GetLast() && P->Smoking->GetLast()->GetDealt() == 0, P ? Say(P) : TEXT("нет"));
        for (TActorIterator<AObolonCigaretteProjectile> It(GetWorld()); It; ++It) It->Destroy();
    }, [this](float T) { return (UObolonCheckpointSubsystem::Get(this)->IsWaiting() && T > 1.6f) || T > 6; });
    Then([this] { Key(EKeys::R, true); }, After(.15f));
    Then([this] { Key(EKeys::R, false); }, Ready);
    Then([this] { Check(TEXT("После смерти герой не курит и может закурить снова"), Me() && !Me()->Stats->IsDead() && !Me()->Smoking->HasCigarette(), Me() ? Say(Me()) : TEXT("нет")); }, Now);
}
