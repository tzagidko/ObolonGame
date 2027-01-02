#include "ObolonProbe.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonDummy.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonRegionDataAsset.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ObolonMountComponent.h"
#include "ObolonVan.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMisc.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace ObolonProbe
{
    constexpr float PadTop = 5000;   // верх площадки, высоко над картой
    constexpr float BodyHalf = 90;    // полувысота капсулы стоя
    constexpr float RunUp = -900; // откуда разбегаемся
}
using namespace ObolonProbe;

AObolonProbe::AObolonProbe() { PrimaryActorTick.bCanEverTick = true; }
AObolonCharacter* AObolonProbe::Me() const { return PC ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }

void AObolonProbe::BeginPlay()
{
    Super::BeginPlay();
    PC = GetWorld()->GetFirstPlayerController();
    City = AObolonCity::Get(this);
    if (City) { AddCityChecks(); return; }
    if (GetWorld()->GetMapName().Contains(TEXT("Obolon_District")))
    {
        float Seconds = 0;
        int32 Seed = 1;
        FParse::Value(FCommandLine::Get(), TEXT("Seed="), Seed);
        if (FParse::Value(FCommandLine::Get(), TEXT("DistrictPlay="), Seconds)) AddDistrictPlay(Seconds, Seed);
        else AddDistrictChecks();
        return;
    }
    auto Block = [this]
    {
        AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>();
        A->SetMobility(EComponentMobility::Movable);
        A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        return A;
    };
    BlockA = Block();
    BlockB = Block();
    Dummy = GetWorld()->SpawnActor<AObolonDummy>(FVector(-600, 0, PadTop), FRotator::ZeroRotator);
    // Только камера и ноги: их сравнивают при 30, 60 и 120 кадрах в секунду (Tools/MeasureJump.ps1 -View -Fps 30).
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeView"))) { AddViewChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeHands"))) { AddHandChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeMantle"))) { AddMantleChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeSlide"))) { AddSlideChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeCarry"))) { AddCarryChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeWind"))) { AddWindChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeIdle"))) { AddIdleChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeInspect"))) { AddInspectChecks(); return; }
    if (FParse::Param(FCommandLine::Get(), TEXT("ProbeMarks"))) { AddMarkChecks(); return; }
    AddWeaponChecks();
    AddChecks();
    AddViewChecks();

    // Ровный прыжок: высота, дальность, время в воздухе.
    for (bool bSprint : {false, true})
    {
        AddJump(bSprint, 0, 0, -200, [this, bSprint](bool bOk)
        {
            const float D = Me()->GetActorLocation().X - TakeoffX;
            Check(bSprint ? TEXT("Прыжок с бега") : TEXT("Прыжок с шага"), bOk,
                FString::Printf(TEXT("высота %.0f см, дальность %.0f см, в воздухе %.2f с"), PeakZ - StartZ, D, AirTime));
        });
    }
    // Толчок за 15 см до края: реальный игрок не прыгает с точностью до сантиметра.
    // Пределы самого прыжка: подъёмы на это время выключены, их проверяет ObolonProbeMantle.cpp.
    Then([] { ObolonProbe::Climbs(false); }, [](float) { return true; });
    for (float G = 200; G <= 600; G += 25) AddJump(false, G, 0, -15, [this, G](bool bOk) { if (bOk) WalkGap = FMath::Max(WalkGap, G); });
    for (float G = 350; G <= 850; G += 25) AddJump(true, G, 0, -15, [this, G](bool bOk) { if (bOk) SprintGap = FMath::Max(SprintGap, G); });
    for (float R = 50; R <= 150; R += 5) AddJump(false, 0, R, -170, [this, R](bool bOk) { if (bOk) Ledge = FMath::Max(Ledge, R); });
    for (float R = 110; R <= 150; R += 5) AddJump(false, 0, R, -170, [this, R](bool bOk) { if (bOk) TuckLedge = FMath::Max(TuckLedge, R); }, true);
    Then([] { ObolonProbe::Climbs(true); }, [](float) { return true; });
}

void ObolonProbe::Climbs(bool bOn) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("Obolon.Mantle"))) V->Set(int32(bOn), ECVF_SetByConsole); }

void AObolonProbe::Key(FKey K, bool bDown)
{
    PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0));
    if (bDown) Held.AddUnique(K);
    else Held.Remove(K);
}

void AObolonProbe::ReleaseAll()
{
    for (const FKey& K : TArray<FKey>(Held)) Key(K, false);
}

void AObolonProbe::Layout(float Gap, float Rise)
{
    const float Length = 8000, Depth = 1000;
    auto Set = [&](AStaticMeshActor* A, float X, float Z)
    {
        A->SetActorScale3D(FVector(Length, 2000, Depth) / 100);
        A->SetActorLocation(FVector(X, 0, Z - Depth / 2));
    };
    Set(BlockA, -Length / 2, PadTop);
    Set(BlockB, Gap + Length / 2, PadTop + Rise);
}

void AObolonProbe::Place(float X)
{
    ReleaseAll();
    AObolonCharacter* P = Me();
    P->GetCharacterMovement()->StopMovementImmediately();
    P->SetBase(nullptr); // стоял на блоке, который Layout сейчас двигал: за ним не едет
    P->SetActorLocation(FVector(X, 0, PadTop + BodyHalf + 3), false, nullptr, ETeleportType::TeleportPhysics);
    PC->SetControlRotation(FRotator::ZeroRotator);
    P->FaceRotation(FRotator::ZeroRotator);
    P->ResetView();
    P->Stats->Refill();
}

void AObolonProbe::Check(const FString& Name, bool bOk, const FString& Value)
{
    Failed += bOk ? 0 : 1;
    Report.Add(FString::Printf(TEXT("%s  %s: %s"), bOk ? TEXT("OK  ") : TEXT("FAIL"), *Name, *Value));
}

void AObolonProbe::AddChecks()
{
    auto Speed = [this] { return float(Me()->GetVelocity().Size2D()); };

    Wait(0.6f, [this] { Layout(0, 0); Dummy->SetActorLocation(FVector(-600, 1500, PadTop)); Place(-7000); });
    Then([this] { Key(EKeys::W, true); Low = 1e9; High = -1e9; }, [this, Speed](float T)
    {
        const float Z = Me()->Camera->GetComponentLocation().Z;
        if (T > 0.8f) { Low = FMath::Min(Low, Z); High = FMath::Max(High, Z); }
        if (T < 2) return false;
        Check(TEXT("W, ходьба"), FMath::IsNearlyEqual(Speed(), Me()->WalkSpeed, 5.f), FString::Printf(TEXT("%.0f см/с"), Speed()));
        // Покачивания головы у камеры больше нет: переход к плечу и частоту шагов проверяет ObolonProbeView.cpp.
        Check(TEXT("Камера на ходу не качается"), High - Low < 1, FString::Printf(TEXT("размах %.1f см"), High - Low));
        return true;
    });
    Wait(1.5f, [this] { Key(EKeys::LeftShift, true); });
    Then([this, Speed]
    {
        Check(TEXT("Shift, бег"), FMath::IsNearlyEqual(Speed(), Me()->SprintSpeed, 5.f), FString::Printf(TEXT("%.0f см/с"), Speed()));
        Check(TEXT("Обзор при беге"), Me()->Camera->FieldOfView > Me()->BaseFOV + 5, FString::Printf(TEXT("%.0f°"), Me()->Camera->FieldOfView));
    }, [this](float T)
    {
        if (Me()->IsSprinting() && T < 10) return false;
        Check(TEXT("Бег до нуля выносливости"), T < 10, FString::Printf(TEXT("%.1f с"), T + 1.5f));
        return true;
    });
    Wait(0.8f, [] {});
    Then([this, Speed] { Check(TEXT("Выдохся, Shift ещё нажат"), !Me()->IsSprinting() && Speed() < 460, FString::Printf(TEXT("%.0f см/с"), Speed())); ReleaseAll(); },
        [this](float T)
    {
        if (Me()->Stats->GetStamina() < 100 && T < 10) return false;
        Check(TEXT("Восстановление до 100"), T < 10, FString::Printf(TEXT("%.1f с"), T + 0.8f));
        return true;
    });
    Wait(1, [this] { Place(-7000); Key(EKeys::C, true); Key(EKeys::W, true); });
    Wait(0.6f, [this, Speed]
    {
        Check(TEXT("C, присед"), Me()->bIsCrouched && FMath::IsNearlyEqual(Speed(), Me()->CrouchSpeed, 5.f),
            FString::Printf(TEXT("%.0f см/с, рост %.0f см"), Speed(), Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2));
        ReleaseAll();
    });
    Then([this] { Check(TEXT("Встал"), !Me()->bIsCrouched, TEXT("да")); Low = 0; bAir = false; Key(EKeys::SpaceBar, true); }, [this](float T)
    {
        bAir |= Me()->GetCharacterMovement()->IsFalling();
        Low = FMath::Min(Low, float(Me()->GetCameraShift().Z));
        if (T < 1.6f) return false;
        Check(TEXT("Пробел и толчок при приземлении"), bAir && Low < -3, FString::Printf(TEXT("камера %.1f см"), Low));
        return true;
    });
    // Мышь: вправо и вверх.
    Wait(0.1f, [this]
    {
        Place(-7000);
        PC->InputKey(FInputKeyParams(EKeys::MouseX, 40.0, 1.f / 60, 1));
        PC->InputKey(FInputKeyParams(EKeys::MouseY, 20.0, 1.f / 60, 1));
    });
    Wait(0.4f, [this]
    {
        // Стоя мышь поворачивает камеру, а не героя.
        const FRotator R = Me()->GetViewRotation().GetNormalized();
        const float Body = FMath::Abs(FRotator::NormalizeAxis(Me()->GetActorRotation().Yaw));
        Check(TEXT("Мышь, обзор"), R.Yaw > 1 && R.Pitch > 0.5f && Body < .1f, FString::Printf(TEXT("вправо %.1f°, вверх %.1f°, тело %.1f°"), R.Yaw, R.Pitch, Body));
        Place(-7000);
        Dummy->SetActorLocation(FVector(-6850, 0, PadTop));
        Dummy->Stats->Refill();
        Dummy->Stats->Damage(40);
    });
    Wait(0.3f, [this] { Me()->LookAt(Dummy->GetActorLocation() + FVector(0, 0, 100)); });
    Wait(0.1f, [this] { Key(EKeys::E, true); });
    Wait(0.1f, [this]
    {
        Check(TEXT("E, действие"), Dummy->Stats->GetHealth() == 100, FString::Printf(TEXT("здоровье мишени %.0f"), Dummy->Stats->GetHealth()));
        ReleaseAll();
        Me()->ObolonHurt(30);
        Check(TEXT("Урон игроку"), Me()->Stats->GetHealth() == 70, FString::Printf(TEXT("здоровье %.0f"), Me()->Stats->GetHealth()));
        High = Me()->Arsenal->GetAmmo(); // с этапа 5 оружие переживает смерть вместе с тем, что в магазине
        Me()->ObolonHurt(100);
    });
    Wait(2.5f, [] {});
    Wait(0.7f, [this] { Dummy->SetActorLocation(FVector(0, 5000, PadTop)); Place(-7000); Key(EKeys::W, true); });
    Wait(0.1f, [this, Speed]
    {
        Check(TEXT("Возрождение, управление работает"), Me()->Stats->GetHealth() == 100 && Speed() > 400 && Me()->Arsenal->GetAmmo() == int32(High), FString::Printf(TEXT("%.0f см/с, патронов %d"), Speed(), Me()->Arsenal->GetAmmo()));
    });
}

void AObolonProbe::AddWeaponChecks()
{
    auto Gun = [this] { return Me()->Arsenal.Get(); };
    auto Fx = [this] { return AObolonFx::Get(this); };
    auto Aim = [this](float Pitch) { PC->SetControlRotation(FRotator(Pitch, 0, 0)); };
    // По мишени целимся центром экрана, как игрок: камера теперь не в глазах, одного угла мало.
    auto Look = [this](float Z) { Me()->LookAt(Dummy->GetActorLocation() + FVector(0, 0, Z)); };
    auto Fire = [this](bool bDown) { Key(EKeys::LeftMouseButton, bDown); };
    static const TCHAR* Files[] = {TEXT("M_Fx"), TEXT("Materials/M_HitMark"), TEXT("DA_Rifle"), TEXT("DA_Shotgun"), TEXT("Sounds/S_RifleFire"), TEXT("Sounds/S_ShotgunFire"), TEXT("Sounds/S_RifleReload"),
        TEXT("Sounds/S_ShotgunReload"), TEXT("Sounds/S_Empty"), TEXT("Sounds/S_Equip"), TEXT("Sounds/S_Impact"), TEXT("Sounds/S_Hit"), TEXT("Sounds/S_Head"), TEXT("Sounds/S_Pickup")};

    Then([this, Gun]
    {
        FString Missing;
        for (const TCHAR* Name : Files)
        {
            const FString Short = FPaths::GetBaseFilename(Name);
            if (!LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Game/Weapons/%s.%s"), Name, *Short))) Missing += Short + TEXT(" ");
        }
        Check(TEXT("Файлы оружия, звуков и эффектов"), Missing.IsEmpty(), Missing.IsEmpty() ? TEXT("все на месте") : *Missing);
        Check(TEXT("Стартовое оружие"), Gun()->GetWeapon() && Gun()->GetSlots().Num() == 1, Gun()->GetWeapon() ? Gun()->GetWeapon()->DisplayName.ToString() : TEXT("нет"));
    }, [Gun](float) { return Gun()->GetWeapon() != nullptr; });

    // Мишень в полутора метрах: голова на 163 см, тело ниже.
    // Стрелять можно, когда оружие уже в руках: доставание у каждого своё.
    auto Drawn = [Gun](float Least) { return [Gun, Least](float T) { return T >= Least && Gun()->GetEquipLeft() <= 0; }; };
    Then([this, Look] { Layout(0, 0); Place(-7000); Dummy->SetActorLocation(FVector(-6850, 0, PadTop)); Look(100); }, Drawn(.6f));
    Then([this, Fire] { Fire(true); bAir = false; Count = 0; }, [this, Fx](float T) { bAir |= Me()->IsFlashing(); Count = FMath::Max(Count, Fx()->NumBits()); return T >= 0.05f; });
    Wait(0.3f, [this, Gun, Fx, Fire]
    {
        Check(TEXT("Вспышка, трассер, искры"), bAir && Count >= 9, FString::Printf(TEXT("частиц %d"), Count));
        Fire(false);
        const float Lost = 100 - Dummy->Stats->GetHealth();
        Check(TEXT("Попадание в тело"), Lost == Gun()->GetWeapon()->Damage && !Gun()->GetHitMark().bHead && Gun()->GetTimeSinceShot() < 0.1f, FString::Printf(TEXT("урон %.0f"), Lost));
        Check(TEXT("След от пули"), Fx()->NumMarks() == 1, FString::Printf(TEXT("%d"), Fx()->NumMarks()));
    });
    Wait(0.05f, [this, Look, Fire] { Dummy->Stats->Refill(); Look(163); Fire(true); });
    Wait(0.4f, [this, Gun, Fire]
    {
        Fire(false);
        const float Lost = 100 - Dummy->Stats->GetHealth();
        Check(TEXT("Попадание в голову, урон x2"), Lost == 2 * Gun()->GetWeapon()->Damage && Gun()->GetHitMark().bHead, FString::Printf(TEXT("урон %.0f"), Lost));
    });
    Wait(0.4f, [Look, Fire] { Look(100); Fire(true); });
    Wait(3.2f, [this, Gun, Fire]
    {
        Fire(false);
        const FVector L = Me()->GetActorLocation();
        Check(TEXT("Мишень падает и не толкает игрока"), Dummy->Stats->IsDead() && Gun()->GetHitMark().bKill && FVector::Dist(L, FVector(-7000, 0, PadTop + BodyHalf)) < 5, FString::Printf(TEXT("здоровье %.0f, сдвиг %.0f см"), Dummy->Stats->GetHealth(), FVector::Dist(L, FVector(-7000, 0, PadTop + BodyHalf))));
    });

    // Перезарядка вручную.
    Wait(0.1f, [this]
    {
        Check(TEXT("Мишень встаёт через 3 с"), !Dummy->Stats->IsDead(), FString::Printf(TEXT("здоровье %.0f"), Dummy->Stats->GetHealth()));
        Dummy->SetActorLocation(FVector(-600, 1500, PadTop));
        Tries = Me()->Arsenal->GetAmmo();
        Key(EKeys::R, true);
    });
    Then([this] { ReleaseAll(); }, [this, Gun](float T)
    {
        if (Gun()->IsReloading() && T < 5) return false;
        const int32 Used = 30 - Tries;
        Check(TEXT("R, перезарядка"), Used > 0 && Gun()->GetAmmo() == 30 && Gun()->GetReserve() == 120 - Used && FMath::IsNearlyEqual(T + 0.1f, Gun()->GetWeapon()->ReloadTime, 0.1f),
            FString::Printf(TEXT("%.1f с, %d / %d"), T + 0.1f, Gun()->GetAmmo(), Gun()->GetReserve()));
        return true;
    });

    // Очередь две секунды в пол перед собой: темп, следы, отдача, рост разброса.
    Then([this, Gun, Aim, Fire] { Aim(-30); Spread[0] = Gun()->GetSpread(); Count = Gun()->GetShotCount(); Fire(true); }, [this, Gun, Fx, Fire](float T)
    {
        if (T < 2) return false;
        const int32 Shots = Gun()->GetShotCount() - Count;
        Check(TEXT("Автоматический огонь"), Shots >= 20 && Shots <= 21, FString::Printf(TEXT("%d выстрелов за 2 с при %.0f в минуту"), Shots, Gun()->GetWeapon()->RoundsPerMinute));
        Check(TEXT("Следы очереди"), Fx()->NumMarks() >= Shots, FString::Printf(TEXT("%d"), Fx()->NumMarks()));
        Spread[6] = Gun()->GetSpread();
        High = PC->GetControlRotation().GetNormalized().Pitch;
        Fire(false);
        return true;
    });
    Wait(1.2f, [] {});
    Then([this, Gun]
    {
        const float End = PC->GetControlRotation().GetNormalized().Pitch;
        Check(TEXT("Отдача"), High > -30 + 3 && End < High - 2 && End > -30, FString::Printf(TEXT("подброс %.1f°, вернулось %.1f°"), High + 30, High - End));
        Check(TEXT("Разброс после очереди уходит"), FMath::IsNearlyEqual(Gun()->GetSpread(), Spread[0], 0.05f), FString::Printf(TEXT("%.2f° -> %.2f° -> %.2f°"), Spread[0], Spread[6], Gun()->GetSpread()));
        Key(EKeys::R, true);
    }, [](float T) { return T > 2; });

    // Частые щелчки не ускоряют стрельбу.
    Then([this, Gun] { ReleaseAll(); Count = Gun()->GetShotCount(); }, [this, Gun, Fire](float T)
    {
        Fire(!Held.Contains(EKeys::LeftMouseButton));
        if (T < 1) return false;
        Fire(false);
        const int32 Shots = Gun()->GetShotCount() - Count;
        Check(TEXT("Частые щелчки"), Shots >= 8 && Shots <= 11, FString::Printf(TEXT("%d выстрелов за 1 с"), Shots));
        return true;
    });

    // Пустой магазин перезаряжается сам, огонь продолжается.
    Then([this, Gun, Fire] { Key(EKeys::R, true); }, [](float T) { return T > 2; });
    Then([this, Gun, Fire] { ReleaseAll(); Fire(true); bAir = false; Count = Gun()->GetShotCount(); }, [this, Gun, Fire](float T)
    {
        bAir |= Gun()->IsReloading();
        if (T < 5.3f) return false;
        const int32 Shots = Gun()->GetShotCount() - Count;
        Check(TEXT("Пустой магазин"), bAir && Shots > 30, FString::Printf(TEXT("%d выстрелов с одной перезарядкой, осталось %d / %d"), Shots, Gun()->GetAmmo(), Gun()->GetReserve()));
        Fire(false);
        return true;
    });

    // Разброс: стоя, в приседе, шаг, бег, прыжок, прицел.
    Wait(0.8f, [this] { Place(-7000); Key(EKeys::C, true); });
    Wait(0.5f, [this, Gun] { Spread[1] = Gun()->GetSpread(); ReleaseAll(); });
    Wait(0.8f, [this] { Key(EKeys::W, true); });
    Wait(0.8f, [this, Gun] { Spread[2] = Gun()->GetSpread(); Key(EKeys::LeftShift, true); });
    Wait(0.8f, [this, Gun] { Spread[3] = Gun()->GetSpread(); ReleaseAll(); });
    Wait(0.4f, [this] { Key(EKeys::SpaceBar, true); });
    Wait(1, [this, Gun] { Spread[4] = Gun()->GetSpread(); ReleaseAll(); });
    Wait(0.4f, [this] { Key(EKeys::RightMouseButton, true); });
    Then([this, Gun]
    {
        Spread[5] = Gun()->GetSpread();
        Check(TEXT("Разброс"), Spread[1] < Spread[0] && Spread[0] < Spread[2] && Spread[2] < Spread[3] && Spread[4] > 2 * Spread[0] && Spread[5] < 0.3f * Spread[0] && Spread[6] > 2 * Spread[0],
            FString::Printf(TEXT("присед %.2f°, стоя %.2f°, шаг %.2f°, бег %.2f°, прыжок %.2f°, прицел %.2f°, очередь %.2f°"), Spread[1], Spread[0], Spread[2], Spread[3], Spread[4], Spread[5], Spread[6]));
        Key(EKeys::W, true);
        Key(EKeys::LeftShift, true);
    }, [this, Gun](float T)
    {
        if (T < 0.8f) return false;
        const float Speed = Me()->GetVelocity().Size2D();
        Check(TEXT("ПКМ, прицел"), Gun()->IsAiming() && FMath::IsNearlyEqual(Me()->Camera->FieldOfView, Gun()->GetRuntime().AimFOV, 0.5f) && FMath::IsNearlyEqual(Speed, Gun()->GetRuntime().AimSpeed, 5.f),
            FString::Printf(TEXT("обзор %.0f°, %.0f см/с"), Me()->Camera->FieldOfView, Speed));
        ReleaseAll();
        return true;
    });

    // Дробовик: подобрать с земли, выстрелить, переключиться.
    Wait(.9f, [this] // к проверке герой в 80–90 см за оружием, ещё внутри его зоны
    {
        if (auto* Mine = AObolonPlayer::Get(this)) Mine->Inventory->bUnlimited = true; // здесь меряются оружие и шаг; вместимость — в части Bag
        Place(-7000);
        const FTransform At(FVector(-6700, 0, PadTop + 75));
        Pickup = GetWorld()->SpawnActorDeferred<AObolonPickup>(AObolonPickup::StaticClass(), At);
        Pickup->Weapon = LoadObject<UObolonWeapon>(nullptr, TEXT("/Game/Weapons/DA_Shotgun.DA_Shotgun"));
        Pickup->RespawnTime = 2;
        Pickup->FinishSpawning(At);
        Key(EKeys::W, true);
    });
    Then([this, Gun, Look]
    {
        Check(TEXT("Подбор с земли"), Gun()->GetSlots().Num() == 2 && Gun()->GetWeapon() == Pickup->Weapon && Pickup->IsHidden(), Gun()->GetWeapon()->DisplayName.ToString());
        // Герой ещё в зоне подбора: она невидимая и камеру держать не должна.
        Check(TEXT("Подбор: камера осталась за спиной"), FVector::Dist2D(Me()->GetActorLocation(), Pickup->GetActorLocation()) < 124 && Me()->CameraArm->GetBack() > Me()->CameraArm->Distance - 20 && Me()->GetFigure()->IsShown(),
            FString::Printf(TEXT("камера в %.0f см, до места подбора %.0f см"), Me()->CameraArm->GetBack(), FVector::Dist2D(Me()->GetActorLocation(), Pickup->GetActorLocation())));
        Place(-7000);
        Dummy->SetActorLocation(FVector(-6850, 0, PadTop));
        Dummy->Stats->Refill();
        Look(100);
    }, Drawn(.7f));
    Wait(1, [this, Gun, Fire] { Count = Gun()->GetShotCount(); Fire(true); });
    Wait(0.1f, [this, Gun, Fire]
    {
        Fire(false);
        const UObolonWeapon* W = Gun()->GetWeapon();
        const float Lost = 100 - Dummy->Stats->GetHealth();
        Check(TEXT("Дробовик"), Gun()->GetShotCount() - Count == 1 && Lost == W->Damage * W->Pellets && Gun()->GetAmmo() == W->MagazineSize - 1,
            FString::Printf(TEXT("удержание даёт %d выстрел, дробин %d, урон %.0f"), Gun()->GetShotCount() - Count, W->Pellets, Lost));
        Key(EKeys::One, true);
    });
    static const FKey Switch[] = {EKeys::Two, EKeys::MouseScrollDown, EKeys::MouseScrollUp, EKeys::Q};
    static const int32 Expect[] = {0, 1, 0, 1, 0};
    Then([this] { Bad = 0; }, [](float) { return true; });
    for (int32 I = 0; I < 5; ++I)
    {
        Wait(0.1f, [this, Gun, I]
        {
            ReleaseAll();
            if (Gun()->GetCurrent() != Expect[I]) ++Bad;
            if (I < 4) Key(Switch[I], true);
        });
    }
    Then([this, Gun] { Check(TEXT("Переключение: 1, 2, колесо, Q"), Bad == 0 && Gun()->GetSlots()[1].Item.CurrentAmmo == 5, FString::Printf(TEXT("ошибок %d, в дробовике %d"), Bad, Gun()->GetSlots()[1].Item.CurrentAmmo)); }, [](float) { return true; });
    // Второй такой же подбор даёт патроны, сверх запаса не берётся.
    Wait(2.5f, [this] { Tries = Me()->Arsenal->GetReserveOf(Me()->Arsenal->GetSlots()[1].Weapon); Pickup->RespawnTime = 60; Place(-6700); });
    Then([this, Gun]
    {
        UObolonWeapon* S = Gun()->GetSlots()[1].Weapon;
        const int32 First = Gun()->GetReserveOf(S);
        for (int32 I = 0; I < 20; ++I) Gun()->Give(S, 0);
        Check(TEXT("Повторный подбор даёт патроны"), First == Tries + 6 && Gun()->GetSlots().Num() == 2 && Gun()->GetReserveOf(S) == S->MaxReserve && !Gun()->Give(S, 0),
            FString::Printf(TEXT("%d -> %d, предел %d"), Tries, First, Gun()->GetReserveOf(S)));
        Pickup->Destroy();
        Dummy->SetActorLocation(FVector(-600, 1500, PadTop));
    }, [](float) { return true; });
}

void AObolonProbe::AddJump(bool bSprint, float Gap, float Rise, float JumpX, TFunction<void(bool)> Done, bool bTuck)
{
    Wait(0.3f, [this, Gap, Rise] { Layout(Gap, Rise); Place(RunUp); });
    Then([this, bSprint]
    {
        bAir = bJumped = false;
        AirTime = 0;
        Key(EKeys::W, true);
        if (bSprint) Key(EKeys::LeftShift, true);
    }, [this, Rise, JumpX, Done, bTuck](float T)
    {
        const FVector L = Me()->GetActorLocation();
        const bool bFalling = Me()->GetCharacterMovement()->IsFalling();
        if (!bJumped)
        {
            if (L.X >= JumpX)
            {
                bJumped = true;
                TakeoffX = L.X;
                StartZ = PeakZ = L.Z;
                Key(EKeys::SpaceBar, true);
            }
            return false;
        }
        PeakZ = FMath::Max(PeakZ, float(L.Z));
        if (bFalling) { if (!bAir && bTuck) Key(EKeys::C, true); bAir = true; AirTime += GetWorld()->GetDeltaSeconds(); }
        const bool bLanded = bAir && !bFalling;
        if (!bLanded && L.Z > PadTop - 200 && T < 6) return false;
        Done(bLanded && L.Z - Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() > PadTop + Rise - 10);
        return true;
    });
}

void AObolonProbe::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!PC->GetPawn() && StepTime < 5) { StepTime += Dt; return; } // ждём возрождения
    if (!Steps.IsValidIndex(Index) || !PC->GetPawn()) { Finish(); return; }
    if (!City || !City->IsHolding()) HeldReal = 0;
    else if (HeldReal <= 0) HeldReal = FPlatformTime::Seconds();
    if (!bBegun) { bBegun = true; StepTime = 0; StepReal = FPlatformTime::Seconds(); Steps[Index].Begin(); return; }
    StepTime += Dt;
    for (const FKey& K : TArray<FKey>(MoveTemp(Taps))) Key(K, false);
    Taps.Reset();
    if (Steps[Index].Until(StepTime))
    {
        if (City && StepTime > 60) UE_LOG(LogTemp, Display, TEXT("ObolonProbe step %d: %.0f game s, %.1f real s"), Index, StepTime, FPlatformTime::Seconds() - StepReal);
        ++Index;
        bBegun = false;
        StepTime = 0;
    }
}

void AObolonProbe::Finish()
{
    SetActorTickEnabled(false);
    Check(TEXT("Все шаги пройдены"), Index == Steps.Num(), FString::Printf(TEXT("%d из %d"), Index, Steps.Num()));
    if (!City && !District && !FParse::Param(FCommandLine::Get(), TEXT("ProbeMantle")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeSlide")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeView")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeHands")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeCarry")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeWind")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeIdle")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeInspect")) && !FParse::Param(FCommandLine::Get(), TEXT("ProbeMarks")))
    {
    Check(TEXT("Предел пропасти с шага"), WalkGap > 0, FString::Printf(TEXT("%.0f см"), WalkGap));
    Check(TEXT("Предел пропасти с бега"), SprintGap > WalkGap, FString::Printf(TEXT("%.0f см"), SprintGap));
    Check(TEXT("Предел уступа"), Ledge > 0, FString::Printf(TEXT("%.0f см"), Ledge));
    Check(TEXT("C в прыжке предел уступа не меняет"), TuckLedge == Ledge, FString::Printf(TEXT("%.0f см"), TuckLedge));
    }
    Report.Add(FString::Printf(TEXT("ИТОГ: ошибок %d"), Failed));
    const FString Name = !ReportName.IsEmpty() ? ReportName : FString(City ? TEXT("CityProbe.txt") : TEXT("MovementProbe.txt"));
    FFileHelper::SaveStringArrayToFile(Report, *(FPaths::ProjectSavedDir() / Name), FFileHelper::EEncodingOptions::ForceUTF8);
    FPlatformMisc::RequestExit(false);
}

// ---------------------------------------------------------------- Реестр мира

AObolonCellMarker::AObolonCellMarker() { SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
void AObolonCellMarker::LoadCellState(const FObolonCellObjectState& State) { Counter = FCString::Atoi(*State.Values.FindRef(TEXT("Counter"))); }
void AObolonCellMarker::SaveCellState(FObolonCellObjectState& State) const { State.Values.Add(TEXT("Counter"), FString::FromInt(Counter)); }

/**
 * Регион Оболонь из DA_Region_Obolon и жизнь объекта ячейки: появиться, уйти с выгрузкой ячейки, вернуться одним
 * экземпляром со своим состоянием, пережить сохранение. Игрок уходит к месту 9 и возвращается к месту 1.
 */
void AObolonProbe::AddRegistryChecks()
{
    static const FName RegionId(TEXT("Obolon")), MarkerId(TEXT("Test.CellMarker"));
    auto Registry = [this] { return UObolonWorldRegistrySubsystem::Get(this); };
    auto Markers = [this]
    {
        int32 N = 0;
        for (TActorIterator<AObolonCellMarker> It(GetWorld()); It; ++It) N += !It->IsActorBeingDestroyed();
        return N;
    };
    auto Marker = [Registry] { return Cast<AObolonCellMarker>(Registry()->GetCellObjectActor(MarkerId)); };
    auto Yes = [](bool b) { return b ? TEXT("да") : TEXT("нет"); };

    Then([this, Registry, Yes]
    {
        UObolonWorldRegistrySubsystem* R = Registry();
        UObolonRegionDataAsset* Region = R ? R->GetRegionById(RegionId) : nullptr;
        if (!Region)
        {
            Check(TEXT("Реестр мира: регион Оболонь"), false, R ? TEXT("регион Obolon не зарегистрирован") : TEXT("нет реестра"));
            return;
        }
        // Данные ассета совпадают с файлами города: граница с Boundary.txt, места с Places.txt.
        const TArray<FVector2D>& Edge = City->GetBoundary();
        const TArray<FObolonRegionPoint> Points = R->GetRegionPointsOfInterest(RegionId);
        int32 Same = 0, Places = 0;
        for (int32 I = 0; I < FMath::Min(Edge.Num(), Region->Bounds.Polygon.Num()); ++I) Same += FVector2D::Distance(Edge[I] * 100, Region->Bounds.Polygon[I]) < 1;
        for (int32 I = 0; I < FMath::Min(City->GetPlaces().Num(), Points.Num()); ++I)
            Places += FVector2D::Distance(City->GetPlaces()[I] * 100, FVector2D(Points[I].Location)) < 1 && !Points[I].Id.IsNone() && !Points[I].DisplayName.IsEmpty();
        const TArray<FIntPoint> Cells = R->GetRegionCellIds(RegionId);
        const bool bCells = Cells.Num() > 0 && Cells == UObolonWorldRegistrySubsystem::CellsInBounds(Region->Bounds);
        const bool bLevel = Region->Level.ToSoftObjectPath().GetLongPackageName() == TEXT("/Game/Maps/Obolon_Test");
        Check(TEXT("Реестр мира: регион Оболонь"), R->GetRegionCount() == 1 && R->IsRegionRegistered(RegionId) && bLevel
            && Region->Bounds.Polygon.Num() == Edge.Num() && Same == Edge.Num() && Points.Num() == City->GetPlaces().Num() && Places == Points.Num() && bCells,
            FString::Printf(TEXT("регионов %d, «%s», карта Obolon_Test: %s, вершин границы %d (совпадают с Boundary.txt %d), мест %d (совпадают с Places.txt %d), ячеек %d (совпадают с вычисленными по границе: %s)"),
                R->GetRegionCount(), *Region->DisplayName.ToString(), Yes(bLevel), Region->Bounds.Polygon.Num(), Same, Points.Num(), Places, Cells.Num(), Yes(bCells)));

        // Поиск по месту: места внутри, угол сетки и даль снаружи, и тот же ответ, что у границы города.
        int32 Inside = 0, Tested = 0, Wrong = 0;
        for (const FVector2D& P : City->GetPlaces()) Inside += R->GetRegionAtLocation(FVector(P * 100, 0)) == Region;
        const bool bStart = R->GetRegionAtLocation(Me()->GetActorLocation()) == Region;
        const bool bOut = !R->GetRegionAtLocation(FVector(-1300 * 100, -1400 * 100, 0)) && !R->GetRegionAtLocation(FVector(1e7, 1e7, 0));
        FRandomStream Local(42); // свой поток, чтобы не сдвигать случайные места дальше в проверке
        for (int32 N = 0; N < 20000; ++N)
        {
            const FVector2D P(Local.FRandRange(-1312, 1712), Local.FRandRange(-1412, 1612));
            if (City->ReadGrid(P) & 0x8000) continue; // там InsideArea отвечает «нет» по сетке, без многоугольника
            ++Tested;
            Wrong += (R->GetRegionAtLocation(FVector(P * 100, 0)) == Region) != City->InsideArea(P);
        }
        Check(TEXT("Реестр мира: регион по месту"), Inside == City->GetPlaces().Num() && bStart && bOut && Tested > 1000 && Wrong == 0,
            FString::Printf(TEXT("мест внутри %d, старт внутри: %s, снаружи пусто: %s, точек сверено с границей города %d, расхождений %d"), Inside, Yes(bStart), Yes(bOut), Tested, Wrong));

        // Повтор, копия с тем же ID, ассет без ID и пустой указатель не регистрируются.
        const bool bAgain = R->RegisterRegion(Region);
        const bool bCopy = R->RegisterRegion(DuplicateObject(Region, GetTransientPackage()));
        const bool bNoId = R->RegisterRegion(NewObject<UObolonRegionDataAsset>(GetTransientPackage()));
        const bool bNull = R->RegisterRegion(nullptr);
        Check(TEXT("Реестр мира: дубликаты отклонены"), !bAgain && !bCopy && !bNoId && !bNull && R->GetRegionCount() == 1 && R->GetRegionById(RegionId) == Region && !R->GetRegionById(TEXT("Nowhere")),
            FString::Printf(TEXT("повтор: %s, копия: %s, без ID: %s, пустой: %s, регионов %d"), Yes(bAgain), Yes(bCopy), Yes(bNoId), Yes(bNull), R->GetRegionCount()));
    }, [](float) { return true; });

    // Объект ячейки: метка в 4 м от игрока, на земле.
    Then([this, Registry, Markers, Marker]
    {
        const FVector2D P = FVector2D(Me()->GetActorLocation()) / 100 + FVector2D(0, 4);
        FObolonCellObject Object;
        Object.ObjectId = MarkerId;
        Object.Category = TEXT("Test");
        Object.ActorClass = AObolonCellMarker::StaticClass();
        Object.Transform = FTransform(FVector(P * 100, City->GroundZ(P)));
        TestCell = UObolonWorldRegistrySubsystem::CellAt(Object.Transform.GetLocation());
        const bool bAdded = Registry()->RegisterCellObject(Object);
        AObolonCellMarker* M = Marker();
        if (M) M->Counter = 7;
        Check(TEXT("Объект ячейки появился при регистрации"), bAdded && M && Markers() == 1 && Registry()->IsCellLoaded(TestCell),
            FString::Printf(TEXT("ячейка c%02d_%02d, акторов %d"), TestCell.X, TestCell.Y, Markers()));
    }, [](float) { return true; });
    Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[8], 1); },
        [this, Registry](float T) { return (!City->IsHolding() && !Registry()->IsCellLoaded(TestCell) && T > 0.5f) || Late(T); });
    Then([this, Registry, Markers]
    {
        FObolonCellObjectState State;
        const bool bState = Registry()->GetCellObjectState(MarkerId, State);
        const bool bOff = !Registry()->IsCellLoaded(TestCell);
        Check(TEXT("Ячейка выгружена: объект убран, состояние сохранено"), bOff && Markers() == 0 && !Registry()->GetCellObjectActor(MarkerId) && bState && !State.bRemoved && State.Values.FindRef(TEXT("Counter")) == TEXT("7"),
            FString::Printf(TEXT("игрок у места 9, ячейка выгружена: %s, акторов %d, счётчик «%s»"), bOff ? TEXT("да") : TEXT("нет"), Markers(), *State.Values.FindRef(TEXT("Counter"))));
    }, [](float) { return true; });
    Then([this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89); },
        [this, Registry](float T) { return (!City->IsHolding() && Registry()->IsCellLoaded(TestCell) && T > 0.5f) || Late(T); });
    Then([this, Registry, Markers, Marker, Yes]
    {
        AObolonCellMarker* M = Marker();
        Check(TEXT("Ячейка загружена снова: один объект, состояние вернулось"), Registry()->IsCellLoaded(TestCell) && M && Markers() == 1 && M->Counter == 7,
            FString::Printf(TEXT("акторов %d, счётчик %d"), Markers(), M ? M->Counter : -1));

        // Ещё одно сообщение о загрузке той же ячейки и повторная регистрация того же ID.
        Registry()->NotifyCellLoaded(TestCell);
        FObolonCellObject Again;
        Again.ObjectId = MarkerId;
        Again.ActorClass = AObolonCellMarker::StaticClass();
        Again.Transform = M ? M->GetActorTransform() : FTransform::Identity;
        const bool bAgain = Registry()->RegisterCellObject(Again);
        Check(TEXT("Повторная загрузка и регистрация не дублируют"), !bAgain && Markers() == 1 && Marker() == M,
            FString::Printf(TEXT("повтор принят: %s, акторов %d"), Yes(bAgain), Markers()));

        // Сохранение в память, потом объект «подобран» в игре, потом загрузка сохранения.
        Saved.Reset();
        const bool bSaved = Registry()->SaveCellStates(Saved);
        if (M) { M->Counter = 9; M->Destroy(); }
        Registry()->NotifyCellLoaded(TestCell); // убранный объект сам не возвращается
        FObolonCellObjectState State;
        Registry()->GetCellObjectState(MarkerId, State);
        const bool bGone = State.bRemoved && Markers() == 0 && State.Values.FindRef(TEXT("Counter")) == TEXT("9");
        const bool bLoaded = Registry()->LoadCellStates(Saved);
        const AObolonCellMarker* Back = Marker();
        Check(TEXT("Сохранение и загрузка состояния объекта"), bSaved && Saved.Num() > 0 && bGone && bLoaded && Back && Back->Counter == 7 && Markers() == 1,
            FString::Printf(TEXT("сохранение %d байт, уничтожен в игре и не вернулся: %s, после загрузки акторов %d, счётчик %d"), Saved.Num(), Yes(bGone), Markers(), Back ? Back->Counter : -1));

        const bool bOut = Registry()->UnregisterCellObject(MarkerId);
        Check(TEXT("Тестовый объект снят с учёта"), bOut && Markers() == 0 && !Registry()->GetCellObjectActor(MarkerId), FString::Printf(TEXT("акторов %d"), Markers()));
    }, [](float) { return true; });
}

// ---------------------------------------------------------------- Город

/** Ставит игрока на открытое место в 6-12 м от клетки с признаком Mask и гонит его туда бегом с прыжками. */
void AObolonProbe::RunInto(const TCHAR* Name, uint16 Mask, int32 Total, float Seconds, TFunction<bool()> Ok)
{
    Then([this] { Count = Bad = 0; Low = 1e9; }, [](float) { return true; });
    for (int32 N = 0; N < Total; ++N)
    {
        Then([this, Mask]
        {
            ReleaseAll();
            for (Tries = 0; Tries < 200000; ++Tries)
            {
                const FVector2D P(Random.FRandRange(-1300, 1700), Random.FRandRange(-1400, 1600));
                const float A = Random.FRandRange(-180, 180), D = Random.FRandRange(6, 12);
                const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A)));
                if (!City->Allows(P) || !(City->ReadGrid(P + Dir * D) & Mask) || !(City->ReadGrid(P + Dir * (D + 3)) & Mask)) continue;
                bool bClear = true;
                for (float S = 1; S < D - 2; S += 1) bClear &= City->Allows(P + Dir * S);
                if (!bClear) continue;
                City->PlaceOnFoot(Me(), P, A);
                Me()->Stats->Refill();
                Mark = P;
                break;
            }
        }, [this](float T) { return !City->IsHolding() || Late(T); });
        Then([this]
        {
            Key(EKeys::W, true);
            Key(EKeys::LeftShift, true);
        }, [this, Seconds, Ok](float T)
        {
            Low = FMath::Min(Low, float(Me()->GetActorLocation().Z - Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
            const bool bPress = FMath::Fmod(T, 1.f) < 0.5f;
            if (bPress != Held.Contains(EKeys::SpaceBar)) Key(EKeys::SpaceBar, bPress);
            if (T < Seconds) return false;
            ++Count;
            if (!Ok())
            {
                ++Bad;
                const FVector L = Me()->GetActorLocation() / 100;
                UE_LOG(LogTemp, Warning, TEXT("ObolonProbe bad: from %s to %s grid %04x"), *Mark.ToString(), *L.ToString(), City->ReadGrid(FVector2D(L)));
            }
            return true;
        });
    }
    const FString Title = Name;
    Then([this, Title] { ReleaseAll(); Check(Title, Bad == 0 && Count > 0, FString::Printf(TEXT("%d мест, проблем %d, самая низкая точка %.0f см"), Count, Bad, Low)); }, [](float) { return true; });
}

bool AObolonProbe::Part(const TCHAR* Name)
{
    FString Only;
    return !FParse::Value(FCommandLine::Get(), TEXT("ProbePart="), Only) || Only == Name;
}

void AObolonProbe::AddCityChecks()
{
    if (FString Only; FParse::Value(FCommandLine::Get(), TEXT("ProbePart="), Only))
    {
        FString Tag; // повторы одной части идут одновременно, каждый со своим отчётом и сохранением
        FParse::Value(FCommandLine::Get(), TEXT("ProbeTag="), Tag);
        ReportName = FString::Printf(TEXT("CityProbe_%s%s.txt"), *Only, *Tag);
    }
    auto Speed = [this] { return float(PC->GetPawn()->GetVelocity().Size2D()); };
    auto Where = [this] { return FVector2D(PC->GetPawn()->GetActorLocation()) / 100; };
    auto Feet = [this] { return float(Me()->GetActorLocation().Z - Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); };
    auto Settled = [this](float T) { return (!City->IsHolding() && T > 0.3f) || Late(T); };
    auto InCar = [this] { return Me() && Me()->Mount->GetMount() == City->GetCar() && Me()->Mount->IsMounted(); };

    Then([] {}, Settled);
    if (!Part(TEXT("City"))) { AddMountChecks(); return; }
    Wait(0.5f, [this, Where, Feet]
    {
        const float Off = Feet() - City->GroundZ(Where());
        Check(TEXT("Старт на земле у машины"), Me() && Me()->GetCharacterMovement()->IsMovingOnGround() && FMath::Abs(Off) < 40 && FVector2D::Distance(Where(), City->GetCar()->GetXY()) < 12,
            FString::Printf(TEXT("от сетки высот %.0f см, до машины %.1f м"), Off, FVector2D::Distance(Where(), City->GetCar()->GetXY())));
        City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89);
    });
    // Миникарта города: картинка из сетки высот, M открывает большую карту и закрывает её.
    Then([this] { Key(EKeys::M, true); }, [](float T) { return T > 0.2f; });
    Then([this]
    {
        Key(EKeys::M, false);
        const AObolonHUD* Hud = Cast<AObolonHUD>(PC->GetHUD());
        bAir = Hud && Hud->IsBigMapOpen();
    }, [](float T) { return T > 0.2f; });
    Then([this] { Key(EKeys::M, true); }, [](float T) { return T > 0.2f; });
    Then([this]
    {
        Key(EKeys::M, false);
        const AObolonHUD* Hud = Cast<AObolonHUD>(PC->GetHUD());
        const bool bClosed = Hud && !Hud->IsBigMapOpen();
        // Доли внутри границы: дороги, дома и вода на месте, и ничто не занимает почти всё.
        const FVector Share = Hud ? Hud->GetMapShares() : FVector::ZeroVector;
        const bool bSane = Share.X > 0.03 && Share.X < 0.5 && Share.Y > 0.02 && Share.Y < 0.5 && Share.Z > 0.005 && Share.Z < 0.6;
        Check(TEXT("Миникарта города и карта на M"), Hud && Hud->GetMapShapes() > 1000000 && bSane && bAir && bClosed,
            FString::Printf(TEXT("%s, M открывает: %s, M закрывает: %s"), Hud ? *Hud->GetMapInfo() : TEXT("нет HUD"), bAir ? TEXT("да") : TEXT("нет"), bClosed ? TEXT("да") : TEXT("нет")));
    }, [](float) { return true; });
    AddRegistryChecks(); // возвращает игрока на то же место
    Then([this] { Key(EKeys::W, true); }, [this, Speed](float T)
    {
        if (T < 1.5f) return false;
        Check(TEXT("Ходьба по улице"), FMath::IsNearlyEqual(Speed(), Me()->WalkSpeed, 25.f), FString::Printf(TEXT("%.0f см/с"), Speed()));
        Key(EKeys::LeftShift, true);
        return true;
    });
    Wait(1.5f, [] {});
    Then([this, Speed]
    {
        Check(TEXT("Бег по улице"), FMath::IsNearlyEqual(Speed(), Me()->SprintSpeed, 35.f), FString::Printf(TEXT("%.0f см/с"), Speed()));
        ReleaseAll();
        Key(EKeys::SpaceBar, true);
        bAir = false;
    }, [this](float T)
    {
        bAir |= Me()->GetCharacterMovement()->IsFalling();
        if (T < 1.5f) return false;
        Check(TEXT("Прыжок и приземление"), bAir && Me()->GetCharacterMovement()->IsMovingOnGround(), TEXT("да"));
        ReleaseAll();
        Key(EKeys::C, true);
        Key(EKeys::LeftMouseButton, true);
        return true;
    });
    Wait(0.5f, [this] { PC->SetControlRotation(FRotator(-30, -89, 0)); });
    Wait(0.5f, [this]
    {
        const int32 Holes = AObolonFx::Get(this)->NumMarks();
        Check(TEXT("Присед и стрельба, следы на асфальте"), Me()->bIsCrouched && Me()->Arsenal->GetShotCount() > 3 && Holes >= Me()->Arsenal->GetShotCount() - 1, FString::Printf(TEXT("выстрелов %d, следов %d"), Me()->Arsenal->GetShotCount(), Holes));
        ReleaseAll();
        int32 Guns = 0, Targets = 0;
        TSet<const UObolonWeapon*> Kinds;
        Pickup = nullptr;
        for (TActorIterator<AObolonPickup> It(GetWorld()); It; ++It)
        {
            if (!It->Weapon) continue; // вещи, а не оружие
            ++Guns;
            Kinds.Add(It->Weapon);
            if (!Pickup || It->GetDistanceTo(Me()) < Pickup->GetDistanceTo(Me())) Pickup = *It;
        }
        for (TActorIterator<AObolonDummy> It(GetWorld()); It; ++It) ++Targets;
        Check(TEXT("Находки оружия и мишени в городе"), Guns == 10 && Kinds.Num() == 10 && Targets == 3, FString::Printf(TEXT("%d, разных %d, мишеней %d"), Guns, Kinds.Num(), Targets));
        City->PlaceOnFoot(Me(), FVector2D(Pickup->GetActorLocation()) / 100 + FVector2D(0, 3), -90);
    });
    Then([] {}, Settled);
    Wait(1, [this] { Key(EKeys::W, true); });
    Then([this]
    {
        ReleaseAll();
        // Крепление на спине одно, и на нём автомат: дробовик остаётся лежать.
        Check(TEXT("Без разгрузки второе длинное оружие не взять"), Me()->Arsenal->GetSlots().Num() == 1 && Pickup && !Pickup->IsActorBeingDestroyed(), Me()->Arsenal->GetWeapon()->DisplayName.ToString());
        Me()->Equipment->SetItems({FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(TEXT("Rig")))});
        City->PlaceOnFoot(Me(), FVector2D(Pickup->GetActorLocation()) / 100 + FVector2D(0, 3), -90);
    }, [](float) { return true; });
    Then([] {}, Settled);
    Wait(1, [this] { Key(EKeys::W, true); });
    Then([this]
    {
        ReleaseAll();
        Check(TEXT("Подбор дробовика в городе: второй ремень на разгрузке"), Me()->Arsenal->GetSlots().Num() == 2, Me()->Arsenal->GetWeapon()->DisplayName.ToString());
    }, [](float) { return true; });

    // Машина: подойти, сесть, проехать, выйти.
    Then([this]
    {
        City->Arrive(City->GetPlaces()[0], -89);
        City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(2.2, 0), 0); // у левого борта, лицом к машине
    }, Settled);
    Wait(0.2f, [this]
    {
        PC->SetControlRotation(FRotator(-25, 0, 0));
    });
    Wait(0.1f, [this]
    {
        Check(TEXT("Подсказка [E] у машины"), Me()->FindUsable() == City->GetCar(), GetNameSafe(Me()->FindUsable()));
    });
    Wait(0.5f, [this] { Key(EKeys::RightMouseButton, true); Key(EKeys::E, true); });
    Then([this] { ReleaseAll(); }, [InCar](float T) { return InCar() || T > 9; });
    Then([this, InCar] { Check(TEXT("E, сел в машину"), InCar(), InCar() ? TEXT("да") : TEXT("нет")); Mark = City->GetCar()->GetXY(); }, [](float) { return true; });
    Wait(5, [this] { Key(EKeys::W, true); });
    Wait(2.5f, [this]
    {
        const float D = FVector2D::Distance(Mark, City->GetCar()->GetXY());
        Check(TEXT("Езда"), D > 14, FString::Printf(TEXT("%.0f м за 5 с, %.0f км/ч"), D, City->GetCar()->GetSpeed() * 3.6f));
        ReleaseAll();
        Key(EKeys::SpaceBar, true);
    });
    Wait(0.1f, [this] { ReleaseAll(); Key(EKeys::E, true); });
    Then([this] { ReleaseAll(); }, [this](float T) { return (T > .3f && Me()->Mount->IsOnFoot()) || T > 9; });
    Wait(1, [this, InCar, Where]
    {
        const float D = FVector2D::Distance(Where(), City->GetCar()->GetXY());
        Check(TEXT("E, вышел из машины"), !InCar() && Me() && !Me()->IsHidden() && D < 4, FString::Printf(TEXT("%.1f м от машины"), D));
        Key(EKeys::W, true);
    });
    Wait(0.1f, [this, Speed]
    {
        Check(TEXT("После машины управление работает"), Me() && !Me()->Arsenal->WantsAim() && Speed() > 420, FString::Printf(TEXT("%.0f см/с"), Speed()));
        ReleaseAll();
    });
    AddMountChecks();

    // Телепорты 1-9 и погода.
    static const FKey Digits[] = {EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
    static IConsoleVariable* Dev = IConsoleManager::Get().FindConsoleVariable(TEXT("Obolon.Dev")); // места по цифрам — только в режиме разработки
    Then([this] { Count = Bad = 0; Key(EKeys::T, true); Key(EKeys::G, true); Dev->Set(1); }, [](float) { return true; });
    for (int32 I = 0; I < 9; ++I)
    {
        Then([this, I] { ReleaseAll(); Key(Digits[I], true); }, Settled);
        Wait(0.5f, [] {});
        Then([this, I, Where, Feet]
        {
            const float Off = Feet() - City->GroundZ(Where());
            const bool bOk = Me()->GetCharacterMovement()->IsMovingOnGround() && City->Allows(Where()) && FMath::Abs(Off) < 60 && FVector2D::Distance(Where(), City->GetPlaces()[I]) < 12;
            ++Count;
            if (!bOk) { ++Bad; UE_LOG(LogTemp, Warning, TEXT("ObolonProbe bad place %d at %s, off %.0f"), I + 1, *Where().ToString(), Off); }
        }, [](float) { return true; });
    }
    Then([this] { Dev->Set(0); ReleaseAll(); Check(TEXT("Телепорты 1-9"), Bad == 0, FString::Printf(TEXT("%d мест, проблем %d"), Count, Bad)); }, [](float) { return true; });

    // H: семь типов домов по кругу.
    Then([this] { Count = Bad = 0; }, [](float) { return true; });
    for (int32 I = 0; I < 7; ++I)
    {
        Then([this] { ReleaseAll(); Key(EKeys::K, true); }, Settled);
        Then([this, I, Where]
        {
            ++Count;
            const FVector2D Sight = City->GetHouses()[2 * I + 1] - City->GetHouses()[2 * I];
            const float Turn = FMath::Abs(FMath::FindDeltaAngleDegrees(PC->GetControlRotation().Yaw, FMath::RadiansToDegrees(FMath::Atan2(Sight.Y, Sight.X))));
            if (FVector2D::Distance(Where(), City->GetHouses()[2 * I]) > 3 || Turn > 1 || !Me()->GetCharacterMovement()->IsMovingOnGround())
            {
                ++Bad;
                UE_LOG(LogTemp, Warning, TEXT("ObolonProbe bad house %d at %s"), I + 1, *Where().ToString());
            }
        }, [](float) { return true; });
    }
    Then([this] { ReleaseAll(); Check(TEXT("Дома P01-P07"), Bad == 0 && Count == 7, FString::Printf(TEXT("%d мест, проблем %d"), Count, Bad)); }, [](float) { return true; });

    RunInto(TEXT("Стены зданий держат"), 0x2000, 25, 3, [this, Where]
    {
        // Сетка грубая (0,75 м), поэтому «внутри» значит: здание со всех сторон на 1,5 м.
        const FVector2D P = Where();
        bool bInside = true;
        for (int32 A = 0; A < 8; ++A) bInside &= (City->ReadGrid(P + FVector2D(FMath::Cos(A * PI / 4), FMath::Sin(A * PI / 4)) * 1.5) & 0x2000) != 0;
        return !bInside;
    });
    RunInto(TEXT("Из воды возвращает на берег"), 0x4000, 15, 5, [this, Feet] { return Feet() > -400; });
    RunInto(TEXT("Край района не пускает"), 0x8000, 15, 4, [this, Where] { return City->InsideArea(Where()); });

    // Пробежка: случайные повороты, ни разу не провалиться под землю.
    Then([this] { City->Arrive(City->GetPlaces()[0], -89); }, Settled);
    Then([this] { Key(EKeys::W, true); Key(EKeys::LeftShift, true); Low = 1e9; High = 0; Tries = 0; Mark = City->GetPlaces()[0]; }, [this, Where, Feet](float T)
    {
        const int32 Turn = FMath::FloorToInt(T / 1.5f);
        if (Turn != Tries)
        {
            Tries = Turn;
            PC->SetControlRotation(FRotator(0, Random.FRandRange(-180, 180), 0));
            Me()->Stats->Refill();
            if (!Me()->IsSprinting()) { Key(EKeys::LeftShift, false); Key(EKeys::LeftShift, true); }
            Key(EKeys::SpaceBar, Turn % 2 == 0);
        }
        Low = FMath::Min(Low, Feet());
        High += Me()->GetVelocity().Size2D() * GetWorld()->GetDeltaSeconds() / 100;
        if (T < 90) return false;
        Check(TEXT("Пробежка 90 с"), Low > 40, FString::Printf(TEXT("%.0f м, самая низкая точка %.0f см"), High, Low));
        ReleaseAll();
        Me()->ObolonHurt(1000);
        return true;
    });
    // Экран смерти: R — очнуться у метро.
    Then([] {}, [this](float T) { return (UObolonCheckpointSubsystem::Get(this)->IsWaiting() && T > 2.6f) || T > 8; });
    Wait(0.2f, [this] { Key(EKeys::R, true); });
    Then([this] { Key(EKeys::R, false); }, Settled);
    Wait(0.1f, [this, Where]
    {
        Check(TEXT("Возрождение у метро"), Me() && Me()->Stats->GetHealth() == 100 && FVector2D::Distance(Where(), City->GetPlaces()[0]) < 12, FString::Printf(TEXT("здоровье %.0f"), Me()->Stats->GetHealth()));
    });
}