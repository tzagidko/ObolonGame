#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonMantle.h"
#include "ObolonMount.h"
#include "ObolonRoll.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/**
 * Связки пешего героя (Tools\MeasureJump.ps1 -Mantle): подъёмы трёх высот с места, с хода и из полёта, прыжок по раннему нажатию,
 * кувырок и его выходы, полная цепочка действий. Где залезть нельзя, пробел остаётся прыжком, а после прерывания управление свободно.
 */
namespace ObolonProbeMantle
{
    constexpr float Pad = 5000; // верх площадки, как в ObolonProbe.cpp; край стены — X = 0
    const TCHAR* Kinds[] = {TEXT("не полез"), TEXT("одной рукой"), TEXT("двумя руками"), TEXT("подтянулся"), TEXT("прыгнул и подтянулся")};
}
using namespace ObolonProbeMantle;
using namespace ObolonProbe;

FVector ObolonProbe::Bone(const AObolonCharacter* Man, int32 K) { return Man->GetFigure()->GetBody()->GetSocketLocation(FObolonRiderRig::NameOf(K)); }
FVector ObolonProbe::Feet(const AObolonCharacter* Man) { return Man->GetActorLocation() - FVector(0, 0, Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
bool ObolonProbe::IsFree(const AObolonCharacter* Man)
{
    const UCharacterMovementComponent* M = Man->GetCharacterMovement();
    return !Man->IsActing() && !Man->Arsenal->IsBlocked() && M->MovementMode != MOVE_None && FMath::IsNearlyEqual(M->MaxWalkSpeedCrouched, Man->CrouchSpeed, 60.f) && M->MaxAcceleration == 2800;
}

AStaticMeshActor* AObolonProbe::Prop(const TCHAR* Shape, const FVector& At, const FVector& Size, const FRotator& Turn)
{
    AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(At.X, At.Y, Pad + At.Z), Turn);
    A->SetMobility(EComponentMobility::Movable);
    A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
    A->SetActorScale3D(Size / 100);
    Walls.Add(A);
    return A;
}

void AObolonProbe::ClearProps()
{
    for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
    Walls.Reset();
}

void AObolonProbe::AddMantle(const FString& Name, float Rise, float X, int32 Pace, int32 Kind, TFunction<void()> Ready)
{
    struct FSeen { FVector Was[4]; float Miss = 0, Hand = 0, HandAt = 0, Body = 0, BodyAt = 0, Under = 1e6, Took = 0, View = 0, Left = -1, Slow = 1e6, Back = -1, Fore = 0; int32 Kind = 0; bool bWas = false, bPressed = false, bHeld[2] = {false, false}; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    Wait(.5f, [this, Rise, X, Ready] { ClearProps(); Layout(0, Ready ? 0 : Rise); Place(X); if (Ready) Ready(); });
    Then([this, See, Pace] { *See = FSeen(); See->View = float(Me()->GetViewRotation().Yaw); if (Pace) Key(EKeys::W, true); if (Pace > 1) Key(EKeys::LeftShift, true); }, [this, See, Name, Rise, Pace, Kind](float T)
    {
        AObolonCharacter* Man = Me();
        const UObolonMantleComponent* M = Man->Mantle;
        const float Dt = GetWorld()->GetDeltaSeconds(), Speed = float(Man->GetVelocity().Size2D());
        if (!See->bPressed && (!Pace || Man->GetActorLocation().X > (Pace > 1 ? -130 : -105))) { See->bPressed = true; Tap(EKeys::SpaceBar); }
        if (M->IsActive())
        {
            See->Kind = int32(M->GetKind());
            See->Took += Dt;
            // Проба идёт раньше фигуры: кости — с прошлого кадра, поэтому только там, где руки уже на месте.
            // В висе — с первого же кадра: на руках всё тело.
            for (int32 S = 0; S < 2; ++S)
            {
                const bool bHolds = M->GetHold(S) >= 1;
                if (bHolds && (M->GetTime() > .62f || See->Kind == 4 && See->bHeld[S])) See->Miss = FMath::Max(See->Miss, float(FVector::Dist(Bone(Man, FObolonRiderRig::Hand + S * FObolonRiderRig::Side), M->GetWrist(S))));
                See->bHeld[S] = bHolds;
            }
        }
        else if (See->Kind)
        {
            if (See->Left < 0) See->Left = T;
            if (T < See->Left + .5f) See->Slow = FMath::Min(See->Slow, Speed);
            if (See->Back < 0 && Speed > 400) See->Back = T - See->Left;
        }
        if (See->Kind)
        {
            const int32 Look[] = {FObolonRiderRig::Pelvis, FObolonRiderRig::Head, FObolonRiderRig::Hand, FObolonRiderRig::HandR};
            for (int32 I = 0; I < 4; ++I)
            {
                const FVector Now = Bone(Man, Look[I]);
                const float V = float(FVector::Dist(Now, See->Was[I])) / Dt, At = M->IsActive() ? M->GetTime() : 9;
                if (See->bWas && I < 2 && V > See->Body) { See->Body = V; See->BodyAt = At; }
                if (See->bWas && I > 1 && V > See->Hand) { See->Hand = V; See->HandAt = At; }
                if (static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("HandsTrace")); bTrace && I > 1) UE_LOG(LogTemp, Display, TEXT("ObolonClimbHand %s | %s клип %.3f, %.0f см/с, от тела %s, убирает %d, в руке %s"),
                    *Name, I > 2 ? TEXT("правая") : TEXT("левая"), At, V, *Man->GetActorRotation().UnrotateVector(Now - Feet(Man)).ToCompactString(), Man->Arsenal->IsStowing(), *GetNameSafe(Man->Arsenal->GetHandWeapon()));
                See->Was[I] = Now;
            }
            See->bWas = true;
            if (See->Left >= 0) for (const int32 F : {FObolonRiderRig::Foot, FObolonRiderRig::FootR}) if (const FVector At = Bone(Man, F); At.X > 4) See->Under = FMath::Min(See->Under, float(At.Z - Pad - Rise)); // за краем стопа ещё поднимается
        }
        if (T < (Pace ? 4.4f : 3)) return false;
        const FVector At = Feet(Man);
        const float View = FMath::Abs(FMath::FindDeltaAngleDegrees(See->View, float(Man->GetViewRotation().Yaw)));
        const bool bUp = FMath::Abs(At.Z - Pad - Rise) < 7 && At.X > 3 && Man->GetCharacterMovement()->IsMovingOnGround() && !Man->bIsCrouched;
        // На ходу: до бега не дольше полусекунды, и герой ни разу не встал.
        const bool bFlows = !Pace || (See->Slow > 150 && See->Back >= 0 && See->Back < .5f && Speed > 440);
        Check(Name, See->Kind == Kind && bUp && bFlows && See->Miss < 2 && See->Hand < 1900 && See->Body < 850 && See->Under > 5 && View < .5f && Man->GetFigure()->GetMiss() < 1.5f && IsFree(Man),
            FString::Printf(TEXT("%s, %.2f с, встал на %.0f см за краем и %.1f см над ним; запястья мимо края до %.1f см, кисть до %.0f см/с (клип %.2f с), таз и голова до %.0f (%.2f с), щиколотка не ниже %.1f см, взгляд ушёл на %.1f°; после: не медленнее %.0f см/с, бежит через %.2f с"),
                Kinds[See->Kind], See->Took, At.X, At.Z - Pad - Rise, See->Miss, See->Hand, See->HandAt, See->Body, See->BodyAt, See->Under, View, See->Slow, See->Back));
        ReleaseAll();
        return true;
    });
}

void AObolonProbe::AddNoMantle(const FString& Name, float Rise, bool bRun, TFunction<void()> Ready)
{
    Wait(.5f, [this, Rise, Ready, bRun] { ClearProps(); Layout(0, Ready ? 0 : Rise); Place(bRun ? -700 : -50); if (Ready) Ready(); });
    Then([this, bRun] { bAir = bJumped = false; Bad = 0; if (bRun) Key(EKeys::W, true); }, [this, Name, Rise, bRun](float T)
    {
        AObolonCharacter* Man = Me();
        // С бега — прыжок пораньше: в полёте герой тоже не должен зацепиться.
        if (!bJumped && (!bRun || Man->GetActorLocation().X > -190)) { bJumped = true; Tap(EKeys::SpaceBar); StartZ = T; }
        bAir |= Man->GetCharacterMovement()->IsFalling();
        Bad += Man->Mantle->IsActive();
        if (!bJumped || T < StartZ + 1.5f) return false;
        const FVector At = Feet(Man);
        Check(Name, bAir && !Bad && Man->GetCharacterMovement()->IsMovingOnGround() && At.X < 0 && At.Z < Pad + 5 && IsFree(Man),
            FString::Printf(TEXT("прыжок: %d, кадров подъёма %d, стоит в %.0f см от стены; причина: %s"), bAir, Bad, -At.X, Man->Mantle->GetRefusal()));
        ReleaseAll();
        return true;
    });
}

void AObolonProbe::AddCatch(const FString& Name, float Gap, float Rise, int32 Kind)
{
    struct FSeen { float Miss = 0, Slow = 1e6, Left = -1, Height = 0, Body = 0; int32 Kind = 0; FVector Was; bool bWas = false; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    Wait(.5f, [this, Gap, Rise] { ClearProps(); Layout(Gap, Rise); Place(-600); });
    Then([this, See] { *See = FSeen(); bJumped = false; Key(EKeys::W, true); }, [this, See, Name, Gap, Rise, Kind](float T)
    {
        AObolonCharacter* Man = Me();
        const UObolonMantleComponent* M = Man->Mantle;
        if (!bJumped && Man->GetActorLocation().X > -15) { bJumped = true; Tap(EKeys::SpaceBar); }
        const FVector Now = Bone(Man, FObolonRiderRig::Pelvis);
        if (M->IsActive())
        {
            if (!See->Kind) See->Height = Pad + Rise - float(Feet(Man).Z);
            See->Kind = int32(M->GetKind());
            for (int32 S = 0; S < 2; ++S) if (M->GetHold(S) >= 1 && M->GetTime() > .62f) See->Miss = FMath::Max(See->Miss, float(FVector::Dist(Bone(Man, FObolonRiderRig::Hand + S * FObolonRiderRig::Side), M->GetWrist(S))));
            if (See->bWas) See->Body = FMath::Max(See->Body, float(FVector::Dist(Now, See->Was)) / GetWorld()->GetDeltaSeconds());
        }
        else if (See->Kind)
        {
            if (See->Left < 0) See->Left = T;
            if (T < See->Left + .5f) See->Slow = FMath::Min(See->Slow, float(Man->GetVelocity().Size2D()));
        }
        See->Was = Now;
        See->bWas = true;
        const FVector At = Feet(Man);
        if (T < 4 && At.Z > Pad - 300) return false;
        const bool bUp = At.X > Gap && FMath::Abs(At.Z - Pad - Rise) < 4 && IsFree(Man);
        Check(Name, See->Kind == Kind && (Kind || Rise < 100 ? bUp : At.Z < Pad) && (!Kind || (See->Slow > 150 && See->Miss < 2 && See->Body < 850)),
            FString::Printf(TEXT("%s, край был в %.0f см над подошвами; запястья мимо края до %.1f см, таз до %.0f см/с, после не медленнее %.0f см/с"), Kinds[See->Kind], See->Height, See->Miss, See->Body, See->Slow));
        ReleaseAll();
        return true;
    });
}

void AObolonProbe::AddRoll(const FString& Name, int32 Exit, bool bWant, TFunction<void()> Ready, TFunction<bool(FString&)> After)
{
    struct FSeen { FVector From, Was, Way; float Slow = 1e6, Took = 0, Low = 1e6, Off = 0, Body = 0, End = -1, Kept = 1e6; bool bRolled = false, bAsked = false, bWas = false; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    Wait(.5f, [this, Ready] { ClearProps(); Layout(0, 0); Place(-2500); if (Ready) Ready(); });
    Then([this, See] { *See = FSeen(); bJumped = false; Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this, See, Name, Exit, bWant, After](float T)
    {
        AObolonCharacter* Man = Me();
        const float Dt = GetWorld()->GetDeltaSeconds();
        if (!bJumped && Man->GetActorLocation().X > -1700) { bJumped = true; StartZ = T; Tap(EKeys::SpaceBar); }
        if (bJumped && !See->bAsked && Man->GetVelocity().Z < -200) { See->bAsked = true; if (Exit == 2) Key(EKeys::C, true); else Tap(EKeys::C); }
        if (Man->Roll->IsActive())
        {
            if (!See->bRolled) { See->bRolled = true; See->From = Man->GetActorLocation(); See->Way = Man->Roll->GetWay(); if (!Exit) { Key(EKeys::W, false); Key(EKeys::LeftShift, false); } }
            See->Took += Dt;
            if (See->Took > .1f) See->Slow = FMath::Min(See->Slow, float(Man->GetVelocity().Size2D()));
            See->Off = FMath::Max(See->Off, float(FMath::Abs((Man->GetActorLocation() - See->From) | FVector(-See->Way.Y, See->Way.X, 0))));
        }
        else if (See->bRolled && See->End < 0) See->End = T;
        if (See->End >= 0 && T < See->End + .5f) See->Kept = FMath::Min(See->Kept, float(Man->GetVelocity().Size2D()));
        if (See->bRolled)
        {
            const FVector Now = Bone(Man, FObolonRiderRig::Pelvis);
            if (See->bWas) See->Body = FMath::Max(See->Body, float(FVector::Dist(Now, See->Was)) / Dt);
            See->Was = Now;
            See->bWas = true;
            for (const int32 K : {FObolonRiderRig::Pelvis, FObolonRiderRig::Head, FObolonRiderRig::Hand, FObolonRiderRig::HandR, FObolonRiderRig::LowerArm, FObolonRiderRig::Foot, FObolonRiderRig::FootR}) See->Low = FMath::Min(See->Low, float(Bone(Man, K).Z - Feet(Man).Z));
        }
        if (!bJumped || T < StartZ + 3) return false;
        FString Note;
        bool bOk = See->bRolled == bWant;
        if (After) bOk &= After(Note);
        else if (bWant)
        {
            const float Speed = float(Man->GetVelocity().Size2D());
            bOk &= See->Took > .7f && See->Took < 1.1f && See->Slow > 380 && See->Off < 5 && See->Low > 0 && See->Body < 1100
                && (Exit == 1 ? Speed > 680 && See->Kept > 430 && !Man->bIsCrouched && IsFree(Man) : Exit == 2 ? Man->bIsCrouched && FMath::Abs(Speed - Man->CrouchSpeed) < 5 && !Man->IsActing() : Speed < 1 && !Man->bIsCrouched && IsFree(Man));
        }
        else bOk &= IsFree(Man);
        Check(Name, bOk, FString::Printf(TEXT("%s: %.2f с, не медленнее %.0f см/с, в сторону %.1f см, ниже всего кость в %.1f см над землёй, таз до %.0f см/с; полсекунды после не медленнее %.0f; %s%s"),
            See->bRolled ? TEXT("кувыркнулся") : TEXT("без кувырка"), See->Took, See->Slow, See->Off, See->Low, See->Body, See->Kept, Man->Roll->GetRefusal(), *Note));
        ReleaseAll();
        return true;
    });
}

// Спринт — подъём — прыжок — захват в полёте — бег — прыжок вниз — кувырок — спринт. W и Shift держатся всё время.
void AObolonProbe::AddChain()
{
    struct FSeen { TArray<int32> Did; int32 Next = 0, Jumps = 0; float Still = 0, Longest = 0, Last = 0; bool bWas = false, bAir = false; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    Wait(.6f, [this]
    {
        ClearProps();
        Layout(0, 0);
        Place(-1200);
        Prop(TEXT("Cube"), FVector(250, 0, 45), FVector(500, 700, 90));
        Prop(TEXT("Cube"), FVector(1100, 0, 125), FVector(600, 700, 250));
    });
    Then([this, See] { *See = FSeen(); Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this, See](float T)
    {
        AObolonCharacter* Man = Me();
        const float X = float(Man->GetActorLocation().X), Speed = float(Man->GetVelocity().Size2D());
        static const struct { float At; bool bLow; } Marks[] = {{-140, false}, {460, false}, {1360, false}, {1850, true}};
        if (See->Next < 4 && X > Marks[See->Next].At && (See->Next < 3 || Man->GetVelocity().Z < -200)) { Tap(Marks[See->Next].bLow ? EKeys::C : EKeys::SpaceBar); ++See->Next; }
        const int32 Does = Man->Mantle->IsActive() ? int32(Man->Mantle->GetKind()) : Man->Roll->IsActive() ? 9 : 0;
        if (Does && !See->bWas) See->Did.Add(Does);
        See->bWas = Does != 0;
        // Замер: сколько герой подряд почти стоит вне подъёма, пока игрок держит вперёд.
        See->Still = T > .5f && !Does && Speed < 150 ? See->Still + GetWorld()->GetDeltaSeconds() : 0;
        See->Longest = FMath::Max(See->Longest, See->Still);
        const bool bFalls = Man->GetCharacterMovement()->IsFalling();
        See->Jumps += bFalls && !See->bAir;
        See->bAir = bFalls;
        if (X < 3600 && T < 12) return false;
        FString Did;
        for (const int32 D : See->Did) Did += FString(D == 9 ? TEXT("кувырок") : Kinds[D]) + TEXT(", ");
        Check(TEXT("Полная связка"), See->Did.Num() == 3 && See->Did[0] == 1 && See->Did[1] > 0 && See->Did[1] < 9 && See->Did[2] == 9 && See->Longest < .05f && See->Jumps == 2 && Speed > 690 && T < 9 && IsFree(Man),
            FString::Printf(TEXT("%sпрыжков %d; %.2f с на 48 м, стоял до %.2f с, в конце %.0f см/с"), *Did, See->Jumps, T, See->Longest, Speed));
        ReleaseAll();
        ClearProps();
        return true;
    });
}

void AObolonProbe::AddMantleChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("MantleProbe_%d.txt"), Fps);
    Wait(1, [this] { Dummy->SetActorLocation(FVector(-600, 1500, Pad)); });
    // Высоты с места и с хода.
    for (const auto& H : {TPair<float, int32>(60, 1), {90, 1}, {110, 2}, {130, 3}, {160, 3}, {193, 3}, {215, 4}, {230, 4}, {240, 4}}) AddMantle(FString::Printf(TEXT("Край %.0f см, стоя вплотную"), H.Key), H.Key, -50, 0, H.Value);
    for (const auto& H : {TPair<float, int32>(75, 1), {110, 2}, {193, 3}, {230, 4}}) for (const int32 Pace : {1, 2})
        AddMantle(FString::Printf(TEXT("Край %.0f см, %s"), H.Key, Pace > 1 ? TEXT("со спринта") : TEXT("с бега")), H.Key, -900, Pace, H.Value);
    AddMantle(TEXT("Край 193 см, стоя в 70 см"), 193, -75, 0, 3);
    // Выше герой лез с автоматом. С пустыми руками опираются и правая, и левая сразу.
    Wait(1.5f, [this] { ObolonArm(Me(), {TEXT("Fists")}, 0); });
    AddMantle(TEXT("Пустые руки: край 60 см, стоя вплотную"), 60, -50, 0, 1);
    AddMantle(TEXT("Пустые руки: край 75 см, со спринта"), 75, -900, 2, 1);
    AddMantle(TEXT("Пустые руки: край 110 см, с бега"), 110, -900, 1, 2);
    AddMantle(TEXT("Пустые руки: край 193 см, с бега"), 193, -900, 1, 3);
    AddMantle(TEXT("Пустые руки: край 240 см, стоя вплотную"), 240, -50, 0, 4);
    Wait(1.5f, [this] { ObolonArm(Me(), {TEXT("AK47")}, 30); });
    AddMantle(TEXT("Край 90 см, под углом 35°"), 90, -50, 0, 1, [this]
    {
        Layout(0, 90);
        PC->SetControlRotation(FRotator(0, 35, 0));
        Me()->FaceRotation(FRotator(0, 35, 0));
        Me()->ResetView();
    });
    // Форма опоры: круглая тумба, плита на столбе, неровный камень.
    AddMantle(TEXT("Круглая тумба 120 см"), 120, -50, 0, 2, [this] { Prop(TEXT("Cylinder"), FVector(65, 0, 60), FVector(130, 130, 120)); });
    AddMantle(TEXT("Капитель 170 см"), 170, -50, 0, 3, [this] { Prop(TEXT("Cylinder"), FVector(60, 0, 75), FVector(70, 70, 150)); Prop(TEXT("Cube"), FVector(60, 0, 160), FVector(120, 120, 20)); });
    AddMantle(TEXT("Камень 88 см, повёрнут и наклонён"), 88, -75, 0, 1, [this] { Prop(TEXT("Cube"), FVector(75, 0, 45), FVector(150, 170, 90), FRotator(-4, 24, 3)); });
    // Захват в полёте. Выше 245 см от места прыжка не достать никак.
    AddCatch(TEXT("В полёте: край 130 см"), 240, 130, 1);
    AddCatch(TEXT("В полёте: край 160 см"), 240, 160, 1);
    AddCatch(TEXT("В полёте: край 210 см"), 240, 210, 2);
    AddCatch(TEXT("В полёте на снижении: край 190 см"), 400, 190, 3);
    AddCatch(TEXT("В полёте: край 240 см"), 240, 240, 3);
    AddCatch(TEXT("В полёте: край 250 см не достать"), 240, 250, 0);
    AddCatch(TEXT("В полёте: край 30 см перелетает"), 240, 30, 0);
    // Отказы: стоя и с бега.
    for (const bool bRun : {false, true})
    {
        const TCHAR* How = bRun ? TEXT(", с бега") : TEXT("");
        AddNoMantle(FString::Printf(TEXT("Край 250 см%s"), How), 250, bRun);
        AddNoMantle(FString::Printf(TEXT("Забор 205 см толщиной 6 см%s"), How), 0, bRun, [this] { Prop(TEXT("Cube"), FVector(3, 0, 102.5), FVector(6, 900, 205)); });
        AddNoMantle(FString::Printf(TEXT("Низкий потолок над краем%s"), How), 0, bRun, [this] { Layout(0, 193); Prop(TEXT("Cube"), FVector(110, 0, 193 + 150), FVector(200, 900, 20)); });
        AddNoMantle(FString::Printf(TEXT("Наверху занято%s"), How), 0, bRun, [this] { Layout(0, 193); Prop(TEXT("Cube"), FVector(60, 0, 193 + 60), FVector(80, 900, 120)); });
        AddNoMantle(FString::Printf(TEXT("Метка NoClimb%s"), How), 0, bRun, [this] { Prop(TEXT("Cube"), FVector(100, 0, 80), FVector(200, 900, 160))->Tags.Add(TEXT("NoClimb")); });
    }
    // Прерывания: опора исчезла, место наверху заняли, героя перенесли.
    for (const int32 Case : {0, 1, 2})
    {
        static const TCHAR* Names[] = {TEXT("Опора исчезла посреди подъёма"), TEXT("Место наверху заняли посреди подъёма"), TEXT("Перенос посреди подъёма")};
        Wait(.5f, [this] { ClearProps(); Layout(0, 0); Place(-50); Prop(TEXT("Cube"), FVector(200, 0, 95), FVector(400, 900, 190)); });
        Then([this] { Bad = 0; bJumped = false; Tap(EKeys::SpaceBar); }, [this, Case](float T)
        {
            AObolonCharacter* Man = Me();
            if (!bJumped && Man->Mantle->IsActive() && Man->Mantle->GetTime() > .7f)
            {
                bJumped = true;
                if (Case == 0) ClearProps();
                else if (Case == 1) Prop(TEXT("Cube"), FVector(100, 0, 190 + 60), FVector(200, 900, 100));
                else Place(-3000);
            }
            if (T < 2) return false;
            const FVector At = Feet(Man);
            Check(Names[Case], bJumped && Man->GetCharacterMovement()->IsMovingOnGround() && At.Z < Pad + 5 && IsFree(Man) && (Case != 2 || FMath::Abs(At.X + 3000) < 1), FString::Printf(TEXT("лез: %d, теперь X %.0f см, %.0f см над землёй; %s"), bJumped, At.X, At.Z - Pad, Man->Mantle->GetRefusal()));
            return true;
        });
    }
    // Прыжок, нажатый чуть раньше касания, — один раз; нажатый рано или удержанный — не повторяется.
    for (const int32 Case : {0, 1, 2})
    {
        static const TCHAR* Names[] = {TEXT("Прыжок за 0,1 с до касания: второй сразу"), TEXT("Прыжок в верхней точке: второго нет"), TEXT("Пробел удержан: прыжок один")};
        Wait(.5f, [this] { ClearProps(); Layout(0, 0); Place(-2500); });
        Then([this] { Count = 0; Tries = Me()->GetBuffered(); bAir = bJumped = false; AirTime = 0; Low = 1e6; Key(EKeys::W, true); }, [this, Case](float T)
        {
            AObolonCharacter* Man = Me();
            const bool bFalls = Man->GetCharacterMovement()->IsFalling();
            if (T > .6f && Count == 0 && !bFalls && !Held.Contains(EKeys::SpaceBar)) { if (Case == 2) Key(EKeys::SpaceBar, true); else Tap(EKeys::SpaceBar); }
            if (bFalls && !bAir) ++Count;
            if (!bFalls && bAir && Count == 1) AirTime = T;
            if (bFalls && Count == 1 && !bJumped && (Case == 0 ? Man->GetVelocity().Z < 0 && Feet(Man).Z - Pad < 45 : Case == 1 && Man->GetVelocity().Z < 0)) { bJumped = true; Tap(EKeys::SpaceBar); }
            if (T > .7f) Low = FMath::Min(Low, float(Man->GetVelocity().Size2D()));
            bAir = bFalls;
            if (T < 3.4f) return false;
            Check(Names[Case], Count == (Case ? 1 : 2) && Man->GetBuffered() - Tries == (Case ? 0 : 1) && Low > 430 && IsFree(Man), FString::Printf(TEXT("прыжков %d, из них по раннему нажатию %d; не медленнее %.0f см/с"), Count, Man->GetBuffered() - Tries, Low));
            ReleaseAll();
            return true;
        });
    }
    // Кувырок и его выходы.
    AddRoll(TEXT("Кувырок, дальше спринт"), 1, true);
    AddRoll(TEXT("Кувырок, дальше присед"), 2, true);
    AddRoll(TEXT("Кувырок, всё отпущено"), 0, true);
    AddRoll(TEXT("Кувырок: сразу впереди стена"), 1, false, [this] { Prop(TEXT("Cube"), FVector(-1000, 0, 150), FVector(100, 900, 300)); }, nullptr);
    AddRoll(TEXT("Кувырок: стена на середине пути"), 1, true, [this] { Prop(TEXT("Cube"), FVector(-750, 0, 150), FVector(100, 900, 300)); }, [this](FString& Note)
    {
        Note = FString::Printf(TEXT(", X %.0f"), Me()->GetActorLocation().X);
        return Me()->GetActorLocation().X < -800 && IsFree(Me()) && !Me()->bIsCrouched;
    });
    AddRoll(TEXT("Кувырок под низкий потолок: остался в приседе"), 0, true, [this] { Prop(TEXT("Cube"), FVector(-250, 0, 165), FVector(1400, 900, 80)); }, [this](FString& Note)
    {
        Note = FString::Printf(TEXT(", X %.0f"), Me()->GetActorLocation().X);
        return Me()->bIsCrouched && !Me()->IsActing() && Me()->GetActorLocation().X > -950;
    });
    AddRoll(TEXT("Кувырок с края: дальше полёт"), 1, true, [this] { Layout(-850, -400); Place(-2500); BlockA->SetActorLocation(BlockA->GetActorLocation() - FVector(850, 0, 0)); }, [this](FString& Note)
    {
        Note = FString::Printf(TEXT(", ниже на %.0f см"), Pad - Feet(Me()).Z);
        return FMath::Abs(Feet(Me()).Z - Pad + 400) < 5 && IsFree(Me()) && !Me()->bIsCrouched;
    });
    // C в любой миг прыжка — просьба о кувырке, приседа в полёте нет. Пробел важнее C.
    Wait(.5f, [this] { ClearProps(); Layout(0, 0); Place(-2500); });
    Then([this] { Bad = Count = 0; bJumped = false; Tap(EKeys::SpaceBar); }, [this](float T)
    {
        if (!bJumped && Me()->GetVelocity().Z > 100) { bJumped = true; Tap(EKeys::C); }
        Count += Me()->Roll->IsActive();
        Bad += Me()->GetCharacterMovement()->IsFalling() && Me()->bIsCrouched;
        if (T < 2.4f) return false;
        Check(TEXT("C на взлёте с места: кувырок, в полёте не присел"), bJumped && !Bad && Count > 0 && IsFree(Me()), FString::Printf(TEXT("кадров кувырка %d, приседа в воздухе %d"), Count, Bad));
        ReleaseAll();
        return true;
    });
    Wait(.6f, [this] { Place(-2500); });
    Then([this] { Bad = 0; bJumped = false; Tries = Me()->GetBuffered(); Key(EKeys::W, true); Tap(EKeys::SpaceBar); }, [this](float T)
    {
        if (!bJumped && Me()->GetVelocity().Z < -100 && Feet(Me()).Z - Pad < 45) { bJumped = true; Tap(EKeys::C); Tap(EKeys::SpaceBar); }
        Bad += Me()->Roll->IsActive();
        if (T < 2.4f) return false;
        Check(TEXT("Пробел и C вместе: прыжок, а не кувырок"), bJumped && !Bad && Me()->GetBuffered() - Tries == 1 && IsFree(Me()), FString::Printf(TEXT("кадров кувырка %d, прыжков по раннему нажатию %d"), Bad, Me()->GetBuffered() - Tries));
        ReleaseAll();
        return true;
    });
    // Прыжок, нажатый под конец подъёма, выполняется сразу после него.
    Wait(.5f, [this] { ClearProps(); Layout(0, 75); Place(-700); });
    Then([this] { Bad = 0; bJumped = bAir = false; Tries = Me()->GetBuffered(); Key(EKeys::W, true); }, [this](float T)
    {
        AObolonCharacter* Man = Me();
        if (!bAir && Man->GetActorLocation().X > -105) { bAir = true; Tap(EKeys::SpaceBar); }
        if (!bJumped && Man->Mantle->IsActive() && Man->Mantle->GetTime() > .8f) { bJumped = true; Tap(EKeys::SpaceBar); }
        Bad += bJumped && !Man->IsActing() && Man->GetCharacterMovement()->IsFalling();
        if (T < 3.4f) return false;
        Check(TEXT("Пробел под конец подъёма: сразу прыжок"), bJumped && Bad > 0 && Man->GetBuffered() - Tries == 1 && IsFree(Man), FString::Printf(TEXT("кадров в воздухе %d, прыжков по раннему нажатию %d"), Bad, Man->GetBuffered() - Tries));
        ReleaseAll();
        return true;
    });
    // Шаг, бег и спринт переходят друг в друга, направление спринта любое.
    Wait(.5f, [this] { ClearProps(); Layout(0, 0); Place(-3500); });
    Then([this] { Key(EKeys::LeftAlt, true); Key(EKeys::W, true); }, [this](float T)
    {
        if (T < 1) return false;
        Low = float(Me()->GetVelocity().Size2D());
        Key(EKeys::LeftAlt, false);
        Key(EKeys::LeftShift, true);
        Key(EKeys::W, false);
        Key(EKeys::D, true);
        return true;
    });
    Then([] {}, [this](float T)
    {
        if (T < 1) return false;
        const float Speed = float(Me()->GetVelocity().Size2D()), Off = FMath::Abs(FMath::FindDeltaAngleDegrees(float(Me()->GetVelocity().Rotation().Yaw), float(Me()->GetActorRotation().Yaw)));
        Check(TEXT("Шаг с Alt, потом спринт вбок лицом по ходу"), FMath::Abs(Low - Me()->StrollSpeed) < 5 && Speed > 690 && Off < 2, FString::Printf(TEXT("шаг %.0f см/с, спринт %.0f см/с, лицо от хода на %.1f°"), Low, Speed, Off));
        ReleaseAll();
        return true;
    });
    // Спрыгнул с края: обе стопы сразу на той земле, на которую приземлился, а не на высоте прежнего шага.
    for (const int32 Pace : {0, 1, 2}) for (const float Drop : {50.f, 65.f, 90.f, 130.f, 220.f, 400.f})
    {
        struct FSeen { float Down = -1, High = 0, Low = 1e6, Knee = 1e6, Ends[2] = {0, 0}; };
        const TSharedRef<FSeen> See = MakeShared<FSeen>();
        static const TCHAR* Paces[] = {TEXT("шагом"), TEXT("с бега"), TEXT("с бега и встал")};
        Wait(.5f, [this, Drop, Pace] { ClearProps(); Layout(0, -Drop); Place(Pace ? -420 : -200); });
        Then([this, See, Pace] { *See = FSeen(); bAir = false; Key(EKeys::LeftAlt, !Pace); Key(EKeys::W, true); }, [this, See, Drop, Pace](float T)
        {
            AObolonCharacter* Man = Me();
            const bool bFalls = Man->GetCharacterMovement()->IsFalling();
            if (bFalls && !bAir) { bAir = true; if (Pace == 2) Key(EKeys::W, false); }
            if (bAir && !bFalls && See->Down < 0) See->Down = T;
            // Кости — с прошлого кадра: первый кадр на земле ещё показывает полёт.
            if (See->Down >= 0 && T > See->Down + .02f) for (int32 S = 0; S < 2; ++S)
            {
                const float Ankle = See->Ends[S] = float(Bone(Man, FObolonRiderRig::Foot + S * FObolonRiderRig::Side).Z) - Pad + Drop;
                if (Man->GetWalk().IsFootDown(S)) See->High = FMath::Max(See->High, Ankle);
                See->Low = FMath::Min(See->Low, Ankle);
                See->Knee = FMath::Min(See->Knee, float(Bone(Man, FObolonRiderRig::Calf + S * FObolonRiderRig::Side).Z) - Pad + Drop);
            }
            if (T < (See->Down < 0 ? 4 : See->Down + 1.3f)) return false;
            const bool bStands = Pace != 2 || FMath::Abs(See->Ends[0] - 10.6f) < 2 && FMath::Abs(See->Ends[1] - 10.6f) < 2;
            Check(FString::Printf(TEXT("Спрыгнул с %.0f см, %s"), Drop, Paces[Pace]), See->Down > 0 && See->High < 32 && See->Low > 5 && See->Knee > 14 && bStands && IsFree(Man),
                FString::Printf(TEXT("щиколотка опорной ноги не выше %.0f см над землёй, любой — не ниже %.0f, колено не ниже %.0f; в конце %.1f и %.1f"), See->High, See->Low, See->Knee, See->Ends[0], See->Ends[1]));
            ReleaseAll();
            return true;
        });
    }
    AddChain();
}

void AObolonProbe::AddCityClimbs()
{
    struct FSpot { FVector Feet; float Yaw, Rise; FString Name; };
    struct FSeen { TArray<FSpot> Spots; TSet<FString> Used; TMap<FString, int32> Why; int32 Next = 0, Did = 0, Bad = 0, Tried = 0, Kinds[5] = {}; FVector From, Last; float Began = 0; int32 Stage = 0; FString List, Wrong; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    for (int32 I = 0; I < 9; ++I)
    {
        Then([this, I] { City->PlaceOnFoot(Me(), City->GetPlaces()[I] - FVector2D(3.5, 0), 0); }, [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); });
        // Вокруг места: всё, у чего есть отвесная стенка и верх в 50–245 см над землёй перед ней.
        Then([this, See]
        {
            See->Spots.Reset();
            See->Next = See->Stage = 0;
            const UWorld* W = GetWorld();
            const FCollisionQueryParams Q(TEXT("Climbs"), false, Me());
            const FVector Here = Feet(Me());
            TSet<FString> Local;
            for (const float R : {0.f, 900.f, 1800.f}) for (int32 A = 0; A < (R > 0 ? 8 : 1); ++A) for (int32 D = 0; D < 24; ++D) for (const float Up : {40.f, 95.f, 150.f})
            {
                FHitResult Ground, Hit, Top, Floor;
                const FVector C = Here + FRotator(0, A * 45, 0).Vector() * R, Way = FRotator(0, D * 15, 0).Vector();
                if (!W->LineTraceSingleByChannel(Ground, C + FVector(0, 0, 250), C - FVector(0, 0, 250), ECC_Pawn, Q) || Ground.bStartPenetrating) continue;
                const FVector Eye = Ground.ImpactPoint + FVector(0, 0, Up);
                if (!W->LineTraceSingleByChannel(Hit, Eye, Eye + Way * 1400, ECC_Pawn, Q) || Hit.bStartPenetrating || FMath::Abs(Hit.ImpactNormal.Z) > .4 || !Hit.GetComponent()) continue;
                const FVector Out = Hit.ImpactNormal.GetSafeNormal2D(), By = Hit.ImpactPoint + Out * 52;
                if (!W->LineTraceSingleByChannel(Floor, By + FVector(0, 0, 20), By - FVector(0, 0, 260), ECC_Pawn, Q) || Floor.bStartPenetrating || Floor.ImpactNormal.Z < .9) continue;
                const FVector Over = Hit.ImpactPoint - Out * 14;
                if (!W->LineTraceSingleByChannel(Top, FVector(Over.X, Over.Y, Floor.ImpactPoint.Z + 260), FVector(Over.X, Over.Y, Floor.ImpactPoint.Z + 30), ECC_Pawn, Q) || Top.bStartPenetrating) continue;
                const float Rise = float(Top.ImpactPoint.Z - Floor.ImpactPoint.Z);
                if (Rise < 50 || Rise > 245 || !City->Allows(FVector2D(By) / 100)) continue;
                if (W->OverlapBlockingTestByChannel(Floor.ImpactPoint + FVector(0, 0, 94), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 90), Q)) continue;
                // Каждый предмет один раз с каждой высоты в 20 см.
                const FString Name = FString::Printf(TEXT("%s/%s %d"), *GetNameSafe(Hit.GetActor()), *Hit.GetComponent()->GetName(), Hit.Item), Kind = FString::Printf(TEXT("%s %.0f"), *Name, Rise / 20);
                if (Local.Contains(Kind) || See->Used.Contains(Kind)) continue;
                Local.Add(Kind);
                See->Used.Add(Kind);
                See->Spots.Add({Floor.ImpactPoint, float((-Out).Rotation().Yaw), Rise, Name});
            }
            See->Spots.Sort([](const FSpot& X, const FSpot& Y) { return GetTypeHash(X.Name) + int32(X.Rise) < GetTypeHash(Y.Name) + int32(Y.Rise); });
            if (See->Spots.Num() > 12) See->Spots.SetNum(12);
        }, [this, See](float T)
        {
            AObolonCharacter* Man = Me();
            if (!See->Spots.IsValidIndex(See->Next) || T > 60) return true;
            const FSpot& S = See->Spots[See->Next];
            if (See->Stage == 0)
            {
                Man->GetCharacterMovement()->StopMovementImmediately();
                Man->SetBase(nullptr);
                Man->SetActorLocation(S.Feet + FVector(0, 0, 92.5), false, nullptr, ETeleportType::TeleportPhysics);
                PC->SetControlRotation(FRotator(0, S.Yaw, 0));
                Man->FaceRotation(FRotator(0, S.Yaw, 0));
                Man->ResetView();
                See->Stage = 1;
                See->Began = T;
            }
            else if (See->Stage == 1 && T > See->Began + .25f)
            {
                See->From = Feet(Man);
                Tap(EKeys::SpaceBar);
                See->Stage = 2;
                See->Began = T;
                ++See->Tried;
            }
            else if (See->Stage == 2 && T > See->Began + .1f)
            {
                if (Man->Mantle->IsActive()) { See->Stage = 3; ++See->Kinds[int32(Man->Mantle->GetKind())]; }
                else if (T > See->Began + 1.1f) { ++See->Why.FindOrAdd(Man->Mantle->GetRefusal()); See->Stage = 0; ++See->Next; }
            }
            else if (See->Stage == 3 && T > See->Began + 3)
            {
                // Стоит наверху, свободен и ни во что не вошёл.
                const FVector At = Feet(Man);
                const FCollisionQueryParams Q(TEXT("Climbs"), false, Man);
                const bool bIn = GetWorld()->OverlapBlockingTestByChannel(Man->GetActorLocation(), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(32, 87), Q);
                const float Rise = float(At.Z - See->From.Z);
                const bool bOk = Man->GetCharacterMovement()->IsMovingOnGround() && !bIn && Rise > 40 && Rise < 255 && IsFree(Man);
                ++See->Did;
                See->Bad += !bOk;
                (bOk ? See->List : See->Wrong) += FString::Printf(TEXT("%s %.0f см; "), *S.Name, Rise);
                UE_LOG(LogTemp, Display, TEXT("ObolonClimb %s: %s, край %.0f, поднялся на %.0f, внутри: %d, стоит: %d"), bOk ? TEXT("OK") : TEXT("BAD"), *S.Name, S.Rise, Rise, bIn, Man->GetCharacterMovement()->IsMovingOnGround());
                See->Stage = 0;
                ++See->Next;
            }
            return false;
        });
    }
    Then([this, See]
    {
        FString Why;
        for (const auto& P : See->Why) Why += FString::Printf(TEXT("%s — %d; "), *P.Key, P.Value);
        Check(TEXT("Подъёмы на предметы города"), See->Did >= 8 && !See->Bad, FString::Printf(TEXT("попыток %d, залез %d (одной рукой %d, двумя %d, подтянулся %d, прыгнул %d), ошибок %d %s; отказы: %s"),
            See->Tried, See->Did, See->Kinds[1], See->Kinds[2], See->Kinds[3], See->Kinds[4], See->Bad, *See->Wrong, *Why));
    }, [](float) { return true; });
}
