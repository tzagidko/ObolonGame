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
#include "ObolonWeaponDisplay.h"
#include "Engine/World.h"
#include "EngineUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonFace, Log, All);

FName ObolonFace::NameOf(int32 Channel)
{
    static const TCHAR* const Pairs[] = {TEXT("Blink"), TEXT("Squint"), TEXT("BrowUp"), TEXT("BrowDown"), TEXT("BrowInner"), TEXT("CheekRaise"), TEXT("Smile"), TEXT("Frown"), TEXT("LipLift")};
    static const TCHAR* const Rest[] = {TEXT("Pucker"), TEXT("Wide"), TEXT("ChinRaise")};
    return Channel >= Pucker ? FName(Rest[Channel - Pucker]) : FName(*FString::Printf(TEXT("%s_%s"), Pairs[Channel % BlinkR], Channel < BlinkR ? TEXT("L") : TEXT("R")));
}

TArray<ObolonFace::FShape, TInlineAllocator<2>> ObolonFace::ShapesOf(int32 Channel)
{
    struct FWay { const TCHAR* Main; const TCHAR* Also; float Part; };
    static const FWay Pairs[] = {{TEXT("eyeBlink")}, {TEXT("eyeSquint")}, {TEXT("browOuterUp"), TEXT("browInnerUp"), .8f}, {TEXT("browDown")}, {TEXT("browInnerUp")}, {TEXT("cheekSquint")}, {TEXT("mouthSmile")}, {TEXT("mouthFrown")}, {TEXT("mouthUpperUp"), TEXT("noseSneer"), .5f}};
    if (Channel == Pucker) return {{TEXT("mouthPucker"), 1}};
    if (Channel == Wide) return {{TEXT("mouthStretchLeft"), 1}, {TEXT("mouthStretchRight"), 1}};
    if (Channel == ChinRaise) return {{TEXT("chinRaise"), 1}};
    const FWay& W = Pairs[Channel % BlinkR];
    auto Own = [Channel](const TCHAR* Name) { return FName(*(FString(Name) + (Channel < BlinkR ? TEXT("Left") : TEXT("Right")))); };
    TArray<FShape, TInlineAllocator<2>> Out{{Own(W.Main), 1}};
    if (W.Also) Out.Add({Own(W.Also), W.Part});
    return Out;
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
    // Рассматривает оружие — глаза идут за ним. Магазин пуст — брови сходятся, губы сжимаются.
    const FObolonInspect& Look = Man->GetInspect();
    const bool bHero = Figure->IsHero(), bLooks = bHero && Look.IsOn();
    if (bLooks && Figure->FindBone(TEXT("head"), Head))
    {
        const FVector At = Look.GetKind() == EObolonInspect::Fists ? (Figure->GetPalm(0).GetLocation() + Figure->GetPalm(1).GetLocation()) / 2 : Man->GetGun()->GetComponentTransform().TransformPositionNoScale(FVector(9, 0, 3));
        const FRotator Way = Head.InverseTransformVectorNoScale(At - Head.TransformPositionNoScale(FVector(8, 0, 6))).Rotation(); // глаза — впереди и выше сустава головы
        Eyes = FVector2D(FMath::Clamp(Way.Yaw, -20., 20.), FMath::Clamp(Way.Pitch, -16., 9.));
    }
    const UObolonWeapon* W = Man->Arsenal->GetWeapon();
    const bool bEmpty = bLooks && W && W->IsGun() && Man->Arsenal->GetAmmo() <= 0 && Look.GetTime() > Look.GetLong() * .45f;
    Empty += ((bEmpty ? 1.f : 0.f) - Empty) * (1 - FMath::Exp(-7 * Dt));
    Now.Gaze += (Eyes - Now.Gaze) * (bAwake ? 1 - FMath::Exp(-22 * Dt) : 1); // глаза быстрее лица
    bAwake = true;
    // Под ладонью глаза закрыты, на холодные руки он дует: это поверх настроения и на него не влияет.
    FObolonFaceNow Shown = Now;
    if (bHero) Idle(*Man, Dt, Shown);
    Man->GetFidget().Mimic(Shown);
    Figure->SetFace(&Shown, S.bBlinks);
}

// Не больше трёх мелочей и вполсилы: лицо живёт, а не играет.
void UObolonFaceComponent::Idle(const AObolonCharacter& Man, float Dt, FObolonFaceNow& Out)
{
    using namespace ObolonFace;
    auto Most = [&Out](EChannel C, float V) { Out.Weight[C] = FMath::Max(Out.Weight[C], V); };
    if (Empty > .01f)
    {
        for (const EChannel C : {BrowDownL, BrowDownR}) Most(C, .55f * Empty);
        Out.Press = FMath::Max(Out.Press, .6f * Empty);
    }
    const bool bCalm = Mood == EObolonMood::Calm;
    Wind += ((bCalm && Man.IsInStrongWind() ? 1.f : 0.f) - Wind) * (1 - FMath::Exp(-2 * Dt));
    if (Wind > .01f) for (const EChannel C : {SquintL, SquintR}) Most(C, .3f * Wind);
    if (!bCalm || Man.GetInspect().IsOn()) { Small = ESmall::None; NextSmall = FMath::Max(NextSmall, 5.f); return; }
    if (Small == ESmall::None)
    {
        if ((NextSmall -= Dt) > 0) return;
        Small = FMath::RandBool() ? ESmall::Smile : ESmall::Sigh;
        SmallAt = 0;
    }
    SmallAt += Dt;
    const float Long = Small == ESmall::Smile ? 3.2f : 2.6f, On = FMath::SmoothStep(0.f, .7f, SmallAt) * (1 - FMath::SmoothStep(Long - 1, Long, SmallAt));
    if (Small == ESmall::Smile)
    {
        Most(SmileL, .3f * On);
        Most(SmileR, .14f * On);
        Most(CheekRaiseL, .12f * On);
    }
    else
    {
        // Вдох — брови чуть вверх, выдох — губы размыкаются.
        const float In = FMath::SmoothStep(0.f, .6f, SmallAt) * (1 - FMath::SmoothStep(.8f, 1.5f, SmallAt)), Away = FMath::SmoothStep(.9f, 1.4f, SmallAt) * (1 - FMath::SmoothStep(1.9f, Long, SmallAt));
        Most(BrowInnerL, .2f * In);
        Most(BrowInnerR, .2f * In);
        Out.Jaw += 3 * Away;
        Most(Pucker, .12f * Away);
    }
    if (SmallAt >= Long) { Small = ESmall::None; NextSmall = FMath::FRandRange(14.f, 34.f); }
}
