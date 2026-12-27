#include "ObolonMantle.h"
#include "ObolonCharacter.h"
#include "ObolonMotion.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonMountComponent.h"
#include "ObolonRoll.h"
#include "ObolonSlide.h"
#include "ObolonWeapon.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarObolonMantle(TEXT("Obolon.Mantle"), 1, TEXT("Подъёмы на препятствия: 1 — есть, 0 — только прыжок."));

namespace
{
/** Разметка клипа: секунды и сантиметры на SK_Rider. Другой клип — другие числа. */
struct FClimb
{
    float Rise, Ahead;          // на сколько таз поднимается и уходит вперёд от начала до конца
    float UpFrom, UpTo;         // капсула поднимается
    float OverFrom, Free, End;  // идёт вперёд; можно бежать дальше; клип кончился
    float SetFrom, SetTo;       // начало клипа съезжает к настоящему краю
    float AirFrom, AirTo;       // с этого промежутка клип идёт, если край пойман в полёте: где таз на той же высоте над краем
    float Grab[2], Loose[2];    // рука легла на край и отпустила: опорная и вторая. В высоком — левая и правая
    float Shown, Before;        // край в клипе впереди от начала; запястье от края внутрь
};
constexpr FClimb ClimbHigh = {193.1f, 62.8f, .3f, .85f, .95f, 2.f, 2.55f, .27f, .55f, .3f, .9f, {.53f, .53f}, {1.88f, 1.22f}, 48, -2};
constexpr FClimb ClimbLow = {97.2f, 63, .3f, .68f, .5f, 1.f, 1.45f, .27f, .5f, .3f, .62f, {.3f, .34f}, {.72f, .5f}, 43, -4};
constexpr float ClimbPast = 15;               // встаёт за краем
constexpr float ClimbApart = 27, ClimbAbove = 1;   // запястье: в сторону, над краем
constexpr float ClimbLeast = 8;               // в полёте: ниже герой перешагнёт сам
constexpr float ClimbLands[] = {.18f, .24f};   // захват в полёте, низкий и высокий: через сколько тело у стены, а руки на краю, с
constexpr float ClimbCalm = 1500;             // разгон, пока клип тает: тело ещё разгибается, см/с²
constexpr float ClimbMost = .84f;                        // какую часть пути вперёд капсула проходит к моменту Free
const FClimb& Of(EObolonClimb Kind) { return Kind >= EObolonClimb::High ? ClimbHigh : ClimbLow; }
float Ease(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
/** Кривая между двумя точками с заданными скоростями в них. X — от 0 до 1, Long — сколько она длится. */
template <typename T> T Between(const T& A, const T& VA, const T& B, const T& VB, float X, float Long)
{
    const float X2 = X * X, X3 = X2 * X;
    return A * (2 * X3 - 3 * X2 + 1) + VA * (Long * (X3 - 2 * X2 + X)) + B * (3 * X2 - 2 * X3) + VB * (Long * (X3 - X2));
}
// ---- Прыжок к краю: где в клипе кончаются присед, толчок, полёт, вис и подтягивание и как быстро он в этих местах идёт
constexpr float LeapKeys[] = {0, .27f, .38f, .45f, .475f, .83f}, LeapRates[] = {1.35f, 1, .5f, .12f, .45f, 1.35f};
constexpr float HangLow = 96, HangSag = 5; // повис: таз ниже края; на сколько ещё провисает
constexpr float HangNear = 11;             // и на сколько ближе к стене, чем в клипе: руки почти прямые
}

UObolonMantleComponent::UObolonMantleComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

AObolonCharacter* UObolonMantleComponent::Me() const { return CastChecked<AObolonCharacter>(GetOwner()); }

bool UObolonMantleComponent::HasRoom() const
{
    const UCapsuleComponent* Body = Me()->GetCapsuleComponent();
    const float Half = Me()->GetDefaultHalfHeight(), Wide = Body->GetUnscaledCapsuleRadius();
    return !GetWorld()->OverlapBlockingTestByChannel(To + FVector(0, 0, Half + 1), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Wide, Half), FCollisionQueryParams(TEXT("ObolonMantle"), false, Me()));
}

bool UObolonMantleComponent::FindEdge(const FVector& Way, float Far, float Lowest, float Top_)
{
    const AObolonCharacter* Man = Me();
    const UWorld* World = GetWorld();
    const UCapsuleComponent* Body = Man->GetCapsuleComponent();
    const float Half = Body->GetScaledCapsuleHalfHeight(), Wide = Body->GetScaledCapsuleRadius();
    From = Man->GetActorLocation() - FVector(0, 0, Half);
    const FCollisionQueryParams Q(TEXT("ObolonMantle"), false, Man);
    const float Steep = Man->GetCharacterMovement()->GetWalkableFloorZ();

    // Стена: узкая капсула по всей высоте, на которой край может оказаться.
    const float Foot = FMath::Max(3.f, Lowest - 8), Tall = FMath::Max(12.f, (Top_ - Foot) / 2);
    const FVector Mid = From + FVector(0, 0, Foot + Tall);
    FHitResult Wall;
    if (!World->SweepSingleByChannel(Wall, Mid, Mid + Way * (Wide + Far), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(12, Tall), Q)) return Refuse(TEXT("впереди пусто"));
    if (Wall.bStartPenetrating) return Refuse(TEXT("вплотную внутри"));
    // На людей, лошадей, машины и мишени со здоровьем не лезет, на то, куда вставать запрещено, тоже.
    const UPrimitiveComponent* Thing = Wall.GetComponent();
    if (Cast<APawn>(Wall.GetActor()) || (Wall.GetActor() && Wall.GetActor()->FindComponentByClass<UObolonStats>()) || (Thing && Thing->GetComponentVelocity().SizeSquared() > 100)) return Refuse(TEXT("оно живое или едет"));
    if (Thing && (Thing->CanCharacterStepUpOn == ECB_No || Thing->ComponentHasTag(TEXT("NoClimb")) || Wall.GetActor()->ActorHasTag(TEXT("NoClimb")))) return Refuse(TEXT("сюда нельзя"));
    In = -Wall.ImpactNormal.GetSafeNormal2D();
    if (In.IsNearlyZero() || Wall.ImpactNormal.Z >= Steep) return Refuse(TEXT("это склон, а не стена"));
    if ((In | Way) < .64) return Refuse(TEXT("слишком наискось"));

    // Верх: сразу за краем и чуть глубже. Узкая кромка — не площадка.
    auto Down = [&](double Deep, double Zed, float Lift, float Drop, FHitResult& Hit)
    {
        const FVector At = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Zed) + In * Deep;
        return World->SweepSingleByChannel(Hit, At + FVector(0, 0, Lift), At - FVector(0, 0, Drop), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(8), Q) && !Hit.bStartPenetrating && Hit.ImpactNormal.Z >= Steep;
    };
    FHitResult Top, Deeper;
    if (!Down(ClimbPast, From.Z + Top_, 20, Top_ - Lowest + 20, Top)) return Refuse(TEXT("верха не нашёл: слишком высоко, круто или что-то стоит"));
    const double High_ = Top.ImpactPoint.Z - From.Z;
    if (High_ < Lowest || High_ > Top_) return Refuse(High_ < Lowest ? TEXT("слишком низко") : TEXT("слишком высоко"));
    if (!Down(Depth, Top.ImpactPoint.Z, 30, 30, Deeper)) return Refuse(TEXT("наверху слишком узко"));
    Edge = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Top.ImpactPoint.Z);
    To = FVector(Edge.X, Edge.Y, FMath::Max(Top.ImpactPoint.Z, Deeper.ImpactPoint.Z) + 2) + In * ClimbPast;
    Near = FVector(Edge.X, Edge.Y, From.Z) - In * (Wide + 3);
    if (((Near - From) | In) < 0) Near = From; // уже ближе
    Ledge = Top.GetComponent();
    LedgeAt = Ledge.IsValid() ? Ledge->GetComponentTransform() : FTransform::Identity;

    // Место встать во весь рост и место, где тело поднимается.
    if (!HasRoom()) return Refuse(TEXT("наверху негде встать"));
    FHitResult Up;
    const FVector Chest = FVector(Near.X, Near.Y, From.Z + FMath::Min(120., High_));
    if (World->SweepSingleByChannel(Up, Chest, FVector(Chest.X, Chest.Y, Edge.Z + 70), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(18), Q)) return Refuse(TEXT("над головой занято"));

    // Край под каждой ладонью свой: круглая тумба уходит назад, камень неровный.
    const FVector Right = FVector::CrossProduct(FVector::UpVector, In);
    for (int32 S = 0; S < 2; ++S)
    {
        Wrist[S] = Edge + Right * (S ? 14 : -14);
        for (const float Side : {ClimbApart, 20.f, 13.f})
        {
            FHitResult Face, Lip;
            const FVector At = Edge + Right * (S ? Side : -Side) - FVector(0, 0, 9);
            if (!World->LineTraceSingleByChannel(Face, At - In * 20, At + In * 26, ECC_Pawn, Q) || Face.bStartPenetrating) continue;
            const FVector Over = Face.ImpactPoint + In * 5;
            if (!World->LineTraceSingleByChannel(Lip, Over + FVector(0, 0, 30), Over - FVector(0, 0, 12), ECC_Pawn, Q) || Lip.bStartPenetrating || Lip.ImpactNormal.Z < .5) continue;
            Wrist[S] = FVector(Face.ImpactPoint.X, Face.ImpactPoint.Y, Lip.ImpactPoint.Z);
            break;
        }
    }
    return true;
}

bool UObolonMantleComponent::TryStart(const FVector& Way, bool bMoved)
{
    AObolonCharacter* Man = Me();
    if (bActive) return true;
    if (!CVarObolonMantle.GetValueOnGameThread()) return Refuse(TEXT("выключено"));
    if (!Man->Mount->IsOnFoot() || Man->bIsCrouched || !Man->GetCharacterMovement()->IsMovingOnGround() || !Man->GetFigure() || !Man->GetFigure()->IsSkinned() || Way.IsNearlyZero()) return Refuse(TEXT("сейчас нельзя"));
    const FVector Go = Way.GetSafeNormal2D();
    const float Along = FMath::Max(0.f, float(Man->GetVelocity() | Go));
    if (!FindEdge(Go, Reach + Along * ReachTime, MinHeight, MaxHeight)) return false;
    Begin(Go, false, bMoved);
    return bActive;
}

bool UObolonMantleComponent::TryCatch(const FVector& Way)
{
    AObolonCharacter* Man = Me();
    const UCharacterMovementComponent* M = Man->GetCharacterMovement();
    if (bActive || !CVarObolonMantle.GetValueOnGameThread() || !Man->Mount->IsOnFoot() || Man->bIsCrouched || !M->IsFalling() || !Man->GetFigure() || !Man->GetFigure()->IsSkinned() || Way.IsNearlyZero()) return false;
    const FVector Go = Way.GetSafeNormal2D();
    const double Feet = Man->GetActorLocation().Z - Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // Выше, чем с земли, прыжок достать не помогает: по этому пределу строятся заборы.
    const float Top = float(FMath::Min(double(StretchHeight) - 5, Takeoff + MaxHeight - Feet));
    if (Top < 12 || !FindEdge(Go, AirReach + .02f * FMath::Max(0.f, float(Man->GetVelocity() | Go)), ClimbLeast, Top)) return false;
    // Перелетает и так: хватать нечего.
    const float Along = float(Man->GetVelocity() | In), Gap = float((Near - From) | In), Soon = Along > 20 ? FMath::Max(0.f, Gap) / Along : .1f;
    const float Then = float(Feet) + float(Man->GetVelocity().Z) * Soon + .5f * M->GetGravityZ() * Soon * Soon;
    if (Then > Edge.Z - 4) return Refuse(TEXT("и так долетит"));
    if (Man->GetVelocity().Z > 260) return Refuse(TEXT("ещё взлетает"));
    if (Edge.Z - Feet < 40 && Gap > 14 && Along > 100) return Refuse(TEXT("стопой ещё не достать")); // руками опереться не на что: ждёт, пока край будет под ногой
    Begin(Go, true, true);
    return bActive;
}

void UObolonMantleComponent::Begin(const FVector& Way, bool bAir, bool bMoved)
{
    AObolonCharacter* Man = Me();
    const double Height = Edge.Z - From.Z;
    Kind = Height > StretchHeight && !bAir ? EObolonClimb::Leap : Height > ChestHeight ? EObolonClimb::High : Height > WaistHeight ? EObolonClimb::Middle : EObolonClimb::Low;
    // Опирается рука той стороны, чья нога сейчас стоит: другая нога уже идёт вверх.
    Hand = Man->GetWalk().IsFootDown(1) ? 1 : 0;
    // Двуручное лезть мешает: правая рука уносит его за спину, опирается пока левая.
    const UObolonWeapon* Held = Man->Arsenal->GetHandWeapon();
    const bool bLong = Held && Held->IsGun() && Held->GetAnim().Hold != EObolonHold::Pistol;
    if (bLong) Hand = 0;
    const EObolonMotion What = IsTall() ? EObolonMotion::MantleHigh : Hand ? EObolonMotion::MantleLowLeft : EObolonMotion::MantleLowRight;
    if (!Man->Motion->Get(What)) { Refuse(TEXT("нет клипа")); return; }
    Refusal = TEXT("");
    Pushed = FMath::Clamp(float(Man->GetVelocity() | In), 0.f, 800.f);
    Man->ReleaseFire();
    Man->Arsenal->CancelReload();
    Man->Arsenal->SetBlocked(TEXT("Mantle"), true);
    Man->Roll->Forget();
    if (bLong)
    {
        Man->Arsenal->Stow(TEXT("Climb"), false, bAir ? .17f : IsTall() ? .26f : .2f);
        bPut = true;
        Busy = 1;
    }
    const FVector Flying = Man->GetVelocity();
    Man->GetCharacterMovement()->StopMovementImmediately();
    Man->GetCharacterMovement()->SetMovementMode(MOVE_None);
    if (bMoved) Man->GetCharacterMovement()->Velocity = Flying; // в этом кадре капсула уже прошла свой путь, и ноги должны знать, с какой скоростью
    Put = Man->GetActorLocation();
    for (FVector& W : Wrist) W += In * Of(Kind).Before + FVector(0, 0, ClimbAbove);
    // Чем ниже край под поднятой ногой, тем с более позднего места клипа: стопа сразу встаёт наверх.
    Time = Real = Started = 0;
    Lag = LagSpeed = Soles[0] = Soles[1] = FVector::ZeroVector;
    const UAnimSequence* Clip = Man->Motion->Get(What);
    if (Kind == EObolonClimb::Leap) PlanLeap(Clip);
    if (!bAir) PlanSteps(Clip);
    if (bAir)
    {
        const FClimb& C = Of(Kind);
        const UObolonRiderFigure* F = Man->GetFigure();
        const FVector Hips = F->GetPose().Hips, Final = Edge - In * C.Shown + FVector(0, 0, To.Z - Edge.Z - C.Rise);
        Started = C.AirFrom;
        while (Started < C.AirTo && F->GetClipPelvis(Clip, Started).Z < Hips.Z - Final.Z) Started += .01f;
        Time = Started;
        const FQuat Turn = FRotator(0, In.Rotation().Yaw - 90, 0).Quaternion();
        const FVector Now = F->GetClipPelvis(Clip, Started), Next = F->GetClipPelvis(Clip, Started + .03f);
        Lag = Hips - Final - Turn.RotateVector(Now);
        LagSpeed = Flying - Turn.RotateVector((Next - Now) / .03f) * (IsTall() ? HighRate : LowRate);
    }
    Drive = Pushed;
    Begun = GFrameCounter;
    Fade = 0;
    bActive = true;
    bChecked = bGrips = bStands = false;
    SetComponentTickEnabled(true);
    // Кнопку обрабатывают до того, как CharacterMovement сдвинет капсулу: первый шаг подъёма — уже сейчас, иначе бегущий герой на кадр замер бы.
    if (!bMoved) Advance(GetWorld()->GetDeltaSeconds());
}

void UObolonMantleComponent::PlanLeap(const UAnimSequence* Clip)
{
    const UObolonRiderFigure* F = Me()->GetFigure();
    auto Hips = [&](float T) { return float(F->GetClipPelvis(Clip, T).Z); };
    auto Speed = [&](int32 I) { return (Hips(LeapKeys[I] + .015f) - Hips(LeapKeys[I] - .015f)) / .03f * LeapRates[I]; };
    FLeap& J = Jumps;
    J.Heavy = FMath::Max(100.f, -Me()->GetCharacterMovement()->GetGravityZ());
    J.Off = Hips(LeapKeys[2]);
    // До виса долетает по инерции: скорость толчка — та, что гаснет ровно там. Чем она больше, тем глубже присед.
    J.Kick = FMath::Sqrt(2 * J.Heavy * FMath::Max(6.f, float(Edge.Z - From.Z) - HangLow - J.Off));
    const float Dips = FMath::GetMappedRangeValueClamped(FVector2f(150, 450), FVector2f(.2f, .16f), Pushed), Kicks = .14f, Flies = J.Kick / J.Heavy;
    J.At[0] = 0;
    J.At[1] = Dips;
    J.At[2] = J.At[1] + Kicks;
    J.At[3] = J.At[2] + Flies;
    J.At[4] = J.At[3] + .13f;
    J.At[5] = J.At[4] + .5f;
    const float Bottom = Hips(LeapKeys[1]);
    J.Dip = FMath::Max(0.f, Bottom - (J.Off - J.Kick * Kicks * .5f));
    J.Low = Bottom - J.Dip;
    J.LowSpeed = Speed(1);
    J.Top = float(To.Z - From.Z) - ClimbHigh.Rise + Hips(LeapKeys[5]);
    J.TopSpeed = Speed(5);
}

float UObolonMantleComponent::LeapClip() const
{
    int32 I = 0;
    while (I < 5 && Real >= Jumps.At[I + 1]) ++I;
    if (I == 5) return LeapKeys[5] + (Real - Jumps.At[5]) * HighRate;
    const float Long = Jumps.At[I + 1] - Jumps.At[I];
    return Between(LeapKeys[I], LeapRates[I], LeapKeys[I + 1], LeapRates[I + 1], (Real - Jumps.At[I]) / Long, Long);
}

float UObolonMantleComponent::LeapHips(float Own) const
{
    const FLeap& J = Jumps;
    const float Peak = J.Off + J.Kick * J.Kick / (2 * J.Heavy);
    auto Part = [&](int32 I) { return (Real - J.At[I]) / (J.At[I + 1] - J.At[I]); };
    if (Real < J.At[1]) return Own - J.Dip * Ease(0, 1, Part(0));
    if (Real < J.At[2]) return Between(J.Low, J.LowSpeed, J.Off, J.Kick, Part(1), J.At[2] - J.At[1]);
    if (Real < J.At[3]) return J.Off + J.Kick * (Real - J.At[2]) - J.Heavy * FMath::Square(Real - J.At[2]) / 2;
    if (Real < J.At[4]) return Between(Peak, 0.f, Peak - HangSag, 0.f, Part(3), J.At[4] - J.At[3]);
    if (Real < J.At[5]) return Between(Peak - HangSag, 0.f, J.Top, J.TopSpeed, Part(4), J.At[5] - J.At[4]);
    return Own + float(To.Z - From.Z) - ClimbHigh.Rise;
}

float UObolonMantleComponent::LeapLift(float Hips) const
{
    const float Over = Hips - Jumps.Off;
    return .5f * (Over + FMath::Sqrt(Over * Over + 36)) * Ease(Jumps.At[1], Jumps.At[2], Real);
}

void UObolonMantleComponent::PlanSteps(const UAnimSequence* Clip)
{
    const AObolonCharacter* Man = Me();
    const UObolonRiderFigure* F = Man->GetFigure();
    const FTransform Stands(FRotator(0, In.Rotation().Yaw - 90, 0), FVector(Near.X, Near.Y, From.Z)); // клип, начатый у самой стены
    float Far[2];
    bool bUp[2];
    for (int32 S = 0; S < 2; ++S)
    {
        Steps[S] = FStep();
        Steps[S].Off = F->GetSole(S).GetLocation() - F->GetClipSole(Clip, 0, Stands, S);
        Far[S] = float(Steps[S].Off.Size2D());
        bUp[S] = !Man->GetWalk().IsFootDown(S);
    }
    // Первой идёт та, что уже в воздухе; стоят обе — та, что дальше от своего места. Вторая ещё держит вес.
    const int32 First = bUp[0] != bUp[1] ? (bUp[0] ? 0 : 1) : Far[0] > Far[1] ? 0 : 1;
    const bool bRuns = Pushed > 200;
    for (int32 S = 0; S < 2; ++S)
    {
        FStep& P = Steps[S];
        if (bUp[S]) P.Speed = F->GetSoleSpeed(S).GetClampedToMaxSize(900);
        P.From = S == First || bUp[S] ? 0.f : bRuns ? .06f : .07f;
        P.To = S == First ? .15f : .24f;
        // На невысокий край с разбега второй раз не встаёт: толчковая нога остаётся позади и идёт сразу вверх.
        if (bRuns && !IsTall()) P.To = S == First ? .17f : .34f;
        P.High = FMath::Clamp(Far[S] * .2f, 0.f, 9.f);
    }
}

FVector UObolonMantleComponent::GetStep(int32 S) const
{
    const FStep& P = Steps[S];
    if (Real >= P.To || Started > 0) return FVector::ZeroVector;
    const float Long = P.To - P.From, X = FMath::Clamp((Real - P.From) / Long, 0.f, 1.f);
    return Between(P.Off, P.Speed, FVector::ZeroVector, FVector::ZeroVector, X, Long) + FVector(0, 0, P.High * FMath::Square(FMath::Sin(UE_PI * X)));
}

void UObolonMantleComponent::Release(bool bRuns)
{
    AObolonCharacter* Man = Me();
    bActive = false;
    Fade = 1;
    Man->Arsenal->SetBlocked(TEXT("Mantle"), false);
    Since = 0;
    UCharacterMovementComponent* M = Man->GetCharacterMovement();
    if (M->MovementMode == MOVE_None) M->SetMovementMode(MOVE_Walking);
    // Скорость капсулы продолжается, остальное доберёт обычный разгон.
    M->MaxAcceleration = bRuns ? ClimbCalm : Man->GetClass()->GetDefaultObject<AObolonCharacter>()->GetCharacterMovement()->MaxAcceleration;
    M->Velocity = bRuns ? In * FMath::Max(Drive, FMath::Clamp(Pushed * .4f, 170.f, 280.f)) : FVector::ZeroVector;
    Man->TakeFeet();
    Man->EndAction();
}

void UObolonMantleComponent::Stop()
{
    if (!bActive && Fade <= 0) return;
    const bool bWas = bActive;
    if (bWas) Release(false);
    Fade = 0;
    if (Me()->Mount->IsOnFoot() && !Me()->GetCharacterMovement()->IsFalling() || bWas) GiveBack();
    Me()->GetCharacterMovement()->MaxAcceleration = Me()->GetClass()->GetDefaultObject<AObolonCharacter>()->GetCharacterMovement()->MaxAcceleration;
    SetComponentTickEnabled(bPut); // в полёте оружие ещё ждёт за спиной
    if (UObolonRiderFigure* F = Me()->GetFigure()) F->Clip = FObolonBodyClip();
}

void UObolonMantleComponent::GiveBack()
{
    if (!bPut || Me()->Stats->IsDead()) return; // у погибшего оружие остаётся за спиной
    bPut = false;
    Busy = 0;
    Me()->Arsenal->Unstow(TEXT("Climb"));
}

float UObolonMantleComponent::GetHold(int32 S) const
{
    // Побежал или сорвался посреди хвата: рука сходит с края, а не срывается за кадр.
    const float Keeps = bActive ? 1 : Fade > 0 ? 1 - Ease(0, .14f, Since) : 0;
    if (Keeps <= 0) return 0;
    const FClimb& C = Of(Kind);
    if (Kind == EObolonClimb::Low && S != Hand || !IsTall() && Started > .56f) return 0;
    const int32 Which = IsTall() ? S : S == Hand ? 0 : 1;
    // В полёте рука ложится, когда тело уже подтянулось к стене, и дольше остаётся.
    const float Late = Started <= 0 ? 0 : IsTall() ? ClimbLands[1] * HighRate - .12f : Started > C.Grab[Which] - .13f ? .08f : 0, Loose = FMath::Max(C.Loose[Which], Late > 0 ? Started + Late + .12f : 0);
    // В прыжке руки тянутся к краю весь полёт и ложатся на него в верхней точке.
    if (Kind == EObolonClimb::Leap) return Ease(FMath::Lerp(Jumps.At[2], Jumps.At[3], .15f), Jumps.At[3], Real) * (1 - Ease(Loose, Loose + .26f, Time)) * (S ? 1 - FMath::SmoothStep(0.f, 1.f, Busy) : 1) * Keeps;
    return Ease(FMath::Max(C.Grab[Which] - .4f, Started + Late * .5f), FMath::Max(C.Grab[Which] + .03f, Started + .12f + Late), Time) * (1 - Ease(Loose, Loose + .26f, Time)) * (S ? 1 - FMath::SmoothStep(0.f, 1.f, Busy) : 1) * Keeps;
}

void UObolonMantleComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* Man = Me();
    const FClimb& C = Of(Kind);
    if (!Man->Arsenal->IsStowing()) Busy = FMath::Max(0.f, Busy - Dt / .3f); // убрал — рука возвращается к клипу
    if (!bActive)
    {
        Since += Dt;
        if (bPut && Since > DrawDelay && (!Man->GetCharacterMovement()->IsFalling() || Since > 1.5f || !Man->Mount->IsOnFoot())) GiveBack();
        if (Fade <= 0) { SetComponentTickEnabled(bPut); return; } // клип уже растаял, оружие ждёт земли
        // Клип тает поверх обычного движения и едет вместе с героем.
        const FVector Now = Man->GetActorLocation();
        Fade -= Dt / FMath::Max(.02f, FadeTime);
        if (Fade <= 0 || !Man->Mount->IsOnFoot() || FVector::DistSquared(Now, Put) > FMath::Square(150)) { Fade = .001f; Stop(); return; }
        Origin += (Now - Put) * FMath::SmoothStep(0.f, .55f, 1 - Fade); // тело в клипе ещё идёт своим шагом: со скоростью капсулы оно сравнивается постепенно
        Put = Now;
        Time = FMath::Min(Time + Dt * (IsTall() ? HighRate : LowRate), C.End + .1f);
        Pose(FMath::SmoothStep(0.f, 1.f, Fade));
        return;
    }
    // Возрождение, загрузка или посадка: место и движение героя уже не наши.
    if (!Man->Mount->IsOnFoot() || Man->GetCharacterMovement()->MovementMode != MOVE_None || !Man->GetActorLocation().Equals(Put, 1)) { Stop(); return; }
    // Опора исчезла или уехала: руки отпускают, дальше — обычное падение.
    if (!Ledge.IsValid() || !Ledge->GetComponentTransform().Equals(LedgeAt, .5)) { Refusal = TEXT("опора ушла"); Release(false); return; }
    if (Begun != GFrameCounter) Advance(Dt);
}

void UObolonMantleComponent::Advance(float Dt)
{
    AObolonCharacter* Man = Me();
    const FClimb& C = Of(Kind);
    const bool bLeap = Kind == EObolonClimb::Leap;
    const float Rate = IsTall() ? HighRate : LowRate;
    Real += Dt;
    Time = bLeap ? LeapClip() : Time + Dt * Rate;
    if (!bChecked && Time > C.OverFrom)
    {
        bChecked = true;
        if (!HasRoom()) { Refusal = TEXT("место наверху заняли"); Release(false); return; }
    }
    if (!bGrips && FMath::Max(GetHold(0), GetHold(1)) > .9f) { bGrips = true; Man->PlayStep(bLeap || Started > 0 ? .4f : .25f, &Edge); }
    if (!bStands && Time > (IsTall() ? 1.54f : .67f)) { bStands = true; Man->PlayStep(.3f, &To); }
    // К стене — с той скоростью, с которой бежал; вверх; вперёд. К Free капсула уже за краем и всё ещё движется.
    const float Span = bLeap ? Jumps.At[2] : (Started > 0 ? .28f : C.UpFrom + .06f) / Rate, Close = FMath::Clamp(Real / Span, 0.f, 1.f);
    const float Slope = FMath::Clamp(Pushed * Span / FMath::Max(1.f, float(FVector::Dist2D(From, Near))), 0.f, 3.f);
    const float Come = Close * (Close * (3 - 2 * Close) + Slope * FMath::Square(1 - Close)); // Эрмит: наклон в начале Slope, в конце 0
    double High_ = FMath::Lerp(From.Z, To.Z, double(Ease(FMath::Max(Started, C.UpFrom), FMath::Max(Started + .2f, C.UpTo), Time)));
    float Own = 0, Hips = 0;
    if (bLeap)
    {
        // Капсула ждёт на земле, летит вместе со стопами, висит и доходит доверху, пока тело подтягивается.
        Own = float(Man->GetFigure()->GetClipPelvis(Man->Motion->Get(EObolonMotion::MantleHigh), Time).Z);
        Hips = LeapHips(Own);
        const float Hangs = Jumps.Off + Jumps.Kick * Jumps.Kick / (2 * Jumps.Heavy) - HangSag, Waits = LeapLift(FMath::Min(Hips, Hangs)), Long = Jumps.At[5] - Jumps.At[4] + .2f;
        High_ = From.Z + (Real < Jumps.At[4] ? LeapLift(Hips) : Between(Waits, 0.f, float(To.Z - From.Z), 0.f, FMath::Min(1.f, (Real - Jumps.At[4]) / Long), Long));
    }
    const float Walks = FMath::Clamp((Time - FMath::Max(C.OverFrom, Started)) / (C.Free - FMath::Max(C.OverFrom, Started)), 0.f, 1.f);
    const float Over = Time < C.Free ? ClimbMost * Walks * Walks * (2 - Walks) : ClimbMost + (1 - ClimbMost) * Ease(C.Free, C.End, Time);
    const FVector Flat = FMath::Lerp(FMath::Lerp(From, Near, double(Come)), To, double(Over));
    Put = FVector(Flat.X, Flat.Y, High_ + Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector Was = Man->GetActorLocation();
    Man->SetActorLocation(Put, false, nullptr, ETeleportType::TeleportPhysics);
    // Ноги под клипом и камера видят настоящую скорость: герой добегает до стены, а не встаёт перед ней.
    if (Dt > 0) Man->GetCharacterMovement()->Velocity = In * (Drive = float((Put - Was) | In) / Dt) + FVector(0, 0, (Put.Z - Was.Z) / Dt);
    // Тело — лицом к стене, взгляд игрока на месте.
    Man->TurnBody(FMath::FindDeltaAngleDegrees(float(Man->GetActorRotation().Yaw), float(In.Rotation().Yaw)) * (1 - FMath::Exp(-14 * Dt)));
    // Клип снят на свою высоту: пока ноги ещё внизу, его начало съезжает так, чтобы конец пришёлся на настоящий край.
    const FVector Final = Edge - In * C.Shown + FVector(0, 0, To.Z - Edge.Z - C.Rise);
    const FVector Here(Flat.X, Flat.Y, From.Z);
    const float Fly = ClimbLands[IsTall()];
    // В полёте — сразу там, но тело сначала продолжает лететь со своей скоростью и к сроку, когда руки на краю, приходит на место.
    if (Started > 0) Origin = Final + (Real < Fly ? Between(Lag, LagSpeed, FVector::ZeroVector, FVector::ZeroVector, Real / Fly, Fly) : FVector::ZeroVector);
    else if (bLeap)
    {
        const float* At = Jumps.At;
        const FVector Side = FMath::Lerp(Here, Final, double(Ease(At[1], At[3], Real))) + In * (HangNear * (Ease(At[1], At[3], Real) - Ease(At[4], At[5], Real)));
        Origin = FVector(Side.X, Side.Y, From.Z + Hips - Own);
    }
    else
    {
        const double Part = Ease(C.SetFrom, C.SetTo, Time);
        Origin = FMath::Lerp(Here, Final, Part);
        // Край выше, чем снято: тело поднимает нога, ещё до того, как руки лягут на него, иначе грудь ложилась бы на край.
        if (Final.Z > From.Z && !IsTall()) Origin.Z = FMath::Lerp(From.Z, Final.Z, double(Ease(.08f, .42f, Time)));
    }
    if (Started <= 0)
    {
        // Ступни сначала стоят у стены, а не едут вслед за капсулой. Потом их ведёт клип.
        const float Holds = bLeap ? 1 - Ease(Jumps.At[2] - .03f, Jumps.At[2] + .1f, Real) : IsTall() ? 1 - Ease(.36f, .47f, Time) : 1 - Ease(C.SetFrom, C.SetTo, Time);
        FVector Stands = (FVector(Near.X, Near.Y, From.Z) - Origin) * Holds;
        if (bLeap)
        {
            // На земле — на земле, в полёте — под телом, колени чуть согнуты. Переход плавный: нога не выпрямляется до щелчка.
            const float Down = Own - Hips, Bent = 5 * Ease(Jumps.At[2], Jumps.At[3], Real) + 5 * Ease(Jumps.At[3], Jumps.At[4], Real) - 10 * Ease(Jumps.At[4], Jumps.At[5], Real);
            Stands.Z = .5f * (Down + Bent + FMath::Sqrt(FMath::Square(Down - Bent) + 25 * Ease(0, Jumps.At[1], Real) * (1 - Ease(Jumps.At[4], Jumps.At[5], Real))));
        }
        for (int32 S = 0; S < 2; ++S) Soles[S] = Stands + GetStep(S);
    }
    if (Time >= C.End || (Time >= C.Free && Man->WantsMove())) { Release(Time < C.End); Pose(1); return; }
    Pose(Ease(Started, Started + (Started > 0 ? .25f : .2f), Time));
}

void UObolonMantleComponent::Draw() const
{
#if ENABLE_DRAW_DEBUG
    const UWorld* World = GetWorld();
    const float Half = Me()->GetDefaultHalfHeight(), Wide = Me()->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
    if (Edge.IsZero() || FVector::DistSquared(Edge, Me()->GetActorLocation()) > FMath::Square(600)) return;
    const FColor Paint = bActive ? FColor::Green : *Refusal ? FColor::Red : FColor::Yellow;
    const FVector Right = FVector::CrossProduct(FVector::UpVector, In);
    DrawDebugLine(World, Edge - Right * 40, Edge + Right * 40, Paint, false, -1, 0, 2);
    DrawDebugDirectionalArrow(World, Edge - In * 40, Edge, 12, Paint, false, -1, 0, 1.5f);
    DrawDebugCapsule(World, To + FVector(0, 0, Half + 1), Half, Wide, FQuat::Identity, Paint);
    for (const FVector& W : Wrist) DrawDebugSphere(World, W, 5, 8, Paint);
#endif
}

void UObolonMantleComponent::Pose(float Weight) const
{
    const AObolonCharacter* Man = Me();
    FObolonBodyClip& C = Man->GetFigure()->Clip;
    C.Motion = Man->Motion->Get(IsTall() ? EObolonMotion::MantleHigh : Hand ? EObolonMotion::MantleLowLeft : EObolonMotion::MantleLowRight);
    C.Time = Time;
    C.bArmed = Man->HoldsThing();
    C.Busy = FMath::SmoothStep(0.f, 1.f, Busy);
    C.Weight = Weight;
    C.bSteps = !bActive;
    C.bFeet = bActive && Started <= 0;
    C.Ground = From.Z;
    C.At = FTransform(FRotator(0, In.Rotation().Yaw - 90, 0), Origin); // скелет смотрит вдоль Y
    for (int32 S = 0; S < 2; ++S)
    {
        C.Feet[S] = Soles[S];
        C.Wrist[S] = Wrist[S];
        C.Pull[S] = GetHold(S);
    }
}
