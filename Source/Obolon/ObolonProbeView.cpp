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
 * Вид от третьего лица на тестовой площадке: обзор вокруг героя, возврат камеры за спину, плечо, доворот к цели, препятствия, шаги.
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

/** Настоящей мышью обводит камеру вокруг стоящего героя, пока она не отойдёт на Degrees. */
void AObolonProbe::AddOrbit(float Degrees)
{
    Then([] {}, [this, Degrees](float T)
    {
        if (FMath::Abs(Me()->GetLookOffset()) >= Degrees || T > 6) return true;
        Mouse(30);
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

    // Из вида в лицо: идёт туда, куда смотрел герой, камера обходит его одной стороной.
    static const struct { const TCHAR* Name; FKey A, B; float Way; } Ways[] = {
        {TEXT("W"), EKeys::W, EKeys::W, 0}, {TEXT("S"), EKeys::S, EKeys::S, 180}, {TEXT("A"), EKeys::A, EKeys::A, -90}, {TEXT("D"), EKeys::D, EKeys::D, 90}, {TEXT("W и D"), EKeys::W, EKeys::D, 45}};
    for (const auto& W : Ways)
    {
        Wait(.6f, [this] { Place(ViewStart); });
        AddOrbit(172);
        Then([this, &W, Offset] { High = Offset(); Low = 0; Count = Bad = 0; AirTime = 0; Key(W.A, true); if (W.B != W.A) Key(W.B, true); }, [this, &W, Offset](float T)
        {
            const float Now = Offset();
            // Каждый кадр ближе к спине и всегда с одной стороны.
            Bad += FMath::Abs(Now) > FMath::Abs(High) + .01f || (Now != 0 && Now * High < 0);
            High = Now != 0 ? Now : High;
            if (Now != 0) AirTime = T;
            Low = FMath::Max(Low, FMath::Abs(ViewTurn(Me(), 0)));
            if (T < 1) return false;
            const FVector D = Me()->GetActorLocation() - FVector(ViewStart, 0, 0);
            const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(W.Way, float(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X))))), Speed = Me()->GetVelocity().Size2D(), Full = Me()->CameraArm->ReturnTime;
            Check(FString::Printf(TEXT("Из вида спереди: %s"), W.Name), !Bad && Low < .1f && Off < 1 && Now == 0 && AirTime > Full * .6f && AirTime < Full + .15f && FMath::IsNearlyEqual(Speed, Me()->WalkSpeed, 5.f),
                FString::Printf(TEXT("камера за спиной через %.2f с, рывков %d; курс тела ушёл на %.2f°, путь — на %.1f°, %.0f см/с"), AirTime, Bad, Low, Off, Speed));
            ReleaseAll();
            return true;
        });
    }

    // Остановился раньше, чем камера дошла: ракурс остаётся, осмотр снова свободный.
    Wait(.6f, [this] { Place(ViewStart); });
    AddOrbit(172);
    Wait(.15f, [this] { Key(EKeys::W, true); });
    Then([this] { ReleaseAll(); bAir = false; }, [this, Offset](float T) { if (T > .1f && !bAir) { bAir = true; High = Offset(); } return T > 1; });
    Then([this, Offset]
    {
        Check(TEXT("Возврат прерван остановкой"), FMath::Abs(High) > 20 && FMath::Abs(High) < 172 && FMath::Abs(Offset() - High) < .1f && Me()->IsFreeLook(), FString::Printf(TEXT("камера осталась в %.0f°"), Offset()));
        Key(EKeys::W, true);
        Low = 0;
    }, [this, Offset](float T)
    {
        // Мышь во время возврата: поворот идёт в курс героя.
        if (T < .2f) Mouse(10);
        if (T < .9f) return false;
        const float Now = ViewTurn(Me(), 0);
        Check(TEXT("Мышь во время возврата ведёт героя"), Now > 2 && Offset() == 0, FString::Printf(TEXT("тело повернулось на %.0f°, смещение камеры %.1f°"), Now, Offset()));
        ReleaseAll();
        return true;
    });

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
        Then([this, &G] { Place(ViewStart); Key(G.Extra, true); Key(EKeys::W, true); Low = High = 0; bAir = false; }, [this, &G](float T)
        {
            const float Speed = Me()->GetVelocity().Size2D();
            if (T < 1) return false;
            if (!bAir) { bAir = true; Count = Me()->GetSteps(); StartZ = Me()->GetActorLocation().X; }
            Low = FMath::Max(Low, Me()->GetFigure()->GetMiss());
            if (T < 4) return false;
            const float Way = Me()->GetActorLocation().X - StartZ, Want = Way / (FObolonWalk::GetStride(Speed) / 2);
            const int32 N = Me()->GetSteps() - Count;
            Check(FString::Printf(TEXT("Шаги: %s"), G.Name), FMath::Abs(N - Want) <= 1.5f && Low < 1.5f, FString::Printf(TEXT("%d за %.1f м, по длине шага %.1f; %.1f в секунду; промах рук и ног до %.2f см"), N, Way / 100, Want, N / 3.f, Low));
            ReleaseAll();
            return true;
        });
        Wait(.8f, [] {});
    }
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
}
