// Проверка транспорта (этап 9): самокат и лошадь на улице, проверочная трасса в небе, сохранение в поездке.
// Часть проверки города: Tools\MeasureCity.bat, отчёт Saved/CityProbe.txt.
#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonHorse.h"
#include "ObolonMount.h"
#include "ObolonMountAnim.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonReins.h"
#include "ObolonScooter.h"
#include "ObolonStats.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ObolonVan.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ObolonProbeMount
{
    constexpr double Sky = 9000; // верх трассы, см
    UClass* ClassOf(EObolonMountKind K) { return K == EObolonMountKind::Horse ? AObolonHorseCharacter::StaticClass() : AObolonScooterPawn::StaticClass(); }
    const TCHAR* NameOf(EObolonMountKind K) { return K == EObolonMountKind::Horse ? TEXT("Лошадь") : TEXT("Самокат"); }
    /** -ProbeSize=1.08: все проверки лошади — на рослой, 0.92 — на малой. */
    float SizeOf()
    {
        float S = 1;
        FParse::Value(FCommandLine::Get(), TEXT("ProbeSize="), S);
        return S;
    }
    TMap<FName, FString> LookOf(EObolonMountKind K) { return K == EObolonMountKind::Horse ? TMap<FName, FString>{{TEXT("Size"), FString::SanitizeFloat(SizeOf())}} : TMap<FName, FString>(); }
    bool Wanted(EObolonMountKind K) { return AObolonProbe::Part(K == EObolonMountKind::Horse ? TEXT("Horse") : TEXT("Scooter")); }
    const TCHAR* Yes(bool b) { return b ? TEXT("да") : TEXT("нет"); }
    AActor* Find(const UObject* World, FName Id)
    {
        const auto* R = UObolonWorldRegistrySubsystem::Get(World);
        return R ? R->GetCellObjectActor(Id) : nullptr;
    }
    IObolonMountable* Face(const UObject* World, FName Id) { return Cast<IObolonMountable>(Find(World, Id)); }
    FVector2D Spot(const AActor* A) { return A ? FVector2D(A->GetActorLocation()) / 100 : FVector2D::ZeroVector; }
    /** Акторов с этим ID: реестр помечает их тегом. */
    int32 Copies(UWorld* World, FName Id)
    {
        int32 N = 0;
        for (TActorIterator<APawn> It(World); It; ++It) N += !It->IsActorBeingDestroyed() && It->ActorHasTag(Id);
        return N;
    }
}
using ObolonProbeMount::Yes;

FVector AObolonProbe::Track(double X, double Y, double Z) const
{
    const FVector Dir = FRotator(0, -89, 0).Vector(), Side(-Dir.Y, Dir.X, 0);
    return FVector(City->GetPlaces()[0] * 100, ObolonProbeMount::Sky) + Dir * X * 100 + Side * Y * 100 + FVector(0, 0, Z * 100);
}

void AObolonProbe::Brick(double X0, double X1, double Y0, double Y1, double Crest, double Pitch)
{
    AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>();
    A->SetMobility(EComponentMobility::Movable);
    A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    constexpr double Thick = 1; // метр вниз от верха
    A->SetActorScale3D(FVector(X1 - X0, Y1 - Y0, Thick));
    const FRotator Turn(Pitch, -89, 0);
    A->SetActorLocationAndRotation(Track((X0 + X1) / 2, (Y0 + Y1) / 2, Crest) - Turn.Quaternion().GetUpVector() * Thick * 50, Turn);
    Walls.Add(A);
}

bool AObolonProbe::OnFeet() const
{
    const AObolonCharacter* P = Me();
    return P && P->Mount->IsOnFoot() && !P->IsHidden() && P->GetActorEnableCollision() && !P->GetAttachParentActor() && P->bUseControllerRotationYaw
        && PC->GetViewTarget() == P && P->GetCharacterMovement()->IsMovingOnGround();
}

/** W ведёт персонажа: управление вернулось. */
void AObolonProbe::AddWalkCheck(const FString& Name)
{
    Wait(1.f, [this] { ReleaseAll(); Me()->Stats->Refill(); Key(EKeys::W, true); });
    Then([this, Name]
    {
        const float V = Me()->GetVelocity().Size2D();
        Check(Name, V > 300, FString::Printf(TEXT("%.0f см/с"), V));
        ReleaseAll();
    }, [](float T) { return T > .4f; });
}

void AObolonProbe::Mounted(FName Id, EObolonMountKind Kind, double X, double Y, double Z)
{
    ReleaseAll();
    Me()->Mount->Abort();
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    Registry->UnregisterCellObject(Id);
    Me()->SetActorLocation(Track(X - 3, Y, Z + 1), false, nullptr, ETeleportType::TeleportPhysics);
    FObolonCellObject O;
    O.ObjectId = Id;
    O.Category = UObolonMountSubsystem::Category;
    O.ActorClass = ObolonProbeMount::ClassOf(Kind);
    O.Params = ObolonProbeMount::LookOf(Kind);
    O.Transform = FTransform(FRotator(0, -89, 0), Track(X, Y, Z + .9));
    Registry->RegisterCellObject(O);
}

// ---------------------------------------------------------------- Улица

void AObolonProbe::AddMountCycle(EObolonMountKind Kind)
{
    using namespace ObolonProbeMount;
    const FName Id(Kind == EObolonMountKind::Horse ? TEXT("Test.Horse") : TEXT("Test.Scooter"));
    const FString N = FString(NameOf(Kind)) + TEXT(": ");
    const bool bHorse = Kind == EObolonMountKind::Horse;
    auto Now = [](float) { return true; };
    auto Settled = [this](float T) { return (!City->IsHolding() && T > .6f) || Late(T); };
    auto Registry = [this] { return UObolonWorldRegistrySubsystem::Get(this); };
    auto Rides = [this] { return Me()->Mount.Get(); };

    Then([this, Id, Kind]
    {
        const FVector2D P = City->GetPlaces()[0];
        City->PlaceOnFoot(Me(), P - FVector2D(1.7, 0), 0); // сбоку, лицом к транспорту
        UObolonMountSubsystem::Get(this)->Put(Id, ClassOf(Kind), P, -89, NAME_None, 0, LookOf(Kind));
    }, Settled);
    Wait(.3f, [this] { PC->SetControlRotation(FRotator(-25, 0, 0)); });
    Wait(.1f, [this, Id, N, Rides]
    {
        AActor* M = Find(this, Id);
        FObolonInteractionData D;
        const bool bShown = M && ObolonUse::Describe(M, Me(), D);
        Check(N + TEXT("подсказка «Сесть»"), bShown && Me()->FindUsable() == M && D.InteractionType == EObolonInteractionType::Mount && D.bEnabled && Rides()->GetCandidate() == M,
            FString::Printf(TEXT("%s, «%s», причина отказа %d"), *GetNameSafe(Me()->FindUsable()), *D.ActionText.ToString(), int32(Rides()->CanMount(M))));
        // Не целясь: спиной к транспорту он остаётся единственной целью кнопки, пока под прицелом ничего нет.
        PC->SetControlRotation(FRotator(30, 180, 0));
        const AActor* Behind = Me()->FindUsable();
        PC->SetControlRotation(FRotator(-25, 0, 0));
        Check(N + TEXT("можно сесть, не целясь"), Behind == M, GetNameSafe(Behind));
        if (Cast<AObolonHorseCharacter>(M))
        {
            // Прицел на лошади: огонь молчит. Отвёл в сторону — стреляет.
            const int32 Before = Me()->Arsenal->GetShotCount();
            const bool bBar = Me()->Arsenal->IsFireBarred();
            Me()->Arsenal->SetTrigger(true);
            Me()->Arsenal->SetTrigger(false);
            const int32 Aimed = Me()->Arsenal->GetShotCount() - Before;
            const FRotator Was = PC->GetControlRotation();
            PC->SetControlRotation(Was + FRotator(0, 180, 0));
            const bool bAway = !Me()->Arsenal->IsFireBarred();
            Me()->Arsenal->SetTrigger(true);
            Me()->Arsenal->SetTrigger(false);
            const int32 Aside = Me()->Arsenal->GetShotCount() - Before - Aimed;
            PC->SetControlRotation(Was);
            Check(N + TEXT("по лошади не выстрелить"), bBar && !Aimed && bAway && Aside == 1, FString::Printf(TEXT("прицел на лошади: %s, выстрелов %d; в сторону: %d"), Yes(bBar), Aimed, Aside));
        }
        Key(EKeys::RightMouseButton, true);
        Key(EKeys::E, true);
    });
    Wait(.1f, [this, Id, N, Rides]
    {
        AActor* M = Find(this, Id);
        const bool bState = Rides()->GetState() == EObolonMountState::Mounting, bAgain = Rides()->TryMount(M), bLeave = Rides()->TryDismount();
        Check(N + TEXT("во время посадки нельзя сесть ещё раз или сойти"), bState && !bAgain && !bLeave && M && Face(this, Id)->GetSeat()->GetRider() == Me(), FString::Printf(TEXT("состояние %d"), int32(Rides()->GetState())));
        const UObolonRiderFigure* Man = M ? Face(this, Id)->GetSeat()->GetFigure() : nullptr;
        Check(N + TEXT("при посадке в кадре один человек"), Man && Man->IsShown() && !Me()->GetFigure()->IsShown() && CountBodies() == 1, FString::Printf(TEXT("фигур %d"), CountBodies()));
        ReleaseAll();
    });
    Wait(1.2f, [] {});
    Then([this, Id, N, Rides]
    {
        AActor* M = Find(this, Id);
        const IObolonMountable* F = Face(this, Id);
        const FObolonMountSetup S = F ? F->GetSeat()->GetSetup() : FObolonMountSetup();
        const double Off = S.Seat ? FVector::Dist(S.Seat->GetSocketLocation(S.Socket) + S.Offset, Me()->GetActorLocation()) : 999;
        Check(N + TEXT("E, сел: место, коллизия, камера"), M && Rides()->IsMounted() && Me()->GetAttachParentActor() == M && Off < 6 && !Me()->GetActorEnableCollision() && PC->GetViewTarget() == M && !Me()->Arsenal->WantsAim(),
            FString::Printf(TEXT("состояние %d, от седла %.1f см"), int32(Rides()->GetState()), Off));
        FObolonInteractionData Out;
        FText Why;
        const IObolonVehicle* V = Cast<IObolonVehicle>(M);
        if (F) F->GetSeat()->DescribeExit(Out);
        Check(N + TEXT("в седле: подсказка «Сойти», остальные предметы не ищутся"), V && V->CanExitVehicle(Why) && Out.InteractionType == EObolonInteractionType::Dismount && !Me()->FindUsable(), Out.ActionText.ToString());
        if (const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(M))
        {
            const UObolonHorseMotion* Motion = Cast<UObolonHorseMotion>(H->GetMesh()->GetAnimInstance());
            const int32 Clips = Motion ? Motion->GetClipCount() : 0;
            const double Saddle = H->GetMesh()->GetSocketLocation(H->SaddleSocket).Z - H->GetSeat()->GetGround().Z;
            Check(N + TEXT("модель, анимации, седло"), Clips == UObolonHorseMotion::Count && FMath::Abs(Saddle / H->GetSize() - 157.5) < 12.5 && FMath::IsNearlyEqual(H->GetSize(), SizeOf(), .001f), FString::Printf(TEXT("клипов %d из %d, седло на %.0f см. Если клипов 0, откройте проект в редакторе: он импортирует лошадь сам"), Clips, int32(UObolonHorseMotion::Count), Saddle));
        }
        const UObolonRiderFigure* Man = F ? F->GetSeat()->GetFigure() : nullptr;
        Check(N + TEXT("всадник — модель, руки и ноги на местах"), Man && Man->IsSkinned() && Man->GetMiss() < 1.5f, FString::Printf(TEXT("модель: %s, промах до %.1f см. Если модели нет, откройте проект в редакторе: он импортирует её сам"), Yes(Man && Man->IsSkinned()), Man ? Man->GetMiss() : -1.f));
        Check(N + TEXT("в седле один человек"), Man && Man->IsShown() && CountBodies() == 1, FString::Printf(TEXT("фигур %d"), CountBodies()));
        Low = High = 0;
        if (const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(M)) Check(N + TEXT("уздечка и поводья"), H->GetReins() && H->GetReins()->GetLength() > 200 * H->GetSize() && H->GetReins()->GetLength() < 330 * H->GetSize(), FString::Printf(TEXT("ремень %.0f см"), H->GetReins() ? H->GetReins()->GetLength() : 0.f));
        if (const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(M)) Check(N + TEXT("звуки"), H->GetSoundCount() >= 19, FString::Printf(TEXT("%d из 19"), H->GetSoundCount()));
        Mark = Spot(M);
        Count = Me()->Arsenal->GetShotCount();
        Key(EKeys::W, true);
        Key(EKeys::LeftMouseButton, true);
    }, [this, Id](float T)
    {
        // Всадник не отстаёт от седла и на ходу держится за руль или поводья.
        const IObolonMountable* F = Face(this, Id);
        if (const UObolonRiderFigure* Man = F ? F->GetSeat()->GetFigure() : nullptr) High = FMath::Max(High, Man->GetMiss());
        return T > 3;
    });
    Wait(2.f, [this, Id, N, Rides, bHorse]
    {
        const AActor* M = Find(this, Id);
        const double D = FVector2D::Distance(Mark, Spot(M));
        const bool bLeave = Rides()->TryDismount();
        Check(N + TEXT("едет, пешие клавиши молчат"), M && D > (bHorse ? 3 : 7) && Me()->Arsenal->GetShotCount() == Count && FVector2D::Distance(Spot(M), Spot(Me())) < 1,
            FString::Printf(TEXT("%.1f м за 3 с, «%s»"), D, M ? *Face(this, Id)->GetMountStatus().ToString() : TEXT("нет")));
        Check(N + TEXT("на ходу всадник держится"), High < 3, FString::Printf(TEXT("промах ладоней и стоп до %.1f см"), High));
        Check(N + TEXT("на ходу не сойти"), !bLeave && Rides()->IsMounted(), Yes(!bLeave));
        ReleaseAll();
        Key(EKeys::LeftControl, true);
    });
    Wait(1.5f, [this] { ReleaseAll(); Key(EKeys::E, true); });
    Then([this, Id, N]
    {
        ReleaseAll();
        const double D = FVector2D::Distance(Spot(Find(this, Id)), Spot(Me()));
        Check(N + TEXT("E, сошёл рядом"), OnFeet() && Face(this, Id) && !Face(this, Id)->GetSeat()->GetRider() && D > .4 && D < 4, FString::Printf(TEXT("%.1f м, состояние %d"), D, int32(Me()->Mount->GetState())));
    }, Now);
    Then([this, N]
    {
        const UObolonRiderFigure* Man = Me()->GetFigure();
        Check(N + TEXT("сошёл: та же модель пешком, камера за спиной"), Man && Man->IsShown() && Man->IsSkinned() && CountBodies() == 1 && FMath::Abs(Me()->GetLookOffset()) < .1f, FString::Printf(TEXT("фигур %d, смещение камеры %.1f°"), CountBodies(), Me()->GetLookOffset()));
        High = Me()->GetActorRotation().Yaw;
    }, Now);
    // Флаг bUseControllerRotationYaw вернулся (OnFeet), но важнее поведение: стоя мышь крутит камеру, а не героя.
    AddOrbit(60);
    Then([this, N]
    {
        const float Turn = FMath::Abs(FMath::FindDeltaAngleDegrees(High, float(Me()->GetActorRotation().Yaw)));
        Check(N + TEXT("после схода осмотр свободный"), Me()->IsFreeLook() && FMath::Abs(Me()->GetLookOffset()) >= 60 && Turn < .1f, FString::Printf(TEXT("камера ушла на %.0f°, тело на %.2f°"), Me()->GetLookOffset(), Turn));
        FString Note;
        Check(N + TEXT("после схода вид как при обычной ходьбе"), FootView(Note), Note);
        Key(EKeys::RightMouseButton, true);
    }, [](float T) { return T > .9f; });
    Then([this, N]
    {
        Check(N + TEXT("после схода прицел работает"), Me()->Arsenal->IsAiming() && Me()->Arsenal->GetAimAlpha() > .99f && FMath::Abs(Me()->GetLookOffset()) < 1 && Me()->CameraArm->GetAimPart() > .95f, FString::Printf(TEXT("камера у плеча на %.2f, до цели %.1f°"), Me()->CameraArm->GetAimPart(), Me()->GetLookOffset()));
        ReleaseAll();
        PC->SetControlRotation(FRotator(0, High, 0)); // прицел довернул героя лицом к лошади: идти надо туда, куда он встал при сходе
    }, Now);
    AddWalkCheck(N + TEXT("после поездки управление работает"));

    // Много раз подряд.
    Then([this] { Count = Bad = 0; }, Now);
    for (int32 I = 0; I < 5; ++I)
    {
        Then([this, Id] { Me()->Mount->Restore(Find(this, Id)); }, [](float T) { return T > .25f; });
        Then([this] { Bad += !Me()->Mount->IsMounted(); Me()->Mount->TryDismount(); }, [](float T) { return T > .9f; });
        Then([this] { ++Count; Bad += !OnFeet(); }, Now);
    }
    Then([this, N] { Check(N + TEXT("пять посадок подряд"), Bad == 0, FString::Printf(TEXT("%d раз, проблем %d"), Count, Bad)); }, Now);

    // Место в реестре: состояние в память, увели, вернули; потом выгрузка ячейки и возвращение.
    Then([this, Id, N, Registry]
    {
        const IObolonMountable* F = Face(this, Id);
        Mark = Spot(Find(this, Id));
        Saved.Reset();
        const bool bSaved = Registry()->SaveCellStates(Saved);
        if (F) F->GetSeat()->MoveTo(City->GetPlaces()[0], 0);
        const double Away = FVector2D::Distance(Spot(Find(this, Id)), Mark);
        const bool bLoaded = Registry()->LoadCellStates(Saved);
        const double Off = FVector2D::Distance(Spot(Find(this, Id)), Mark);
        Check(N + TEXT("сохранённое место возвращается"), bSaved && bLoaded && F && Away > 2 && Off < .2, FString::Printf(TEXT("увели на %.1f м, после загрузки до места %.2f м"), Away, Off));
        TestCell = UObolonWorldRegistrySubsystem::CellAt(FVector(Mark * 100, 0));
        City->PlaceOnFoot(Me(), City->GetPlaces()[8], 1);
    }, [this, Registry](float T) { return (!City->IsHolding() && !Registry()->IsCellLoaded(TestCell) && T > .5f) || Late(T); });
    Then([this, Id, N, Registry]
    {
        FTransform At;
        const bool bKnown = Registry()->GetObjectPlace(Id, At) && FVector2D::Distance(FVector2D(At.GetLocation()) / 100, Mark) < .5;
        Check(N + TEXT("ячейка выгружена: актора нет, место для карты известно"), !Find(this, Id) && bKnown, Yes(bKnown));
        City->PlaceOnFoot(Me(), Mark + FVector2D(2, 0), 180);
    }, [this, Registry](float T) { return (!City->IsHolding() && Registry()->IsCellLoaded(TestCell) && T > .8f) || Late(T); });
    Then([this, Id, N]
    {
        const double Off = FVector2D::Distance(Spot(Find(this, Id)), Mark);
        const int32 C = Copies(GetWorld(), Id);
        Check(N + TEXT("ячейка загружена снова: на своём месте, один"), Off < .8 && C == 1, FString::Printf(TEXT("до места %.2f м, акторов %d"), Off, C));
    }, Now);
    Then([Registry, Id] { Registry()->UnregisterCellObject(Id); }, Now);
}

// ---------------------------------------------------------------- Камера после падения

bool AObolonProbe::FootView(FString& Note) const
{
    const AObolonCharacter* P = Me();
    if (!P || !PC->PlayerCameraManager) { Note = TEXT("нет камеры"); return false; }
    const FRotator Look = P->GetViewRotation().GetNormalized(), Real = PC->PlayerCameraManager->GetCameraRotation().GetNormalized();
    const double Half = P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Want = FVector(0, 0, P->CameraArm->Height - Half) - Look.Vector() * P->CameraArm->Distance, Is = PC->PlayerCameraManager->GetCameraLocation() - P->GetActorLocation();
    const double Off = FVector::Dist(Want, Is), Turn = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Look.Vector() | Real.Vector(), -1., 1.)));
    Note = FString::Printf(TEXT("до героя %.0f см, выше него на %.0f см, от обычного места %.1f см, взгляд отличается на %.1f°"), Is.Size2D(), Is.Z, Off, Turn);
    return PC->GetViewTarget() == P && Off < 12 && Turn < 1;
}

void AObolonProbe::AddFallCamera()
{
    using namespace ObolonProbeMount;
    static const FName Id(TEXT("Test.Track"));
    /** Что видно на экране за одно падение. */
    struct FSeen { double Near = 1e6, Rush = 0, Quiet = 0; FVector Was = FVector::ZeroVector; int32 Hidden = 0, Twins = 0, Frames = 0, Shut = 0, Longest = 0, Run = 0; float Up = -1, Body = 0; bool bFoot = false; FString First; };
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    // Вперёд по ходу, назад к камере, вбок. Три раза вперёд подряд. Последнее — у стены.
    static const struct { const TCHAR* Name; double Ahead, Aside; bool bWall; } Falls[] = {
        {TEXT("вперёд, первое"), 560, 0, false}, {TEXT("вперёд, второе"), 560, 0, false}, {TEXT("вперёд, третье"), 560, 0, false},
        {TEXT("назад, к камере"), -420, 0, false}, {TEXT("вбок"), 200, 420, false}, {TEXT("у стены"), 500, 0, true}};
    for (const auto& F : Falls)
    {
        const FString N = FString(TEXT("Камера, падение ")) + F.Name + TEXT(": ");
        Then([this, &F]
        {
            Tries = Walls.Num();
            if (F.bWall) { Brick(33, 33.5, -6, 6, 3); Walls.Last()->SetActorScale3D(FVector(.5, 12, 6)); }
            Mounted(Id, EObolonMountKind::Horse, 5, 0);
        }, After(.6f));
        Then([this] { bAir = Me()->Mount->Restore(Find(this, Id)); }, After(.4f));
        Then([this] { Key(EKeys::W, true); }, After(.4f));
        Then([this] { Key(EKeys::LeftShift, true); }, After(.2f));
        Then([this] { Key(EKeys::LeftShift, false); }, After(.2f));
        Then([this] { Key(EKeys::LeftShift, true); }, [this, &F](float T)
        {
            const AActor* M = Find(this, Id);
            return T > 9 || !Me()->Mount->IsMounted() || (!F.bWall && M && FVector::DotProduct(M->GetActorLocation() - Track(0, 0), FRotator(0, -89, 0).Vector()) > 2400);
        });
        Then([this, &F, See]
        {
            *See = FSeen();
            const FVector Dir = FRotator(0, -89, 0).Vector(), Side(-Dir.Y, Dir.X, 0);
            if (Me()->Mount->IsMounted()) Me()->Mount->ThrowOff(Dir * F.Ahead + Side * F.Aside + FVector(0, 0, 200), true);
            ReleaseAll();
        }, [this, See](float T)
        {
            const AObolonCharacter* P = Me();
            const UObolonRiderFigure* Man = P->GetFigure()->IsShown() ? P->GetFigure() : nullptr;
            if (const IObolonMountable* M = Face(this, Id); !Man && M) Man = M->GetSeat()->GetFigure();
            const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
            const bool bFoot = P->Mount->IsOnFoot();
            if (Man && T > .05f)
            {
                See->Near = FMath::Min(See->Near, FVector::Dist(Eye, Man->GetHead()));
                See->Hidden += !Man->IsShown();
                See->Twins += CountBodies() > 1;
                ++See->Frames;
                // На экране ли он: в поле зрения и не за лошадью или стеной.
                const FVector To = Man->GetPose().Hips + FVector(0, 0, 8) - Eye;
                const bool bOut = (To.GetSafeNormal() | PC->PlayerCameraManager->GetCameraRotation().Vector()) < .8 || GetWorld()->LineTraceTestByChannel(Eye, Eye + To, ECC_Visibility, FCollisionQueryParams(TEXT("ObolonProbeSee"), false, P));
                See->Shut += bOut;
                See->Run = bOut ? See->Run + 1 : 0;
                See->Longest = FMath::Max(See->Longest, See->Run);
                if (PC->GetViewTarget() == P) See->Rush = FMath::Max(See->Rush, FVector::Dist(Eye, See->Was));
            }
            if (bFoot && See->Up < 0) { See->Up = T; See->Body = float(P->GetActorRotation().Yaw); FootView(See->First); }
            if (bFoot && See->Up >= 0 && T > See->Up + .02f) See->Quiet = FMath::Max(See->Quiet, FVector::Dist(Eye, See->Was)); // стоит — камера не дёргается
            See->Was = Eye;
            return (See->Up >= 0 && T > See->Up + 1.2f) || T > 9;
        });
        Then([this, &F, N, See]
        {
            Check(N + TEXT("тело всё время видно со стороны"), bAir && See->Frames > 60 && See->Near > (F.bWall ? 60 : 110) && See->Hidden == 0 && See->Twins == 0,
                FString::Printf(TEXT("ближе всего камера к голове %.0f см, кадров без тела %d, с двумя телами %d из %d"), See->Near, See->Hidden, See->Twins, See->Frames));
            Check(N + TEXT("тело на экране, лошадь его не закрывает"), See->Longest < 45 && See->Shut < See->Frames * .25f, FString::Printf(TEXT("закрыт %d кадров из %d, подряд до %d"), See->Shut, See->Frames, See->Longest));
            Check(N + TEXT("переход без скачков"), See->Rush < 60 && See->Quiet < 12, FString::Printf(TEXT("за кадр до %.0f см, после подъёма до %.1f см; встал через %.1f с; первый пеший кадр: %s"), See->Rush, See->Quiet, See->Up, *See->First));
            FString Note;
            const bool bView = FootView(Note);
            Check(N + TEXT("вид как при обычной ходьбе"), OnFeet() && CountBodies() == 1 && Me()->GetFigure()->IsShown() && FMath::Abs(Me()->GetLookOffset()) < 1 && (bView || F.bWall || Me()->CameraArm->GetBack() > Me()->CameraArm->Distance - 40), Note); // над лошадью камера поднимается, но не приближается
            High = Me()->GetViewRotation().Yaw;
        }, [](float) { return true; });
        // Осмотр, прицел и ввод вернулись.
        AddOrbit(70);
        Then([this, N, See]
        {
            Check(N + TEXT("осмотр свободный"), Me()->IsFreeLook() && FMath::Abs(FMath::FindDeltaAngleDegrees(See->Body, float(Me()->GetActorRotation().Yaw))) < .1f, FString::Printf(TEXT("камера ушла на %.0f°"), Me()->GetLookOffset()));
            Key(EKeys::RightMouseButton, true);
        }, After(.9f));
        Then([this, N]
        {
            Check(N + TEXT("прицел работает"), Me()->CameraArm->GetAimPart() > .95f, FString::Printf(TEXT("камера у плеча на %.2f"), Me()->CameraArm->GetAimPart()));
            ReleaseAll();
            // Лошадь убираем: дальше место открытое, и камера обязана вернуться на полную дистанцию.
            UObolonWorldRegistrySubsystem::Get(this)->UnregisterCellObject(Id);
            PC->SetControlRotation(FRotator(-9, 91, 0)); // обратно вдоль трассы, от стены
        }, After(.5f));
        Then([this] { Mark = Spot(Me()); High = Me()->GetViewRotation().Yaw; Key(EKeys::W, true); }, After(1.1f));
        Then([this, N]
        {
            const FVector2D Way = Spot(Me()) - Mark;
            const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(High, float(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)))));
            FString Note;
            const bool bView = FootView(Note);
            Check(N + TEXT("первые шаги: идёт по камере, вид обычный"), Way.Size() > 2.5 && Off < 6 && Me()->GetFigure()->IsShown(), FString::Printf(TEXT("%.1f м, от взгляда %.1f°; %s"), Way.Size(), Off, *Note));
            ReleaseAll();
        }, After(1.2f));
        Then([this, N]
        {
            FString Note;
            Check(N + TEXT("остановился: дистанция полная"), FootView(Note), Note);
            while (Walls.Num() > Tries) Walls.Pop()->Destroy();
        }, After(.2f));
    }
    // Лошадь стоит вплотную за спиной, как после падения: камера не должна оказаться у героя в голове.
    for (const float Off : {110.f, 160.f, 230.f}) for (const float Turn : {0.f, 90.f, 180.f})
    {
        Then([this] { Mounted(Id, EObolonMountKind::Horse, 12, 0); }, After(.6f));
        Then([this, Off, Turn]
        {
            Me()->SetActorLocation(Track(16, 0, .93), false, nullptr, ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-9, -89, 0));
            Me()->ResetView();
            if (AActor* M = Find(this, Id)) M->SetActorLocationAndRotation(Track(16 - (Off + (Turn == 90 ? 0 : 60)) / 100, 0, .87), FRotator(0, -89 + Turn, 0), false, nullptr, ETeleportType::TeleportPhysics);
        }, After(1.2f));
        Then([this, Off, Turn]
        {
            const FVector Is = PC->PlayerCameraManager->GetCameraLocation() - Me()->GetActorLocation();
            Check(FString::Printf(TEXT("Камера, лошадь за спиной в %.0f см, повёрнута на %.0f°"), Off, Turn), Is.Size2D() > 330 && Me()->GetFigure()->IsShown(),
                FString::Printf(TEXT("до героя %.0f см, выше него на %.0f см, герой виден: %s"), Is.Size2D(), Is.Z, Yes(Me()->GetFigure()->IsShown())));
        }, [](float) { return true; });
    }
    Then([this] { UObolonWorldRegistrySubsystem::Get(this)->UnregisterCellObject(Id); }, After(.2f));
}

// ---------------------------------------------------------------- Трасса

void AObolonProbe::AddTrackChecks()
{
    using namespace ObolonProbeMount;
    static const FName Id(TEXT("Test.Track"));
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    // Вдоль трассы, м; поперёк — Side(Track).
    auto Along = [this] { const AActor* M = Find(this, Id); return M ? FVector::DotProduct(M->GetActorLocation() - Track(0, 0), FRotator(0, -89, 0).Vector()) / 100 : -999.; };
    auto Rise = [this] { const IObolonMountable* F = Face(this, Id); return F ? F->GetSeat()->GetGround().Z - Sky : -9999.; };

    Then([this]
    {
        Me()->Mount->Abort();
        Brick(-10, 60, -6, 6, 0);                 // пол
        Brick(15, 22, -5, -2, .12);               // бордюр 12 см
        Brick(27, 35, -5, -2, .69, 10);           // пандус 10°, в конце обрыв
        for (int32 I = 0; I < 7; ++I) Brick(15 + I * .3, 22, 2, 5, .15 * (I + 1)); // лестница
        Brick(45, 46, -6, 6, 3);                  // стена
        Walls.Last()->SetActorScale3D(FVector(1, 12, 6)); // от пола и ниже
        Me()->SetActorLocation(Track(-8, 0, 1), false, nullptr, ETeleportType::TeleportPhysics);
    }, After(.6f));

    for (const EObolonMountKind Kind : {EObolonMountKind::Scooter, EObolonMountKind::Horse})
    {
        if (!Wanted(Kind)) continue;
        const FString N = FString(NameOf(Kind)) + TEXT(": ");
        const bool bHorse = Kind == EObolonMountKind::Horse;
        auto Start = [this, Kind, After](double X, double Y, double Z = 0)
        {
            Then([this, Kind, X, Y, Z] { Mounted(Id, Kind, X, Y, Z); }, After(.5f));
            Then([this] { bAir = Me()->Mount->Restore(Find(this, Id)); }, After(.3f));
        };
        auto Go = [this, bHorse, After](float Seconds)
        {
            Then([this] { Key(EKeys::W, true); }, After(.4f));
            if (!bHorse) Then([this] { Key(EKeys::LeftShift, true); }, After(Seconds));
            else
            {
                // Два нажатия Shift: рысь, галоп.
                Then([this] { Key(EKeys::LeftShift, true); }, After(.2f));
                Then([this] { Key(EKeys::LeftShift, false); }, After(.2f));
                Then([this] { Key(EKeys::LeftShift, true); }, After(Seconds));
            }
        };

        Start(8, -3.5);
        Then([this] { Key(EKeys::W, true); }, [this, Along](float T) { return Along() > 24 || T > 14; });
        Then([this, N, Along] { Check(N + TEXT("бордюр 12 см переезжает"), bAir && Me()->Mount->IsMounted() && Along() > 23, FString::Printf(TEXT("доехал до %.1f м из 24"), Along())); }, [this](float T) { return T > 9; });
        Then([this, N, Along, Rise]
        {
            Check(N + TEXT("пандус 10°, с обрыва не падает"), Me()->Mount->IsMounted() && Rise() > 60 && Along() < 35.6, FString::Printf(TEXT("%.1f м, высота %.0f см"), Along(), Rise()));
            ReleaseAll();
        }, Now);

        Start(10, 3.5);
        Then([this] { Key(EKeys::W, true); }, After(6));
        Then([this, N, Along, Rise]
        {
            Check(N + TEXT("на лестницу не заезжает"), bAir && Along() < 16.2 && Rise() < 40, FString::Printf(TEXT("%.1f м, высота %.0f см"), Along(), Rise()));
            ReleaseAll();
        }, Now);

        Start(5, 0);
        Then([this] { Low = High = 0; Seen.Reset(); }, Now);
        Go(.1f);
        Then([] {}, [this, Along, bHorse](float T)
        {
            if (bHorse && Along() > 32 && Held.Contains(EKeys::W)) ReleaseAll(); // отпустил W заранее: лошадь бережётся сама
            // Упал — клавиши отпущены. Иначе, встав лицом куда лежал, он сам убежал бы вдоль стены за край площадки.
            if (!bHorse && !Me()->Mount->IsMounted() && Held.Contains(EKeys::W)) ReleaseAll();
            const IObolonMountable* F = Face(this, Id);
            if (F) { High = FMath::Max(High, F->GetMountSpeed()); FString Gait; F->GetMountStatus().ToString().Split(TEXT(","), &Gait, nullptr); Seen.Add(Gait); }
            Low = FMath::Max(Low, float(Along()));
            return T > (bHorse ? 11 : 14);
        });
        if (bHorse) Then([this, N, Along]
        {
            Check(N + TEXT("шаг, рысь и галоп"), Seen.Contains(TEXT("Шаг")) && Seen.Contains(TEXT("Рысь")) && Seen.Contains(TEXT("Галоп")), FString::Printf(TEXT("%s; до %.0f км/ч"), *FString::Join(Seen, TEXT(", ")), High * .036f));
            Check(N + TEXT("отпустил W: перед стеной останавливается"), Me()->Mount->IsMounted() && Low < 44.2f && Low > 34 && Face(this, Id) && FMath::Abs(Face(this, Id)->GetMountSpeed()) < 5, FString::Printf(TEXT("%.1f м, стена на 45"), Low));
            ReleaseAll();
        }, Now);
        else
        {
            Then([this, N, Along]
            {
                const AObolonScooterPawn* S = Cast<AObolonScooterPawn>(Find(this, Id));
                const float Limit = S ? S->Movement->MaxSpeed : 0;
                Check(N + TEXT("предел скорости"), High > Limit * .95f && High <= Limit + 1, FString::Printf(TEXT("%.1f км/ч из %.1f"), High * .036f, Limit * .036f));
                const double Man = FVector::DotProduct(Me()->GetActorLocation() - Track(0, 0), FRotator(0, -89, 0).Vector()) / 100;
                Check(N + TEXT("сильный удар: игрок упал, сквозь стену не прошёл"), OnFeet() && S && S->IsToppled() && Low < 44.5f && Low > 40 && Man > 40 && Man < 45, FString::Printf(TEXT("самокат на %.1f м, игрок на %.1f м, стена на 45"), Low, Man));
                ReleaseAll();
                PC->SetControlRotation(FRotator(0, 91, 0)); // от стены
            }, Now);
            AddWalkCheck(N + TEXT("после падения управление работает"));
            Then([] {}, After(.8f));
            Then([this, N] { FString Note; Check(N + TEXT("после падения вид как при обычной ходьбе"), FootView(Note), Note); }, Now);

            // Износ: четыре удара на полном ходу подряд, самокат один и тот же.
            auto Scooter = [this] { return Cast<AObolonScooterPawn>(Find(this, Id)); };
            Then([this] { Mounted(Id, EObolonMountKind::Scooter, 25, 0); }, After(.8f));
            Then([this, N, Scooter]
            {
                const AObolonScooterPawn* S = Scooter();
                Check(N + TEXT("звуки"), S && S->GetSoundCount() == 14, FString::Printf(TEXT("%d из 14. Если 0, откройте проект в редакторе: он импортирует их сам"), S ? S->GetSoundCount() : 0));
                High = 0;
                Mark = FVector2D::ZeroVector; // искр: у целого, у побитого
                Seen.Reset();
            }, Now);
            for (int32 I = 0; I < 4; ++I)
            {
                Then([this, Scooter]
                {
                    AObolonScooterPawn* S = Scooter();
                    if (!S) return;
                    S->HaltMount();
                    S->SetActorLocationAndRotation(Track(25, 0) + FVector(0, 0, S->GetSeat()->FootOffset), FRotator(0, -89, 0), false, nullptr, ETeleportType::TeleportPhysics);
                    Me()->Stats->Refill();
                    bAir = Me()->Mount->Restore(S);
                }, After(.6f));
                Then([this] { Key(EKeys::W, true); Key(EKeys::LeftShift, true); }, [this, I, Scooter](float T)
                {
                    const AObolonScooterPawn* S = Scooter();
                    if (S && S->Movement->IsPulling())
                    {
                        double& Most = I == 0 ? Mark.X : Mark.Y;
                        Most = FMath::Max(Most, double(AObolonFx::Get(this)->NumBits() + AObolonFx::Get(this)->NumPuffs()));
                        High = FMath::Max(High, S->GetMotorLoudness());
                    }
                    return !Me()->Mount->IsMounted() || T > 10;
                });
                Then([this, Scooter] { ReleaseAll(); if (const AObolonScooterPawn* S = Scooter()) Seen.Add(FString::Printf(TEXT("%.0f %%"), S->GetWear() * 100)); }, [this](float T) { return (OnFeet() && T > .5f) || T > 8; });
            }
            Then([this, N, Scooter]
            {
                AObolonScooterPawn* S = Scooter();
                Check(N + TEXT("мотор слышно на ходу"), High > .2f, FString::Printf(TEXT("громкость %.2f"), High));
                Check(N + TEXT("целый не искрит, побитый искрит при разгоне"), Mark.X == 0 && Mark.Y > 3, FString::Printf(TEXT("частиц у целого %.0f, у побитого %.0f"), Mark.X, Mark.Y));
                FObolonInteractionData D;
                const bool bDead = S && S->GetWearStage() == EObolonScooterWear::Dead, bShut = S && ObolonUse::Describe(S, Me(), D) && !D.bEnabled;
                Check(N + TEXT("после четырёх ударов заглох, сесть нельзя"), OnFeet() && bDead && bShut && !Me()->Mount->Restore(S) && S->Movement->GetTopSpeed() == 0, FString::Printf(TEXT("износ по ударам: %s, «%s»"), *FString::Join(Seen, TEXT(", ")), *D.FailureText.ToString()));
                auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
                Saved.Reset();
                const bool bSaved = Registry->SaveCellStates(Saved);
                if (S) S->SetWear(0);
                const bool bLoaded = Registry->LoadCellStates(Saved);
                S = Scooter();
                Check(N + TEXT("износ сохраняется"), bSaved && bLoaded && S && S->GetWearStage() == EObolonScooterWear::Dead, FString::Printf(TEXT("после загрузки %.0f %%"), S ? S->GetWear() * 100 : -1.f));
                if (S) S->SetWear(0);
            }, After(.6f));
            Then([this, N, Scooter]
            {
                AObolonScooterPawn* S = Scooter();
                Check(N + TEXT("починенный снова едет"), S && Me()->Mount->Restore(S) && S->Movement->GetTopSpeed() == S->Movement->MaxSpeed, Yes(S && S->GetSeat()->bUsable));
                Me()->Mount->Abort();
            }, After(.3f));
        }

        // Прыжок на месте.
        Start(5, 0);
        Then([this] { High = 0; bAir = Me()->Mount->IsMounted(); Key(EKeys::SpaceBar, true); }, [this, Rise](float T) { High = FMath::Max(High, float(Rise())); return T > .25f; });
        Then([this] { bAir = bAir && !Me()->Mount->TryDismount(); }, [this, Rise](float T) { High = FMath::Max(High, float(Rise())); return T > 1.2f; });
        Then([this, N, Rise, bHorse]
        {
            const AObolonScooterPawn* S = Cast<AObolonScooterPawn>(Find(this, Id));
            const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(Find(this, Id));
            const float Want = bHorse ? (H ? H->JumpHeight : 0) : S ? S->Movement->JumpHeight : 0;
            Check(N + TEXT("прыжок на месте, в воздухе не сойти"), bAir && Me()->Mount->IsMounted() && Want > 0 && FMath::Abs(High - Want) < Want * .12f && FMath::Abs(Rise()) < 4, FString::Printf(TEXT("%.0f см из %.0f, после прыжка %.0f см, не сошёл: %s"), High, Want, Rise(), Yes(bAir)));
            ReleaseAll();
        }, Now);

        // Узкий проход с ямой: съехать в неё можно, а выехать — только прыжком. Отдельный мостик в 12 м над трассой.
        constexpr double Deck = 12;
        const double Long = bHorse ? 3.5 : 2, Deep = bHorse ? .6 : .25, Half = bHorse ? .8 : .6;
        Then([this, Long, Deep, Half]
        {
            Tries = Walls.Num();
            Brick(-2, 10, -2, 2, Deck);
            Brick(10, 10 + Long, -2, 2, Deck - Deep);
            Brick(10 + Long, 32, -2, 2, Deck);
            for (double Side : {-1., 1.})
            {
                Brick(7, 13 + Long, Side * (Half + .1) - .1, Side * (Half + .1) + .1, Deck + 3);
                Walls.Last()->SetActorScale3D(Walls.Last()->GetActorScale3D() * FVector(1, 1, 6));
            }
        }, After(.3f));
        Start(10 + Long / 2, 0, Deck);
        Then([this] { Key(EKeys::W, true); }, After(2));
        Then([this, Along, Long] { bAir = Me()->Mount->IsMounted() && Along() < 10 + Long; }, [this, Along, Long](float T)
        {
            const bool bPress = FMath::Fmod(T, 1.3f) < .15f;
            if (bPress != Held.Contains(EKeys::SpaceBar)) Key(EKeys::SpaceBar, bPress);
            return Along() > 11.5 + Long || T > 9;
        });
        Then([this, N, Along, Rise, Long]
        {
            Check(N + TEXT("из ямы в узком проходе выбирается прыжком"), bAir && Me()->Mount->IsMounted() && Along() > 11.5 + Long, FString::Printf(TEXT("%.1f м, край ямы на %.1f, высота %.0f см, без прыжка держала: %s"), Along(), 10 + Long, Rise() - Deck * 100, Yes(bAir)));
            ReleaseAll();
            Me()->Mount->Abort();
            Me()->SetActorLocation(Track(-8, 0, 1), false, nullptr, ETeleportType::TeleportPhysics);
            while (Walls.Num() > Tries) Walls.Pop()->Destroy();
        }, After(.3f));

        if (bHorse)
        {
            Then([this] { Tries = Walls.Num(); Brick(30, 30.2, -1.5, 1.5, .8); }, After(.3f));
            Start(5, 0);
            Go(.1f);
            Then([] {}, [Along](float T) { return Along() > 25.8 || T > 12; });
            Then([this] { Key(EKeys::SpaceBar, true); }, After(1.1f));
            Then([this, N, Along, Rise]
            {
                Check(N + TEXT("забор 80 см перепрыгивает"), bAir && Me()->Mount->IsMounted() && Along() > 31.5 && FMath::Abs(Rise()) < 5, FString::Printf(TEXT("%.1f м, забор на 30, высота %.0f см"), Along(), Rise()));
                ReleaseAll();
                while (Walls.Num() > Tries) Walls.Pop()->Destroy();
            }, After(.3f));
        }

        if (bHorse) AddFallCamera();

        // Падение: в стену на галопе и прыжком на забор, который не перелететь.
        if (bHorse) for (const bool bJump : {false, true})
        {
            const FString What = N + (bJump ? TEXT("прыжок на забор 1,6 м: ") : TEXT("галопом в стену: "));
            const double Stop = bJump ? 30 : 45;
            Then([this, bJump]
            {
                Tries = Walls.Num();
                if (bJump) { Brick(30, 30.2, -4, 4, 1.6); Walls.Last()->SetActorScale3D(FVector(.2, 8, 3)); }
            }, After(.3f));
            Start(5, 0);
            Then([this] { Low = 0; Mark = FVector2D::ZeroVector; }, Now);
            Go(.1f);
            if (bJump) Then([] {}, [Along](float T) { return Along() > 25.5 || T > 12; });
            Then([this, bJump] { if (bJump) Key(EKeys::SpaceBar, true); }, [this, Along](float T)
            {
                Low = FMath::Max(Low, float(Along()));
                return !Me()->Mount->IsMounted() || T > 10;
            });
            Then([this, What, Stop]
            {
                const IObolonMountable* F = Face(this, Id);
                const AActor* M = Find(this, Id);
                bAir = F && F->IsMountDown() && Me()->Mount->IsWatchingFall() && PC->GetViewTarget() == Me() && !Me()->Mount->TryMount(Find(this, Id));
                Check(What + TEXT("упали оба, видно со стороны, сквозь преграду не прошли"), bAir && Low > Stop - 4 && Low < Stop - 1, FString::Printf(TEXT("лошадь на %.1f м, преграда на %.0f, состояние игрока %d"), Low, Stop, int32(Me()->Mount->GetState())));
                ReleaseAll();
            }, [this, Along, bJump](float T)
            {
                // Самая дальняя точка тел: руки, головы, копыта не заходят за преграду.
                const FVector Dir = FRotator(0, -89, 0).Vector(), Zero = Track(0, 0);
                // Через низкий забор рослая лошадь свешивает шею и голову: это не дыра. Голову проверяет стена.
                auto Far = [&](const FObolonRagdoll& Body)
                {
                    double Most = 0;
                    for (int32 I = 0; I < Body.Num(); ++I) if (!bJump || I < FObolonHorseBody::NeckMid || I > FObolonHorseBody::Nose) Most = FMath::Max(Most, (FVector::DotProduct(Body.GetNode(I) - Zero, Dir) + Body.GetSize(I)) / 100);
                    return Most;
                };
                if (const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(Find(this, Id)))
                {
                    Mark.Y = FMath::Max(Mark.Y, Far(H->GetFall()));
                    if (const UObolonRiderFigure* Man = H->GetSeat()->GetFigure()) Mark.X = FMath::Max(Mark.X, Far(Man->GetFall()));
                }
                return T > 4.8f;
            });
            Then([this, What, Stop, bJump]
            {
                // За низкий забор всадник может перелететь: проверяем только стену.
                Check(What + TEXT("тела отбились от преграды, а не вошли в неё"), Mark.X > 1 && Mark.Y > 1 && Mark.Y < Stop + .03 && (bJump || Mark.X < Stop + .03), FString::Printf(TEXT("дальше всего всадник %.2f м, лошадь %.2f м, преграда %.0f"), Mark.X, Mark.Y, Stop));
            }, Now);
            Then([this, What] { Check(What + TEXT("игрок поднялся"), OnFeet() && !Me()->Mount->IsWatchingFall() && CountBodies() == 1, FString::Printf(TEXT("состояние %d, фигур в кадре %d"), int32(Me()->Mount->GetState()), CountBodies())); }, After(3));
            Then([this, What, Stop]
            {
                const IObolonMountable* F = Face(this, Id);
                double Z = -1e6;
                const bool bFloor = F && F->GetSeat()->FindFloor(F->GetSeat()->GetGround(), 40, 40, Z);
                Check(What + TEXT("лошадь встала, снова можно сесть"), F && !F->IsMountDown() && bFloor && FMath::Abs(Z - F->GetSeat()->GetGround().Z) < 5 && Me()->Mount->Restore(Find(this, Id)), Yes(F && !F->IsMountDown()));
                const AActor* H = Find(this, Id);
                const double Nose = H ? FVector::DotProduct(H->GetActorLocation() + H->GetActorForwardVector() * 158 - Track(0, 0), FRotator(0, -89, 0).Vector()) / 100 : 1e6;
                Check(What + TEXT("морда не в преграде"), Nose < Stop, FString::Printf(TEXT("морда на %.2f м, преграда на %.0f"), Nose, Stop));
                Me()->Mount->Abort();
                while (Walls.Num() > Tries) Walls.Pop()->Destroy();
            }, After(.3f));
        }

        // Выйти некуда, потом есть куда.
        Start(5, 0);
        Then([this]
        {
            const IObolonMountable* F = Face(this, Id);
            const FVector S = F ? F->GetSeat()->HalfSize / 100 : FVector(1);
            Tries = Walls.Num();
            Brick(5 - S.X - .4, 5 - S.X - .2, -2, 2, 3);
            Brick(5 + S.X + .2, 5 + S.X + .4, -2, 2, 3);
            Brick(3, 7, -S.Y - .4, -S.Y - .2, 3);
            Brick(3, 7, S.Y + .2, S.Y + .4, 3);
            for (int32 I = Tries; I < Walls.Num(); ++I) Walls[I]->SetActorScale3D(Walls[I]->GetActorScale3D() * FVector(1, 1, 4)); // до самого пола
        }, After(.3f));
        Then([this, N]
        {
            const bool bLeave = Me()->Mount->TryDismount();
            Check(N + TEXT("сойти некуда: остаётся в седле"), bAir && !bLeave && Me()->Mount->IsMounted(), Yes(!bLeave));
            while (Walls.Num() > Tries) Walls.Pop()->Destroy();
        }, After(.3f));
        Then([this] { Brick(3, 7, -1.1, -.9, 3); Walls.Last()->SetActorScale3D(FVector(4, .2, 4)); }, After(.3f)); // стена только слева
        Then([this] { Me()->Mount->TryDismount(); }, After(1));
        Then([this, N]
        {
            Check(N + TEXT("у стены сходит на свободную сторону"), OnFeet(), Yes(OnFeet()));
            Walls.Pop()->Destroy();
        }, Now);

        // Транспорт исчезает в поездке.
        Start(5, 0);
        Then([this] { if (AActor* M = Find(this, Id)) M->Destroy(); }, After(2));
        Then([this, N] { Check(N + TEXT("уничтожен в поездке: игрок на ногах"), bAir && OnFeet(), FString::Printf(TEXT("был в седле: %s, состояние %d"), Yes(bAir), int32(Me()->Mount->GetState()))); }, Now);
        AddWalkCheck(N + TEXT("после потери транспорта управление работает"));
    }

    // Исчезает, пока игрок садится.
    if (Wanted(EObolonMountKind::Scooter))
    {
    Then([this] { Mounted(Id, EObolonMountKind::Scooter, 5, 0); Me()->SetActorLocation(Track(5, -1.2, 1), false, nullptr, ETeleportType::TeleportPhysics); }, After(.8f));
    Then([this] { bAir = Me()->Mount->TryMount(Find(this, Id)); }, After(.1f));
    Then([this]
    {
        bAir &= Me()->Mount->GetState() == EObolonMountState::Mounting;
        if (AActor* M = Find(this, Id)) M->Destroy();
    }, After(2));
    Then([this] { Check(TEXT("Посадка прервана: игрок на ногах"), bAir && OnFeet(), FString::Printf(TEXT("посадка шла: %s, состояние %d"), Yes(bAir), int32(Me()->Mount->GetState()))); }, Now);
    AddWalkCheck(TEXT("После прерванной посадки управление работает"));
    }
    Then([this]
    {
        for (AStaticMeshActor* A : Walls) if (A) A->Destroy();
        Walls.Reset();
        UObolonWorldRegistrySubsystem::Get(this)->UnregisterCellObject(Id);
    }, Now);
}

// ---------------------------------------------------------------- Сохранение в поездке

void AObolonProbe::AddSaveChecks()
{
    using namespace ObolonProbeMount;
    // Только в отдельный слот: сохранение игрока не трогаем.
    FString Slot;
    if (!FParse::Value(FCommandLine::Get(), TEXT("ObolonSlot="), Slot)) return;
    auto Now = [](float) { return true; };
    auto Settled = [this](float T) { return (!City->IsHolding() && T > .8f) || Late(T); };
    for (const EObolonMountKind Kind : {EObolonMountKind::Scooter, EObolonMountKind::Horse})
    {
        if (!Wanted(Kind)) continue;
        const FName Id(Kind == EObolonMountKind::Horse ? TEXT("Test.SaveHorse") : TEXT("Test.SaveScooter"));
        const FString N = FString(NameOf(Kind)) + TEXT(": ");
        Then([this, Id, Kind]
        {
            const FVector2D P = City->GetPlaces()[0];
            City->PlaceOnFoot(Me(), P - FVector2D(1.7, 0), 0);
            UObolonMountSubsystem::Get(this)->Put(Id, ClassOf(Kind), P, -89, NAME_None, 0, LookOf(Kind));
        }, Settled);
        Then([this, Id] { Me()->Mount->Restore(Find(this, Id)); }, [](float T) { return T > .5f; });
        Then([this, Id]
        {
            Mark = Spot(Find(this, Id));
            AObolonPlayer* Player = Cast<AObolonPlayer>(PC);
            bAir = Me()->Mount->IsMounted() && Player && Player->SaveGame();
            Me()->Mount->Abort();
            if (const IObolonMountable* F = Face(this, Id)) F->GetSeat()->MoveTo(City->GetPlaces()[1], 0); // увели в другой конец района
            bAir = bAir && Player->LoadGame();
        }, [this, Settled](float T) { return (Settled(T) && Me()->Mount->IsMounted()) || Late(T); });
        Then([this, Id, N]
        {
            const AActor* M = Find(this, Id);
            const double Off = FVector2D::Distance(Spot(M), Mark);
            const int32 C = Copies(GetWorld(), Id);
            Check(N + TEXT("сохранился в поездке, загрузился в седле"), bAir && M && Me()->Mount->GetMount() == M && Me()->Mount->IsMounted() && PC->GetViewTarget() == M && Off < 2 && C == 1, FString::Printf(TEXT("до места %.2f м, акторов %d"), Off, C));
            Me()->Mount->TryDismount();
        }, [](float T) { return T > 1.2f; });
        Then([this, N] { Check(N + TEXT("после загрузки сходит"), OnFeet(), Yes(OnFeet())); }, Now);
        Then([this, Id] { UObolonWorldRegistrySubsystem::Get(this)->UnregisterCellObject(Id); }, Now);
    }
}

void AObolonProbe::AddMountChecks()
{
    using namespace ObolonProbeMount;
    if (Part(TEXT("City"))) AddSpotChecks();
    // Машина стоит у места 1, где идут проверки транспорта: уводим, чтобы кнопка не сажала в неё.
    Then([this] { if (City->GetCar()) City->GetCar()->SetAt(City->GetPlaces()[1], 0); }, [](float) { return true; });
    for (const EObolonMountKind Kind : {EObolonMountKind::Scooter, EObolonMountKind::Horse}) if (Wanted(Kind)) AddMountCycle(Kind);
    if (Part(TEXT("Car"))) AddCarChecks();
    if (Part(TEXT("Scooter")) || Part(TEXT("Horse"))) { AddTrackChecks(); AddSaveChecks(); }
    if (Part(TEXT("Hitching"))) AddHitchChecks();
    if (Part(TEXT("Parking"))) AddParkingChecks();
    if (Part(TEXT("Terrain"))) AddTerrainChecks();
    if (Part(TEXT("Climb"))) AddCityClimbs();
    if (Part(TEXT("Armory"))) AddArmoryChecks();
    if (Part(TEXT("Combat"))) AddCombatChecks();
    if (Part(TEXT("Bag"))) AddBagChecks();
    if (FString One; FParse::Value(FCommandLine::Get(), TEXT("ProbePart="), One) && One == TEXT("OldSave")) AddOldSaveChecks(); // только по просьбе: нужен файл
    if (Part(TEXT("Trade"))) AddTradeChecks();
    if (Part(TEXT("Smoke"))) AddSmokeChecks();
    if (Part(TEXT("Death"))) AddDeathChecks();
    if (Part(TEXT("Stealth"))) AddStealthChecks();
    if (Part(TEXT("Map"))) AddMapChecks();
    if (Part(TEXT("Sound"))) AddSoundChecks();
    if (Part(TEXT("Card"))) AddCardChecks();
    if (Part(TEXT("Facing"))) AddFacingChecks();
    if (Part(TEXT("Wind"))) AddWindCityChecks();
    if (Part(TEXT("Kiosk"))) AddKioskChecks();
    if (Part(TEXT("Drunk"))) AddDrunkChecks();
    if (Part(TEXT("Face"))) AddFaceChecks();
    if (Part(TEXT("Walk"))) AddRouteWalks();
    if (Part(TEXT("Raid"))) AddRaidChecks();
    if (Part(TEXT("Fists"))) AddFistChecks();
    if (Part(TEXT("Pass"))) AddPassChecks();
    for (const TCHAR* Way : {TEXT(""), TEXT("Night"), TEXT("Day")}) if (Part(*(FString(TEXT("Outpost")) + Way))) AddOutpostChecks(Way);
    if (Part(TEXT("Outposts"))) AddPlaceChecks();
    Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89); }, [this](float T) { return (!City->IsHolding() && T > .5f) || Late(T); });
}

/** Транспорт из списка мест в DefaultGame.ini. */
void AObolonProbe::AddSpotChecks()
{
    using namespace ObolonProbeMount;
    Then([this]
    {
        int32 Cars = 0, Known = 0;
        for (TActorIterator<AObolonVan> It(GetWorld()); It; ++It) ++Cars;
        const AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
        Check(TEXT("Машина в городе одна, игрок появляется пешком"), Cars == 1 && Mode && Mode->DefaultPawnClass.Get() == AObolonCharacter::StaticClass(), FString::Printf(TEXT("машин %d"), Cars));

        // Транспорт из списка мест: все записи есть, ближние стоят на земле и доступны.
        const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
        const auto* Mounts = UObolonMountSubsystem::Get(this);
        int32 Live = 0, Wrong = 0;
        for (const FObolonMountSpot& S : Mounts->Spots)
        {
            FTransform At;
            Known += Registry->GetObjectPlace(S.Id, At);
            const AActor* A = Registry->GetCellObjectActor(S.Id);
            const IObolonMountable* M = Cast<IObolonMountable>(A);
            if (!M) continue;
            ++Live;
            const FVector G = M->GetSeat()->GetGround();
            double Z = 0;
            const bool bOk = City->Allows(FVector2D(G) / 100) && M->GetSeat()->FindFloor(G, 40, 40, Z) && FMath::Abs(Z - G.Z) < 12;
            Wrong += !bOk;
            if (!bOk) UE_LOG(LogTemp, Warning, TEXT("ObolonProbe bad mount %s at %s, floor %.0f"), *S.Id.ToString(), *G.ToString(), Z);
        }
        Check(TEXT("Самокаты и лошади в городе"), Mounts->Spots.Num() > 0 && Known == Mounts->Spots.Num() && Live > 0 && !Wrong, FString::Printf(TEXT("мест %d, известно %d, сейчас стоят %d, плохих %d"), Mounts->Spots.Num(), Known, Live, Wrong));
    }, [](float) { return true; });
    // Дальние лошади: ячейки только что загружены, коллизия земли появляется позже.
    static const TCHAR* Far[] = {TEXT("Mount.Horse.02"), TEXT("Mount.Horse.04"), TEXT("Mount.Horse.05")}; // у мест 7, 8, 9
    for (int32 I = 0; I < 3; ++I)
    {
        const int32 Place = 6 + I;
        const FName Id(Far[I]);
        Then([this, Place] { City->PlaceOnFoot(Me(), City->GetPlaces()[Place], 0); }, [this](float T) { return (!City->IsHolding() && T > 3) || Late(T); });
        Then([this, Id]
        {
            const IObolonMountable* M = Face(this, Id);
            const FVector G = M ? M->GetSeat()->GetGround() : FVector::ZeroVector;
            double Z = -1e6;
            const bool bFloor = M && M->GetSeat()->Settle() && M->GetSeat()->FindFloor(G, 40, 40, Z);
            Check(FString(TEXT("Стоит на земле: ")) + Id.ToString(), bFloor && FMath::Abs(Z - G.Z) < 12, FString::Printf(TEXT("актор: %s, пол найден: %s, до пола %.1f см"), Yes(M != nullptr), Yes(bFloor), bFloor ? G.Z - Z : 0.));
        }, [](float) { return true; });
    }
}
