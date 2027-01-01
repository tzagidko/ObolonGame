#include "ObolonWalkCamera.h"
#include "ObolonCharacter.h"
#include "ObolonMountComponent.h"
#include "ObolonSmoking.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    float Glide(float Now, float To, float Dt, float Rate) { return FMath::Lerp(To, Now, FMath::Exp(-Rate * Dt)); }
}

UObolonWalkArm::UObolonWalkArm()
{
    TargetArmLength = Distance;
    ProbeSize = 12;
    bDoCollisionTest = false;
    bUsePawnControlRotation = false; // поворот ставит TickComponent, второй раз его применять нельзя
    bEnableCameraLag = bEnableCameraRotationLag = false;
    SetUsingAbsoluteLocation(true);
    SetUsingAbsoluteRotation(true);
}

FVector UObolonWalkArm::GetPivot(const FRotator& Look) const
{
    const AActor* P = GetOwner();
    const FVector Middle = P ? P->GetActorLocation() + Drift + Trail * (1 - Aim) : GetComponentLocation();
    return Middle + FVector(0, 0, Up) + FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, Aside, 0));
}

FCollisionQueryParams UObolonWalkArm::Query() const
{
    FCollisionQueryParams Q(TEXT("ObolonWalkCamera"), false, GetOwner());
    const AObolonCharacter* P = Cast<AObolonCharacter>(GetOwner());
    if (P && P->Mount->GetMount()) Q.AddIgnoredActor(P->Mount->GetMount());
    return Q;
}

float UObolonWalkArm::Reach(const FVector& From, const FVector& To, ECollisionChannel Channel, FCollisionQueryParams& Q, bool bBeasts, float Extra) const
{
    const float Long = FVector::Dist(From, To);
    if (Long < 1) return Long;
    float Size = ProbeSize + Extra;
    for (int32 Try = 0; Try < 8; ++Try)
    {
        FHitResult Hit;
        if (!GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Channel, FCollisionShape::MakeSphere(Size), Q)) return Long;
        // Сквозь что герой проходит, то и камеру не держит: зоны, предметы на земле, трава. Иначе внутри такой зоны она оказалась бы в голове.
        const UPrimitiveComponent* Thing = Hit.GetComponent();
        if (Thing && !Cast<APawn>(Hit.GetActor()) && Thing->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) { Q.AddIgnoredComponent(Thing); continue; }
        // Опора краем задела балку, под которой только что прошла: это ещё не стена между героем и камерой.
        if (Long * Hit.Time < .5f && Size > ProbeSize - 1 && !Cast<APawn>(Hit.GetActor())) { Size = ProbeSize - 4; continue; }
        if ((bBeasts && !Hit.bStartPenetrating) || !Cast<APawn>(Hit.GetActor())) return Long * Hit.Time;
        Q.AddIgnoredActor(Hit.GetActor());
    }
    return Long;
}

FVector UObolonWalkArm::OffWall(const FVector& From, float Higher) const
{
    FVector Off = FVector::ZeroVector;
    for (const float Z : {0.f, Higher})
        for (const ECollisionChannel Channel : {ECollisionChannel(ProbeChannel), ECC_Visibility})
        {
            FCollisionQueryParams Q = Query();
            for (int32 Try = 0; Try < 4; ++Try)
            {
                FHitResult Hit;
                const FVector At = From + Off + FVector(0, 0, Z);
                if (!GetWorld()->SweepSingleByChannel(Hit, At, At + FVector(0, 0, .1), FQuat::Identity, Channel, FCollisionShape::MakeSphere(WallGap), Q) || !Hit.bStartPenetrating) break;
                const UPrimitiveComponent* Thing = Hit.GetComponent();
                // Пол и потолок камеру не держат: только то, что сбоку.
                if (Cast<APawn>(Hit.GetActor()) || !Thing || Thing->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || Hit.Normal.Size2D() < .5) { if (Thing) Q.AddIgnoredComponent(Thing); else break; continue; }
                Off += FVector(Hit.Normal.X, Hit.Normal.Y, 0) * (Hit.PenetrationDepth + .2);
            }
        }
    return Off.GetClampedToMaxSize(WallGap);
}

float UObolonWalkArm::Retreat(const FVector& From, const FRotator& Look, float Want, bool bBeasts) const
{
    FCollisionQueryParams Q = Query();
    const FVector Way = -Look.Vector(), Right = FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, 1, 0));
    const float Walls = Reach(From, From + Way * Want, ProbeChannel, Q, bBeasts);
    // Двери, мебель и стволы канал камеры не видит: он настроен для машины. Пешком большие из них тоже закрывают кадр.
    const float Things = Reach(From, From + Way * Walls, ECC_Visibility, Q, bBeasts);
    if (Things > Walls - 1) return Walls;
    const FVector Eye = From + Way * Walls;
    int32 Closed = 0;
    for (float S : {-.5f, .5f}) Closed += GetWorld()->LineTraceTestByChannel(From + Right * (S * ThinObstacle * .5f), Eye + Right * (S * ThinObstacle), ECC_Visibility, Q);
    const bool bInside = GetWorld()->OverlapBlockingTestByChannel(Eye, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(ProbeSize), Q);
    return Closed == 2 || bInside ? Things : Walls;
}

float UObolonWalkArm::Ease(FObolonEase& Cut, float Want, float Free, float Dt, bool bNow, float Soon, float Haste) const
{
    // Стена уже здесь — сразу к герою, сквозь неё камера не проходит. Скоро будет — подъезжает плавно.
    const float Need = FMath::Max(0.f, Want - Free), Ahead = FMath::Max(Need, Soon);
    if (bNow) Cut.Set(Need);
    else if (const float Was = Cut.At; Cut.Step(Ahead, Dt, Ahead > Cut.At ? Haste : RecoverSpeed * 1.6f) < Need)
    {
        Cut.At = Need;
        Cut.Speed = Dt > 0 ? FMath::Min((Need - Was) / Dt, 300.f) : 0;
    }
    return FMath::Max(0.f, Want - Cut.At);
}

void UObolonWalkArm::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    const AObolonCharacter* P = Cast<AObolonCharacter>(GetOwner());
    if (!P || !GetWorld()->IsGameWorld()) { Super::TickComponent(Dt, Type, Fn); return; }
    // Кадр показывает камера транспорта. Эта замирает там, где была, поэтому переход к той начинается без скачка.
    if (!P->Mount->UsesFootCamera()) { bSnap = true; return; }
    Update(Dt);
    Super::TickComponent(Dt, Type, Fn);
}

void UObolonWalkArm::Place()
{
    if (!Cast<AObolonCharacter>(GetOwner()) || !GetWorld() || !GetWorld()->IsGameWorld()) return;
    bSnap = true;
    Update(0);
    UpdateDesiredArmLocation(false, false, false, 0); // камера на конце штанги — тоже сейчас
}

void UObolonWalkArm::Update(float Dt)
{
    const AObolonCharacter* P = CastChecked<AObolonCharacter>(GetOwner());
    const FVector Is = P->GetActorLocation();
    const bool bFar = !bSlide && FVector::DistSquared(Is, LastAt) > FMath::Square(FMath::Max(150., P->GetVelocity().Size() * Dt * 2 + 60));
    if (bSnap || bFar) Drift = FVector::ZeroVector;
    else if (bSlide) Drift += LastAt - Is;
    else Drift *= FMath::Exp(-4.5f * Dt);
    const bool bWasSlide = bSlide;
    bSlide = false;
    FCollisionQueryParams Q = Query();
    if (const double Long_ = Drift.Size(); Long_ > .5) Drift *= Reach(Is, Is + Drift, ECC_Visibility, Q) / Long_; // не сквозь стену
    const UCapsuleComponent* Capsule = P->GetCapsuleComponent();
    const float Half = Capsule->GetScaledCapsuleHalfHeight(), Radius = Capsule->GetScaledCapsuleRadius();
    // Идущего держит от стены капсула, а упавшее тело прижимается к ней вплотную.
    if (!P->GetActorEnableCollision()) Drift += OffWall(Is + Drift, Half - Radius);
    // На бегу камера чуть отстаёт, на месте догоняет. Стена между героем и этой точкой отставание укорачивает.
    if (bSnap || bFar || bWasSlide) Trail = FVector::ZeroVector;
    else
    {
        // Только вдоль взгляда: вбок камера идёт вровень, и герой всегда посередине кадра.
        const FVector Ahead = FRotator(0, P->GetViewRotation().Yaw, 0).Vector();
        const double Lag = (Trail - FVector(Is.X - LastAt.X, Is.Y - LastAt.Y, 0)) | Ahead;
        Trail = Ahead * (FMath::Sign(Lag) * FMath::Min(FMath::Abs(Lag) * FMath::Exp(-LagSpeed * Dt), double(LagDistance)));
        if (const double Far = Trail.Size() * (1 - Aim); Far > .5) Trail *= Reach(Is + Drift, Is + Drift + Trail * (1 - Aim), ECC_Visibility, Q) / Far;
    }
    const FVector At = Is + Drift + Trail * (1 - Aim);
    const float Feet = float(At.Z) - Half;
    const bool bNow = bSnap || bFar;
    bSnap = false;
    LastAt = Is;

    // Ступени и присед сдвигают капсулу за один кадр, камера догоняет плавно. От ступней, поэтому присед высоту опоры не дёргает.
    // Это пружина со своей скоростью: коснулся герой земли — камера ещё чуть оседает, а не встаёт вместе с ним. В полёте и на лестнице она идёт почти вровень.
    const UCharacterMovementComponent* M = P->GetCharacterMovement();
    const bool bFlies = M->IsFalling() || M->MovementMode == MOVE_None;
    const float Went = Dt > 0 && !bNow ? (Feet - Floor) / Dt : 0, Real = bFlies ? Went : 0;
    if (bNow) { Level = Feet; LevelSpeed = Climb = 0; }
    else if (Dt > 0)
    {
        Climb = bFlies || bFlew ? 0 : Glide(Climb, FMath::Clamp(Went, -500.f, 500.f), Dt, 7);
        const float Holds = bFlies ? 18 : StepSpeed * 1.2f;
        if (bFlew && !bFlies) Follow = FMath::Min(Follow, Holds) * (1 - .38f * FMath::Clamp((-LevelSpeed - 550) / 700, 0.f, 1.f)); // упал с высоты — оседает глубже, но не ударяется
        else Follow = Glide(Follow, Holds, Dt, 4);
        const float Rate = Follow, Rests = 2 * ((bFlies ? .7f * Went : Climb) - Real) / Rate; // на таком расстоянии от героя камера держится на ровном ходу
        FObolonEase Off;
        Off.At = Level - (Feet - Real * Dt) - Rests;
        Off.Speed = LevelSpeed - Real;
        Level = Feet + FMath::Clamp(Off.Step(0, Dt, Rate) + Rests, -70.f, 70.f);
        LevelSpeed = Off.Speed + Real;
    }
    Floor = Feet;
    bFlew = bFlies;
    if (bNow) Low.Set(P->bIsCrouched ? 1 : 0);
    else Low.Step(P->bIsCrouched || bStoops ? 1 : 0, Dt, StepSpeed * 1.2f);
    // Прицельный бросок сигареты смотрит из-за того же плеча: сзади дугу закрывала бы голова.
    // Кроме подоконника: там сбоку соседняя рама, и взгляд упирался бы в неё, а не в открытую створку.
    const float Want = P->Smoking->bIsAimingCigaretteThrow && !P->IsLeaning() ? 1 : FMath::SmoothStep(0.f, 1.f, P->Arsenal->GetAimAlpha());
    Aim = bNow ? Want : Glide(Aim, Want, Dt, BlendSpeed);
    if (FMath::Abs(Aim - Want) < .002f) Aim = Want;

    const FRotator Look = P->GetViewRotation();
    if (bNow) Hand.Set(Shoulder);
    else Hand.Step(Shoulder, Dt, 13);
    const float SideWant = FMath::Lerp(SideOffset, AimSideOffset, Aim) * Hand.At, Wide = FMath::Abs(SideWant);
    const FVector Right = FRotator(0, Look.Yaw, 0).RotateVector(FVector(0, FMath::Sign(SideWant), 0));
    // У стены справа плечо недоступно: опора поднимается над головой, иначе голова закрыла бы прицел. Место у плеча меряется всегда
    // на одной высоте, а не там, где опора сейчас, поэтому камера не прыгает вверх и вниз.
    const float AimUp = FMath::Lerp(AimHeight, AimCrouchHeight, Low.At);
    float Tight = 0;
    if (Aim > .01f && Wide > 1) { const FVector Side(At.X, At.Y, Level + AimUp); Tight = 1 - Reach(Side, Side + Right * Wide, ECC_Visibility, Q) / Wide; }
    Shut = bNow ? Tight : Glide(Shut, Tight, Dt, RecoverSpeed);
    // Вверх: начало всегда внутри капсулы, там свободно.
    const float High = FMath::Lerp(FMath::Lerp(Height, CrouchHeight, Low.At), AimUp, Aim * (1 - Shut)) + P->GetCameraShift().Z;
    // Лошадь за спиной. Стена приближает камеру, а существо — нет: иначе оно прижало бы её к затылку, и герой пропал бы из кадра.
    // Камера поднимается над ним. Если и сверху не обойти (взгляд снизу вверх, низкий потолок), приближается, как у стены.
    const float Long = FMath::Lerp(Distance, AimDistance, Aim);
    const FVector Plain(At.X, At.Y, Level + High);
    float WantOver = 0;
    bool bHemmed = false;
    if (Aim < .5f && Retreat(Plain, Look, Long, true) < Retreat(Plain, Look, Long, false) - 5)
    {
        bHemmed = true;
        for (float Lift : {30.f, 55.f, 80.f, 105.f})
        {
            const FVector Raised = Plain + FVector(0, 0, Lift);
            FCollisionQueryParams Up_ = Query();
            if (Reach(Plain, Raised, ECC_Visibility, Up_) < Lift - 1 || Retreat(Raised, Look, Long, true) < Retreat(Raised, Look, Long, false) - 5) continue;
            WantOver = Lift;
            bHemmed = false;
            break;
        }
    }
    if (bNow) Over.Set(WantOver);
    else Over.Step(WantOver, Dt, 11);
    // Начало — внутри капсулы присевшего: когда герой встаёт, опора из-под балки поднимается, а не выскакивает вместе с капсулой.
    const float Top = Level + High + Over.At, Base = FMath::Min(Feet + 2 * M->GetCrouchedHalfHeight() - Radius, Top);
    const FVector Start(At.X, At.Y, Base);
    // Прошёл под низкой балкой, а камера ещё за ней. Поднимись опора сейчас — балка встала бы между ними, и камеру бросило бы к герою.
    // Опора ждёт, пока камера пройдёт следом. Герой остановился — камера сначала сама плавно подъезжает.
    // Начала пригибаться из-за заметной помехи, а держится до конца: отпусти её раньше, и балка подтолкнула бы камеру краем.
    float Holds_ = 0, Under = 0;
    const float Least = bStoops ? 2.f : 40.f;
    bStoops = false;
    if (const float Was = Level + Crest; !bNow && Aim < .5f && Was < Top - 1)
    {
        const FVector Here(At.X, At.Y, Was), More(At.X, At.Y, FMath::Min(Top, Was + 14 + .12f * FMath::Max(0.f, -UpCut.Speed)));
        if (const float Then_ = Retreat(More, Look, Long, false); Then_ < Back - Least && Retreat(Here, Look, Long, false) > Then_ + Least)
        {
            bStoops = true;
            Holds_ = Top - Was;
            if (Back - Then_ > .8f * float(P->GetVelocity() | FRotator(0, Look.Yaw, 0).Vector())) Under = Long - Then_;
        }
    }
    // Впереди балка или притолока ниже опоры: она опускается заранее, а не в тот кадр, когда герой уже под ней.
    if (const FVector Runs = FVector(P->GetVelocity().X, P->GetVelocity().Y, 0) * .3; !bNow && Runs.SizeSquared() > 30 * 30)
    {
        FCollisionQueryParams Way = Query();
        const float Clear = Reach(Start, Start + Runs, ECC_Visibility, Way);
        for (const float Part : {.4f, 1.f})
        {
            const FVector There = Start + Runs.GetSafeNormal() * FMath::Max(0.f, Clear * Part - 1);
            Holds_ = FMath::Max(Holds_, Top - Base - Reach(There, There + FVector(0, 0, Top - Base), ECC_Visibility, Way, true, 3));
        }
    }
    const float Rise = Ease(UpCut, Top - Base, Reach(Start, FVector(At.X, At.Y, Top), ECC_Visibility, Q, true, 3), Dt, bNow, Holds_, 18); // с запасом: у самого края балки опора её не касается
    Crest = Base + Rise - Level;
    Up = Base + Rise - float(At.Z);

    const FVector Crown(At.X, At.Y, Base + Rise);
    Aside = Ease(SideCut, Wide, Reach(Crown, Crown + Right * Wide, ECC_Visibility, Q), Dt, bNow) * FMath::Sign(SideWant);

    const FVector Pivot = GetPivot(Look);
    // Где камера окажется вот-вот и через Foresee секунд: лист арки, стена впереди или край крыши, с которой герой падает, приближают её заранее.
    float Soon = 0, Haste = 11, Till = 0;
    if (Aim < .5f && !bHemmed && Foresee > 0)
    {
        const float Lands = M->IsFalling() ? P->GetLandingTime() : 0;
        // Падает с края — смотрит ещё дальше: крыша закрывает героя сразу и сильно.
        for (const float T : {Foresee * .4f, Foresee, Foresee * 1.6f})
        {
            if (T > Foresee && !M->IsFalling()) continue;
            const float Fall = M->IsFalling() ? FMath::Min(T, Lands) : T;
            const FVector Run(P->GetVelocity().X * T, P->GetVelocity().Y * T, bFlies ? Real * Fall + (M->IsFalling() ? .5f * M->GetGravityZ() * Fall * Fall : 0) : 0);
            if (Run.SizeSquared() < FMath::Square(114 * T)) continue;
            FCollisionQueryParams Way = Query();
            // У стены героя держит капсула: вплотную к ней опора камеры не бывает.
            const float Far = Run.Size(), Clear = Reach(Pivot, Pivot + Run, ECC_Visibility, Way);
            const FVector Next = Pivot + Run * ((Clear < Far - .1f ? FMath::Max(0.f, Clear - (Radius - ProbeSize + 2)) : Far) / Far);
            const float Need = Long - Retreat(Next, Look, Long, false);
            if (Need > BackCut.At) Haste = FMath::Max(Haste, 4.5f / T);
            if (Need > Soon) { Soon = Need; Till = T; }
        }
    }
    // Теснее всего в первый же миг, дальше помеха остаётся позади, и ближняя проба видит уже меньше. Поэтому самое тесное держится, пока этот миг не пройдёт.
    if (Under > Soon) { Soon = Under; Till = .1f; }
    WorstFor -= Dt;
    if (bNow) Worst = Fears = 0;
    else if (Soon >= Worst) { Worst = Soon; WorstFor = Till + .06f; }
    else if (WorstFor <= 0) Worst = Glide(Worst, Soon, Dt, 9);
    if (!bNow) Fears = Glide(Fears, Worst, Dt, Worst > Fears ? Haste * 1.7f : 30);
    Back = Ease(BackCut, Long, Retreat(Pivot, Look, Long, bHemmed || Aim >= .5f), Dt, bNow, Fears, Haste);

    TargetArmLength = Back;
    SetWorldLocationAndRotation(Pivot, Look);
    PeekAt(bNow ? 0 : Dt);
}

// Путь считается вокруг головы в осях тела: расстояние до неё убывает сразу, а сторона меняется, когда камера уже рядом.
// Поэтому она проходит мимо уха, а не сквозь затылок, и обратно идёт так же.
void UObolonWalkArm::PeekAt(float Dt)
{
    if (!bPeeks && (Peek.At <= 0 || Dt <= 0)) { Peek.Set(0); return; }
    const AObolonCharacter* P = CastChecked<AObolonCharacter>(GetOwner());
    FTransform Eyes;
    FVector Head;
    P->GetInspectEyes(Eyes, Head);
    const FQuat Way = FRotator(0, P->GetActorRotation().Yaw, 0).Quaternion();
    const FVector From = GetComponentLocation() - GetForwardVector() * TargetArmLength, Out = Way.UnrotateVector(From - Head), In = Way.UnrotateVector(Eyes.GetLocation() - Head);
    double Begins = FMath::Atan2(Out.Y, Out.X);
    if (Peek.At <= 0)
    {
        // Сзади обе стороны одинаковы: идёт там, где у головы больше места, обычно справа.
        PeekSide = Begins < 0 ? -1 : 1;
        if (FMath::Abs(Begins) > FMath::DegreesToRadians(120.))
        {
            float Free[2];
            for (int32 S = 0; S < 2; ++S) { FCollisionQueryParams Q = Query(); Free[S] = Reach(Head, Head + Way.RotateVector(FVector(-10, S ? 42 : -42, 0)), ECC_Visibility, Q); }
            PeekSide = Free[0] > Free[1] + 4 ? -1 : 1;
        }
    }
    Peek.Step(bPeeks ? 1 : 0, Dt, 5.6f / PeekTime);
    if (bPeeks ? Peek.At > .999f : Peek.At < .002f) Peek.Set(bPeeks ? 1 : 0);
    const double S = Peek.At;
    if (S <= 0) return;
    if (Begins * PeekSide < 0 && FMath::Abs(Begins) > UE_DOUBLE_HALF_PI) Begins += PeekSide * UE_DOUBLE_TWO_PI; // кругом через выбранную сторону
    const double R0 = FMath::Max(30., Out.Size2D()), R1 = FMath::Max(12., In.Size2D());
    const double Near = 1 - FMath::Pow(1 - S, 1.7), Turn = FMath::Lerp(Begins, FMath::Atan2(In.Y, In.X), FMath::SmoothStep(.3, 1., S));
    // Сбоку от головы — не ближе 27 см: волосы, шлем и наушники в кадр не влезают.
    const double R = FMath::Max(R0 * FMath::Pow(R1 / R0, Near), R1 + FMath::Max(0., 27 - R1) * FMath::Abs(FMath::Sin(Turn)));
    FVector At = Head + Way.RotateVector(FVector(FMath::Cos(Turn) * R, FMath::Sin(Turn) * R, FMath::Lerp(Out.Z, In.Z, FMath::SmoothStep(0., .85, Near))));
    FCollisionQueryParams Q = Query();
    if (const double Far = FVector::Dist(Head, At); S < 1 && Far > 1) if (const double Clear = Reach(Head, At, ECC_Visibility, Q); Clear < Far) At = Head + (At - Head) * (Clear / Far);
    TargetArmLength = 0;
    SetWorldLocationAndRotation(At, FQuat::Slerp(GetComponentQuat(), Eyes.GetRotation(), FMath::SmoothStep(.15, .95, S)));
}
