// Аванпосты: -ProbePart=Outpost — правила места и тихий проход, OutpostNight — смешанный, OutpostDay — бой и что даёт зачистка. Пилот проходится тремя способами:
//   тихо — пролом на востоке, люк под стеной, сталевое хранилище изнутри;  с боем — ворота, все этажи, ключ со старшего;
//   смешанно — ночью заглушить генератор, потом бой тихой винтовкой и взрыв вместо ключа. Описание: Docs/World/Outposts.md.
#include "ObolonProbePass.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonMedicine.h"
#include "ObolonMount.h"
#include "ObolonNpc.h"
#include "ObolonRider.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonOutpost
{
    using namespace ObolonYard;
    static const FPlace Pilot = {TEXT("OP1.Zone"), TEXT("OP1."), FVector2D(-380.5, 112)};
    static const TCHAR *Main = TEXT("OP1.Box.Main"), *Vault = TEXT("OP1.Door.Vault"), *Hatch = TEXT("OP1.Hatch"), *Climb = TEXT("OP1.Hatch.In"), *Boss = TEXT("OP1.Man.Boss"), *Generator = TEXT("OP1.Generator"), *VaultKey = TEXT("KeyVault1");
    static const FVector2D Street(-404, 137), East(-380.5, 107.4), Breach(-390.6, 103), ByHatch(-392.9, 100.6), Back(-397.1, 85.6);
    // Ночью: откуда снять заднего дозорного через пролом и угол генераторной, откуда видны обе двери.
    static const FVector2D Ambush(-386.4, 103.3), Corner(-398.3, 90.6);
    static constexpr int32 People = 8;

    static AObolonGuard* Man(UWorld* W, const TCHAR* Id) { return Cast<AObolonGuard>(Thing(W, Id)); }
    /** Патроны во всех стволах, что при герое. */
    static int32 Loaded(const AObolonCharacter* Who) { int32 N = 0; for (const FObolonSlot& S : Who->Arsenal->GetSlots()) N += S.Item.CurrentAmmo; return N; }
    /** Всё, что лежит в сумке: патроны и бинты считаются отдельно. */
    static int32 Rounds(const UObolonInventory* B) { int32 N = 0; for (const TCHAR* A : {TEXT("AmmoRifle"), TEXT("AmmoLight"), TEXT("AmmoPistol"), TEXT("AmmoMagnum"), TEXT("AmmoShell"), TEXT("AmmoHeavy")}) N += B->GetRounds(FName(A)); return N; }
    static int32 Aid(const UObolonInventory* B) { return B->Has(TEXT("Bandage")) + B->Has(TEXT("Medkit")); }
    static bool Off(const FVector2D& M) { return M.X < -418.6 || M.X > -391.4 || M.Y < 83.4 || M.Y > 116.6; }
    static FString Row(UWorld* W)
    {
        FString R;
        for (TActorIterator<AObolonGuard> It(W); It; ++It) if (Ours(*It)) R += FString::Printf(TEXT(" %s %.0f,%.0f,%.0f %d%s"), *It->GetId().ToString().RightChop(8), It->GetActorLocation().X / 100, It->GetActorLocation().Y / 100, It->GetActorLocation().Z / 100, int32(ModeOf(*It)), It->IsDead() ? TEXT("x") : TEXT(""));
        return R;
    }
}

void AObolonProbe::AddOutpostChecks(const TCHAR* Way)
{
    using namespace ObolonOutpost;
    struct FMemory { double Real = 0; int32 Rounds = 0, Aid = 0, Spent = 0, Used = 0, N = 0; float A = 0, B = 0; bool bOk = false; TMap<FName, int32> Left; };
    TSharedRef<FMemory> Mem = MakeShared<FMemory>();
    auto Bag = [this] { return AObolonPlayer::Get(this)->Inventory; };
    auto Here = [this] { return FVector2D(Me()->GetActorLocation()) / 100; };
    auto Ready = [this](float T)
    {
        int32 Alive = 0, Awake = 0; bool b = false;
        Tally(GetWorld(), Alive, Awake, b);
        const AObolonGuardZone* Z = Zone(GetWorld());
        return (!City->IsHolding() && T > 1.5f && Z && Z->IsReady() && (Z->IsCleared() || (Alive && Awake >= Alive - 1)) && Thing(GetWorld(), Main)) || Late(T);
    };
    // Груз со склада и второй автомат в карманы брюк не поместятся: без рюкзака и разгрузки сюда не ходят.
    auto Wear = [this](std::initializer_list<const TCHAR*> Ids)
    {
        TArray<FObolonGearItem> Items;
        for (const TCHAR* G : Ids) if (const UObolonArmor* Armor = UObolonGearLibrary::Get()->FindArmor(FName(G))) Items.Add(FObolonGearItem::Make(Armor));
        Me()->Equipment->SetItems(Items);
    };
    auto Arm = [this, Bag, Wear](const TCHAR* Id, bool bMore = true)
    {
        if (bMore) Wear({TEXT("VestLight"), TEXT("Helmet"), TEXT("Jacket"), TEXT("Rig"), TEXT("BackpackLarge")}); // сначала места, потом вещи
        UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(Id));
        Me()->Arsenal->AddInstance(FObolonWeaponInstance::Make(W, 95), true);
        if (!bMore) return; // второй ствол стреляет тем же патроном, а лишнее заняло бы место для добычи
        Bag()->AddRounds(W->AmmoType, 180, 240);
        Bag()->Add(TEXT("Bandage"), 5);
        Bag()->Add(TEXT("Medkit"), 3);
    };
    auto Again = [this, Ready] { Then([this] { ReleaseAll(); AObolonPlayer::Get(this)->LoadGame(); }, Ready); };
    // Карманы не бездонные, а в ящике кроме награды лежит ещё и случайное: груз взят, когда ящик открыт и ничего из остатка больше не помещается.
    // Талоны места не занимают, поэтому нетронутый ящик этому условию не отвечает никогда.
    auto Rest = [this] { const auto* C = Cast<AObolonLootContainer>(Thing(GetWorld(), Main)); return C ? C->GetItems() : TMap<FName, int32>(); };
    auto Opened = [this] { const auto* C = Cast<AObolonLootContainer>(Thing(GetWorld(), Main)); return C && (C->GetState() == EObolonContainerState::Open || C->GetState() == EObolonContainerState::Empty || C->GetState() == EObolonContainerState::Searched); };
    auto Took = [this, Bag, Rest, Opened] { if (!Opened()) return false; for (const auto& P : Rest()) if (Bag()->Room(P.Key) > 0) return false; return true; };
    auto Same = [Mem, Rest, Opened] { return Opened() && Rest().OrderIndependentCompareEqual(Mem->Left); }; // остаток ждёт там, где его оставили
    auto Say = [Rest] { FString Out; for (const auto& P : Rest()) Out += FString::Printf(TEXT(" %s:%d"), *P.Key.ToString(), P.Value); return Out.IsEmpty() ? FString(TEXT(" ничего")) : Out; };

    // ---- Правила места.
    Then([this, Mem] { Now = Pilot; Mem->Real = FPlatformTime::Seconds(); City->SetHours(12); City->PlaceOnFoot(Me(), Street, -90); Me()->Arsenal->Stow(TEXT("Probe"), true); }, Ready);
    Then([this, Mem]
    {
        int32 Alive = 0, Awake = 0; bool bAlarm = false;
        Tally(GetWorld(), Alive, Awake, bAlarm);
        AObolonGuardZone* Z = Zone(GetWorld());
        Check(TEXT("Аванпост живёт: люди на местах, сетка путей готова"), Alive == People && Z && Z->IsReady() && !bAlarm, FString::Printf(TEXT("людей %d, точек сетки %d, до готовности %.1f с;%s"), Alive, Z ? Z->GetGrid().Num() : 0, FPlatformTime::Seconds() - Mem->Real, *Row(GetWorld())));
        FString Bad;
        if (Z)
        {
            const FVector From(Breach * 100, City->GroundZ(Breach));
            for (const TCHAR* Id : {TEXT("OP1.Generator"), TEXT("OP1.Rack"), TEXT("OP1.Box.Safe"), TEXT("OP1.Radio"), TEXT("OP1.Rest"), TEXT("OP1.Box.Cellar1"), TEXT("OP1.Box.Food2"), TEXT("OP1.Lamp.Roof"), TEXT("OP1.Box.Load")})
            {
                TArray<FVector> Path;
                const AActor* A = Thing(GetWorld(), Id);
                if (!A || !Z->GetGrid().FindPath(From, A->GetActorLocation(), Path) || Path.IsEmpty() || FVector::Dist2D(Path.Last(), A->GetActorLocation()) > 190 || FMath::Abs(Path.Last().Z - A->GetActorLocation().Z) > 175)
                    Bad += FString::Printf(TEXT(" %s%s"), Id, A && !Path.IsEmpty() ? *FString::Printf(TEXT("(%s)"), *(Path.Last() - A->GetActorLocation()).ToCompactString()) : TEXT("(нет)"));
            }
        }
        Check(TEXT("С улицы пешком дойти до всех комнат, подвала и крыши"), Bad.IsEmpty(), Bad.IsEmpty() ? TEXT("да") : Bad);
        // Каждый из трёх входов — настоящий вход: с крыльца внутрь коротким путём, а не в обход через соседний.
        FString Shut;
        for (const TCHAR* Id : {TEXT("OP1.Door.Main"), TEXT("OP1.Door.West"), TEXT("OP1.Door.North")})
        {
            const auto* D = Cast<AObolonDoor>(Thing(GetWorld(), Id));
            if (!D || !Z) { Shut += FString::Printf(TEXT(" %s(нет)"), Id); continue; }
            float Wide = 0;
            const FVector M = D->GetMiddle(Wide), House(-40050, 9400, M.Z), N = D->GetActorForwardVector() * (((House - M) | D->GetActorForwardVector()) > 0 ? 1 : -1);
            const FVector In(M.X + N.X * 100, M.Y + N.Y * 100, 722), Out(M.X - N.X * 210, M.Y - N.Y * 210, City->GroundZ(FVector2D(M - N * 210) / 100) + 20);
            TArray<FVector> Path;
            double Long = 0;
            const bool bWay = Z->GetGrid().FindPath(Out, In, Path);
            for (int32 I = 0; I < Path.Num(); ++I) Long += FVector::Dist(Path[I], I ? Path[I - 1] : Out);
            if (bWay && Long < 500) continue;
            FHitResult Hit;
            FCollisionQueryParams Q(TEXT("ObolonEntrance"), false, Me());
            Q.AddIgnoredActor(D);
            const bool bHit = GetWorld()->SweepSingleByChannel(Hit, FVector(Out.X, Out.Y, 722 + 118), In + FVector(0, 0, 118), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(27, 88), Q);
            Shut += FString::Printf(TEXT(" %s(путь %.0f см, мешает %s в %s)"), Id, Long, bHit ? *GetNameSafe(Hit.GetComponent()) : TEXT("-"), *Hit.ImpactPoint.ToCompactString());
        }
        Check(TEXT("Три входа в дом: в каждый можно войти с улицы"), Shut.IsEmpty(), Shut.IsEmpty() ? TEXT("да") : Shut);
        for (const TCHAR* Id : {TEXT("OP1.Storage"), TEXT("OP1.Rest"), TEXT("OP1.Trade")})
        {
            FObolonInteractionData D;
            if (const auto* U = Cast<IObolonUsable>(Thing(GetWorld(), Id))) U->GetInteractionData(Me(), D);
            Mem->N += !D.bEnabled;
        }
        Check(TEXT("Пока место занято, хранилище, отдых и обмен закрыты"), Mem->N == 3, FString::Printf(TEXT("закрыто %d из 3"), Mem->N));
        Check(TEXT("Свет держится на щитке и генераторе: без любого из них гаснет всё"), Dark(this, Pilot.Guards), TEXT("щиток, генератор"));
        AObolonPlayer::Get(this)->SaveGame();
        // Поднятая и забытая тревога: такое место загрузка ставит заново, а нетронутых людей оставляет.
        if (Z) Z->Resent();
    }, [](float T) { return T > .3f; });
    Again();
    Then([this]
    {
        AObolonGuardZone* Z = Zone(GetWorld());
        int32 N = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) N += Ours(*It) && Z && It->GetZone() == Z && Z->GetGuards().Contains(*It);
        Check(TEXT("После загрузки место помнит всех своих людей, а они его"), N == People, FString::Printf(TEXT("%d из %d"), N, People));
    }, [](float T) { return T > .3f; });

    // ---- 1. Тихо, днём, без оружия в руках: пролом, люк, хранилище и обратно.
    if (!*Way)
    {
        TSharedRef<FPass> P = MakeShared<FPass>();
        Then([this, Wear] { Wear({TEXT("Jacket"), TEXT("Backpack")}); City->PlaceOnFoot(Me(), East, 180); }, Ready);
        Then([this, P] { Key(EKeys::C, true); }, [this, P, Here, Took](float T)
        {
            PassFrame(*P);
            UWorld* W = GetWorld();
            int32 Alive = 0, Awake = 0;
            Tally(W, Alive, Awake, P->bAlarm);
            const float Spot = W->GetSubsystem<UObolonStealthSubsystem>()->GetDetection();
            P->Worst = FMath::Max(P->Worst, Spot);
            P->Lowest = FMath::Min(P->Lowest, Me()->Stats->GetHealth());
            bool bFree = Spot < 10;
            FString Eyes;
            for (TActorIterator<AObolonGuard> It(W); It; ++It)
            {
                if (!Ours(*It) || It->IsDead()) continue;
                bFree &= ModeOf(*It) == EObolonGuardMode::Patrol;
                const float Turned = It->GetVelocity().Size2D() > 40 ? .35f : -.25f;
                const bool bWas = bFree;
                for (const FVector2D& M : {Breach, ByHatch})
                {
                    const FVector Way(M * 100, City->GroundZ(M) + 90);
                    if (FVector::Dist(It->GetActorLocation(), Way) < 900) bFree &= !ObolonCombat::IsClear(W, It->GetPawnViewLocation(), Way, *It, Me()); // рядом и без стены между ними
                    bFree &= (It->GetActorForwardVector() | (Way - It->GetActorLocation()).GetSafeNormal2D()) < Turned || !ObolonCombat::IsClear(W, It->GetPawnViewLocation(), Way, *It, Me());
                }
                // Обходчик на той же стороне двора успеет обернуться, пока герой идёт к пролому: переждать, пока он уйдёт за угол.
                // И не выходить, когда кто-то идёт сюда из-за дома: через несколько секунд он увидит пролом.
                const FVector2D To = Breach * 100 - FVector2D(It->GetActorLocation());
                const FBox2D House(FVector2D(-40600, 8700), FVector2D(-39200, 10100));
                if (P->Waited < 90 && FMath::Abs(It->GetActorLocation().Z - City->GroundZ(Breach) - 90) < 250 && !House.IsInside(FVector2D(It->GetActorLocation())))
                {
                    if (To.Size() < 2200) bFree &= !ObolonCombat::IsClear(W, It->GetPawnViewLocation(), FVector(Breach * 100, City->GroundZ(Breach) + 90), *It, Me());
                    if (To.Size() < 1900) bFree &= (FVector2D(It->GetVelocity()) | To.GetSafeNormal()) < -40;
                }
                if (bWas && !bFree) Eyes = It->GetId().ToString().RightChop(8);
            }
            if (P->bAlarm || T > P->Said + 5) { P->Said = T; UE_LOG(LogTemp, Verbose, TEXT("Outpost: %.0f s stage %d at %.1f %.1f %.1f seen %.0f, watched by %s |%s"), T, P->Stage, Here().X, Here().Y, Me()->GetActorLocation().Z / 100, Spot, *Eyes, *Row(W)); }
            if (P->bAlarm || T > 300 || P->IsStuck(Me()->GetActorLocation(), T, P->Stage == 4 || !P->Stage ? 150 : 25)) return true;
            const bool bInside = Me()->GetActorLocation().Z < 580;
            switch (P->Stage)
            {
            case 0: P->Waited += W->GetDeltaSeconds(); if (bFree && T > 2) { P->Stage = 1; P->Waited = 0; } return false;
            case 1:
                if (Spot > 45) { ++P->Hides; P->Stage = 5; return false; }
                if (PassGo(*P, ByHatch, false)) { P->Stage = 2; P->Beat = 0; }
                return false;
            case 2:
                PassUse(*P, Thing(W, Hatch));
                if (bInside) { PassKey(*P, EKeys::E, false); P->Stage = 3; P->Beat = P->Stand = 0; }
                return false;
            case 3:
                if ((P->Stand += W->GetDeltaSeconds()) < 1.2f) { P->Cover = Me()->GetActorLocation() - FVector(0, 0, Me()->GetSimpleCollisionHalfHeight()); return false; }
                if (AActor* A = Thing(W, Main)) PassTake(*P, A, A->GetActorLocation(), 120);
                if (Took()) { PassKey(*P, EKeys::E, false); AObolonPlayer::Get(this)->ClosePanel(); P->Stage = 4; P->Beat = 0; }
                return false;
            case 4:
                if (!bInside) { PassKey(*P, EKeys::E, false); P->Stage = 6; P->Stand = 0; return false; }
                P->Waited += W->GetDeltaSeconds();
                // Обратно туда, где спустился, прямо через комнату: за запертой дверью сетки путей нет, маршрут начался бы по ту сторону стены.
                if (const FVector Home = P->Cover - Me()->GetActorLocation(); Home.Size2D() > 45 && P->Beat <= 0)
                {
                    Cast<APlayerController>(Me()->GetController())->SetControlRotation(FRotator(-6, Home.Rotation().Yaw, 0));
                    PassKey(*P, EKeys::W, true);
                    return false;
                }
                PassKey(*P, EKeys::W, false);
                if (!bFree && P->Beat <= 0) return false; // прислушаться у люка
                PassUse(*P, Thing(W, Climb));
                return false;
            case 5: if (PassGo(*P, East, false) && Spot < 5) P->Stage = 0; return false;
            default: return (P->Stand += W->GetDeltaSeconds()) > 1 && PassGo(*P, East, false);
            }
        });
        Then([this, P, Here, Took, Say]
        {
            ReleaseAll();
            int32 Alive = 0, Awake = 0;
            Tally(GetWorld(), Alive, Awake, P->bAlarm);
            const auto* D = Cast<AObolonDoor>(Thing(GetWorld(), Vault));
            Check(TEXT("Тихо: сейф взят через люк, стальная дверь не тронута, тревоги не было"), P->Stage == 6 && Took() && Off(Here()) && !P->bAlarm && Alive == People && D && D->GetState() == EObolonDoorState::Locked && P->Lowest > 99,
                FString::Printf(TEXT("наибольшее внимание %.0f из 100, прятался %d, этап %d, место %.1f %.1f, живых %d, груз %s, в ящике осталось:%s"), P->Worst, P->Hides, P->Stage, Here().X, Here().Y, Alive, Took() ? TEXT("взят") : TEXT("не взят"), *Say()));
        }, [](float T) { return T > .5f; });
    }

    // ---- 2 и 3. Ночью — сначала генератор, потом бой, и дверь вышибает взрыв; днём — с боем через ворота.
    for (const bool bNight : {true, false})
    {
        if (FCString::Strcmp(Way, bNight ? TEXT("Night") : TEXT("Day"))) continue;
        TSharedRef<FPass> P = MakeShared<FPass>();
        // Погиб — загрузить и попробовать снова, как всякий игрок, но не больше двух раз. Застрял или не успел — это уже ошибка, её не повторяют.
        TSharedRef<int32> Deaths = MakeShared<int32>(0);
        TSharedRef<bool> bOver = MakeShared<bool>(false);
        for (int32 Try = 0; Try < 3; ++Try)
        {
        Then([this, bOver] { if (*bOver) return; ReleaseAll(); AObolonPlayer::Get(this)->LoadGame(); }, [Ready, bOver](float T) { return *bOver || Ready(T); });
        Then([this, P, Mem, bNight, Arm, Bag, bOver]
        {
            if (*bOver) return;
            *P = FPass();
            City->SetHours(bNight ? 1 : 12);
            City->PlaceOnFoot(Me(), bNight ? Ambush + FVector2D(5, 3) : Street, bNight ? 180 : -90);
            Me()->Arsenal->Unstow(TEXT("Probe"));
            // Ночью два ствола: тихий для двора и автомат для дома.
            Arm(TEXT("AK47"));
            if (bNight) Arm(TEXT("Hopak"), false);
            Me()->Stats->Refill();
            Mem->Rounds = Rounds(Bag()) + Loaded(Me()); Mem->Aid = Aid(Bag());
        }, [Ready, bOver](float T) { return *bOver || Ready(T); });
        Then([this, P, bNight, bOver] { if (*bOver) return; P->Stage = bNight ? 8 : 2; if (bNight) Key(EKeys::C, true); }, [this, P, Mem, bNight, Took, Here, Bag, bOver](float T)
        {
            if (*bOver) return true;
            PassFrame(*P);
            UWorld* W = GetWorld();
            if (Me()->Stats->GetHealth() <= 0 || T > 560 || (P->Stage != 8 && P->IsStuck(Me()->GetActorLocation(), T, 45))) return true; // в засаде стоят и не застряв
            int32 Alive = 0, Awake = 0;
            Tally(W, Alive, Awake, P->bAlarm);
            if (T > P->Said + 5) { P->Said = T; UE_LOG(LogTemp, Verbose, TEXT("Outpost: %.0f s stage %d at %.1f %.1f %.1f alive %d |%s"), T, P->Stage, Here().X, Here().Y, Me()->GetActorLocation().Z / 100, Alive, *Row(W)); }
            switch (P->Stage)
            {
            case 8: // задний дозорный ходит один: снять его тихой винтовкой, когда он встанет у пролома
            {
                AObolonGuard* B = Man(W, TEXT("OP1.Man.Back"));
                const bool bDone = !B || B->IsDead() || P->bAlarm || (P->Worst += W->GetDeltaSeconds()) > 120;
                if (!bDone && !PassWalk(*P, FVector(Ambush * 100, City->GroundZ(Ambush)), false, 45)) return false;
                FTransform Head;
                const bool bSees = !bDone && FVector::Dist2D(B->GetActorLocation(), Me()->GetActorLocation()) < 1300 && B->GetVelocity().Size2D() < 30 && B->GetFigure() && B->GetFigure()->FindBone(TEXT("head"), Head)
                    && ObolonCombat::IsClear(W, Me()->GetPawnViewLocation(), Head.GetLocation(), Me(), B);
                PassKey(*P, EKeys::RightMouseButton, bSees);
                if (bSees) Me()->LookAt(Head.GetLocation() + FVector(0, 0, 6));
                P->Beat = bSees ? P->Beat + W->GetDeltaSeconds() : 0;
                PassKey(*P, EKeys::LeftMouseButton, bSees && P->Beat > .7f && FMath::Fmod(P->Beat, .5f) < .1f);
                if (bDone) { P->Stage = 0; P->Worst = P->Beat = 0; P->Leg = 0; }
                return false;
            }
            case 0: // к генератору через чёрный ход; заметили — значит, бой начнётся раньше
            {
                const auto* G = Cast<AObolonGenerator>(Thing(W, Generator));
                // Через чёрный ход: у крыльца светло, и там его видно от костра.
                const FVector2D BackWay[] = {FVector2D(-391.4, 90.5), Back};
                if (P->Leg < int32(UE_ARRAY_COUNT(BackWay))) { if (PassWalk(*P, FVector(BackWay[P->Leg] * 100, City->GroundZ(BackWay[P->Leg])), false, 90)) ++P->Leg; }
                else if (G && PassWalk(*P, G->GetActorLocation(), false, 135)) PassUse(*P, Thing(W, Generator));
                const bool bDark = G && G->GetState() == EObolonGeneratorState::Off;
                // Заметили у самого рубильника — дожать его: в темноте отбиваться легче.
                P->Stand += P->bAlarm ? W->GetDeltaSeconds() : 0;
                const bool bLate = P->bAlarm && (P->Stand > 4 || !G || FVector::Dist2D(G->GetActorLocation(), Me()->GetActorLocation()) > 350);
                if (bLate || bDark || (P->Worst += W->GetDeltaSeconds()) > 90) { 
                    PassKey(*P, EKeys::E, false);
                    Key(EKeys::C, false);
                    P->Hides = bDark;
                    // У генератора две двери и темно: держать их из угла, а не бежать двором навстречу всем сразу.
                    P->Stage = G && FVector::Dist2D(G->GetActorLocation(), Me()->GetActorLocation()) < 350 ? 9 : 1;
                    P->Beat = P->Stand = 0;
                }
                return false;
            }
            case 9:
                Now.Behind = Corner;
                if (PassWalk(*P, FVector(Corner * 100, 722), false, 40) || (P->Stand += W->GetDeltaSeconds()) > 5) { P->Stage = 2; P->Beat = P->Stand = 0; }
                return false;
            case 1: // не дошёл до генератора — отойти к пролому: там на него выйдут по одному
                if (PassGo(*P, Breach, true) || (P->Stand += W->GetDeltaSeconds()) > 8) { PassKey(*P, EKeys::LeftShift, false); P->Stage = 2; P->Beat = P->Stand = 0; }
                return false;
            case 2:
            {
                const UObolonWeapon* Gun = Me()->Arsenal->GetWeapon();
                const bool bAuto = Gun && Gun->bAutomatic;
                // Вблизи и против толпы одиночные не спасут.
                bool bLoud = false; // тихие одиночные — пока его не ищут всерьёз
                for (TActorIterator<AObolonGuard> It(W); It; ++It) bLoud |= Ours(*It) && !It->IsDead() && ModeOf(*It) >= EObolonGuardMode::Fight;
                if (!bAuto && Alive > 0 && (bLoud || Alive <= 6 || Nearest(W, Here()) < 14))
                {
                    for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::W}) PassKey(*P, K, false);
                    // Клавиша зависит от того, что герой носил раньше: берёт автомат по имени.
                    for (const FObolonSlot& S : Me()->Arsenal->GetSlots()) if (S.Item.WeaponID == TEXT("AK47")) { Me()->Arsenal->EquipInstance(FGuid(S.Item.InstanceID)); break; }
                    return false;
                }
                if (PassFight(*P, bAuto)) { P->Stage = bNight ? 5 : 3; P->Beat = 0; Mem->Spent = Mem->Rounds - Rounds(Bag()) - Loaded(Me()); Mem->Used = Mem->Aid - Aid(Bag()); }
                return false;
            }
            case 3: // ключ со старшего
            {
                AObolonGuard* B = Man(W, Boss);
                if (!B || Bag()->Has(VaultKey)) { PassKey(*P, EKeys::E, false); P->Stage = 4; P->Beat = 0; return false; }
                FTransform Hips;
                const FVector At = B->GetFigure() && B->GetFigure()->FindBone(TEXT("pelvis"), Hips) ? Hips.GetLocation() : B->GetActorLocation();
                PassTake(*P, B, At, 110);
                return false;
            }
            case 4: // дверь ключом, потом ящик
            {
                auto* D = Cast<AObolonDoor>(Thing(W, Vault));
                if (D && D->GetState() == EObolonDoorState::Locked) { if (PassWalk(*P, D->GetActorLocation() + FVector(0, -90, 0), false, 60)) PassUse(*P, D); return false; }
                // Сначала войти: ящик стоит у стены, и с той стороны до него тоже рукой подать.
                if (D && !P->Cans) { P->Cans = PassWalk(*P, D->GetActorLocation() + FVector(0, 130, 0), false, 45); return false; }
                if (AActor* A = Thing(W, Main)) PassTake(*P, A, A->GetActorLocation(), 120);
                if (Took()) { PassKey(*P, EKeys::E, false); AObolonPlayer::Get(this)->ClosePanel(); P->Stage = 7; }
                return false;
            }
            case 5: // без ключа: взрыв у двери, сам герой за углом
            {
                auto* D = Cast<AObolonDoor>(Thing(W, Vault));
                if (!D) return false;
                if (PassWalk(*P, D->GetActorLocation() + FVector(-520, -90, 0), false, 60))
                {
                    ObolonCombat::Blast(W, D->GetActorLocation() + FVector(0, -40, 30), 130, 620, TEXT("GrenadeFrag"), Me());
                    P->Loads = D->GetState() == EObolonDoorState::Broken;
                    P->Stage = 4;
                    P->Beat = 0;
                }
                return false;
            }
            default: return PassGo(*P, Street, false);
            }
        });
        Then([this, P, Deaths, bOver]
        {
            if (*bOver) return;
            *bOver = Me()->Stats->GetHealth() > 0;
            if (*bOver) return;
            int32 Alive = 0, Awake = 0;
            Tally(GetWorld(), Alive, Awake, P->bAlarm);
            UE_LOG(LogTemp, Display, TEXT("Outpost: death %d, %d left alive"), ++*Deaths, Alive);
        }, [bOver](float T) { return *bOver || T > .5f; });
        }
        Then([this, Mem, P, bNight, Here, Took, Bag, Rest, Say, Deaths]
        {
            ReleaseAll();
            int32 Alive = 0, Awake = 0;
            Tally(GetWorld(), Alive, Awake, P->bAlarm);
            const FString Note = FString::Printf(TEXT("гибелей до этого %d, темно %d, выбита %d, живых %d, здоровье %.0f (меньше всего %.0f), перезарядок %d, лечился %d, этап %d, место %.1f %.1f; в бою ушло патронов %d, бинтов и аптечек %d, с добычей вышло %+d и %+d"), FMath::Min(*Deaths, 2), P->Hides, int32(P->Loads), Alive, Me()->Stats->GetHealth(), P->Lowest, P->Loads, P->Heals, P->Stage, Here().X, Here().Y, Mem->Spent, Mem->Used, Rounds(Bag()) + Loaded(Me()) - Mem->Rounds, Aid(Bag()) - Mem->Aid) + TEXT("; груз ") + (Took() ? TEXT("взят") : TEXT("не взят")) + TEXT(", в ящике осталось:") + Say();
            const bool bOk = !Alive && Me()->Stats->GetHealth() > 0 && Took() && Off(Here());
            Mem->Left = Rest();
            if (bNight) Check(TEXT("Смешанно: ночью, начал тихо, потом бой, дверь выбита взрывом, груз взят"), bOk && P->Loads, Note);
            else Check(TEXT("Открытый бой: этажи пройдены, ключ снят со старшего, груз взят"), bOk && Bag()->Has(VaultKey), Note);
        }, [](float T) { return T > .5f; });
        if (bNight) continue;
        // ---- Зачищенное остаётся своим: после выгрузки и после загрузки сохранения.
        Then([this] { AObolonPlayer::Get(this)->SaveGame(); City->PlaceOnFoot(Me(), FVector2D(113, 9.5), 0); }, [this](float T) { return (!City->IsHolding() && T > 2 && !Thing(GetWorld(), Main)) || Late(T); });
        Then([this, Mem]
        {
            Mem->bOk = !Thing(GetWorld(), Main) && AObolonGuardZone::IsFree(this, FName(Pilot.Zone));
            City->PlaceOnFoot(Me(), Street, -90);
        }, [this](float T) { return (!City->IsHolding() && T > 3 && Thing(GetWorld(), Main)) || Late(T); });
        Then([this, Mem, Same, Say]
        {
            int32 Alive = 0, Awake = 0, Open = 0; bool bAlarm = false;
            Tally(GetWorld(), Alive, Awake, bAlarm);
            for (const TCHAR* Id : {TEXT("OP1.Storage"), TEXT("OP1.Rest"), TEXT("OP1.Trade")})
            {
                FObolonInteractionData D;
                if (const auto* U = Cast<IObolonUsable>(Thing(GetWorld(), Id))) U->GetInteractionData(Me(), D);
                Open += D.bEnabled && !D.InteractionID.IsNone();
            }
            const AObolonGuard* B = Man(GetWorld(), Boss);
            Check(TEXT("Зачищенное остаётся своим: уехал и вернулся, врагов нет, хранилище, отдых и обмен открыты"), Mem->bOk && !Alive && Open == 3 && Same() && B && B->IsSearched(), FString::Printf(TEXT("издали %s, живых %d, открыто %d из 3, старший %s, в ящике осталось:%s"), Mem->bOk ? TEXT("свободно") : TEXT("занято"), Alive, Open, B && B->IsSearched() ? TEXT("обыскан") : TEXT("не обыскан"), *Say()));
        }, [](float T) { return T > .3f; });
            Again();
        Then([this, Same, Say]
        {
            int32 Alive = 0, Awake = 0; bool bAlarm = false;
            Tally(GetWorld(), Alive, Awake, bAlarm);
            Check(TEXT("После загрузки сохранения место всё так же зачищено"), !Alive && Same() && AObolonGuardZone::IsFree(this, FName(Pilot.Zone)), FString::Printf(TEXT("живых %d, в ящике осталось:%s"), Alive, *Say()));
        }, [](float T) { return T > .3f; });
    }
    Then([this]
    {
        City->SetHours(12);
        for (const FString& S : {AObolonPlayer::GetSlot(), UObolonCheckpointSubsystem::SlotName()}) UGameplayStatics::DeleteGameInSlot(S, 0);
    }, [](float) { return true; });
}
