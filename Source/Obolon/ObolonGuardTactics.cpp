// Охрана в бою: группа зоны (очередь на стрельбу, гранаты, заход сбоку, укрытия) и движения одного человека.
// Решения «напасть или нет» — в ObolonGuard.cpp. Описание: Docs/AI/Tactics.md.
#include "ObolonGuard.h"
#include "Obolon.h"
#include "ObolonExplore.h"
#include "ObolonInteractPrivate.h"
#include "ObolonMedicine.h"
#include "ObolonMelee.h"
#include "ObolonRoll.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"

namespace
{
/** Глаза стоящего и присевшего, грудь — от ступней, см. */
constexpr float EyeUp = 150, LowUp = 62, ChestUp = 118;
/** Своих в круге взрыва быть не должно. */
constexpr float SafeFromBlast = 720;
}

// ---------------------------------------------------------------- Группа

AObolonGuardZone::FCleared AObolonGuardZone::OnCleared;

bool AObolonGuardZone::TakeShot(const AObolonGuard* Who)
{
    const double Now = GetWorld()->GetTimeSeconds();
    Shooters.RemoveAll([Now](const FShooter& S) { return !S.Who.IsValid() || S.Who->IsDead() || Now - S.Seen > .8; });
    if (FShooter* Mine = Shooters.FindByPredicate([Who](const FShooter& S) { return S.Who == Who; }))
    {
        Mine->Seen = Now;
        // Отстрелял своё, а рядом ждут: уступает и секунду отдыхает.
        if (Now - Mine->Since < 3.6 || Now - AskedShot > .5) return true;
        GiveShot(Who);
        Resting.Add(Who, Now + .7);
        return false;
    }
    if (const double* Until = Resting.Find(Who); Until && *Until > Now) return false;
    if (Shooters.Num() >= (CountFight() > 2 ? 3 : 2)) { AskedShot = Now; return false; }
    Shooters.Add({Who, Now, Now});
    return true;
}

void AObolonGuardZone::GiveShot(const AObolonGuard* Who) { Shooters.RemoveAll([Who](const FShooter& S) { return S.Who == Who; }); }

bool AObolonGuardZone::TakeThrow()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < NextThrow) return false;
    NextThrow = Now + FMath::FRandRange(15.f, 20.f);
    return true;
}

bool AObolonGuardZone::TakeFlank(const AObolonGuard* Who)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - FlankedAt < 4.5 || CountFight() < 2) return false;
    if (Flanker == Who && CountFight() > 2 && Now - FlankedAt < 20) return false; // не один и тот же
    Flanker = Who;
    FlankedAt = Now;
    return true;
}

void AObolonGuardZone::SetPost(const AObolonGuard* Who, const FVector& At) { if (At.IsZero()) Posts.Remove(Who); else Posts.Add(Who, At); }

bool AObolonGuardZone::IsTaken(const AObolonGuard* Who, const FVector& At) const
{
    for (const auto& P : Posts) if (P.Key != Who && P.Key.IsValid() && !P.Key->IsDead() && FVector::DistSquared(P.Value, At) < FMath::Square(170.)) return true;
    return false;
}

int32 AObolonGuardZone::CountFight(FVector* Middle) const
{
    int32 N = 0;
    FVector Sum = FVector::ZeroVector;
    for (const auto& G : Guards)
        if (const AObolonGuardBrain* B = G.IsValid() && !G->IsDead() ? G->GetBrain() : nullptr; B && B->GetMode() == EObolonGuardMode::Fight) { ++N; Sum += G->GetActorLocation(); }
    if (Middle) *Middle = N ? Sum / N : GetActorLocation();
    return N;
}

int32 AObolonGuardZone::CountAlive() const { int32 N = 0; for (const auto& G : Guards) N += G.IsValid() && !G->IsDead(); return N; }

void AObolonGuardZone::Resent()
{
    if (!IsOutpost()) return;
    const AObolonCity* City = AObolonCity::Get(this);
    const float Hour = City ? City->GetHours() : 12;
    Grudge = FMath::Max(Grudge, FMath::Fmod(6 - Hour + 24, 24.f) + .01f); // до шести утра
}

void AObolonGuardZone::Rouse(float Seconds) { if (Roused <= 0) Wait = 0; Roused = FMath::Max(Roused, Seconds); }

void AObolonGuardZone::TickGroup(float Dt)
{
    Roused = FMath::Max(0.f, Roused - Dt);
    // Часы идут и тогда, когда герой спит: память о нападении меряется ими, а не секундами.
    if (const AObolonCity* City = AObolonCity::Get(this))
    {
        const float Now = City->GetHours();
        if (HourWas >= 0 && Grudge > 0) Grudge = FMath::Max(0.f, Grudge - FMath::Fmod(Now - HourWas + 24, 24.f));
        HourWas = Now;
    }
    // Смена: кто отдыхал, идёт на пост, а часовой — к огню. Только пока тихо.
    if (IsOutpost() && (ShiftIn -= Dt) <= 0)
    {
        ShiftIn = FMath::FRandRange(100.f, 170.f);
        TArray<AObolonGuard*> Calm;
        for (const auto& G : Guards) if (G.IsValid() && !G->IsDead() && G->IsAwake() && !G->HoldsPost() && !G->IsReserve() && G->GetBrain() && G->GetBrain()->GetMode() == EObolonGuardMode::Patrol) Calm.Add(G.Get());
        auto Rests = [](const AObolonGuard* G) { return G->GetRoute().ContainsByPredicate([](const AObolonGuard::FStop& S) { return S.Rest != ObolonRider::ERest::None; }); };
        AObolonGuard *A = nullptr, *B = nullptr;
        for (AObolonGuard* G : Calm) (Rests(G) ? A : B) = G;
        if (A && B && !IsRoused()) { A->Swap(*B); ++Shifts; }
    }
    if (bCleared || !IsOutpost() || Guards.IsEmpty() || CountAlive() > 0) return;
    bCleared = true;
    Grudge = Roused = 0;
    UE_LOG(LogTemp, Display, TEXT("ObolonGuard: %s cleared"), *ZoneID.ToString());
    OnCleared.Broadcast(this);
}

void AObolonGuardZone::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonZoneSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    Grudge = S.Grudge;
    bCleared = S.bCleared;
}

void AObolonGuardZone::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (Grudge <= 0 && !bCleared) return;
    FObolonZoneSaveState S;
    S.Grudge = Grudge;
    S.bCleared = bCleared;
    ObolonState::Pack(S, Saved);
}

// ---------------------------------------------------------------- Один человек

float AObolonGuardBrain::WantRange() const
{
    const UObolonWeapon* W = Me->Arsenal->GetWeapon();
    if (W && W->IsMelee()) return 110;
    // С каждой перебежкой ближе: бой не стоит на месте.
    const float Press = FMath::Max(.65f, 1 - .08f * Play.Bounds);
    switch (Me->GetRole())
    {
    case EObolonGuardRole::Stormer: return 500 * Press;
    case EObolonGuardRole::Marauder: return 700 * Press;
    case EObolonGuardRole::Marksman: return 3200;
    default: return (W && W->WeaponCategory == EObolonWeaponCategory::Shotgun ? 600 : 1200) * Press;
    }
}

bool AObolonGuardBrain::IsBare(const AObolonCharacter& P)
{
    const UObolonWeapon* W = P.Arsenal->GetHandWeapon();
    return !W || !(W->IsGun() || W->IsThrown());
}

void AObolonGuardBrain::SetPlay(EPlay To, float Long)
{
    Play.Step = To;
    Play.Time = Play.Check = 0;
    Play.Long = Long;
    Play.bRuns = Play.bRolled = false;
    if (To != EPlay::Hide && To != EPlay::Heal) Me->UnCrouch();
}

/**
 * Укрытия найдены вместе с сеткой, здесь — выбор. Сначала счёт по расстояниям: близко к себе, на своей дальности от врага, закрыто с его стороны,
 * не занято. Потом до пяти лучших проверяются двумя лучами: там не видно, а выглянув — видно.
 */
bool AObolonGuardBrain::PickSpot(bool bAway)
{
    AObolonGuardZone* Zone = Me->GetZone();
    if (!Zone || !Zone->IsReady()) return false;
    const FVector Feet = Me->GetActorLocation() - FVector(0, 0, 88), Foe = Interest, Eye = Foe + FVector(0, 0, 66);
    const AObolonCharacter* Player = Enemy();
    const float Want = WantRange(), Reach = Me->HoldsPost() ? 420 : bAway ? 2600 : 1700;
    const bool bFlank = !bAway && !Me->HoldsPost() && Me->GetRole() != EObolonGuardRole::Marksman && Zone->TakeFlank(Me);
    FVector Middle;
    Zone->CountFight(&Middle);
    const FVector Front = (Middle - Foe).GetSafeNormal2D();
    struct FPick { float Score; int32 I; };
    TArray<FPick, TInlineAllocator<6>> Top;
    const TArray<FObolonWalkGrid::FCover>& All = Zone->GetGrid().GetCovers();
    for (int32 I = 0; I < All.Num(); ++I)
    {
        const FVector At(All[I].At);
        const double Off = FVector::Dist2D(At, Feet);
        if (Off > Reach || FMath::Abs(At.Z - Feet.Z) > (Me->HoldsPost() ? 80 : 420)) continue;
        const FVector To = (Foe - At) * FVector(1, 1, 0);
        const double Far = To.Size();
        if (Far < (bAway ? 900 : Want < 800 ? 280 : 420)) continue;
        const FVector Way = To / Far;
        if (Way.X * All[I].Way.X + Way.Y * All[I].Way.Y < .62) continue;
        if (Zone->IsTaken(Me, At)) continue;
        float Score = float(-Off * .5 - FMath::Abs(Far - Want) * .6) + FMath::FRandRange(0.f, 280.f);
        if (bAway) Score = float(Far * .6 - Off * .45);
        if (bFlank) Score += float(FMath::Abs(FVector::CrossProduct(Front, -Way).Z)) * 1000;
        if (!bAway && !bFlank && Far > FVector::Dist2D(Foe, Feet) + 250) Score -= 500; // прячутся вперёд, а не назад
        if (Play.bSpot && FVector::DistSquared2D(At, Play.Spot) < 150 * 150) Score -= 800; // место меняют, а не топчутся на нём
        if (Zone->IsOutpost() && Zone->Off(At) > 0 && Zone->Keeps(Foe)) Score -= 600; // враг внутри — за забор не выбегают
        if (Top.Num() == 5 && Score <= Top.Last().Score) continue;
        if (Top.Num() == 5) Top.Pop(EAllowShrinking::No);
        int32 K = 0;
        while (K < Top.Num() && Top[K].Score > Score) ++K;
        Top.Insert({Score, I}, K);
    }
    for (const FPick& T : Top)
    {
        const FObolonWalkGrid::FCover& C = All[T.I];
        const FVector At(C.At), Out(C.Peek);
        if (ObolonCombat::IsClear(GetWorld(), Eye, At + FVector(0, 0, C.bLow ? LowUp : ChestUp), Me, Player)) continue;
        if (!bAway && !ObolonCombat::IsClear(GetWorld(), Out + FVector(0, 0, EyeUp), Foe + FVector(0, 0, 30), Me, Player)) continue;
        Play.Spot = At;
        Play.Peek = Out;
        Play.bLow = C.bLow;
        Play.bSpot = true;
        Play.Peeks = 0;
        Play.Stay = FMath::FRandRange(2.5f, 5.f);
        ++Play.Bounds;
        Zone->SetPost(Me, At);
        ++Deeds.Covers;
        if (bFlank) { ++Deeds.Flanks; Say(TEXT("Flank")); }
        return true;
    }
    return false;
}

// Укрыться негде: другое место на своей дальности, откуда врага видно.
bool AObolonGuardBrain::PickOpen()
{
    AObolonGuardZone* Zone = Me->GetZone();
    if (!Zone || Me->HoldsPost()) return false;
    const FVector P = Me->GetActorLocation();
    const float Want = WantRange();
    double Best = -1e9;
    FVector To = FVector::ZeroVector;
    for (int32 I = 0; I < 5; ++I)
    {
        FVector At;
        if (!Zone->GetGrid().Around(P, 250, 700, At) || Zone->IsTaken(Me, At)) continue;
        const double Far = FVector::Dist2D(At, Interest);
        if (Far < 250 || !ObolonCombat::IsClear(GetWorld(), At + FVector(0, 0, EyeUp), Interest + FVector(0, 0, 30), Me, Enemy())) continue;
        if (const double Score = -FMath::Abs(Far - Want); Score > Best) { Best = Score; To = At; }
    }
    if (To.IsZero()) return false;
    Play.bSpot = false;
    Zone->SetPost(Me, To);
    MoveToLocation(To, 40, false, false, false, false);
    ++Deeds.Moves;
    return true;
}

bool AObolonGuardBrain::MayShoot()
{
    AObolonGuardZone* Zone = Me->GetZone();
    if (!Zone) return true;
    // На бегу к укрытию не стреляет, перевязываясь и бросая гранату — тоже.
    // Кого достают рукой, тот очереди не ждёт. Остальные рядом стреляют в свой черёд: иначе герой погиб бы за секунду.
    if (Play.Step == EPlay::Close) return Zone->TakeShot(Me) || FVector::DistSquared2D(Interest, Me->GetActorLocation()) < 220 * 220;
    const bool bReady = Play.Step == EPlay::Open || (Play.Step == EPlay::Peek && Play.Time > .3f) || (Play.Step == EPlay::Go && !Play.bRuns);
    return bReady && Zone->TakeShot(Me);
}

// Навесом, под 40 градусов, и только если граната долетит и своих там нет.
bool AObolonGuardBrain::Toss()
{
    UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(TEXT("GrenadeFrag"));
    const AObolonGuardZone* Zone = Me->GetZone();
    if (!W || !Zone) return false;
    const FVector From = Me->GetPawnViewLocation() + Me->GetActorRightVector() * 20 + FVector(0, 0, 18), Goal_ = Interest - FVector(0, 0, 70);
    const FVector Flat = (Goal_ - From) * FVector(1, 1, 0);
    const double Far = Flat.Size(), Up = FMath::DegreesToRadians(40.), Drop = From.Z - Goal_.Z;
    const double Speed = FMath::Sqrt(FMath::Max(1., 980 * Far * Far / (2 * FMath::Square(FMath::Cos(Up)) * FMath::Max(50., Far * FMath::Tan(Up) + Drop)))) * .94; // до цели ещё докатится
    if (Speed > 1900) return false;
    const FVector Start = Flat.GetSafeNormal() * Speed * FMath::Cos(Up) + FVector(0, 0, Speed * FMath::Sin(Up));
    FVector At = From, V = Start;
    for (int32 I = 0; I < int32(W->Throw.Delay * 30); ++I) if (AObolonThrown::Step(GetWorld(), At, V, 1 / 30.f, W->Throw.Bounce, Me)) break;
    if (FVector::Dist2D(At, Goal_) > 420 || FVector::Dist(At, Me->GetActorLocation()) < SafeFromBlast) return false;
    for (const auto& G : Zone->GetGuards()) if (G.IsValid() && G != Me && !G->IsDead() && FVector::Dist(G->GetActorLocation(), At) < SafeFromBlast) return false;
    if (!AObolonThrown::Launch(W, Me, From, Start)) return false;
    --Me->Grenades;
    ++Deeds.Throws;
    return true;
}

// Враг вплотную. Не отходит и не прячется: стреляет в упор, а кто подошёл на длину руки, того бьёт прикладом.
bool AObolonGuardBrain::Brawl(float Dt, const AObolonCharacter& Player)
{
    const FVector To = Player.GetActorLocation() - Me->GetActorLocation();
    const double Off = To.Size2D();
    const bool bClose = Play.Step == EPlay::Close;
    const bool bNear = Off < CloseRange * (bClose ? 1.5f : 1) && FMath::Abs(To.Z) < 150 && (bSees || (bClose && Lost < 1.2f));
    if (!bNear || Player.Stats->IsDead())
    {
        if (bClose) SetPlay(EPlay::Open);
        return false;
    }
    if (!bClose)
    {
        if (Play.Step == EPlay::Toss) return false; // граната уже в руке
        if (Me->Medicine->IsBusy()) Me->Medicine->Cancel();
        StopMovement();
        SetPlay(EPlay::Close);
        Play.Check = FMath::FRandRange(0.f, .15f);
    }
    if (Me->Melee->IsStriking()) return true;
    const bool bFaces = FMath::Abs(FMath::FindDeltaAngleDegrees(Me->GetActorRotation().Yaw, To.Rotation().Yaw)) < 30;
    Play.Check -= Dt;
    if (Off < 150 && Play.Check <= 0 && bFaces && bSees && Me->Melee->Butt()) { Play.Check = FMath::FRandRange(1.f, 1.7f); ++Deeds.Butts; return true; }
    // Не столб: шаг в сторону, если там есть куда встать.
    if (Me->HoldsPost()) return true;
    if ((Play.Long -= Dt) <= 0) { Play.Long = FMath::FRandRange(.6f, 1.3f); Play.Side = FMath::RandRange(-1, 1); }
    const FVector Way = To.GetSafeNormal2D(), Step = FVector(-Way.Y, Way.X, 0) * Play.Side;
    const AObolonGuardZone* Zone = Me->GetZone();
    if (Play.Side && Zone && const_cast<AObolonGuardZone*>(Zone)->GetGrid().Find(Me->GetActorLocation() - FVector(0, 0, Me->GetSimpleCollisionHalfHeight()) + Step * 75, 45, 45) != INDEX_NONE) Me->AddMovementInput(Step, .7f);
    return true;
}

bool AObolonGuardBrain::Battle(float Dt)
{
    AObolonGuardZone* Zone = Me->GetZone();
    UObolonArsenal* A = Me->Arsenal;
    const UObolonWeapon* W = A->GetWeapon();
    const AObolonCharacter* Player = Enemy();
    const FVector P = Me->GetActorLocation(), Feet = P - FVector(0, 0, Me->GetSimpleCollisionHalfHeight());
    const double Off = FVector::Dist2D(Interest, P);
    const bool bIdle = GetMoveStatus() == EPathFollowingStatus::Idle;
    if (Me->IsActing()) return false; // лезет или катится: управление вернётся само
    Play.Time += Dt;
    Play.Stay -= Dt;
    // С ножом только вплотную.
    if (W && W->IsMelee())
    {
        if (!bSees) return Lost > 1.1f;
        if (Off > 130 && bIdle) MoveToLocation(Interest, 90, false, false, false, false);
        else if (Off < 110) StopMovement();
        return false;
    }
    if (Player && Brawl(Dt, *Player)) return false;
    // В руках у него ничего нет — прятаться не от чего: стоят в рост, стреляют и подходят.
    const bool bBare = Player && bSees && IsBare(*Player);
    if (bBare && (Play.Step == EPlay::Go || Play.Step == EPlay::Hide || Play.Step == EPlay::Peek)) { StopMovement(); SetPlay(EPlay::Open); }
    // Меньше трети здоровья: отойти, где не видно, и перевязаться. На глазах у того, кто рядом или без оружия, не бегают.
    if (Me->Heals > 0 && !bBare && !(bSees && Off < 900) && Play.Step != EPlay::Heal && Play.Step != EPlay::Toss && Me->Stats->GetHealth() < Me->Stats->MaxHealth / 3)
    {
        --Me->Heals;
        Say(TEXT("Cover"));
        if (Zone) Zone->GiveShot(Me);
        const bool bAway = PickSpot(true) || PickSpot(false);
        SetPlay(EPlay::Heal, 12);
        if (bAway) { MoveToLocation(Play.Spot, 25, false, false, false, false); Play.bRuns = true; }
        return false;
    }
    switch (Play.Step)
    {
    case EPlay::Open:
    {
        // Только что вступил в бой или осталось пустое место: ищет укрытие, а пока стреляет с места.
        if (!bBare && (Play.Check -= Dt) <= 0)
        {
            Play.Check = FMath::FRandRange(1.1f, 1.8f);
            if (PickSpot(false))
            {
                const double Way = FVector::Dist2D(Play.Spot, Feet);
                SetPlay(EPlay::Go, 6);
                Play.bRuns = Way > 450;
                MoveToLocation(Play.Spot, 25, false, false, false, false);
                ++Deeds.Moves;
                return false;
            }
        }
        if (!bSees && Lost > 1.4f && !Me->HoldsPost()) return true;
        const float Want = bBare ? FMath::Min(WantRange(), 650.f) : WantRange();
        if (Me->HoldsPost()) break;
        if (bSees && Off > Want * 1.25 && bIdle) MoveToLocation(Interest, Want * .85f, false, false, false, false);
        else if (!bBare && Play.Stay <= 0 && bIdle) { Play.Stay = FMath::FRandRange(2.5f, 4.5f); PickOpen(); }
        break;
    }
    case EPlay::Go:
        if (FVector::Dist2D(Play.Spot, Feet) < 45 || (bIdle && Play.Time > .3f && FVector::Dist2D(Play.Spot, Feet) < 90)) { StopMovement(); SetPlay(EPlay::Hide, FMath::FRandRange(.3f, .7f)); break; }
        // Последние метры под огнём — кувырком.
        if (const double Left = FVector::Dist2D(Play.Spot, Feet); Play.bRuns && !Play.bRolled && Left < 420 && Left > 290)
        {
            Play.bRolled = true;
            const FVector V = Me->GetVelocity(), Way = V.GetSafeNormal2D();
            if (bSees && V.Size2D() > 250 && (Way | (Play.Spot - Feet).GetSafeNormal2D()) > .92 && FMath::FRand() < .4f)
            {
                Me->Roll->Ask();
                if (Me->Roll->TryStart(Way * V.Size2D() - FVector(0, 0, 300))) ++Deeds.Rolls;
                Me->Roll->Forget();
            }
        }
        if (Play.Time > Play.Long || (bIdle && Play.Time > .6f)) { Play.bSpot = false; SetPlay(EPlay::Open); }
        break;
    case EPlay::Hide:
    {
        if (Play.bLow && !Me->bIsCrouched) Me->Crouch();
        if (!Play.bLow && bIdle && FVector::Dist2D(Play.Spot, Feet) > 40 && Play.Time < .5f) MoveToLocation(Play.Spot, 12, false, false, false, false);
        if (W && !A->IsReloading() && A->GetAmmo() < FMath::Max(1, A->GetRuntime().MagazineSize * 2 / 5) && A->GetEquipLeft() <= 0)
        {
            if (A->GetReserve() <= 0) if (UObolonInventory* Bag = A->GetBag()) Bag->AddRounds(W->GetAmmoType(), W->MagazineSize * 2, 999);
            A->Reload();
            Say(TEXT("Reload"));
        }
        // Враг обошёл и видит его за укрытием: искать другое сразу.
        if ((Play.Check -= Dt) <= 0)
        {
            Play.Check = .4f;
            if (bSees && Player && ObolonCombat::IsClear(GetWorld(), Player->GetPawnViewLocation(), Feet + FVector(0, 0, LowUp), Me, Player)) Play.Stay = Play.Long = 0;
        }
        if (Play.Time < Play.Long || A->IsReloading()) break;
        // Выкурить: враг засел и не показывается.
        if (Me->Grenades > 0 && !bSees && Lost > 1 && Off > 800 && Off < 2600 && Zone && Zone->TakeThrow())
        {
            Say(TEXT("Throw"));
            Shout();
            SetPlay(EPlay::Toss, 1.1f);
            Play.bThrown = false;
            break;
        }
        if (Play.Stay <= 0)
        {
            if (PickSpot(false))
            {
                SetPlay(EPlay::Go, 6);
                Play.bRuns = true;
                MoveToLocation(Play.Spot, 25, false, false, false, false);
                ++Deeds.Moves;
                break;
            }
            Play.Stay = FMath::FRandRange(2.f, 4.f); // лучше этого места нет
        }
        // Врага давно никто не видел: один идёт проверить, остальные держат свои места.
        if (Lost > 1.8f && !Me->HoldsPost() && Zone && Zone->TakeFlank(Me)) return true;
        if (!Zone || Zone->TakeShot(Me) || Play.Time > 3.5f)
        {
            SetPlay(EPlay::Peek, FMath::FRandRange(2.f, 3.8f));
            if (!Play.bLow) MoveToLocation(Play.Peek, 10, false, false, false, false);
        }
        break;
    }
    case EPlay::Peek:
        if (Play.Time < Play.Long && A->GetAmmo() > 0 && GetWorld()->GetTimeSeconds() - HitAt > .35) break;
        if (Zone) Zone->GiveShot(Me);
        if (++Play.Peeks >= 3) Play.Stay = 0;
        SetPlay(EPlay::Hide, FMath::FRandRange(.4f, 1.1f));
        if (!Play.bLow) MoveToLocation(Play.Spot, 12, false, false, false, false);
        break;
    case EPlay::Heal:
        if (Play.bRuns && !bIdle && Play.Time < 6) break;
        Play.bRuns = false;
        if (!Me->bIsCrouched) { StopMovement(); Me->Crouch(); }
        if (Me->Medicine->IsBusy()) break;
        if (!Play.bThrown)
        {
            // Аптечка у него своя: с тела её потом не снять, она потрачена.
            if (UObolonInventory* Bag = A->GetBag()) Bag->Add(TEXT("Medkit"), 1);
            Play.bThrown = Me->Medicine->Use(TEXT("Medkit"));
            if (Play.bThrown) break;
        }
        else ++Deeds.Heals;
        Play.bThrown = false;
        Play.Stay = 0;
        SetPlay(EPlay::Hide, .4f);
        break;
    case EPlay::Toss:
        if (Play.Time < .25f) Me->ReachFor(Me->GetPawnViewLocation() + Me->GetActorForwardVector() * 40 + FVector(0, 0, 45), .5f);
        if (Play.Time > .55f && !Play.bThrown) { Play.bThrown = true; Toss(); }
        if (Play.Time > Play.Long) { Play.bThrown = false; SetPlay(EPlay::Hide, FMath::FRandRange(1.f, 2.f)); }
        break;
    }
    return false;
}

bool AObolonGuardBrain::IsFriendAhead(const FVector& To) const
{
    const AObolonGuardZone* Zone = Me->GetZone();
    if (!Zone) return false;
    const FVector Eye = Me->GetPawnViewLocation(), Way = (To - Eye).GetSafeNormal();
    const double Long = FVector::Dist(Eye, To);
    for (const TWeakObjectPtr<AObolonGuard>& G : Zone->GetGuards())
    {
        if (!G.IsValid() || G == Me || G->IsDead() || !G->IsAwake()) continue;
        // Капсула почти в рост: от колен до макушки. С расстоянием полоса шире — ошибка наводки уводит пулю.
        const FVector Body = G->GetActorLocation();
        const double Along = (Body - Eye) | Way;
        if (Along < 20 || Along > Long + 150) continue;
        const FVector At = Eye + Way * Along;
        if (FMath::Abs(At.Z - Body.Z) < 115 && FVector::DistSquared2D(At, Body) < FMath::Square(48 + Along * .035)) return true;
    }
    return false;
}

// Стреляет очередями и с ошибкой: чем дольше видит цель, тем точнее.
void AObolonGuardBrain::Shoot(float Dt)
{
    UObolonArsenal* A = Me->Arsenal;
    const AObolonCharacter* P = Enemy();
    const UObolonWeapon* W = A->GetWeapon();
    const bool bAlive = P && !P->Stats->IsDead() && W && !Me->Effects->IsStunned() && !Me->Medicine->IsBusy();
    // Выглянул, а врага только что не стало видно: очередь туда, где он был, — прижать, пока другие обходят.
    const bool bPress = bAlive && !bSees && Play.Step == EPlay::Peek && Lost > .3f && Lost < 4 && W->bAutomatic;
    const bool bCan = bAlive && (bSees || bPress) && (W->IsMelee() || MayShoot());
    Me->bAims = bAlive && (bSees || bPress) && !Play.bRuns;
    if (bSees && P) Interest = P->GetActorLocation();
    if (!Me->bAims) { A->SetTrigger(false); A->SetAim(false); Gap = FMath::Max(Gap, .35f); return; }
    if (Me->Melee->IsStriking() && !W->IsMelee()) { A->SetTrigger(false); return; }
    const FVector Chest = bSees ? P->GetChest() : Interest + FVector(0, 0, 25);
    const double Off = FVector::Dist(Me->GetPawnViewLocation(), Chest);
    if (W->IsMelee())
    {
        Me->AimAt = Chest;
        if (Off < 150 && (Gap -= Dt) <= 0) { Me->Melee->Strike(FMath::FRand() < .25f); Gap = FMath::FRandRange(.5f, .9f); }
        return;
    }
    if ((Lag -= Dt) <= 0)
    {
        Lag = FMath::FRandRange(.25f, .5f);
        const bool bMoves = Me->GetVelocity().SizeSquared2D() > 120 * 120, bSure = Me->GetRole() == EObolonGuardRole::Marksman;
        const float Miss = FMath::Lerp(MissFirst, MissBest, FMath::Min(1.f, ModeTime / MissTime)) * (P->GetVelocity().Size2D() > 400 ? 1.4f : 1) * (bMoves ? 1.3f : 1) * (bSees ? 1 : 1.6f) * (bSure ? .5f : 1); // градусы
        Error = FMath::VRand() * Off * FMath::Tan(FMath::DegreesToRadians(Miss)) * FMath::FRandRange(.2f, 1.f);
    }
    // Ствол едет за целью с опозданием; часть его он берёт упреждением, и идущий боком уже не в безопасности.
    const FVector Lead = bSees ? P->GetVelocity() * FVector(1, 1, 0) * .055 : FVector::ZeroVector;
    Me->AimAt = FMath::VInterpTo(Me->AimAt.IsZero() ? Chest : Me->AimAt, Chest + Lead + Error, Dt, 11);
    A->SetAim(true);
    if (A->GetAmmo() <= 0)
    {
        A->SetTrigger(false);
        // Запас у него свой: в игре на земле остаётся только магазин.
        if (A->GetReserve() <= 0) if (UObolonInventory* Bag = A->GetBag()) Bag->AddRounds(W->GetAmmoType(), W->MagazineSize * 2, 999);
        A->Reload();
        return;
    }
    const bool bOn = FMath::Abs(FMath::FindDeltaAngleDegrees(Me->GetActorRotation().Yaw, (Interest - Me->GetActorLocation()).Rotation().Yaw)) < 14;
    if (!bCan || !bOn || A->IsReloading() || A->GetEquipLeft() > 0) { if (A->IsTriggerDown()) A->SetTrigger(false); return; }
    // Свой на линии огня: не стрелять. Не отходит — уступить очередь тому, кому видно, и сменить место.
    if (IsFriendAhead(Me->AimAt))
    {
        A->SetTrigger(false);
        Gap = FMath::Max(Gap, .1f);
        if ((Blocked += Dt) > .5f)
        {
            Blocked = 0;
            Play.Stay = 0;
            if (AObolonGuardZone* Zone = Me->GetZone()) Zone->GiveShot(Me);
        }
        return;
    }
    Blocked = 0;
    if ((Gap -= Dt) > 0) return;
    if (W->bAutomatic)
    {
        if (!A->IsTriggerDown()) { A->SetTrigger(true); Burst = FMath::FRandRange(.22f, .5f); }
        else if ((Burst -= Dt) <= 0) { A->SetTrigger(false); Gap = FMath::FRandRange(.4f, .85f); }
        return;
    }
    A->SetTrigger(true);
    A->SetTrigger(false);
    Gap = ++Shots % 3 ? FMath::FRandRange(.32f, .5f) : FMath::FRandRange(.7f, 1.2f);
}
