#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonDummy.h"
#include "ObolonCloth.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonHorse.h"
#include "ObolonMount.h"
#include "ObolonMountAnim.h"
#include "ObolonMountComponent.h"
#include "ObolonRoll.h"
#include "ObolonProbeStands.h"
#include "ObolonWeapon.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"

/**
 * Ветер в волосах, плаще, гриве и хвосте (Docs/World/Wind.md).
 * Tools\MeasureJump.ps1 -Wind -Fps 30 — герой на площадке: пределы, рывки, затухание, перенос. Размах печатается, чтобы сравнить 30, 60 и 120 кадров.
 * Tools\MeasureJump.ps1 -City -Only Wind — дом, крыша и лошадь: галоп, остановка, поворот, перенос.
 */
using namespace ObolonProbe;

namespace ObolonProbeWind
{
    void Blow(float Power) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("obolon.Wind"))) V->Set(Power, ECVF_SetByConsole); }
    const FObolonCloth* Cloth(const AObolonCharacter* Man) { const UObolonRiderFigure* F = Man ? Man->Equipment->GetFigure() : nullptr; return F && F->Cloth.IsOn() ? &F->Cloth : nullptr; }

    /** Что видели за сцену: самые большие отклонения и когда всё затихло. */
    struct FSeen
    {
        double Hair = 0, Coat = 0, Ahead = -1e6, Back = 1e6, Up = 0, Twist = 0, Flare = 0;
        float Stop = -1, Calm = -1, Leap = 0, Roll = 0, HairAt = 0;
        FVector Was = FVector::ZeroVector;
        bool bWas = false;
        void Add(const FObolonCloth& C, const FVector& Front, float T)
        {
            const FVector& H = C.GetHair();
            const FVector& K = C.GetCoat();
            if (H.Size() > Hair) { Hair = H.Size(); HairAt = T; }
            Coat = FMath::Max(Coat, K.Size());
            Ahead = FMath::Max(Ahead, K | Front);
            Back = FMath::Min(Back, K | Front);
            Up = FMath::Max(Up, K.Z);
            Twist = FMath::Max(Twist, double(FMath::Abs(C.GetTwist())));
            Flare = FMath::Max(Flare, double(C.GetFlare()));
            // Затих: больше не отходит дальше двух сантиметров.
            if (Stop >= 0 && (K.Size() > 2 || FMath::Abs(C.GetTwist()) > 2)) Calm = T - Stop;
            if (bWas) Leap = FMath::Max(Leap, float(FVector::Dist(K, Was)));
            Was = K;
            bWas = true;
        }
    };
    /** Лошадь: грива и хвост в мире, градусы. */
    bool Locks(const UObject* W, FName Id, FVector& Mane, FVector& Tail, FVector& Front)
    {
        const auto* H = Cast<AObolonHorseCharacter>(UObolonWorldRegistrySubsystem::Get(W)->GetCellObjectActor(Id));
        const auto* A = H ? Cast<UObolonHorseMotion>(H->GetMesh()->GetAnimInstance()) : nullptr;
        if (!A) return false;
        const FQuat Q = H->GetMesh()->GetComponentQuat();
        Mane = Q.RotateVector(A->GetHair().Mane[1]);
        Tail = Q.RotateVector(A->GetHair().Tail[1]);
        Front = H->GetActorForwardVector();
        return true;
    }
}
using namespace ObolonProbeWind;

void AObolonProbe::AddWindChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("WindProbe_%d.txt"), Fps);
    const UObolonWind& W = UObolonWind::Get();
    const float MaxHair = W.Hair.Reach, MaxCoat = W.Coat.Reach;
    const TSharedRef<FSeen> See = MakeShared<FSeen>();

    /** Сцена: подготовка, что нажимать каждый кадр, сколько длится и что должно выйти. */
    auto Scene = [this, See, MaxHair, MaxCoat](const FString& Name, float Power, float Seconds, TFunction<void()> Ready, TFunction<void(float)> Each, TFunction<bool()> Ok)
    {
        Wait(1.6f, [this, Ready] { Blow(0); ClearProps(); Layout(0, 0); Place(-3500); PC->SetControlRotation(FRotator(-10, 0, 0)); if (Ready) Ready(); });
        Then([See, Power] { *See = FSeen(); Blow(Power); }, [this, See, Name, Seconds, Each, Ok, MaxHair, MaxCoat](float T)
        {
            const FObolonCloth* C = Cloth(Me());
            if (C) See->Add(*C, FVector::ForwardVector, T);
            if (Each) Each(T);
            if (T < Seconds) return false;
            Check(Name, C && See->Hair <= MaxHair + .01 && See->Coat <= MaxCoat + .01 && Ok(), FString::Printf(TEXT("волосы до %.1f см (%.2f с), подол до %.1f см: вперёд %.1f, назад %.1f, вверх %.1f, по кругу %.1f, раскрылся на %.1f; затих через %.2f с; за кадр до %.1f см"),
                See->Hair, See->HairAt, See->Coat, FMath::Max(0., See->Ahead), FMath::Max(0., -See->Back), See->Up, See->Twist, See->Flare, See->Calm, See->Leap));
            ReleaseAll();
            return true;
        });
    };
    Wait(1, [this] { Dummy->SetActorLocation(FVector(-600, 1500, 5000)); ObolonArm(Me(), {TEXT("Fists")}, 0); });
    Scene(TEXT("Штиль: всё висит спокойно"), 0, 3, nullptr, nullptr, [See] { return See->Hair < .5 && See->Coat < 1.2; });
    Scene(TEXT("Ветер 1: полы и пряди колышутся"), 1, 20, nullptr, nullptr, [See] { return See->Coat > 4 && See->Hair > .7 && See->Leap < 4; });
    Scene(TEXT("Дождь 1.8: сильнее, но в пределах"), 1.8f, 20, nullptr, nullptr, [See] { return See->Coat > 10 && See->Hair > 2 && See->Leap < 6; });
    // Спринт и остановка: сначала назад, потом вперёд, один-два взмаха и покой.
    Scene(TEXT("Спринт и резкая остановка"), 0, 6, nullptr, [this, See](float T)
    {
        if (T < 2.4f) { if (!Held.Contains(EKeys::W)) { Key(EKeys::W, true); Key(EKeys::LeftShift, true); } return; }
        if (Held.Num()) ReleaseAll();
        if (See->Stop < 0 && Me()->GetVelocity().Size2D() < 20) { See->Stop = T; See->Ahead = -1e6; }
    }, [See] { return See->Stop > 0 && See->Back < -6 && See->Ahead > 3 && See->Calm < 1.5f; });
    Scene(TEXT("Старт с места на спринте: подол отстал"), 0, 1.2f, nullptr, [this](float T) { if (!Held.Contains(EKeys::W)) { Key(EKeys::W, true); Key(EKeys::LeftShift, true); } }, [See] { return See->Back < -7; });
    Scene(TEXT("Быстрый поворот: подол раскрылся по кругу"), 0, 4, nullptr, [this, See](float T)
    {
        // Бежит вперёд и сразу назад: тело разворачивается на месте.
        if (T < .8f) { if (!Held.Contains(EKeys::W)) Key(EKeys::W, true); }
        else if (T < 1.5f) { if (!Held.Contains(EKeys::S)) { Key(EKeys::W, false); Key(EKeys::S, true); } }
        else if (Held.Num()) { ReleaseAll(); See->Stop = T + .4f; }
    }, [See] { return See->Twist > 2.5 && See->Calm < 1.5f; });
    Scene(TEXT("Прыжок с места: подол взлетает и опадает"), 0, 3.4f, nullptr, [this, See](float T)
    {
        if (T < .1f) bAir = false;
        if (!bAir && T > .2f) { bAir = true; Tap(EKeys::SpaceBar); }
        if (bAir && T > .5f && See->Stop < 0 && !Me()->GetCharacterMovement()->IsFalling()) See->Stop = T;
    }, [See] { return See->Stop > 0 && See->Flare > 1.5 && See->Calm < 1.5f; });
    Scene(TEXT("Кувырок: размах уменьшен"), 0, 4, nullptr, [this, See](float T)
    {
        if (T < .1f) { bAir = bJumped = false; Key(EKeys::W, true); Key(EKeys::LeftShift, true); }
        if (T > 1.2f && !bAir) { bAir = true; Tap(EKeys::SpaceBar); }
        if (bAir && !bJumped && Me()->GetVelocity().Z < -200) { bJumped = true; Tap(EKeys::C); }
        // Первые полторы десятых секунды подол ещё доходит от прежнего места: рывком он не прижимается.
        if (!Me()->Roll->IsActive()) See->Roll = T;
        else if (T - See->Roll > .15f) TakeoffX = FMath::Max(TakeoffX, float(Cloth(Me()) ? Cloth(Me())->GetCoat().Size() : 0));
    }, [this, See] { const bool bOk = TakeoffX > 0 && TakeoffX <= UObolonWind::Get().Coat.Reach * UObolonWind::Get().CoatInStunt * 1.15f; Report.Add(FString::Printf(TEXT("      в самом кувырке подол до %.1f см"), TakeoffX)); return bOk; });
    Scene(TEXT("Удар в грудь: короткий толчок"), 0, 3, nullptr, [this, See](float T)
    {
        if (T > .2f && See->Stop < 0)
        {
            See->Stop = T;
            FObolonStrike Hit;
            Hit.Damage = 5;
            Hit.Zone = EObolonHitZone::Chest;
            Hit.Direction = FVector(-1, 0, 0);
            Hit.Kind = EObolonDamageKind::Bullet;
            ObolonCombat::Deliver(Me(), Hit, Dummy);
        }
    }, [See] { return See->Back < -2 && See->Calm < 1.5f; });
    Scene(TEXT("Взрыв рядом: сильнее удара"), 0, 3, nullptr, [this, See](float T) { if (T > .2f && See->Stop < 0) { See->Stop = T; Me()->FeelBlast(Me()->GetActorLocation() + FVector(250, 0, 0), 600); } }, [See] { return See->Back < -7 && See->Calm < 1.7f; });
    // Перенос на 30 метров: ни одного кадра с рывком.
    Scene(TEXT("Перенос: плащ не дёрнулся"), 0, 2, nullptr, [this, See](float T) { if (T > .5f && See->Stop < 0) { See->Stop = T; Me()->SetActorLocation(Me()->GetActorLocation() + FVector(3000, 0, 0), false, nullptr, ETeleportType::TeleportPhysics); } }, [See] { return See->Coat < 1.5 && See->Hair < .6; });
    Scene(TEXT("Мышь вращает камеру, герой стоит: плащ спокоен"), 0, 3, nullptr, [this](float) { Mouse(3); }, [See] { return See->Coat < 2.5; });

    // Пружины гривы и хвоста на придуманной езде: разгон до галопа, полсекунды торможения, поворот, прыжок. Кадры любой длины.
    Then([this, &W]
    {
        Blow(0);
        struct FRide { double Mane = 0, Tail = 0, Front = 0, Press = 0, Side = 0, Late = 0; float Calm = 0; };
        auto Ride = [this, &W](float Dt, int32 Case)
        {
            FRide Out;
            FObolonMane M;
            const float Stop = Case == 0 ? 1.5f : .5f;
            for (float T = 0; T < 4; T += Dt)
            {
                FVector V(1150, 0, 0);
                if (Case == 0) V.X *= 1 - FMath::Clamp((T - 1) / .5f, 0.f, 1.f);
                if (Case == 1) V = FRotator(0, FMath::Clamp(T / .5f, 0.f, 1.f) * 70, 0).Vector() * 700;
                M.Step(GetWorld(), FVector::ZeroVector, V, FQuat::Identity, 1, Dt);
                const FObolonManeNow& N = M.Get();
                for (int32 I = 0; I < 2; ++I) { Out.Mane = FMath::Max(Out.Mane, N.Mane[I].Size()); Out.Tail = FMath::Max(Out.Tail, N.Tail[I].Size()); }
                Out.Front = FMath::Max(Out.Front, N.Mane[0].X);
                Out.Press = FMath::Max(Out.Press, N.Tail[0].X);
                Out.Side = FMath::Min(Out.Side, N.Tail[0].Y);
                Out.Late = FMath::Max(Out.Late, FVector::Dist(N.Tail[0], N.Tail[1]));
                if (T > Stop && FMath::Max(N.Mane[1].Size(), N.Tail[1].Size()) > 4) Out.Calm = T - Stop;
            }
            return Out;
        };
        const FRide A = Ride(1.f / 30, 0), B = Ride(1.f / 60, 0), C = Ride(1.f / 120, 0), Turn = Ride(1.f / 60, 1);
        Check(TEXT("Лошадь встала с галопа: грива вперёд, хвост к крупу"), B.Front > 8 && B.Press > 10 && B.Mane <= W.Mane.Reach + .01 && B.Tail <= W.Tail.Reach + .01 && B.Calm < 1.5f,
            FString::Printf(TEXT("грива вперёд на %.1f°, хвост на %.1f°, кончик отстаёт до %.1f°, затихли через %.2f с"), B.Front, B.Press, B.Late, B.Calm));
        Check(TEXT("Лошадь: при 30, 60 и 120 кадрах одно и то же"), FMath::Abs(A.Front - C.Front) < .08 * C.Front && FMath::Abs(A.Press - C.Press) < .08 * C.Press && FMath::Abs(B.Press - C.Press) < .05 * C.Press,
            FString::Printf(TEXT("грива %.1f / %.1f / %.1f°, хвост %.1f / %.1f / %.1f°"), A.Front, B.Front, C.Front, A.Press, B.Press, C.Press));
        Check(TEXT("Лошадь повернула: хвост заносит наружу"), Turn.Side < -6 && Turn.Tail <= W.Tail.Reach + .01, FString::Printf(TEXT("наружу на %.1f°"), -Turn.Side));
        Blow(-1);
    }, [](float) { return true; });
}

void AObolonProbe::AddWindCityChecks()
{
    static const FName Id(TEXT("Test.Wind"));
    const UObolonWind& W = UObolonWind::Get();
    const TSharedRef<TArray<double>> N = MakeShared<TArray<double>>();
    auto After = [](float S) { return [S](float T) { return T > S; }; };

    Then([this, &W]
    {
        Blow(-1);
        const FVector P = Me()->GetActorLocation();
        const float Street = W.Open(GetWorld(), P, false), Top = W.Open(GetWorld(), P + FVector(0, 0, 2500), false), Under = W.Open(GetWorld(), P - FVector(0, 0, 400), false);
        Check(TEXT("Ветер: на улице есть, на крыше сильнее, в переходе нет"), Street == 1 && Top > 1.2f && Under == 0, FString::Printf(TEXT("улица %.1f, крыша %.1f, переход %.1f"), Street, Top, Under));
        const float Now = W.Blow(GetWorld()).Size();
        Check(TEXT("Ветер: сила из погоды"), Now > 120 && Now < 1400, FString::Printf(TEXT("%.0f см/с"), Now));
    }, [](float) { return true; });
    // Привязанная у стойки и просто стоящая лошадь одинаковы: скорость ноль, ветер общий с героем.
    Then([this] { Me()->Mount->Abort(); Brick(-12, 190, -9, 9, 0); Me()->SetActorLocation(Track(3, -3, 1), false, nullptr, ETeleportType::TeleportPhysics); Mounted(Id, EObolonMountKind::Horse, 5, 0); }, After(1.5f));
    Then([N] { N->Init(0, 8); Blow(1.8f); }, [this, N, &W](float T)
    {
        FVector Mane, Tail, Front;
        if (!Locks(this, Id, Mane, Tail, Front)) return T > 3;
        // Без окна ничего не рисуется, а лошадь без всадника считает позу, только когда её видно. Здесь она всегда «видна».
        Cast<AObolonHorseCharacter>(UObolonWorldRegistrySubsystem::Get(this)->GetCellObjectActor(Id))->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        (*N)[0] = FMath::Max((*N)[0], Mane.Size());
        (*N)[1] = FMath::Max((*N)[1], Tail.Size());
        if (T < 12) return false;
        Check(TEXT("Лошадь стоит на ветру: грива и хвост шевелятся"), (*N)[0] > 5 && (*N)[1] > 8 && (*N)[0] <= W.Mane.Reach + .01 && (*N)[1] <= W.Tail.Reach + .01, FString::Printf(TEXT("грива до %.1f°, хвост до %.1f°"), (*N)[0], (*N)[1]));
        return true;
    });
    Then([this] { Blow(0); bAir = Me()->Mount->Restore(Cast<AActor>(UObolonWorldRegistrySubsystem::Get(this)->GetCellObjectActor(Id))); }, After(2));
    Then([this] { Key(EKeys::W, true); }, After(.4f));
    Then([this] { Key(EKeys::LeftShift, true); }, After(.2f));
    Then([this] { Key(EKeys::LeftShift, false); }, After(.2f));
    Then([this, N] { Key(EKeys::LeftShift, true); N->Init(0, 8); }, [this, N](float T)
    {
        const FObolonCloth* C = Cloth(Me());
        FVector Mane, Tail, Front;
        if (!C || !Locks(this, Id, Mane, Tail, Front)) return T > 4;
        (*N)[0] = FMath::Max((*N)[0], -(C->GetCoat() | Front));
        (*N)[1] = FMath::Max((*N)[1], -(C->GetHair() | Front));
        (*N)[2] = FMath::Max((*N)[2], double(Me()->Mount->GetMount() ? Me()->Mount->GetMount()->GetVelocity().Size2D() : 0));
        return T > 5;
    });
    Then([this, N, &W]
    {
        // Длинный ствол за спиной держит полы: с ним они отлетают меньше.
        const float Free = W.CoatInSaddle * (Me()->Equipment->GetShown(EObolonWeaponPlace::Primary) || Me()->Equipment->GetShown(EObolonWeaponPlace::Secondary) ? W.CoatByGun : 1);
        Check(TEXT("Галоп: полы и волосы летят назад"), bAir && (*N)[0] > 13 * Free && (*N)[1] > 2 && (*N)[0] <= W.Coat.Reach, FString::Printf(TEXT("до %.0f см/с, полы %.1f см, волосы %.1f см"), (*N)[2], (*N)[0], (*N)[1]));
        ReleaseAll();
        Key(EKeys::S, true);
        N->Init(0, 8);
    }, [this, N, &W](float T)
    {
        const FObolonCloth* C = Cloth(Me());
        FVector Mane, Tail, Front;
        if (!C || !Locks(this, Id, Mane, Tail, Front)) return T > 4;
        const AActor* H = Me()->Mount->GetMount();
        const double V = H ? H->GetVelocity().Size2D() : 0;
        if (V < 40 && (*N)[3] == 0) { (*N)[3] = T; ReleaseAll(); }
        (*N)[0] = FMath::Max((*N)[0], Mane | Front);
        (*N)[1] = FMath::Max((*N)[1], Tail | Front);
        (*N)[2] = FMath::Max((*N)[2], C->GetCoat() | Front);
        if ((*N)[3] > 0 && (Mane.Size() > 4 || Tail.Size() > 5 || C->GetCoat().Size() > 2.5)) (*N)[4] = T - (*N)[3];
        if (T < 6) return false;
        Check(TEXT("Резкая остановка в седле: вперёд и покой"), (*N)[3] > 0 && (*N)[0] > 1.5 && (*N)[1] > 2 && (*N)[4] < 1.6, FString::Printf(TEXT("встала за %.1f с; грива вперёд %.1f°, хвост к крупу %.1f°, полы %.1f см; затихли через %.2f с"), (*N)[3], (*N)[0], (*N)[1], (*N)[2], (*N)[4]));
        ReleaseAll();
        return true;
    });
    // Перенос вместе с лошадью.
    Then([this, N]
    {
        N->Init(0, 8);
        if (IObolonMountable* F = Cast<IObolonMountable>(Me()->Mount->GetMount())) F->GetSeat()->MoveTo(FVector2D(Track(5, 0)) / 100, -89);
    }, [this, N](float T)
    {
        const FObolonCloth* C = Cloth(Me());
        FVector Mane, Tail, Front;
        if (C && Locks(this, Id, Mane, Tail, Front) && T < .5f) { (*N)[0] = FMath::Max((*N)[0], Tail.Size()); (*N)[1] = FMath::Max((*N)[1], C->GetCoat().Size()); }
        if (T < 1) return false;
        Check(TEXT("Перенос с лошадью: без рывка"), (*N)[0] < 9 && (*N)[1] < 5, FString::Printf(TEXT("хвост до %.1f°, полы до %.1f см"), (*N)[0], (*N)[1]));
        Blow(-1);
        Me()->Mount->Abort();
        UObolonWorldRegistrySubsystem::Get(this)->UnregisterCellObject(Id);
        return true;
    });
}
