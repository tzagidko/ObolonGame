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
constexpr FClimb High = {193.1f, 62.8f, .3f, .85f, .95f, 2.f, 2.55f, .27f, .55f, .3f, .9f, {.53f, .53f}, {1.88f, 1.22f}, 48, -2};
constexpr FClimb Low = {97.2f, 63, .3f, .68f, .5f, 1.f, 1.45f, .27f, .5f, .3f, .62f, {.3f, .34f}, {.72f, .5f}, 43, -4};
constexpr float Past = 15;               // встаёт за краем
constexpr float Apart = 27, Above = 1;   // запястье: в сторону, над краем
constexpr float Least = 8;               // в полёте: ниже герой перешагнёт сам
constexpr float Calm = 1500;             // разгон, пока клип тает: тело ещё разгибается, см/с²
constexpr float Most = .84f;                        // какую часть пути вперёд капсула проходит к моменту Free
const FClimb& Of(EObolonClimb Kind) { return Kind == EObolonClimb::High ? High : Low; }
float Ease(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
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
    if (!Down(Past, From.Z + Top_, 20, Top_ - Lowest + 20, Top)) return Refuse(TEXT("верха не нашёл: слишком высоко, круто или что-то стоит"));
    const double High_ = Top.ImpactPoint.Z - From.Z;
    if (High_ < Lowest || High_ > Top_) return Refuse(High_ < Lowest ? TEXT("слишком низко") : TEXT("слишком высоко"));
    if (!Down(Depth, Top.ImpactPoint.Z, 30, 30, Deeper)) return Refuse(TEXT("наверху слишком узко"));
    Edge = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Top.ImpactPoint.Z);
    To = FVector(Edge.X, Edge.Y, FMath::Max(Top.ImpactPoint.Z, Deeper.ImpactPoint.Z) + 2) + In * Past;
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
        for (const float Side : {Apart, 20.f, 13.f})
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

bool UObolonMantleComponent::TryStart(const FVector& Way)
{
    AObolonCharacter* Man = Me();
    if (bActive) return true;
    if (!CVarObolonMantle.GetValueOnGameThread()) return Refuse(TEXT("выключено"));
    if (!Man->Mount->IsOnFoot() || Man->bIsCrouched || !Man->GetCharacterMovement()->IsMovingOnGround() || !Man->GetFigure() || !Man->GetFigure()->IsSkinned() || Way.IsNearlyZero()) return Refuse(TEXT("сейчас нельзя"));
    const FVector Go = Way.GetSafeNormal2D();
    const float Along = FMath::Max(0.f, float(Man->GetVelocity() | Go));
    if (!FindEdge(Go, Reach + Along * ReachTime, MinHeight, MaxHeight)) return false;
    Begin(Go, false);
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
    const float Top = float(FMath::Min(double(MaxHeight) - 25, Takeoff + MaxHeight - Feet));
    if (Top < 12 || !FindEdge(Go, AirReach, Least, Top)) return false;
    // Перелетает и так: хватать нечего.
    const float Along = float(Man->GetVelocity() | In), Gap = float((Near - From) | In), Soon = Along > 20 ? FMath::Max(0.f, Gap) / Along : .1f;
    const float Then = float(Feet) + float(Man->GetVelocity().Z) * Soon + .5f * M->GetGravityZ() * Soon * Soon;
    if (Then > Edge.Z - 4) return Refuse(TEXT("и так долетит"));
    if (Man->GetVelocity().Z > 260) return Refuse(TEXT("ещё взлетает"));
    if (Edge.Z - Feet < 40 && Gap > 14 && Along > 100) return Refuse(TEXT("стопой ещё не достать")); // руками опереться не на что: ждёт, пока край будет под ногой
    Begin(Go, true);
    return bActive;
}

void UObolonMantleComponent::Begin(const FVector& Way, bool bAir)
{
    AObolonCharacter* Man = Me();
    const double Height = Edge.Z - From.Z;
    Kind = Height > ChestHeight ? EObolonClimb::High : Height > WaistHeight ? EObolonClimb::Middle : EObolonClimb::Low;
    // Опирается рука той стороны, чья нога сейчас стоит: другая нога уже идёт вверх.
    Hand = Man->GetWalk().IsFootDown(1) ? 1 : 0;
    // Двуручное лезть мешает: правая рука уносит его за спину, опирается пока левая.
    const UObolonWeapon* Held = Man->Arsenal->GetHandWeapon();
    const bool bLong = Held && Held->IsGun() && Held->GetAnim().Hold != EObolonHold::Pistol;
    if (bLong) Hand = 0;
    const EObolonMotion What = Kind == EObolonClimb::High ? EObolonMotion::MantleHigh : Hand ? EObolonMotion::MantleLowLeft : EObolonMotion::MantleLowRight;
    if (!Man->Motion->Get(What)) { Refuse(TEXT("нет клипа")); return; }
    Refusal = TEXT("");
    Pushed = FMath::Clamp(float(Man->GetVelocity() | In), 0.f, 800.f);
    Man->ReleaseFire();
    Man->Arsenal->CancelReload();
    Man->Arsenal->SetBlocked(TEXT("Mantle"), true);
    Man->Roll->Forget();
    if (bLong)
    {
        Man->Arsenal->Stow(TEXT("Climb"), false, bAir ? .1f : Kind == EObolonClimb::High ? .26f : .18f);
        bPut = true;
        Busy = 1;
    }
    Man->GetCharacterMovement()->StopMovementImmediately();
    Man->GetCharacterMovement()->SetMovementMode(MOVE_None);
    Put = Man->GetActorLocation();
    for (FVector& W : Wrist) W += In * Of(Kind).Before + FVector(0, 0, Above);
    // Чем ниже край под поднятой ногой, тем с более позднего места клипа: стопа сразу встаёт наверх.
    Time = Started = 0;
    Lag = LagSpeed = FVector::ZeroVector;
    if (bAir)
    {
        const FClimb& C = Of(Kind);
        const UObolonRiderFigure* F = Man->GetFigure();
        const UAnimSequence* Clip = Man->Motion->Get(What);
        const FVector Hips = F->GetPose().Hips, Final = Edge - In * C.Shown + FVector(0, 0, To.Z - Edge.Z - C.Rise);
        Started = C.AirFrom;
        while (Started < C.AirTo && F->GetClipPelvis(Clip, Started).Z < Hips.Z - Final.Z) Started += .01f;
        Time = Started;
        const FQuat Turn = FRotator(0, In.Rotation().Yaw - 90, 0).Quaternion();
        const FVector Now = F->GetClipPelvis(Clip, Started), Next = F->GetClipPelvis(Clip, Started + .03f);
        Lag = Hips - Final - Turn.RotateVector(Now);
        LagSpeed = Man->GetVelocity() - Turn.RotateVector((Next - Now) / .03f) * (Kind == EObolonClimb::High ? HighRate : LowRate);
    }
    Drive = Pushed;
    Begun = GFrameCounter;
    Fade = 0;
    bActive = true;
    bChecked = false;
    SetComponentTickEnabled(true);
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
    M->MaxAcceleration = bRuns ? Calm : Man->GetClass()->GetDefaultObject<AObolonCharacter>()->GetCharacterMovement()->MaxAcceleration;
    M->Velocity = bRuns ? In * FMath::Max(Drive, FMath::Clamp(Pushed * .4f, 170.f, 280.f)) : FVector::ZeroVector;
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
    if (!bActive) return 0;
    const FClimb& C = Of(Kind);
    if (Kind == EObolonClimb::Low && S != Hand || Kind != EObolonClimb::High && Started > .56f) return 0;
    const int32 Which = Kind == EObolonClimb::High ? S : S == Hand ? 0 : 1;
    // В полёте рука ложится, когда тело уже подтянулось к стене, и дольше остаётся.
    const float Late = Started > C.Grab[Which] - .13f ? .08f : 0, Loose = FMath::Max(C.Loose[Which], Late > 0 ? Started + .2f : 0);
    return Ease(FMath::Max(C.Grab[Which] - .13f, Started + Late * .5f), FMath::Max(C.Grab[Which] + .03f, Started + .12f + Late), Time) * (1 - Ease(Loose, Loose + .16f, Time)) * (S ? 1 - FMath::SmoothStep(0.f, 1.f, Busy) : 1);
}

void UObolonMantleComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* Man = Me();
    const FClimb& C = Of(Kind);
    if (!Man->Arsenal->IsStowing()) Busy = FMath::Max(0.f, Busy - Dt / .22f); // убрал — рука возвращается к клипу
    if (!bActive)
    {
        Since += Dt;
        if (bPut && Since > DrawDelay && (!Man->GetCharacterMovement()->IsFalling() || Since > 1.5f || !Man->Mount->IsOnFoot())) GiveBack();
        if (Fade <= 0) { SetComponentTickEnabled(bPut); return; } // клип уже растаял, оружие ждёт земли
        // Клип тает поверх обычного движения и едет вместе с героем.
        const FVector Now = Man->GetActorLocation();
        Fade -= Dt / FMath::Max(.02f, FadeTime);
        if (Fade <= 0 || !Man->Mount->IsOnFoot() || FVector::DistSquared(Now, Put) > FMath::Square(150)) { Fade = .001f; Stop(); return; }
        Origin += Now - Put;
        Put = Now;
        Time = FMath::Min(Time + Dt * (Kind == EObolonClimb::High ? HighRate : LowRate), C.End + .1f);
        Pose(FMath::SmoothStep(0.f, 1.f, Fade));
        return;
    }
    // Возрождение, загрузка или посадка: место и движение героя уже не наши.
    if (!Man->Mount->IsOnFoot() || Man->GetCharacterMovement()->MovementMode != MOVE_None || !Man->GetActorLocation().Equals(Put, 1)) { Stop(); return; }
    // Опора исчезла или уехала: руки отпускают, дальше — обычное падение.
    if (!Ledge.IsValid() || !Ledge->GetComponentTransform().Equals(LedgeAt, .5)) { Refusal = TEXT("опора ушла"); Release(false); return; }
    if (Begun == GFrameCounter) return;
    const float Rate = Kind == EObolonClimb::High ? HighRate : LowRate;
    Time += Dt * Rate;
    if (!bChecked && Time > C.OverFrom)
    {
        bChecked = true;
        if (!HasRoom()) { Refusal = TEXT("место наверху заняли"); Release(false); return; }
    }
    // К стене — с той скоростью, с которой бежал; вверх; вперёд. К Free капсула уже за краем и всё ещё движется.
    const float Span = Started > 0 ? .28f : C.UpFrom + .06f, Close = FMath::Clamp((Time - Started) / Span, 0.f, 1.f);
    const float Slope = FMath::Clamp(Pushed * Span / Rate / FMath::Max(1.f, float(FVector::Dist2D(From, Near))), 0.f, 3.f);
    const float Come = Close * (Close * (3 - 2 * Close) + Slope * FMath::Square(1 - Close)); // Эрмит: наклон в начале Slope, в конце 0
    const float Up = Ease(FMath::Max(Started, C.UpFrom), FMath::Max(Started + .2f, C.UpTo), Time);
    const float Walks = FMath::Clamp((Time - FMath::Max(C.OverFrom, Started)) / (C.Free - FMath::Max(C.OverFrom, Started)), 0.f, 1.f);
    const float Over = Time < C.Free ? Most * Walks * Walks * (2 - Walks) : Most + (1 - Most) * Ease(C.Free, C.End, Time);
    const FVector Flat = FMath::Lerp(FMath::Lerp(From, Near, double(Come)), To, double(Over));
    Put = FVector(Flat.X, Flat.Y, FMath::Lerp(From.Z, To.Z, double(Up)) + Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector Was = Man->GetActorLocation();
    Man->SetActorLocation(Put, false, nullptr, ETeleportType::TeleportPhysics);
    // Ноги под клипом и камера видят настоящую скорость: герой добегает до стены, а не встаёт перед ней.
    if (Dt > 0) Man->GetCharacterMovement()->Velocity = In * (Drive = float((Put - Was) | In) / Dt);
    // Тело — лицом к стене, взгляд игрока на месте.
    Man->TurnBody(FMath::FindDeltaAngleDegrees(float(Man->GetActorRotation().Yaw), float(In.Rotation().Yaw)) * (1 - FMath::Exp(-14 * Dt)));
    // Клип снят на свою высоту: пока ноги ещё внизу, его начало съезжает так, чтобы конец пришёлся на настоящий край.
    const FVector Final = Edge - In * C.Shown + FVector(0, 0, To.Z - Edge.Z - C.Rise);
    const FVector Here(Flat.X, Flat.Y, From.Z);
    // В полёте — сразу там, но тело сначала продолжает лететь: сдвиг гаснет, начиная с настоящей скорости.
    const float Soft = 16, Dies = FMath::Exp(-Soft * Dt);
    const FVector Run = (LagSpeed + Lag * Soft) * Dt;
    Lag = (Lag + Run) * Dies;
    LagSpeed = (LagSpeed - Run * Soft) * Dies;
    if (Started > 0) Origin = Final + Lag;
    else Origin = FMath::Lerp(Here, Final, double(Ease(FMath::Max(Started, C.SetFrom), FMath::Max(Started + .16f, C.SetTo), Time)));
    if (Time >= C.End || (Time >= C.Free && Man->WantsMove())) { Release(Time < C.End); Pose(1); return; }
    Pose(Ease(Started, Started + (Started > 0 ? .16f : .2f), Time));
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
    C.Motion = Man->Motion->Get(Kind == EObolonClimb::High ? EObolonMotion::MantleHigh : Hand ? EObolonMotion::MantleLowLeft : EObolonMotion::MantleLowRight);
    C.Time = Time;
    C.bArmed = Man->HoldsThing();
    C.Busy = FMath::SmoothStep(0.f, 1.f, Busy);
    C.Weight = Weight;
    C.At = FTransform(FRotator(0, In.Rotation().Yaw - 90, 0), Origin); // скелет смотрит вдоль Y
    for (int32 S = 0; S < 2; ++S)
    {
        C.Wrist[S] = Wrist[S];
        C.Pull[S] = GetHold(S);
    }
}
