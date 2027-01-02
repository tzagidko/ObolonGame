// Хозяйство «Буханки»: мотор и звук, бензин, удары, ремонт, багажник, запись. -City -Only Car, сцены Motor, Tank, Hits, Mend, Trunk.
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonGuard.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonVan.h"
#include "ObolonVanCare.h"
#include "ObolonVanMove.h"
#include "ObolonVanSound.h"
#include "ObolonWeapon.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
/** Что увидено за сцену. */
struct FShift
{
    double Was = 0, Since = 0, Far = 0;
    float Fuel = 0, Health = 0, Kmh = 0, Miss = 0;
    int32 N = 0, Frames = 0;
    bool bOn = false, bTwo = false;
    FString Log;
};
FObolonVanState Whole(float Fuel = 40) { FObolonVanState S; S.Fuel = Fuel; return S; }
}

void AObolonProbe::AddCarCareChecks()
{
    using FCar = AObolonVan;
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Settled = [this](float T) { return (!City->IsHolding() && T > .5f) || Late(T); };
    auto Car = [this]() -> FCar* { return City->GetCar(); };
    auto Player = [this] { return AObolonPlayer::Get(this); };
    FString Only;
    FParse::Value(FCommandLine::Get(), TEXT("ProbePlace="), Only);
    auto Wanted = [Only](const TCHAR* Name) { return Only.IsEmpty() || Only == Name; };
    const TSharedRef<FShift> R = MakeShared<FShift>();
    const auto& S = UObolonVanSettings::Get();
    /** Насколько кисти не дошли до того, за что взялись, см: худшее за сцену. */
    auto Reach = [this, R, Car]
    {
        FVector At;
        const UObolonRiderFigure* Man = Me()->Equipment->GetFigure();
        if (Man && (Car()->Care->GetGoal(0, At) || Car()->Care->GetGoal(1, At))) 
        {
            R->Miss = FMath::Max(R->Miss, Man->GetMiss());
            ++R->Frames;
            if (Man->GetMiss() > 1) UE_LOG(LogTemp, Verbose, TEXT("Van hands miss %.1f cm at %.2f s"), Man->GetMiss(), Car()->Care->GetTime());
        }
    };

    /** Машина на трассе в небе, герой за рулём, состояние задано. */
    auto Seat = [this, R, Car, After](double X, double Y, const FObolonVanState& State)
    {
        Then([this, Car, X, Y]
        {
            ReleaseAll();
            Me()->Mount->Abort();
            Car()->SetActorLocationAndRotation(Track(X, Y), FRotator(0, -89, 0), false, nullptr, ETeleportType::TeleportPhysics);
            Car()->HaltMount();
            Me()->SetActorLocation(Track(X, Y - 3, 1), false, nullptr, ETeleportType::TeleportPhysics);
        }, After(.3f));
        Then([this, R, Car, State] { Car()->SetState(State); *R = FShift(); bAir = Me()->Mount->Restore(Car()); R->Was = Car()->GetActorLocation().X; }, After(1.3f));
    };
    /** Машина на проспекте, герой у неё: место и взгляд в осях машины, см. */
    auto Stand = [this, R, Car, After, Settled](const FVector& Spot, const FVector& Look, const FObolonVanState& State)
    {
        Then([this, Car, State, Spot]
        {
            ReleaseAll();
            Me()->Mount->Abort();
            Car()->SetAt(City->GetStops()[0], -89);
            Car()->SetState(State);
            const FVector P = FTransform(FRotator(0, -89, 0), Car()->GetActorLocation()).TransformPosition(Spot);
            City->PlaceOnFoot(Me(), FVector2D(P) / 100, -89);
            // Канистре нужно место: рюкзак и разгрузка, сумка пуста.
            TArray<FObolonGearItem> Gear;
            for (const TCHAR* Id : {TEXT("Backpack"), TEXT("Rig")}) if (UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(Id)) Gear.Add(FObolonGearItem::Make(A));
            Me()->Equipment->SetItems(Gear);
        }, Settled);
        Then([this, R, Car, Look] { *R = FShift(); Me()->LookAt(Car()->Model->GetComponentTransform().TransformPosition(Look)); }, After(.6f));
    };
    auto Give = [this, Player](std::initializer_list<TPair<const TCHAR*, int32>> Things)
    {
        for (const TCHAR* Id : {TEXT("Canister"), TEXT("CanisterEmpty"), TEXT("Metal"), TEXT("Tools"), TEXT("Wires")}) if (const int32 N = Player()->Inventory->Has(Id)) Player()->Inventory->Remove(Id, N);
        bool bOk = true;
        for (const auto& T : Things) bOk &= Player()->Inventory->Add(T.Key, T.Value) == T.Value;
        return bOk;
    };
    auto Offer = [this, Car](FString& Text) -> FName
    {
        FObolonInteractionData D;
        Car()->GetInteractionData(Me(), D);
        Text = D.ActionText.ToString() + (D.bEnabled ? TEXT("") : *(TEXT(" — нельзя: ") + D.FailureText.ToString()));
        return Me()->FindUsable() == Car() ? D.InteractionID : FName();
    };
    auto RowOf = [this, Car](const TCHAR* Id, FString& Why)
    {
        FObolonCard C;
        Car()->FillCard(Me(), C);
        Why = TEXT("строки нет");
        for (const auto& A : C.Actions) if (A.Id == Id) { Why = A.Why.ToString(); return A.Why.IsEmpty(); }
        return false;
    };

    // ---------------------------------------------------------------- Мотор и звук
    if (Wanted(TEXT("Motor")))
    {
        Then([this]
        {
            // Доли петель: сумма квадратов — единица, на границах поровну.
            bool bSum = true;
            float P[5];
            for (float Rpm = 700; Rpm < 3600; Rpm += 50) for (const float Gas : {0.f, .5f, 1.f})
            {
                UObolonVanSound::Blend(Rpm, Gas, P);
                float Sum = 0;
                for (const float V : P) Sum += V * V;
                bSum &= FMath::Abs(Sum - 1) < .02f;
            }
            UObolonVanSound::Blend(1200, 1, P);
            Check(TEXT("Мотор: петли сменяются без провала"), bSum && FMath::Abs(P[0] - P[1]) < .15f, FString::Printf(TEXT("на 1200 об/мин %.2f и %.2f"), P[0], P[1]));
            City->PlaceOnFoot(Me(), City->GetPlaces()[0], -89);
        }, Settled);
        Then([this, Car] { Brick(-30, 290, -40, 40, 0); Check(TEXT("Мотор: все звуки на месте"), Car()->Sound->CountFiles() == UObolonVanSound::Loops, FString::Printf(TEXT("петель %d из %d"), Car()->Sound->CountFiles(), int32(UObolonVanSound::Loops))); }, After(.3f));
        Seat(0, 0, Whole());
        Then([this, R] { Key(EKeys::W, true); R->bOn = true; }, [this, R, Car](float T)
        {
            const auto* V = Car()->Sound.Get();
            const float Rpm = Car()->Movement->GetRpm();
            // Слышна петля, записанная рядом с этими оборотами, и высота её — по оборотам.
            float Best = 0;
            int32 Loud = 0;
            for (int32 I = 0; I < 5; ++I) if (V->GetLoud(UObolonVanSound::ELoop(I)) > Best) { Best = V->GetLoud(UObolonVanSound::ELoop(I)); Loud = I; }
            static constexpr float Rec[] = {800, 1800, 2750, 3500, 2750};
            if (T > 1 && Best > .05f && FMath::Abs(V->GetPitch(UObolonVanSound::ELoop(Loud)) - FMath::Clamp(Rpm / Rec[Loud], .65f, 1.5f)) > .12f) { ++R->N; if (R->Log.Len() < 200) R->Log += FString::Printf(TEXT("; %s %.0f об/мин высота %.2f"), UObolonVanSound::NameOf(Loud), Rpm, V->GetPitch(UObolonVanSound::ELoop(Loud))); }
            if (T > 1 && Best < .05f) ++R->Frames;
            R->Kmh = FMath::Max(R->Kmh, Car()->GetKmh());
            return T > 12;
        });
        Then([this, R, Car]
        {
            const int32 Gears = Car()->Sound->GetPlayed().FilterByPredicate([](const FString& N) { return N.StartsWith(TEXT("Gear")); }).Num();
            Check(TEXT("Мотор: звук идёт за оборотами"), R->N < 12 && !R->Frames && Gears >= 2, FString::Printf(TEXT("до %.0f км/ч, не в лад %d кадров, тишина %d, передач %d%s"), R->Kmh, R->N, R->Frames, Gears, *R->Log));
            Key(EKeys::W, false);
            Key(EKeys::SpaceBar, true);
        }, [Car](float T) { return Car()->GetKmh() < .5f || T > 8; });
        Then([this, Car]
        {
            const auto& P = Car()->Sound->GetPlayed();
            Check(TEXT("Мотор: резкий тормоз визжит"), P.Contains(TEXT("Skid")) || P.Contains(TEXT("GravelStop")), P.Num() ? P.Last() : TEXT("тихо"));
            Key(EKeys::W, true);
        }, After(1.2f));
        Then([this, Car] { Check(TEXT("Мотор: газ на месте"), Car()->Sound->GetPlayed().Contains(TEXT("Rev")) && FMath::Abs(Car()->GetKmh()) < 1, FString::Printf(TEXT("%.1f км/ч"), Car()->GetKmh())); ReleaseAll(); Key(EKeys::LeftMouseButton, true); }, After(.1f));
        Then([this, Car] { Key(EKeys::LeftMouseButton, false); Check(TEXT("Гудок на ЛКМ"), Car()->Sound->GetPlayed().Contains(TEXT("Horn")), Car()->Sound->GetPlayed().Last()); Me()->Mount->TryDismount(); }, [this](float T) { return Me()->Mount->IsOnFoot() || T > 6; });
        Then([] {}, [Car](float T) { return Car()->Sound->IsQuiet() || T > 8; });
        Then([this, Car]
        {
            const auto& P = Car()->Sound->GetPlayed();
            const bool bShut = P.ContainsByPredicate([](const FString& N) { return N.StartsWith(TEXT("DoorShut")); });
            Check(TEXT("Мотор: вышел — всё смолкло, дверь хлопнула"), Me()->Mount->IsOnFoot() && !Car()->IsRunning() && !Car()->Sound->CountLoops() && P.Contains(TEXT("Stop")) && bShut, FString::Printf(TEXT("петель %d, последние: %s"), Car()->Sound->CountLoops(), *FString::JoinBy(P.Num() > 6 ? TArray<FString>(P.GetData() + P.Num() - 6, 6) : P, TEXT(", "), [](const FString& N) { return N; })));
        }, After(1));
        Then([this, Car] { Check(TEXT("Мотор: стоящая машина не считается"), !Car()->IsActorTickEnabled(), TEXT("")); }, Now);
        Then([this] { for (AStaticMeshActor* W : Walls) if (W) W->Destroy(); Walls.Reset(); }, Now);
    }

    // ---------------------------------------------------------------- Бензин
    if (Wanted(TEXT("Tank")))
    {
        Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0], -89); }, Settled);
        Then([this] { Brick(-30, 290, -40, 40, 0); }, After(.3f));
        auto Along = [this, Car] { return ((Car()->GetActorLocation() - Track(0, 0)) | FRotator(0, -89, 0).Vector()) / 100; };
        Seat(0, 0, Whole(10));
        Then([this, R, Along, Car] { R->Far = Along(); R->Fuel = Car()->GetState().Fuel; Key(EKeys::W, true); }, [Along](float T) { return Along() > 150 || T > 25; });
        Then([this, R, Along, Car, &S]
        {
            const float Gone = R->Fuel - Car()->GetState().Fuel, Want = float(Along() - R->Far) / 1000 * S.PerKm;
            Check(TEXT("Бензин: 4 л на километр"), bAir && Want > .5f && FMath::Abs(Gone - Want) < Want * .03f, FString::Printf(TEXT("%.0f м — %.3f л, должно %.3f"), Along() - R->Far, Gone, Want));
            ReleaseAll();
        }, Now);
        Seat(0, 0, Whole(1.2f));
        Then([this] { Key(EKeys::W, true); }, [R, Car](float T) { const bool bCough = Car()->Movement->IsStuttering(); R->N += bCough && !R->bOn; R->bOn = bCough; return T > 9; });
        Then([this, R, Car] { Check(TEXT("Бензин: на исходе чихает, но едет"), R->N >= 2 && Car()->GetKmh() > 15 && Car()->IsRunning(), FString::Printf(TEXT("провалов %d, %.0f км/ч"), R->N, Car()->GetKmh())); ReleaseAll(); }, Now);
        Seat(0, 0, Whole(.16f));
        Then([this] { Key(EKeys::W, true); }, [R, Car, Along](float T) { if (Car()->IsRunning()) { R->Far = Along(); R->Kmh = Car()->GetKmh(); return T > 20; } return FMath::Abs(Car()->GetKmh()) < .5f || T > 40; });
        Then([this, R, Car, Along]
        {
            Check(TEXT("Бензин: кончился — заглохла и катится"), !Car()->IsRunning() && Car()->GetState().Fuel <= 0 && Along() - R->Far > 8 && Car()->Sound->GetPlayed().Contains(TEXT("Stall")), FString::Printf(TEXT("заглохла на %.0f км/ч, прокатилась %.0f м"), R->Kmh, Along() - R->Far));
            Check(TEXT("Бензин: пустая не заводится, стартер крутит"), Car()->Sound->GetLoud(UObolonVanSound::Crank) > .05f && FMath::Abs(Car()->GetKmh()) < 1, Car()->GetMountStatus().ToString());
            ReleaseAll();
            Me()->Mount->Abort();
            for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
            Walls.Reset();
        }, After(1));

        // Канистра: держать E у крышки бака.
        Stand(FVector(40, -165, 0), FVector(64, -98, 97), Whole(10));
        Then([this, R, Give, Offer, Car]
        {
            FString Text;
            const FName Bare = Offer(Text);
            R->Log = Text;
            bAir = Bare == TEXT("Mount") || Bare != TEXT("Van.Fuel"); // без канистры здесь обычная дверь
            bAir &= Give({{TEXT("Canister"), 1}});
            if (!bAir) R->Log += TEXT(", канистра не влезла");
        }, After(.3f));
        Then([this, R, Offer]
        {
            FString Text;
            const FName Id = Offer(Text);
            Check(TEXT("Бак: с канистрой — «Заправить», без неё — дверь"), bAir && Id == TEXT("Van.Fuel"), R->Log + TEXT(" / ") + Text);
            Key(EKeys::E, true);
            R->Since = GetWorld()->GetTimeSeconds();
        }, [this, R, Car, Reach](float T)
        {
            const auto* C = Car()->Care.Get();
            Reach();
            if (C->IsPouring()) { R->bOn = true; R->bTwo |= Car()->Sound->GetLoud(UObolonVanSound::Pour) > .05f; }
            return Car()->GetState().Fuel > 20 || T > 9;
        });
        Then([this, R, Car, Player]
        {
            Key(EKeys::E, false);
            Check(TEXT("Бак: держал E — залил канистру, пустая осталась"), FMath::Abs(Car()->GetState().Fuel - 30) < .01f && R->bOn && R->bTwo && !Player()->Inventory->Has(TEXT("Canister")) && Player()->Inventory->Has(TEXT("CanisterEmpty")) == 1,
                FString::Printf(TEXT("%.1f л за %.1f с, струя %s, пустых %d"), Car()->GetState().Fuel, GetWorld()->GetTimeSeconds() - R->Since, R->bTwo ? TEXT("слышна") : TEXT("не слышна"), Player()->Inventory->Has(TEXT("CanisterEmpty"))));
        }, After(1.2f));
        Then([this, R, Give, RowOf, Car]
        {
            FString Why;
            Give({{TEXT("Canister"), 1}});
            const bool bFree = RowOf(TEXT("Fuel"), Why);
            Check(TEXT("Бак: кисти на канистре"), R->Frames > 30 && R->Miss <= 1, FString::Printf(TEXT("не достают до %.1f см, кадров %d"), R->Miss, R->Frames));
            Check(TEXT("Бак: больше двадцати литров — почти полный"), !bFree && Why.Contains(TEXT("почти полный")), Why);
            Check(TEXT("Бак: герой свободен"), !Me()->GetCaring() && !Car()->Care->IsBusy(), TEXT(""));
            Car()->SetState(Whole(5));
            Key(EKeys::E, true);
        }, After(2));
        Then([this] { Key(EKeys::E, false); }, After(.6f));
        Then([this, Car, Player] { Check(TEXT("Бак: отпустил E — канистра цела"), Car()->GetState().Fuel == 5 && Player()->Inventory->Has(TEXT("Canister")) == 1 && !Car()->Care->IsBusy(), FString::Printf(TEXT("%.0f л"), Car()->GetState().Fuel)); }, Now);
    }

    // ---------------------------------------------------------------- Удары и поломки
    if (Wanted(TEXT("Hits")))
    {
        Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0], -89); }, Settled);
        Then([this]
        {
            Brick(-30, 290, -40, 40, 0);
            Brick(200, 201, -40, 40, 3);
            const auto L = [](float V) { const FVector2D X = AObolonVan::LossOf(V); return FString::Printf(TEXT("%.0f/%.0f"), X.X, X.Y); };
            const FString All = L(14) + TEXT(" ") + L(25) + TEXT(" ") + L(45) + TEXT(" ") + L(60);
            Check(TEXT("Удары: таблица"), All == TEXT("0/0 8/0 20/10 40/30"), All);
        }, After(.3f));
        struct FBump { float Kmh, Body, Engine; bool bHurt; double From; };
        for (const FBump& B : {FBump{12, 100, 100, false, 185}, FBump{25, 92, 100, false, 172}, FBump{42, 80, 90, false, 130}, FBump{58, 60, 70, true, 40}})
        {
            Seat(B.From, 0, Whole());
            Then([this, R] { R->Health = Me()->Stats->GetHealth(); Key(EKeys::W, true); }, [this, R, Car, B](float T)
            {
                Key(EKeys::W, Car()->GetKmh() < B.Kmh);
                if (!R->bOn) R->Kmh = Car()->GetKmh();
                R->bOn |= T > 1 && R->Kmh > 5 && FMath::Abs(Car()->GetKmh()) < 1;
                return R->bOn || T > 25;
            });
            Then([this, R, Car, B]
            {
                ReleaseAll();
                const auto& Now_ = Car()->GetState();
                const float Hurt = R->Health - Me()->Stats->GetHealth();
                Check(FString::Printf(TEXT("Удары: в стену на %.0f км/ч"), B.Kmh), FMath::Abs(Now_.Body - B.Body) < .1f && FMath::Abs(Now_.Engine - B.Engine) < .1f && (Hurt > 5) == B.bHurt && Now_.Dents.Num() == (B.Body < 100 ? 1 : 0),
                    FString::Printf(TEXT("кузов %.0f, мотор %.0f, следов %d, герою −%.0f"), Now_.Body, Now_.Engine, Now_.Dents.Num(), Hurt));
                Me()->Stats->Heal(100);
            }, After(.5f));
        }
        // Разбитый мотор: дымит, тянет вполсилы, глохнет, но заводится снова.
        FObolonVanState Poor = Whole();
        Poor.Engine = 20;
        Poor.Body = 20;
        Poor.bLeftOut = true;
        Seat(-20, 20, Poor);
        Then([this] { Key(EKeys::W, true); }, [R, Car](float T) { const bool bRun = Car()->IsRunning(); R->N += R->bOn && !bRun; R->bTwo |= R->N > 0 && bRun; R->bOn = bRun; R->Kmh = FMath::Max(R->Kmh, Car()->GetKmh()); return T > 26; });
        Then([this, R, Car]
        {
            Check(TEXT("Поломки: мотор 20 % глохнет и заводится"), R->N >= 1 && R->bTwo && R->Kmh > 10 && Car()->GetPull() == .5f, FString::Printf(TEXT("глох %d, до %.0f км/ч, %s"), R->N, R->Kmh, *Car()->GetMountStatus().ToString()));
            ReleaseAll();
            FObolonVanState Dead = Whole();
            Dead.Engine = 0;
            Dead.Body = 0;
            Car()->SetState(Dead);
            Car()->Wound(40, 40, Car()->GetActorLocation());
            Key(EKeys::W, true);
        }, After(4));
        Then([this, Car]
        {
            Check(TEXT("Поломки: мотор 0 % не заводится, хуже не станет"), !Car()->IsRunning() && !Car()->CanRun() && Car()->GetState().Engine == 0 && Car()->GetState().Body == 0 && IsValid(Car()), Car()->GetMountStatus().ToString());
            ReleaseAll();
            Me()->Mount->Abort();
            for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
            Walls.Reset();
        }, Now);
        // Человек на дороге: медленно — машина встаёт, быстрее 20 км/ч — он падает. Бодрствует охранник только у своего места, поэтому дорога там.
        const TSharedRef<TWeakObjectPtr<AObolonGuard>> Man = MakeShared<TWeakObjectPtr<AObolonGuard>>();
        Then([this] { ReleaseAll(); Me()->Mount->Abort(); City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 180); Me()->Arsenal->Stow(TEXT("Probe"), true); }, Settled);
        for (const bool bFast : {false, true})
        {
            Then([] {}, [this, Man](float T)
            {
                for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (It->IsAwake() && !It->IsDead() && !It->IsDown() && FVector::Dist(It->GetActorLocation(), Me()->GetActorLocation()) < 6000) *Man = *It;
                return (T > 1 && Man->IsValid()) || T > 15;
            });
            Then([this, R, Car]
            {
                ReleaseAll();
                Me()->Mount->Abort();
                *R = FShift();
                FVector2D P;
                float Yaw = 0;
                Car()->SetAt(FVector2D(99.4, 24.8), 180);
                bAir = Car()->FindRoad(P, Yaw);
                Car()->SetAt(P, Yaw);
                Car()->SetState(Whole());
                Me()->SetActorLocation(Car()->GetActorLocation() + Car()->GetActorRightVector() * 260 + FVector(0, 0, 110), false, nullptr, ETeleportType::TeleportPhysics);
            }, After(1.f));
            Then([this, Car, Man, bFast]
            {
                bAir = bAir && Me()->Mount->Restore(Car()) && Man->IsValid();
                if (!bAir) return;
                const FVector2D P = Car()->GetXY() + FVector2D(Car()->GetActorForwardVector()) * (bFast ? 24 : 9);
                LiftGuards(Man->Get()); // остальные прибегут на шум и встанут перед машиной
                Man->Get()->GetCharacterMovement()->DisableMovement();
                Man->Get()->SetActorLocation(FVector(P * 100, City->GroundZ(P) + 92), false, nullptr, ETeleportType::TeleportPhysics);
            }, After(.1f));
            Then([] {}, [this, R, Car, Man, bFast](float T)
            {
                FObolonStatsState S = Me()->Stats->GetState(); // он стреляет, а проверка не о том
                S.Health = S.MaxHealth;
                Me()->Stats->SetState(S);
                Key(EKeys::W, Car()->GetKmh() < (bFast ? 30 : 12));
                R->Kmh = FMath::Max(R->Kmh, Car()->GetKmh());
                R->bOn |= Man->IsValid() && Man->Get()->IsDown();
                return R->bOn || !bAir || T > (bFast ? 10 : 6);
            });
            Then([this, R, Car, Man, bFast]
            {
                Check(bFast ? TEXT("Люди: быстрее 20 км/ч охранник падает") : TEXT("Люди: медленно машина упирается в человека"), bAir && R->bOn == bFast && (bFast ? Car()->GetKmh() > 15 : FMath::Abs(Car()->GetKmh()) < 2),
                    FString::Printf(TEXT("до %.0f км/ч, сейчас %.0f, упал %d, до него %.1f м"), R->Kmh, Car()->GetKmh(), int32(R->bOn), Man->IsValid() ? FVector::Dist2D(Man->Get()->GetActorLocation(), Car()->GetActorLocation()) / 100 : -1.f));
                ReleaseAll();
            }, After(.3f));
        }
        Then([this, Car] { Me()->Mount->Abort(); Me()->Arsenal->Unstow(TEXT("Probe")); Car()->SetState(Whole()); }, Now);
        // Пуля в дверь: настоящая стенка, железо, −1 %.
        Stand(FVector(0, -400, 0), FVector(-60, -98, 100), Whole());
        Then([this, Car]
        {
            const FTransform T = Car()->Model->GetComponentTransform();
            FHitResult Hit;
            FCollisionQueryParams Q(TEXT("ProbeVan"), true, Me());
            Q.bReturnFaceIndex = true;
            const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, T.TransformPosition(FVector(-60, -300, 100)), T.TransformPosition(FVector(-60, 300, 100)), ECC_Visibility, Q);
            const FVector At = T.InverseTransformPosition(Hit.ImpactPoint);
            Check(TEXT("Кузов: луч ложится на стенку, а не на коробку"), bHit && Hit.GetActor() == Car() && Cast<UBoxComponent>(Hit.GetComponent()) == nullptr && FMath::Abs(At.Y) > 80 && FMath::Abs(At.Y) < 101, FString::Printf(TEXT("%s, %s"), *GetNameSafe(Hit.GetComponent()), *At.ToCompactString()));
            FPointDamageEvent E(30, Hit, FVector(0, 1, 0), UDamageType::StaticClass());
            Car()->TakeDamage(30, E, PC, Me());
            Check(TEXT("Кузов: пуля снимает процент"), FMath::Abs(Car()->GetState().Body - 99) < .01f, FString::Printf(TEXT("%.0f %%"), Car()->GetState().Body));
        }, Now);
    }

    // ---------------------------------------------------------------- Ремонт
    if (Wanted(TEXT("Mend")))
    {
        FObolonVanState Poor = Whole();
        Poor.Engine = 25;
        Poor.Body = 28;
        Poor.bRightOut = true;
        for (int32 I = 0; I < 6; ++I) { FObolonVanDent D; D.At = FVector(240, -50 + I * 20, 90); D.Cell = I; Poor.Dents.Add(D); }
        Stand(FVector(-20, -200, 0), FVector(30, -98, 130), Poor);
        Then([this, Give, RowOf]
        {
            FString A, B, C;
            Give({});
            const bool bNone = !RowOf(TEXT("Engine"), A) && !RowOf(TEXT("Body"), B);
            Give({{TEXT("Wires"), 1}});
            const bool bLamp = RowOf(TEXT("Body"), C);
            Check(TEXT("Ремонт: без деталей нельзя, фаре хватит провода"), bNone && bLamp, A + TEXT(" / ") + B + TEXT(" / ") + C);
            Give({{TEXT("Metal"), 5}});
            bAir = RowOf(TEXT("Engine"), A);
            City->GetCar()->PickAction(Me(), TEXT("Engine"));
        }, [this, R, Car, Reach](float T)
        {
            const auto* C = Car()->Care.Get();
            Reach();
            if (C->IsAtWork())
            {
                if (!R->Since) R->Since = GetWorld()->GetTimeSeconds();
                R->bOn |= Me()->bIsCrouched;
                R->bTwo |= C->GetShare() > .5f;
            }
            return !C->IsBusy() || T > 20;
        });
        Then([this, R, Car, Player]
        {
            const int32 Clicks = Car()->Sound->GetPlayed().FilterByPredicate([](const FString& N) { return N.StartsWith(TEXT("Ratchet")); }).Num();
            Check(TEXT("Ремонт: без инструментов — до 60 %"), bAir && FMath::Abs(Car()->GetState().Engine - 60) < .1f && Player()->Inventory->Has(TEXT("Metal")) == 3 && R->bOn && R->bTwo && Clicks >= 4,
                FString::Printf(TEXT("мотор %.0f %% за %.1f с, деталей осталось %d, щелчков %d"), Car()->GetState().Engine, GetWorld()->GetTimeSeconds() - R->Since, Player()->Inventory->Has(TEXT("Metal")), Clicks));
        }, After(1));
        Then([this, R, Car, Give, RowOf, Player]
        {
            FString Why;
            Check(TEXT("Ремонт: кисти на ключе и шине"), R->Frames > 30 && R->Miss <= 1, FString::Printf(TEXT("не достают до %.1f см, кадров %d"), R->Miss, R->Frames));
            const bool bStop = !RowOf(TEXT("Engine"), Why);
            Check(TEXT("Ремонт: дальше нужны инструменты"), bStop && Why.Contains(TEXT("инструмент")), Why);
            // Детали берутся сначала у героя, потом из багажника.
            Give({{TEXT("Tools"), 1}, {TEXT("Metal"), 1}, {TEXT("Wires"), 1}});
            FObolonVanState St = Car()->GetState();
            St.Trunk.Add(TEXT("Metal"), 4);
            Car()->SetState(St);
            Car()->PickAction(Me(), TEXT("Body"));
        }, [Car](float T) { return !Car()->Care->IsBusy() || T > 20; });
        Then([this, Car, Player]
        {
            const auto& St = Car()->GetState();
            Check(TEXT("Ремонт: кузов целый, фара светит, детали из багажника"), St.Body == 100 && !St.bRightOut && !St.Dents.Num() && !Player()->Inventory->Has(TEXT("Metal")) && !Player()->Inventory->Has(TEXT("Wires")) && Player()->Inventory->Has(TEXT("Tools")) == 1 && St.Trunk.Has(TEXT("Metal")) == 1,
                FString::Printf(TEXT("кузов %.0f %%, вмятин %d, в багажнике деталей %d"), St.Body, St.Dents.Num(), St.Trunk.Has(TEXT("Metal"))));
            // Прерванный ремонт ничего не тратит.
            Player()->Inventory->Add(TEXT("Metal"), 2);
            Car()->PickAction(Me(), TEXT("Engine"));
        }, [Car](float T) { return Car()->Care->GetShare() > .4f || T > 12; });
        Then([this] { Key(EKeys::S, true); }, After(.4f));
        Then([this] { Key(EKeys::S, false); }, After(1));
        Then([this, Car, Player] { Check(TEXT("Ремонт: шаг в сторону прерывает, детали целы"), !Car()->Care->IsBusy() && Car()->GetState().Engine == 60 && Player()->Inventory->Has(TEXT("Metal")) == 2 && !Me()->bIsCrouched && !Me()->GetCaring(), FString::Printf(TEXT("мотор %.0f %%"), Car()->GetState().Engine)); }, Now);
        // С другой стороны тоже работает: там другое колесо.
        Stand(FVector(-300, 60, 0), FVector(-235, 0, 130), Poor);
        Then([this, Give, Car] { Give({{TEXT("Metal"), 2}}); Car()->PickAction(Me(), TEXT("Engine")); }, [R, Car](float T) { R->bOn |= Car()->Care->IsAtWork(); return (T > 1 && !Car()->Care->IsBusy()) || T > 20; });
        Then([this, R, Car] { Check(TEXT("Ремонт: от кормы обходит кузов к колесу"), R->bOn && Car()->GetState().Engine == 60, FString::Printf(TEXT("мотор %.0f %%"), Car()->GetState().Engine)); }, Now);
    }

    // ---------------------------------------------------------------- Багажник
    if (Wanted(TEXT("Trunk")))
    {
        Stand(FVector(-370, 30, 0), FVector(-235, 0, 130), Whole());
        Then([this, R, Give, Offer, Player]
        {
            Give({{TEXT("Metal"), 3}, {TEXT("Canister"), 1}});
            FString Text;
            Check(TEXT("Багажник: у задних дверей — «Открыть багажник»"), Offer(Text) == TEXT("Van.Trunk") && !Text.Contains(TEXT("нельзя")), Text);
            R->Fuel = Player()->Inventory->GetWeight();
            Key(EKeys::E, true);
        }, After(.1f));
        Then([this] { Key(EKeys::E, false); }, [this, R, Car, Player, Reach](float T)
        {
            Reach();
            for (int32 H = 0; H < 2; ++H) { FVector At; if (Car()->Care->GetGoal(H, At)) ++R->N; }
            return Player()->IsPanelOpen() || T > 12;
        });
        Then([this, R, Car, Player]
        {
            FObolonPanelPage Page;
            Car()->FillPage(Page);
            const FVector Me_ = Car()->Model->GetComponentTransform().InverseTransformPosition(Me()->GetFeet());
            Check(TEXT("Багажник: двери открыты, окно на экране"), Player()->IsPanelOpen() && Car()->Care->GetLeaf(0) > 85 && Car()->Care->GetLeaf(1) > 85 && R->N > 3 && Page.Title.ToString() == TEXT("Багажник"), FString::Printf(TEXT("створки %.0f° и %.0f°, «%s», герой в (%.0f, %.0f)"), Car()->Care->GetLeaf(0), Car()->Care->GetLeaf(1), *Page.Heads[1].ToString(), Me_.X, Me_.Y));
            Check(TEXT("Багажник: кисть на ручке"), R->Frames > 3 && R->Miss <= 1, FString::Printf(TEXT("не достаёт до %.1f см, кадров %d"), R->Miss, R->Frames));
            // Все железки и канистру — в багажник.
            for (const TCHAR* Id : {TEXT("Metal"), TEXT("Canister")}) for (const FObolonPanelRow& Row : TArray<FObolonPanelRow>(Page.Rows[0])) if (Row.Id.ToString().StartsWith(Id)) { Car()->Pick(0, Row.Id, true, Me()); break; }
            R->Health = Player()->Inventory->GetWeight();
        }, After(.5f));
        Then([this, R, Car, Player]
        {
            const auto& T = Car()->GetState().Trunk;
            Check(TEXT("Багажник: вещи убраны, герою легче"), T.Has(TEXT("Metal")) == 3 && T.Has(TEXT("Canister")) == 1 && !Player()->Inventory->Has(TEXT("Metal")) && R->Health < R->Fuel - .5f && Car()->GetCargoLook() == 1, FString::Printf(TEXT("%.1f → %.1f кг, занято %d ячеек, вид груза %d"), R->Fuel, R->Health, T.CountCells(), Car()->GetCargoLook()));
            FObolonPanelPage Page;
            Car()->FillPage(Page);
            for (const FObolonPanelRow& Row : TArray<FObolonPanelRow>(Page.Rows[1])) if (Row.Id.ToString().StartsWith(TEXT("Canister"))) { Car()->Pick(1, Row.Id, true, Me()); break; }
            bAir = Player()->Inventory->Has(TEXT("Canister")) == 1 && !T.Has(TEXT("Canister"));
            Player()->ClosePanel();
        }, [Car](float T) { return (T > .5f && !Car()->Care->IsTrunkOpen() && !Car()->Care->IsBusy()) || T > 6; });
        Then([this, Car]
        {
            Check(TEXT("Багажник: взял обратно, двери захлопнулись"), bAir && !Car()->Care->IsTrunkOpen() && Car()->Sound->GetPlayed().Contains(TEXT("DoorShut2")) && !Me()->GetCaring(), Car()->Sound->GetPlayed().Last());
            FObolonVanState Full = Whole();
            FObolonStashWindow W;
            W.Slots = UObolonVanSettings::Get().TrunkSlots;
            while (W.GetFree(Full.Trunk) > 0 && Full.Trunk.Has(TEXT("Metal")) < 4000) Full.Trunk.Add(TEXT("Metal"), 1);
            Car()->SetState(Full);
        }, After(.5f));
        Then([this, Car, Player, Give]
        {
            Give({{TEXT("Canister"), 1}});
            FObolonPanelPage Page;
            Car()->FillPage(Page);
            for (const FObolonPanelRow& Row : TArray<FObolonPanelRow>(Page.Rows[0])) if (Row.Id.ToString().StartsWith(TEXT("Canister"))) { Car()->Pick(0, Row.Id, true, Me()); break; }
            Check(TEXT("Багажник: 80 ячеек, больше не влезает"), Car()->GetState().Trunk.CountCells() <= 80 && Car()->GetState().Trunk.CountCells() > 78 && !Car()->GetState().Trunk.Has(TEXT("Canister")) && Player()->Inventory->Has(TEXT("Canister")) == 1 && Car()->GetCargoLook() == 2, FString::Printf(TEXT("занято %d, вид груза %d"), Car()->GetState().Trunk.CountCells(), Car()->GetCargoLook()));
            // Стена в полуметре за дверями.
            Prop(TEXT("Cube"), FVector::ZeroVector, FVector(10, 200, 240), FRotator(0, -89, 0))->SetActorLocation(Car()->Model->GetComponentTransform().TransformPosition(FVector(-315, 0, 120)));
        }, After(.3f));
        Then([this, Offer, Car]
        {
            FString Text;
            FObolonInteractionData D;
            Car()->GetInteractionData(Me(), D);
            const bool bRoom = Car()->Care->HasRoom(Me());
            Check(TEXT("Багажник: за кормой стена — двери не открыть"), !bRoom && !Car()->Care->Start(Me(), EObolonVanWork::Trunk), D.FailureText.ToString());
            ClearProps();
        }, After(.2f));
    }

    // ---------------------------------------------------------------- Запись
    if (Wanted(TEXT("Save")))
    {
        FObolonVanState Was = Whole(17.5f);
        Was.Engine = 45;
        Was.Body = 25;
        Was.bLeftOut = true;
        Was.Trunk.Add(TEXT("Metal"), 7);
        for (int32 I = 0; I < 3; ++I) { FObolonVanDent D; D.At = FVector(240, 10 * I, 90); D.Cell = 4 + I; Was.Dents.Add(D); }
        Stand(FVector(-20, -260, 0), FVector(0, -98, 130), Was);
        Then([this, R, Car, Player] { bAir = Player()->SaveGame(); R->Log = Car()->GetXY().ToString(); Car()->SetState(Whole()); Car()->SetAt(City->GetStops()[0] + FVector2D(0, 30), 10); bAir &= Player()->LoadGame(); }, Settled);
        Then([this, R, Car]
        {
            const auto& T = Car()->GetState();
            Check(TEXT("Запись: бак, мотор, кузов, фары, вмятины, багажник"), bAir && FMath::Abs(T.Fuel - 17.5f) < .01f && T.Engine == 45 && T.Body == 25 && T.bLeftOut && !T.bRightOut && T.Dents.Num() == 3 && T.Trunk.Has(TEXT("Metal")) == 7 && T.Trunk.CountCells() > 0,
                FString::Printf(TEXT("%.1f л, %.0f и %.0f %%, вмятин %d, железа %d, стоит в %s (было %s)"), T.Fuel, T.Engine, T.Body, T.Dents.Num(), T.Trunk.Has(TEXT("Metal")), *Car()->GetXY().ToString(), *R->Log));
            const FObolonVanState Old;
            Check(TEXT("Запись: старая — целая, десять литров, багажник пуст"), Old.Fuel == 10 && Old.Engine == 100 && Old.Body == 100 && !Old.Trunk.Stacks.Num(), TEXT(""));
            Car()->SetState(Whole());
        }, After(.5f));
        // Машина на точке возрождения: герой появляется рядом, вещи остаются в машине.
        Then([this, Car]
        {
            Car()->SetAt(City->GetPlaces()[0], -89);
            FObolonVanState St = Whole();
            St.Trunk.Add(TEXT("Metal"), 5);
            Car()->SetState(St);
            City->PlaceOnFoot(Me(), City->GetPlaces()[0] + FVector2D(12, 0), -89);
        }, Settled);
        Then([this, Car]
        {
            AObolonCharacter* Old = Me();
            PC->UnPossess();
            Old->Destroy();
            if (AGameModeBase* Mode = GetWorld()->GetAuthGameMode()) Mode->RestartPlayer(PC);
            Check(TEXT("Машина на точке возрождения не мешает появиться"), Me() != nullptr && Car()->GetState().Trunk.Has(TEXT("Metal")) == 5, Me() ? *Me()->GetActorLocation().ToCompactString() : TEXT("героя нет"));
            Car()->SetState(Whole());
        }, Settled);
    }
}
