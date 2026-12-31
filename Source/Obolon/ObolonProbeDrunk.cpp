// Проверка опьянения: глоток, стадии вверх и вниз, «Ривок», кадр и прицел, сохранение, лошадь и самокат, падение в бою, отключка дома и на улице.
// Часть: -ProbePart=Drunk (Tools\MeasureJump.ps1 -City -Only Drunk).
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonDrunk.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonGuide.h"
#include "ObolonHome.h"
#include "ObolonHorse.h"
#include "ObolonHorseMind.h"
#include "ObolonInventory.h"
#include "ObolonMedicine.h"
#include "ObolonMenu.h"
#include "ObolonMountComponent.h"
#include "ObolonRider.h"
#include "ObolonScooter.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWays.h"
#include "ObolonWeapon.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonProbeDrunk
{
    const TCHAR* const Slot = TEXT("ObolonTestDrunk");
    struct FMem { float A = 0, B = 0, C = 0, Most = 0; int32 N = 0; bool bOk = false; FVector At = FVector::ZeroVector, Way = FVector::ZeroVector; FString Text; TWeakObjectPtr<AActor> Ride; FVector2D Post = FVector2D::ZeroVector; TMap<FName, int32> Bag; };
    static UObolonInventory* Fill(AObolonCharacter* Who)
    {
        UObolonInventory* Bag = AObolonPlayer::Get(Who)->Inventory;
        TArray<FGuid> Guns;
        for (const FObolonSlot& S : Bag->GetWeapons()) Guns.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : Guns) Who->Arsenal->TakeInstance(Id, Out);
        Bag->Clear();
        Who->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Backpack")))});
        Bag->AddWeapon(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("AK47")), 90));
        for (const auto& P : TMap<FName, int32>{{TEXT("Coupon"), 90}, {TEXT("KeyHome"), 1}, {TEXT("KeyWarehouse"), 1}, {TEXT("Beer"), 2}, {TEXT("Ryvok"), 1}, {TEXT("Water"), 1}, {TEXT("Bandage"), 2}}) Bag->Add(P.Key, P.Value);
        Who->Arsenal->EquipSpecial(nullptr);
        return Bag;
    }
    static TMap<FName, int32> Tally(const UObolonInventory* Bag) { TMap<FName, int32> N; for (const FObolonStack& S : Bag->GetStacks()) N.FindOrAdd(S.ItemID) += S.Count; return N; }
    static void Arm(AObolonCharacter* Who) { for (const FObolonSlot& S : AObolonPlayer::Get(Who)->Inventory->GetWeapons()) { Who->Arsenal->EquipInstance(S.Item.InstanceID); return; } }
    static void Alarm(const AActor* Who, bool bOn) { if (auto* All = Who->GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) { if (bOn) All->Report(Who, 100, EObolonAlert::Alarmed); else All->Forget(Who); } }
}

void AObolonProbe::AddDrunkChecks()
{
    using namespace ObolonProbeDrunk;
    const TSharedRef<FMem> Mem = MakeShared<FMem>();
    auto Now = [](float) { return true; };
    auto Drunk = [this] { return Me()->Drunk.Get(); };
    auto To = [Drunk](float Level) { Drunk()->Sleep(); if (Level > 0) Drunk()->Drink(Level); };
    auto Put = [this](double X)
    {
        ReleaseAll();
        Me()->GetCharacterMovement()->StopMovementImmediately();
        Me()->SetActorLocation(Track(X, 0, 1), false, nullptr, ETeleportType::TeleportPhysics);
        PC->SetControlRotation(FRotator(0, -89, 0));
        Me()->FaceRotation(FRotator(0, -89, 0));
        Me()->Stats->Refill();
    };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1.2f) || Late(T); };

    // ------------------------------------------------ Глоток на ходу
    Wait(.8f, [this, Put] { ClearProps(); Brick(-60, 80, -40, 40, 0); Put(-20); Fill(Me()); });
    Then([this, Mem, Drunk]
    {
        *Mem = FMem();
        Arm(Me());
    }, [](float T) { return T > 1.2f; });
    Then([this, Mem, Drunk] { Mem->bOk = Me()->Medicine->Use(TEXT("Beer")); Mem->A = 1e9f; Key(EKeys::W, true); }, [this, Mem, Drunk](float T)
    {
        if (Me()->Medicine->IsBusy() && T > 1) { Mem->Most = FMath::Max(Mem->Most, float(Me()->GetVelocity().Size2D())); if (Drunk()->GetLipsGap() >= 0) Mem->A = FMath::Min(Mem->A, Drunk()->GetLipsGap()); }
        return (!Me()->Medicine->IsBusy() && T > .5f) || T > 12;
    });
    Then([this, Mem, Drunk]
    {
        ReleaseAll();
        const UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        Check(TEXT("Пиво выпито на ходу: бутылка пустая, в крови одна"), Mem->bOk && Mem->Most > 60 && Bag->Has(TEXT("Beer")) == 1 && Bag->Has(TEXT("BottleEmpty")) == 1 && FMath::IsWithinInclusive(Drunk()->GetLevel(), .9f, 1.f), FString::Printf(TEXT("шёл %.0f см/с, пива %d, пустых %d, в крови %.2f"), Mem->Most, Bag->Has(TEXT("Beer")), Bag->Has(TEXT("BottleEmpty")), Drunk()->GetLevel()));
        Check(TEXT("Горлышко доходит до губ"), Mem->A < 3, FString::Printf(TEXT("ближе всего %.1f см"), Mem->A));
        Check(TEXT("Навеселе"), Drunk()->GetShown() == 1, Drunk()->NameOf(Drunk()->GetShown()).ToString());
    }, [](float T) { return T > 1.5f; });
    Then([this, Mem]
    {
        Check(TEXT("Автомат вернулся в руки"), Me()->Arsenal->GetHandWeapon() && Me()->Arsenal->GetHandWeapon()->GetWeaponID() == TEXT("AK47"), TEXT(""));
        Alarm(Me(), true);
        FText Why;
        const bool bHelps = Me()->Medicine->Helps(TEXT("Beer"), &Why);
        Check(TEXT("В бою пить нельзя"), !bHelps && !Me()->Medicine->Use(TEXT("Beer")), Why.ToString());
        Alarm(Me(), false);
    }, Now);

    // ------------------------------------------------ Стадии вверх, кадр и прицел
    for (int32 S = 1; S <= 3; ++S)
    {
        Then([this, Mem, Drunk, To, S] { *Mem = FMem(); To(2 * S - .5f); Me()->Effects->Add(ObolonEffect::Slow, NAME_None, 30); Mem->A = Me()->Arsenal->GetHandWeapon() ? Me()->Arsenal->GetSpread() : 0; Mem->Way = Me()->GetViewRotation().Vector(); },
        [this, Mem](float T)
        {
            const APlayerController* PC = Cast<APlayerController>(Me()->GetController());
            FVector From, Dir;
            Me()->GetLookRay(From, Dir);
            if (T > .2f) Mem->B = FMath::Max(Mem->B, float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dir | Mem->Way, -1., 1.)))));
            if (T > .2f) Mem->C = FMath::Max(Mem->C, float(FMath::Abs(FRotator::NormalizeAxis(PC->PlayerCameraManager->GetCameraRotation().Roll))));
            return T > 6;
        });
        Then([this, Mem, Drunk, S]
        {
            const FObolonDrunkStage& Row = Drunk()->Stages[S - 1];
            const float Slow = Me()->Effects->GetMoveScale(), Want = 1 - .3f * (1 - Row.Pain), Spread = Me()->Effects->GetSpreadScale();
            Check(FString::Printf(TEXT("Стадия %d: %s, боль и разброс по таблице"), S, *Row.Name), Drunk()->GetShown() == S && FMath::IsNearlyEqual(Slow, Want, .02f) && Spread >= Row.Spread - .01f && Spread <= Row.Spread * (1 + Row.Wander) + .01f, FString::Printf(TEXT("стадия %d, хромая %.2f (должно %.2f), разброс ×%.2f"), Drunk()->GetShown(), Slow, Want, Spread));
            Check(FString::Printf(TEXT("Стадия %d: кадр качается, взгляд на месте"), S), Mem->B < .05f && (Row.Sway > 0 ? Mem->C > Row.Sway * .4f && Mem->C < Row.Sway * 1.1f : Mem->C < .05f), FString::Printf(TEXT("наклон до %.1f°, прицел ушёл на %.3f°"), Mem->C, Mem->B));
            Check(FString::Printf(TEXT("Стадия %d: тушь плывёт по таблице"), S), FMath::IsNearlyEqual(Drunk()->GetWave(), Row.Wave, .1f) && FMath::IsNearlyEqual(Drunk()->GetDouble(), Row.Double, .05f), FString::Printf(TEXT("волна %.1f, двоение %.2f"), Drunk()->GetWave(), Drunk()->GetDouble()));
            Me()->Effects->Remove(ObolonEffect::Slow);
        }, Now);
        // «Ривок»: прячет, держит, возвращает вместе с выпитым за это время.
        Then([this, Mem, Drunk, S] { Mem->A = Drunk()->GetLevel(); Drunk()->Rush(); Mem->B = Me()->Stats->MaxStamina * .2f; Me()->Stats->SetStaminaLimit(1); FObolonStatsState St = Me()->Stats->GetState(); St.Stamina = Mem->B; Me()->Stats->SetState(St); }, [](float T) { return T > 1.5f; });
        Then([this, Mem, Drunk, S]
        {
            const float Level = Drunk()->GetLevel(), Back = Me()->Stats->GetStamina() - Mem->B;
            const bool bHid = Drunk()->GetShown() == 0 && Me()->Effects->GetSpreadScale() == 1;
            if (S < 3) Drunk()->Drink(1);
            Me()->Effects->Remove(ObolonEffect::Rush);
            const float Then_ = Drunk()->GetLevel(), Want = Mem->A + (S < 3 ? 1 : 0);
            Check(FString::Printf(TEXT("Стадия %d: «Ривок» прячет, потом всё возвращается с добавкой"), S), bHid && FMath::IsNearlyEqual(Level, Mem->A, .01f) && FMath::IsNearlyEqual(Then_, Want, .01f) && Drunk()->GetShown() == Drunk()->StageOf(Want), FString::Printf(TEXT("в крови %.2f → %.2f, стадия %d, сил вернулось %.0f"), Mem->A, Then_, Drunk()->GetShown(), Back));
            Check(FString::Printf(TEXT("Стадия %d: силы под «Ривком» быстрее"), S), Back > Me()->Stats->StaminaRegen * 1.5f * 1.6f || Me()->Stats->GetStamina() > Me()->Stats->MaxStamina * .98f, FString::Printf(TEXT("+%.0f за 1,5 с, обычно %.0f/с"), Back, Me()->Stats->StaminaRegen));
        }, Now);
    }
    // ------------------------------------------------ Покачивание 0 %
    Then([this, Mem, To] { *Mem = FMem(); UObolonVideo::Get().Sway = 0; To(5); }, [this, Mem](float T)
    {
        const APlayerController* PC = Cast<APlayerController>(Me()->GetController());
        if (T > .3f) Mem->C = FMath::Max(Mem->C, float(FMath::Abs(FRotator::NormalizeAxis(PC->PlayerCameraManager->GetCameraRotation().Roll))));
        return T > 4;
    });
    Then([this, Mem, Drunk]
    {
        UObolonVideo::Get().Sway = 100;
        Check(TEXT("Покачивание 0 %: кадр прямой, тушь плывёт"), Mem->C < .01f && Drunk()->GetWave() > 4, FString::Printf(TEXT("наклон %.3f°, волна %.1f"), Mem->C, Drunk()->GetWave()));
    }, Now);

    // ------------------------------------------------ Ведёт вбок и спотыкается
    for (const float Level : {0.f, 3.f})
    {
        Then([this, Mem, To, Level, Put] { *Mem = FMem(); To(Level); Put(-20); }, [](float T) { return T > 3; });
        Then([this, Mem] { Mem->At = Me()->GetActorLocation(); Mem->Way = FRotator(0, Me()->GetViewRotation().Yaw, 0).Vector(); Key(EKeys::W, true); }, [this, Mem](float T)
        {
            const FVector Off = Me()->GetActorLocation() - Mem->At;
            Mem->Most = FMath::Max(Mem->Most, float((Off - Mem->Way * (Off | Mem->Way)).Size2D()));
            return T > 4;
        });
        Then([this, Mem, Level]
        {
            ReleaseAll();
            Check(Level > 0 ? TEXT("Пьяного ведёт вбок") : TEXT("Трезвый идёт прямо"), Level > 0 ? Mem->Most > 12 && Mem->Most < 250 : Mem->Most < 8, FString::Printf(TEXT("в сторону до %.0f см"), Mem->Most));
        }, [](float T) { return T > .4f; });
    }
    Then([this, Mem, To, Put] { *Mem = FMem(); To(5.8f); Put(-55); Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this, Mem, Drunk](float T) { const bool bTrips = Drunk()->IsTripping(); Mem->N += bTrips && !Mem->bOk; Mem->bOk = bTrips; return T > 8; });
    Then([this, Mem] { ReleaseAll(); Check(TEXT("Сильно пьяный спотыкается на бегу"), Mem->N >= 1 && !Me()->IsLimp(), FString::Printf(TEXT("раз: %d за 8 с"), Mem->N)); }, [](float T) { return T > .5f; });

    // ------------------------------------------------ Вниз: каждая стадия проходит, в конце чисто
    Then([this, Mem, Drunk, To] { *Mem = FMem(); To(5.9f); Mem->A = Drunk()->BottleSeconds; Drunk()->BottleSeconds = 1; Mem->N = 9; }, [Mem, Drunk](float T)
    {
        const int32 S = Drunk()->GetShown();
        if (S != Mem->N) { Mem->Text += FString::Printf(TEXT("%d "), S); Mem->N = S; }
        return (S == 0 && !Drunk()->IsComponentTickEnabled()) || T > 20;
    });
    Then([this, Mem, Drunk]
    {
        Drunk()->BottleSeconds = Mem->A;
        Check(TEXT("Протрезвел сам, по стадиям"), Mem->Text == TEXT("3 2 1 0 ") && !Me()->Effects->Has(ObolonEffect::Drunk) && !Drunk()->IsComponentTickEnabled(), FString::Printf(TEXT("стадии %s, счёт выключен %d"), *Mem->Text, !Drunk()->IsComponentTickEnabled()));
        Drunk()->Drink(3);
        const float Was = Drunk()->GetLevel();
        Mem->bOk = Me()->Medicine->Use(TEXT("Water"));
        Mem->A = Was;
    }, [this](float T) { return (!Me()->Medicine->IsBusy() && T > .5f) || T > 9; });
    Then([this, Mem, Drunk] { Check(TEXT("Вода снимает бутылку"), Mem->bOk && Drunk()->GetLevel() < Mem->A - .95f && Drunk()->GetLevel() > Mem->A - 1.2f, FString::Printf(TEXT("%.2f → %.2f"), Mem->A, Drunk()->GetLevel())); }, Now);

    // ------------------------------------------------ Сохранение пьяным
    Then([this, Mem, Drunk, To]
    {
        To(3.4f);
        AObolonPlayer* P = AObolonPlayer::Get(this);
        Mem->bOk = P->SaveTo(Slot);
        Drunk()->Sleep();
        Mem->N = Drunk()->GetStage();
        Mem->bOk &= P->LoadFrom(Slot);
        Mem->A = Drunk()->GetLevel();
    }, Ready);
    Then([this, Mem, Drunk]
    {
        Check(TEXT("Сохранение: стадия и бутылки на месте"), Mem->bOk && Mem->N == 0 && FMath::IsNearlyEqual(Mem->A, 3.4f, .05f) && Drunk()->GetShown() == 2, FString::Printf(TEXT("в крови %.2f, стадия %d"), Mem->A, Drunk()->GetShown()));
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        Me()->Arsenal->EquipSpecial(nullptr);
    }, Now);

    // ------------------------------------------------ Самокат виляет
    for (const float Level : {0.f, 5.f})
    {
        Then([this, Mem, To, Level, Put]
        {
            *Mem = FMem();
            To(Level);
            Put(-55);
            FActorSpawnParameters How;
            How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Mem->Ride = GetWorld()->SpawnActor<AActor>(AObolonScooterPawn::StaticClass(), Me()->GetActorLocation() + Me()->GetActorRightVector() * 130 + FVector(0, 0, 10), FRotator(0, -89, 0), How);
            Me()->Mount->TryMount(Mem->Ride.Get());
        }, [this](float T) { return (Me()->Mount->IsMounted() && T > 3.2f) || T > 6; });
        Then([this, Mem] { Mem->bOk = Me()->Mount->IsMounted(); Mem->A = Mem->Ride->GetActorRotation().Yaw; Key(EKeys::W, true); }, [Mem](float T) { if (Mem->Ride.IsValid()) Mem->Most = FMath::Max(Mem->Most, FMath::Abs(FMath::FindDeltaAngleDegrees(Mem->A, float(Mem->Ride->GetActorRotation().Yaw)))); return T > 4; });
        Then([this, Mem, Level]
        {
            ReleaseAll();
            Check(Level > 0 ? TEXT("Самокат под пьяным виляет") : TEXT("Самокат под трезвым едет ровно"), Mem->bOk && (Level > 0 ? Mem->Most > 4 && Mem->Most < 40 : Mem->Most < 1), FString::Printf(TEXT("курс уходил на %.1f°"), Mem->Most));
            Me()->Mount->Abort();
            if (Mem->Ride.IsValid()) Mem->Ride->Destroy();
        }, [](float T) { return T > .8f; });
    }

    // ------------------------------------------------ Упал в бою
    Then([this, Mem, To, Put] { *Mem = FMem(); To(0); Put(-20); Mem->Bag = Tally(Fill(Me())); Arm(Me()); }, [](float T) { return T > 1.5f; });
    Then([this, Mem, Drunk, To] { Alarm(Me(), true); To(6.6f); Mem->B = City->GetHours(); }, [this, Mem, Drunk](float T)
    {
        Alarm(Me(), true);
        if (Me()->IsLimp()) Mem->A = T;
        Mem->bOk |= Me()->IsLimp();
        return (Mem->bOk && !Drunk()->IsOut() && T > 3) || T > 12;
    });
    Then([this, Mem, Drunk]
    {
        Alarm(Me(), false);
        const UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        Check(TEXT("В бою вместо отключки падает и встаёт"), Mem->bOk && Mem->A > 1.4f && Mem->A < 3.6f && !Drunk()->IsOut() && Drunk()->GetShown() == 3 && FMath::Abs(City->GetHours() - Mem->B) < .2f, FString::Printf(TEXT("лежал %.1f с, стадия %d"), Mem->A, Drunk()->GetShown()));
        Check(TEXT("После падения всё при нём"), Tally(Bag).OrderIndependentCompareEqual(Mem->Bag) && Me()->Arsenal->GetHandWeapon() && Me()->Arsenal->GetHandWeapon()->GetWeaponID() == TEXT("AK47") && Me()->GetCharacterMovement()->IsMovingOnGround(), GetNameSafe(Me()->Arsenal->GetHandWeapon()));
        Mem->At = Me()->GetActorLocation();
        Key(EKeys::W, true);
    }, [](float T) { return T > 1.2f; });
    Then([this, Mem] { ReleaseAll(); Check(TEXT("После падения снова идёт"), FVector::Dist2D(Mem->At, Me()->GetActorLocation()) > 80, FString::Printf(TEXT("%.0f см"), FVector::Dist2D(Mem->At, Me()->GetActorLocation()))); }, Now);

    // ------------------------------------------------ Пустая бутылка: бросок и звон
    Then([this, Mem, To]
    {
        *Mem = FMem();
        To(0);
        const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(TEXT("BottleEmpty"));
        Mem->N = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()->GetCount();
        Mem->Ride = W ? AObolonThrown::Launch(const_cast<UObolonWeapon*>(W), Me(), Me()->GetActorLocation() + FVector(0, 60, 60), Me()->GetActorForwardVector() * 700 + FVector(0, 0, 200)) : nullptr;
        Mem->bOk = Mem->Ride.IsValid();
    }, [Mem](float T) { return !Mem->Ride.IsValid() || T > 5; });
    Then([this, Mem]
    {
        const auto& Last = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()->GetLast();
        Check(TEXT("Бутылка разбилась, звон слышно"), Mem->bOk && !Mem->Ride.IsValid() && Last.Tag == TEXT("Glass") && Last.Loudness >= 70, FString::Printf(TEXT("шум %s %.0f"), *Last.Tag.ToString(), Last.Loudness));
    }, Now);

    // ------------------------------------------------ Лошадь везёт к коновязи: настоящий город
    Then([this, Mem]
    {
        *Mem = FMem();
        const UObolonGuide* Guide = UObolonGuide::Get(this);
        const FObolonPlace* Home = Guide->FindPlace(TEXT("Home"));
        double Least = 1e12;
        for (const FObolonPlace& P : Guide->GetPlaces()) if (const double D = FVector2D::Distance(P.At, Home->At); P.Kind == EObolonPlace::Hitch && D < Least) { Least = D; Mem->Post = P.At; }
        const FObolonRoute R = Guide->GetWays()->Find(Mem->Post, Home->At, EObolonWayMode::Ride);
        double Left = 45;
        FVector2D At = Mem->Post;
        for (int32 I = 1; I < R.Line.Num(); ++I)
        {
            const double Long = FVector2D::Distance(R.Line[I - 1], R.Line[I]);
            At = FMath::Lerp(R.Line[I - 1], R.Line[I], FMath::Min(1., Left / FMath::Max(.01, Long)));
            Mem->Way = FVector(R.Line[I - 1] - R.Line[I], 0);
            if ((Left -= Long) <= 0) break;
        }
        Mem->At = FVector(At * 100, City->GroundZ(At));
        City->PlaceAt(Me(), Mem->At + FVector(0, 0, 20), FRotator(0, Mem->Way.Rotation().Yaw, 0));
    }, Ready);
    Then([this, Mem, To]
    {
        To(3.5f);
        FActorSpawnParameters How;
        How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Mem->Ride = GetWorld()->SpawnActor<AActor>(AObolonHorseCharacter::StaticClass(), Mem->At + Mem->Way.GetSafeNormal() * 160 + FVector(0, 0, 120), Mem->Way.Rotation(), How);
        Mem->bOk = Me()->Mount->TryMount(Mem->Ride.Get());
    }, [this](float T) { return (Me()->Mount->IsMounted() && T > 1) || T > 6; });
    Then([this, Mem]
    {
        Mem->bOk = Me()->Mount->IsMounted();
        Mem->A = Mem->Ride.IsValid() ? FVector2D::Distance(FVector2D(Mem->Ride->GetActorLocation()) / 100, Mem->Post) : -1;
        Key(EKeys::S, true); // тянет назад — лошадь не слушает
    }, [this, Mem](float T)
    {
        const auto* H = Cast<AObolonHorseCharacter>(Mem->Ride.Get());
        if (!H) return true;
        Mem->Most = FMath::Max(Mem->Most, H->GetMountSpeed());
        Mem->B = FVector2D::Distance(FVector2D(H->GetActorLocation()) / 100, Mem->Post);
        Mem->N += H->GetMind()->IsCarrying();
        return (Mem->B < 5 && !H->GetMind()->IsCarrying()) || T > 75;
    });
    Then([this, Mem, Drunk, To]
    {
        ReleaseAll();
        Check(TEXT("Пьяного лошадь сама везёт шагом к коновязи"), Mem->bOk && Mem->N > 0 && Mem->A > 20 && Mem->B < Drunk()->PostRange && Mem->Most < 260, FString::Printf(TEXT("было %.0f м, стало %.0f м, скорость до %.0f см/с"), Mem->A, Mem->B, Mem->Most));
        To(0);
        Key(EKeys::S, true); // впереди коновязь: сдаёт назад
        Mem->At = Mem->Ride.IsValid() ? Mem->Ride->GetActorLocation() : FVector::ZeroVector;
    }, [](float T) { return T > 3; });
    Then([this, Mem]
    {
        const auto* H = Cast<AObolonHorseCharacter>(Mem->Ride.Get());
        Check(TEXT("Протрезвел — правит сам"), H && FVector::Dist2D(H->GetActorLocation(), Mem->At) > 50 && !H->GetMind()->IsCarrying(), FString::Printf(TEXT("сдала назад на %.0f см"), H ? FVector::Dist2D(H->GetActorLocation(), Mem->At) : -1));
        ReleaseAll();
        Me()->Mount->Abort();
        if (Mem->Ride.IsValid()) Mem->Ride->Destroy();
    }, [](float T) { return T > .6f; });

    // ------------------------------------------------ Загрузка посреди отключки
    Then([this, Mem, To]
    {
        *Mem = FMem();
        To(0);
        Mem->Bag = Tally(Fill(Me()));
        Mem->bOk = AObolonPlayer::Get(this)->SaveTo(Slot);
        Mem->B = City->GetHours();
    }, Ready);
    Then([this, Mem, To] { To(6.8f); }, [](float T) { return T > 1.2f; });
    Then([this, Mem, Drunk]
    {
        AObolonPlayer* P = AObolonPlayer::Get(this);
        Check(TEXT("Без сознания сохранить нельзя"), Mem->bOk && Drunk()->IsOut() && !P->SaveTo(Slot), TEXT(""));
        Mem->bOk &= P->LoadFrom(Slot);
    }, [this](float T) { return (!City->IsHolding() && T > 4) || Late(T); });
    Then([this, Mem, Drunk]
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        Check(TEXT("Загрузка посреди отключки: на ногах, утро не наступило, талоны целы"), Mem->bOk && !Drunk()->IsOut() && !Me()->IsLimp() && Drunk()->GetStage() == 0 && FMath::Abs(City->GetHours() - Mem->B) < .2f && Tally(AObolonPlayer::Get(this)->Inventory).OrderIndependentCompareEqual(Mem->Bag) && Me()->GetCharacterMovement()->IsMovingOnGround(), FString::Printf(TEXT("%.1f ч, было %.1f"), City->GetHours(), Mem->B));
    }, Now);

    // ------------------------------------------------ Отключка: на улице и дома
    for (const bool bHome : {false, true})
    {
        const FString Where = bHome ? TEXT("Дома: ") : TEXT("На улице: ");
        Then([this, Mem, To, bHome]
        {
            *Mem = FMem();
            To(0);
            const UObolonHomeSettings& Home = *GetDefault<UObolonHomeSettings>();
            if (bHome) City->PlaceAt(Me(), Home.Feet, FRotator(0, Home.Yaw, 0));
            Mem->Bag = Tally(Fill(Me()));
            Arm(Me());
            City->SetHours(bHome ? 5.5f : 20);
        }, Ready);
        Then([this, Mem, To] { Mem->At = Me()->GetActorLocation(); To(6.8f); }, [Mem, Drunk](float T) { Mem->bOk |= Drunk()->IsOut(); return (Mem->bOk && !Drunk()->IsOut()) || T > 45; });
        Then([this, Mem, Drunk, Where]
        {
            const UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
            const auto* Bed = Drunk()->FindBench(Mem->At);
            const float Off = Bed ? float(FVector::Dist2D(Me()->GetActorLocation(), Bed->At)) : 1e9f, Far = Bed ? float(FVector::Dist2D(Mem->At, Bed->At)) / 100 : -1;
            Check(Where + TEXT("отключился и проснулся утром на лавке"), Mem->bOk && !Drunk()->IsOut() && Off < 160 && FMath::IsWithin(City->GetHours(), Drunk()->WakeHour - .1f, Drunk()->WakeHour + .5f) && Drunk()->GetStage() == 0, FString::Printf(TEXT("%.1f ч, до лавки %.0f см, она в %.0f м, стадия %d"), City->GetHours(), Off, Far, Drunk()->GetStage()));
            TMap<FName, int32> Has = Tally(Bag), Had = Mem->Bag;
            const int32 Lost = Had.FindRef(TEXT("Coupon")) - Has.FindRef(TEXT("Coupon"));
            Has.Remove(TEXT("Coupon"));
            Had.Remove(TEXT("Coupon"));
            Check(Where + TEXT("пропала не больше трети талонов, остальное на месте"), Lost > 0 && Lost <= 30 && Has.OrderIndependentCompareEqual(Had) && Bag->GetWeapons().Num() == 1, FString::Printf(TEXT("талонов меньше на %d, оружия %d"), Lost, Bag->GetWeapons().Num()));
            Mem->At = Me()->GetActorLocation();
            if (AController* C = Me()->GetController(); C && Bed) C->SetControlRotation(FRotator(0, Bed->Yaw, 0));
            Key(EKeys::W, true);
        }, [](float T) { return T > 1.5f; });
        Then([this, Mem, Where] { ReleaseAll(); Check(Where + TEXT("встал и пошёл"), FVector::Dist2D(Mem->At, Me()->GetActorLocation()) > 60 && Me()->GetCharacterMovement()->IsMovingOnGround(), FString::Printf(TEXT("%.0f см"), FVector::Dist2D(Mem->At, Me()->GetActorLocation()))); }, [](float T) { return T > .5f; });
    }
}
