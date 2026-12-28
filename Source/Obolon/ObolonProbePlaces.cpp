// Все пять аванпостов: -ProbePart=Outposts, один — ещё и -ProbePlace=OP3. Пилот к тому же проходит бот (ObolonProbeOutpost.cpp). Здесь проверяется то, без чего пройти нельзя:
//   люди стоят там, где поставлены; до их постов, ящиков, дверей и люков можно дойти с улицы; ценное заперто, ключ у старшего; после зачистки место отдано игроку.
#include "ObolonProbePass.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"

namespace ObolonPlaces
{
    using namespace ObolonYard;
    struct FSite { const TCHAR* Id; const TCHAR* Zone; const TCHAR* Dot; FVector2D Street; float Yaw; FVector2D Breach; };
    // Улица — в двадцати метрах от ворот, лицом к ним.
    static const FSite Sites[] = {
        {TEXT("OP1"), TEXT("OP1.Zone"), TEXT("OP1."), FVector2D(-404, 137), -90, FVector2D(-390.6, 103)},
        {TEXT("OP2"), TEXT("OP2.Zone"), TEXT("OP2."), FVector2D(185, -624), -90, FVector2D(195.2, -667)},
        {TEXT("OP3"), TEXT("OP3.Zone"), TEXT("OP3."), FVector2D(650, 825), 180, FVector2D(626.2, 814)},
        {TEXT("OP4"), TEXT("OP4.Zone"), TEXT("OP4."), FVector2D(-241, -597), 180, FVector2D(-267.5, -612)},
        {TEXT("OP5"), TEXT("OP5.Zone"), TEXT("OP5."), FVector2D(485, -54), -90, FVector2D(498.2, -101.5)},
    };
    static TArray<const FObolonCellObject*> All(UWorld* W, const TCHAR* Dot)
    {
        TArray<const FObolonCellObject*> R;
        auto* Reg = W->GetSubsystem<UObolonWorldRegistrySubsystem>();
        for (const TCHAR* C : {TEXT("Guard"), TEXT("Loot"), TEXT("Interactable")})
            for (const FName Id : Reg->GetObjects(C)) if (Id.ToString().StartsWith(Dot)) R.Add(Reg->FindObject(Id));
        return R;
    }
    static AActor* Of(UWorld* W, const FSite& S, const TCHAR* Tail) { return Thing(W, *(FString(S.Dot) + Tail)); }
    /** У двора из нескольких домов имена с приставкой дома: Door.B.Vault, Box.T.Main. Берётся то, что под замком. */
    static AActor* Locked(UWorld* W, const FSite& S, const TCHAR* Kind, const TCHAR* Tail)
    {
        AActor* Best = nullptr;
        for (const FObolonCellObject* O : All(W, S.Dot))
        {
            const FString Id = O->ObjectId.ToString().Mid(4);
            if (!Id.StartsWith(Kind) || !Id.EndsWith(Tail)) continue;
            AActor* A = Thing(W, *O->ObjectId.ToString());
            if (!Best || O->Param(TEXT("State")) == TEXT("Locked")) Best = A;
        }
        return Best;
    }
    /** Сколько из трёх (хранилище, отдых, обмен) сейчас доступно. */
    static int32 Offers(UWorld* W, const FSite& S, AActor* Who)
    {
        int32 N = 0;
        for (const TCHAR* Id : {TEXT("Storage"), TEXT("Rest"), TEXT("Trade")})
        {
            FObolonInteractionData D;
            if (const auto* U = Cast<IObolonUsable>(Of(W, S, Id))) U->GetInteractionData(Who, D);
            N += D.bEnabled && !D.InteractionID.IsNone();
        }
        return N;
    }
}

void AObolonProbe::AddPlaceChecks()
{
    using namespace ObolonPlaces;
    FString Only;
    FParse::Value(FCommandLine::Get(), TEXT("ProbePlace="), Only);
    for (const FSite& S : Sites)
    {
        if (!Only.IsEmpty() && Only != S.Id) continue;
        TSharedRef<double> From = MakeShared<double>(0);
        auto Ready = [this, S](float T)
        {
            AObolonGuardZone* Z = AObolonGuardZone::Find(GetWorld(), FName(S.Zone));
            return (!City->IsHolding() && T > 2 && Z && Z->IsFresh() && Z->GetGrid().GetDoors().Num() > 1 && Locked(GetWorld(), S, TEXT("Box."), TEXT("Main"))) || Late(T);
        };
        Then([this, S, From]
        {
            Now = {S.Zone, S.Dot, S.Street};
            *From = FPlatformTime::Seconds();
            City->SetHours(12);
            City->PlaceOnFoot(Me(), S.Street, S.Yaw);
            Me()->Arsenal->Stow(TEXT("Probe"), true);
        }, Ready);
        Then([this, S, From]
        {
            UWorld* W = GetWorld();
            const TArray<const FObolonCellObject*> List = All(W, S.Dot);
            AObolonGuardZone* Z = Zone(W);
            const double Wait = FPlatformTime::Seconds() - *From;
            int32 Men = 0, Up = 0, Things = 0, Live = 0;
            FString Lost, Far, Shut;
            const FVector In(S.Breach * 100, City->GroundZ(S.Breach));
            // Ближе всего, куда можно встать, и сколько оттуда до вещи.
            auto Reach = [&](const FVector& To, float Flat, float Up_) -> FString
            {
                TArray<FVector> Path;
                if (!Z || !Z->GetGrid().FindPath(In, To, Path) || Path.IsEmpty()) return TEXT("нет пути");
                const FVector D = To - Path.Last();
                return D.Size2D() <= Flat && FMath::Abs(D.Z) <= Up_ ? FString() : FString::Printf(TEXT("%.0f см, по высоте %.0f, встал в %s"), D.Size2D(), D.Z, *Path.Last().ToCompactString());
            };
            if (Z && FParse::Param(FCommandLine::Get(), TEXT("DumpGrid"))) Z->GetGrid().Dump(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Grid_%s.txt"), S.Id));
            const bool bTower = FCString::Strcmp(S.Id, TEXT("OP5")) == 0, bCellar = FCString::Strcmp(S.Id, TEXT("OP4")) == 0 || FCString::Strcmp(S.Id, TEXT("OP1")) == 0;
            const TArray<const TCHAR*> Behind = bTower ? TArray<const TCHAR*>{TEXT("Box.T.Ammo"), TEXT("Box.T.Main"), TEXT("Rack"), TEXT("Armor"), TEXT("Hatch.In")} : bCellar ? TArray<const TCHAR*>{TEXT("Box.Main"), TEXT("Hatch.In")} : TArray<const TCHAR*>();
            for (const FObolonCellObject* O : List)
            {
                const FString Id = O->ObjectId.ToString().Mid(4);
                AActor* A = Thing(W, *O->ObjectId.ToString());
                if (Id.StartsWith(TEXT("Man.")))
                {
                    ++Men;
                    const auto* G = Cast<AObolonGuard>(A);
                    if (!G || G->GetRoute().IsEmpty()) { Lost += TEXT(" ") + Id + TEXT("(нет)"); continue; }
                    const FVector At = G->GetActorLocation() - FVector(0, 0, 88);
                    double Near = 1e9;
                    for (const auto& R : G->GetRoute()) Near = FMath::Min(Near, FMath::Abs(At.Z - R.At.Z) < (G->IsReserve() ? 100 : 60) ? FVector::Dist2D(At, R.At) : 1e9);
                    // Запасной ждёт своего часа на первом посту, остальные ходят между постами.
                    if (Near > 1500) Lost += FString::Printf(TEXT(" %s(в %s)"), *Id, *At.ToCompactString());
                    else ++Up;
                    if (O->Number(TEXT("Hold")) > 0) continue; // на вышке и на крыше служат не сходя
                    for (int32 K = 0; K < G->GetRoute().Num(); ++K)
                        if (const FString Why = Reach(G->GetRoute()[K].At, 90, 90); !Why.IsEmpty()) Far += FString::Printf(TEXT(" %s/%d(%s)"), *Id, K, *Why);
                    continue;
                }
                // За запертой стальной дверью и у люка, который ведёт туда же, ходить некому.
                if (Behind.ContainsByPredicate([&](const TCHAR* K) { return Id == K; })) continue;
                if (Id == TEXT("Zone") || Id.StartsWith(TEXT("Lamp.")) || Id.StartsWith(TEXT("Torch.")) || Id.StartsWith(TEXT("Loose."))) continue;
                ++Things;
                if (!A) { Lost += TEXT(" ") + Id + TEXT("(нет)"); continue; }
                ++Live;
                FVector At = A->GetActorLocation();
                float Wide = 0;
                if (const auto* D = Cast<AObolonDoor>(A)) At = D->GetMiddle(Wide);
                // Аптечка висит на стене: ближе всего к ней может оказаться площадка лестницы этажом ниже.
                FString Why = Reach(At, 190, 195);
                if (!Why.IsEmpty() && Reach(At - FVector(0, 0, 110), 190, 195).IsEmpty()) Why.Reset();
                if (!Why.IsEmpty()) Far += FString::Printf(TEXT(" %s(%s)"), *Id, *Why);
            }
            Check(FString::Printf(TEXT("%s: всё на месте, люди на постах"), S.Id), Lost.IsEmpty() && Men > 0 && Things > 0, FString::Printf(TEXT("людей %d из %d, вещей %d из %d, точек сетки %d, перелазов %d, готово через %.1f с;%s"), Up, Men, Live, Things, Z ? Z->GetGrid().Num() : 0, Z ? Z->GetGrid().CountHops() : 0, Wait, *Lost));
            Check(FString::Printf(TEXT("%s: от пролома можно дойти до постов, дверей и ящиков"), S.Id), Far.IsEmpty(), Far.IsEmpty() ? TEXT("да") : Far);
            Check(FString::Printf(TEXT("%s: без щитка или генератора гаснет всё"), S.Id), Dark(this, S.Dot), TEXT("щиток, генератор"));
            const auto* V = Cast<AObolonDoor>(Locked(W, S, TEXT("Door."), TEXT("Vault")));
            const FString Key = FString::Printf(TEXT("KeyVault%s"), S.Id + 2);
            const FObolonCellObject* Boss = W->GetSubsystem<UObolonWorldRegistrySubsystem>()->FindObject(FName(*(FString(S.Dot) + TEXT("Man.Boss"))));
            const bool bKey = Boss && Boss->Param(TEXT("Items")).Contains(Key);
            const auto* Box = Cast<AObolonLootContainer>(Locked(W, S, TEXT("Box."), TEXT("Main")));
            const int32 Open = Offers(W, S, Me());
            Check(FString::Printf(TEXT("%s: хранилище заперто, ключ у старшего, пока занято — ни отдыха, ни обмена"), S.Id), V && V->GetState() == EObolonDoorState::Locked && bKey && Box && Open == 0,
                FString::Printf(TEXT("дверь %d, ключ %d, ящик %d, открыто %d из 3"), V ? int32(V->GetState()) : -1, bKey, Box != nullptr, Open));
        }, [](float) { return true; });
        // Больше всего людей — в большом дворе: сколько они стоят спокойными и в бою. Герой в это время бессмертен.
        if (FCString::Strcmp(S.Id, TEXT("OP5")) == 0)
        {
            struct FCost { double Body = 0, Pose = 0, Mind = 0; int32 Frames = 0, Men = 0; };
            TSharedRef<FCost> C = MakeShared<FCost>();
            for (const bool bFight : {false, true})
            {
                Then([this, C, S, bFight] { *C = FCost(); if (bFight) { City->PlaceOnFoot(Me(), FVector2D(485, -72), S.Yaw); if (AObolonGuardZone* Z = Zone(GetWorld())) Z->Rouse(); } }, [this, C, bFight](float T)
                {
                    Me()->Stats->Refill();
                    if (T < (bFight ? 4 : 1)) { C->Body = FObolonGuardCost::Body; C->Pose = FObolonGuardCost::Pose; C->Mind = FObolonGuardCost::Mind; return false; }
                    ++C->Frames;
                    int32 Alive = 0, Awake = 0; bool bAlarm = false;
                    Tally(GetWorld(), Alive, Awake, bAlarm);
                    C->Men = FMath::Max(C->Men, Awake);
                    return T > (bFight ? 12 : 6);
                });
                Then([this, C, bFight]
                {
                    const double N = FMath::Max(1, C->Frames), Body = (FObolonGuardCost::Body - C->Body) * 1000 / N, Pose = (FObolonGuardCost::Pose - C->Pose) * 1000 / N, Mind = (FObolonGuardCost::Mind - C->Mind) * 1000 / N;
                    Check(FString::Printf(TEXT("Игровой поток: тела, позы и мысли — %s люди — укладываются в 1 мс на кадр"), bFight ? TEXT("в бою") : TEXT("спокойные")), Body + Pose + Mind <= 1, FString::Printf(TEXT("не спят %d, тела %.2f мс, позы %.2f мс, мысли %.2f мс, кадров %d"), C->Men, Body, Pose, Mind, C->Frames));
                }, [](float) { return true; });
            }
        }
        Then([this] { for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Ours(*It) && !It->IsDead()) It->Stats->Damage(10000); }, [this, S](float T) { return (T > 2 && AObolonGuardZone::IsFree(this, FName(S.Zone))) || T > 12; });
        Then([this, S]
        {
            int32 Alive = 0, Awake = 0; bool bAlarm = false;
            Tally(GetWorld(), Alive, Awake, bAlarm);
            const int32 Open = Offers(GetWorld(), S, Me());
            Check(FString::Printf(TEXT("%s: после зачистки место ваше — хранилище, отдых и обмен"), S.Id), !Alive && Open == 3 && AObolonGuardZone::IsFree(this, FName(S.Zone)), FString::Printf(TEXT("живых %d, открыто %d из 3"), Alive, Open));
        }, [](float T) { return T > .3f; });
    }
}
