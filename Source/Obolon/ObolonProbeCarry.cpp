#include "ObolonProbe.h"
#include "ObolonCarryCheck.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonHorse.h"
#include "ObolonExplore.h"
#include "ObolonInventory.h"
#include "ObolonMantle.h"
#include "ObolonMountComponent.h"
#include "ObolonRoll.h"
#include "ObolonScabbard.h"
#include "ObolonScooter.h"
#include "ObolonSlide.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/**
 * Оружие за спиной: Tools\MeasureJump.ps1 -Carry, отчёт в Saved/CarryProbe_60.txt. Меряет зазор между настоящими сетками оружия, героя и вещей:
 * стоя — во всех сочетаниях брони и рюкзака, в движении — присед, бег, спринт, прыжок, подкат, кувырок, подъёмы, седло, самокат, падение.
 * Не глубже 2 см внутри и не дальше 3 см в воздухе стоя (отведённое полой пальто — чуть дальше); на ходу оружие качается, поэтому там судится только глубина.
 */
using namespace ObolonProbe;

namespace ObolonProbeCarry
{
    struct FSet { const TCHAR* Name; TArray<FName> Gear; };
    static const TArray<FSet>& Sets()
    {
        static const TArray<FSet> S = {{TEXT("пальто"), {}}, {TEXT("куртка"), {TEXT("Jacket")}}, {TEXT("плащ"), {TEXT("CapeHood")}}, {TEXT("лёгкий жилет"), {TEXT("VestLight")}}, {TEXT("самодельный"), {TEXT("VestHomemade")}},
            {TEXT("тяжёлый"), {TEXT("VestHeavy"), TEXT("Helmet")}}, {TEXT("рюкзак"), {TEXT("Backpack")}}, {TEXT("рюкзачок"), {TEXT("BackpackSmall")}}, {TEXT("рюкзак и тяжёлый"), {TEXT("Backpack"), TEXT("VestHeavy")}}, {TEXT("рюкзак и лёгкий"), {TEXT("Backpack"), TEXT("VestLight")}},
            {TEXT("большой"), {TEXT("BackpackLarge")}}, {TEXT("большой и тяжёлый"), {TEXT("BackpackLarge"), TEXT("VestHeavy")}}};
        return S;
    }
    static void Wear(AObolonCharacter* Man, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods = {})
    {
        TArray<FObolonGearItem> Items;
        for (const FName G : Gear) if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(G)) Items.Add(FObolonGearItem::Make(A));
        Man->Equipment->SetItems(Items);
        UObolonArsenal* A = Man->Arsenal;
        TArray<FGuid> All;
        for (const FObolonSlot& S : A->GetSlots()) All.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : All) A->TakeInstance(Id, Out);
        if (AObolonPlayer* Own = AObolonPlayer::Get(Man)) Own->Inventory->bUnlimited = true; // второе крепление покупают, а проверять надо оба ствола
        for (const FString& Id : Ids)
        {
            UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(*Id));
            if (!W) continue;
            FObolonWeaponInstance I = FObolonWeaponInstance::Make(W, 92);
            I.CurrentAmmo = W->MagazineSize;
            for (const FName M : Mods) if (const UObolonWeaponAttachment* Part = UObolonGearLibrary::Get()->FindAttachment(M); Part && Part->Fits(W)) I.InstalledAttachments.Add(M);
            A->AddInstance(I, false);
        }
        A->EquipSpecial(nullptr);
    }
    /** Худшее по каждому оружию за сцену. */
    struct FSeen
    {
        TMap<FString, ObolonCarryCheck::FFit> Worst;
        TMap<FString, float> DeepAt, RideAt, AsideAt, PackAt;
        int32 Frames = 0;
        float Seated = 0; // раньше ещё садится: ствол переезжает со спины, пределы лошади не в счёт
        void Look(const AObolonCharacter* Man, float T)
        {
            ++Frames;
            for (const ObolonCarryCheck::FFit& F : ObolonCarryCheck::Measure(Man))
            {
                ObolonCarryCheck::FFit* W = Worst.Find(F.Name);
                if (!W) { ObolonCarryCheck::FFit& New = Worst.Add(F.Name, F); DeepAt.Add(F.Name, T); if (T < Seated) { New.Aside = New.Pack = New.Loop = New.Lean = 0; if (New.Ride < 1e5f) New.Ride = 9.9e4f; } continue; }
                W->Air = FMath::Max(W->Air, F.Air);
                W->Top = FMath::Max(W->Top, F.Top);
                W->Arm = FMath::Max(W->Arm, F.Arm);
                if (T >= Seated && F.Pack > W->Pack) { W->Pack = F.Pack; PackAt.Add(F.Name, T); }
                if (T >= Seated) { W->Loop = FMath::Max(W->Loop, F.Loop); W->Lean = FMath::Max(W->Lean, F.Lean); }
                if (T >= Seated && F.Ride < W->Ride) { W->Ride = F.Ride; W->RideAt = F.RideAt; RideAt.Add(F.Name, T); }
                if (T >= Seated && FMath::Abs(F.Aside) > FMath::Abs(W->Aside)) { W->Aside = F.Aside; AsideAt.Add(F.Name, T); }
                if (F.Deep > W->Deep) { const ObolonCarryCheck::FFit Old = *W; *W = F; W->Air = Old.Air; W->Top = Old.Top; W->Arm = Old.Arm; W->Ride = Old.Ride; W->RideAt = Old.RideAt; W->Aside = Old.Aside; W->Pack = Old.Pack; W->Loop = Old.Loop; W->Lean = Old.Lean; DeepAt.Add(F.Name, T); }
            }
        }
        /** MostPack — не дальше от рюкзака и от своей петли. */
        FString Say(float MostDeep, float MostAir, bool& bOk, float MostTop = 0, float MostPack = 1e9f) const
        {
            FString Out;
            bOk = Worst.Num() > 0;
            for (const auto& P : Worst)
            {
                const ObolonCarryCheck::FFit& F = P.Value;
                bOk &= F.Deep <= MostDeep && F.Air <= MostAir + FMath::Min(2.f, F.Room * .3f) && F.Top < MostTop && F.Ride > .5f && F.Loop <= 2;
                // В седле у рюкзака ствол прижат к его боку и почти отвесен; без рюкзака висит наискось, и дуло не должно торчать в сторону.
                const bool bBeside = MostPack < 1e8f && !F.bHip && !F.bCase && F.Pack > 0;
                bOk &= bBeside ? F.Pack <= MostPack && F.Lean <= 10 : F.Ride > 1e5f || FMath::Abs(F.Aside) <= 28;
                Out += FString::Printf(TEXT("%s%s внутрь %.1f (%s%s %.0f,%.0f,%.0f; %.2f с), в руку %.1f, до тела %.1f, до затылка %.0f, ближе всего %.0f,%.0f,%.0f, отведено на %.1f°"), Out.IsEmpty() ? TEXT("") : TEXT("; "), *F.Name, F.Deep, F.bGear ? *(F.Thing + TEXT(", ")) : TEXT(""), F.Limb, F.At.X, F.At.Y, F.At.Z, DeepAt.FindRef(P.Key), F.Arm, F.Air, F.Top, F.AirAt.X, F.AirAt.Y, F.AirAt.Z, F.Room);
                if (F.Pack > 0) Out += FString::Printf(TEXT(", до рюкзака %.1f (%.2f с), до петли %.1f, от отвесной %.0f°"), F.Pack, PackAt.FindRef(P.Key), F.Loop, F.Lean);
                if (F.Ride < 1e5f) Out += FString::Printf(TEXT(", до лошади %.1f (%.0f,%.0f,%.0f; %.2f с), дуло вбок %.1f (%.2f с)"), F.Ride, F.RideAt.X, F.RideAt.Y, F.RideAt.Z, RideAt.FindRef(P.Key), F.Aside, AsideAt.FindRef(P.Key));
            }
            return Out + FString::Printf(TEXT(" — кадров %d"), Frames);
        }
    };
}
using namespace ObolonProbeCarry;

void ObolonCarryWear(AObolonCharacter* Man, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods) { Wear(Man, Gear, Ids, Mods); }
/** -Scene=слово — только сцены с этим словом в названии. */
bool ObolonCarryWanted(const FString& Name)
{
    static const FString Only = [] { FString S; FParse::Value(FCommandLine::Get(), TEXT("HandsOnly="), S); return S; }();
    return Only.IsEmpty() || Name.Contains(Only);
}

void AObolonProbe::AddCarryChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("CarryProbe_%d.txt"), Fps);
    const TArray<TArray<FString>> Pairs = {{TEXT("AK47"), TEXT("Kar98k")}, {TEXT("Saiga"), TEXT("AK47")}, {TEXT("VulkanM"), TEXT("Hopak")}, {TEXT("Kar98k"), TEXT("Saiga")}, {TEXT("Hopak"), TEXT("VulkanM")}, {TEXT("SawedOff"), TEXT("Saiga")}};
    Wait(1, [this] { Layout(0, 0); Place(-2500); });
    auto Stand = [this](const FString& Name, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods)
    {
        if (!ObolonCarryWanted(Name)) return;
        Wait(.9f, [this, Gear, Ids, Mods] { Wear(Me(), Gear, Ids, Mods); });
        Then([] {}, [this, Name](float)
        {
            FSeen S;
            S.Look(Me(), 0);
            bool bOk = false;
            const FString Text = S.Say(2, 3, bOk);
            Check(Name, bOk, Text);
            return true;
        });
    };
    for (const FSet& S : Sets()) for (const TArray<FString>& P : Pairs) Stand(FString::Printf(TEXT("Стоя, %s, %s + %s"), S.Name, *P[0], *P[1]), S.Gear, P, {});
    for (const FSet& S : {Sets()[0], Sets()[5], Sets()[6]}) for (const TArray<FString>& P : {Pairs[0], Pairs[2], Pairs[1]})
        Stand(FString::Printf(TEXT("С обвесом, %s, %s + %s"), S.Name, *P[0], *P[1]), S.Gear, P, {TEXT("Optic"), TEXT("SilencerRifle"), TEXT("MagExtended"), TEXT("Laser"), TEXT("GripVertical")});

    // В движении.
    struct FMove { const TCHAR* Name; float From; float Seconds; TFunction<void()> Begin; TFunction<void(float)> Each; };
    const TArray<FMove> Moves = {
        {TEXT("присед"), -2500, 1.4f, [this] { Key(EKeys::LeftControl, true); }, nullptr},
        {TEXT("присед на ходу"), -2500, 2, [this] { Key(EKeys::LeftControl, true); Key(EKeys::W, true); }, nullptr},
        {TEXT("бег"), -3500, 2, [this] { Key(EKeys::W, true); }, nullptr},
        {TEXT("спринт и прыжок"), -3900, 2.6f, [this] { bJumped = false; Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this](float T) { if (!bJumped && T > 1.3f) { bJumped = true; Tap(EKeys::SpaceBar); } }},
        {TEXT("подкат"), -3900, 3, [this] { bJumped = false; Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this](float T) { if (!bJumped && T > 1.3f) { bJumped = true; Tap(EKeys::C); } }},
        {TEXT("кувырок"), -2500, 3.2f, [this] { bJumped = bAir = false; Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this](float) { AObolonCharacter* Man = Me(); if (!bJumped && Man->GetActorLocation().X > -1700) { bJumped = true; Tap(EKeys::SpaceBar); } if (bJumped && !bAir && Man->GetVelocity().Z < -200) { bAir = true; Tap(EKeys::C); } }},
        {TEXT("край 110 см"), -50, 2, [this] { Layout(0, 110); Tap(EKeys::SpaceBar); }, nullptr},
        {TEXT("край 193 см"), -50, 2.4f, [this] { Layout(0, 193); Tap(EKeys::SpaceBar); }, nullptr}};
    for (const int32 Which : {0, 5, 6, 7, 9, 10}) for (const TArray<FString>& P : {Pairs[0], Pairs[4], Pairs[5]}) for (const FMove& M : Moves)
    {
        const FSet& S = Sets()[Which];
        // Броня с рюкзаком и большой рюкзак — на бегу, на одной паре.
        if (Which > 6 && ((M.Name[0] != TEXT('б') && M.Name[0] != TEXT('с')) || !(P == Pairs[0]))) continue;
        const FString Name = FString::Printf(TEXT("В движении, %s, %s, %s + %s"), M.Name, S.Name, *P[0], *P[1]);
        if (!ObolonCarryWanted(Name)) continue;
        const TSharedRef<FSeen> See = MakeShared<FSeen>();
        Wait(.8f, [this, S, P, M] { ClearProps(); Layout(0, 0); Place(M.From); Wear(Me(), S.Gear, P); });
        Then(M.Begin, [this, See, M, Name, Beat = 0](float T) mutable
        {
            if (M.Each) M.Each(T);
            if (++Beat % 5 == 0) See->Look(Me(), T);
            if (T < M.Seconds) return false;
            bool bOk = false;
            const FString Text = See->Say(M.Name[0] == TEXT('к') && M.Name[1] == TEXT('у') ? 3 : 2, 1e9f, bOk); // в кувырке спина сгибается к самому оружию
            Check(Name, bOk, Text);
            ReleaseAll();
            return true;
        });
    }
    // В седле, на самокате и когда падает убитым. У лошади чехол уже занят: оба ствола остаются на спине.
    for (const TCHAR* Seat : {TEXT("лошадь"), TEXT("самокат"), TEXT("падение")}) for (const int32 Which : {0, 5, 6, 7, 9, 10}) for (const TArray<FString>& P : {Pairs[0], Pairs[2], Pairs[5]})
    {
        const FSet& S = Sets()[Which];
        if (Which > 6 && (Seat[0] == TEXT('п') || P == Pairs[5])) continue;
        const FString Name = FString::Printf(TEXT("В седле, %s, %s, %s + %s"), Seat, S.Name, *P[0], *P[1]);
        if (!ObolonCarryWanted(Name)) continue;
        const bool bHorse = Seat[0] == TEXT('л'), bFalls = Seat[0] == TEXT('п');
        const TSharedRef<FSeen> See = MakeShared<FSeen>();
        if (bHorse) See->Seated = 1.6f; // к этому времени оружие уже перешло на место для седла
        const TSharedRef<TWeakObjectPtr<AActor>> Ride = MakeShared<TWeakObjectPtr<AActor>>();
        Wait(.8f, [this, S, P, bHorse] { ClearProps(); Layout(0, 0); Place(bHorse ? -7000 : -2500); Wear(Me(), S.Gear, P); });
        Then([this, Ride, bHorse, bFalls]
        {
            if (bFalls) { Me()->Stats->Damage(1000); return; }
            FActorSpawnParameters How;
            How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            *Ride = GetWorld()->SpawnActor<AActor>(bHorse ? AObolonHorseCharacter::StaticClass() : AObolonScooterPawn::StaticClass(), Me()->GetActorLocation() + FVector(0, 130, 10), FRotator::ZeroRotator, How);
            if (const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(Ride->Get()); H && H->GetCase()) H->GetCase()->SetItem(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("AK47")), 92));
            Me()->Mount->TryMount(Ride->Get());
        }, [this, See, Ride, Name, bFalls, bHorse, bPack = S.Gear.ContainsByPredicate([](FName N) { return N.ToString().StartsWith(TEXT("Backpack")); }), Beat = 0, bLeapt = false](float T) mutable
        {
            // Верхом: шаг и рысь, потом галоп и прыжок.
            const float End = bFalls ? 1.4f : bHorse ? 9 : 5;
            if (!bFalls && T > 2 && T < End) Key(EKeys::W, true);
            if (bHorse && T > 4.5f && T < End) Key(EKeys::LeftShift, true);
            if (bHorse && T > 7 && !bLeapt) { bLeapt = true; Tap(EKeys::SpaceBar); }
            if (++Beat % 5 == 0) See->Look(Me(), T);
            if (T < End) return false;
            bool bOk = false;
            const FString Text = See->Say(bFalls ? 8 : 2, 1e9f, bOk, bHorse && bPack ? 16 : 3, bHorse ? 2 : 1e9f); // в седле голова наклонена; у рюкзака длинный ствол стоит выше, сбоку от затылка; упавшее тело складывается как придётся
            Check(Name, bOk && (bFalls || Me()->Mount->IsMounted()), Text);
            ReleaseAll();
            if (!bFalls) Me()->Mount->TryDismount();
            return true;
        });
        const TSharedRef<TWeakObjectPtr<AObolonCharacter>> Old = MakeShared<TWeakObjectPtr<AObolonCharacter>>();
        Then([this, Old] { *Old = Me(); }, [this, Ride, Old, bFalls](float T)
        {
            if (bFalls) return (Me() && Me() != Old->Get() && T > 1) || T > 8; // ждёт нового героя
            if (T < 2) return false;
            if (Ride->IsValid()) (*Ride)->Destroy();
            return true;
        });
    }
    AddDrawChecks();
    AddCaseChecks();
}
