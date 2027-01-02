// Проверка помещений обычным персонажем: он сам ходит (W, Shift), нажимает E, F6, F7. Ни полёта, ни отключённых коллизий.
// Ключ -ObolonRooms=<сценарий> (Tools\Interiors\Check.ps1), отчёт: -RoomsOut=<файл>. Сценарии пишет Tools/Interiors/route.py.
// Строки сценария, метры и имена через пробел:
//   start x y z yaw            поставить на пол; только в начале или после restart
//   step текст                 заголовок части в отчёте
//   go x y z                   дойти прямо; z — высота пола в этой точке. run / walk — бег или шаг дальше
//   use ID                     повернуться, проверить, что объект под прицелом, нажать E и дождаться конца движения
//   is ID Состояние            дверь: Open, Locked… контейнер: Open, Empty… предмет: Taken
//   give Предмет               положить в сумку, если его там нет (только для сплошной проверки, sweep.py); empty — пустая сумка
//   has Предмет n | found ID | room ID Состояние | cell i j 0/1
//   most Предмет n             в сумке не больше n (предмет не удвоился)
//   tap ID | away ID           удержание, отпущенное слишком рано; удержание, при котором игрок отвернулся: действие не должно выполниться
//   break ID чем               удержание прерывает: back — шаг назад, destroy — объект исчез, far — игрока перенесли, tab — сумка,
//                              load — загрузка, car — игрок уже за рулём, dead — смерть. Действие не выполняется, управление остаётся
//   mash ID n                  n быстрых нажатий подряд
//   crouch                     присесть или встать
//   panel 0/1 | row столбец Строка 0/1 | pick столбец Строка [all] | close      окно хранилища, прилавка, отдыха
//   use Car | drive с поворот | out     сесть в машину, ехать, выйти; carat x y yaw — поставить машину
//   steer x y км/ч             проехать к точке, руль и газ теми же клавишами; brake — остановиться
//   use Mount.ID | ride с поворот Shift [снимок] | leave     сесть на самокат или лошадь, ехать (Shift нажат столько раз), сойти
//   mounted ID | place n       игрок в седле этого транспорта; Num n вместе с транспортом
//   bring ID x y z yaw         поставить транспорт в точку, z — высота нужного уровня дороги
//   map 0/1                    закрыть или открыть большую карту
//   hidden ID                  объект за стеной: прицел на него ничего не находит
//   says ID текст              подпись объекта под прицелом содержит текст
//   mark | did n               сколько действий выполнено с отметки
//   health n | health > n      поставить здоровье, проверить здоровье
//   save | load                F6, F7
//   wait с | jump | look yaw pitch | shot имя yaw pitch | torch
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "NiagaraSystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonArmory.h"
#include "ObolonCharacter.h"
#include "ObolonCheckpoint.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.h"
#include "ObolonHorse.h"
#include "ObolonInterior.h"
#include "ObolonMount.h"
#include "ObolonStand.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonScooter.h"
#include "ObolonEquipment.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponWheel.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ObolonVan.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonRooms : public FTickableGameObject
{
    TArray<TArray<FString>> Script;
    TArray<FString> Report;
    FString OutFile, Title;
    int32 At = -1, Fails = 0, Phase = 0, Steps = 0, Hitches = 0, Marked = 0, Before = 0;
    FVector2D CarFrom = FVector2D::ZeroVector;
    double CarWay = 0, CarTop = 0, ViaBest = 0, ViaAt = 0;
    /** Толчки машины: высота по времени за последние 0,3 с, наибольшее вертикальное ускорение и расхождение с асфальтом. */
    TArray<FVector2D> CarZ;
    double CarPush = 0, CarOff = 0, CarTurn = 0, LastPitch = 0;
    FVector2D PushAt = FVector2D::ZeroVector, OffAt = FVector2D::ZeroVector;
    int32 CarHits = 0, CarBacks = 0, Backs = 0, BackSide = 1;
    float BackFor = 0;
    bool bReady = false, bDone = false, bRun = false, bStepBad = false, bRise = false;
    /** Как идти: боком (W и D вместе), вприпрыжку, пригнувшись. */
    bool bSlant = false, bHop = false, bSneak = false;
    float Clock = 0, Stuck = 0, Held = 0, Total = 0, StepTime = 0, Walked = 0, Dead = 0;
    double Best = 0, MaxRise = 0, WorstMs = 0, Calm = 0;
    TArray<float> Frame, Gpu, Calls; // замер по частям сценария: только в окне (-Render)
    FVector LastL = FVector::ZeroVector;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;

    static bool Asked() { static const bool b = FString(FCommandLine::Get()).Contains(TEXT("-ObolonRooms=")); return b; }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonRooms, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { return !bDone && Asked(); }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    /** Кнопка действия: E или та, что названа ключом -RoomsKey=. Так проверяются другая клавиша и геймпад. */
    static const FKey& Hand() { static const FKey K = [] { FString N; return FParse::Value(FCommandLine::Get(), TEXT("RoomsKey="), N) ? FKey(*N) : EKeys::E; }(); return K; }
    void Key(FKey K, bool bDown) { if (PC.IsValid()) PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0.)); }
    double Feet() const { return Me()->GetActorLocation().Z - Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
    FString Here() const { if (!Me()) return TEXT("(за рулём)"); const FVector L = Me()->GetActorLocation() / 100; return FString::Printf(TEXT("(%.2f, %.2f, %.2f)"), L.X, L.Y, Feet() / 100); }

    void EndStep()
    {
        if (Title.IsEmpty()) return;
        ++Steps;
        if (CarWay > 0) Report.Add(FString::Printf(TEXT("      на машине %.0f м, до %.0f км/ч; вертикальное ускорение до %.1f м/с2 в (%.0f, %.0f); над асфальтом не более %.1f см в (%.0f, %.0f); остановок о препятствия %d, сдавал назад %d раз"), CarWay, CarTop, CarPush, PushAt.X, PushAt.Y, CarOff, OffAt.X, OffAt.Y, CarHits, CarBacks));
        CarWay = CarTop = CarPush = CarOff = 0;
        CarHits = CarBacks = 0;
        CarZ.Reset();
        Report.Add(FString::Printf(TEXT("%s%s: %.0f с, пройдено %.0f м, наибольший рывок по высоте %.0f см"), bStepBad ? TEXT("FAIL  ") : TEXT("OK    "), *Title, StepTime, Walked, MaxRise));
        if (Frame.Num() > 30)
        {
            auto Part = [](TArray<float>& A, float Q) { A.Sort(); return A[FMath::Min(A.Num() - 1, int32(A.Num() * Q))]; };
            int32 Long = 0;
            for (const float F : Frame) Long += F > 33;
            Report.Add(FString::Printf(TEXT("ЗАМЕР кадров %d; кадр, мс: медиана %.2f, 95%% %.2f, наибольший %.2f, дольше 33 мс: %d; GPU %.2f; вызовов отрисовки %.0f; память %.0f МБ"),
                Frame.Num(), Part(Frame, .5f), Part(Frame, .95f), Part(Frame, 1), Long, Part(Gpu, .5f), Part(Calls, .5f), FPlatformMemory::GetStats().UsedPhysical / 1048576.));
        }
        Frame.Reset(); Gpu.Reset(); Calls.Reset();
        Title.Reset(); bStepBad = false; StepTime = Walked = 0; MaxRise = 0;
    }
    void Bad(const FString& Why) { ++Fails; bStepBad = true; Report.Add(FString::Printf(TEXT("      ! строка %d «%s»: %s, персонаж в %s"), At + 1, *FString::Join(Script[At], TEXT(" ")), *Why, *Here())); }
    int32 Sweep = 0;
    float SweepAt = 0;
    void Next() { ++At; Clock = 0; Phase = 0; Stuck = 0; Held = 0; Best = MAX_dbl; Key(EKeys::W, false); Key(Hand(), false); if (bSlant) Key(EKeys::D, false); if (bHop) Key(EKeys::SpaceBar, false); }
    /** Дальше идти некуда: продолжить со следующего места, куда персонажа ставит сам сценарий. */
    void Skip()
    {
        for (int32 I = At + 1; I < Script.Num(); ++I)
            if (Script[I][0] == TEXT("start"))
            {
                Next();
                At = I > 0 && Script[I - 1][0] == TEXT("step") ? I - 1 : I;
                return;
            }
        Finish();
    }
    void Finish()
    {
        EndStep();
        Report.Add(FString::Printf(TEXT("ИТОГ  ошибок %d, частей %d, время в игре %.0f с, самый долгий кадр %.1f мс, кадров дольше 33 мс: %d"), Fails, Steps, Total, WorstMs, Hitches));
        FFileHelper::SaveStringArrayToFile(Report, *OutFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        bDone = true;
        FPlatformMisc::RequestExit(false);
    }

    /** Прицел на объект: середина его видимых размеров, а у открытой двери — сама створка. */
    static FVector Aim(const AActor* A)
    {
        FVector C, E;
        A->GetActorBounds(true, C, E, false);
        if (E.IsNearlyZero()) return A->GetActorLocation() + FVector(0, 0, 100);
        // У распахнутых ворот посередине пусто: смотреть надо на ближнюю створку.
        const APlayerController* PC = A->IsA<AObolonDoor>() ? A->GetWorld()->GetFirstPlayerController() : nullptr;
        if (!PC || !PC->GetPawn()) return C;
        const FVector Eye = PC->GetPawn()->GetPawnViewLocation(); // ближнюю к герою, а не к камере
        double Best = MAX_dbl;
        A->ForEachComponent<UStaticMeshComponent>(false, [&](const UStaticMeshComponent* M)
        {
            if (!M->GetStaticMesh() || M->GetCollisionResponseToChannel(ObolonUse::Target) == ECR_Ignore) return;
            // Луч к центру створки, но не дальше полуметра от ближнего края.
            const FBox B = M->Bounds.GetBox();
            const FVector Near = B.GetClosestPointTo(Eye), To = Near + (B.GetCenter() - Near).GetClampedToMaxSize(50);
            if (const double D = FVector::Dist(Eye, Near); D < Best) { Best = D; C = To; }
        });
        return C;
    }
    void Feel(const AObolonVan* Car, float Dt)
    {
        const FVector At_ = Car->GetActorLocation();
        const double T = CarZ.Num() ? CarZ.Last().X + Dt : 0;
        const float V = FMath::Abs(Car->GetSpeed());
        // Скорость пропала за один кадр, а тормоз не нажат: машина упёрлась.
        if (CarTurn > 4 && V == 0) ++CarHits;
        CarTurn = V;
        if (V < 1 || City->IsHolding()) { CarZ.Reset(); return; }
        CarZ.Add(FVector2D(T, At_.Z / 100));
        while (CarZ.Num() > 3 && T - CarZ[0].X > .3) CarZ.RemoveAt(0);
        if (T - CarZ[0].X > .27)
        {
            // Высоты в начале, середине и конце окна 0,3 с: вторая разность — ускорение, которое чувствует водитель.
            const FVector2D A = CarZ[0], C = CarZ.Last(), M = CarZ[CarZ.Num() / 2];
            const double Push = FMath::Abs((C.Y - M.Y) / (C.X - M.X) - (M.Y - A.Y) / (M.X - A.X)) / ((C.X - A.X) / 2);
            if (Push > 20) UE_LOG(LogTemp, Verbose, TEXT("Толчок %.0f м/с2 в (%.2f, %.2f), высоты %.2f %.2f %.2f, скорость %.0f"), Push, Car->GetXY().X, Car->GetXY().Y, A.Y, M.Y, C.Y, V * 3.6);
            if (Push > CarPush) { CarPush = Push; PushAt = Car->GetXY(); }
        }
        FHitResult Hit;
        FCollisionQueryParams Q(TEXT("ObolonRooms"), true, Car);
        // Только сама поверхность ячейки: завалы и заграждения на дороге в счёт не идут.
        TArray<FHitResult> Hits;
        GetTickableGameObjectWorld()->LineTraceMultiByObjectType(Hits, At_ + FVector(0, 0, 60), At_ - FVector(0, 0, 600), FCollisionObjectQueryParams(ECC_WorldStatic), Q);
        if (const FHitResult* Road = Hits.FindByPredicate([](const FHitResult& H) { return Cast<UProceduralMeshComponent>(H.GetComponent()) != nullptr; }))
            Hit = *Road;
        if (Hit.bBlockingHit || Hit.GetComponent())
            if (const double Off = FMath::Abs(At_.Z - Hit.ImpactPoint.Z); Off > CarOff) { CarOff = Off; OffAt = Car->GetXY(); }
    }
    /** Строки, которые выполняются за рулём. */
    void InCar(const TArray<FString>& P, float Dt)
    {
        AObolonVan* Car = City->GetCar();
        if (!Car) return;
        LastL = FVector(Car->GetXY(), 0) * 100;
        Feel(Car, Dt);
        if (P[0] == TEXT("use")) { Key(Hand(), false); if (Me()->Mount->IsMounted()) Next(); else if (Clock > 12) { Bad(TEXT("посадка не закончилась")); Next(); } }
        else if (P[0] == TEXT("drive"))
        {
            if (Phase == 0) { CarFrom = Car->GetXY(); Phase = 1; Clock = 0; Key(EKeys::W, true); if (const double Turn = FCString::Atod(*P[2])) Key(Turn > 0 ? EKeys::D : EKeys::A, true); return; }
            if (Clock < FCString::Atof(*P[1])) return;
            for (const FKey& K : {EKeys::W, EKeys::A, EKeys::D}) Key(K, false);
            if (Phase == 1)
            {
                const double Way = FVector2D::Distance(CarFrom, Car->GetXY());
                if (Way < 2) Bad(FString::Printf(TEXT("машина проехала %.1f м"), Way));
                Report.Add(FString::Printf(TEXT("      машина: %.0f м, %.0f км/ч"), Way, Car->GetSpeed() * 3.6f));
                Phase = 2; Clock = 0; Key(EKeys::SpaceBar, true);
                return;
            }
            if (FMath::Abs(Car->GetSpeed()) > .3f && Clock < 8) return;
            Key(EKeys::SpaceBar, false); Next();
        }
        else if (P[0] == TEXT("steer") || P[0] == TEXT("brake"))
        {
            const float Kmh = Car->GetSpeed() * 3.6f;
            if (P[0] == TEXT("brake")) { Key(EKeys::W, false); Key(EKeys::A, false); Key(EKeys::D, false); Key(EKeys::SpaceBar, Kmh > 1); if (Kmh <= 1 || Clock > 8) Next(); return; }
            const FVector2D To(FCString::Atod(*P[1]), FCString::Atod(*P[2])), D = To - Car->GetXY();
            const double Left = D.Size();
            // Следующая точка берётся чуть раньше, чем машина до неё доедет: на скорости — раньше.
            // Точка уже позади или следующая ближе, чем она к этой: ехать дальше, а не кружить вокруг неё.
            bool bPassed = false;
            if (const TArray<FString> N = Script.IsValidIndex(At + 1) ? Script[At + 1] : TArray<FString>(); Phase != 2 && N.Num() >= 4 && N[0] == TEXT("steer"))
            {
                const FVector2D Next(FCString::Atod(*N[1]), FCString::Atod(*N[2]));
                bPassed = Left < 7 && (FVector2D::Distance(Car->GetXY(), Next) < FVector2D::Distance(To, Next) || FVector2D::DotProduct(D, Next - To) < 0);
            }
            else bPassed = Left < 12 && Clock > 2 && FMath::Abs(FMath::FindDeltaAngleDegrees(double(Car->GetYaw()), FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)))) > 50; // конец поездки сбоку
            if (bPassed || Left < 2.2 + FMath::Abs(Kmh) * .05) { CarWay += FVector2D::Distance(CarFrom, Car->GetXY()); CarFrom = Car->GetXY(); ++At; Clock = 0; Phase = 0; Stuck = 0; Best = MAX_dbl; Key(EKeys::S, false); return; }
            // Упёрлась: сдать назад с вывернутыми колёсами и ехать дальше, как сделал бы водитель.
            if (Phase == 2)
            {
                Key(EKeys::W, false); Key(EKeys::SpaceBar, false); Key(EKeys::S, Kmh > -9); Key(EKeys::A, BackSide > 0); Key(EKeys::D, BackSide < 0);
                BackFor += Dt;
                if (BackFor > 2.2f) { Key(EKeys::S, false); Phase = 1; Best = Left; Stuck = 0; }
                return;
            }
            if (Phase == 0) { Phase = 1; Backs = 0; if (CarFrom.IsZero() || FVector2D::Distance(CarFrom, Car->GetXY()) > 40) CarFrom = Car->GetXY(); }
            const double Off = FMath::FindDeltaAngleDegrees(double(Car->GetYaw()), FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
            const double Want = FMath::Min(FCString::Atod(*P[3]), FMath::Abs(Off) > 40 ? 9. : FMath::Abs(Off) > 12 ? 18. : 200.);
            Key(EKeys::D, Off > 1.5); Key(EKeys::A, Off < -1.5);
            Key(EKeys::W, Kmh < Want); Key(EKeys::SpaceBar, Kmh > Want + 9);
            CarTop = FMath::Max(CarTop, double(Kmh));
            // Разворот вокруг точки — не остановка: время идёт втрое медленнее.
            if (Left < Best - .3) { Best = Left; Stuck = 0; } else Stuck += Kmh > 3 && FMath::Abs(Off) > 30 ? Dt / 3 : Dt;
            if (Stuck > .5 && FMath::Fmod(Clock, .5f) < Dt) UE_LOG(LogTemp, Verbose, TEXT("Водитель: строка %d, точка %.1f м под углом %.0f, машина (%.1f, %.1f) %.0f град., %.1f км/ч, попытка %d, часы %.1f"), At, Left, Off, Car->GetXY().X, Car->GetXY().Y, Car->GetYaw(), Kmh, Backs, Clock);
            if (Stuck > .8 && Kmh < 1 && Backs < 5 && !City->IsHolding()) { ++Backs; ++CarBacks; BackFor = 0; BackSide = (Off > 0) == (Backs % 2 == 1) ? 1 : -1; Phase = 2; return; }
            if (Stuck > 6 && !City->IsHolding()) { Bad(FString::Printf(TEXT("машина не едет: до точки %.1f м, стоит в (%.1f, %.1f)"), Left, Car->GetXY().X, Car->GetXY().Y)); ++At; Clock = 0; Phase = 0; Stuck = 0; Best = MAX_dbl; }
        }
        else if (P[0] == TEXT("wait")) { if (Clock > FCString::Atof(*P[1])) Next(); }
        else if (P[0] == TEXT("cell")) { if (UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld())->IsCellLoaded(FIntPoint(FCString::Atoi(*P[1]), FCString::Atoi(*P[2]))) == (FCString::Atoi(*P[3]) > 0)) Next(); else if (Clock > 12) { Bad(TEXT("ячейка в другом состоянии")); Next(); } }
        else if (P[0] == TEXT("out"))
        {
            if (Phase == 0) { Key(Hand(), true); Phase = 1; Clock = 0; }
            else if (Clock > .1f) { Key(Hand(), false); if (Clock > 8) { Bad(TEXT("из машины не выйти")); Next(); } }
        }
        else if (P[0] == TEXT("shot") || P[0] == TEXT("step")) { if (P[0] == TEXT("step")) { EndStep(); TArray<FString> T = P; T.RemoveAt(0); Title = FString::Join(T, TEXT(" ")); } Next(); }
        else { Bad(TEXT("персонаж в машине")); Next(); }
    }

    /** Что стоит впереди транспорта и вокруг него. */
    static FString Around(const AActor* M, const UObolonMountSeat* Seat)
    {
        auto Name = [](const FHitResult& H) { const auto* C = Cast<UStaticMeshComponent>(H.GetComponent()); return FString::Printf(TEXT("%s/%s, выше земли на %.0f см, наклон %.2f"), *GetNameSafe(H.GetActor()), C && C->GetStaticMesh() ? *C->GetStaticMesh()->GetName() : *GetNameSafe(H.GetComponent()), H.ImpactPoint.Z, H.ImpactNormal.Z); };
        const FVector G = Seat->GetGround(), Half(Seat->HalfSize.X, Seat->HalfSize.Y, 30), From = G + FVector(0, 0, 60);
        FCollisionQueryParams Q(TEXT("ObolonRoomsAround"), false, M);
        if (Seat->GetRider()) Q.AddIgnoredActor(Seat->GetRider());
        FString Out;
        for (const double Side : {1., -1.})
        {
            FHitResult H;
            const FVector To = From + M->GetActorForwardVector() * 300 * Side;
            if (M->GetWorld()->SweepSingleByChannel(H, From, To, M->GetActorQuat(), ECC_Pawn, FCollisionShape::MakeBox(Half), Q)) { H.ImpactPoint.Z -= G.Z; Out += FString::Printf(TEXT("; %s в %.1f м: %s"), Side > 0 ? TEXT("впереди") : TEXT("сзади"), H.Distance / 100, *Name(H)); }
        }
        return Out.IsEmpty() ? TEXT("; вокруг свободно") : Out;
    }

    /** Строки, которые выполняются в седле. false — строка общая с пешим персонажем (снимок, ожидание, сохранение). */
    bool Riding(const TArray<FString>& P)
    {
        UObolonMountComponent* Mine = Me()->Mount;
        const AActor* M = Mine->GetMount();
        const IObolonMountable* Ride = Cast<IObolonMountable>(M);
        const FString& Do = P[0];
        if (!Ride) return false;
        const FVector2D At_ = FVector2D(M->GetActorLocation()) / 100;
        if (Do == TEXT("use"))
        {
            if (Clock > .06f) Key(Hand(), false);
            if (Mine->IsMounted() && Clock > 1) Next(); else if (Clock > 5) { Bad(TEXT("посадка не закончилась")); Next(); }
        }
        else if (Do == TEXT("ride"))
        {
            const int32 Shifts = FCString::Atoi(*P[3]);
            const float Long = FMath::Abs(FCString::Atof(*P[1]));
            const bool bBack = FCString::Atof(*P[1]) < 0; // отрицательное время: задним ходом
            if (Phase == 0) { CarFrom = At_; CarTop = 0; Phase = 1; Clock = 0; Key(bBack ? EKeys::S : EKeys::W, true); return true; }
            CarTop = FMath::Max(CarTop, double(M->GetVelocity().Size2D() * .036));
            if (Phase == 1)
            {
                const int32 Press = int32((Clock - .4f) / .25f); // нажата, отпущена, нажата…
                Key(EKeys::LeftShift, Clock > .4f && Press < Shifts * 2 && Press % 2 == 0);
                if (const double Turn = FCString::Atod(*P[2])) Key(Turn > 0 ? EKeys::D : EKeys::A, Clock > .8f);
                if (P.IsValidIndex(4) && Held == 0 && Clock > Long * .7f) { FString Dir; Held = 1; if (FApp::CanEverRender() && FParse::Value(FCommandLine::Get(), TEXT("RoomsShots="), Dir)) FScreenshotRequest::RequestScreenshot(Dir / P[4] + TEXT(".png"), true, false); }
                if (Clock < Long) return true;
                for (const FKey& K : {EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::LeftShift}) Key(K, false);
                const double Way = FVector2D::Distance(CarFrom, At_);
                if (Way < (bBack ? Long * .4f : FCString::Atod(*P[2]) ? 1.5f : Long)) Bad(FString::Printf(TEXT("проехал всего %.1f м"), Way) + Around(M, Ride->GetSeat()));
                Report.Add(FString::Printf(TEXT("      %s: %.0f м, до %.0f км/ч, стоит в (%.1f, %.1f)"), *Ride->GetSeat()->MountName.ToString(), Way, CarTop, At_.X, At_.Y));
                CarTop = 0; Phase = 2; Clock = 0; Key(EKeys::LeftControl, true);
                return true;
            }
            if (FMath::Abs(Ride->GetMountSpeed()) > 5 && Clock < 6) return true;
            Key(EKeys::LeftControl, false); Next();
        }
        else if (Do == TEXT("via")) // via x y z [км/ч] [метры]: едет к точке и проверяет высоту; несколько подряд — путь без остановок
        {
            const FVector2D Way = FVector2D(FCString::Atod(*P[1]), FCString::Atod(*P[2])) - At_;
            const double Far = Way.Size(), Fast = P.IsValidIndex(4) ? FCString::Atod(*P[4]) : 12, Near = P.IsValidIndex(5) ? FCString::Atod(*P[5]) : 1.3;
            const double Off = FMath::FindDeltaAngleDegrees(double(M->GetActorRotation().Yaw), FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))), V = Ride->GetMountSpeed() * .036;
            const bool bHorse = M->IsA<AObolonHorseCharacter>();
            if (Phase == 2) // последняя точка: остановиться
            {
                if (FMath::Abs(Ride->GetMountSpeed()) < 5 || Clock > 6) { Key(EKeys::LeftControl, false); Next(); }
                return true;
            }
            if (Phase == 0) { Phase = 1; Clock = 0; ViaBest = Far; ViaAt = 0; Key(EKeys::LeftControl, false); }
            if (Far < ViaBest - .15) { ViaBest = Far; ViaAt = Clock; }
            const double Rise = Ride->GetSeat()->GetGround().Z / 100 - FCString::Atod(*P[3]);
            if (Far < Near || Clock - ViaAt > 7)
            {
                if (Far >= Near) Bad(FString::Printf(TEXT("не доехал до (%s, %s) %.1f м, стоит в (%.1f, %.1f)"), *P[1], *P[2], Far, At_.X, At_.Y) + Around(M, Ride->GetSeat()));
                else if (FMath::Abs(Rise) > .5) Bad(FString::Printf(TEXT("проехал на другой высоте: на %.2f м"), Rise));
                for (const FKey& K : {EKeys::W, EKeys::A, EKeys::D, EKeys::LeftShift, EKeys::LeftControl}) Key(K, false);
                if (Far >= Near) { Mine->Abort(); Skip(); }
                else if (Script.IsValidIndex(At + 1) && Script[At + 1][0] == TEXT("via")) Next();
                else { Phase = 2; Clock = 0; Key(EKeys::LeftControl, true); }
                return true;
            }
            const double Allow = FMath::Abs(Off) > 40 ? 5 : FMath::Abs(Off) > 14 ? FMath::Min(Fast, 9.) : Fast;
            Key(EKeys::W, bHorse || V < Allow);
            Key(EKeys::LeftControl, !bHorse && V > Allow * 1.25 + 2);
            if (bHorse) Key(EKeys::LeftShift, Fast > 9 && V < 9 && FMath::Fmod(Clock, .8f) > .4f); // рысь
            Key(EKeys::D, Off > 3);
            Key(EKeys::A, Off < -3);
            CarTop = FMath::Max(CarTop, V);
        }
        else if (Do == TEXT("leave"))
        {
            if (Phase == 0) { Key(Hand(), true); Phase = 1; Clock = 0; }
            else if (Clock > .1f) { Key(Hand(), false); if (Clock > 4) { Bad(TEXT("не сойти")); Mine->Abort(); Next(); } }
        }
        else if (Do == TEXT("mounted")) { if (!Mine->IsMounted() && Clock < 6) return true; if (Ride->GetSeat()->GetObjectId() != FName(*P[1])) Bad(TEXT("в седле другого транспорта")); Next(); }
        else if (Do == TEXT("place"))
        {
            static const FKey Pad[] = {EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
            const int32 N = FMath::Clamp(FCString::Atoi(*P[1]), 1, 9) - 1;
            if (Phase == 0) { Key(Pad[N], true); Phase = 1; Clock = 0; return true; }
            Key(Pad[N], false);
            if (Clock < 3 || (City->IsHolding() && Clock < 25)) return true;
            if (const double Off = FVector2D::Distance(At_, City->GetPlaces()[N]); Off > 15) Bad(FString::Printf(TEXT("до места %.0f м"), Off));
            Next();
        }
        else return false;
        return true;
    }

    FString StateOf(FName Id) const
    {
        auto* Registry = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld());
        if (const AActor* A = Registry->GetCellObjectActor(Id))
        {
            if (const auto* D = Cast<AObolonDoor>(A)) return StaticEnum<EObolonDoorState>()->GetNameStringByValue(int64(D->GetState()));
            if (const auto* C = Cast<AObolonLootContainer>(A)) return StaticEnum<EObolonContainerState>()->GetNameStringByValue(int64(C->GetState()));
            if (const auto* W = Cast<AObolonSwitch>(A)) return W->IsOn() ? TEXT("On") : TEXT("Off");
            if (const auto* G = Cast<AObolonGenerator>(A)) return StaticEnum<EObolonGeneratorState>()->GetNameStringByValue(int64(G->GetState()));
            if (const auto* V = Cast<AObolonDevice>(A)) return V->IsWorking() ? TEXT("Works") : V->IsOn() ? TEXT("Waits") : TEXT("Off");
            if (const auto* N = Cast<AObolonNotice>(A)) return N->WasRead() ? TEXT("Read") : TEXT("New");
            if (const auto* T = Cast<IObolonMountable>(A)) return T->GetSeat()->IsTied() ? T->GetSeat()->GetStand().ToString() : TEXT("Free"); // привязан или припаркован: где
            return TEXT("Here");
        }
        const FObolonCellObjectState* S = Registry->PeekState(Id);
        return S && S->bRemoved ? TEXT("Taken") : TEXT("Absent");
    }

    /** Всё, что должно пережить перезапуск: место, вещи, оружие, одежда и каждое изменение мира. Строка на вещь. */
    static FString Everything(const AObolonCharacter& Who, const AObolonPlayer& Player)
    {
        TArray<FString> Out;
        auto Gun = [](const FObolonWeaponInstance& I) { return FString::Printf(TEXT("%s %s %.1f %d"), *I.WeaponID.ToString(), *I.InstanceID.ToString(), I.Durability, I.CurrentAmmo); };
        for (const auto& S : Player.Inventory->GetWeapons()) Out.Add(TEXT("gun ") + Gun(S.Item));
        for (const auto& S : Player.Inventory->GetStacks()) Out.Add(FString::Printf(TEXT("cell %s %d"), *S.ItemID.ToString(), S.Count));
        for (const auto& G : Player.Inventory->GetGear()) Out.Add(TEXT("gear ") + G.GearID.ToString() + G.InstanceID.ToString());
        for (const auto& G : Who.Equipment->GetItems()) Out.Add(TEXT("worn ") + G.GearID.ToString() + G.InstanceID.ToString());
        Out.Add(TEXT("hand ") + Who.Arsenal->GetItemId().ToString());
        Out.Add(FString::Printf(TEXT("health %.1f"), Who.Stats->GetHealth()));
        Out.Add(FString::Printf(TEXT("feet %d %d %d"), FMath::RoundToInt(Who.GetActorLocation().X / 50), FMath::RoundToInt(Who.GetActorLocation().Y / 50), FMath::RoundToInt(Who.GetActorLocation().Z / 100)));
        Out.Add(TEXT("cigarette ") + Who.Smoking->GetBrand().ToString());
        TArray<FObolonCellObjectState> All;
        UObolonWorldRegistrySubsystem::Get(&Who)->GetAllStates(All);
        for (const auto& S : All)
        {
            if (!S.bRemoved && !S.bMoved && S.Values.IsEmpty()) continue;
            TArray<FString> Values;
            for (const auto& V : S.Values) Values.Add(V.Key.ToString() + TEXT("=") + V.Value.Left(160));
            Values.Sort();
            Out.Add(FString::Printf(TEXT("world %s %d %s"), *S.ObjectId.ToString(), S.bRemoved, *FString::Join(Values, TEXT("|"))));
        }
        Out.Sort();
        return FString::Join(Out, TEXT("\n"));
    }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        Clock += Dt;
        if (!bReady)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (auto* Mine = AObolonPlayer::Get(W)) Mine->Inventory->bUnlimited = true; // проверяются комнаты; вместимость проверяют Bag и Pass
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 3) return;
            FString File;
            TArray<FString> Rows;
            FParse::Value(FCommandLine::Get(), TEXT("ObolonRooms="), File);
            FParse::Value(FCommandLine::Get(), TEXT("RoomsOut="), OutFile);
            if (OutFile.IsEmpty() || !FFileHelper::LoadFileToStringArray(Rows, *File)) { UE_LOG(LogTemp, Error, TEXT("ObolonRooms: no script or no -RoomsOut")); bDone = true; FPlatformMisc::RequestExit(false); return; }
            for (const FString& R : Rows) { TArray<FString> P; R.ParseIntoArrayWS(P); if (P.Num() && !P[0].StartsWith(TEXT("#"))) Script.Add(P); }
            bReady = true;
            LastL = Me()->GetActorLocation();
            Next();
            return;
        }
        Total += Dt; StepTime += Dt;
        const double Ms = FApp::GetDeltaTime() * 1000;
        if (Total > 3 && !City->IsHolding()) { WorstMs = FMath::Max(WorstMs, Ms); Hitches += Ms > 33; }
        if (!Script.IsValidIndex(At)) { if (Me()) Finish(); return; }
        const TArray<FString>& P = Script[At];
        const FString& Do = P[0];
        // Экран смерти: R — очнуться у метро. Отпускает, когда экран закрылся.
        if (auto* Points = UObolonCheckpointSubsystem::Get(W); Points && Points->IsWaiting()) { Dead += Dt; if (Dead > 2 && !bRise) { bRise = true; Key(EKeys::R, true); } return; }
        if (bRise) { bRise = false; Key(EKeys::R, false); }
        Dead = 0;
        if (!Me()) return;
        if (Me()->Mount->GetMount() && Me()->Mount->GetMount() == City->GetCar()) { InCar(P, Dt); return; }
        Calm = Do == TEXT("shot") || Do == TEXT("start") || Do == TEXT("load") || City->IsHolding() ? 0 : Calm + Dt; // снимок сам держит кадр
        if (Calm > .7 && FApp::CanEverRender()) { Frame.Add(Ms); Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))); Calls.Add(GNumDrawCallsRHI[0]); }
        auto Num = [&P](int32 I) { return P.IsValidIndex(I) ? FCString::Atod(*P[I]) : 0.; };
        AObolonCharacter* Who = Me();
        const FVector L = Who->GetActorLocation();
        auto* Rooms = UObolonInteriorSubsystem::Get(W);
        auto* Registry = UObolonWorldRegistrySubsystem::Get(W);
        const AObolonPlayer* Player = AObolonPlayer::Get(W);
        if (Do != TEXT("start") && Do != TEXT("load") && FVector::Dist2D(L, LastL) < 60) { Walked += FVector::Dist2D(L, LastL) / 100; if (Who->GetCharacterMovement()->IsMovingOnGround()) MaxRise = FMath::Max(MaxRise, FMath::Abs(L.Z - LastL.Z)); }
        LastL = L;

        if (!Who->Mount->IsOnFoot() && Riding(P)) return;
        if (Do == TEXT("step")) { EndStep(); TArray<FString> T = P; T.RemoveAt(0); Title = FString::Join(T, TEXT(" ")); Next(); }
        else if (Do == TEXT("run")) { bRun = true; Next(); }
        else if (Do == TEXT("walk")) { bRun = false; Next(); }
        else if (Do == TEXT("slant")) { Next(); bSlant = Num(1) > 0; }
        else if (Do == TEXT("hop")) { Next(); bHop = Num(1) > 0; }
        else if (Do == TEXT("sneak")) { Next(); bSneak = Num(1) > 0; Key(EKeys::C, bSneak); }
        else if (Do == TEXT("start"))
        {
            if (Phase == 0) { City->PlaceAt(Who, FVector(Num(1), Num(2), Num(3)) * 100, FRotator(0, Num(4), 0)); Phase = 1; Clock = 0; return; }
            if (Clock > 25) { Bad(TEXT("место старта не загрузилось")); Skip(); return; }
            if (Clock < .6f || City->IsHolding() || !Who->GetCharacterMovement()->IsMovingOnGround()) return;
            if (FVector::Dist2D(L, FVector(Num(1), Num(2), 0) * 100) > 150) Bad(TEXT("персонаж поставлен в другое место"));
            Next();
        }
        else if (Do == TEXT("go"))
        {
            const FVector To = FVector(Num(1), Num(2), Num(3)) * 100;
            const FVector2D Dir = FVector2D(To - L);
            const double Left = Dir.Size();
            // Дальше остановка или крутой поворот: кнопку отпускают на тормозной путь раньше, иначе герой проедет место и встанет под створку двери.
            const TArray<FString>* Then = Script.IsValidIndex(At + 1) ? &Script[At + 1] : nullptr;
            const bool bTurn = Then && (*Then)[0] == TEXT("go") && Then->Num() > 2 && ((FVector2D(FCString::Atof(*(*Then)[1]), FCString::Atof(*(*Then)[2])) * 100 - FVector2D(To)).GetSafeNormal() | Dir.GetSafeNormal()) < .5;
            const bool bHalt = !bHop && Then && (bTurn || (*Then)[0] != TEXT("go")) && Who->GetCharacterMovement()->IsMovingOnGround();
            if (bHalt && Left < Who->GetHalt() + 8 && Who->GetVelocity().Size2D() > 40 && Clock < 60) { for (const FKey& K : {EKeys::W, EKeys::D, EKeys::LeftShift}) Key(K, false); return; }
            if (Left < (bHop ? 160 : bRun ? 45 : 22)) // в прыжке не свернуть
            {
                if (bHop && Who->GetCharacterMovement()->IsFalling()) { Next(); return; }
                if (Who->GetCharacterMovement()->IsFalling() && Clock < 6) return; // спрыгнул: судить о высоте после приземления
                if (const double Off = FMath::Abs(Feet() - To.Z); Off > 42) { Bad(FString::Printf(TEXT("пол на %.0f см не там, где должен"), Feet() - To.Z)); if (Off > 150) { Skip(); return; } }
                Key(EKeys::LeftShift, false);
                Next();
                return;
            }
            PC->SetControlRotation(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)) - (bSlant && Left > 90 ? 45 : 0), 0)); // у самой точки прямо: боком вокруг неё можно ходить бесконечно
            Key(EKeys::W, true);
            if (bSlant) Key(EKeys::D, Left > 90);
            if (bHop) Key(EKeys::SpaceBar, FMath::Fmod(Clock, 1.f) < .15f);
            if (bRun) Key(EKeys::LeftShift, true);
            if (Left < Best - 2) { Best = Left; Stuck = 0; } else Stuck += Dt;
            if (Stuck > 2.2f && !City->IsHolding())
            {
                FHitResult Hit;
                FCollisionQueryParams Q(TEXT("ObolonRooms"), false, Who);
                W->SweepSingleByChannel(Hit, L, L + FVector(Dir.GetSafeNormal() * 60, 0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30, 70), Q);
                const auto* Inst = Cast<UStaticMeshComponent>(Hit.GetComponent());
                FHitResult Foot;
                W->SweepSingleByChannel(Foot, L, L + FVector(Dir.GetSafeNormal() * 30, 0), FQuat::Identity, ECC_Pawn, Who->GetCapsuleComponent()->GetCollisionShape(), Q);
                const auto& Floor = Who->GetCharacterMovement()->CurrentFloor;
                Report.Add(FString::Printf(TEXT("      ногой: %s нормаль %s на %.1f см над подошвой, через %.1f см%s; пол %.1f см нормаль %s, скорость %s"), *GetNameSafe(Foot.GetComponent()), *Foot.ImpactNormal.ToCompactString(), Foot.ImpactPoint.Z - Feet(), Foot.Distance,
                    Foot.bStartPenetrating ? TEXT(", внутри") : TEXT(""), Floor.GetDistanceToFloor(), *Floor.HitResult.ImpactNormal.ToCompactString(), *Who->GetVelocity().ToCompactString()));
                Bad(FString::Printf(TEXT("застрял, осталось %.1f м, мешает %s %s"), Left / 100, *GetNameSafe(Hit.GetActor()), Inst ? *GetNameSafe(Inst->GetStaticMesh()) : *GetNameSafe(Hit.GetComponent())));
                Skip();
            }
        }
        else if (Do == TEXT("out")) { if (Clock > .5f && Who->GetCharacterMovement()->IsMovingOnGround()) Next(); else if (Clock > 5) { Bad(TEXT("после выхода из машины персонаж не стоит на земле")); Next(); } }
        else if (Do == TEXT("carat")) { if (AObolonVan* Car = City->GetCar()) Car->SetAt(FVector2D(Num(1), Num(2)), Num(3)); Next(); }
        else if (Do == TEXT("crouch")) { if (Phase == 0) { Key(EKeys::C, true); Phase = 1; } else { Key(EKeys::C, false); if (Clock > .6f) Next(); } }
        else if (Do == TEXT("mark")) { Marked = Who->Interaction->GetCompleted(); Next(); }
        else if (Do == TEXT("did")) { if (const int32 N = Who->Interaction->GetCompleted() - Marked; N != int32(Num(1))) Bad(FString::Printf(TEXT("выполнено действий: %d"), N)); Next(); }
        else if (Do == TEXT("bag"))
        {
            // Настоящая сумка: пустые карманы, обычный рюкзак и куртка, место кончается.
            if (Player)
            {
                TArray<FGuid> Guns;
                for (const FObolonSlot& S : Player->Inventory->GetWeapons()) Guns.Add(S.Item.InstanceID);
                FObolonWeaponInstance Out;
                for (const FGuid& Id : Guns) Who->Arsenal->TakeInstance(Id, Out);
                Player->Inventory->Clear();
                Player->Inventory->bUnlimited = false;
                TArray<FObolonGearItem> Wear;
                for (const TCHAR* Id : {TEXT("Backpack"), TEXT("Jacket")}) if (const auto* A = UObolonGearLibrary::Get()->FindArmor(Id)) Wear.Add(FObolonGearItem::Make(A));
                Who->Equipment->SetItems(Wear);
            }
            Next();
        }
        else if (Do == TEXT("most")) { const int32 N = Player ? Player->Inventory->Has(FName(*P[1])) : 0; if (N > int32(Num(2))) Bad(FString::Printf(TEXT("в инвентаре %d"), N)); Next(); }
        else if (Do == TEXT("health"))
        {
            if (P[1] == TEXT(">")) { if (Who->Stats->GetHealth() <= Num(2)) Bad(FString::Printf(TEXT("здоровье %.0f"), Who->Stats->GetHealth())); }
            else if (const float Cut = Who->Stats->GetHealth() - Num(1); Cut > 0) Who->Stats->Damage(Cut);
            Next();
        }
        else if (Do == TEXT("panel")) { if (Player && Player->IsPanelOpen() == (Num(1) > 0)) Next(); else if (Clock > 3) { Bad(TEXT("окно в другом состоянии")); Next(); } }
        else if (Do == TEXT("close"))
        {
            if (Phase == 0 && P.IsValidIndex(1) && Player && !Player->IsPanelOpen()) { Next(); return; } // close any: окна могло и не быть
            if (Phase == 0) { Key(EKeys::Tab, true); Phase = 1; Clock = 0; return; }
            Key(EKeys::Tab, false);
            if (Clock < .15f) return;
            if (Player && Player->IsPanelOpen()) Bad(TEXT("окно не закрылось"));
            Next();
        }
        else if (Do == TEXT("tab"))
        {
            // Раздел прилавка листается клавишей F.
            if (PC->IsInputKeyDown(EKeys::F)) { if (Clock > .05f) { Key(EKeys::F, false); Clock = 0; } return; }
            const UObolonPanelWidget* Window = Player && Player->IsPanelOpen() ? Player->GetPanel() : nullptr;
            if (!Window || Held > 24) { Bad(TEXT("раздела нет")); Next(); return; }
            if (Window->GetPage().Tab == int32(Num(1))) { Next(); return; }
            if (Clock < .05f) return;
            Key(EKeys::F, true);
            ++Held; // считаются нажатия, а не кадры
            Clock = 0;
        }
        else if (Do == TEXT("row") || Do == TEXT("pick"))
        {
            // Нажатая клавиша отпускается первой: выбор мог закрыть окно или убрать строку.
            if (Do == TEXT("pick")) for (const FKey& K : {EKeys::Left, EKeys::Right, EKeys::Down, EKeys::Up, Hand(), EKeys::X}) if (PC->IsInputKeyDown(K)) { if (Clock > .05f) { Key(K, false); Clock = 0; if (K == Hand() || K == EKeys::X) Next(); } return; }
            const UObolonPanelWidget* Window = Player && Player->IsPanelOpen() ? Player->GetPanel() : nullptr;
            if (!Window) { if (Clock > 2) { Bad(TEXT("окна нет")); Next(); } return; }
            const int32 Side = int32(Num(1));
            const FName Want(*P[2]);
            // У оружия и одежды строка названа номером экземпляра: ищем по имени вещи.
            FText Named;
            if (const auto* A = UObolonGearLibrary::Get()->FindArmor(Want)) Named = A->DisplayName; else if (const auto* G = UObolonGearLibrary::Get()->FindWeapon(Want)) Named = G->DisplayName;
            const auto* Found = Window->GetPage().Rows[Side].FindByPredicate([&](const auto& R) { return R.Id == Want || (!Named.IsEmpty() && R.Name.EqualTo(Named)); });
            const bool bThere = Found != nullptr;
            const FName There = Found ? Found->Id : Want;
            if (Do == TEXT("row")) { if (bThere != (Num(3) > 0)) Bad(bThere ? TEXT("строка есть") : TEXT("строки нет")); Next(); return; }
            if (!bThere) { Bad(TEXT("строки нет")); Next(); return; }
            // По одной клавише за раз, как пальцем: сначала столбец, затем строка, затем выбор.
            if (Clock < .05f) return;
            if (++Held > 60) { Bad(TEXT("до строки не дойти")); Next(); return; }
            // С картинкой вещи лежат сеткой, без неё — списком: дорогу к строке ищет само окно, и она должна быть к каждой.
            FIntPoint Go;
            int32 Lost = 0;
            const bool bWay = Window->FindWay(Side, There, Go, Lost);
            if (Lost && Held == 1) Bad(FString::Printf(TEXT("клавишами недоступно вещей: %d"), Lost));
            if (!bWay) { Bad(TEXT("до строки не дойти")); Next(); return; }
            if (Go.X) Key(Go.X > 0 ? EKeys::Right : EKeys::Left, true);
            else if (Go.Y) Key(Go.Y > 0 ? EKeys::Down : EKeys::Up, true);
            else Key(P.IsValidIndex(3) ? EKeys::X : Hand(), true);
            Clock = 0;
        }
        else if (Do == TEXT("use") || Do == TEXT("tap") || Do == TEXT("away") || Do == TEXT("says") || Do == TEXT("hidden") || Do == TEXT("break") || Do == TEXT("mash"))
        {
            const FName Id(*P[1]);
            AActor* A = P[1] == TEXT("Car") ? City->GetCar() : Registry->GetCellObjectActor(Id);
            if (Phase == 0)
            {
                if (!A) { if (Clock > 8) { Bad(TEXT("объекта нет")); Next(); } return; }
                // Прицел: середина, затем точки вокруг неё — как водит мышью игрок.
                const FVector Eye = Who->GetPawnViewLocation();
                FVector C, E;
                A->GetActorBounds(true, C, E, false);
                // Попал — прицел замирает: дальше точка меняется, только пока цель не найдена.
                if (Clock <= Dt * 1.5f) { Sweep = 0; SweepAt = 0; }
                if (Clock - SweepAt > .05f) { SweepAt = Clock; if (Who->FindUsable() != A) ++Sweep; }
                const int32 Try = Sweep;
                FVector To = Aim(A);
                if (Try > 0) To += FVector(FMath::Sin(Try * 2.4f) * E.X, FMath::Cos(Try * 2.4f) * E.Y, FMath::Sin(Try * 1.1f) * E.Z) * FMath::Min(.85f, Try * .06f);
                Who->LookAt(To);
                if (Do == TEXT("hidden")) { if (Who->FindUsable() == A || Who->Interaction->GetFocusedObject() == A) { Bad(TEXT("виден сквозь стену")); Next(); } else if (Clock > 1.2f) Next(); return; }
                if (Who->FindUsable() != A)
                {
                    if (Clock > 2.5f) { FHitResult Hit; FCollisionQueryParams Q(TEXT("ObolonRooms"), false, Who); W->LineTraceSingleByChannel(Hit, Eye, Aim(A), ECC_Visibility, Q); Bad(FString::Printf(TEXT("не попадает под прицел: до него %.1f м, на луче %s"), FVector::Dist(Eye, Aim(A)) / 100, *GetNameSafe(Hit.GetActor()))); Next(); }
                    return;
                }
                if (Do == TEXT("says"))
                {
                    if (Clock < .3f) return;
                    TArray<FString> Q = P; Q.RemoveAt(0, 2);
                    const FObolonInteractionData& D = Who->Interaction->GetCurrentInteractionData();
                    const FString All = D.DisplayName.ToString() + TEXT(" ") + D.ActionText.ToString() + TEXT(" ") + D.FailureText.ToString();
                    if (!All.Contains(FString::Join(Q, TEXT(" ")))) Bad(TEXT("подпись: ") + All);
                    Next();
                    return;
                }
                // «use ID left»: нажатие на ходу, персонаж уже идёт боком.
                if (Do == TEXT("use") && P.IsValidIndex(2) && Who->GetVelocity().Size2D() < 120) { Key(EKeys::A, true); return; }
                if (Do == TEXT("use") && Cast<AObolonMountStand>(A))
                {
                    if (Clock < .3f) return;
                    if (Who->Interaction->GetFocusedObject() != A && Clock < 2.5f) return; // нажимают, когда видна подсказка
                    const FText Why = Who->Interaction->GetCurrentInteractionData().FailureText;
                    if (!Why.IsEmpty() && Clock < 2.f) return; // подсказка обновляется не каждый кадр
                    if (!Why.IsEmpty())
                    {
                        FString Near;
                        for (const FName M : Registry->GetObjects(UObolonMountSubsystem::Category))
                            if (const IObolonMountable* Ride = Cast<IObolonMountable>(Registry->GetCellObjectActor(M)); Ride && FVector::Dist2D(Ride->GetSeat()->GetGround(), A->GetActorLocation()) < 2500)
                                Near += FString::Printf(TEXT("; %s в %.1f м, скорость %.1f, в воздухе %d, всадник %d, приставлен %d, ведут %d"), *M.ToString(), FVector::Dist2D(Ride->GetSeat()->GetGround(), A->GetActorLocation()) / 100,
                                    Ride->GetMountSpeed(), Ride->IsMountAirborne(), Ride->GetSeat()->GetRider() != nullptr, Ride->GetSeat()->IsTied(), Ride->GetSeat()->IsLed());
                        Bad(TEXT("стойка отказала: ") + Why.ToString() + Near);
                    }
                    if (Who->Interaction->GetFocusedObject() != A) Bad(TEXT("подсказка стойки не появилась"));
                }
                Before = Who->Interaction->GetCompleted();
                Key(Hand(), true);
                Phase = 1; Clock = 0;
                return;
            }
            if (Do == TEXT("mash"))
            {
                // Кадр нажата, кадр отпущена: быстрее руками не нажать.
                const int32 Press = int32(Held); Held += 1;
                if (Press < Num(2) * 2) { Key(Hand(), Press % 2 == 0); Clock = 0; return; }
                Key(Hand(), false);
                if (Clock > 2.5f) Next();
                return;
            }
            if (Do == TEXT("break"))
            {
                const FString& How = P[2];
                if (Clock < .3f) return;
                if (How == TEXT("shot"))
                {
                    // Снимок посреди удержания, затем кнопка отпущена.
                    FString Dir;
                    if (Phase == 1 && Who->Interaction->GetProgress() > .55f) { if (FApp::CanEverRender() && FParse::Value(FCommandLine::Get(), TEXT("RoomsShots="), Dir)) FScreenshotRequest::RequestScreenshot(Dir / P[3] + TEXT(".png"), true, false); Phase = 2; Clock = .3f; return; }
                    if (Phase == 2 && Clock > .4f) { Key(Hand(), false); Phase = 3; }
                    if (Clock > 4 || (Phase == 3 && Clock > 1)) { Key(Hand(), false); Next(); }
                    return;
                }
                if (Phase == 1)
                {
                    if (!Who->Interaction->IsInteracting()) Bad(TEXT("удержание не началось"));
                    Phase = 2;
                    if (How == TEXT("back")) Key(EKeys::S, true);
                    else if (How == TEXT("destroy") && A) A->Destroy();
                    else if (How == TEXT("far")) City->PlaceAt(Who, FVector(Num(3), Num(4), Num(5)) * 100, FRotator::ZeroRotator);
                    else if (How == TEXT("tab")) Key(EKeys::Tab, true);
                    else if (How == TEXT("load")) Key(EKeys::F7, true);
                    else if (How == TEXT("dead")) Who->Stats->Damage(1000);
                    return;
                }
                if (Clock < 1.6f || City->IsHolding()) return;
                for (const FKey& K : {EKeys::S, EKeys::Tab, EKeys::F7}) Key(K, false);
                if (Phase == 2)
                {
                    if (Who->Interaction->IsInteracting()) Bad(TEXT("действие продолжается"));
                    if (Who->Interaction->GetProgress() > 0) Bad(TEXT("полоска не сброшена"));
                    if (Who->Interaction->GetCompleted() != Before) Bad(TEXT("действие выполнилось"));
                    Key(Hand(), false);
                    Phase = 3; Clock = 1.5f;
                    return;
                }
                if (Clock > 1.9f) Next();
                return;
            }
            if (Do != TEXT("use"))
            {
                // Прерванное удержание: ничего не должно случиться.
                if (Clock < .3f) return;
                if (Phase == 1) { if (!Who->Interaction->IsInteracting()) Bad(TEXT("удержание не началось")); Phase = 2; if (Do == TEXT("away")) PC->SetControlRotation(PC->GetControlRotation() + FRotator(0, 150, 0)); else Key(Hand(), false); }
                if (Clock < 1) return;
                if (Who->Interaction->IsInteracting()) Bad(TEXT("действие продолжается"));
                if (Who->Interaction->GetCompleted() != Before) Bad(TEXT("действие выполнилось"));
                Next();
                return;
            }
            if (Clock > .1f && P.IsValidIndex(2)) Key(EKeys::A, false);
            // Кнопка удерживается ровно столько, сколько требует объект.
            const bool bBusy = Who->Interaction->IsInteracting();
            if (Clock > .06f && !bBusy) Key(Hand(), false);
            if (bBusy) Held = Clock;
            if (Clock < .35f || bBusy || Clock - Held < .3f) return;
            if (Clock > 14) { Bad(TEXT("действие не закончилось")); Next(); return; }
            if (const IObolonMountable* Ride = Cast<IObolonMountable>(A)) Bad(TEXT("не сел: ") + UObolonMountComponent::Reason(Who->Mount->CanMount(A)).ToString() + Around(A, Ride->GetSeat()));
            if (const auto* C = Cast<AObolonLootContainer>(A); C && C->GetState() == EObolonContainerState::Opening) return;
            if (const auto* D = Cast<AObolonDoor>(A); D && (D->GetState() == EObolonDoorState::Opening || D->GetState() == EObolonDoorState::Closing)) return;
            if (const auto* D = Cast<AObolonDoor>(A)) { const auto* In = Registry->FindObject(Id); if (const FString* Way = In ? In->Params.Find(TEXT("Entrance")) : nullptr) if (const auto* Gate = Rooms->FindEntrance(FName(**Way)); Gate && Gate->IsBusy()) return; }
            if (const auto* Gate = Cast<AObolonInteriorEntrance>(A); Gate && (Gate->IsBusy() || Clock < 1.2f)) return;
            if (Cast<AObolonMountStand>(A)) if (const AObolonPlayer* Mine = AObolonPlayer::Get(Who); Mine && Mine->GetLine().Until > W->GetTimeSeconds()) Report.Add(TEXT("      игра ответила: ") + Mine->GetLine().Text.ToString());
            Next();
        }
        else if (Do == TEXT("is")) { const FString S = StateOf(FName(*P[1])); if (S != P[2]) Bad(TEXT("на самом деле ") + S); Next(); }
        else if (Do == TEXT("has")) { const int32 N = Player ? Player->Inventory->Has(FName(*P[1])) : 0; if (N < int32(Num(2))) Bad(FString::Printf(TEXT("в инвентаре %d"), N)); Next(); }
        else if (Do == TEXT("give")) { if (auto* Mine = AObolonPlayer::Get(W)) { const int32 Need = P.IsValidIndex(2) ? int32(Num(2)) : 1, Got = Mine->Inventory->Has(FName(*P[1])); if (Got < Need) Mine->Inventory->Add(FName(*P[1]), Need - Got); } Next(); } // ключ для сплошной проверки замков
        else if (Do == TEXT("empty")) { if (auto* Mine = AObolonPlayer::Get(W)) Mine->Inventory->SetItems({}); Next(); }
        else if (Do == TEXT("found")) // игра замечает место раз в 0,1 с: на пороге ждём полсекунды
        {
            if (Player && Player->Discovery->Knows(FName(*P[1]))) Next();
            else if (Clock > .5) { Bad(TEXT("место не открыто")); Next(); }
        }
        else if (Do == TEXT("room"))
        {
            const FString S = StaticEnum<EObolonInteriorState>()->GetNameStringByValue(int64(Rooms->GetState(FName(*P[1]))));
            if (S == P[2]) Next(); else if (Clock > (P[2] == TEXT("Unloaded") ? 25 : 8)) { Bad(TEXT("на самом деле ") + S); Next(); }
        }
        else if (Do == TEXT("cell")) { const bool b = Registry->IsCellLoaded(FIntPoint(int32(Num(1)), int32(Num(2)))); if (b == (Num(3) > 0)) Next(); else if (Clock > 12) { Bad(b ? TEXT("загружена") : TEXT("не загружена")); Next(); } }
        else if (Do == TEXT("save") || Do == TEXT("load"))
        {
            if (Phase == 0) { Key(Do == TEXT("save") ? EKeys::F6 : EKeys::F7, true); Phase = 1; Clock = 0; return; }
            Key(Do == TEXT("save") ? EKeys::F6 : EKeys::F7, false);
            if (Clock < 1 || City->IsHolding()) { if (Clock > 25) { Bad(TEXT("не закончилось")); Next(); } return; }
            Next();
        }
        else if (Do == TEXT("leave") && Phase == 1)
        {
            Key(Hand(), false);
            if (Clock < 1.2f || !Who->GetCharacterMovement()->IsMovingOnGround()) { if (Clock > 6) { Bad(TEXT("сошёл, но не стоит на земле")); Next(); } return; }
            Next();
        }
        else if (Do == TEXT("mounted")) { if (Clock > 12) { Bad(TEXT("персонаж не в седле")); Next(); } } // после загрузки садится сам, когда ячейка построена
        else if (Do == TEXT("ride") || Do == TEXT("leave") || Do == TEXT("place")) { Bad(TEXT("персонаж не в седле")); Next(); }
        else if (Do == TEXT("bring"))
        {
            const FName Id(*P[1]);
            if (Phase == 0 && !Registry->FindObject(Id)) UObolonMountSubsystem::Get(W)->Put(Id, P[1].Contains(TEXT("Horse")) ? AObolonHorseCharacter::StaticClass() : AObolonScooterPawn::StaticClass(), FVector2D(Num(2), Num(3)), Num(5));
            AActor* A = Registry->GetCellObjectActor(Id);
            const IObolonMountable* Ride = Cast<IObolonMountable>(A);
            if (!Ride && Phase == 0 && Clock > 1) { Registry->UnregisterCellObject(Id); return; } // остался в выгруженной ячейке: заводится заново
            if (!Ride) { if (Clock > 8) { Bad(TEXT("транспорта нет")); Next(); } return; }
            if (Phase == 0) { Ride->GetSeat()->MoveTo(FVector2D(Num(2), Num(3)), Num(5)); FVector To = A->GetActorLocation(); To.Z = Num(4) * 100 + Ride->GetSeat()->FootOffset; A->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics); Phase = 1; Clock = 0; return; }
            if (Clock < 1) return;
            if (const double Off = FMath::Abs(Ride->GetSeat()->GetGround().Z / 100 - Num(4)); Off > .5) Bad(FString::Printf(TEXT("встал на другой уровень: на %.1f м от нужного"), Off));
            Next();
        }
        else if (Do == TEXT("map")) { if (Phase == 0) { Key(EKeys::M, true); Phase = 1; Clock = 0; return; } Key(EKeys::M, false); if (Clock > .4f) Next(); }
        else if (Do == TEXT("wait")) { if (Clock > Num(1)) Next(); }
        else if (Do == TEXT("press")) // press X 1.5: клавиша нажата столько секунд
        {
            const FKey K(*P[1]);
            if (Phase == 0) { Key(K, true); Phase = 1; Clock = 0; return; }
            if (Phase == 1 && Clock >= FMath::Max(.08, Num(2))) { Key(K, false); Phase = 2; Clock = 0; return; }
            if (Phase == 2 && Clock > .25f) Next();
        }
        else if (Do == TEXT("down") || Do == TEXT("up")) { Key(FKey(*P[1]), Do == TEXT("down")); Next(); }
        else if (Do == TEXT("limits")) { if (auto* Mine = AObolonPlayer::Get(W)) Mine->Inventory->bUnlimited = false; Next(); }
        else if (Do == TEXT("wheel")) // wheel 4 CigObrii: Tab, сектор, колесом до нужного, отпустить
        {
            auto* Ring = Who->Wheel.Get();
            if (Phase == 0) { Key(EKeys::Tab, true); Phase = 1; Clock = 0; return; }
            if (Phase == 1)
            {
                if (Clock < .35f) return;
                if (!Ring->IsOpen()) { Key(EKeys::Tab, false); Bad(TEXT("меню не открылось")); Next(); return; }
                Ring->SetSector(int32(Num(1)));
                const FName Want = P.IsValidIndex(2) ? FName(*P[2]) : NAME_None;
                auto Is = [&] { const auto* E = Ring->GetPick(); return Want.IsNone() || (E && (E->Pack == Want || (E->Weapon && E->Weapon->WeaponID == Want))); };
                for (int32 I = 0; I < 12 && !Is(); ++I) Ring->Scroll(1);
                if (!Is()) Bad(TEXT("в ячейке этого нет"));
                Key(EKeys::Tab, false);
                Phase = 2; Clock = 0;
                return;
            }
            if (Clock > .4f) Next();
        }
        else if (Do == TEXT("cig")) // cig Lit|Teeth|Hand|None|Puffs N|Rests: ждёт до восьми секунд
        {
            const auto* Smoke = Who->Smoking.Get();
            const FString& Want = P[1];
            const bool bOk = Want == TEXT("Lit") ? Smoke->bIsSmoking && !Smoke->IsLighting() : Want == TEXT("Teeth") ? Smoke->bIsSmoking && Smoke->bCigaretteInMouth : Want == TEXT("Hand") ? Smoke->bIsSmoking && Smoke->bCigaretteInHand
                : Want == TEXT("None") ? !Smoke->HasCigarette() : Want == TEXT("Puffs") ? Smoke->GetPuffs() >= int32(Num(2)) : Smoke->GetLast() && Smoke->GetLast()->IsResting();
            if (bOk) Next();
            else if (Clock > 8) { Bad(StaticEnum<EObolonCigaretteLocation>()->GetNameStringByValue(int64(Smoke->GetLocation())) + FString::Printf(TEXT(", затяжек %d"), Smoke->GetPuffs())); Next(); }
        }
        else if (Do == TEXT("lean")) { if (Who->IsLeaning()) Next(); else if (Clock > 2) { Bad(TEXT("не облокочен")); Next(); } } // lean: стоит у подоконника
        else if (Do == TEXT("low")) // low 8: последний окурок упал ниже героя хотя бы на столько метров
        {
            const auto* Butt = Who->Smoking->GetLast();
            const double Off = Butt ? (L.Z - 88 - Butt->GetActorLocation().Z) / 100 : 0;
            if (Off >= Num(1)) Next(); else if (Clock > 8) { Bad(FString::Printf(TEXT("ниже на %.1f м"), Off)); Next(); }
        }
        else if (Do == TEXT("foe")) // foe here 4.5 | foe aim spine_03 | foe lost 1 | foe gone
        {
            const FName Tag(TEXT("RoomsFoe"));
            AObolonCharacter* Foe = nullptr;
            for (TActorIterator<AObolonCharacter> It(W); It; ++It) if (It->ActorHasTag(Tag) && !It->IsActorBeingDestroyed()) Foe = *It;
            if (P[1] == TEXT("here"))
            {
                FActorSpawnParameters How;
                How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
                const FVector Ahead = FRotator(0, Num(3), 0).Vector();
                Foe = W->SpawnActor<AObolonCharacter>(L + Ahead * Num(2) * 100 + FVector(0, 0, 10), (-Ahead).Rotation(), How);
                if (Foe) Foe->Tags.Add(Tag); else Bad(TEXT("не появился"));
                Next();
                return;
            }
            if (!Foe) { Bad(TEXT("противника нет")); Next(); return; }
            if (P[1] == TEXT("aim")) { FTransform Bone; if (!Foe->GetFigure()->FindBone(FName(*P[2]), Bone)) { Bad(TEXT("такой кости нет")); Next(); return; } Who->LookAt(Bone.GetLocation()); if (Clock > .5f) Next(); }
            else if (P[1] == TEXT("full")) { Foe->Effects->Clear(); Foe->Stats->Refill(); Next(); } // и кровь больше не идёт
            else if (P[1] == TEXT("gone")) { Foe->Destroy(); Next(); }
            else
            {
                const float Lost = Foe->Stats->MaxHealth - Foe->Stats->GetHealth();
                const bool bOk = P[1] == TEXT("hurt") ? Lost > 1 : FMath::IsNearlyEqual(Lost, Num(2), .001);
                if (bOk) Next(); else if (Clock > 3) { Bad(FString::Printf(TEXT("потерял %.3f"), Lost)); Next(); }
            }
        }
        else if (Do == TEXT("gun")) // gun AK47: в руках это; gun -: руки пустые; gun AK47 12: в магазине не меньше
        {
            const auto* Item = Who->Arsenal->GetItem();
            const bool bOk = P[1] == TEXT("-") ? !Item || Who->Arsenal->IsBlocked() || !Who->Arsenal->IsGun() : Item && Item->WeaponID == FName(*P[1]) && Item->CurrentAmmo >= int32(Num(2)) && Who->Arsenal->GetEquipLeft() <= 0;
            if (bOk) Next(); else if (Clock > 5) { Bad(Item ? Item->WeaponID.ToString() + FString::Printf(TEXT(", патронов %d"), Item->CurrentAmmo) : TEXT("пусто")); Next(); }
        }
        else if (Do == TEXT("slot")) // slot стойка AK47: посмотреть на это оружие на стойке и взять кнопкой
        {
            AObolonWeaponRack* Rack = Cast<AObolonWeaponRack>(Registry->GetCellObjectActor(FName(*P[1])));
            const int32 I = Rack ? Rack->GetSlots().IndexOfByPredicate([&](const auto& One) { return One.Weapon.WeaponID == FName(*P[2]); }) : INDEX_NONE;
            if (Phase == 0)
            {
                if (I == INDEX_NONE) { Bad(TEXT("на стойке этого нет")); Next(); return; }
                // Водит прицелом по высоте оружия, пока под ним не окажется нужное место.
                Who->LookAt(Rack->GetActorTransform().TransformPosition(Rack->GetSlots()[I].At.GetLocation()) + FVector(0, 0, 45 + 30 * FMath::Sin(Clock * 4)));
                if (Clock < .3f) return;
                if (Who->FindUsable() == Rack && Rack->FindSlot(Who) == I) { Key(Hand(), true); Phase = 1; Clock = 0; }
                else if (Clock > 4) { Bad(TEXT("место под прицел не попадает")); Next(); }
                return;
            }
            if (Clock > .15f) Key(Hand(), false);
            if (Clock > 1.2f) { if (I != INDEX_NONE) Bad(TEXT("осталось на стойке")); Next(); }
        }
        else if (Do == TEXT("rounds")) { const int32 N = Player ? Player->Inventory->GetRounds(FName(*P[1])) : 0; if (N < int32(Num(2))) Bad(FString::Printf(TEXT("патронов %d"), N)); Next(); }
        else if (Do == TEXT("worn")) { bool bOn = false; for (const auto& G : Who->Equipment->GetItems()) bOn |= G.GearID == FName(*P[1]); if (!bOn) Bad(TEXT("не надето")); Next(); }
        else if (Do == TEXT("note") || Do == TEXT("same")) // note имя: записать всё своё и изменения мира; same имя: сравнить после перезапуска
        {
            const FString Now = Everything(*Who, *Player), Sheet = FPaths::GetPath(OutFile) / P[1] + TEXT(".note");
            FString Was;
            if (Do == TEXT("note")) FFileHelper::SaveStringToFile(Now, *Sheet, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            else if (!FFileHelper::LoadFileToString(Was, *Sheet) || Was != Now)
            {
                TArray<FString> A, B;
                Was.ParseIntoArrayLines(A); Now.ParseIntoArrayLines(B);
                FString Diff;
                for (const FString& R : A) if (!B.Contains(R)) Diff += TEXT(" -") + R;
                for (const FString& R : B) if (!A.Contains(R)) Diff += TEXT(" +") + R;
                Bad(TEXT("изменилось:") + Diff);
            }
            Next();
        }
        else if (Do == TEXT("jump")) { if (Phase == 0) { Key(EKeys::SpaceBar, true); Phase = 1; } else if (Clock > .2f) { Key(EKeys::SpaceBar, false); if (Clock > 1) Next(); } }
        else if (Do == TEXT("torch")) { if (Phase == 0) { Key(EKeys::F, true); Phase = 1; } else { Key(EKeys::F, false); if (Clock > .3f) Next(); } }
        else if (Do == TEXT("look")) // один раз, как мышью: у подоконника тело само возвращается к окну, а взгляд остаётся
        {
            if (Phase == 0) { Phase = 1; Who->LookAt(L + FRotator(Num(2), Num(1), 0).Vector() * 1e6); }
            if (Clock > .3f) Next();
        }
        else if (Do == TEXT("shot"))
        {
            FString Dir;
            if (!FApp::CanEverRender() || !FParse::Value(FCommandLine::Get(), TEXT("RoomsShots="), Dir)) { Next(); return; }
            if (P.Num() > 3 && !Who->IsLeaning()) PC->SetControlRotation(FRotator(Num(3), Num(2), 0));
            else if (P.Num() > 3 && Phase == 0 && Clock < .1f) Who->LookAt(L + FRotator(Num(3), Num(2), 0).Vector() * 1e6);
            if (Phase == 0 && Clock > 1.6f && !(GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) && Rooms->IsQuiet()) { FScreenshotRequest::RequestScreenshot(Dir / P[1] + TEXT(".png"), true, false); Phase = 1; Clock = 0; }
            else if (Phase == 1 && Clock > .4f) Next();
        }
        else { Bad(TEXT("нет такой команды")); Next(); }
    }
};
FObolonRooms GObolonRooms;
}
