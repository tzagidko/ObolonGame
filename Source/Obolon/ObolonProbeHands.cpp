#include "ObolonProbe.h"
#include "ObolonProbeGrip.h"
#include "ObolonCharacter.h"
#include "ObolonArmory.h"
#include "ObolonDummy.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonMelee.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

/**
 * Руки и оружие: Tools\MeasureJump.ps1 -Hands -Fps 60, отчёт в Saved/HandsProbe_60.txt. Меряется настоящий скелет в каждом кадре:
 * числа конечны, кости не тянутся; у пистолетов и при смене с ними запястье и предплечье гнутся как у человека, кисти на оружии, ни одного скачка.
 * Остальное оружие движется по-своему (ObolonRider.cpp): его плавность здесь не судят.
 */
namespace ObolonProbeHands
{
    /** Худшее за сцену и когда это было. */
    struct FWorst
    {
        float V = 0, At = 0;
        const TCHAR* What = TEXT("");
        void Up(float New, float Time, const TCHAR* Doing) { if (New > V) { V = New; At = Time; What = Doing; } }
        FString Say(const TCHAR* Format) const { return FString::Printf(TEXT("%s (%.2f с, %s)"), *FString::Printf(TEXT("%.1f%s"), V, Format), At, What); }
    };
    struct FHands
    {
        FWorst Item, Through, Miss, Bone, Bend[2], Twist[2], Speed[2], Spin[2], Shake[2], Off, Flex[2];
        ObolonProbeBody::FPoke Poke;
        float Body = 1000, BodyAt = 0;
        FVector Was[2], Before[2];
        FQuat Turned[2];
        FVector Lengths[2];
        int32 Frames = 0, Broken = 0, Mine = 0;
        bool bWasMine = false;
        void Read(const AObolonCharacter* C, float T, float Dt);
        /** Рывок оружия к цели и смена посреди перезарядки быстрее обычных движений, поэтому порог скорости разный. */
        bool Ok(bool bBlow, float Slip = 1.5f, int32 Least = 20) const
        {
            bool bOk = Frames > 20 && !Broken && Mine >= Least && Miss.V < Slip && Bone.V < .5f && Off.V < 3.5f && Item.V < 2.5f && Through.V < .5f && Body > 17 && Poke.Most() <= .8f && Poke.Changes <= 2;
            for (int32 S = 0; S < 2; ++S) bOk &= Bend[S].V < 75 && Twist[S].V < (bBlow ? 140 : 120) && Speed[S].V < (bBlow ? 1200 : 750) && Spin[S].V < (bBlow ? 2200 : 1200);
            return bOk;
        }
        FString Say() const
        {
            FString Out = FString::Printf(TEXT("кадров %d, промах %s, кости %.2f см, кисть на оружии мимо на %s, до оси тела %.0f см (%.2f с), до запаса в руке %s, он сквозь кисть на %s"), Frames, *Miss.Say(TEXT(" см")), Bone.V, *Off.Say(TEXT(" см")), Body, BodyAt, *Item.Say(TEXT(" см")), *Through.Say(TEXT(" см")));
            for (int32 S = 0; S < 2; ++S)
                Out += FString::Printf(TEXT("\n        %s: запястье %s, предплечье %s, %s, %s, локоть в прицеле согнут на %.0f°"), S ? TEXT("правая") : TEXT("левая"), *Bend[S].Say(TEXT("°")), *Twist[S].Say(TEXT("°")), *Speed[S].Say(TEXT(" см/с")), *Spin[S].Say(TEXT(" °/с")), Flex[S].V);
            if (Poke.N) Out += TEXT("\n        ") + Poke.Say();
            return Out;
        }
    };

    void FHands::Read(const AObolonCharacter* C, float T, float Dt)
    {
        using R = FObolonRiderRig;
        static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("HandsTrace"));
        const UObolonRiderFigure* F = C->GetFigure();
        const UObolonArsenal* A = C->Arsenal;
        const TCHAR* Doing = A->IsReloading() ? TEXT("перезарядка") : (C->Melee->IsStriking() || C->Throwing->IsTossing()) ? TEXT("удар") : A->GetEquipLeft() > 0 ? TEXT("смена") : A->IsAiming() ? TEXT("прицел") : TEXT("опущено");
        const FObolonRiderPose& P = F->GetPose();
        const FQuat Way = FRotator(0, C->GetActorRotation().Yaw, 0).Quaternion();
        const UObolonWeapon* InHand = A->GetHandWeapon();
        // Как гнётся кисть, судят только с пистолетом в руке; не скачет ли она — и пока его меняют на другое.
        const bool bPistol = InHand && InHand->GetAnim().Hold == EObolonHold::Pistol, bMine = InHand && (bPistol || C->GetHeld().bPath), bGoes = bMine && bWasMine;
        ++Frames;
        static ObolonProbeBody::FSkin Skin;
        if (!C->GetGrips().IsEmpty() && C->IsSettled() && Frames % 12 == 0) Poke.Watch(C, Skin, T);
        Mine += bMine;
        bWasMine = bMine;
        if (bMine) Miss.Up(F->GetMiss(), T, Doing);
        for (int32 S = 0; S < 2; ++S)
        {
            const int32 K = S * R::Side;
            const FVector Shoulder = F->GetJoint(R::UpperArm + K), Elbow = F->GetJoint(R::LowerArm + K), Wrist = F->GetJoint(R::Hand + K);
            const FTransform Palm = F->GetPalm(S);
            if (Shoulder.ContainsNaN() || Elbow.ContainsNaN() || Wrist.ContainsNaN() || Palm.ContainsNaN() || !Palm.IsRotationNormalized()) { ++Broken; continue; }
            const FVector Upper = Elbow - Shoulder, Lower = Wrist - Elbow, Len(Upper.Size(), Lower.Size(), 0);
            if (Frames == 1) Lengths[S] = Len;
            Bone.Up(float((Len - Lengths[S]).GetAbsMax()), T, Doing);
            const FVector Dir = Lower.GetSafeNormal(), X = Palm.GetRotation().GetForwardVector(), Z = Palm.GetRotation().GetUpVector();
            if (bPistol) Bend[S].Up(float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dir | X, -1., 1.)))), T, Doing);
            // Большой палец относительно плоскости локтя: 0 — к плечу, как у висящей согнутой руки. У почти прямой руки плоскости нет.
            const FVector Ref = -(Upper - Dir * (Upper | Dir)), Thumb = Z - Dir * (Z | Dir);
            if (bPistol && Ref.Size() > 9 && Thumb.Size() > .45) Twist[S].Up(float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Ref.GetSafeNormal() | Thumb.GetSafeNormal(), -1., 1.)))), T, Doing);
            // Прицелился и стоит спокойно: на сколько согнут локоть.
            if (C->IsOnTarget() && C->IsSettled() && !A->IsReloading() && A->GetEquipLeft() <= 0 && A->GetTimeSinceShot() > .75f && A->IsAiming() && T > .7f) Flex[S].Up(float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Upper.GetSafeNormal() | Dir, -1., 1.)))), T, Doing);
            const FVector At = Way.UnrotateVector(Palm.GetLocation() - P.Hips);
            const FQuat Turn = Way.Inverse() * Palm.GetRotation();
            if (bGoes && Dt > 0)
            {
                Speed[S].Up(float((At - Was[S]).Size()) / Dt, T, Doing);
                Spin[S].Up(float(FMath::RadiansToDegrees(Turn.AngularDistance(Turned[S]))) / Dt, T, Doing);
            }
            if (bTrace && S) UE_LOG(LogTemp, Display, TEXT("Ход %.3f: свободно %.2f, кисть %s, локоть %s, плечо %s, просят %s"), T, P.Loose, *At.ToCompactString(), *Way.UnrotateVector(Elbow - P.Hips).ToCompactString(), *Way.UnrotateVector(Shoulder - P.Hips).ToCompactString(), *(Way.Inverse() * P.HandTurn(1).Quaternion()).GetForwardVector().ToCompactString());
            if (const FVector Off_ = Palm.GetLocation() - P.Hand(S); bTrace && Off_.Size() > .5) UE_LOG(LogTemp, Display, TEXT("Мимо %d %.3f %s: на %s, просят %s, локоть %s"), S, T, Doing, *Way.UnrotateVector(Off_).ToCompactString(), *Way.UnrotateVector(P.Hand(S) - P.Hips).ToCompactString(), *Way.UnrotateVector(S ? P.ElbowRight : P.ElbowLeft).ToCompactString());
            if (bTrace) UE_LOG(LogTemp, Display, TEXT("Рука %d %.3f %s: запястье %.0f, предплечье %.0f, %.0f °/с, %.0f см/с, хват %.0f°"), S, T, Doing, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dir | X, -1., 1.))), Ref.Size() > 9 && Thumb.Size() > .45 ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Ref.GetSafeNormal() | Thumb.GetSafeNormal(), -1., 1.))) : -1., Frames > 1 && Dt > 0 ? FMath::RadiansToDegrees(Turn.AngularDistance(Turned[S])) / Dt : 0., Frames > 1 && Dt > 0 ? (At - Was[S]).Size() / Dt : 0., FMath::RadiansToDegrees(Palm.GetRotation().AngularDistance(F->GetHeldTurn(S))));
            Was[S] = At;
            Turned[S] = Turn;
            // Кулак не заходит в грудь: расстояние до оси от таза к шее.
            const FVector Top = P.Hips + P.Body.Quaternion().GetUpVector() * 50;
            const float To = float(FMath::PointDistToSegment(Palm.GetLocation(), P.Hips, Top));
            if (bMine && To < Body) { Body = To; BodyAt = T; }
        }
        // Магазин или обойма вне гнезда — значит в левой ладони, а не висит в воздухе. И не ждёт в гнезде, пока рука несёт его от пояса.
        if (const UStaticMeshComponent* M = bPistol && C->IsSettled() && A->IsReloading() ? C->GetGun()->GetShownMagazine() : nullptr)
        {
            const FTransform Palm = F->GetPalm(0), Gun = C->GetGun()->GetComponentTransform();
            const FVector Shift = C->GetHeld().Gun.GetLocation() - Gun.GetLocation(); // тело уже шагнуло, поза встанет за ним в конце кадра
            const FBox Box = M->GetStaticMesh()->GetBoundingBox();
            auto Far = [&](const FVector& P_) { return float(FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(M->GetComponentTransform().InverseTransformPosition(P_ - Shift)))); };
            const bool bAtHome = FVector::Dist(M->GetRelativeLocation(), C->GetGun()->GetMagazineHome(0).GetLocation()) < 1.5;
            const float Way_ = A->GetReloadMotion();
            const bool bCarried = !bAtHome || (A->GetWeapon()->GetAnim().Reload == EObolonReloadStyle::Clip && Way_ < .55f);
            // Держат либо в ладони, либо кончиками большого и указательного; сквозь кисть предмет не торчит: её середина от него в стороне.
            const float InPalm = Far(Palm.GetLocation()), InTips = FMath::Max(Far(F->GetTip(0, 0)), Far(F->GetTip(0, 1))), Back = Far(Palm.TransformPositionNoScale(FVector(0, -2.6, 0)));
            if (bTrace)
            {
                auto In = [&](const FVector& P_) { return C->GetActorRotation().UnrotateVector(P_ - C->GetHeld().Gun.GetLocation()).ToCompactString(); };
                auto Tip = [&](int32 D) { return Palm.InverseTransformPositionNoScale(F->GetTip(0, D)).ToCompactString(); };
                UE_LOG(LogTemp, Display, TEXT("Предмет %.3f: ход %.3f, дома %d, до ладони %.1f, до щепоти %.1f, до середины кисти %.1f; щепоть %.2f хват %.2f: большой %s, указательный %s; от оружия в осях героя: ладонь %s, предмет %s, барабан %s, правая %s"),
                    T, Way_, bAtHome, InPalm, InTips, Back, P.Pinch, P.GripLeft, *Tip(0), *Tip(1), *In(Palm.GetLocation()), *In(M->GetComponentTransform().TransformPosition(Box.GetCenter()) + Shift), *In(C->GetHeld().Gun.TransformPositionNoScale(C->GetCarry().Action)), *In(F->GetPalm(1).GetLocation()));
            }
            if (bCarried)
            {
                Item.Up(FMath::Min(InPalm, InTips), T, Doing);
                Through.Up(FMath::Max(0.f, 1 - Back), T, Doing);
            }
        }
        // Прицелился и не занят: левая ладонь там, где держат это оружие.
        const UObolonWeapon* W = A->GetWeapon();
        if (bPistol && W && C->IsOnTarget() && C->IsSettled() && !A->IsReloading() && A->GetEquipLeft() <= 0 && A->GetHandCycle() <= 0)
        {
            const FTransform Gun(F->GetHeldTurn(1) * ObolonRider::GripTurn().Inverse(), F->GetPalm(1).GetLocation());
            const FVector L = Gun.InverseTransformPositionNoScale(F->GetPalm(0).GetLocation());
            // Свободная рука от оружия далеко.
            if (W->GetAnim().bOneHand) Off.Up(FMath::Max(0.f, 30 - float(L.Size())), T, Doing);
            else Off.Up(float(FVector::Dist(L, ObolonRider::PistolCup())), T, Doing);
        }
    }
    bool Has(const TCHAR* Name) { return UObolonGearLibrary::Get()->FindWeapon(FName(Name)) != nullptr; }
    /** -HandsOnly=смена — только сцены с этим словом в названии: когда правится одно движение, ждать остальные незачем. */
    bool Wanted(const FString& Name)
    {
        static const FString Only = [] { FString S; FParse::Value(FCommandLine::Get(), TEXT("HandsOnly="), S); return S; }();
        return Only.IsEmpty() || Name.Contains(Only);
    }
    float LoadTime(const TCHAR* Name) { const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(Name)); return W ? W->ReloadTime : 2; }
}

void ObolonArm(AObolonCharacter* Who, const TArray<FString>& Ids, int32 Ammo)
{
    UObolonArsenal* A = Who->Arsenal;
    AObolonPlayer* Player = AObolonPlayer::Get(Who);
    if (Player) Player->Inventory->bUnlimited = true; // меряются руки, а не вместимость
    TArray<FGuid> All;
    for (const FObolonSlot& S : A->GetSlots()) All.Add(S.Item.InstanceID);
    FObolonWeaponInstance Out;
    for (const FGuid& Id : All) A->TakeInstance(Id, Out);
    bool bFirst = true;
    for (const FString& Id : Ids)
    {
        UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(*Id));
        if (!W) { UE_LOG(LogTemp, Error, TEXT("ObolonArm: no %s"), *Id); continue; }
        if (W->WeaponCategory == EObolonWeaponCategory::Fists) { if (bFirst) A->EquipSpecial(nullptr); }
        else if (W->IsThrown()) { if (Player) Player->Inventory->Add(FName(*Id), 6); if (bFirst) A->EquipSpecial(W); }
        else
        {
            FObolonWeaponInstance I = FObolonWeaponInstance::Make(W, 92);
            if (W->IsGun()) I.CurrentAmmo = FMath::Min(Ammo, W->MagazineSize);
            A->AddInstance(I, bFirst);
            if (Player && W->IsGun()) Player->Inventory->AddRounds(W->AmmoType, 200, 200);
        }
        bFirst = false;
    }
}

void AObolonProbe::AddHandChecks()
{
    using namespace ObolonProbeHands;
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("HandsProbe_%d.txt"), Fps);
    Wait(.6f, [this] { Layout(0, 0); Dummy->SetActorLocation(FVector(-600, 1500, 5000)); Place(-3000); });

    auto Give = [this](std::initializer_list<const TCHAR*> Names)
    {
        ReleaseAll();
        for (TActorIterator<AObolonThrown> It(GetWorld()); It; ++It) It->Destroy(); // брошенное в прошлой сцене этой не мешает
        Place(-3000);
        PC->SetControlRotation(FRotator::ZeroRotator);
        Me()->Stats->Refill();
        TArray<FString> Ids;
        for (const TCHAR* N : Names) Ids.Add(N);
        ObolonArm(Me(), Ids, 3);
    };
    struct FPlan { float At; FKey K; bool bDown; };
    // Сцена: нажатия по часам, скелет в каждом кадре. Look ведёт взгляд.
    auto Scene = [this, Give](const FString& Name, std::initializer_list<const TCHAR*> Names, TArray<FPlan> Plan, float Seconds, bool bBlow, TFunction<void(float)> Look, TFunction<void()> Stage = nullptr)
    {
        if (!Wanted(Name)) return;
        TArray<const TCHAR*> Kit(Names);
        TSharedRef<FHands> H = MakeShared<FHands>();
        TSharedRef<int32> Next = MakeShared<int32>(0);
        Plan.StableSort([](const FPlan& A, const FPlan& B) { return A.At < B.At; });
        Wait(.9f, [this, Give, Kit, Stage]
        {
            if (Kit.Num() > 1) Give({Kit[0], Kit[1]}); else Give({Kit[0]});
            for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
            Walls.Reset();
            if (Stage) Stage();
        });
        Then([] {}, [=, this](float T)
        {
            H->Read(Me(), T, GetWorld()->GetDeltaSeconds());
            while (Plan.IsValidIndex(*Next) && Plan[*Next].At <= T) { Key(Plan[*Next].K, Plan[*Next].bDown); ++*Next; }
            if (Look) Look(T);
            if (T < Seconds) return false;
            Check(Name, H->Ok(bBlow, Name.Contains(TEXT("разворот")) ? 2.5f : 1.5f, UObolonGearLibrary::Get()->FindWeapon(FName(Kit[0]))->GetAnim().Hold == EObolonHold::Pistol ? 20 : 0), H->Say()); // за полоборота в треть секунды ладонь может отстать на палец
            ReleaseAll();
            PC->SetControlRotation(FRotator::ZeroRotator);
            return true;
        });
    };
    auto Click = [](TArray<FPlan>& To, float T, const FKey& K, float Hold = .08f) { To.Add({T, K, true}); To.Add({T + Hold, K, false}); };
    const FKey Aim = EKeys::RightMouseButton, Fire = EKeys::LeftMouseButton, Load = EKeys::R;

    // Всё оружие: подъём, выстрелы, полная перезарядка, выстрел, опускание.
    static const TCHAR* Guns[] = {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("Beretta"), TEXT("SawedOff"), TEXT("AK47"), TEXT("Saiga"), TEXT("Kar98k"), TEXT("VulkanM"), TEXT("Hopak")};
    for (const TCHAR* G : Guns)
    {
        if (!Has(G)) { if (Wanted(G)) Then([] {}, [this, G](float) { Check(FString::Printf(TEXT("Оружие %s есть"), G), false, TEXT("файла нет")); return true; }); continue; }
        const float Full = LoadTime(G);
        TArray<FPlan> Plan = {{.1f, Aim, true}};
        Click(Plan, .8f, Fire);
        Click(Plan, 1.7f, Load);
        Click(Plan, 2.f + Full, Fire);
        Plan.Add({3.f + Full, Aim, false});
        Scene(FString::Printf(TEXT("%s: подъём, выстрел, перезарядка, опускание"), G), {G}, Plan, 4.f + Full, false, nullptr);
    }
    for (const TCHAR* G : {TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife"), TEXT("Fists"), TEXT("GrenadeFrag"), TEXT("ChargeRemote")})
    {
        TArray<FPlan> Plan = {{.1f, Aim, true}};
        for (float T : {.8f, 1.7f, 2.6f, 3.5f}) Click(Plan, T, Fire);
        Plan.Add({4.4f, Aim, false});
        Scene(FString::Printf(TEXT("%s: удары подряд"), G), {G}, Plan, 5.2f, true, nullptr);
    }
    // Короткий щелчок с опущенного и сразу перезарядка: выстрел не пропадает, перезарядка начинается.
    for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("Beretta"), TEXT("AK47")})
        for (float Press : {.03f, .15f})
        {
            const FString Name = FString::Printf(TEXT("%s: щелчок %.2f с с опущенного"), G, Press);
            if (!Has(G) || !Wanted(Name)) continue;
            Wait(1.4f, [this, Give, G] { Give({G}); });
            Then([this] { Tries = Me()->Arsenal->GetAmmo(); Key(EKeys::LeftMouseButton, true); }, [Press](float T) { return T >= Press; });
            Then([this] { Key(EKeys::LeftMouseButton, false); }, [](float T) { return T > .7f; });
            Then([this] { Bad = Tries - Me()->Arsenal->GetAmmo(); Key(EKeys::R, true); }, [this, Name](float T)
            {
                if (T < .2f) return false;
                Check(Name, (Me()->Arsenal->GetWeapon()->bAutomatic ? Bad > 0 : Bad == 1) && Me()->Arsenal->IsReloading(), FString::Printf(TEXT("выстрелов %d, перезарядка %d, спуск закрыт %d"), Bad, Me()->Arsenal->IsReloading(), Me()->Arsenal->IsFireBarred()));
                ReleaseAll();
                return true;
            });
        }
    // Перезарядка, как на видео: правая рука остаётся вытянутой, левая достаёт запас из-за бедра и приносит точно к оружию, пустое падает на землю.
    struct FReload { float Back = 100, Touch = 100, Elbow = 0, TouchAt = 0; int32 Spilled = 0; };
    static const TTuple<const TCHAR*, float> Loads[] = {{TEXT("Makarov"), .537f}, {TEXT("Beretta"), .537f}, {TEXT("Revolver"), .507f}, {TEXT("C96"), .55f}};
    for (const auto& G : Loads)
    {
        const TCHAR* Name = G.Get<0>();
        const float In = G.Get<1>(), Near = 1.5f;
        const FString Title = FString::Printf(TEXT("%s: перезарядка на вытянутой руке, запас из-за бедра"), Name);
        if (!Has(Name) || !Wanted(Title)) continue;
        const TSharedRef<FReload> R = MakeShared<FReload>();
        Wait(.9f, [this, Give, Name] { Give({Name}); });
        Then([this] { Key(EKeys::RightMouseButton, true); }, [](float T) { return T > 1.f; });
        Then([this] { Key(EKeys::R, true); }, [=, this](float T)
        {
            using K = FObolonRiderRig;
            const UObolonRiderFigure* F = Me()->GetFigure();
            const float U = Me()->Arsenal->GetReloadMotion();
            if (T > .1f) Key(EKeys::R, false);
            if (U > .02f)
            {
                const FVector Left = F->GetPalm(0).GetLocation();
                R->Back = FMath::Min(R->Back, float(Me()->GetActorRotation().UnrotateVector(Left - F->GetPose().Hips).X));
                if (FMath::Abs(U - In) < FMath::Abs(R->TouchAt - In)) { R->TouchAt = U; R->Touch = float(FVector::Dist(Me()->GetGun()->GetMagazine()->GetRelativeLocation(), Me()->GetGun()->GetMagazineHome(Me()->GetHeld().Open).GetLocation())); }
                const FVector Upper = F->GetJoint(K::LowerArm + K::Side) - F->GetJoint(K::UpperArm + K::Side), Lower = F->GetJoint(K::Hand + K::Side) - F->GetJoint(K::LowerArm + K::Side);
                R->Elbow = FMath::Max(R->Elbow, float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Upper.GetSafeNormal() | Lower.GetSafeNormal(), -1., 1.)))));
                const bool bDrum = Me()->Arsenal->GetWeapon()->GetAnim().Reload == EObolonReloadStyle::Cylinder;
                if (AObolonFx* Fx = AObolonFx::Get(Me())) R->Spilled = FMath::Max(R->Spilled, bDrum ? Fx->NumShells() : Fx->NumDrops());
            }
            return T > .3f && !Me()->Arsenal->IsReloading();
        });
        Then([=, this]
        {
            const bool bSpills = FCString::Strcmp(Name, TEXT("C96")) != 0; // у маузера выпадать нечему
            Check(Title, R->Back < -8 && R->Touch < Near && R->Elbow < 95 && (R->Spilled > 0) == bSpills,
                FString::Printf(TEXT("левая за бедром на %.0f см, при вставке до места %.1f см (надо меньше %.0f), правый локоть согнут до %.0f°, выпало деталей %d"), -R->Back, R->Touch, Near, R->Elbow, R->Spilled));
            ReleaseAll();
        }, [](float) { return true; });
    }
    // Запись всей перезарядки: каждый слышный удар совпадает с тем, что видно. Медленнее записи — те же звуки по частям; прерванная замолкает.
    struct FStrike { float Heard, Seen = -1; const TCHAR* What; };
    struct FTape { TArray<FStrike> All; float Was = 0, Home = 0, Pitch = 0, Full = 0; int32 Voices = 0, Drops = 0; bool bOpen = false; };
    TMap<FString, TArray<FStrike>> Tapes;
    Tapes.Add(TEXT("Makarov"), {{.365f, -1, TEXT("затвор на задержке")}, {.798f, -1, TEXT("магазин вышел")}, {1.92f, -1, TEXT("новый на месте")}, {2.985f, -1, TEXT("затвор закрыт")}});
    Tapes.Add(TEXT("C96"), {{.475f, -1, TEXT("затвор открыт")}, {2.165f, -1, TEXT("патроны вошли")}, {2.68f, -1, TEXT("затвор закрыт")}});
    for (const auto& G : Tapes)
    {
        const FString Name = G.Key, Title = Name + TEXT(": удары записи совпадают с движением");
        if (!Has(*Name) || !Wanted(Title)) continue;
        const TSharedRef<FTape> R = MakeShared<FTape>();
        R->All = G.Value;
        Wait(.9f, [this, Give, Name] { Give({*Name}); });
        Then([this] { Key(EKeys::RightMouseButton, true); }, [](float T) { return T > 1.f; });
        Then([this, R] { R->Drops = AObolonFx::Get(Me())->NumDrops(); Key(EKeys::R, true); }, [=, this](float T)
        {
            const UObolonArsenal* A = Me()->Arsenal;
            if (T > .1f) Key(EKeys::R, false);
            if (A->IsReloading())
            {
                R->Full = A->GetRuntime().ReloadTime;
                const float Now = A->GetReloadProgress() * R->Full, Open = Me()->GetHeld().Open;
                const UStaticMeshComponent* M = Me()->GetGun()->GetMagazine();
                const float Off = float(FVector::Dist(M->GetRelativeLocation(), Me()->GetGun()->GetMagazineHome(Open).GetLocation()));
                const bool bClip = A->GetWeapon()->GetAnim().Reload == EObolonReloadStyle::Clip, bGone = AObolonFx::Get(Me())->NumDrops() > R->Drops;
                auto Mark = [&](const TCHAR* What, bool bDone) { for (FStrike& S : R->All) if (S.Seen < 0 && bDone && FCString::Strcmp(S.What, What) == 0) S.Seen = Now; };
                Mark(TEXT("затвор на задержке"), Open > .97f);
                Mark(TEXT("затвор открыт"), Open > .97f);
                Mark(TEXT("магазин вышел"), bGone);
                Mark(TEXT("новый на месте"), bGone && M->IsVisible() && Off < .4f && R->Home > .4f);
                Mark(TEXT("патроны вошли"), bClip && A->GetReloadMotion() > .598f);
                Mark(TEXT("затвор закрыт"), R->bOpen && Open < .05f);
                R->bOpen |= Open > .5f && A->GetReloadMotion() > .5f; // в конце, а не когда его только отводят
                R->Home = Off;
                R->Pitch = FMath::Max(R->Pitch, A->GetReloadPitch());
                R->Voices = FMath::Max(R->Voices, A->NumReloadVoices());
            }
            return T > .3f && !A->IsReloading();
        });
        Then([=, this]
        {
            FString Told;
            bool bGood = R->Pitch > .949f && R->Pitch < 1.051f;
            for (const FStrike& S : R->All)
            {
                const float Heard = S.Heard / FMath::Max(.01f, R->Pitch);
                bGood &= S.Seen >= 0 && FMath::Abs(S.Seen - Heard) <= .03f;
                Told += FString::Printf(TEXT("%s %.3f/%.3f; "), S.What, Heard, S.Seen);
            }
            Check(Title, bGood, FString::Printf(TEXT("%sзвук/рука, с; вся %.2f с, запись быстрее в %.3f раза, голосов %d"), *Told, R->Full, R->Pitch, R->Voices));
            ReleaseAll();
        }, [](float T) { return T > .4f; });
    }
    // Длинное оружие: магазин едет в ладони, а не сам, встаёт на место без прыжка, пустой падает на землю. У Kar98k и обреза падают гильзы или обойма.
    struct FLoad { float Away = 0, Gap = 0, Snap = 0, Was = 0, End = 0; int32 Spilled = 0, Rounds = 0; };
    for (const TCHAR* G : {TEXT("SawedOff"), TEXT("AK47"), TEXT("Saiga"), TEXT("Kar98k"), TEXT("VulkanM"), TEXT("Hopak")})
        for (const bool bAim : {false, true})
        {
            const FString Title = FString::Printf(TEXT("%s: перезарядка%s, магазин в ладони"), G, bAim ? TEXT(" с прицела") : TEXT(""));
            if (!Has(G) || !Wanted(Title)) continue;
            const TSharedRef<FLoad> R = MakeShared<FLoad>();
            Wait(.9f, [this, Give, G] { Give({G}); });
            Then([this, bAim] { if (bAim) Key(EKeys::RightMouseButton, true); }, [](float T) { return T > 1.f; });
            Then([this] { Key(EKeys::LeftMouseButton, true); }, [this](float T) { if (T > .08f) Key(EKeys::LeftMouseButton, false); return T > 1.7f; }); // полное не заряжают
            Then([this, R] { R->Rounds = Me()->Arsenal->GetAmmo(); Key(EKeys::R, true); }, [this, R](float T)
            {
                if (T > .1f) Key(EKeys::R, false);
                const auto* Gun = Me()->GetGun();
                const FVector At = Gun->GetMagazine()->GetComponentLocation(), Home = Gun->GetMagazineHome(Me()->GetHeld().Open).GetLocation();
                const float Off = float(FVector::Dist(Gun->GetMagazine()->GetRelativeLocation(), Home));
                if (Me()->Arsenal->IsReloading() && Gun->GetMagazine()->IsVisible())
                {
                    R->Away = FMath::Max(R->Away, Off);
                    // Ладонь держит магазин за бок или за низ: до его начала не дальше, чем он сам длиной.
                    if (Off > 5) R->Gap = FMath::Max(R->Gap, float(FVector::Dist(At, Me()->GetFigure()->GetPalm(0).GetLocation())));
                    if (Off < 1 && R->Was > 1) R->Snap = FMath::Max(R->Snap, R->Was);
                    R->Was = Off;
                }
                R->End = Off;
                if (AObolonFx* Fx = AObolonFx::Get(Me())) R->Spilled = FMath::Max(R->Spilled, Fx->NumShells() + Fx->NumDrops());
                return T > .3f && !Me()->Arsenal->IsReloading();
            });
            Then([=, this]
            {
                const auto Style = Me()->Arsenal->GetWeapon()->GetAnim().Reload;
                const bool bBox = Style != EObolonReloadStyle::Break && Style != EObolonReloadStyle::Clip;
                Check(Title, R->Spilled > 0 && Me()->Arsenal->GetAmmo() >= R->Rounds && (!bBox || (R->Away > 15 && R->Gap < 26 && R->Snap < 5 && R->End < .5f)),
                    FString::Printf(TEXT("магазин отходил на %.0f см, от ладони не дальше %.0f см, последний шаг к месту %.1f см, в конце мимо на %.1f см, выпало %d, патронов %d"), R->Away, R->Gap, R->Snap, R->End, R->Spilled, Me()->Arsenal->GetAmmo()));
                ReleaseAll();
            }, [](float) { return true; });
        }
    // Трудные случаи.
    for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("Beretta")})
    {
        if (Has(G)) for (float Part : {.25f, .5f, .8f})
        {
            const float Full = LoadTime(G);
            const FKey Own = EKeys::Three, Other = EKeys::One;
            TArray<FPlan> Plan = {{.1f, Aim, true}, {1.6f + Full * Part, Aim, false}};
            Click(Plan, .9f, Load);
            Click(Plan, .9f + Full * Part, Other);
            Click(Plan, 1.9f + Full * Part, Own);
            Scene(FString::Printf(TEXT("%s: смена на %.0f%% перезарядки и обратно"), G, Part * 100), {G, TEXT("AK47")}, Plan, 3.f + Full * Part, true, nullptr);
        }
    }
    {
        TArray<FPlan> Plan;
        for (float T : {.2f, .8f, 1.5f}) Click(Plan, T, Aim, .1f + T * .05f); // отпустил на середине подъёма
        Click(Plan, 2.2f, Fire);                                              // с опущенного
        Scene(TEXT("ПМ: ПКМ отпущена посреди подъёма, выстрел с опущенного"), {TEXT("Makarov")}, Plan, 3.4f, true, nullptr);
        for (const TCHAR* G : {TEXT("AK47"), TEXT("Saiga"), TEXT("Revolver")}) Scene(FString::Printf(TEXT("%s: ПКМ отпущена посреди подъёма, выстрел с опущенного"), G), {G}, Plan, 3.4f, true, nullptr);
    }
    {
        TArray<FPlan> Plan = {{.1f, Aim, true}};
        for (float T : {1.f, 1.6f, 2.2f, 2.8f, 3.4f}) Click(Plan, T, Fire);
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("AK47")})
            Scene(FString::Printf(TEXT("%s: быстрый взгляд вверх и вниз"), G), {G}, Plan, 4.5f, true, [this](float T) { PC->SetControlRotation(FRotator(70 * FMath::Sin(FMath::Max(0.f, T - .6f) * 3), 0, 0)); });
        TArray<FPlan> Turn = {{.1f, Aim, true}};
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("AK47")})
            for (float Way : {1.f, -1.f})
                Scene(FString::Printf(TEXT("%s: разворот на 180° %s"), G, Way > 0 ? TEXT("вправо") : TEXT("влево")), {G}, Turn, 2.6f, false, [this, Way](float T) { PC->SetControlRotation(FRotator(0, Way * 180 * FMath::SmoothStep(.8f, 1.15f, T), 0)); });
    }
    {
        // Бег, присед, стрейф и перезарядка на ходу.
        TArray<FPlan> Plan = {{.1f, EKeys::W, true}, {.5f, EKeys::LeftShift, true}, {1.5f, EKeys::LeftShift, false}, {1.6f, Aim, true}, {2.4f, EKeys::W, false}, {2.4f, EKeys::D, true}, {3.2f, EKeys::D, false}, {3.2f, EKeys::A, true}, {4.f, EKeys::A, false}, {4.1f, EKeys::C, true}, {5.f, EKeys::C, false}, {5.2f, Aim, false}};
        Click(Plan, 2.1f, Fire);
        Click(Plan, 2.7f, Load);
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("AK47")}) if (Has(G)) Scene(FString::Printf(TEXT("%s: бег, стрейф, присед, перезарядка на ходу"), G), {G}, Plan, 6, false, nullptr);
    }
    // Отдача, как на видео: ствол уходит вверх за десятую секунды, оседает почти полсекунды, камера при этом не при чём.
    struct FFlip { float Up = 0, At = 0, Left = 0, Elbow = 0; };
    static const TTuple<const TCHAR*, float, float> Flips[] = {{TEXT("Makarov"), 24.f, 48.f}, {TEXT("Revolver"), 45.f, 75.f}, {TEXT("C96"), 35.f, 65.f}, {TEXT("Beretta"), 24.f, 48.f}};
    for (const auto& G : Flips)
    {
        const TCHAR* Name = G.Get<0>();
        if (!Has(Name) || !Wanted(FString(Name) + TEXT(": отдача"))) continue;
        const float Least = G.Get<1>(), Most = G.Get<2>();
        const TSharedRef<FFlip> R = MakeShared<FFlip>();
        const TSharedRef<float> Rest = MakeShared<float>(0);
        auto Pitch = [this] { return float(Me()->GetGrip().Rotator().Pitch); };
        Wait(.9f, [this, Give, Name] { Give({Name}); });
        const TSharedRef<FHands> H = MakeShared<FHands>();
        Then([this] { Key(EKeys::RightMouseButton, true); }, [this, H](float T) { H->Read(Me(), T, GetWorld()->GetDeltaSeconds()); return T > 1.2f; });
        Then([this, Rest, Pitch] { *Rest = Pitch(); Key(EKeys::LeftMouseButton, true); }, [this, R, Rest, Pitch](float T)
        {
            const float Now = Pitch() - *Rest;
            if (Now > R->Up) { R->Up = Now; R->At = T; }
            if (T > .1f) Key(EKeys::LeftMouseButton, false);
            if (T > .62f && R->Left == 0) R->Left = FMath::Max(.001f, FMath::Abs(Now));
            return T > .7f;
        });
        Then([=, this]
        {
            Check(FString::Printf(TEXT("%s: отдача поднимает ствол и плавно оседает"), Name), R->Up > Least && R->Up < Most && R->At > .04f && R->At < .16f && R->Left < R->Up * .12f,
                FString::Printf(TEXT("вверх на %.0f° (надо %.0f–%.0f) за %.2f с, через 0.62 с осталось %.1f°"), R->Up, Least, Most, R->At, R->Left));
            // С одной руки она почти прямая, с двух — согнута чуть больше.
            const bool bOne = Me()->Arsenal->GetWeapon()->GetAnim().bOneHand;
            Check(FString::Printf(TEXT("%s: в прицеле руки вытянуты"), Name), H->Flex[1].V > 0 && H->Flex[1].V < (bOne ? 16 : 32) && (bOne || H->Flex[0].V < 34), FString::Printf(TEXT("локоть согнут: правый на %.0f°, левый на %.0f°"), H->Flex[1].V, H->Flex[0].V));
            ReleaseAll();
        }, [](float) { return true; });
    }
    // Стоит без дела — движение начинается само, шаг его прерывает.
    if (Wanted(FString()))
    {
    Wait(.9f, [this, Give] { Give({TEXT("Makarov")}); });
    Then([] {}, [this](float T)
    {
        if (!Me()->GetTrick() && T < 40) return false;
        Check(TEXT("Стоит без дела с пистолетом: редкое движение началось само"), Me()->GetTrick() > 0 && T > 14, FString::Printf(TEXT("движение %d через %.0f с"), Me()->GetTrick(), T));
        Key(EKeys::W, true);
        return true;
    });
    Then([] {}, [this](float T)
    {
        if (Me()->GetTrick() && T < 1) return false;
        Check(TEXT("Шаг сразу прерывает редкое движение"), T < .1f, FString::Printf(TEXT("через %.2f с"), T));
        ReleaseAll();
        return true;
    });
    }
    // Редкие движения: оружие не прыгает, возвращается в кулак, любое действие их прерывает.
    static const TCHAR* Tricks[] = {TEXT(""), TEXT("подброс"), TEXT("осмотр"), TEXT("кручение на пальце")};
    // У длинных свои три: заглядывает в патронник, осматривает с двух боков, поправляет хват.
    static const TCHAR* LongTricks[] = {TEXT(""), TEXT("проверка патронника"), TEXT("осмотр с двух боков"), TEXT("поправляет хват")};
    for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("SawedOff"), TEXT("AK47"), TEXT("Saiga"), TEXT("Kar98k"), TEXT("VulkanM"), TEXT("Hopak")})
        if (Has(G)) for (int32 K = 1; K <= 3; ++K)
            for (float Stop : {0.f, .7f})
            {
                const bool bLong = UObolonGearLibrary::Get()->FindWeapon(FName(G))->GetAnim().Hold != EObolonHold::Pistol;
                const TCHAR* Trick = bLong ? LongTricks[K] : Tricks[K];
                if (!Wanted(FString(G) + TEXT(": ") + Trick)) continue;
                const TSharedRef<FHands> H = MakeShared<FHands>();
                struct FFly { FVector Was = FVector::ZeroVector, Pace = FVector::ZeroVector; float Fast = 0, Jump = 0, JumpAt = 0, High = 0; int32 N = 0, Started = 0; };
                const TSharedRef<FFly> F = MakeShared<FFly>();
                Wait(.9f, [this, Give, G] { Give({G}); });
                Then([this, K, F] { Me()->ObolonTrick(K); F->Started = Me()->GetTrick(); }, [=, this](float T)
                {
                    const float Dt = GetWorld()->GetDeltaSeconds();
                    H->Read(Me(), T, Dt);
                    // Середина оружия, а не рукоять: вокруг неё оно и летит.
                    const FVector At = Me()->GetGrip().TransformPositionNoScale(FVector(5, 0, 1)), Pace = (At - F->Was) / FMath::Max(.001f, Dt);
                    if (++F->N > 1) F->Fast = FMath::Max(F->Fast, float(Pace.Size()));
                    if (F->N > 2) if (const float J = float((Pace - F->Pace).Size()) * Dt; J > F->Jump) { F->Jump = J; F->JumpAt = T; }
                    F->Was = At;
                    F->Pace = Pace;
                    F->High = FMath::Max(F->High, float(At.Z - Me()->GetActorLocation().Z + 90));
                    if (Stop > 0 && T >= Stop && Me()->GetTrick()) Key(EKeys::RightMouseButton, true);
                    if (T < (Stop > 0 ? 2.f : ObolonRider::TrickSeconds(K) + .4f)) return false;
                    const bool bEnd = !Me()->GetTrick() && !Me()->IsGunFree() && FVector::Dist(Me()->GetGunPut().GetLocation(), Me()->GetFistGrip().GetLocation()) < .5;
                    Check(FString::Printf(TEXT("%s: %s%s"), G, Trick, Stop > 0 ? TEXT(", прерван прицелом") : TEXT("")), H->Ok(Stop > 0, 1.5f, bLong ? 0 : 20) && F->Started == K && bEnd && F->Fast < (Stop > 0 ? 1200 : 700) && (bLong || K != 1 || Stop > 0 || F->High > 170),
                        FString::Printf(TEXT("оружие в кулаке %d, быстрее всего %.0f см/с, рывок %.1f см (%.2f с), выше всего %.0f см, %s"), bEnd, F->Fast, F->Jump, F->JumpAt, F->High, *H->Say()));
                    ReleaseAll();
                    return true;
                });
            }
    // Стена вплотную и склон 20°: руки те же, меняется только опора.
    auto Box = [this](const FVector& At, const FRotator& Turn, const FVector& Size)
    {
        FActorSpawnParameters How;
        How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(At, Turn, How);
        A->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        A->SetActorScale3D(Size / 100);
        Walls.Add(A);
    };
    // Взгляд медленно идёт мимо столбов: под прицелом то столб в трёх метрах, то даль. Рука переводит ствол плавно, а не за кадр.
    // Меряется поворот оружия относительно взгляда, поэтому сам поворот камеры не в счёт.
    struct FSweep { FQuat Was = FQuat::Identity; float Pace = 0, Fast = 0, FastAt = 0, Jolt = 0, JoltAt = 0, Miss = 0; int32 N = 0, Edges = 0; bool bNear = false; };
    for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("C96"), TEXT("Beretta"), TEXT("AK47"), TEXT("Saiga"), TEXT("Kar98k"), TEXT("VulkanM")})
    {
        if (!Has(G) || !Wanted(FString(G) + TEXT(": взгляд мимо столбов"))) continue;
        const TSharedRef<FSweep> R = MakeShared<FSweep>();
        Wait(.9f, [this, Give, Box, G]
        {
            Give({G});
            for (AStaticMeshActor* W : Walls) if (W) W->Destroy();
            Walls.Reset();
            const FVector At = Me()->GetActorLocation();
            for (int32 I = -2; I <= 2; ++I) Box(At + FRotator(0, I * 9, 0).RotateVector(FVector(I % 2 ? 600 : 300, 0, 60)), FRotator(0, I * 9, 0), FVector(20, 22, 400));
            Key(EKeys::RightMouseButton, true);
        });
        Then([] {}, [=, this](float T)
        {
            const float Dt = GetWorld()->GetDeltaSeconds();
            // Последнюю секунду взгляд стоит: ствол обязан дойти до точки под прицелом.
            PC->SetControlRotation(FRotator(0, 22 * FMath::Sin(FMath::Clamp(T - .4f, 0.f, 6.f) * 1.4f), 0));
            const FQuat Now = PC->GetControlRotation().Quaternion().Inverse() * Me()->GetGrip().GetRotation();
            FVector From, Dir;
            Me()->GetLookRay(From, Dir);
            const bool bNear = FVector::Dist(Me()->GetAimPoint(), From) < 900;
            if (T > .4f)
            {
                R->Edges += R->N > 0 && bNear != R->bNear;
                const float Pace = float(FMath::RadiansToDegrees(Now.AngularDistance(R->Was))) / FMath::Max(.001f, Dt);
                if (++R->N > 1 && Pace > R->Fast) { R->Fast = Pace; R->FastAt = T; }
                if (R->N > 2 && FMath::Abs(Pace - R->Pace) * Dt > R->Jolt) { R->Jolt = FMath::Abs(Pace - R->Pace) * Dt; R->JoltAt = T; }
                R->Pace = Pace;
            }
            R->Was = Now;
            R->bNear = bNear;
            if (T < 7.2f) return false;
            // Дуло смотрит туда, куда попадёт пуля.
            const FVector Muzzle = Me()->GetMuzzle(), To = Me()->GetAimPoint();
            R->Miss = float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Me()->GetGrip().GetRotation().GetForwardVector() | (To - Muzzle).GetSafeNormal(), -1., 1.))));
            Check(FString::Printf(TEXT("%s: взгляд мимо столбов, рука не дёргается"), G), R->Edges >= 10 && R->Fast < 60 && R->Miss < 4,
                FString::Printf(TEXT("краёв под прицелом %d, оружие относительно взгляда до %.0f°/с (%.2f с), рывок %.2f° (%.2f с), в покое мимо прицела на %.1f°"), R->Edges, R->Fast, R->FastAt, R->Jolt, R->JoltAt, R->Miss));
            ReleaseAll();
            PC->SetControlRotation(FRotator::ZeroRotator);
            return true;
        });
    }
    {
        TArray<FPlan> Plan = {{.1f, Aim, true}, {2.2f, Aim, false}, {2.6f, Aim, true}};
        for (float T : {.9f, 1.2f, 3.3f}) Click(Plan, T, Fire);
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("Revolver"), TEXT("AK47")})
            Scene(FString::Printf(TEXT("%s: прицел и выстрелы у стены"), G), {G}, Plan, 4, true, nullptr, [this, Box] { const FVector At = Me()->GetActorLocation(); Box(At + FVector(60, 0, 60), FRotator::ZeroRotator, FVector(20, 400, 400)); });
        TArray<FPlan> Squat = {{.1f, EKeys::C, true}, {.5f, Aim, true}, {2.6f, EKeys::W, true}, {3.4f, EKeys::W, false}, {3.8f, EKeys::C, false}, {4.2f, Aim, false}};
        Click(Squat, 1.2f, Fire);
        Click(Squat, 1.5f, Load);
        for (const TCHAR* G : {TEXT("Makarov"), TEXT("C96"), TEXT("AK47")})
            if (Has(G)) for (float Tilt : {20.f, -20.f})
                Scene(FString::Printf(TEXT("%s: присед на склоне %.0f°"), G, Tilt), {G}, Squat, 5, false, nullptr, [this, Box, Tilt]
                {
                    const FVector At = Me()->GetActorLocation();
                    const FRotator Turn(Tilt, 0, 0);
                    Box(At - Turn.Quaternion().GetUpVector() * 100 + FVector(0, 0, 60), Turn, FVector(1600, 600, 100));
                    Me()->SetActorLocation(At + FVector(0, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
                });
    }
    if (!Wanted(FString())) return;
    // Посадка и смерть посреди перезарядки: ни одного нечисла, оружие и магазин убраны, эффекты догорают, на ногах всё как было.
    auto Finite = [this]
    {
        using R = FObolonRiderRig;
        const UObolonRiderFigure* F = Me() ? Me()->GetFigure() : nullptr;
        if (!F) return true;
        for (int32 S = 0; S < 2; ++S) if (F->GetPalm(S).ContainsNaN() || F->GetJoint(R::UpperArm + S * R::Side).ContainsNaN() || F->GetJoint(R::LowerArm + S * R::Side).ContainsNaN()) return false;
        return true;
    };
    auto Busy = [this, Give]
    {
        Wait(.9f, [this, Give] { Give({TEXT("Makarov")}); Key(EKeys::RightMouseButton, true); });
        Then([this] { Key(EKeys::LeftMouseButton, true); }, [](float T) { return T > .1f; });
        Then([this] { Key(EKeys::LeftMouseButton, false); Key(EKeys::R, true); }, [](float T) { return T > .5f; });
    };
    const TSharedRef<TWeakObjectPtr<AObolonHorseCharacter>> Horse = MakeShared<TWeakObjectPtr<AObolonHorseCharacter>>();
    Busy();
    Then([this, Horse]
    {
        Key(EKeys::R, false);
        FActorSpawnParameters How;
        How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        *Horse = GetWorld()->SpawnActor<AObolonHorseCharacter>(Me()->GetActorLocation() + FVector(0, 130, 10), FRotator::ZeroRotator, How);
        Bad = !Me()->Arsenal->IsReloading();
        bAir = Me()->Mount->TryMount(Horse->Get());
    }, [this, Finite](float T) { Bad += !Finite(); return T > 2; });
    Then([this]
    {
        Check(TEXT("Посадка на лошадь посреди перезарядки"), bAir && !Bad && Me()->Mount->IsMounted() && !Me()->IsGunShown() && !Me()->Arsenal->IsReloading(),
            FString::Printf(TEXT("сел %d, ошибок поз %d, оружие видно %d, перезарядка %d"), Me()->Mount->IsMounted(), Bad, Me()->IsGunShown(), Me()->Arsenal->IsReloading()));
        ReleaseAll();
        Me()->Mount->TryDismount();
    }, [this, Finite](float T) { Bad += !Finite(); return T > 2; });
    Then([this, Horse]
    {
        Check(TEXT("После лошади оружие снова в руке"), !Bad && !Me()->Mount->IsRiding() && Me()->IsGunShown(), FString::Printf(TEXT("ошибок поз %d, оружие видно %d"), Bad, Me()->IsGunShown()));
        if (Horse->IsValid()) (*Horse)->Destroy();
    }, [](float) { return true; });
    Busy();
    const TSharedRef<TWeakObjectPtr<AObolonCharacter>> Old = MakeShared<TWeakObjectPtr<AObolonCharacter>>();
    Then([this, Old] { Key(EKeys::R, false); *Old = Me(); Bad = !Me()->Arsenal->IsReloading(); Me()->Stats->Damage(1000); }, [this, Finite](float T) { Bad += !Finite(); return T > 1.5f; });
    Then([this]
    {
        // Упавшее тело оружие несёт само, GetGunPut при этом стоит на месте смерти.
        const double Off = FVector::Dist(Me()->GetGun()->GetComponentLocation(), Me()->GetFistGrip().GetLocation());
        Check(TEXT("Смерть посреди перезарядки: тело падает, оружие осталось в руке, а не в воздухе"), !Bad && (!Me()->IsGunShown() || Off < 6) && Me()->GetFigure()->IsFalling(), FString::Printf(TEXT("ошибок поз %d, оружие видно %d, до ладони %.1f см, частиц %d"), Bad, Me()->IsGunShown(), Off, AObolonFx::Get(Me())->NumBits()));
        ReleaseAll();
    }, [this, Old](float T) { return (Me() && Me() != Old->Get() && T > 2) || T > 6; });
    Then([this, Old] { Check(TEXT("После смерти герой с оружием, эффекты догорели"), Me() && Me() != Old->Get() && Me()->IsGunShown() && AObolonFx::Get(Me())->NumBits() == 0, FString::Printf(TEXT("частиц %d"), AObolonFx::Get(Me())->NumBits())); }, [](float) { return true; });
}
