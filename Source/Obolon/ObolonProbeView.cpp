#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonDummy.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"

/**
 * Вид от третьего лица на тестовой площадке: обзор вокруг героя, движение по камере, плечо, доворот к цели, препятствия, шаги.
 * Мышь и клавиши настоящие, поэтому проверяется весь путь: ввод, контроллер, тело, штанга, камера.
 */
namespace ObolonProbeView
{
    constexpr float ViewPad = 5000, ViewStart = -7000; // верх площадки и место героя, как в ObolonProbe.cpp
    float ViewTurn(const AActor* A, float From) { return FMath::FindDeltaAngleDegrees(From, float(A->GetActorRotation().Yaw)); }
}
using namespace ObolonProbeView;

int32 AObolonProbe::CountBodies() const
{
    int32 N = 0;
    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
        It->ForEachComponent<UObolonRiderFigure>(false, [&N](const UObolonRiderFigure* F) { N += F->IsShown(); });
    return N;
}

void AObolonProbe::Mouse(float X)
{
    PC->InputKey(FInputKeyParams(EKeys::MouseX, double(X), 1.f / 60, 1));
}

/** Настоящей мышью обводит камеру вокруг стоящего героя, пока она не отойдёт на Degrees. Меньше нуля — влево. */
void AObolonProbe::AddOrbit(float Degrees)
{
    Then([] {}, [this, Degrees](float T)
    {
        if (FMath::Abs(Me()->GetLookOffset()) >= FMath::Abs(Degrees) || T > 6) return true;
        Mouse(Degrees < 0 ? -30 : 30);
        return false;
    });
}

void AObolonProbe::AddViewChecks()
{
    auto Offset = [this] { return Me()->GetLookOffset(); };
    // Насколько камера впереди героя и насколько правее, см.
    auto Ahead = [this] { return float((PC->PlayerCameraManager->GetCameraLocation() - Me()->GetActorLocation()) | Me()->GetActorForwardVector()); };

    Wait(1, [this] { Layout(0, 0); Dummy->SetActorLocation(FVector(-600, 1500, ViewPad)); Place(ViewStart); });
    Then([this, Ahead, Offset]
    {
        const UObolonRiderFigure* F = Me()->GetFigure();
        Check(TEXT("Герой виден, это SK_Rider"), F && F->IsShown() && F->IsSkinned() && CountBodies() == 1, FString::Printf(TEXT("модель: %d, фигур в кадре %d. Если модели нет, откройте проект в редакторе: он импортирует её сам"), F && F->IsSkinned(), CountBodies()));
        Check(TEXT("Старт: камера за спиной по центру"), Ahead() < -300 && FMath::Abs(Offset()) < .1f && FMath::Abs(Me()->CameraArm->GetSide()) < 1, FString::Printf(TEXT("%.0f см позади, в сторону %.1f см"), -Ahead(), Me()->CameraArm->GetSide()));
    }, [](float) { return true; });

    // Осмотр кругом, стоя и в приседе: тело не поворачивается, ракурс сам не уходит.
    for (bool bLow : {false, true})
    {
        const FString N = bLow ? TEXT("Осмотр в приседе") : TEXT("Осмотр стоя");
        Wait(.8f, [this, bLow] { Place(ViewStart); if (bLow) Key(EKeys::C, true); });
        AddOrbit(170);
        Then([this, Offset] { High = Offset(); Low = 0; }, [this, N, Ahead, Offset](float T)
        {
            Low = FMath::Max(Low, FMath::Abs(ViewTurn(Me(), 0)));
            if (T < 5) return false;
            const float Moved = FVector::Dist2D(Me()->GetActorLocation(), FVector(ViewStart, 0, 0));
            Check(N, Low < .1f && Moved < 1 && FMath::Abs(High) >= 170 && FMath::Abs(Offset() - High) < .1f && Ahead() > 250 && Me()->GetFigure()->IsShown() && Me()->GetFigure()->GetMiss() < 1.5f,
                FString::Printf(TEXT("камера в %.0f° от спины, через 5 с в %.0f°, перед лицом %.0f см; тело повернулось на %.2f°, промах рук и ног %.2f см"), High, Offset(), Ahead(), Low, Me()->GetFigure()->GetMiss()));
            return true;
        });
    }

    // Идёт туда, куда смотрела камера до нажатия: и первым шагом, и через секунду. Взгляд в мире на месте, тело доворачивается лицом по ходу.
    static const struct { const TCHAR* Name; FKey A, B; float Way; } Ways[] = {
        {TEXT("W"), EKeys::W, EKeys::W, 0}, {TEXT("S"), EKeys::S, EKeys::S, 180}, {TEXT("A"), EKeys::A, EKeys::A, -90}, {TEXT("D"), EKeys::D, EKeys::D, 90},
        {TEXT("W и D"), EKeys::W, EKeys::D, 45}, {TEXT("W и A"), EKeys::W, EKeys::A, -45}, {TEXT("S и D"), EKeys::S, EKeys::D, 135}};
    struct FTrip { float View = 0, First = 0, Drift = 0, Left = 0, Aside = 0; bool bMoved = false; };
    const TSharedRef<FTrip> Go = MakeShared<FTrip>();
    auto Heading = [](const FVector& D) { return float(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X))); };
    auto Follow = [this, Go, Heading, Offset](const TCHAR* Name, FKey A, FKey B, float Way, float Side, bool bLow)
    {
        Wait(.7f, [this, bLow] { Place(ViewStart); if (bLow) Key(EKeys::C, true); });
        if (Side != 0) AddOrbit(Side);
        Then([this, Go, A, B, Way, Offset] { *Go = FTrip(); Go->View = float(Me()->GetViewRotation().Yaw); Go->Left = FRotator::NormalizeAxis(Offset() + Way); Bad = 0; AirTime = 0; Key(A, true); if (B != A) Key(B, true); },
            [this, Go, Heading, Offset, Name, Way, Side, bLow](float T)
        {
            const FVector D = Me()->GetActorLocation() - FVector(ViewStart, 0, 0);
            const float Now = FRotator::NormalizeAxis(Offset() + Way), Want = Go->View + Way; // сколько телу ещё доворачиваться лицом по ходу
            if (!Go->bMoved && D.Size2D() > .5) { Go->bMoved = true; Go->First = FMath::Abs(FMath::FindDeltaAngleDegrees(Want, Heading(D))); }
            Go->Aside = FMath::Max(Go->Aside, float(FMath::Abs(FVector::DotProduct(FVector(D.X, D.Y, 0), FRotator(0, Want + 90, 0).Vector()))));
            Go->Drift = FMath::Max(Go->Drift, FMath::Abs(FMath::FindDeltaAngleDegrees(Go->View, float(Me()->GetViewRotation().Yaw))));
            // Доворот каждый кадр ближе к концу и всегда в одну сторону.
            // Почти кругом сторону выбирает сам герой, и сначала остаток чуть больше 180°.
            Bad += FMath::Abs(Go->Left) < 174 && (FMath::Abs(Now) > FMath::Abs(Go->Left) + .01f || (FMath::Abs(Now) > .5f && Now * Go->Left < 0));
            Go->Left = Now;
            if (FMath::Abs(Now) > 2) AirTime = T;
            if (T < 1) return false;
            const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(Want, Heading(D))), Speed = Me()->GetVelocity().Size2D(), Full = bLow ? Me()->CrouchSpeed : Me()->WalkSpeed;
            const float Body = FMath::Abs(FMath::FindDeltaAngleDegrees(Want, float(Me()->GetActorRotation().Yaw)));
            Check(FString::Printf(TEXT("По камере, %s из %.0f°%s"), Name, Side, bLow ? TEXT(", в приседе") : TEXT("")),
                Go->bMoved && Go->First < 2 && Off < 1 && Go->Aside < 3 && Go->Drift < .2f && !Bad && Body < 2 && AirTime < .9f && FMath::IsNearlyEqual(Speed, Full, 5.f) && Me()->GetFigure()->GetMiss() < 1.5f,
                FString::Printf(TEXT("первый шаг мимо на %.1f°, путь за секунду на %.1f° (в сторону до %.1f см), взгляд ушёл на %.2f°; тело довернулось за %.2f с, осталось %.1f°, рывков %d; %.0f см/с"), Go->First, Off, Go->Aside, Go->Drift, AirTime, Body, Bad, Speed));
            ReleaseAll();
            return true;
        });
    };
    for (float Side : {0.f, 90.f, -90.f, 172.f}) Follow(Ways[0].Name, Ways[0].A, Ways[0].B, Ways[0].Way, Side, false);
    for (int32 I = 1; I < 7; ++I) for (float Side : {90.f, 172.f}) Follow(Ways[I].Name, Ways[I].A, Ways[I].B, Ways[I].Way, Side, false);
    for (float Side : {90.f, 172.f}) Follow(Ways[0].Name, Ways[0].A, Ways[0].B, Ways[0].Way, Side, true);
    Follow(Ways[1].Name, Ways[1].A, Ways[1].B, Ways[1].Way, -90, true);

    // Короткое нажатие: шаг по камере, потом ракурс на месте и осмотр снова свободный.
    Wait(.6f, [this] { Place(ViewStart); });
    AddOrbit(172);
    Then([this] { High = float(Me()->GetViewRotation().Yaw); Key(EKeys::W, true); }, [](float T) { return T > .12f; });
    Wait(.6f, [this] { ReleaseAll(); });
    Then([this] { Low = float(Me()->GetActorRotation().Yaw); Mark = FVector2D(Me()->GetActorLocation()); }, [](float T) { return T > .5f; });
    Then([this, Heading, Offset]
    {
        const FVector D = Me()->GetActorLocation() - FVector(ViewStart, 0, 0);
        const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(High, Heading(D))), View = FMath::Abs(FMath::FindDeltaAngleDegrees(High, float(Me()->GetViewRotation().Yaw)));
        Check(TEXT("Короткое нажатие W из вида спереди"), D.Size2D() > 5 && Off < 2 && View < .2f && FMath::Abs(Offset()) > 20 && Me()->IsFreeLook() && FMath::Abs(ViewTurn(Me(), Low)) < .1f && FVector2D::Distance(Mark, FVector2D(Me()->GetActorLocation())) < .5,
            FString::Printf(TEXT("%.0f см, мимо взгляда на %.1f°, взгляд ушёл на %.2f°, до спины %.0f°"), D.Size2D(), Off, View, Offset()));
    }, [](float) { return true; });

    // Мышь посреди разворота и через границу 180°: путь идёт за взглядом, тело поворачивается в одну сторону.
    for (float Push : {12.f, -12.f})
    {
        Wait(.6f, [this] { Place(ViewStart); });
        AddOrbit(174);
        Then([this, Go] { *Go = FTrip(); Go->View = float(Me()->GetViewRotation().Yaw); Go->Left = float(Me()->GetActorRotation().Yaw); Bad = 0; High = Low = 0; Key(EKeys::W, true); }, [this, Go, Push](float T)
        {
            if (T < .25f) Mouse(Push);
            const float Yaw = float(Me()->GetActorRotation().Yaw), Turn = FMath::FindDeltaAngleDegrees(Go->Left, Yaw);
            Go->Left = Yaw;
            High += Turn;
            Low = FMath::Max(Low, FMath::Abs(Turn));
            Bad += Turn * High < -.02f;
            return T > 1.4f;
        });
        Then([this, Go, Heading, Offset, Push]
        {
            const float View = float(Me()->GetViewRotation().Yaw), Way = FMath::Abs(FMath::FindDeltaAngleDegrees(View, Heading(Me()->GetVelocity())));
            Check(FString::Printf(TEXT("Мышь %s посреди разворота"), Push > 0 ? TEXT("вправо") : TEXT("влево")), FMath::Abs(FMath::FindDeltaAngleDegrees(Go->View, View)) > 8 && Way < 1 && FMath::Abs(Offset()) < 1 && !Bad && Low < Me()->MoveTurnSpeed / 60 * 2.2f + .5f,
                FString::Printf(TEXT("взгляд сдвинут на %.0f°, путь от взгляда на %.1f°, тело повернулось на %.0f°, за кадр до %.1f°, назад %d раз"), FMath::FindDeltaAngleDegrees(Go->View, View), Way, High, Low, Bad));
            ReleaseAll();
        }, [](float) { return true; });
    }

    // Прицел сбоку: взгляд на месте, тело доворачивается, камера выходит к плечу и возвращается в центр.
    for (float Side : {90.f, 172.f})
    {
        Wait(.6f, [this] { Place(ViewStart); });
        AddOrbit(Side);
        Then([this] { High = Me()->GetViewRotation().Yaw; Low = StartZ = 0; Key(EKeys::RightMouseButton, true); }, [this, Offset](float T)
        {
            Low = FMath::Max(Low, FMath::Abs(FMath::FindDeltaAngleDegrees(High, float(Me()->GetViewRotation().Yaw))));
            if (FMath::Abs(Offset()) > 1) StartZ = T;
            return T > 1.2f;
        });
        Then([this, Side]
        {
            const UObolonWalkArm* Arm = Me()->CameraArm;
            Check(FString::Printf(TEXT("ПКМ из ракурса %.0f°: камера над правым плечом"), Side), Low < .5f && FMath::Abs(ViewTurn(Me(), High)) < 1 && StartZ < .9f && FMath::Abs(Arm->GetSide() - Arm->AimSideOffset) < 2 && FMath::Abs(Arm->GetBack() - Arm->AimDistance) < 5,
                FString::Printf(TEXT("взгляд ушёл на %.2f°, доворот %.2f с, вправо %.0f см, назад %.0f см"), Low, StartZ, Arm->GetSide(), Arm->GetBack()));
            ReleaseAll();
            TakeoffX = Arm->GetSide();
            Bad = 0;
        }, [this](float T)
        {
            // Возврат без скачков: за кадр камера не проходит больше, чем при полной скорости перехода.
            const float Now = Me()->CameraArm->GetSide();
            Bad += Now > TakeoffX + .1f || TakeoffX - Now > Me()->CameraArm->AimSideOffset * .25f;
            TakeoffX = Now;
            return T > 1.2f;
        });
        Then([this]
        {
            const UObolonWalkArm* Arm = Me()->CameraArm;
            Check(TEXT("ПКМ отпущена: камера в центре, курс сохранён"), !Bad && FMath::Abs(Arm->GetSide()) < 1 && FMath::Abs(Arm->GetBack() - Arm->Distance) < 5 && FMath::Abs(ViewTurn(Me(), High)) < 1,
                FString::Printf(TEXT("в сторону %.1f см, назад %.0f см, рывков %d"), Arm->GetSide(), Arm->GetBack(), Bad));
        }, [](float) { return true; });
    }

    // Щелчок огня, пока камера смотрит герою в лицо: сначала разворот, потом один выстрел вперёд от тела.
    Wait(.6f, [this] { Place(ViewStart); });
    AddOrbit(172);
    Then([this] { High = Me()->GetViewRotation().Yaw; Count = Me()->Arsenal->GetShotCount(); Low = -1; Bad = 0; Key(EKeys::LeftMouseButton, true); }, [this](float T)
    {
        if (T > .05f && Held.Contains(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton, false);
        if (Low < 0 && Me()->Arsenal->GetShotCount() > Count) Low = FMath::Abs(ViewTurn(Me(), High));
        Bad += Me()->CameraArm->GetBack() < Me()->CameraArm->Distance - 20;
        return T > 1;
    });
    Then([this]
    {
        const int32 Shots = Me()->Arsenal->GetShotCount() - Count;
        Check(TEXT("Выстрел без ПКМ из вида спереди"), Shots == 1 && Low >= 0 && Low <= Me()->FireAngle + 1 && !Bad, FString::Printf(TEXT("выстрелов %d, при выстреле до цели %.0f°, приближений камеры %d"), Shots, Low, Bad));
    }, [](float) { return true; });

    // Ближнее укрытие: камера видит мишень поверх стенки, ствол упирается в стенку.
    auto Wall = [this](const FVector& At, const FVector& Size)
    {
        AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>();
        A->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        A->SetActorScale3D(Size / 100);
        A->SetActorLocation(At);
        Walls.Add(A);
    };
    auto Clear = [this] { for (AStaticMeshActor* A : Walls) if (A) A->Destroy(); Walls.Reset(); };
    // Дальняя стенка перед стволом; ближняя — ствол её уже пересёк.
    for (float Off : {125.f, 62.f, 0.f})
    {
        Wait(.6f, [this, Wall, Off]
        {
            Place(ViewStart);
            Dummy->SetActorLocation(FVector(ViewStart + 700, 0, ViewPad));
            Dummy->Stats->Refill();
            if (Off > 0) Wall(FVector(ViewStart + Off, 0, ViewPad + 86), FVector(10, 300, 172));
        });
        // Камера переходит на новое место только в конце кадра, поэтому видимость проверяется после паузы, а не сразу за поворотом.
        Wait(.1f, [this] { Me()->LookAt(Dummy->GetActorLocation() + FVector(0, 0, 125)); });
        Then([this]
        {
            const FVector At = Dummy->GetActorLocation() + FVector(0, 0, 125);
            Count = Me()->Arsenal->GetShotCount();
            bAir = CanSee(PC->PlayerCameraManager->GetCameraLocation(), At, Dummy);
            Key(EKeys::LeftMouseButton, true);
        }, [](float T) { return T > .05f; });
        Then([this, Off, Clear]
        {
            ReleaseAll();
            const float Lost = 100 - Dummy->Stats->GetHealth();
            const int32 Shots = Me()->Arsenal->GetShotCount() - Count;
            Check(Off > 100 ? TEXT("Стенка перед стволом перехватывает выстрел") : Off > 0 ? TEXT("Ствол уже за стенкой: выстрел в неё") : TEXT("Без стенки тот же выстрел попадает"), bAir && Shots == 1 && (Off > 0 ? Lost == 0 : Lost > 0),
                FString::Printf(TEXT("камера видит мишень: %d, выстрелов %d, урон %.0f"), bAir, Shots, Lost));
            Clear();
        }, [](float) { return true; });
    }

    // Стена за спиной: камера приближается сразу и отходит плавно, герой после этого снова виден.
    Wait(.8f, [this, Wall] { Place(ViewStart); Dummy->SetActorLocation(FVector(-600, 1500, ViewPad)); Wall(FVector(ViewStart - 150, 0, ViewPad + 250), FVector(20, 1200, 500)); });
    Then([this, Clear]
    {
        const float X = PC->PlayerCameraManager->GetCameraLocation().X;
        Check(TEXT("Стена позади: камера перед ней"), X > ViewStart - 140 && Me()->CameraArm->GetBack() < 140, FString::Printf(TEXT("до стены %.0f см"), X - (ViewStart - 140)));
        Clear();
        High = Me()->CameraArm->GetBack();
        Bad = 0;
    }, [this](float T)
    {
        const float Now = Me()->CameraArm->GetBack();
        Bad += Now < High - .1f || Now - High > 90;
        High = Now;
        return T > 1.5f;
    });
    Then([this]
    {
        Check(TEXT("Стены нет: камера плавно отошла, герой виден"), !Bad && FMath::Abs(High - Me()->CameraArm->Distance) < 5 && Me()->GetFigure()->IsShown(), FString::Printf(TEXT("%.0f см, рывков %d"), High, Bad));
    }, [](float) { return true; });

    // Прижат спиной к стене: у самой головы тело прячется, прицел свободен, после шага вперёд герой снова виден.
    Wait(.6f, [this, Wall] { Place(ViewStart); Wall(FVector(ViewStart - 46, 0, ViewPad + 250), FVector(20, 1200, 500)); });
    for (int32 I = 0; I < 3; ++I)
    {
        Wait(.5f, [this] { Key(EKeys::RightMouseButton, true); });
        Wait(.6f, [this] { ReleaseAll(); });
    }
    Then([this]
    {
        Check(TEXT("Спиной к стене: после ПКМ камера в центре"), FMath::Abs(Me()->CameraArm->GetSide()) < 1 && PC->PlayerCameraManager->GetCameraLocation().X > ViewStart - 36, FString::Printf(TEXT("в сторону %.1f см, до стены %.0f см"), Me()->CameraArm->GetSide(), PC->PlayerCameraManager->GetCameraLocation().X - (ViewStart - 36)));
        Key(EKeys::W, true);
    }, [](float T) { return T > 1.2f; });
    Then([this, Clear]
    {
        ReleaseAll();
        Check(TEXT("Отошёл от стены: герой виден"), Me()->GetFigure()->IsShown(), FString::Printf(TEXT("камера в %.0f см"), Me()->CameraArm->GetBack()));
        Clear();
    }, [](float) { return true; });

    // Ноги: без скользящих стоп и промахов, шаги идут за пройденным путём. В воздухе шагов нет.
    static const struct { const TCHAR* Name; FKey Extra; } Gaits[] = {{TEXT("ходьба"), EKeys::W}, {TEXT("бег"), EKeys::LeftShift}, {TEXT("присед"), EKeys::C}};
    for (const auto& G : Gaits)
    {
        const TSharedRef<TPair<FVector, bool>> Sole = MakeShared<TPair<FVector, bool>>(FVector::ZeroVector, false);
        Then([this, &G, Sole] { Place(ViewStart); Key(G.Extra, true); Key(EKeys::W, true); Low = High = 0; bAir = false; Sole->Value = false; }, [this, &G, Sole](float T)
        {
            // Левая стопа, пока стоит, с места не сходит.
            const FObolonWalk& Legs = Me()->GetWalk();
            if (Legs.IsFootDown(0) && Sole->Value) High = FMath::Max(High, float(FVector::Dist2D(Legs.GetFoot(0), Sole->Key)));
            Sole->Key = Legs.GetFoot(0);
            Sole->Value = Legs.IsFootDown(0);
            const float Speed = Me()->GetVelocity().Size2D();
            if (T < 1) return false;
            if (!bAir) { bAir = true; Count = Me()->GetSteps(); StartZ = Me()->GetActorLocation().X; }
            Low = FMath::Max(Low, Me()->GetFigure()->GetMiss());
            if (T < 4) return false;
            const float Way = Me()->GetActorLocation().X - StartZ, Want = Way / (FObolonWalk::GetStride(Speed, Me()->bIsCrouched) / 2);
            const int32 N = Me()->GetSteps() - Count;
            Check(FString::Printf(TEXT("Шаги: %s"), G.Name), FMath::Abs(N - Want) <= 1.5f && Low < 1.5f && High < .1f, FString::Printf(TEXT("%d за %.1f м, по длине шага %.1f; %.1f в секунду; промах рук и ног до %.2f см, опорная стопа сдвинулась на %.2f см"), N, Way / 100, Want, N / 3.f, Low, High));
            ReleaseAll();
            return true;
        });
        Wait(.8f, [] {});
    }
    // Быстро A и D по очереди: приставной шаг. Ноги не скрещиваются и не разъезжаются, опорная стопа на месте, таз не вертится за каждым нажатием.
    for (bool bAim : {false, true})
    {
        struct FSwap { FVector Sole[2]; bool bDown[2] = {false, false}; float Near = 1000, Far = -1000, Slide = 0, Twist = 0; int32 Turn = -1; };
        const TSharedRef<FSwap> Go_ = MakeShared<FSwap>();
        Then([this, Go_, bAim] { Place(ViewStart); *Go_ = FSwap(); if (bAim) Key(EKeys::RightMouseButton, true); }, [this, Go_, bAim](float T)
        {
            if (const int32 Turn = FMath::FloorToInt(T / .3f); Turn != Go_->Turn)
            {
                Go_->Turn = Turn;
                Key(Turn % 2 ? EKeys::A : EKeys::D, false);
                Key(Turn % 2 ? EKeys::D : EKeys::A, true);
            }
            const FObolonWalk& Legs = Me()->GetWalk();
            for (int32 S = 0; S < 2; ++S)
            {
                if (Legs.IsFootDown(S) && Go_->bDown[S]) Go_->Slide = FMath::Max(Go_->Slide, float(FVector::Dist2D(Legs.GetFoot(S), Go_->Sole[S])));
                Go_->Sole[S] = Legs.GetFoot(S);
                Go_->bDown[S] = Legs.IsFootDown(S);
            }
            if (T < 1) return false;
            const float Apart = float((Legs.GetFoot(1) - Legs.GetFoot(0)) | Me()->GetActorRightVector());
            Go_->Near = FMath::Min(Go_->Near, Apart);
            Go_->Far = FMath::Max(Go_->Far, Apart);
            Go_->Twist = FMath::Max(Go_->Twist, FMath::Abs(Me()->GetFigure()->GetPose().Twist + (bAim ? 21 : 7))); // стойка с оружием сама повёрнута
            if (T < 3.6f) return false;
            Check(bAim ? TEXT("Быстро A и D с прицелом") : TEXT("Быстро A и D"), Go_->Near > -25 && Go_->Far < 95 && Go_->Slide < .1f && Go_->Twist < (bAim ? 22 : 30), // без прицела герой ещё и поворачивается по ходу
                FString::Printf(TEXT("правая стопа от левой на %.0f…%.0f см вправо, опорная сдвинулась на %.2f см, таз от груди до %.0f°"), Go_->Near, Go_->Far, Go_->Slide, Go_->Twist));
            ReleaseAll();
            return true;
        });
        Wait(.8f, [] {});
    }

    // Присел и целится, стоя на месте и на ходу: спина прямая, локоть под плечом, кисти на оружии.
    Then([this] { Place(ViewStart); Key(EKeys::C, true); Key(EKeys::RightMouseButton, true); Low = -100; High = 0; StartZ = 0; }, [this](float T)
    {
        if (T > 1.4f && T < 2.4f) { if (!Held.Contains(EKeys::W)) Key(EKeys::W, true); }
        else if (T >= 2.4f && T < 3.4f) { if (Held.Contains(EKeys::W)) { Key(EKeys::W, false); Key(EKeys::D, true); } }
        if (T < 1) return false;
        const UObolonRiderFigure* F = Me()->GetFigure();
        Low = FMath::Max3(Low, F->GetElbowRise(0), F->GetElbowRise(1));
        High = FMath::Max(High, F->GetMiss());
        StartZ = FMath::Max(StartZ, float(FMath::Abs(F->GetPose().Body.Pitch)));
        if (T < 3.4f) return false;
        Check(TEXT("Присел и целится"), Me()->bIsCrouched && Me()->Arsenal->IsAiming() && Low < 0 && High < 1.5f && StartZ < 22,
            FString::Printf(TEXT("локоть выше плеча на %.0f см, наклон спины до %.0f°, промах рук и ног %.2f см"), Low, StartZ, High));
        ReleaseAll();
        return true;
    });
    Wait(.8f, [] {});

    Then([this] { Place(ViewStart); Bad = 0; bAir = false; Key(EKeys::W, true); }, [this](float T)
    {
        const bool bUp = Me()->GetCharacterMovement()->IsFalling();
        if (T > .6f && !Held.Contains(EKeys::SpaceBar) && !bAir) Key(EKeys::SpaceBar, true);
        if (bUp && !bAir) Count = Me()->GetSteps();
        if (bUp && bAir) Bad += Me()->GetSteps() != Count;
        bAir |= bUp;
        if (T < 1.1f || bUp) return false;
        Check(TEXT("В прыжке шагов нет"), bAir && !Bad, FString::Printf(TEXT("был в воздухе: %d, кадров с лишним шагом %d"), bAir, Bad));
        ReleaseAll();
        return true;
    });

    // Низкий потолок: капсула приседа проходит, голова под ним не торчит, кнопку отпустил — сидит.
    Wait(.8f, [this] { Place(ViewStart); Key(EKeys::C, true); });
    Wait(.8f, [Wall] { Wall(FVector(ViewStart, 0, ViewPad + 114 + 10), FVector(400, 400, 20)); });
    Wait(.6f, [this] { ReleaseAll(); });
    Then([this, Clear]
    {
        const float Head = float(Me()->GetFigure()->GetHead().Z - ViewPad);
        Check(TEXT("Под потолком 114 см сидит и пригибается"), Me()->bIsCrouched && Head < 96, FString::Printf(TEXT("присел: %d, шея на %.0f см"), Me()->bIsCrouched, Head));
        Clear();
    }, [](float T) { return T > .8f; });
    Then([this] { Check(TEXT("Потолка нет: встал"), !Me()->bIsCrouched && Me()->GetFigure()->GetHead().Z - ViewPad > 145, FString::Printf(TEXT("шея на %.0f см"), Me()->GetFigure()->GetHead().Z - ViewPad)); }, [](float) { return true; });
}
