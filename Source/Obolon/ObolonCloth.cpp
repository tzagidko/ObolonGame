#include "ObolonCloth.h"
#include "Obolon.h"
#include "ObolonAmbience.h"
#include "ObolonInterior.h"
#include "ObolonSky.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

static TAutoConsoleVariable<float> CVarWind(TEXT("obolon.Wind"), -1, TEXT("Сила ветра вместо погоды: 0 — штиль, 1 — обычный, 1.8 — дождь. Меньше нуля — как решила погода"));

// ---------------------------------------------------------------- Ветер

float UObolonWind::Gust(double Time) const
{
    // В каждом отрезке один порыв: начало, длина и сила свои, но зависят только от номера отрезка.
    const double Every = FMath::Max(1.f, GustEvery);
    const int64 Slot = FMath::FloorToInt64(Time / Every);
    float Sum = 0;
    for (int64 I = Slot - 1; I <= Slot; ++I)
    {
        FRandomStream R(int32(I * 7919 + 17));
        const double From = (I + R.FRand() * .6) * Every, Long = GustLong * R.FRandRange(.7f, 1.3f), T = (Time - From) / Long;
        if (T > 0 && T < 1) Sum += R.FRandRange(.5f, 1.f) * FMath::SmoothStep(0., .3, T) * (1 - FMath::SmoothStep(.45, 1., T));
    }
    return FMath::Min(Sum, 1.f);
}

FVector UObolonWind::Blow(const UWorld* World) const
{
    if (!World) return FVector::ZeroVector;
    float Power = CVarWind.GetValueOnGameThread();
    if (Power < 0)
    {
        const AObolonCity* City = AObolonCity::Get(World);
        const UObolonSky* Sky = City ? City->GetSky() : nullptr;
        Power = Sky ? Sky->Look().Wind : 1;
    }
    const double T = World->GetTimeSeconds(), Turn = T * UE_TWO_PI / FMath::Max(1.f, VeerSeconds);
    const double Way = Heading + Veer * (.65 * FMath::Sin(Turn) + .35 * FMath::Sin(Turn * 2.7 + 1));
    const float Even = 1 + .12f * FMath::Sin(T * 1.7) + .08f * FMath::Sin(T * 2.9 + 2); // ровного ветра не бывает
    return FRotator(0, Way, 0).Vector() * (Breeze * Power * (Even + GustPower * Gust(T)));
}

float UObolonWind::Open(const UWorld* World, const FVector& At, bool bHero) const
{
    const AObolonCity* City = AObolonCity::Get(World);
    if (!City) return 1;
    if (const auto* Rooms = bHero ? UObolonInteriorSubsystem::Get(World) : nullptr)
        if (const FObolonInteriorDefinition* In = Rooms->Find(Rooms->GetOccupied()); In && In->Acoustics != TEXT("Open")) return 0;
    const double Above = (At.Z - City->GroundZ(FVector2D(At) / 100)) / 100;
    return Above < -.8 ? 0 : Above > GetDefault<UObolonAmbience>()->RoofHeight ? Roof : 1;
}

// ---------------------------------------------------------------- Пружина

void FObolonSwing::Step(const FVector& To, const FObolonSwingRules& R, float Dt)
{
    if (Dt <= 0) return;
    // Решение уравнения, а не приближение: шаг любой длины даёт тот же путь. К сроку Calm от рывка остаётся двадцатая доля.
    const double W = UE_TWO_PI * FMath::Max(.05f, R.Beat), Fade = FMath::Min(3. / FMath::Max(.05f, R.Calm), W * .95), Own = FMath::Sqrt(W * W - Fade * Fade);
    // Рывок любой силы не уводит край намного дальше предела: иначе он висел бы на пределе и не затихал в срок.
    Speed = Speed.GetClampedToMaxSize(1.4 * R.Reach * W);
    const double E = FMath::Exp(-Fade * Dt), C = FMath::Cos(Own * Dt), S = FMath::Sin(Own * Dt) / Own;
    const FVector Off = At - To, Rate = Speed;
    At = To + (Off * C + (Rate + Off * Fade) * S) * E;
    Speed = (Rate * C - (Rate * Fade + Off * (W * W)) * S) * E;
}

// ---------------------------------------------------------------- Грива и хвост

void FObolonMane::Step(const UWorld* World, const FVector& At, const FVector& Velocity, const FQuat& Model, float Share, float Dt)
{
    const UObolonWind& W = UObolonWind::Get();
    if (Share <= 0) { Now = FObolonManeNow(); Skip = 2; return; }
    if (Dt <= 0) return;
    if (Skip == 2)
    {
        for (FObolonSwing* S : {&Neck[0], &Neck[1], &Croup[0], &Croup[1]}) S->Reset();
        Now = FObolonManeNow();
        Wait = 0;
    }
    if ((Wait -= Dt) <= 0) { Wait = .5f; Open = W.Open(World, At, false); }
    const FVector Jerk = Skip ? FVector::ZeroVector : Velocity - Was, Blow = W.Blow(World) * Open;
    const float Size = Blow.Size();
    auto Swing = [&](FObolonSwing (&S)[2], const FObolonSwingRules& R, FVector (&Out)[2], float& Shake, float& Phase)
    {
        const float Lean = UObolonWind::Lean(Size, R);
        S[0].Speed -= Jerk * R.Jerk;
        S[0].Step(Size > 1 ? Blow * (Lean * R.Reach / Size) : FVector::ZeroVector, R, Dt);
        // Кончик догоняет корень, а не ветер. Затухает он вдвое быстрее, иначе раскачивался бы от корня и не успокоился в срок.
        FObolonSwingRules Late = R;
        Late.Beat *= 1.4f;
        Late.Calm *= .5f;
        S[1].Step(S[0].At, Late, Dt);
        for (int32 I = 0; I < 2; ++I) Out[I] = Model.UnrotateVector(FObolonSwing::Limit(S[I].At, R.Reach)) * Share;
        Shake = R.Flutter * (.12f * FMath::Min(1.f, Open) + Lean) * Share;
        Phase = FMath::Fmod(Phase + Dt * R.Pace * (.55f + Size / R.Stream), 64.f);
    };
    Swing(Neck, W.Mane, Now.Mane, Now.ManeShake, Now.ManePhase);
    Swing(Croup, W.Tail, Now.Tail, Now.TailShake, Now.TailPhase);
    Was = Velocity;
    --Skip;
    Skip = FMath::Max(Skip, 0);
}

// ---------------------------------------------------------------- Волосы и плащ

bool FObolonCloth::Begin(UPoseableMeshComponent* Body)
{
    static const TCHAR* const Names[Count] = {TEXT("Coat"), TEXT("Hair"), TEXT("HipTurn"), TEXT("HeadTurn"), TEXT("Shake"), TEXT("Rest")};
    UMaterialInterface* Plain = Body ? Body->GetMaterial(0) : nullptr;
    FLinearColor Value;
    if (!Plain || !Plain->GetVectorParameterValue(FMaterialParameterInfo(Names[Coat]), Value)) return false;
    UMaterialInstanceDynamic* Own = Body->CreateDynamicMaterialInstance(0);
    if (!Own) return false;
    for (int32 I = 0; I < Count; ++I)
    {
        Now[I] = Was[I] = FLinearColor(0, 0, 0, I == HipTurn || I == HeadTurn ? 1 : 0);
        Own->InitializeVectorParameterAndGetIndex(Names[I], Now[I], Index[I][0]);
        Own->InitializeVectorParameterAndGetIndex(FName(*(FString(Names[I]) + TEXT("Was"))), Was[I], Index[I][1]);
    }
    Paint = Own;
    Skip = 2;
    return true;
}

void FObolonCloth::Step(const UWorld* World, const FFrame& F)
{
    // Поза без времени — повтор того же кадра: скорости по ней не меряются.
    if (!Paint.IsValid() || F.Dt < 0 || (F.Dt == 0 && !Skip)) return;
    const UObolonWind& W = UObolonWind::Get();
    const float Dt = F.Dt;
    auto Yaw = [](const FQuat& Q) { return float(FMath::RadiansToDegrees(Q.GetTwistAngle(FVector::UpVector))); };
    // Сорок метров в секунду не бывает и в галопе: это перенос.
    const double Far = FMath::Max(60., 4000. * Dt);
    if (FVector::DistSquared(F.Pelvis, PelvisAt) > Far * Far) Skip = 2;
    if (Skip == 2 || bCalm)
    {
        HairSwing.Reset();
        CoatSwing.Reset();
        CoatSpin.Reset();
        HairSpin.Reset();
        HeadRate = PelvisRate = FVector::ZeroVector;
        HeadYaw = PelvisYaw = 0;
        HairPart = KeepHair;
        CoatPart = KeepCoat;
        Air = Open;
        Seated = bSeated;
    }
    const bool bJump = Skip == 2;
    Quiet = bJump ? .07f : Quiet - Dt;
    if (Dt > 0 && !bCalm)
    {
        const double Part = 1 - FMath::Exp(-Dt / FMath::Max(.01f, W.Shelter));
        Air += (Open - Air) * Part;
        HairPart += (KeepHair - HairPart) * (1 - FMath::Exp(-8 * Dt));
        CoatPart += (KeepCoat - CoatPart) * (1 - FMath::Exp((KeepCoat < CoatPart ? -16 : -6) * Dt)); // прижимается быстрее, чем отпускает: в кувырок он уходит сразу
        Seated = FMath::FInterpConstantTo(Seated, bSeated ? 1.f : 0.f, Dt, 3);
        const FVector Blow = W.Blow(World) * Air;
        const FVector HeadV = bJump ? FVector::ZeroVector : (F.Head - HeadAt) / Dt, PelvisV = bJump ? FVector::ZeroVector : (F.Pelvis - PelvisAt) / Dt;
        const float HeadW = bJump ? 0 : FMath::FindDeltaAngleDegrees(Yaw(HeadWas), Yaw(F.HeadTurn)) / Dt, PelvisW = bJump ? 0 : FMath::FindDeltaAngleDegrees(Yaw(PelvisWas), Yaw(F.PelvisTurn)) / Dt;
        auto Blown = [&](FObolonSwing& To, const FVector& V, const FVector& Before, const FObolonSwingRules& R, float& Phase)
        {
            // Первые два кадра после сброса скорости не знают: рывком она не считается.
            if (!Skip) To.Speed -= (V - Before) * R.Jerk;
            const FVector Stream = Blow - (bJump ? FVector::ZeroVector : V);
            const float Size = Stream.Size(), Lean = UObolonWind::Lean(Size, R);
            To.Step(Size > 1 ? Stream * (Lean * R.Reach / Size) : FVector::ZeroVector, R, Dt);
            Phase = FMath::Fmod(Phase + Dt * R.Pace * (.55f + Size / R.Stream), 64.f);
            return Lean;
        };
        const float HairLean = Blown(HairSwing, HeadV, HeadRate, W.Hair, HairPhase), CoatLean = Blown(CoatSwing, PelvisV, PelvisRate, W.Coat, CoatPhase);
        // По кругу: подол отстаёт от таза, волосы — от головы; от быстрого вращения подол раскрывается.
        constexpr float HemRadius = 28, HairRadius = 10;
        if (!Skip) CoatSpin.Speed.X -= FMath::DegreesToRadians(PelvisW - PelvisYaw) * HemRadius * W.Coat.Jerk;
        CoatSpin.Step(FVector(0, 0, W.Coat.Reach * .6f * FMath::Square(FMath::Min(1.f, FMath::Abs(PelvisW) / 420))), W.Coat, Dt);
        if (!Skip) HairSpin.Speed.X -= FMath::DegreesToRadians(HeadW - HeadYaw) * HairRadius * W.Hair.Jerk;
        HairSpin.Step(FVector::ZeroVector, W.Hair, Dt);
        HeadRate = HeadV;
        PelvisRate = PelvisV;
        HeadYaw = HeadW;
        PelvisYaw = PelvisW;
        Now[Shake] = FLinearColor(FMath::Frac(CoatPhase) * UE_TWO_PI, W.Coat.Flutter * CoatLean * CoatPart, HairPhase * UE_TWO_PI, W.Hair.Flutter * (.15f + HairLean) * FMath::Min(1.f, Air + HairLean) * HairPart);
    }
    HeadAt = F.Head;
    PelvisAt = F.Pelvis;
    HeadWas = F.HeadTurn;
    PelvisWas = F.PelvisTurn;
    if (Dt > 0 && Skip) Skip = FMath::Max(Skip - 1, Quiet > 0 ? 1 : 0);

    HairNow = FObolonSwing::Limit(HairSwing.At, W.Hair.Reach) * HairPart;
    const float InSaddle = FMath::Lerp(1.f, W.CoatInSaddle, Seated);
    CoatNow = FObolonSwing::Limit(CoatSwing.At, W.Coat.Reach) * (CoatPart * InSaddle);
    CoatTwistNow = W.Coat.Reach * .5f * FMath::Tanh(CoatSpin.At.X / (W.Coat.Reach * .5f)) * CoatPart * InSaddle;
    // Поток снизу раскрывает подол, а вниз ткань не тянется.
    FlareNow = FMath::Clamp(float(CoatSpin.At.Z), 0.f, W.Coat.Reach * .6f) * CoatPart * InSaddle + .55f * float(FMath::Max(0., CoatNow.Z));
    if (CoatNow.Z < 0) CoatNow.Z *= .1;
    if (bCalm) Now[Shake] = FLinearColor(0, 0, 0, 0);
    Now[Coat] = FLinearColor(CoatNow.X, CoatNow.Y, CoatNow.Z, FlareNow);
    Now[Hair] = FLinearColor(HairNow.X, HairNow.Y, HairNow.Z, W.Hair.Reach * .6f * FMath::Tanh(HairSpin.At.X / (W.Hair.Reach * .6f)) * HairPart);
    Now[HipTurn] = FLinearColor(F.PelvisTurn.X, F.PelvisTurn.Y, F.PelvisTurn.Z, F.PelvisTurn.W);
    Now[HeadTurn] = FLinearColor(F.HeadTurn.X, F.HeadTurn.Y, F.HeadTurn.Z, F.HeadTurn.W);
    Now[Rest] = FLinearColor(CoatTwistNow, Seated, W.Coat.Reach, W.Hair.Reach);
    Send(bJump);
}

// Прошлый кадр материал получает отдельно: по нему сглаживание знает, куда уехала каждая прядь.
void FObolonCloth::Send(bool bSame)
{
    UMaterialInstanceDynamic* To = Paint.Get();
    for (int32 I = 0; I < Count; ++I)
    {
        To->SetVectorParameterByIndex(Index[I][0], Now[I]);
        To->SetVectorParameterByIndex(Index[I][1], bSame ? Now[I] : Was[I]);
        Was[I] = Now[I];
    }
}
