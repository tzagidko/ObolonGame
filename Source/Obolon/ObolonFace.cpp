#include "ObolonFace.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonGuard.h"
#include "ObolonMantle.h"
#include "ObolonMelee.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "Engine/World.h"
#include "EngineUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonFace, Log, All);

FName ObolonFace::NameOf(int32 Channel)
{
    static const TCHAR* const Pairs[] = {TEXT("Blink"), TEXT("Squint"), TEXT("BrowUp"), TEXT("BrowDown"), TEXT("BrowInner"), TEXT("CheekRaise"), TEXT("Smile"), TEXT("Frown"), TEXT("LipLift")};
    static const TCHAR* const Rest[] = {TEXT("Pucker"), TEXT("Wide"), TEXT("ChinRaise")};
    return Channel >= Pucker ? FName(Rest[Channel - Pucker]) : FName(*FString::Printf(TEXT("%s_%s"), Pairs[Channel % BlinkR], Channel < BlinkR ? TEXT("L") : TEXT("R")));
}

FName UObolonFaceComponent::NameOf(EObolonMood In)
{
    static const TCHAR* const Names[] = {TEXT("Dead"), TEXT("Hit"), TEXT("Strain"), TEXT("Aim"), TEXT("Pain"), TEXT("Winded"), TEXT("Puff"), TEXT("Exhale"), TEXT("Alert"), TEXT("Calm")};
    return FName(Names[FMath::Min(int32(In), 9)]);
}

UObolonFaceComponent::UObolonFaceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics; // после тех, кто решает, что делает человек, и до позы
    Table = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Obolon/Faces/DT_Faces.DT_Faces")));
}

void UObolonFaceComponent::BeginPlay()
{
    Super::BeginPlay();
    if (UObolonCombatComponent* C = UObolonCombatComponent::Of(GetOwner())) C->OnDamaged.AddUniqueDynamic(this, &UObolonFaceComponent::Hurt);
    NextLook = FMath::FRandRange(.5f, 3.f);
    const UDataTable* T = Table.LoadSynchronous();
    if (!T || T->GetRowStruct() != FObolonFaceRow::StaticStruct())
    {
        static bool bTold = false;
        if (!bTold) UE_LOG(LogObolonFace, Warning, TEXT("Нет таблицы лиц %s: лица останутся спокойными (Tools\\NPC\\Import.ps1 -Step Faces)"), *Table.ToString());
        bTold = true;
        return;
    }
    for (int32 M = 0; M < int32(EObolonMood::Count); ++M)
    {
        const FObolonFaceRow* R = T->FindRow<FObolonFaceRow>(NameOf(EObolonMood(M)), TEXT("ObolonFace"));
        if (!R) { UE_LOG(LogObolonFace, Warning, TEXT("В таблице лиц нет строки %s"), *NameOf(EObolonMood(M)).ToString()); continue; }
        FState& S = States[M];
        S.In = FMath::Max(.03f, R->In);
        S.Hold = R->Hold;
        S.Breath = R->Breath;
        S.Rate = R->BreathRate;
        S.Look = R->Look;
        S.Idle = R->Idle;
        S.bBlinks = R->bBlinks;
        S.To.Jaw = R->Jaw;
        for (int32 I = 0; I < ObolonFace::Count; ++I)
        {
            const FString Full = ObolonFace::NameOf(I).ToString();
            const float* W = R->Channels.Find(FName(*Full));
            if (!W && I < ObolonFace::Pucker) W = R->Channels.Find(FName(*Full.LeftChop(2)));
            S.To.Weight[I] = W ? FMath::Clamp(*W, 0.f, 1.f) : 0;
        }
    }
    bReady = true;
}

void UObolonFaceComponent::Hurt(const FObolonDamageReport& Report) { if (Report.Final > 1 && Report.Direction != FVector::ZeroVector) HitAt = GetWorld()->GetTimeSeconds(); }

void UObolonFaceComponent::Startle(const UWorld* World, const FVector& At)
{
    if (!World) return;
    for (TActorIterator<AObolonCharacter> It(World); It; ++It)
        if (auto* F = It->FindComponentByClass<UObolonFaceComponent>(); F && FVector::DistSquared(It->GetActorLocation(), At) < FMath::Square(F->BlastRange)) F->HitAt = World->GetTimeSeconds();
}

EObolonMood UObolonFaceComponent::Choose(const AObolonCharacter& Man, const AActor*& Threat)
{
    using M = EObolonMood;
    const AObolonGuard* Guard = Cast<AObolonGuard>(&Man);
    const auto* Watch = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    if (Guard)
    {
        const AObolonGuardBrain* Brain = Guard->GetBrain();
        if (Brain && Brain->GetMode() != EObolonGuardMode::Patrol) Threat = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
    }
    else if (Watch && Watch->GetAlert() != EObolonAlert::Calm) Threat = Watch->GetNoticer();
    if (Forced != M::Count) return Forced;
    if (Man.Stats->IsDead()) return M::Dead;
    const double T = GetWorld()->GetTimeSeconds();
    if (T - HitAt < States[int32(M::Hit)].Hold) return M::Hit;
    if (Man.Melee->IsStriking() || Man.Throwing->IsTossing() || Man.Mantle->IsActive()) return M::Strain;
    if (Man.Arsenal->IsAiming() || Man.Throwing->IsAiming() || Man.Arsenal->GetTimeSinceShot() < .4f) return M::Aim;
    if (Man.Stats->GetHealth() < Man.Stats->LowHealth || Man.Effects->Has(ObolonEffect::Bleeding) || Man.Effects->Has(ObolonEffect::HeavyBleeding)) return M::Pain;
    if (!Guard)
    {
        const float Left = Man.Stats->GetStamina() / FMath::Max(1.f, Man.Stats->MaxStamina);
        bWinded = Left < (bWinded ? .5f : .22f); // отдышаться дольше, чем запыхаться
        if (bWinded) return M::Winded;
        if (Man.Smoking && Man.Smoking->bIsTakingPuff) return M::Puff;
        if (Man.Smoking && Man.Smoking->bIsExhaling) return M::Exhale;
    }
    return Threat ? M::Alert : M::Calm;
}

void UObolonFaceComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    const AObolonCharacter* Man = Cast<AObolonCharacter>(GetOwner());
    if (!bReady || !Man) return;
    UObolonRiderFigure* Figure = Man->Equipment->GetFigure();
    if (!Figure) Figure = Man->GetFigure();
    if (!Figure || !Figure->SeesFace(Range)) { bAwake = false; if (Figure) Figure->SetFace(nullptr); return; }
    const AActor* Threat = nullptr;
    Mood = Choose(*Man, Threat);
    const FState& S = States[int32(Mood)];
    const float Part = bAwake ? 1 - FMath::Exp(-3 * Dt / S.In) : 1; // только что показалось — сразу такое, как надо
    Clock += Dt;
    // Редкие движения: взгляд перескакивает, бровь поднимается.
    if ((NextLook -= Dt) < 0)
    {
        NextLook = FMath::FRandRange(1.1f, 4.5f);
        Glance = FMath::FRand() < .4f ? FVector2D::ZeroVector : FVector2D(FMath::FRandRange(-11.f, 11.f), FMath::FRandRange(-5.f, 4.f));
    }
    if ((NextBrow -= Dt) < 0) NextBrow = FMath::FRandRange(4.f, 11.f);
    Brow = FMath::Clamp(1 - FMath::Abs(NextBrow - .35f) / .35f, 0.f, 1.f);
    for (int32 I = 0; I < ObolonFace::Count; ++I)
    {
        float To = S.To.Weight[I];
        if (I == ObolonFace::BrowUpL || I == ObolonFace::BrowUpR) To = FMath::Min(1.f, To + .35f * S.Idle * Brow);
        Now.Weight[I] += (To - Now.Weight[I]) * Part;
    }
    // Вдох чуть короче выдоха.
    const float Wave = S.Breath > 0 ? .5f + .5f * FMath::Sin(Clock * S.Rate * 2 * PI + .5f * FMath::Sin(Clock * S.Rate * 2 * PI)) : 0;
    Now.Jaw += (S.To.Jaw + S.Breath * Wave - Now.Jaw) * Part;
    FVector2D Eyes = Glance * S.Idle;
    FTransform Head;
    if (Threat && S.Look > 0 && Figure->FindBone(TEXT("head"), Head))
    {
        const FRotator Way = Head.InverseTransformVectorNoScale(Threat->GetActorLocation() + FVector(0, 0, 60) - Head.GetLocation()).Rotation();
        if (FMath::Abs(Way.Yaw) < 95) Eyes = FMath::Lerp(Eyes, FVector2D(FMath::Clamp(Way.Yaw, -20., 20.), FMath::Clamp(Way.Pitch, -12., 9.)), double(S.Look)); // тот, кто за спиной, глаз не тянет
    }
    Now.Gaze += (Eyes - Now.Gaze) * (bAwake ? 1 - FMath::Exp(-22 * Dt) : 1); // глаза быстрее лица
    bAwake = true;
    // Под ладонью глаза закрыты, на холодные руки он дует: это поверх настроения и на него не влияет.
    FObolonFaceNow Shown = Now;
    Man->GetFidget().Mimic(Shown);
    Figure->SetFace(&Shown, S.bBlinks);
}
