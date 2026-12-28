// Двор склада от начала до конца тремя способами: -ProbePart=Pass. Герой ходит, целится, стреляет и лечится кнопками, как игрок; дорогу берёт из сетки зоны.
//   скрытно — через щель на юге, отвлекая банкой;  с боем — пятеро охранников;  смешанно — ночью выключить свет, потом бой тихой винтовкой.
// Каждый раз надо забрать груз из ящика и выйти за забор. Описание: Docs/Tests/StealthTests.md.
#include "ObolonProbePass.h"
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
#include "ObolonThrow.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonYard
{
    static const FVector2D Outside(121.4, 59.5), Gap(124.65, 59.6), Inside(122.7, 51.6), West(100.8, 48.6), Panel(124.9, 26.6), Gate(131.6, 22);
    static const TCHAR* Load = TEXT("WHS.Yard.Box.Load");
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

bool AObolonProbe::PassGo(FPass& P, const FVector2D& M, bool bRun) { return PassWalk(P, FVector(M * 100, City->GroundZ(M)), bRun, 45); }

bool AObolonProbe::PassWalk(FPass& P, const FVector& Goal, bool bRun, float Reach)
{
    const float Dt = GetWorld()->GetDeltaSeconds();
    const FVector Feet = Me()->GetActorLocation() - FVector(0, 0, Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (FVector::Dist2D(Feet, Goal) < Reach && (Reach <= 45 || FMath::Abs(Feet.Z - Goal.Z) < 160)) { PassKey(P, EKeys::W, false); PassKey(P, EKeys::LeftShift, false); P.Repath = 0; return true; }
    if (P.Off > 0)
    {
        P.Off -= Dt;
        PassKey(P, EKeys::W, false);
        PassKey(P, P.Side, P.Off > 0);
        P.Repath = 0;
        return false;
    }
    AObolonGuardZone* Z = ObolonYard::Zone(GetWorld());
    if (!Z) return false;
    // Путь пройден, а цель дальше края сетки: идти прямо. Новый путь оттуда ведёт назад, на край, а с тяжёлым грузом остаток за полторы секунды не пройти.
    const bool bTail = P.Path.Num() > 0 && P.Point >= P.Path.Num() && P.Still < 1;
    if (((P.Repath -= Dt) <= 0 && !bTail) || !Goal.Equals(P.Goal, 1))
    {
        P.Goal = Goal;
        P.Repath = 1.5f;
        P.Point = 0;
        P.Path.Reset();
        TArray<FVector> Way;
        Z->GetGrid().FindPath(Feet, Goal, Way);
        // Герой шире охранника, под которого построена сетка: в дверь идёт ровно посередине, иначе цепляет косяк.
        P.Reach.Reset();
        for (int32 I = 0; I < Way.Num(); ++I)
        {
            struct FCross { double T; FVector In, Out; };
            TArray<FCross> Cross;
            if (I)
                for (TActorIterator<AObolonDoor> It(GetWorld()); It; ++It)
                {
                    float Width = 0;
                    const FVector M = It->GetMiddle(Width), N = It->GetActorForwardVector(), A = Way[I - 1], B = Way[I];
                    const double From = (A - M) | N, To = (B - M) | N;
                    if (Width > 160 || From * To >= 0) continue;
                    const double T = From / (From - To);
                    const FVector At = FMath::Lerp(A, B, T);
                    if (FMath::Abs(At.Z - M.Z) > 130 || FVector::Dist2D(At, M) > Width / 2 + 12) continue;
                    Cross.Add({T, M + N * FMath::Clamp(From, -65., 65.), M - N * FMath::Sign(From) * 65});
                }
            Cross.Sort([](const FCross& A, const FCross& B) { return A.T < B.T; });
            for (const FCross& C : Cross) { P.Path.Append({C.In, C.Out}); P.Reach.Append({13.f, 20.f}); }
            P.Path.Add(Way[I]);
            P.Reach.Add(38);
        }
        PassFit(P);
    }
    while (P.Path.IsValidIndex(P.Point) && FVector::Dist2D(Feet, P.Path[P.Point]) < P.Reach[P.Point]) ++P.Point;
    if (P.Reach.IsValidIndex(P.Point) && P.Reach[P.Point] < 38) bRun = false;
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
    // Закрытая, но рукой ещё не достать: идти дальше, а не ждать у неё.
    if (FObolonInteractionData D; Door && Door->GetState() == EObolonDoorState::Closed)
    {
        Door->GetInteractionData(Me(), D);
        if (Near > 60 && FVector::Dist2D(Feet, Door->GetActorLocation()) > D.MaxDistance - 15) Door = nullptr;
    }
    if (Door)
    {
        PassKey(P, EKeys::W, false);
        PassKey(P, EKeys::S, Near < 105);
        if (Door->GetState() == EObolonDoorState::Closed) PassUse(P, Door); else PassKey(P, EKeys::E, false);
        P.Still = 0;
        if (float(GetWorld()->GetTimeSeconds()) > P.Told + 5)
        {
            P.Told = float(GetWorld()->GetTimeSeconds());
            FObolonInteractionData D;
            Door->GetInteractionData(Me(), D);
            UE_LOG(LogTemp, Verbose, TEXT("Walk: door %s state %d, %.0f cm away, sees %s, %s '%s' reach %.0f from %.0f"), *D.ObjectID.ToString(), int32(Door->GetState()), Near, *GetNameSafe(Me()->FindUsable()), D.bEnabled ? TEXT("can") : TEXT("cannot"),
                *(D.ActionText.ToString() + TEXT(" ") + D.FailureText.ToString()), D.MaxDistance, FVector::Dist2D(Feet, Door->GetActorLocation()));
        }
        return false;
    }
    PassKey(P, EKeys::S, false);
    PassKey(P, EKeys::E, false);
    P.Still = FVector::Dist2D(Feet, P.Was) > 12 ? 0 : P.Still + Dt;
    if (P.Still == 0) P.Was = Feet;
    // Застрял на кромке — перепрыгнуть, как сделал бы игрок.
    if (P.Still > 1.2f)
    {
        // Прыжок не помог (или занёс на ящик в углу) — отойти: назад, влево, вправо.
        if (FVector::Dist2D(Feet, P.JamAt) > 120) P.Jams = 0;
        if (!P.Jams++) P.JamAt = Feet;
        if (UE_LOG_ACTIVE(LogTemp, Verbose))
        {
            FString Row;
            for (int32 I = 0; I < P.Path.Num(); ++I) Row += FString::Printf(TEXT("%s%.1f,%.1f,%.1f/%.0f"), I == P.Point ? TEXT(" >") : TEXT(" "), P.Path[I].X / 100, P.Path[I].Y / 100, P.Path[I].Z / 100, P.Reach[I]);
            FHitResult Hit;
            const FVector At = Me()->GetActorLocation();
            GetWorld()->SweepSingleByChannel(Hit, At, At + Way * 40, FQuat::Identity, ECC_Pawn, Me()->GetCapsuleComponent()->GetCollisionShape(-1), FCollisionQueryParams(TEXT("ObolonWalk"), false, Me()));
            UE_LOG(LogTemp, Verbose, TEXT("Walk: stands %d at %s, goal %s, before %s.%s, path%s"), P.Jams, *Feet.ToCompactString(), *Goal.ToCompactString(), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), *Row);
        }
        if (P.Jams % 2) PassTap(P, EKeys::SpaceBar);
        else { const FKey Sides[] = {EKeys::S, EKeys::A, EKeys::D}; P.Side = Sides[(P.Jams / 2 - 1) % 3]; P.Off = .9f; }
        P.Still = .1f;
        P.Repath = 0;
    }
    return false;
}

/** Где путь проходит вплотную к столбу или краю пролома, сдвинуть его так, чтобы прошёл герой: он на семь сантиметров шире охранника в каждую сторону. */
void AObolonProbe::PassFit(FPass& P)
{
    FCollisionQueryParams Q(TEXT("ObolonFit"), false, Me());
    for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);
    for (TActorIterator<AObolonDoor> It(GetWorld()); It; ++It) if (It->GetState() == EObolonDoorState::Closed) Q.AddIgnoredActor(*It);
    const FCollisionShape Man = FCollisionShape::MakeCapsule(37, 78);
    auto Free = [&](const FVector& Feet) { return !GetWorld()->OverlapBlockingTestByChannel(Feet + FVector(0, 0, 106), FQuat::Identity, ECC_Pawn, Man, Q); };
    TArray<FVector> Path;
    TArray<float> Reach;
    for (int32 I = 0; I < P.Path.Num(); ++I)
    {
        if (I)
        {
            const FVector A = P.Path[I - 1], B = P.Path[I], Way = (B - A).GetSafeNormal2D(), Side(-Way.Y, Way.X, 0);
            const int32 N = FMath::Min(200, FMath::CeilToInt32(FVector::Dist2D(A, B) / 15));
            for (int32 K = 1; K < N; ++K)
            {
                const FVector At = FMath::Lerp(A, B, double(K) / N);
                if (Free(At)) continue;
                for (const float Off : {5.f, -5.f, 10.f, -10.f, 15.f, -15.f, 22.f, -22.f, 30.f, -30.f})
                    if (Free(At + Side * Off)) { Path.Add(At + Side * Off); Reach.Add(12); break; }
            }
        }
        // Сама точка вплотную к столбу: встать рядом с ней, где герой помещается.
        FVector Here = P.Path[I];
        if (!Free(Here))
            for (int32 K = 0; K < 24; ++K)
                if (const FVector To = P.Path[I] + FRotator(0, K % 8 * 45, 0).Vector() * (K / 8 * 10 + 10); Free(To)) { Here = To; break; }
        Path.Add(Here);
        Reach.Add(P.Reach[I]);
    }
    P.Path = MoveTemp(Path);
    P.Reach = MoveTemp(Reach);
}

/** Ближайшее место, куда не смотрит ни один живой охранник: за контейнером, плитой, углом. */
bool AObolonProbe::PassCover(FVector& Out)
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
            if (!ObolonYard::Ours(*It) || It->IsDead()) continue;
            if (ObolonCombat::IsClear(GetWorld(), It->GetPawnViewLocation(), At + FVector(0, 0, 110), *It, Me())) Cost = 1e9;
            Cost += FMath::Max(0., 700 - FVector::Dist2D(At, It->GetActorLocation())) * 2;
        }
        if (Cost < Best) { Best = Cost; Out = At; }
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
    // Из двух створок — на ближнюю: до середины дальней рукой не достать.
    FVector Look = A->GetActorLocation();
    double Best = 1e9;
    for (int32 I = 0; I < (A->IsA<AObolonDoor>() ? Parts.Num() : FMath::Min(1, Parts.Num())); ++I)
        if (const double D = Parts[I] ? FVector::Dist2D(Parts[I]->Bounds.Origin, Me()->GetActorLocation()) : 1e9; D < Best) { Best = D; Look = Parts[I]->Bounds.Origin; }
    // Тело лежит не там, где его застали: смотреть надо на него, а не на место смерти.
    // Своё оружие он роняет и на себя: тогда под взглядом оно, а не тело, — посмотреть на голову или на ноги.
    static const TCHAR* Bones[] = {TEXT("pelvis"), TEXT("head"), TEXT("foot_r")};
    if (const AObolonGuard* Dead = Cast<AObolonGuard>(A)) if (FTransform Part; Dead->GetFigure() && Dead->GetFigure()->FindBone(Bones[int32(P.Miss) % 3], Part)) Look = Part.GetLocation();
    Me()->LookAt(Look);
    if (Me()->FindUsable() != A) { PassKey(P, EKeys::E, false); return false; }
    // Нажать, подержать, отпустить — и снова, если дело не кончилось одним разом.
    // Сделано или рано (крышка ещё поднимается): отпустить и нажать снова.
    const auto S = Me()->Interaction->GetState();
    if (P.Down.Contains(EKeys::E) && (S == EObolonInteractionState::Completed || S == EObolonInteractionState::Failed)) P.Beat = 0;
    // Начал и сорвалось само (на теле лежит его же оружие): зайти с другой стороны, а не начинать то же самое без конца.
    if (P.Down.Contains(EKeys::E) && S == EObolonInteractionState::Cancelled)
    {
        UE_LOG(LogTemp, Verbose, TEXT("Take: %s broke off, miss %.1f"), *A->GetName(), P.Miss);
        P.Beat = 0;
        P.Miss += 1;
    }
    const float Cycle = FMath::Fmod(P.Beat, 3.f);
    PassKey(P, EKeys::E, Cycle > .2f && Cycle < 2.6f); // самое долгое, ворота, — две секунды
    return true;
}

void AObolonProbe::PassTake(FPass& P, AActor* A, const FVector& At, float Reach)
{
    if (!A) return;
    const float Dt = GetWorld()->GetDeltaSeconds();
    const bool bNear = FVector::Dist2D(Me()->GetActorLocation(), At) < Reach + 20;
    // Рядом, а в руки не даётся: шесть секунд подходить всё ближе с разных сторон, потом начать сначала.
    if (bNear && (P.Miss += Dt) > 6) P.Miss = 0;
    if (!PassWalk(P, At, false, FMath::Max(46.f, Reach - P.Miss * 25))) return;
    if (PassUse(P, A)) { P.Miss = FMath::Max(0.f, P.Miss - Dt); return; } // видно — не искать дальше: иначе взгляд прыгает с головы на пояс и обыск каждый раз рвётся
    if (float(GetWorld()->GetTimeSeconds()) < P.Told + 2) return;
    P.Told = float(GetWorld()->GetTimeSeconds());
    if (!UE_LOG_ACTIVE(LogTemp, Verbose)) return;
    FString Why;
    for (const TCHAR* Bone : {TEXT("pelvis"), TEXT("head"), TEXT("foot_r")})
    {
        FTransform Part;
        const AObolonGuard* Dead = Cast<AObolonGuard>(A);
        if (!Dead || !Dead->GetFigure() || !Dead->GetFigure()->FindBone(Bone, Part)) continue;
        FHitResult Hit;
        const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Me()->GetPawnViewLocation(), Part.GetLocation(), ECC_Visibility, FCollisionQueryParams(TEXT("ObolonTake"), false, Me()));
        Why += FString::Printf(TEXT(" %s %s behind %s.%s"), Bone, *Part.GetLocation().ToCompactString(), bHit ? *GetNameSafe(Hit.GetActor()) : TEXT("-"), bHit ? *GetNameSafe(Hit.GetComponent()) : TEXT("-"));
    }
    UE_LOG(LogTemp, Verbose, TEXT("Take: %s at %.0f cm from %s, sees %s, busy %d %d;%s"), *A->GetName(), FVector::Dist2D(Me()->GetActorLocation(), At), *Me()->GetPawnViewLocation().ToCompactString(), *GetNameSafe(Me()->FindUsable()),
        Me()->Medicine->IsBusy(), int32(Me()->Interaction->GetState()), *Why);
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
    int32 Hot = 0;
    for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It)
    {
        if (!ObolonYard::Ours(*It) || It->IsDead()) continue;
        const double D = FVector::Dist(Eye, It->GetActorLocation());
        if (D < Near) { Near = D; Next = *It; }
        Hot += D < 2500 && ObolonYard::ModeOf(*It) == EObolonGuardMode::Fight;
        if (D < NearSeen && D < 3500 && ObolonCombat::IsClear(GetWorld(), Eye, It->GetChest(), Who, *It)) { NearSeen = D; Spot = *It; }
    }
    // Отходил от столба, в который упёрся: увидел врага — бросить это, нет — отойти до конца.
    if (P.Off > 0)
    {
        P.Off = Spot ? 0 : P.Off - Dt;
        PassKey(P, EKeys::W, false);
        PassKey(P, P.Side, P.Off > 0);
        P.Repath = 0;
        if (P.Off > 0) return false;
    }
    P.Lowest = FMath::Min(P.Lowest, Who->Stats->GetHealth());
    P.Heals += Who->Medicine->IsBusy() && !P.bBusy;
    P.bBusy = Who->Medicine->IsBusy();
    P.Calm = Who->Stats->GetHealth() < P.Health - .5f ? 0 : P.Calm + Dt;
    P.Health = Who->Stats->GetHealth();
    if ((P.Waited += Dt) > 2)
    {
        P.Waited = 0;
        FString Row;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (ObolonYard::Ours(*It) && !It->IsDead()) Row += FString::Printf(TEXT(" %s %.0f,%.0f hp %.0f/%d"), *It->GetId().ToString().Replace(TEXT("WHS.Yard.Guard."), TEXT("")), It->GetActorLocation().X / 100, It->GetActorLocation().Y / 100, It->Stats->GetHealth(), int32(ObolonYard::ModeOf(*It)));
        UE_LOG(LogTemp, Verbose, TEXT("Fight: at %.1f %.1f hp %.0f ammo %d back %d heal %d foe %s %.0f m |%s"), Who->GetActorLocation().X / 100, Who->GetActorLocation().Y / 100, Who->Stats->GetHealth(), Who->Arsenal->GetAmmo(), P.bBack, Who->Medicine->IsBusy(), Spot ? *Spot->GetId().ToString() : TEXT("-"), Spot ? NearSeen / 100 : 0., *Row);
    }
    // Граната под ногами — бежать прочь, как побежал бы игрок: из восьми сторон та, где дальше от неё и можно пройти.
    for (TActorIterator<AObolonThrown> It(GetWorld()); It; ++It)
    {
        if (!It->IsDanger() || It->GetBy() == Who || FVector::Dist(It->GetActorLocation(), Who->GetActorLocation()) > 750) continue;
        const FVector Feet = Who->GetActorLocation() - FVector(0, 0, Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        if (P.Flee.IsZero())
        {
            double Best = 0;
            for (int32 I = 0; I < 8; ++I)
            {
                FHitResult Hit;
                const FVector To = Feet + FRotator(0, I * 45, 0).Vector() * 700, Mid = Feet + FVector(0, 0, 90);
                const double Free = GetWorld()->LineTraceSingleByChannel(Hit, Mid, To + FVector(0, 0, 90), ECC_Pawn, FCollisionQueryParams(TEXT("ObolonFlee"), false, Who)) ? Hit.Distance - 50 : 700;
                const FVector End = Feet + FRotator(0, I * 45, 0).Vector() * FMath::Max(0., Free);
                if (const double D = FVector::Dist(End, It->GetActorLocation()); D > Best) { Best = D; P.Flee = End; }
            }
        }
        for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::S}) PassKey(P, K, false);
        Cast<APlayerController>(Who->GetController())->SetControlRotation(FRotator(-6, (P.Flee - Feet).Rotation().Yaw, 0));
        PassKey(P, EKeys::W, FVector::Dist2D(P.Flee, Feet) > 60);
        PassKey(P, EKeys::LeftShift, true);
        return false;
    }
    if (!P.Flee.IsZero()) { P.Flee = FVector::ZeroVector; PassKey(P, EKeys::W, false); PassKey(P, EKeys::LeftShift, false); }
    // Рядом никого не видно, а здоровья мало — перевязаться прямо здесь; после боя — тоже.
    const UObolonInventory* Bag = AObolonPlayer::Get(this)->Inventory;
    const bool bBleeds = Who->Effects->Has(ObolonEffect::Bleeding) || Who->Effects->Has(ObolonEffect::HeavyBleeding);
    auto Helps = [&](const TCHAR* Id) { return Bag->Has(Id) > 0 && Who->Medicine->Helps(Id); };
    const bool bCan = Who->Medicine->IsBusy() || Helps(TEXT("Bandage")) || Helps(TEXT("Medkit"));
    const bool bHurt = (Who->Stats->GetHealth() < 80 || bBleeds) && !Spot && bCan;
    // Но не там, где по нему только что попали: враг выглянет снова.
    if (!Next || (bHurt && Near > (Who->Stats->GetHealth() < 60 ? 700 : 450) && P.Calm > 2.5f))
    {
        for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::W, EKeys::S}) PassKey(P, K, false);
        if (!bHurt) return !Who->Medicine->IsBusy();
        if (!Who->Medicine->IsBusy() && (P.Beat += Dt) > .4f) { P.Beat = 0; PassTap(P, EKeys::H); }
        return false;
    }
    UObolonArsenal* A = Who->Arsenal;
    // Плохо дело — за ближайшее укрытие, перевязаться.
    if (!bCan) P.bBack = false;
    if (Who->Stats->GetHealth() < 60 && !P.bBack && P.Heals < 7 && bCan && (P.Stand -= Dt) <= 0) { P.bBack = true; P.Beat = 0; if (!PassCover(P.Cover)) P.Cover = FVector(ObolonYard::Now.Behind * 100, City->GroundZ(ObolonYard::Now.Behind)); }
    if (P.bBack && Spot && NearSeen < 600 && !Who->Medicine->IsBusy()) { P.bBack = false; P.Stand = 4; } // враг вплотную: спиной не поворачиваться
    if (P.bBack || Who->Medicine->IsBusy())
    {
        for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::S}) PassKey(P, K, false);
        if (Who->Medicine->IsBusy()) { PassKey(P, EKeys::W, false); PassKey(P, EKeys::LeftShift, false); return false; }
        if (Who->Stats->GetHealth() > 80) { P.bBack = false; return false; }
        if (!PassWalk(P, P.Cover, true, 45)) return false;
        if (Spot && NearSeen < 1200) { P.bBack = false; P.Stand = 4; return false; } // нашли и здесь: отбиваться
        if ((P.Beat += Dt) > .3f) { P.Beat = 0; PassTap(P, EKeys::H); if (P.Heals >= 7) P.bBack = false; }
        return false;
    }
    // Передышка — дозарядить, а не идти к следующему с пятью патронами.
    if (A->GetAmmo() <= 0 || (!Spot && A->GetAmmo() < (P.Calm > 1 ? FMath::Max(6, A->GetWeapon()->MagazineSize / 2) : 6)))
    {
        PassKey(P, EKeys::LeftMouseButton, false);
        PassKey(P, EKeys::RightMouseButton, false);
        if (!A->IsReloading() && (P.Beat += Dt) > .4f) { P.Beat = 0; PassTap(P, EKeys::R); ++P.Loads; }
        PassKey(P, EKeys::W, false);
        return false;
    }
    if (Spot != P.Foe.Get()) { P.Foe = Spot; P.Seen = P.Idle = P.Step = 0; PassKey(P, EKeys::LeftMouseButton, false); }
    if (Spot) P.Hold = FMath::Max(0.f, P.Hold - Dt * 2); // мелькнул в проёме — ещё не повод ждать заново
    else if (Hot > 1 && (P.Hold += Dt) < 7)
    {
        // Идут вдвоём и больше: не лезть навстречу, а ждать на месте, пока выйдут под прицел.
        for (const FKey& K : {EKeys::W, EKeys::S, EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::LeftShift}) PassKey(P, K, false);
        Who->LookAt(Next->GetChest());
        return false;
    }
    else if (P.Hold > 10) P.Hold = 0;
    if (!Spot) { PassKey(P, EKeys::S, false); PassKey(P, EKeys::RightMouseButton, false); PassWalk(P, Next->GetActorLocation() - FVector(0, 0, 88), false, 45); return false; }
    P.Seen += Dt;
    // Пули уходят в укрытие — подойти. Ствол упёрся в стену — шаг назад.
    if (Spot->Stats->GetHealth() < P.FoeHealth - 3) P.Idle = 0;
    P.FoeHealth = Spot->Stats->GetHealth();
    P.Idle = A->IsReloading() ? P.Idle : P.Idle + Dt;
    if (P.Idle > 2.4f) { P.Idle = 0; P.Step = 1.1f; }
    if ((P.Step -= Dt) > 0) { PassKey(P, EKeys::LeftMouseButton, false); PassKey(P, EKeys::RightMouseButton, false); PassKey(P, EKeys::S, false); PassWalk(P, Spot->GetActorLocation() - FVector(0, 0, 88), false, 45); return false; }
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
            bool bFree = ObolonYard::Nearest(W, FVector2D(122.5, 54)) > 5 && Spot < 10, bWest = false;
            for (TActorIterator<AObolonGuard> It(W); It; ++It)
            {
                bFree &= ObolonYard::ModeOf(*It) == EObolonGuardMode::Patrol;
                // Дозорный видит груз со своего поста, южный проходит мимо щели. Игрок ждал бы, пока первый только отошёл, а второй только ушёл на запад: тогда времени хватает на весь путь.
                const FVector2D At = FVector2D(It->GetActorLocation()) / 100, Post(112.6, 45.3);
                if (P->Stage == 0 && It->GetId() == TEXT("WHS.Yard.Guard.Lookout"))
                {
                    // Только что ушёл со своего поста: весь круг впереди. По одной скорости судить нельзя, мимо поста он ходит и обратно.
                    if (FVector2D::Distance(At, Post) < 1.1) P->Stood = T;
                    bFree &= T - P->Stood < 20 && FVector2D::Distance(At, Post) > 1.6;
                }
                if (It->GetId() == TEXT("WHS.Yard.Guard.South"))
                {
                    // Начинать, пока он ещё идёт на запад: до того, как он постоит в углу и повернёт обратно, секунд пятнадцать. С грузом не выходить, когда он уже собирается назад.
                    P->Rest = FVector2D::Distance(At, FVector2D(109.4, 50.6)) < 1 ? P->Rest + W->GetDeltaSeconds() : 0;
                    if (P->Stage == 0) bFree &= At.Y > 53 && At.X > 115 && At.X < 118 && It->GetVelocity().X < -60;
                    bWest = At.X < 117 && (P->Rest > 0 ? P->Rest < 4 : It->GetVelocity().X < 20);
                }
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
            if (P->bAlarm || T > 520) return true;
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
                if (Spot > 50) { PassKey(*P, EKeys::E, false); ++P->Hides; P->Stage = 5; return false; } // заметили у груза: отойти, а не стоять
                PassUse(*P, ObolonYard::Thing(W, ObolonYard::Load));
                if (Board() > P->Loads) { PassKey(*P, EKeys::E, false); AObolonPlayer::Get(this)->ClosePanel(); P->Stage = 3; }
                return false;
            case 3:
                if (bWest && Spot < 45) P->Stage = 4; // не вовремя — сидеть в контейнере, пока южный не обойдёт круг
                return false;
            case 4:
                return PassGo(*P, ObolonYard::Gap, false);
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
