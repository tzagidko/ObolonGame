// Общее для ботов, которые проходят место целиком: двор склада (ObolonProbePass.cpp) и аванпосты (ObolonProbeOutpost.cpp).
#pragma once
#include "ObolonProbe.h"
#include "ObolonGuard.h"
#include "ObolonInteract.h"
#include "ObolonInterior.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"

struct AObolonProbe::FPass
{
    TArray<FVector> Path;
    TArray<float> Reach;        // насколько точно вставать в точки пути: в проёме — посередине
    TSet<FKey> Down;
    TMap<FKey, int32> Taps; // короткое нажатие: сколько кадров ещё держать
    FVector Goal = FVector::ZeroVector, Was = FVector::ZeroVector;
    FVector Cover = FVector::ZeroVector;
    TWeakObjectPtr<AObolonGuard> Foe;
    int32 Leg = 0; // какой отрезок обхода
    int32 Point = 0, Stage = 0, Loads = 0, Heals = 0, Hides = 0, Cans = 0;
    bool bBusy = false; // перевязывается: Heals считает перевязки, а не нажатия
    /** Ни шага и ни одного нового этапа дольше Long секунд: застрял, ждать нечего. */
    bool IsStuck(const FVector& At, float T, float Long)
    {
        if (StuckStage != Stage || FVector::Dist2D(At, StuckAt) > 60) { StuckStage = Stage; StuckAt = At; StuckFrom = T; }
        return T - StuckFrom > Long;
    }
    FVector StuckAt = FVector::ZeroVector;
    int32 StuckStage = -1;
    float StuckFrom = 0;
    float Told = -100;
    float Stood = -100, Rest = 0; // когда дозорный в последний раз был на посту и сколько южный стоит в углу
    FVector Flee = FVector::ZeroVector; // куда бежать от гранаты
    float Hold = 0;             // сколько ждёт, пока выйдут на него
    float Miss = 0;             // сколько уже не может дотянуться
    FKey Side;                  // упёрся: этой клавишей отходит
    FVector JamAt = FVector::ZeroVector;
    float Off = 0;              // сколько ещё отходить
    int32 Jams = 0;             // который раз упирается в одном месте
    float Said = -100;          // когда в последний раз писал в журнал
    float Repath = 0, Still = 0, Seen = 0, Beat = 0, Worst = 0, Lowest = 100, Waited = 0;
    float FoeHealth = 0, Idle = 0, Step = 0, Stand = 0; // сколько стреляет без толку и сколько ещё идти
    float Health = 100, Calm = 0; // здоровье в прошлом кадре и сколько секунд его не убавляли
    bool bAlarm = false, bBack = false;
};

namespace ObolonYard
{
    /** Какое место сейчас проходит бот: его зона, начало имён его людей и куда отойти, если укрытия рядом нет. */
    struct FPlace { const TCHAR* Zone; const TCHAR* Guards; FVector2D Behind; };
    inline FPlace Now = {TEXT("WHS.Yard.Zone"), TEXT("WHS.Yard."), FVector2D(100.4, 53.2)};
    inline bool Ours(const AObolonGuard* G) { return G && G->GetId().ToString().StartsWith(Now.Guards); }
    inline AObolonGuardZone* Zone(UWorld* W) { return AObolonGuardZone::Find(W, FName(Now.Zone)); }
    inline AActor* Thing(UWorld* W, const TCHAR* Id) { auto* R = W->GetSubsystem<UObolonWorldRegistrySubsystem>(); return R ? R->GetCellObjectActor(FName(Id)) : nullptr; }
    inline EObolonGuardMode ModeOf(const AObolonGuard* G) { return G && G->GetBrain() ? G->GetBrain()->GetMode() : EObolonGuardMode::Patrol; }
    inline void Tally(UWorld* W, int32& Alive, int32& Awake, bool& bAlarm)
    {
        Alive = Awake = 0;
        for (TActorIterator<AObolonGuard> It(W); It; ++It)
        {
            if (!Ours(*It)) continue;
            Alive += !It->IsDead();
            Awake += It->IsAwake() && !It->IsDead();
            bAlarm |= !It->IsDead() && (ModeOf(*It) == EObolonGuardMode::Warn || ModeOf(*It) == EObolonGuardMode::Fight);
        }
    }
    /** Свет аванпоста: гаснет, если выключить щиток или заглушить генератор, и возвращается. */
    inline bool Dark(const UObject* W, const FString& Dot)
    {
        const FName Board(*(Dot + TEXT("Board"))), Engine(*(Dot + TEXT("Generator")));
        auto* All = W->GetWorld()->GetSubsystem<UObolonInteriorSubsystem>();
        auto* Registry = UObolonWorldRegistrySubsystem::Get(W);
        if (!All || !Registry || !All->HasPower(Board)) return false;
        // Щитком и генератором распоряжается запись мира: по ней и живут лампы. Двигатель заводится две секунды, а запись меняется сразу.
        auto Turn = [&](FName Id, bool bOn)
        {
            FObolonCellObjectState S;
            Registry->GetCellObjectState(Id, S);
            S.ObjectId = Id;
            if (Id == Engine)
            {
                FObolonGeneratorSaveState G;
                G.GeneratorID = Engine;
                G.State = bOn ? EObolonGeneratorState::Running : EObolonGeneratorState::Off;
                ObolonState::Pack(G, S);
            }
            S.Values.Add(TEXT("On"), bOn ? TEXT("1") : TEXT("0"));
            Registry->SetCellObjectState(S);
            All->NotifyPower(Id);
        };
        bool bOk = true;
        for (const FName Id : {Board, Engine}) for (const bool bOn : {false, true})
        {
            Turn(Id, bOn);
            bOk &= All->HasPower(Board) == bOn;
        }
        return bOk;
    }
    /** Ближе всех к месту живой охранник, м. */
    inline double Nearest(UWorld* W, const FVector2D& M) { double D = 1e9; for (TActorIterator<AObolonGuard> It(W); It; ++It) if (Ours(*It) && !It->IsDead()) D = FMath::Min(D, FVector2D::Distance(FVector2D(It->GetActorLocation()) / 100, M)); return D; }
}
