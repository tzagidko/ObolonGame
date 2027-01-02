#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonDummy.h"
#include "ObolonInspect.h"
#include "ObolonMount.h"
#include "ObolonProbeBody.h"
#include "ObolonProbeGrip.h"
#include "ObolonProbeStands.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"

/**
 * Осмотр оружия по клавише I: Tools\MeasureJump.ps1 -Inspect -Fps 60, отчёт в Saved/InspectProbe_60.txt. Каждое оружие — до конца и прерванное на каждой
 * четверти. Камера меряется по настоящей коже головы, руки — по суставам на экране, патроны — по арсеналу.
 */
using namespace ObolonProbeBody;

namespace ObolonProbeInspect
{
    /** Что видно за один осмотр. */
    struct FTrip
    {
        FSeen Arms;
        FPoke Poke;
        float Began = -1, Eyes = -1, Ended = -1, Back = -1, Wall = 1e6, Head = 1e6, HeadAt = 0, Spin = 0, SpinAt = 0, Miss = 0, MissAt = 0, Gun = 0, GunAt = 0, Least = 1e6, FOV = 0, Look = 0;
        int32 Ammo = 0, Most = 0, Hidden = 0, Inside = 0, N = 0;
        FVector GunWas = FVector::ZeroVector;
        FQuat View = FQuat::Identity;
        bool bHome = true;
    };
}
using namespace ObolonProbeInspect;

void AObolonProbe::AddInspectChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("InspectProbe_%d.txt"), Fps);
    const TSharedRef<FSkin> Skin = MakeShared<FSkin>();
    const TSharedRef<FTrip> See = MakeShared<FTrip>();
    auto Ready = [this](const TCHAR* Gun, int32 Ammo = 3)
    {
        ReleaseAll();
        ClearProps();
        Layout(0, 0);
        Place(-3500);
        PC->SetControlRotation(FRotator(-10, 0, 0));
        Me()->Stats->Refill();
        ObolonArm(Me(), {FString(Gun)}, Ammo);
    };
    auto On = [this] { return Me()->GetInspect().IsOn(); };
    // Магазин и затвор стоят там же, где у оружия, которого не трогали.
    auto AtHome = [this]
    {
        const UObolonWeaponDisplayComponent* G = Me()->GetGun();
        const UStaticMeshComponent* M = G->GetMagazine();
        return !M || M->GetRelativeTransform().Equals(G->GetMagazineHome(0), .05);
    };
    auto Watch = [this, See, Skin](float T)
    {
        const float Dt = GetWorld()->GetDeltaSeconds();
        const AObolonCharacter* C = Me();
        const UObolonRiderFigure* F = C->GetFigure();
        const float Peek = C->CameraArm->GetPeek();
        const FVector Cam = C->Camera->GetComponentLocation();
        const FQuat View = C->Camera->GetComponentQuat();
        ++See->N;
        See->Arms.Arms(C, T, Dt);
        if (Peek > 0)
        {
            if (!F->IsShown()) ++See->Hidden;
            FCollisionQueryParams Q(TEXT("ProbeInspect"), false, C);
            if (GetWorld()->OverlapBlockingTestByChannel(Cam, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(5), Q)) ++See->Inside;
            if (Peek < 1 || See->N % 6 == 0) if (Skin->Read(F->GetBody())) if (const float D = Skin->Away(F->GetBody()->GetComponentTransform().InverseTransformPosition(Cam)); D < See->Head) { See->Head = D; See->HeadAt = T; }
            if (See->N > 1 && Dt > 0) if (const float V = float(FMath::RadiansToDegrees(View.AngularDistance(See->View))) / Dt; V > See->Spin) { See->Spin = V; See->SpinAt = T; }
        }
        See->View = View;
        if (Peek > .97f && See->Eyes < 0) See->Eyes = T;
        if (Peek >= 1) { See->FOV = C->Camera->FieldOfView; See->Least = FMath::Min(See->Least, float((C->GetGun()->GetComponentLocation() - Cam) | View.GetForwardVector())); }
        if (C->GetInspect().IsOn())
        {
            See->Most = FMath::Max(See->Most, C->GetGun()->CountRounds());
            if (const FObolonInspect::FShown& Now = C->GetInspect().GetShown(); See->N % 2 == 0 || See->Poke.Hook < 0) See->Poke.Watch(C, *Skin, C->GetInspect().GetTime(), FMath::Max(Now.Cycle, C->GetGun()->GetKnob(0).Equals(C->GetGun()->GetKnob(1), .5) ? 0.f : Now.Open));
            // Кисть дотянулась туда, куда её просили: иначе рука повисла бы рядом с оружием.
            const FObolonRiderPose& P = F->GetPose();
            if (C->IsSettled()) for (int32 S = 0; S < 2; ++S) if (const float D = float(FVector::Dist(F->ToShown(FTransform(P.Hand(S))).GetLocation(), F->GetPalm(S).GetLocation())); D > See->Miss) { See->Miss = D; See->MissAt = C->GetInspect().GetTime(); }
        }
        const FVector At = C->GetGun()->GetComponentLocation() - C->GetFeet();
        if (See->N > 1 && Dt > 0) if (const float V = float((At - See->GunWas).Size()) / Dt; V > See->Gun) { See->Gun = V; See->GunAt = T; }
        See->GunWas = At;
    };

    struct FArm { const TCHAR* Id; int32 Ammo, Rounds; }; // сколько заряжено и сколько мелочей при этом видно самое большее
    const FArm Arms[] = {{TEXT("Revolver"), 4, 2}, {TEXT("Makarov"), 3, 1}, {TEXT("Beretta"), 0, 0}, {TEXT("C96"), 3, 2}, {TEXT("AK47"), 3, 1}, {TEXT("VulkanM"), 1, 1}, {TEXT("Saiga"), 1, 2}, {TEXT("Hopak"), 0, 1}, {TEXT("Kar98k"), 1, 1},
        {TEXT("SawedOff"), 1, 1}, {TEXT("ArmyKnife"), 0, 0}, {TEXT("KitchenKnife"), 0, 0}, {TEXT("CardKnife"), 0, 0}, {TEXT("Fists"), 0, 0}};
    Wait(1, [this] { Dummy->SetActorLocation(FVector(-600, 1500, 5000)); });
    // -ProbeOnly=AK47,Fists: только это оружие, без остального.
    FString Only;
    FParse::Value(FCommandLine::Get(), TEXT("ProbeOnly="), Only, false);
    for (const FArm& Arm : Arms)
    {
        const FString Name = Arm.Id;
        if (!Only.IsEmpty() && !(TEXT(",") + Only + TEXT(",")).Contains(TEXT(",") + Name + TEXT(","))) continue;
        const bool bTossed = Name == TEXT("Revolver") || Name.Contains(TEXT("Knife")); // крутит и подбрасывает: там оружие летит
        Wait(1.5f, [Ready, Arm] { Ready(Arm.Id, Arm.Ammo); });
        Then([this, See] { *See = FTrip(); See->Ammo = Me()->Arsenal->GetAmmo(); Tap(EKeys::I); }, [=, this](float T)
        {
            Watch(T);
            if (T < .02f) return false;
            if (See->Began < 0) { if (On()) See->Began = T; return T > 3; }
            // Мышь поводит взглядом, но не дальше двадцати градусов, и осмотр не прерывает.
            const float In = T - See->Began;
            if (In > 1 && In < 1.6f) Mouse(40);
            if (In > 1 && In < 2) See->Look = FMath::Max(See->Look, float(FMath::Abs(FMath::FindDeltaAngleDegrees(Me()->GetActorRotation().Yaw, Me()->Camera->GetComponentRotation().Yaw))));
            if (In > 2 && In < 2.6f) Mouse(-40);
            if (On() && T < 20) return false;
            if (See->Ended < 0) See->Ended = T;
            if (See->Back < 0 && Me()->CameraArm->GetPeek() < .03f) See->Back = T;
            if (T < See->Ended + .8f) return false;
            const float Long = See->Ended - See->Began, To = See->Eyes - See->Began, From = See->Back - See->Ended;
            const FSeen& A = See->Arms;
            Check(Name + TEXT(": до конца"), Long > 4 && Long < 6.1f && To > .3f && To < .47f && From > .3f && From < .47f && FMath::IsNearlyEqual(See->FOV, 60.f, .6f) && See->Look > 15 && See->Look < 20.5f,
                FString::Printf(TEXT("%.1f с, к глазам %.2f с, обратно %.2f с, угол обзора %.0f°, мышью до %.0f°"), Long, To, From, See->FOV, See->Look));
            Check(Name + TEXT(": камера"), See->Head > 8 && !See->Hidden && !See->Inside && See->Spin < 900 && See->Least > 14,
                FString::Printf(TEXT("до кожи головы не ближе %.0f см (%.2f с), герой пропадал %d кадров, в стене %d, поворот до %.0f°/с, рукоять не ближе %.0f см"), See->Head, See->HeadAt, See->Hidden, See->Inside, See->Spin, See->Least));
            Check(Name + TEXT(": руки"), A.Bend < 80 && A.Twist < 132 && A.Fast < 900 && See->Miss < 3.5f && (bTossed || See->Gun < 750),
                FString::Printf(TEXT("запястье %.0f° (%.2f с), предплечье %.0f° (%.2f с), кисть до %.0f см/с (%.2f с), не дотянулась %.1f см (%.2f с), оружие до %.0f см/с (%.2f с)"), A.Bend, A.BendAt, A.Twist, A.TwistAt, A.Fast, A.FastAt, See->Miss, See->MissAt, See->Gun, See->GunAt));
            // Три миллиметра кожа прощает: подушечка сминается.
            const bool bFits = !Me()->GetGrips().IsEmpty();
            // До рукояти затвора меряем там, где она есть: у пистолетов берут весь кожух, у обреза и нагана тянуть нечего.
            FVector Bolt;
            const bool bHooked = !Me()->GetGrips().Seat(EObolonGrip::Bolt, Bolt) || See->Poke.Hook < 1.6f;
            Check(Name + TEXT(": пальцы"), !bFits || (See->Poke.Most() <= .3f && bHooked), See->Poke.Say() + (bFits ? TEXT("") : TEXT(" — хвата в таблице нет, не проверяю")));
            Check(Name + TEXT(": патроны"), Me()->Arsenal->GetAmmo() == See->Ammo && See->Most == Arm.Rounds && AtHome() && !Me()->GetGun()->CountRounds(),
                FString::Printf(TEXT("было %d, стало %d; показано мелочей %d, ждали %d; магазин %s"), See->Ammo, Me()->Arsenal->GetAmmo(), See->Most, Arm.Rounds, AtHome() ? TEXT("на месте") : TEXT("не на месте")));
            return true;
        });
        for (const float Part : {.25f, .5f, .75f})
        {
            Wait(1.3f, [Ready, Arm] { Ready(Arm.Id, Arm.Ammo); });
            Then([this, See] { *See = FTrip(); See->Ammo = Me()->Arsenal->GetAmmo(); Tap(EKeys::I); }, [=, this](float T)
            {
                if (See->Began < 0) { if (On()) See->Began = T; if (T > 3) Check(FString::Printf(TEXT("%s: прервано на %.0f%%"), *Name, Part * 100), false, TEXT("осмотр не начался")); return T > 3; }
                if (See->Ended < 0)
                {
                    if (Me()->GetInspect().GetTime() < Part * Me()->GetInspect().GetLong()) return false;
                    const int32 Was = See->Ammo;
                    const float Began = See->Began;
                    *See = FTrip();
                    See->Ammo = Was;
                    See->Began = Began;
                    See->Ended = T;
                    Key(EKeys::W, true);
                    return false;
                }
                Watch(T);
                const float In = T - See->Ended;
                if (See->Arms.Ended < 0 && !On()) { See->Arms.Ended = In; See->N = 1; }
                // На следующем кадре всё уже в оружии, где бы рука с магазином ни была.
                if (See->Arms.Ended >= 0 && In > See->Arms.Ended) See->bHome &= AtHome() && !Me()->GetGun()->CountRounds();
                if (See->Back < 0 && Me()->CameraArm->GetPeek() < .03f) See->Back = In;
                if (In < .9f) return false;
                ReleaseAll();
                const FSeen& A = See->Arms;
                Check(FString::Printf(TEXT("%s: прервано на %.0f%%"), *Name, Part * 100), A.Ended >= 0 && A.Ended < .07f && See->Back > .1f && See->Back < .24f && See->bHome && Me()->Arsenal->GetAmmo() == See->Ammo && A.Fast < 950 && A.Body > 8 && A.Bend < 82 && !See->Hidden && See->Head > 8 && See->Gun < 1100,
                    FString::Printf(TEXT("через %.2f с, камера за %.2f с, кисть до %.0f см/с (%.2f с), оружие до %.0f см/с, до оси тела %.0f см, запястье %.0f°, до головы %.0f см, магазин %s"), A.Ended, See->Back, A.Fast, A.FastAt - See->Ended, See->Gun, A.Body, A.Bend, See->Head, See->bHome ? TEXT("сразу на месте") : TEXT("не на месте")));
                return true;
            });
        }
    }

    if (!Only.IsEmpty()) return;

    // Чем прерывается.
    struct FStopBy { const TCHAR* Name; TFunction<void()> Do; float Least, Most; };
    const TArray<FStopBy> Stops = {{TEXT("огонь"), [this] { Key(EKeys::LeftMouseButton, true); }, .1f, .24f}, {TEXT("прицел"), [this] { Key(EKeys::RightMouseButton, true); }, .1f, .24f}, {TEXT("перезарядка"), [this] { Tap(EKeys::R); }, .1f, .24f},
        {TEXT("урон"), [this] { Me()->ObolonHurt(3); }, .1f, .24f}, {TEXT("прыжок"), [this] { Tap(EKeys::SpaceBar); }, .1f, .24f}, {TEXT("присед"), [this] { Key(EKeys::C, true); }, .1f, .24f}, {TEXT("I ещё раз"), [this] { Tap(EKeys::I); }, .3f, .47f}};
    for (const TCHAR* Gun : {TEXT("AK47"), TEXT("Makarov")}) for (const FStopBy& By : Stops)
    {
        const FString Name = FString::Printf(TEXT("%s: прерывает %s"), Gun, By.Name);
        Wait(1.5f, [Ready, Gun] { Ready(Gun, 3); });
        Then([this, See] { *See = FTrip(); See->Ammo = Me()->Arsenal->GetAmmo(); Tap(EKeys::I); }, [=, this](float T)
        {
            if (See->Began < 0) { if (On()) See->Began = T; if (T > 3) Check(Name, false, TEXT("осмотр не начался")); return T > 3; }
            if (See->Ended < 0) { if (T - See->Began > 2.2f) { See->Ended = T; By.Do(); } return false; }
            const float In = T - See->Ended;
            if (See->Arms.Ended < 0 && !On()) See->Arms.Ended = In;
            if (See->Back < 0 && Me()->CameraArm->GetPeek() < .03f) See->Back = In;
            if (In > .12f) Key(EKeys::LeftMouseButton, false);
            if (In < 1) return false;
            const bool bFire = !FCString::Strcmp(By.Name, TEXT("огонь"));
            const int32 Spent = See->Ammo - Me()->Arsenal->GetAmmo();
            Check(Name, See->Arms.Ended >= 0 && See->Arms.Ended < .07f && See->Back > By.Least && See->Back < By.Most && (bFire ? Spent > 0 : Spent <= 0),
                FString::Printf(TEXT("через %.2f с, камера за %.2f с, выстрелов %d"), See->Arms.Ended, See->Back, FMath::Max(0, Spent)));
            return true;
        });
        Wait(.3f, [this] { ReleaseAll(); });
    }

    // Когда не начинается.
    auto Refuse = [=, this](const TCHAR* What, TFunction<void()> Before, TFunction<void()> After)
    {
        Wait(1.5f, [Ready] { Ready(TEXT("Revolver"), 4); });
        Wait(.4f, MoveTemp(Before));
        Then([this, See] { *See = FTrip(); Tap(EKeys::I); }, [=, this](float T)
        {
            if (On()) See->Began = T;
            if (T < 2.2f && See->Began < 0) return false;
            Check(FString::Printf(TEXT("Не начинается: %s"), What), See->Began < 0 && Me()->CameraArm->GetPeek() <= 0, See->Began < 0 ? TEXT("стоит как стоял") : TEXT("начал"));
            return true;
        });
        Wait(.2f, [this, After] { After(); ReleaseAll(); });
    };
    auto* Calm = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    Refuse(TEXT("на ходу"), [this] { Key(EKeys::W, true); }, [] {});
    Refuse(TEXT("в приседе"), [this] { Key(EKeys::C, true); }, [] {});
    Refuse(TEXT("рядом тревога"), [this, Calm] { Calm->Report(Dummy, 100, EObolonAlert::Alarmed); }, [this, Calm] { Calm->Forget(Dummy); });
    Refuse(TEXT("стены со всех сторон"), [this]
    {
        for (int32 I = 0; I < 8; ++I) { const FVector Out = FRotator(0, 45 * I, 0).Vector(); Prop(TEXT("Cube"), FVector(-3500, 0, 150) + Out * 62, FVector(20, 52, 300), FRotator(0, 45 * I, 0)); }
    }, [this] { ClearProps(); });

    // Стена перед лицом: поворачивается туда, где есть место. Стена справа: камера обходит голову слева. Ни в одну она не заходит.
    struct FWall { const TCHAR* Name; FVector At, Size; float View; };
    for (const FWall& Wall : {FWall{TEXT("Стена перед лицом"), FVector(-3440, 0, 150), FVector(20, 900, 300), 0}, FWall{TEXT("Стена справа"), FVector(-3500, 50, 150), FVector(900, 20, 300), 0}, FWall{TEXT("Стена слева"), FVector(-3500, -50, 150), FVector(900, 20, 300), 0},
        FWall{TEXT("Камера сбоку от героя"), FVector(-3500, 3000, 150), FVector(20, 20, 20), 75}, FWall{TEXT("Камера смотрит в лицо"), FVector(-3500, 3000, 150), FVector(20, 20, 20), 178}})
    {
        Wait(1.5f, [this, Ready, Wall] { Ready(TEXT("AK47"), 3); Prop(TEXT("Cube"), Wall.At, Wall.Size); });
        if (Wall.View > 0) AddOrbit(Wall.View);
        Then([this, See] { *See = FTrip(); See->Ammo = Me()->Arsenal->GetAmmo(); Tap(EKeys::I); }, [=, this](float T)
        {
            Watch(T);
            if (T < .02f) return false;
            if (See->Began < 0) { if (On()) See->Began = T; if (T < 3.2f) return false; }
            if (See->Began >= 0 && See->Ended < 0) { if (T - See->Began > 2.5f) { See->Ended = T; Tap(EKeys::I); } return false; }
            if (See->Began >= 0 && T < See->Ended + .8f) return false;
            Check(Wall.Name, See->Began >= 0 && !See->Inside && See->Head > 8 && !See->Hidden && See->Spin < 1100,
                FString::Printf(TEXT("начал через %.2f с, в стене %d кадров, до головы %.0f см, поворот камеры до %.0f°/с (%.2f с)"), See->Began, See->Inside, See->Head, See->Spin, See->SpinAt));
            return true;
        });
        Wait(.2f, [this] { ClearProps(); });
    }
}
