// Двор склада от начала до конца тремя способами: -ProbePart=Pass. Герой ходит, целится, стреляет и лечится кнопками, как игрок; дорогу берёт из сетки зоны.
//   скрытно — через щель на юге, отвлекая банкой;  с боем — пятеро охранников;  смешанно — ночью выключить свет, потом бой тихой винтовкой.
// Каждый раз надо забрать груз из ящика и выйти за забор. Описание: Docs/Tests/StealthTests.md.
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonGuard.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonMedicine.h"
#include "ObolonMount.h"
#include "ObolonRider.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

struct AObolonProbe::FPass
{
    TArray<FVector> Path;
    TSet<FKey> Down;
    TMap<FKey, int32> Taps; // короткое нажатие: сколько кадров ещё держать
    FVector Goal = FVector::ZeroVector, Was = FVector::ZeroVector;
    FVector2D Cover = FVector2D::ZeroVector;
    TWeakObjectPtr<AObolonGuard> Foe;
    int32 Point = 0, Stage = 0, Loads = 0, Heals = 0, Hides = 0, Cans = 0;
    float Repath = 0, Still = 0, Seen = 0, Beat = 0, Worst = 0, Lowest = 100, Waited = 0;
    float FoeHealth = 0, Idle = 0, Step = 0, Stand = 0; // сколько стреляет без толку и сколько ещё идти
    bool bAlarm = false, bBack = false;
};

namespace ObolonYard
{
    static const FVector2D Outside(121.4, 59.5), Behind(100.4, 53.2), Gap(124.65, 59.6), Inside(122.7, 51.6), West(100.8, 48.6), Panel(124.9, 26.6), Gate(131.6, 22);
    static const TCHAR* Load = TEXT("WHS.Yard.Box.Load");
    static AObolonGuardZone* Zone(UWorld* W) { return AObolonGuardZone::Find(W, TEXT("WHS.Yard.Zone")); }
    static AActor* Thing(UWorld* W, const TCHAR* Id) { auto* R = W->GetSubsystem<UObolonWorldRegistrySubsystem>(); return R ? R->GetCellObjectActor(FName(Id)) : nullptr; }
    static EObolonGuardMode ModeOf(const AObolonGuard* G) { return G && G->GetBrain() ? G->GetBrain()->GetMode() : EObolonGuardMode::Patrol; }
    static void Tally(UWorld* W, int32& Alive, int32& Awake, bool& bAlarm)
    {
        Alive = Awake = 0;
        for (TActorIterator<AObolonGuard> It(W); It; ++It)
        {
            Alive += !It->IsDead();
            Awake += It->IsAwake() && !It->IsDead();
            bAlarm |= !It->IsDead() && (ModeOf(*It) == EObolonGuardMode::Warn || ModeOf(*It) == EObolonGuardMode::Fight);
        }
    }
    /** Ближе всех к месту живой охранник, м. */
    static double Nearest(UWorld* W, const FVector2D& M) { double D = 1e9; for (TActorIterator<AObolonGuard> It(W); It; ++It) if (!It->IsDead()) D = FMath::Min(D, FVector2D::Distance(FVector2D(It->GetActorLocation()) / 100, M)); return D; }
}

void AObolonProbe::PassKey(FPass& P, FKey K, bool bDown)
{
    if (P.Down.Contains(K) == bDown) return;
    if (bDown) P.Down.Add(K); else P.Down.Remove(K);
    Key(K, bDown);
}

/** Нажать на три кадра: нажатие и отпускание в одном кадре игра не видит. */
void AObolonProbe::PassTap(FPass& P, FKey K)
{
    if (P.Taps.Contains(K)) return;
    P.Taps.Add(K, 3);
    Key(K, true);
}
void AObolonProbe::PassFrame(FPass& P)
{
    for (auto It = P.Taps.CreateIterator(); It; ++It) if (--It->Value <= 0) { Key(It->Key, false); It.RemoveCurrent(); }
}

bool AObolonProbe::PassGo(FPass& P, const FVector2D& M, bool bRun)
{
    const float Dt = GetWorld()->GetDeltaSeconds();
    const FVector Feet = Me()->GetActorLocation() - FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (FVector2D::Distance(FVector2D(Feet), M * 100) < 45) { PassKey(P, EKeys::W, false); PassKey(P, EKeys::LeftShift, false); P.Repath = 0; return true; }
    AObolonGuardZone* Z = ObolonYard::Zone(GetWorld());
    if (!Z) return false;
    const FVector Goal(M * 100, City->GroundZ(M));
    if ((P.Repath -= Dt) <= 0 || !Goal.Equals(P.Goal, 1))
    {
        P.Goal = Goal;
        P.Repath = 1.5f;
        P.Point = 0;
        P.Path.Reset();
        Z->GetGrid().FindPath(Feet, Goal, P.Path);
    }
    while (P.Path.IsValidIndex(P.Point) && FVector::Dist2D(Feet, P.Path[P.Point]) < 38) ++P.Point;
    const FVector To = P.Path.IsValidIndex(P.Point) ? P.Path[P.Point] : Goal;
    APlayerController* C = Cast<APlayerController>(Me()->GetController());
    const float Yaw = float((To - Feet).Rotation().Yaw), Now = C->GetControlRotation().Yaw;
    C->SetControlRotation(FMath::RInterpConstantTo(C->GetControlRotation(), FRotator(-6, Yaw, 0), Dt, 420));
    PassKey(P, EKeys::W, FMath::Abs(FMath::FindDeltaAngleDegrees(Now, Yaw)) < 40);
    PassKey(P, EKeys::LeftShift, bRun);
    // Дверь или ворота на пути: закрытую открыть, от идущей створки отступить и подождать.
    const FVector Way = (To - Feet).GetSafeNormal2D();
    AObolonDoor* Door = nullptr;
    double Near = 200;
    for (TActorIterator<AObolonDoor> It(GetWorld()); It; ++It)
    {
        if (It->GetState() == EObolonDoorState::Open || !FObolonWalkGrid::CanPass(**It)) continue;
        const FBox Leaf = It->GetLeafBounds();
        const double Off = FMath::Sqrt(FBox2D(FVector2D(Leaf.Min), FVector2D(Leaf.Max)).ComputeSquaredDistanceToPoint(FVector2D(Feet)));
        if (Off < Near && FMath::LineBoxIntersection(Leaf.ExpandBy(25), Feet + FVector(0, 0, 90), Feet + FVector(0, 0, 90) + Way * 200, Way * 200)) { Near = Off; Door = *It; }
    }
    if (Door)
    {
        PassKey(P, EKeys::W, false);
        PassKey(P, EKeys::S, Near < 105);
        if (Door->GetState() == EObolonDoorState::Closed) PassUse(P, Door); else PassKey(P, EKeys::E, false);
        P.Still = 0;
        return false;
    }
    PassKey(P, EKeys::S, false);
    PassKey(P, EKeys::E, false);
    P.Still = FVector::Dist2D(Feet, P.Was) > 12 ? 0 : P.Still + Dt;
    if (P.Still == 0) P.Was = Feet;
    // Застрял на кромке — перепрыгнуть, как сделал бы игрок.
    if (P.Still > 1.2f) { PassTap(P, EKeys::SpaceBar); P.Still = .1f; P.Repath = 0; }
    return false;
}

/** Ближайшее место, куда не смотрит ни один живой охранник: за контейнером, плитой, углом. */
bool AObolonProbe::PassCover(FVector2D& Out)
{
    AObolonGuardZone* Z = ObolonYard::Zone(GetWorld());
    const FVector Feet = Me()->GetActorLocation() - FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    double Best = 1e9;
    for (int32 I = 0; Z && I < 40; ++I)
    {
        FVector At;
        if (!Z->GetGrid().Around(Feet, 150, 1400, At)) continue;
        double Cost = FVector::Dist2D(At, Feet);
        for (TActorIterator<AObolonGuard> It(GetWorld()); It && Cost < Best; ++It)
        {
            if (It->IsDead()) continue;
            if (ObolonCombat::IsClear(GetWorld(), It->GetPawnViewLocation(), At + FVector(0, 0, 110), *It, Me())) Cost = 1e9;
            Cost += FMath::Max(0., 700 - FVector::Dist2D(At, It->GetActorLocation())) * 2;
        }
        if (Cost < Best) { Best = Cost; Out = FVector2D(At) / 100; }
    }
    return Best < 1e9;
}

bool AObolonProbe::PassUse(FPass& P, AActor* A)
{
    if (!A) return false;
    PassKey(P, EKeys::W, false);
    // Смотреть на то, что подсвечивается: у щитка в общий размер входит и лампочка над ним.
    TArray<UMeshComponent*> Parts;
    if (const IObolonUsable* U = Cast<IObolonUsable>(A)) U->GetHighlightParts(Parts);
    P.Beat += GetWorld()->GetDeltaSeconds();
    Me()->LookAt(Parts.IsEmpty() || !Parts[0] ? A->GetActorLocation() : Parts[0]->Bounds.Origin);
    if (Me()->FindUsable() != A) { PassKey(P, EKeys::E, false); return false; }
    // Нажать, подержать, отпустить — и снова, если дело не кончилось одним разом.
    // Сделано или рано (крышка ещё поднимается): отпустить и нажать снова.
    if (const auto S = Me()->Interaction->GetState(); P.Down.Contains(EKeys::E) && (S == EObolonInteractionState::Completed || S == EObolonInteractionState::Failed)) P.Beat = 0;
    const float Cycle = FMath::Fmod(P.Beat, 3.f);
    PassKey(P, EKeys::E, Cycle > .2f && Cycle < 2.6f); // самое долгое, ворота, — две секунды
    return true;
}

/** Бой: true — живых не осталось. */
bool AObolonProbe::PassFight(FPass& P, bool bAuto)
{
    const float Dt = GetWorld()->GetDeltaSeconds();
    AObolonCharacter* Who = Me();
    const FVector Eye = Who->GetPawnViewLocation();
    AObolonGuard* Next = nullptr;
    AObolonGuard* Spot = nullptr;
    double Near = 1e9, NearSeen = 1e9;
    for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It)
    {
        if (It->IsDead()) continue;
        const double D = FVector::Dist(Eye, It->GetActorLocation());
        if (D < Near) { Near = D; Next = *It; }
        if (D < NearSeen && D < 3500 && ObolonCombat::IsClear(GetWorld(), Eye, It->GetChest(), Who, *It)) { NearSeen = D; Spot = *It; }
    }
    P.Lowest = FMath::Min(P.Lowest, Who->Stats->GetHealth());
    if ((P.Waited += Dt) > 2)
    {
        P.Waited = 0;
        FString Row;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (!It->IsDead()) Row += FString::Printf(TEXT(" %s %.0f,%.0f hp %.0f/%d"), *It->GetId().ToString().Replace(TEXT("WHS.Yard.Guard."), TEXT("")), It->GetActorLocation().X / 100, It->GetActorLocation().Y / 100, It->Stats->GetHealth(), int32(ObolonYard::ModeOf(*It)));
        UE_LOG(LogTemp, Verbose, TEXT("Fight: at %.1f %.1f hp %.0f ammo %d back %d heal %d foe %s %.0f m |%s"), Who->GetActorLocation().X / 100, Who->GetActorLocation().Y / 100, Who->Stats->GetHealth(), Who->Arsenal->GetAmmo(), P.bBack, Who->Medicine->IsBusy(), Spot ? *Spot->GetId().ToString() : TEXT("-"), Spot ? NearSeen / 100 : 0., *Row);
    }
    if (!Next) { PassKey(P, EKeys::LeftMouseButton, false); PassKey(P, EKeys::RightMouseButton, false); return true; }
    UObolonArsenal* A = Who->Arsenal;
    // Плохо дело — за ближайшее укрытие, перевязаться.
    if (Who->Stats->GetHealth() < 60 && !P.bBack && P.Heals < 7 && (P.Stand -= Dt) <= 0) { P.bBack = true; P.Beat = 0; if (!PassCover(P.Cover)) P.Cover = ObolonYard::Behind; }
    if (P.bBack || Who->Medicine->IsBusy())
    {
        for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::S}) PassKey(P, K, false);
        if (Who->Medicine->IsBusy()) { PassKey(P, EKeys::W, false); PassKey(P, EKeys::LeftShift, false); return false; }
        if (Who->Stats->GetHealth() > 80) { P.bBack = false; return false; }
        if (!PassGo(P, P.Cover, true)) return false;
        if (Spot && NearSeen < 1200) { P.bBack = false; P.Stand = 4; return false; } // нашли и здесь: отбиваться
        if ((P.Beat += Dt) > .3f) { P.Beat = 0; PassTap(P, EKeys::V); ++P.Heals; if (P.Heals >= 7) P.bBack = false; }
        return false;
    }
    if (A->GetAmmo() <= 0 || (!Spot && A->GetAmmo() < 6))
    {
        PassKey(P, EKeys::LeftMouseButton, false);
        PassKey(P, EKeys::RightMouseButton, false);
        if (!A->IsReloading() && (P.Beat += Dt) > .4f) { P.Beat = 0; PassTap(P, EKeys::R); ++P.Loads; }
        PassKey(P, EKeys::W, false);
        return false;
    }
    if (Spot != P.Foe.Get()) { P.Foe = Spot; P.Seen = P.Idle = P.Step = 0; PassKey(P, EKeys::LeftMouseButton, false); }
    if (!Spot) { PassKey(P, EKeys::S, false); PassKey(P, EKeys::RightMouseButton, false); PassGo(P, FVector2D(Next->GetActorLocation()) / 100, false); return false; }
    P.Seen += Dt;
    // Пули уходят в укрытие — подойти. Ствол упёрся в стену — шаг назад.
    if (Spot->Stats->GetHealth() < P.FoeHealth - 3) P.Idle = 0;
    P.FoeHealth = Spot->Stats->GetHealth();
    P.Idle = A->IsReloading() ? P.Idle : P.Idle + Dt;
    if (P.Idle > 2.4f) { P.Idle = 0; P.Step = 1.1f; }
    if ((P.Step -= Dt) > 0) { PassKey(P, EKeys::LeftMouseButton, false); PassKey(P, EKeys::RightMouseButton, false); PassKey(P, EKeys::S, false); PassGo(P, FVector2D(Spot->GetActorLocation()) / 100, false); return false; }
    FHitResult Wall;
    PassKey(P, EKeys::S, A->MuzzlePoint && ObolonCombat::Trace(GetWorld(), Wall, Who->GetChest(), A->MuzzlePoint->GetComponentLocation() + Who->GetActorForwardVector() * 12, Who) && Wall.GetActor() != Spot);
    PassKey(P, EKeys::W, false);
    PassKey(P, EKeys::LeftShift, false);
    PassKey(P, EKeys::RightMouseButton, true);
    // Одиночными — в голову, как и стоит стрелять из точной винтовки вблизи.
    FTransform Head;
    const bool bHead = !bAuto && NearSeen < 1500 && Spot->GetFigure() && Spot->GetFigure()->FindBone(TEXT("head"), Head) && ObolonCombat::IsClear(GetWorld(), Eye, Head.GetLocation() + FVector(0, 0, 8), Who, Spot);
    Who->LookAt(bHead ? Head.GetLocation() + FVector(0, 0, 8) : Spot->GetChest());
    // Треть секунды на прицеливание, дальше очередями.
    P.Beat += Dt;
    const float Cycle = FMath::Fmod(P.Beat, bAuto ? .6f : .5f);
    PassKey(P, EKeys::LeftMouseButton, P.Seen > .35f && !A->IsReloading() && Cycle < (bAuto ? .35f : .1f));
    return false;
}

void AObolonProbe::AddPassChecks()
{
    auto Ready = [this](float T) { int32 Alive = 0, Awake = 0; bool b = false; ObolonYard::Tally(GetWorld(), Alive, Awake, b); const AObolonGuardZone* Z = ObolonYard::Zone(GetWorld()); return (!City->IsHolding() && T > 1.2f && Z && Z->IsReady() && Awake >= 5) || Late(T); };
    auto Board = [this] { return AObolonPlayer::Get(this)->Inventory->Has(TEXT("Board")); };
    auto Arm = [this](const TCHAR* Id)
    {
        UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(Id));
        UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
        // Сначала рюкзак и разгрузка: без них всё это нести негде.
        TArray<FObolonGearItem> Items;
        for (const TCHAR* G : {TEXT("BackpackLarge"), TEXT("Rig"), TEXT("VestLight"), TEXT("Helmet")}) if (const UObolonArmor* Armor = UObolonGearLibrary::Get()->FindArmor(FName(G))) Items.Add(FObolonGearItem::Make(Armor));
        Me()->Equipment->SetItems(Items);
        Me()->Arsenal->AddInstance(FObolonWeaponInstance::Make(W, 95), true);
        Bag->AddRounds(W->AmmoType, 150, 200);
        Bag->Add(TEXT("Bandage"), 4);
        Bag->Add(TEXT("Medkit"), 3);
    };
    auto Again = [this, Ready] { Then([this] { ReleaseAll(); AObolonPlayer::Get(this)->LoadGame(); }, Ready); };
    auto Off = [](const FVector2D& M) { return M.X < 102.8 || M.X > 129 || M.Y > 57.8 || M.Y < 19.1; };
    auto Here = [this] { return FVector2D(Me()->GetActorLocation()) / 100; };

    Then([this] { City->SetHours(12); City->PlaceOnFoot(Me(), ObolonYard::West, 0); Me()->Arsenal->Stow(TEXT("Probe"), true); }, Ready);
    Then([this] { AObolonPlayer::Get(this)->SaveGame(); }, [](float T) { return T > .3f; });

    // ---- 1. Скрытно, днём, без оружия в руках.
    {
        TSharedRef<FPass> P = MakeShared<FPass>();
        Then([this] { City->PlaceOnFoot(Me(), ObolonYard::Outside, -90); }, Ready);
        Then([this, P, Board] { P->Loads = Board(); Key(EKeys::C, true); }, [this, P, Board, Here](float T)
        {
            PassFrame(*P);
            UWorld* W = GetWorld();
            int32 Alive = 0, Awake = 0;
            ObolonYard::Tally(W, Alive, Awake, P->bAlarm);
            const float Spot = W->GetSubsystem<UObolonStealthSubsystem>()->GetDetection();
            P->Worst = FMath::Max(P->Worst, Spot);
            P->Lowest = FMath::Min(P->Lowest, Me()->Stats->GetHealth());
            // Путь свободен: у щели и у контейнера никого, все спокойны и никто не смотрит сюда.
            bool bFree = ObolonYard::Nearest(W, FVector2D(122.5, 54)) > 6 && Spot < 10;
            for (TActorIterator<AObolonGuard> It(W); It; ++It)
            {
                bFree &= ObolonYard::ModeOf(*It) == EObolonGuardMode::Patrol;
                const float Turned = It->GetVelocity().Size2D() > 40 ? .35f : -.25f; // стоя охранник водит головой в обе стороны
                for (const FVector2D& M : {FVector2D(123.6, 56.8), FVector2D(121.4, 54.2), FVector2D(120.3, 52.4)})
                {
                    const FVector Way(M * 100, City->GroundZ(M) + 90);
                    bFree &= (It->GetActorForwardVector() | (Way - It->GetActorLocation()).GetSafeNormal2D()) < Turned || !ObolonCombat::IsClear(W, It->GetPawnViewLocation(), Way, *It, Me());
                }
            }
            if (P->bAlarm || int32(T) / 5 != int32(P->Waited) / 5)
            {
                P->Waited = T;
                FString Row;
                for (TActorIterator<AObolonGuard> It(W); It; ++It) if (It->GetBrain()) Row += FString::Printf(TEXT(" %s %.0f,%.0f %.0f/%d"), *It->GetId().ToString().Replace(TEXT("WHS.Yard.Guard."), TEXT("")), It->GetActorLocation().X / 100, It->GetActorLocation().Y / 100, It->GetBrain()->GetAwareness(), int32(ObolonYard::ModeOf(*It)));
                UE_LOG(LogTemp, Verbose, TEXT("Pass: %.0f s stage %d at %.1f %.1f seen %.0f near %.1f |%s"), T, P->Stage, Here().X, Here().Y, Spot, ObolonYard::Nearest(W, FVector2D(122.5, 54)), *Row);
            }
            if (P->bAlarm || T > 280) return true;
            switch (P->Stage)
            {
            case 0:
                if (!bFree || T < 2) return false;
                P->Stage = 1;
                return false;
            case 1:
                if (Spot > 45) { ++P->Hides; P->Stage = 5; return false; }
                if (PassGo(*P, ObolonYard::Inside, false)) { P->Stage = 2; P->Beat = 0; }
                return false;
            case 2:
                PassUse(*P, ObolonYard::Thing(W, ObolonYard::Load));
                if (Board() > P->Loads) { PassKey(*P, EKeys::E, false); AObolonPlayer::Get(this)->ClosePanel(); P->Stage = 3; }
                return false;
            case 3:
                if (bFree) P->Stage = 4;
                return false;
            case 4:
                if (Spot > 45) { ++P->Hides; P->Stage = 6; return false; }
                return PassGo(*P, ObolonYard::Gap, false);
            case 6:
                if (PassGo(*P, ObolonYard::Inside, false)) P->Stage = 3;
                return false;
            case 5: // заметили краем глаза: назад и переждать
                if (PassGo(*P, ObolonYard::Outside, false) && Spot < 5) P->Stage = 0;
                return false;
            }
            return true;
        });
        Then([this, P, Board, Off, Here]
        {
            ReleaseAll();
            int32 Alive = 0, Awake = 0;
            ObolonYard::Tally(GetWorld(), Alive, Awake, P->bAlarm);
            Check(TEXT("Скрытно: груз взят, герой за забором, тревоги не было"), Board() > P->Loads && Off(Here()) && !P->bAlarm && Alive == 5 && P->Lowest > 99, FString::Printf(TEXT("наибольшее внимание %.0f из 100, прятался %d, этап %d, место %.1f %.1f, охраны живо %d"), P->Worst, P->Hides, P->Stage, Here().X, Here().Y, Alive));
        }, [](float T) { return T > .5f; });
    }

    // ---- 2 и 3. С боем днём; ночью — сначала свет, потом тихая винтовка.
    for (const bool bNight : {false, true})
    {
        Again();
        TSharedRef<FPass> P = MakeShared<FPass>();
        Then([this, bNight, Arm]
        {
            City->SetHours(bNight ? 1 : 12);
            City->PlaceOnFoot(Me(), bNight ? ObolonYard::Outside : ObolonYard::West, 0);
            Me()->Arsenal->Unstow(TEXT("Probe"));
            Arm(bNight ? TEXT("Hopak") : TEXT("AK47"));
            Me()->Stats->Refill();
        }, Ready);
        Then([this, P, Board, bNight] { P->Loads = 0; P->Cans = Board(); P->Stage = bNight ? 0 : 2; if (bNight) Key(EKeys::C, true); }, [this, P, Board, bNight, Off, Here](float T)
        {
            PassFrame(*P);
            UWorld* W = GetWorld();
            if (Me()->Stats->GetHealth() <= 0 || T > 420) return true;
            int32 Alive = 0, Awake = 0;
            ObolonYard::Tally(W, Alive, Awake, P->bAlarm);
            switch (P->Stage)
            {
            case 0: // к щитку; заметили — значит, бой начнётся раньше
                if (P->bAlarm || PassGo(*P, ObolonYard::Panel, false)) { P->Stage = 1; P->Beat = P->Waited = 0; }
                return false;
            case 1:
            {
                AActor* A = ObolonYard::Thing(W, TEXT("WHS.Yard.Switch"));
                const AObolonSwitch* S = Cast<AObolonSwitch>(A);
                if (PassGo(*P, ObolonYard::Panel, false)) PassUse(*P, A);
                P->Waited += W->GetDeltaSeconds();
                if ((S && !S->IsOn()) || P->Waited > 12) { PassKey(*P, EKeys::E, false); Key(EKeys::C, false); P->Hides = S && !S->IsOn(); P->Stage = 2; P->Beat = 0; }
                return false;
            }
            case 2: if (PassFight(*P, !bNight)) { P->Stage = 3; P->Beat = 0; } return false;
            case 3: if (PassGo(*P, ObolonYard::Inside, false)) { P->Stage = 4; P->Beat = 0; } return false;
            case 4:
                PassUse(*P, ObolonYard::Thing(W, ObolonYard::Load));
                if (Board() > P->Cans) { PassKey(*P, EKeys::E, false); AObolonPlayer::Get(this)->ClosePanel(); P->Stage = 5; }
                return false;
            default: return PassGo(*P, bNight ? ObolonYard::Gate : ObolonYard::West, false);
            }
        });
        Then([this, P, Board, bNight, Off, Here]
        {
            ReleaseAll();
            int32 Alive = 0, Awake = 0;
            ObolonYard::Tally(GetWorld(), Alive, Awake, P->bAlarm);
            const FString Note = FString::Printf(TEXT("живых %d, здоровье %.0f (меньше всего %.0f), перезарядок %d, лечился %d, этап %d, место %.1f %.1f"), Alive, Me()->Stats->GetHealth(), P->Lowest, P->Loads, P->Heals, P->Stage, Here().X, Here().Y);
            const bool bOk = !Alive && Me()->Stats->GetHealth() > 0 && Board() > P->Cans && Off(Here());
            if (bNight) Check(TEXT("Смешанно: ночью свет выключен, потом бой, груз взят, вышел через ворота"), bOk && P->Hides, Note);
            else Check(TEXT("Открытый бой: охраны нет, груз взят, герой вышел живым"), bOk, Note);
        }, [](float T) { return T > .5f; });
    }
    Then([this]
    {
        City->SetHours(12);
        for (const FString& S : {AObolonPlayer::GetSlot(), UObolonCheckpointSubsystem::SlotName()}) UGameplayStatics::DeleteGameInSlot(S, 0);
    }, [](float) { return true; });
}
