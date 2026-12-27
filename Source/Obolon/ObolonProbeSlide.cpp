#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonMantle.h"
#include "ObolonMount.h"
#include "ObolonRoll.h"
#include "ObolonSlide.h"
#include "ObolonWeapon.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/**
 * Подкат и правки пешего героя (Tools\MeasureJump.ps1 -Slide): подкат по ровному, под гору, под балкой и у края, приседа в полёте нет,
 * двуручное оружие на подъёме за спиной, герой по горизонтали всегда в середине кадра, поворот тела в воздухе, после выстрела и в приседе.
 */
using namespace ObolonProbe;

namespace ObolonProbeSlide
{
    constexpr float Pad = 5000; // верх площадки, как в ObolonProbe.cpp
    float Speed(const AObolonCharacter* Man) { return float(Man->GetVelocity().Size2D()); }
}
using namespace ObolonProbeSlide;

void AObolonProbe::AddSlide(const FString& Name, const FSlideTry& Try, TFunction<bool(const FSlideSeen&, FString&)> Ok)
{
    const TSharedRef<FSlideSeen> See = MakeShared<FSlideSeen>();
    Wait(.5f, [this, Try] { ClearProps(); Layout(0, 0); Place(Try.From); if (Try.Ready) Try.Ready(); });
    Then([this, See, Try] { *See = FSlideSeen(); Key(EKeys::W, true); if (Try.bSprint) Key(EKeys::LeftShift, true); }, [this, See, Name, Try, Ok](float T)
    {
        AObolonCharacter* Man = Me();
        const UObolonSlideComponent* S = Man->Slide;
        const float Dt = GetWorld()->GetDeltaSeconds();
        if (See->Asked < 0 && Man->GetActorLocation().X > Try.Press) { See->Asked = T; if (Try.bHold) Key(EKeys::C, true); else Tap(EKeys::C); }
        if (S->IsActive())
        {
            if (!See->bSlid) { See->bSlid = true; See->From = Man->GetActorLocation(); }
            See->Took += Dt;
            See->Top = FMath::Max(See->Top, Speed(Man));
            See->Path = float(FVector::Dist2D(Man->GetActorLocation(), See->From));
            See->Side = FMath::Max(See->Side, float(FMath::Abs(Man->GetActorLocation().Y - See->From.Y)));
            if (Try.Each) Try.Each(*See);
            if (See->Took > .25f) See->Seat = FMath::Min(See->Seat, float(Bone(Man, FObolonRiderRig::Pelvis).Z - Feet(Man).Z));
            if (See->Took > .25f) See->Miss = FMath::Max(See->Miss, Man->GetFigure()->GetMiss());
        }
        else if (See->bSlid && See->End < 0) { See->End = T; See->Exit = Speed(Man); }
        if (See->End >= 0 && T < See->End + .5f) See->Kept = FMath::Min(See->Kept, Speed(Man));
        if (See->bSlid)
        {
            const int32 Look[] = {FObolonRiderRig::Pelvis, FObolonRiderRig::Head, FObolonRiderRig::Foot, FObolonRiderRig::FootR};
            for (int32 I = 0; I < 4; ++I)
            {
                const FVector Now = Bone(Man, Look[I]);
                float& Most = I < 2 ? See->Body : See->Foot;
                if (See->bWas) Most = FMath::Max(Most, float(FVector::Dist(Now, See->Was[I])) / Dt);
                See->Was[I] = Now;
            }
            See->bWas = true;
            if (Try.bFlat) for (const int32 K : {FObolonRiderRig::Pelvis, FObolonRiderRig::Hand, FObolonRiderRig::HandR, FObolonRiderRig::Calf, FObolonRiderRig::CalfR, FObolonRiderRig::Foot, FObolonRiderRig::FootR})
                See->Low = FMath::Min(See->Low, float(Bone(Man, K).Z - Pad));
        }
        if (See->Asked < 0 ? T < 8 : T < See->Asked + Try.Watch) return false;
        FString Note;
        const bool bOk = See->Asked >= 0 && Ok(*See, Note);
        Check(Name, bOk, FString::Printf(TEXT("%s: %.2f с, %.0f см, до %.0f см/с, в конце %.0f, полсекунды после не медленнее %.0f; таз в %.0f см над землёй, ниже всего кость в %.1f см, таз и голова до %.0f см/с, стопы до %.0f, промах %.1f см; %s%s"),
            See->bSlid ? TEXT("скользил") : TEXT("без подката"), See->Took, See->Path, See->Top, See->Exit, See->Kept, See->Seat, See->Low, See->Body, See->Foot, See->Miss, S->GetRefusal(), *Note));
        ReleaseAll();
        return true;
    });
}

void AObolonProbe::AddLongGun(const FString& Id, float Rise, bool bRun, bool bTwoHands)
{
    struct FSeen { float Began = -1, Gone = -1, End = -1, Back = -1; int32 Held = 0, Frames = 0; bool bAsked = false, bGone = false; FName Was; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    Wait(1.6f, [this, Id, Rise, bRun] { ClearProps(); Layout(0, Rise); Place(bRun ? -700 : -50); ObolonArm(Me(), {Id}, 5); });
    Then([this, See, bRun] { *See = FSeen(); if (const UObolonWeapon* W = Me()->Arsenal->GetHandWeapon()) See->Was = W->GetWeaponID(); if (bRun) Key(EKeys::W, true); }, [this, See, Id, Rise, bRun, bTwoHands](float T)
    {
        AObolonCharacter* Man = Me();
        const UObolonWeapon* W = Man->Arsenal->GetHandWeapon();
        const bool bHeld = W && W->GetWeaponID() == FName(*Id), bUp = Man->Mantle->IsActive();
        if (!See->bAsked && (!bRun || Man->GetActorLocation().X > -105)) { See->bAsked = true; Tap(EKeys::SpaceBar); }
        if (bUp)
        {
            if (See->Began < 0) See->Began = T;
            if (!bHeld && See->Gone < 0) See->Gone = T - See->Began;
            ++See->Frames;
            See->Held += bHeld;
        }
        else if (See->Began >= 0 && See->End < 0) See->End = T;
        if (See->End >= 0 && See->Back < 0 && bHeld && !Man->Arsenal->IsBlocked() && Man->Arsenal->GetEquipLeft() <= 0) See->Back = T - See->End;
        if (T < 4.2f) return false;
        const bool bOk = See->Was == FName(*Id) && See->Began >= 0 && Feet(Man).Z > Pad + Rise - 5 && bHeld && IsFree(Man) && !Man->Arsenal->IsStowed()
            && (bTwoHands ? See->Gone >= 0 && See->Gone < .3f && See->Back > 0 && See->Back < 1.6f : See->Held == See->Frames);
        Check(FString::Printf(TEXT("%s, край %.0f см%s"), *Id, Rise, bRun ? TEXT(", с бега") : TEXT("")), bOk, bTwoHands
            ? FString::Printf(TEXT("рука пуста через %.2f с, оружие снова готово через %.2f с после подъёма"), See->Gone, See->Back)
            : FString::Printf(TEXT("в руке %d кадров подъёма из %d"), See->Held, See->Frames));
        ReleaseAll();
        return true;
    });
}

void AObolonProbe::AddSlideChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("SlideProbe_%d.txt"), Fps);
    auto Runs = [this] { return Speed(Me()) > 690 && !Me()->bIsCrouched && IsFree(Me()); };
    auto Smooth_ = [](const FSlideSeen& S) { return S.Seat > 8 && S.Seat < 30 && S.Low > 0 && S.Body < 1250 && S.Foot < 2300 && S.Miss < 2; };

    Wait(1, [this] { Dummy->SetActorLocation(FVector(-600, 1500, Pad)); ObolonArm(Me(), {TEXT("Fists")}, 0); });
    // ---- Подкат
    FSlideTry Tap_;
    AddSlide(TEXT("Подкат: C коротко, дальше спринт"), Tap_, [Runs, Smooth_](const FSlideSeen& S, FString&) { return S.bSlid && S.Took > .7f && S.Took < .95f && S.Path > 400 && S.Top > 740 && S.Kept > 380 && S.Side < 2 && Smooth_(S) && Runs(); });
    FSlideTry Hold;
    Hold.bHold = true;
    AddSlide(TEXT("Подкат: C удержан, в конце присед"), Hold, [this, Smooth_](const FSlideSeen& S, FString&) { return S.bSlid && S.Took > .95f && S.Took < 1.4f && Smooth_(S) && Me()->bIsCrouched && FMath::Abs(Speed(Me()) - Me()->CrouchSpeed) < 5 && !Me()->IsActing(); });
    FSlideTry Jog = Hold;
    Jog.bSprint = false;
    AddSlide(TEXT("C на обычном беге: присед, а не подкат"), Jog, [this](const FSlideSeen& S, FString&) { return !S.bSlid && Me()->bIsCrouched; });
    FSlideTry Early = Hold;
    Early.Press = Early.From + 40;
    AddSlide(TEXT("C в начале разгона: присед"), Early, [this](const FSlideSeen& S, FString&) { return !S.bSlid && Me()->bIsCrouched; });
    FSlideTry Hop;
    Hop.Watch = 1.6f;
    Hop.Each = [this](const FSlideSeen& S) { if (S.Took > .4f && !Held.Contains(EKeys::SpaceBar)) { Tries = Me()->GetBuffered(); Tap(EKeys::SpaceBar); } };
    AddSlide(TEXT("Прыжок из подката"), Hop, [this](const FSlideSeen& S, FString& Note)
    {
        Note = FString::Printf(TEXT("; в воздухе или уже бежит: %.0f см/с"), Speed(Me()));
        return S.bSlid && S.Took < .5f && S.Kept > 480 && !Me()->bIsCrouched && IsFree(Me());
    });
    // Балка в 118 см над землёй: стоя не пройти.
    FSlideTry Beam;
    Beam.Ready = [this] { Prop(TEXT("Cube"), FVector(-2400, 0, 118 + 50), FVector(120, 900, 100)); };
    AddSlide(TEXT("Подкат под балкой"), Beam, [this, Runs](const FSlideSeen& S, FString& Note) { Note = FString::Printf(TEXT("; X %.0f"), Me()->GetActorLocation().X); return S.bSlid && Me()->GetActorLocation().X > -2300 && Runs(); });
    FSlideTry Roof;
    Roof.Ready = [this] { Prop(TEXT("Cube"), FVector(-1900, 0, 118 + 50), FVector(1200, 900, 100)); };
    AddSlide(TEXT("Подкат под низкий потолок: дальше в приседе"), Roof, [this](const FSlideSeen& S, FString& Note) { Note = FString::Printf(TEXT("; X %.0f"), Me()->GetActorLocation().X); return S.bSlid && S.Took > .95f && !Me()->IsActing() && Me()->GetActorLocation().X > -2300; });
    // Стена: вплотную — просто присел, на пути — остановился и свободен.
    FSlideTry Near = Tap_;
    Near.Ready = [this] { Prop(TEXT("Cube"), FVector(-2600 + 230, 0, 150), FVector(100, 900, 300)); };
    AddSlide(TEXT("Подкат: сразу впереди стена"), Near, [this](const FSlideSeen& S, FString&) { return !S.bSlid && IsFree(Me()); });
    FSlideTry Far = Tap_;
    Far.Ready = [this] { Prop(TEXT("Cube"), FVector(-2600 + 430, 0, 150), FVector(100, 900, 300)); };
    AddSlide(TEXT("Подкат: стена на середине пути"), Far, [this](const FSlideSeen& S, FString&) { return S.bSlid && S.Took < .7f && !Me()->bIsCrouched && IsFree(Me()); });
    // Край: съезжает и летит уже в полный рост.
    FSlideTry Edge = Tap_;
    Edge.bFlat = false;
    Edge.Ready = [this] { Layout(-2350, -300); BlockA->SetActorLocation(BlockA->GetActorLocation() + FVector(-2350, 0, 0)); };
    AddSlide(TEXT("Подкат с края"), Edge, [this](const FSlideSeen& S, FString& Note) { Note = FString::Printf(TEXT("; ниже на %.0f см"), Pad - Feet(Me()).Z); return S.bSlid && S.Exit > 500 && FMath::Abs(Feet(Me()).Z - Pad + 300) < 5 && !Me()->bIsCrouched && IsFree(Me()); });
    // Склон 12°: под гору дальше, чем по ровному, в гору ближе.
    for (const bool bDown : {true, false})
    {
        FSlideTry Hill = Hold;
        Hill.From = -1200;
        Hill.Press = 150;
        Hill.bFlat = false;
        Hill.Watch = 1.9f;
        Hill.Ready = [this, bDown]
        {
            Layout(9000, 0);
            const FRotator Tilt(bDown ? -12 : 12, 0, 0);
            Prop(TEXT("Cube"), Tilt.RotateVector(FVector(1500, 0, -50)), FVector(3000, 900, 100), Tilt);
        };
        AddSlide(bDown ? TEXT("Подкат под гору 12°") : TEXT("Подкат в гору 12°"), Hill, [bDown](const FSlideSeen& S, FString&) { return S.bSlid && S.Miss < 2 && (bDown ? S.Took > 1.5f && S.Path > 850 : S.Took < 1 && S.Path > 200); });
    }
    // Автомат остаётся в руках, прицел и огонь работают.
    Wait(1.5f, [this] { ClearProps(); Layout(0, 0); Place(-4000); ObolonArm(Me(), {TEXT("AK47")}, 30); });
    FSlideTry Shoots = Hold;
    Shoots.Each = [this](const FSlideSeen& S) { if (S.Took < .06f) { Count = Me()->Arsenal->GetShotCount(); Key(EKeys::RightMouseButton, true); } if (S.Took > .45f) Key(EKeys::LeftMouseButton, true); };
    AddSlide(TEXT("Подкат с автоматом: прицел и огонь"), Shoots, [this](const FSlideSeen& S, FString& Note)
    {
        const int32 Shots = Me()->Arsenal->GetShotCount() - Count;
        Note = FString::Printf(TEXT("; выстрелов %d"), Shots);
        return S.bSlid && Shots >= 3 && S.Miss < 2;
    });

    // ---- Приседа в полёте нет: C на взлёте, в верхней точке и на снижении, стоя и на бегу.
    for (const int32 Case : {0, 1, 2, 3})
    {
        static const TCHAR* Names[] = {TEXT("C на взлёте"), TEXT("C в верхней точке"), TEXT("C на снижении"), TEXT("C и пробел вместе на спринте: прыжок из подката")};
        Wait(.6f, [this] { ClearProps(); Layout(0, 0); Place(-3000); });
        Then([this] { Bad = Count = 0; bJumped = bAir = false; Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this, Case](float T)
        {
            AObolonCharacter* Man = Me();
            const bool bFalls = Man->GetCharacterMovement()->IsFalling();
            const float Z = float(Man->GetVelocity().Z);
            if (!bAir && T > .8f) { bAir = true; if (Case == 3) Key(EKeys::C, true); Tap(EKeys::SpaceBar); }
            if (!bJumped && bFalls && (Case == 0 ? Z > 150 : Case == 1 ? FMath::Abs(Z) < 60 : Z < -200)) { bJumped = true; if (Case < 3) Tap(EKeys::C); }
            Bad += bFalls && Man->bIsCrouched;
            Count += Man->Roll->IsActive();
            if (T < 2.6f) return false;
            Check(FString::Printf(TEXT("%s: в полёте не присел"), Names[Case]), bJumped && !Bad && (Case == 3 || (Count > 0 && Speed(Man) > 690)), FString::Printf(TEXT("кадров приседа в воздухе %d, кадров кувырка %d, потом %.0f см/с"), Bad, Count, Speed(Man)));
            ReleaseAll();
            return true;
        });
    }

    // ---- Двуручное оружие на подъёме
    for (const TCHAR* Id : {TEXT("AK47"), TEXT("Kar98k"), TEXT("Saiga")}) AddLongGun(Id, 193, false, true);
    AddLongGun(TEXT("AK47"), 75, true, true);
    AddLongGun(TEXT("AK47"), 110, true, true);
    AddLongGun(TEXT("Makarov"), 193, false, false);
    // Спуск, нажатый сразу после подъёма, достаёт оружие, а не теряется.
    Wait(1.6f, [this] { ClearProps(); Layout(0, 75); Place(-50); ObolonArm(Me(), {TEXT("AK47")}, 30); });
    Then([this] { bJumped = false; High = -1; Count = Me()->Arsenal->GetShotCount(); Tap(EKeys::SpaceBar); }, [this](float T)
    {
        AObolonCharacter* Man = Me();
        bJumped |= Man->Mantle->IsActive();
        if (bJumped && !Man->Mantle->IsActive() && High < 0) { High = T; Key(EKeys::LeftMouseButton, true); }
        if (T < 3.4f) return false;
        const int32 Shots = Man->Arsenal->GetShotCount() - Count;
        Check(TEXT("Огонь сразу после подъёма"), High > 0 && Shots > 2 && !Man->Arsenal->IsStowed(), FString::Printf(TEXT("выстрелов %d"), Shots));
        ReleaseAll();
        return true;
    });

    // ---- Герой в середине кадра: вбок, по диагонали, с поворотом мыши, на спринте, в подкате и на подъёме
    Wait(1, [this] { ClearProps(); Layout(0, 0); Place(-3000); ObolonArm(Me(), {TEXT("Fists")}, 0); });
    // Камеру ставят в конце кадра, а проба идёт раньше: камера прошлого кадра сравнивается с местом героя в том же прошлом кадре.
    struct FSwing { FVector Was; float Most = 0, Lag = 0, At = 0; bool bWas = false; };
    const TSharedRef<FSwing> Mid = MakeShared<FSwing>();
    static const struct { const TCHAR* Name; FKey A, B; bool bSprint; float Turn; } Moves[] = {
        {TEXT("D"), EKeys::D, EKeys::D, false, 0}, {TEXT("A на спринте"), EKeys::A, EKeys::A, true, 0}, {TEXT("W и D на спринте"), EKeys::W, EKeys::D, true, 0},
        {TEXT("W на спринте"), EKeys::W, EKeys::W, true, 0}, {TEXT("D с поворотом мыши"), EKeys::D, EKeys::D, true, 7}, {TEXT("S"), EKeys::S, EKeys::S, false, 0}};
    for (const auto& M : Moves)
    {
        Wait(.6f, [this] { Place(-3000); });
        Then([this, Mid, &M] { *Mid = FSwing(); Key(M.A, true); if (M.B != M.A) Key(M.B, true); if (M.bSprint) Key(EKeys::LeftShift, true); }, [this, Mid, &M](float T)
        {
            const AObolonCharacter* Man = Me();
            const FVector Off = Mid->Was - Man->Camera->GetComponentLocation();
            const float Now = Mid->bWas ? float(Off | Man->Camera->GetRightVector()) : 0;
            Mid->Was = Man->GetActorLocation();
            if (FMath::Abs(Now) > FMath::Abs(Mid->Most)) { Mid->Most = Now; Mid->At = T; }
            if (Mid->bWas) Mid->Lag = FMath::Max(Mid->Lag, float(Off.Size2D()));
            Mid->bWas = true;
            if (M.Turn != 0) Mouse(M.Turn * GetWorld()->GetDeltaSeconds() * 60);
            if (T > 1.1f) ReleaseAll(); // и торможение тоже
            if (T < 1.8f) return false;
            Check(FString::Printf(TEXT("Герой в середине кадра: %s"), M.Name), FMath::Abs(Mid->Most) < .5f, FString::Printf(TEXT("в сторону до %.2f см (%.2f с), до камеры по земле до %.0f см"), Mid->Most, Mid->At, Mid->Lag));
            return true;
        });
    }

    // ---- Поворот тела: в прыжке за камерой, лицом к цели после выстрела, по диагонали с прицелом, на месте в приседе
    Wait(.6f, [this] { Place(-3000); });
    Then([this] { bAir = bJumped = false; High = Low = 0; Key(EKeys::W, true); Tap(EKeys::SpaceBar); }, [this](float T)
    {
        AObolonCharacter* Man = Me();
        const bool bFalls = Man->GetCharacterMovement()->IsFalling();
        if (bFalls && !bAir) { bAir = true; StartZ = float(Man->GetActorRotation().Yaw); PeakZ = float(Man->GetViewRotation().Yaw); }
        if (bFalls && FMath::Abs(FMath::FindDeltaAngleDegrees(PeakZ, float(Man->GetViewRotation().Yaw))) < 80) Mouse(20 * GetWorld()->GetDeltaSeconds() * 60);
        if (bAir && !bFalls && !bJumped)
        {
            bJumped = true;
            High = FMath::FindDeltaAngleDegrees(StartZ, float(Man->GetActorRotation().Yaw));
            Low = Man->GetLookOffset();
        }
        if (T < 1.5f) return false;
        Check(TEXT("В прыжке тело поворачивается за камерой"), bJumped && High > 60 && FMath::Abs(Low) < 20 && FMath::Abs(Man->GetLookOffset()) < 1, FString::Printf(TEXT("к касанию повернулось на %.0f°, до взгляда осталось %.0f°"), High, Low));
        ReleaseAll();
        return true;
    });
    Wait(1.5f, [this] { Place(-3000); ObolonArm(Me(), {TEXT("Makarov")}, 8); });
    Then([this] { Bad = 0; High = -1; Low = 0; Key(EKeys::D, true); }, [this](float T)
    {
        AObolonCharacter* Man = Me();
        if (High < 0 && T > .8f) { High = T; Count = Man->Arsenal->GetShotCount(); Tap(EKeys::LeftMouseButton); }
        if (High > 0 && T > High + .5f && T < High + 1.1f) Bad += FMath::Abs(Man->GetLookOffset()) > 3;
        if (High > 0 && T < High + 1.1f) Low = Man->GetLookOffset();
        if (T < 3.4f) return false;
        const float Off = Man->GetLookOffset();
        Check(TEXT("После выстрела на бегу вбок лицом к цели, потом снова по ходу"), Man->Arsenal->GetShotCount() == Count + 1 && !Bad && FMath::Abs(FMath::Abs(Off) - 90) < 3, FString::Printf(TEXT("кадров мимо цели %d, через секунду %.1f°, под конец %.0f°"), Bad, Low, Off));
        ReleaseAll();
        return true;
    });
    Wait(.8f, [this] { Place(-3000); });
    Then([this] { High = 0; Key(EKeys::RightMouseButton, true); Key(EKeys::W, true); Key(EKeys::D, true); }, [this](float T)
    {
        AObolonCharacter* Man = Me();
        if (T > .7f) High = FMath::Max(High, FMath::Abs(Man->GetLookOffset()));
        if (T < 1.8f) return false;
        const float Way = FMath::FindDeltaAngleDegrees(float(Man->GetViewRotation().Yaw), float(Man->GetVelocity().Rotation().Yaw));
        Check(TEXT("По диагонали с прицелом: лицом к цели"), Man->Arsenal->IsAiming() && High < 1 && FMath::Abs(Way - 45) < 2 && Man->GetFigure()->GetMiss() < 1.5f, FString::Printf(TEXT("тело от взгляда до %.1f°, идёт под %.0f°, %.0f см/с"), High, Way, Speed(Man)));
        ReleaseAll();
        return true;
    });
    // В приседе на месте: тело идёт за прицелом, а стопы по очереди переступают и встают под таз.
    Wait(1, [this] { Place(-3000); Key(EKeys::C, true); Key(EKeys::RightMouseButton, true); });
    Then([this] { Bad = Count = Tries = 0; High = Low = 0; StartZ = float(Me()->GetActorRotation().Yaw); }, [this](float T)
    {
        AObolonCharacter* Man = Me();
        const FObolonWalk& W = Man->GetWalk();
        const float Turned = FMath::Abs(FMath::FindDeltaAngleDegrees(StartZ, float(Man->GetActorRotation().Yaw)));
        if (T < 3 && Turned < 120) Mouse(6 * GetWorld()->GetDeltaSeconds() * 60);
        const bool bDown[] = {W.IsFootDown(0), W.IsFootDown(1)};
        Bad += !bDown[0] && !bDown[1];
        Count += !bDown[0];
        Tries += !bDown[1];
        for (int32 S = 0; S < 2; ++S) High = FMath::Max(High, float(FVector::Dist2D(W.GetFoot(S), Man->GetActorLocation())));
        if (T < 4) return false;
        const FVector Right = Man->GetActorRightVector();
        const float Wide = float((W.GetFoot(1) - W.GetFoot(0)) | Right);
        Check(TEXT("Поворот на месте в приседе: стопы переступают"), Turned > 115 && !Bad && Count > 0 && Tries > 0 && bDown[0] && bDown[1] && Wide > 8 && High < 60 && Man->bIsCrouched && Man->GetFigure()->GetMiss() < 1.5f,
            FString::Printf(TEXT("повернулся на %.0f°, кадров переноса левой %d, правой %d, обеих сразу %d; стопы от оси до %.0f см, в конце правая правее левой на %.0f см"), Turned, Count, Tries, Bad, High, Wide));
        ReleaseAll();
        return true;
    });
}
