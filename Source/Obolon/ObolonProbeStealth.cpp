// Проверка охраны склада: -ProbePart=Stealth — патруль, зрение, слух, отвлечение, предупреждение;
// -ProbePart=Raid — бой, потеря из виду, тело, сохранение, выгрузка ячейки. Описание: Docs/Tests/StealthTests.md.
#include "ObolonProbe.h"
#include "ObolonVoice.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonCombat.h"
#include "ObolonExplore.h"
#include "ObolonGuard.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace ObolonProbeGuard
{
    static AObolonGuard* Guard(UWorld* W, const TCHAR* Name)
    {
        const FName Id(*FString::Printf(TEXT("WHS.Yard.Guard.%s"), Name));
        for (TActorIterator<AObolonGuard> It(W); It; ++It) if (It->GetId() == Id && !It->IsActorBeingDestroyed()) return *It;
        return nullptr;
    }
    static AObolonGuardZone* Zone(UWorld* W) { return AObolonGuardZone::Find(W, TEXT("WHS.Yard.Zone")); }
    /** Охрана склада: рядом стоит большой двор, его люди здесь не в счёт. */
    static bool Here(const AObolonGuard* G) { return G && G->GetId().ToString().StartsWith(TEXT("WHS.")); }
    static AActor* Thing(UWorld* W, const TCHAR* Id) { auto* R = W->GetSubsystem<UObolonWorldRegistrySubsystem>(); return R ? R->GetCellObjectActor(FName(Id)) : nullptr; }
    static const TCHAR* ModeName(EObolonGuardMode M) { static const TCHAR* N[] = {TEXT("патруль"), TEXT("проверка"), TEXT("поиск"), TEXT("предупреждение"), TEXT("бой"), TEXT("укрытие")}; return N[int32(M)]; }
    static EObolonGuardMode ModeOf(const AObolonGuard* G) { return G && G->GetBrain() ? G->GetBrain()->GetMode() : EObolonGuardMode::Patrol; }
    static FString Modes(UWorld* W)
    {
        FString Out;
        for (TActorIterator<AObolonGuard> It(W); It; ++It) if (Here(*It)) Out += FString::Printf(TEXT("%s%s %s"), Out.IsEmpty() ? TEXT("") : TEXT(", "), *It->GetId().ToString().Replace(TEXT("WHS.Yard.Guard."), TEXT("")), It->IsDead() ? TEXT("мёртв") : !It->IsAwake() ? TEXT("спит") : ModeName(ModeOf(*It)));
        return Out;
    }
    static int32 CountMode(UWorld* W, EObolonGuardMode M) { int32 N = 0; for (TActorIterator<AObolonGuard> It(W); It; ++It) if (Here(*It)) N += !It->IsDead() && It->IsAwake() && ModeOf(*It) == M; return N; }
    static void Calm(UWorld* W) { for (TActorIterator<AObolonGuard> It(W); It; ++It) if (Here(*It)) if (!It->IsDead()) It->Recall(); }
    struct FGuardMem { TMap<FName, FVector> From; TMap<FName, float> Far; FVector At = FVector::ZeroVector; float A = 0, B = 0, Real = 0; int32 N = 0, M = 0; bool bOk = false; double Near = 1e9; FString Text; };
}
using namespace ObolonProbeGuard;

void AObolonProbe::AddStealthChecks()
{
    TSharedRef<FGuardMem> Mem = MakeShared<FGuardMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    auto Put = [this, Ready](double X, double Y, float Yaw) { Then([this, X, Y, Yaw] { City->PlaceOnFoot(Me(), FVector2D(X, Y), Yaw); }, Ready); };
    // За бочкой у западного забора: отсюда двора не видно.
    Then([this] { City->SetHours(12); City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0); Me()->Arsenal->Stow(TEXT("Probe"), true); }, Ready);
    Then([] {}, [this](float T) { const AObolonGuardZone* Z = Zone(GetWorld()); int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->IsAwake(); return (Z && Z->IsReady() && N >= 5) || Late(T); });
    Then([this, Mem]
    {
        AObolonGuardZone* Z = Zone(GetWorld());
        int32 N = 0, Awake = 0, Armed = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) { ++N; Awake += It->IsAwake(); Armed += It->Arsenal->GetWeapon() && It->Arsenal->IsBlocked(); Mem->From.Add(It->GetId(), It->GetActorLocation()); Mem->Far.Add(It->GetId(), 0); }
        Check(TEXT("Охрана: сетка путей готова, все на постах"), Z && Z->IsReady() && N == 5 && Awake == 5, FString::Printf(TEXT("%d человек, проснулись %d, мест в сетке %d"), N, Awake, Z ? Z->GetGrid().Num() : 0));
        Check(TEXT("Спокойная охрана ходит с убранным оружием"), Armed == N, FString::Printf(TEXT("%d из %d"), Armed, N));
        const FVector Deck(11260, 4530, City->GroundZ(FVector2D(112.6, 45.3)) + 120);
        Check(TEXT("Площадка со ступенями входит в сетку путей"), Z && Z->GetGrid().Find(Deck, 60, 40) != INDEX_NONE, TEXT("да"));
    }, [](float) { return true; });
    // Маршруты: каждый ходит свой.
    Then([] {}, [this, Mem](float T)
    {
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) if (float* F = Mem->Far.Find(It->GetId())) *F = FMath::Max(*F, float(FVector::Dist2D(It->GetActorLocation(), Mem->From[It->GetId()])));
        return T > 45;
    });
    Then([this, Mem]
    {
        FString Out;
        bool bOk = true;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) { const int32 S = It->GetBrain()->GetStops(); bOk &= S >= 2 && Mem->Far[It->GetId()] > 180; Out += FString::Printf(TEXT("%s: %d ост., %.0f м; "), *It->GetId().ToString().RightChop(15), S, Mem->Far[It->GetId()] / 100); }
        Check(TEXT("Пять независимых маршрутов"), bOk, Out);
        Check(TEXT("Прохожий за забором никого не тревожит"), CountMode(GetWorld(), EObolonGuardMode::Patrol) == 5, Modes(GetWorld()));
        // Брошенная банка: у южной стены, игрок за забором.
        Calm(GetWorld());
    }, [](float T) { return T > 3; });
    Then([this, Mem]
    {
        UObolonWeapon* Can = UObolonGearLibrary::Get()->FindWeapon(TEXT("TinCan"));
        Mem->At = FVector(10640, 3080, City->GroundZ(FVector2D(106.4, 30.8)) + 30);
        AObolonThrown* A = Can ? AObolonThrown::Launch(Can, Me(), Mem->At + FVector(-150, 0, 160), FVector(260, 0, -60)) : nullptr;
        Mem->bOk = false;
        Mem->Near = 1e9;
        Mem->N = A != nullptr;
    }, [this, Mem](float T)
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("Yard"));
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) if (ModeOf(*It) == EObolonGuardMode::Curious) { Mem->bOk = true; Mem->Near = FMath::Min(Mem->Near, FVector::Dist2D(It->GetActorLocation(), Mem->At)); }
        return (Mem->bOk && Mem->Near < 350 && T > 3) || T > 25 || !G;
    });
    Then([this, Mem]
    {
        Check(TEXT("Брошенная банка отвлекает: идут проверить место шума"), Mem->N && Mem->bOk && Mem->Near < 400, FString::Printf(TEXT("подошли на %.1f м, %s"), Mem->Near / 100, *Modes(GetWorld())));
        Check(TEXT("Тревоги из-за банки нет"), !CountMode(GetWorld(), EObolonGuardMode::Warn) && !CountMode(GetWorld(), EObolonGuardMode::Fight), TEXT("да"));
    }, [this](float T) { return CountMode(GetWorld(), EObolonGuardMode::Patrol) == 5 || T > 30; });
    Then([this] { Check(TEXT("Никого не найдя, возвращаются к маршруту"), CountMode(GetWorld(), EObolonGuardMode::Patrol) == 5, Modes(GetWorld())); Calm(GetWorld()); }, [](float T) { return T > 3; });
    // Бочка от толчка и от пули, сирена, дверь.
    Then([this, Mem]
    {
        Mem->bOk = false;
        const int32 N = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()->GetCount();
        if (AActor* A = Thing(GetWorld(), TEXT("WHS.Yard.Loose.Barrel"))) if (auto* U = Cast<IObolonUsable>(A)) U->Execute_OnUsed(A, Me());
        Mem->N = N;
    }, [this, Mem](float T) { Mem->bOk |= CountMode(GetWorld(), EObolonGuardMode::Curious) + CountMode(GetWorld(), EObolonGuardMode::Search) > 0; return (Mem->bOk && T > 1) || T > 6; });
    Then([this, Mem]
    {
        Check(TEXT("Упавшая бочка гремит, охрана идёт смотреть"), Mem->bOk && GetWorld()->GetSubsystem<UObolonStealthSubsystem>()->GetCount() > Mem->N, Modes(GetWorld()));
        Calm(GetWorld());
    }, [](float T) { return T > 3; });
    Then([this, Mem]
    {
        Mem->bOk = false;
        if (AActor* A = Thing(GetWorld(), TEXT("WHS.Yard.Alarm"))) IObolonUsable::Execute_OnUsed(A, Me());
    }, [this, Mem](float T) { Mem->N = FMath::Max(T < .2f ? 0 : Mem->N, 5 - CountMode(GetWorld(), EObolonGuardMode::Patrol)); return T > 8; });
    Then([this, Mem]
    {
        Check(TEXT("Сирена поднимает многих"), Mem->N >= 3, FString::Printf(TEXT("%d из 5: %s"), Mem->N, *Modes(GetWorld())));
        if (AActor* A = Thing(GetWorld(), TEXT("WHS.Yard.Alarm"))) IObolonUsable::Execute_OnUsed(A, Me());
        Calm(GetWorld());
    }, [](float T) { return T > 3; });
    // Заметность: присед, темнота, выключатель.
    Then([this, Mem] { Mem->A = Me()->Stealth->GetVisibility(); Key(EKeys::C, true); }, [](float T) { return T > 1.2f; });
    Then([this, Mem]
    {
        Mem->B = Me()->Stealth->GetVisibility();
        Check(TEXT("Присед делает незаметнее"), Me()->bIsCrouched && Mem->B < Mem->A * .8f, FString::Printf(TEXT("%.0f → %.0f"), Mem->A, Mem->B));
        City->SetHours(1);
        City->PlaceOnFoot(Me(), FVector2D(100.8, 44), 0); // подальше от огня в бочке
    }, [this, Ready](float T) { return Ready(T) && T > 2.5f; });
    Then([this, Mem]
    {
        const float Dark = Me()->Stealth->GetVisibility();
        ReleaseAll();
        Check(TEXT("Ночью заметность ещё меньше"), Dark < Mem->B * .7f, FString::Printf(TEXT("%.0f"), Dark));
        City->PlaceOnFoot(Me(), FVector2D(115.2, 29.6), 0);
    }, [this, Ready](float T) { return Ready(T) && T > 1.6f; }); // глаз привыкает около полусекунды
    Then([this, Mem] { Calm(GetWorld()); Mem->A = Me()->Stealth->GetLight(); if (AActor* A = Thing(GetWorld(), TEXT("WHS.Yard.Switch"))) IObolonUsable::Execute_OnUsed(A, Me()); }, [](float T) { return T > 1.6f; });
    Then([this, Mem]
    {
        const float Now = Me()->Stealth->GetLight();
        Check(TEXT("Выключатель гасит прожекторы, во дворе темнее"), Now < Mem->A * .75f, FString::Printf(TEXT("свет %.2f → %.2f"), Mem->A, Now));
        if (AActor* A = Thing(GetWorld(), TEXT("WHS.Yard.Switch"))) IObolonUsable::Execute_OnUsed(A, Me());
        City->SetHours(12);
        if (Me()->bIsCrouched) Me()->UnCrouch();
    }, [](float T) { return T > .5f; });
    // Во двор через главный вход на глазах: сначала предупреждение, а не огонь.
    Put(133.2, 31.8, 180);
    Then([this, Mem] { Calm(GetWorld()); Me()->Stats->Refill(); Mem->A = Me()->Stats->GetHealth(); }, [](float T) { return T > 2; });
    Then([this, Mem] { City->PlaceOnFoot(Me(), FVector2D(122, 30.8), 0); Mem->B = 0; Mem->N = 0; }, [this, Mem](float T)
    {
        if (CountMode(GetWorld(), EObolonGuardMode::Warn) > 0) Mem->B += 1 / 60.f;
        Mem->N |= CountMode(GetWorld(), EObolonGuardMode::Fight) > 0;
        return Mem->B > 3 || T > 20;
    });
    Then([this, Mem]
    {
        Check(TEXT("Гостя во дворе замечают и просят уйти"), Mem->B > 2.5f && !Mem->N && FMath::IsNearlyEqual(Me()->Stats->GetHealth(), Mem->A, .1f), FString::Printf(TEXT("%s, здоровье %.0f"), *Modes(GetWorld()), Me()->Stats->GetHealth()));
        const auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
        Check(TEXT("Обнаружение видно интерфейсу"), All->GetDetection() >= 95 && All->GetAlert() == EObolonAlert::Alarmed, FString::Printf(TEXT("%.0f"), All->GetDetection()));
        City->PlaceOnFoot(Me(), FVector2D(131.6, 22), 90);
        Mem->N = 0;
    }, [this, Mem](float T) { Mem->N |= CountMode(GetWorld(), EObolonGuardMode::Fight) > 0; return (CountMode(GetWorld(), EObolonGuardMode::Warn) == 0 && T > 6) || T > 40; });
    Then([this, Mem]
    {
        Check(TEXT("Гость ушёл — огня нет"), !Mem->N && !CountMode(GetWorld(), EObolonGuardMode::Warn), Modes(GetWorld()));
        Calm(GetWorld());
        Me()->Arsenal->Unstow(TEXT("Probe"));
    }, [](float T) { return T > .5f; });
    // Память: шум за контейнером, игрок ушёл — ищут там, где слышали, а не там, где он теперь.
    Then([this, Mem]
    {
        City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0);
        Mem->At = FVector(11900, 2700, City->GroundZ(FVector2D(119, 27)) + 60);
    }, Ready);
    Then([this, Mem] { ObolonNoise::Make(Me(), Mem->At, 100, TEXT("Shot")); }, [](float T) { return T > 1.5f; });
    Then([this, Mem]
    {
        int32 N = 0, Wrong = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) if (ModeOf(*It) == EObolonGuardMode::Search) { ++N; Wrong += FVector::Dist2D(It->GetBrain()->GetInterest(), Me()->GetActorLocation()) < 900; }
        Check(TEXT("Ищут там, где слышали, а не там, где игрок"), N >= 2 && !Wrong, FString::Printf(TEXT("ищут %d, угадали игрока %d"), N, Wrong));
        Calm(GetWorld());
        UGameplayStatics::DeleteGameInSlot(UObolonCheckpointSubsystem::SlotName(), 0);
    }, [](float) { return true; });
}

void AObolonProbe::AddRaidChecks()
{
    TSharedRef<FGuardMem> Mem = MakeShared<FGuardMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    Then([this] { City->SetHours(12); City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0); }, Ready);
    Then([] {}, [this](float T) { const AObolonGuardZone* Z = Zone(GetWorld()); int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->IsAwake(); return (Z && Z->IsReady() && N >= 5) || Late(T); });
    Then([this] { AObolonPlayer::Get(this)->SaveGame(); }, [](float T) { return T > .3f; });
    // Скрытный удар: охранник не видел, кто.
    Then([this, Mem]
    {
        AObolonGuard* G = Guard(GetWorld(), TEXT("Yard"));
        Mem->M = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Mem->M += It->bDropped;
        if (!G) return;
        Mem->At = G->GetActorLocation();
        FObolonStrike S;
        S.Damage = 10;
        S.Kind = EObolonDamageKind::Bullet;
        S.Zone = EObolonHitZone::Chest;
        S.Bleed = 0;
        S.Direction = FVector(0, 1, 0);
        ObolonCombat::Deliver(G, S, Me());
    }, [](float T) { return T > .6f; });
    Then([this, Mem]
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("Yard"));
        Check(TEXT("Раненый из ниоткуда ищет, а не стреляет в игрока"), G && ModeOf(G) == EObolonGuardMode::Search && FVector::Dist2D(G->GetBrain()->GetInterest(), Me()->GetActorLocation()) > 500, Modes(GetWorld()));
        Check(TEXT("Крик собирает остальных"), CountMode(GetWorld(), EObolonGuardMode::Search) >= 2, Modes(GetWorld()));
        // Открытый бой: игрок у ворот двора, на виду.
        Me()->Stats->Refill();
        City->PlaceOnFoot(Me(), FVector2D(121.5, 31), 180);
        Mem->A = 100;
        Mem->N = 0;
    }, [this, Mem](float T)
    {
        Mem->A = FMath::Min(Mem->A, Me()->Stats->GetHealth());
        Mem->N = FMath::Max(Mem->N, CountMode(GetWorld(), EObolonGuardMode::Fight));
        if (const AObolonGuardZone* Z = Zone(GetWorld())) Mem->M = FMath::Max(T < .2f ? 0 : Mem->M, Z->CountShooters());
        if (Me()->Stats->GetHealth() < 60) { Me()->Stats->Refill(); Me()->Effects->Clear(); Mem->B += 40; }
        // Прячутся и стреляют очередями: четырнадцать секунд могут пройти и без попадания, полминуты на виду — уже нет.
        Mem->Real = T;
        return T > (Mem->A < 100 ? 14 : 30);
    });
    Then([this, Mem]
    {
        Check(TEXT("Бой: стреляют и попадают, но не мгновенно"), Mem->N >= 1 && Mem->A < 100 && Mem->B < 200 * Mem->N, FString::Printf(TEXT("в бою до %d, урон за %.0f с около %.0f"), Mem->N, Mem->Real, Mem->B + 100 - Me()->Stats->GetHealth()));
        FString Left;
        float Lost = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) { Left += FString::Printf(TEXT(" %.0f"), It->Stats->GetHealth()); Lost += It->Stats->MaxHealth - It->Stats->GetHealth(); }
        // Герой попал в одного и один раз, остальное — свои пули.
        Check(TEXT("Свои своих не расстреливают"), Lost < 70, TEXT("здоровье охраны после боя:") + Left);
        AObolonGuardBrain::FDeeds All;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It))
            if (const AObolonGuardBrain* B = It->GetBrain()) { const auto& D = B->GetDeeds(); All.Covers += D.Covers; All.Moves += D.Moves; All.Flanks += D.Flanks; All.Hops += D.Hops; All.Rolls += D.Rolls; All.Heals += D.Heals; }
        const AObolonGuardZone* Z = Zone(GetWorld());
        Check(TEXT("В бою прячутся и меняют место, стреляют не все сразу"), All.Covers > 0 && All.Moves > 0 && Mem->M <= 3, FString::Printf(TEXT("мест у укрытий %d, низких преград %d; занято укрытий %d, перебежек %d, заходов сбоку %d, перелезли %d, кувырков %d, перевязок %d; одновременно стреляли до %d"),
            Z ? const_cast<AObolonGuardZone*>(Z)->GetGrid().GetCovers().Num() : 0, Z ? const_cast<AObolonGuardZone*>(Z)->GetGrid().CountHops() : 0, All.Covers, All.Moves, All.Flanks, All.Hops, All.Rolls, All.Heals, Mem->M));
        Me()->Stats->Refill();
        Me()->Effects->Clear();
        City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0);
    }, [this, Mem](float T) { return (!CountMode(GetWorld(), EObolonGuardMode::Fight) && T > 3) || T > 40; });
    Then([this] { Check(TEXT("Потеряв из виду, переходят к поиску"), CountMode(GetWorld(), EObolonGuardMode::Search) >= 1 && !CountMode(GetWorld(), EObolonGuardMode::Fight), Modes(GetWorld())); }, [this](float T) { return CountMode(GetWorld(), EObolonGuardMode::Patrol) == 5 || T > 70; });
    Then([this, Mem]
    {
        Check(TEXT("Поиск кончается, все снова на маршрутах"), CountMode(GetWorld(), EObolonGuardMode::Patrol) == 5, Modes(GetWorld()));
        // Граната: разбегаются.
        const AObolonGuard* G = Guard(GetWorld(), TEXT("South"));
        UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(TEXT("GrenadeFrag"));
        Mem->N = 0;
        // Свои пули в бою их задевают: раненого граната добьёт, а дальше они нужны живыми.
        Mem->Text.Reset();
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) { Mem->Text += FString::Printf(TEXT(" %.0f"), It->Stats->GetHealth()); It->Stats->Refill(); }
        if (G && W) { Mem->At = G->GetActorLocation(); AObolonThrown::Launch(W, Me(), Mem->At + G->GetActorForwardVector() * 130 + FVector(0, 0, 40), FVector(0, 0, -50)); }
    }, [this, Mem](float T) { Mem->N |= CountMode(GetWorld(), EObolonGuardMode::Evade) > 0; Mem->A = FVector::Dist2D(Guard(GetWorld(), TEXT("South"))->GetActorLocation(), Mem->At); return T > 2.5f; });
    Then([this, Mem] { Check(TEXT("От гранаты убегают"), Mem->N && Mem->A > 250, FString::Printf(TEXT("за 2,5 с — %.1f м; здоровье до неё:%s"), Mem->A / 100, *Mem->Text)); for (TActorIterator<AObolonThrown> It(GetWorld()); It; ++It) It->Destroy(); Calm(GetWorld()); }, [this](float T) { const AObolonGuard* G = Guard(GetWorld(), TEXT("South")); return T > 3 && (!G || !G->IsDown() || T > 9); });
    // Взрыв рядом сбивает с ног: падает, встаёт и снова на ходу.
    Then([this, Mem]
    {
        AObolonGuard* G = Guard(GetWorld(), TEXT("South"));
        Mem->B = 1e6f;
        Mem->bOk = false;
        if (!G) return;
        G->Stats->Refill(); // граната из прошлого шага могла его задеть
        FObolonStrike S;
        S.Damage = 30;
        S.Kind = EObolonDamageKind::Blast;
        S.Bleed = 0;
        S.Direction = FVector(1, 0, 0);
        ObolonCombat::Deliver(G, S, nullptr);
    }, [this, Mem](float T)
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("South"));
        FTransform Head;
        if (G && G->IsDown() && G->GetFigure()->FindBone(TEXT("head"), Head)) Mem->B = FMath::Min(Mem->B, float(Head.GetLocation().Z - (G->GetActorLocation().Z - 88)));
        Mem->bOk |= G && G->IsDown();
        return (Mem->bOk && G && !G->IsDown()) || T > 8;
    });
    Then([] {}, [](float T) { return T > 2; });
    Then([this, Mem]
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("South"));
        FTransform Head;
        const bool bHead = G && G->GetFigure()->FindBone(TEXT("head"), Head);
        const double Tall = bHead ? Head.GetLocation().Z - (G->GetActorLocation().Z - 88) : 0;
        Check(TEXT("Взрыв сбивает с ног, потом охранник встаёт"), Mem->bOk && Mem->B < 90 && G && !G->IsDown() && !G->IsDead() && Tall > 120, FString::Printf(TEXT("голова опускалась до %.0f см, теперь %.0f см, %s"), Mem->B, Tall, G ? ModeName(ModeOf(G)) : TEXT("нет")));
        Calm(GetWorld());
    }, [](float T) { return T > 3; });
    // Смерть охранника: оружие одно и то же и лежит на земле, тело находят.
    Then([this, Mem]
    {
        AObolonGuard* G = Guard(GetWorld(), TEXT("Lookout"));
        Mem->Text.Reset();
        Mem->N = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Mem->N += It->bDropped;
        if (!G) return;
        // Спокойный носит его за спиной: в руках может быть пусто.
        if (G->Arsenal->GetSlots().Num()) Mem->Text = G->Arsenal->GetSlots()[0].Item.InstanceID.ToString();
        FObolonStrike S;
        S.Damage = 500;
        S.Kind = EObolonDamageKind::Bullet;
        S.Zone = EObolonHitZone::Head;
        S.Direction = FVector(1, 0, 0);
        ObolonCombat::Deliver(G, S, Me());
    }, [](float T) { return T > 3; });
    Then([this, Mem]
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("Lookout"));
        int32 Same = 0, N = 0;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) { N += It->bDropped; Same += It->Item.InstanceID.ToString() == Mem->Text; }
        Check(TEXT("Убитый роняет своё оружие, один экземпляр"), G && G->IsDead() && Same == 1 && N == Mem->N + 1 && !G->Arsenal->GetSlots().Num(), FString::Printf(TEXT("на земле %d, всего брошено %d"), Same, N - Mem->N));
        // Уйти далеко, пока ячейка не выгрузится, и вернуться: мёртвый остаётся мёртвым.
        City->PlaceOnFoot(Me(), City->GetPlaces()[1], 0);
    }, [this, Ready](float T) { return (Ready(T) && !Guard(GetWorld(), TEXT("Lookout"))) || Late(T); });
    Then([this] { City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0); }, [this, Ready](float T) { int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->IsAwake(); return (Ready(T) && N >= 4) || Late(T); });
    Then([this]
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("Lookout"));
        int32 N = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->GetId().ToString().StartsWith(TEXT("WHS."));
        Check(TEXT("После выгрузки и возвращения: мёртвый мёртв, остальные на местах"), G && G->IsDead() && N == 5, Modes(GetWorld()));
        AObolonPlayer::Get(this)->LoadGame();
    }, [this, Ready](float T) { int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->IsAwake(); return (Ready(T) && N >= 5) || (T > 20 && Late(T)); });
    Then([this]
    {
        int32 N = 0, Dead = 0, Drops = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) if (It->GetId().ToString().StartsWith(TEXT("WHS."))) { ++N; Dead += It->IsDead(); }
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It) Drops += It->bDropped;
        Check(TEXT("Загрузка до боя: все пятеро живы, лишнего оружия нет"), N == 5 && !Dead && !Drops, FString::Printf(TEXT("%s; на земле %d"), *Modes(GetWorld()), Drops));
        // За весь налёт: говорили, одну и ту же строку подряд не повторяли, при занятой группе молчали.
        const auto* V = UObolonVoices::Get(this);
        TMap<FString, FString> Was;
        int32 Twice = 0;
        if (V) for (const FString& L : V->GetLog())
        {
            FString Set, Line;
            L.Split(TEXT("_"), &Set, &Line, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
            FString& Last = Was.FindOrAdd(Set);
            Twice += Last == Line;
            Last = Line;
        }
        Check(TEXT("Голоса: говорят, подряд не повторяются, в группе говорит один"), V && V->GetSpoken() > 3 && !Twice, FString::Printf(TEXT("сказано %d, из них записью %d, промолчали из-за другого %d, повторов подряд %d, случаев %d"), V ? V->GetSpoken() : 0, V ? V->GetVoiced() : 0, V ? V->GetHeldBack() : 0, Twice, Was.Num()));
        for (const FString& S : {AObolonPlayer::GetSlot(), UObolonCheckpointSubsystem::SlotName()}) UGameplayStatics::DeleteGameInSlot(S, 0);
    }, [](float) { return true; });
}

// Бьёт ближайшего (или названного), пока не кончится время: идёт на него, смотрит на него и щёлкает кнопкой удара.
void AObolonProbe::AddFistChecks()
{
    struct FMem { float Took = 0, Was = 100, Click = 0, Fell = -1, Away = 0, Far = 0; int32 Hits = 0, Last = 0, Shots = 0, Kills = 0; bool bMet = false; };
    TSharedRef<FMem> Mem = MakeShared<FMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    auto Awake = [this](float T) { const AObolonGuardZone* Z = Zone(GetWorld()); int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->IsAwake(); return (Z && Z->IsReady() && N >= 5) || Late(T); };
    // Урон копится, а здоровье возвращается: так видно, сколько раз герой погиб бы.
    auto Bleed = [this, Mem]
    {
        const float Now = Me()->Stats->GetHealth();
        Mem->Took += FMath::Max(0.f, Mem->Was - Now);
        if (Now < 60) { Me()->Stats->Refill(); Me()->Effects->Clear(); }
        Mem->Was = Me()->Stats->GetHealth();
    };
    auto Reset = [this, Mem] { *Mem = FMem(); Me()->Stats->Refill(); Me()->Effects->Clear(); Mem->Was = Me()->Stats->GetHealth(); };
    auto Punch = [this, Mem](const AObolonGuard* G, float Dt)
    {
        const FVector To = G->GetActorLocation() - Me()->GetActorLocation();
        const double Off = To.Size2D();
        PC->SetControlRotation(FRotator(-4, To.Rotation().Yaw, 0));
        Key(EKeys::W, Off > 88);
        Key(EKeys::LeftShift, Off > 320);
        Mem->Click += Dt;
        Key(EKeys::LeftMouseButton, Off < 175 && FMath::Fmod(Mem->Click, .16f) < .06f);
        Mem->bMet |= Off < 150;
        if (Mem->bMet) { Mem->Far = FMath::Max(Mem->Far, float(Off)); if (Off > 420) Mem->Away += Dt; }
    };
    // 1. Один на один, остальные без сознания.
    Then([this] { City->SetHours(12); City->PlaceOnFoot(Me(), FVector2D(99.4, 24.8), 0); }, Ready);
    Then([] {}, Awake);
    Then([this, Reset]
    {
        AObolonPlayer::Get(this)->SaveGame();
        Me()->Arsenal->EquipSpecial(nullptr);
        const AObolonGuard* G = Guard(GetWorld(), TEXT("Yard"));
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It) && *It != G) It->Effects->Add(ObolonEffect::Stun, TEXT("Flash"), 90);
        if (G) { const FVector At = G->GetActorLocation() + G->GetActorForwardVector() * 170; City->PlaceAt(Me(), At - FVector(0, 0, 88), (-G->GetActorForwardVector()).Rotation()); }
        Reset();
    }, [](float T) { return T > .5f; });
    Then([] {}, [this, Mem, Bleed, Punch](float T)
    {
        const AObolonGuard* G = Guard(GetWorld(), TEXT("Yard"));
        if (!G || G->IsDead()) { if (Mem->Fell < 0) Mem->Fell = T; return true; }
        Punch(G, GetWorld()->GetDeltaSeconds());
        Bleed();
        Mem->Shots = G->Arsenal->GetShotCount();
        return T > 25 || Mem->Took >= 100;
    });
    Then([this, Mem, Reset]
    {
        ReleaseAll();
        Check(TEXT("Кулаками на одного: он дерётся, а не ждёт"), Mem->Took >= 45, FString::Printf(TEXT("герой получил %.0f урона, охранник %s, выстрелов %d"), Mem->Took, Mem->Fell < 0 ? TEXT("выстоял") : *FString::Printf(TEXT("упал через %.1f с"), Mem->Fell), Mem->Shots));
        Check(TEXT("Кулаками на одного: не убегает"), Mem->Away < .5f, FString::Printf(TEXT("дальше четырёх метров был %.1f с, самое большее %.1f м"), Mem->Away, Mem->Far / 100));
        AObolonPlayer::Get(this)->LoadGame();
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) It->Effects->Clear();
    }, Ready);
    // 2. На весь двор: пока герой не погиб бы.
    Then([] {}, Awake);
    Then([this, Reset]
    {
        Me()->Arsenal->EquipSpecial(nullptr);
        if (const AObolonGuard* G = Guard(GetWorld(), TEXT("Yard"))) { const FVector At = G->GetActorLocation() + G->GetActorForwardVector() * 170; City->PlaceAt(Me(), At - FVector(0, 0, 88), (-G->GetActorForwardVector()).Rotation()); }
        Reset();
    }, [](float T) { return T > .5f; });
    Then([] {}, [this, Mem, Bleed, Punch](float T)
    {
        const AObolonGuard* Near = nullptr;
        Mem->Kills = 0;
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It))
        {
            if (It->IsDead()) { ++Mem->Kills; continue; }
            if (!Near || FVector::DistSquared(It->GetActorLocation(), Me()->GetActorLocation()) < FVector::DistSquared(Near->GetActorLocation(), Me()->GetActorLocation())) Near = *It;
        }
        Mem->Fell = T;
        if (!Near) return true;
        Punch(Near, GetWorld()->GetDeltaSeconds());
        Bleed();
        return T > 70 || Mem->Took >= 100;
    });
    Then([this, Mem]
    {
        ReleaseAll();
        Check(TEXT("Кулаками на весь двор: охрану не перебить"), Mem->Took >= 100 && Mem->Kills <= 1, FString::Printf(TEXT("убито %d из 5, урона %.0f за %.0f с"), Mem->Kills, Mem->Took, Mem->Fell));
        AObolonPlayer::Get(this)->LoadGame();
        for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) It->Effects->Clear();
    }, Ready);
    // 3. Меткость: герой с автоматом стоит в открытую в пятнадцати метрах.
    Then([] {}, Awake);
    Then([this, Reset]
    {
        Me()->Arsenal->Arm(true);
        if (AObolonGuard* G = Guard(GetWorld(), TEXT("Yard")))
        {
            FObolonStrike S;
            S.Damage = 1;
            S.Kind = EObolonDamageKind::Bullet;
            S.Zone = EObolonHitZone::Chest;
            S.Bleed = 0;
            S.Direction = FVector(0, 1, 0);
            ObolonCombat::Deliver(G, S, Me());
        }
        City->PlaceOnFoot(Me(), FVector2D(121.5, 31), 180);
        Reset();
    }, [this](float T) { return CountMode(GetWorld(), EObolonGuardMode::Fight) > 0 || T > 25; });
    // Дробь и очередь одного кадра — одно попадание.
    auto Tally = [this, Mem]
    {
        const int32 Now = Me()->Combat->GetHits();
        if (Now > Mem->Last) ++Mem->Hits;
        Mem->Last = Now;
    };
    auto Shots = [this] { int32 N = 0; for (TActorIterator<AObolonGuard> It(GetWorld()); It; ++It) if (Here(*It)) N += It->Arsenal->GetShotCount(); return N; };
    for (const bool bRuns : {false, true})
    {
        Then([this, Mem, Shots, bRuns] { Mem->Last = Me()->Combat->GetHits(); Mem->Hits = 0; Mem->Shots = Shots(); Mem->Took = 0; Mem->Was = Me()->Stats->GetHealth(); }, [this, Mem, Bleed, Tally, Shots, bRuns](float T)
        {
            Bleed();
            Me()->Effects->Clear(); // кровь тоже считается попаданием
            Tally();
            if (bRuns) { const bool bLeft = FMath::Fmod(T, 2.4f) < 1.2f; Key(EKeys::A, bLeft); Key(EKeys::D, !bLeft); }
            Mem->Fell = T;
            return T > 25 || (T > 9 && Shots() - Mem->Shots >= 40); // меньше сорока выстрелов — слишком мало, чтобы сравнивать доли
        });
        Then([this, Mem, Shots, bRuns]
        {
            ReleaseAll();
            const int32 Fired = Shots() - Mem->Shots;
            const float Part = float(Mem->Hits) / FMath::Max(1, Fired);
            const FString Said = FString::Printf(TEXT("за %.0f с выстрелов %d, попаданий %d (%.0f%%), урона %.0f"), Mem->Fell, Fired, Mem->Hits, 100 * Part, Mem->Took);
            if (!bRuns) Check(TEXT("Меткость: стоящего в открытую достают"), Fired > 10 && Part > .4f, Said);
            else Check(TEXT("Меткость: бегущего боком достают, но не без промаха"), Fired > 5 && Part > .1f && Part < .8f, Said);
        }, [](float T) { return T > .2f; });
    }
    Then([this, Mem]
    {
        Me()->Stats->Refill();
        Me()->Effects->Clear();
        for (const FString& S : {AObolonPlayer::GetSlot(), UObolonCheckpointSubsystem::SlotName()}) UGameplayStatics::DeleteGameInSlot(S, 0);
        Calm(GetWorld());
    }, [](float T) { return T > .5f; });
}
