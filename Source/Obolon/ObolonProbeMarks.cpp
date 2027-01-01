#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonDummy.h"
#include "ObolonFx.h"
#include "ObolonGuard.h"
#include "ObolonInventory.h"
#include "ObolonMarks.h"
#include "ObolonProbeStands.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectIterator.h"

/**
 * Следы попаданий: Tools\MeasureJump.ps1 -Marks, отчёт в Saved/MarksProbe_60.txt. Таблица целиком, затем настоящие выстрелы и удары по щитам из материалов города:
 * какая картинка легла, какого размера, как повёрнута, кто кого вытесняет.
 */
namespace ObolonProbeMarks
{
    using S = EObolonSurface;
    using M = EObolonMark;
    const TCHAR* NameOf(M By) { static const TCHAR* N[] = {TEXT("нет"), TEXT("пистолет"), TEXT("автомат"), TEXT("винтовка"), TEXT("дробина"), TEXT("дробь в упор"), TEXT("борозда"), TEXT("нож"), TEXT("кулак"), TEXT("тяжёлый удар")}; return N[int32(By)]; }
    /** Картинка и размер лёгшего следа. */
    struct FLaid { int32 Cell = -1; float Size = 0; FVector Along = FVector::ZeroVector, Normal = FVector::ZeroVector, At = FVector::ZeroVector; };
    FLaid Read(const UDecalComponent* D)
    {
        FLaid L;
        if (!D) return L;
        L.Cell = FMath::FloorToInt32(D->DecalColor.R);
        L.Size = float(D->DecalSize.Z * D->GetComponentScale().Z) * 2 * .88f;
        L.Along = D->GetUpVector();
        L.Normal = -D->GetForwardVector();
        L.At = D->GetComponentLocation();
        return L;
    }
    FString Say(const FLaid& L) { return L.Cell < 0 ? FString(TEXT("следа нет")) : FString::Printf(TEXT("картинка %d, %.1f см"), L.Cell, L.Size); }
    bool Fits(const FLaid& L, S On, M By)
    {
        const FObolonMarkRow* R = UObolonMarkSettings::Get().FindMark(On, By);
        return R ? L.Cell >= R->First && L.Cell < R->First + R->Num && (By == M::Graze ? L.Size > 2 : L.Size > R->Size.X - .1 && L.Size < R->Size.Y + .1) : L.Cell < 0;
    }
}
using namespace ObolonProbeMarks;

void AObolonProbe::AddMarkChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("MarksProbe_%d.txt"), Fps);
    const UObolonMarkSettings* const Rules = &UObolonMarkSettings::Get();

    // Таблица: у каждого удара по каждому покрытию есть своя картинка, а где её быть не должно, там нет.
    Then([this, Rules]
    {
        struct FWant { S On; const TCHAR* Name; bool bFist, bHeavy, bKnife; };
        FString Bad;
        TSet<int32> Used;
        for (const FWant& W : {FWant{S::Concrete, TEXT("бетон"), true, true, true}, {S::Asphalt, TEXT("асфальт"), true, true, true}, {S::Metal, TEXT("металл"), false, true, true}, {S::Wood, TEXT("дерево"), false, true, true}, {S::Glass, TEXT("стекло"), false, true, true},
            {S::Ground, TEXT("земля"), false, false, false}, {S::Sand, TEXT("песок"), false, false, false}, {S::Cloth, TEXT("ткань"), false, false, true}, {S::Water, TEXT("вода"), false, false, false}, {S::Flesh, TEXT("тело"), false, false, false}, {S::Armor, TEXT("броня"), false, false, false}})
        {
            const bool bGun = W.On != S::Water && W.On != S::Flesh && W.On != S::Armor;
            for (const M By : {M::Pistol, M::Auto, M::Rifle, M::Shot, M::Torn, M::Graze, M::Knife, M::Fist, M::Heavy})
            {
                const bool bWant = By == M::Fist ? W.bFist : By == M::Heavy ? W.bHeavy : By == M::Knife ? W.bKnife : bGun;
                const FObolonMarkRow* R = Rules->FindMark(W.On, By);
                if (bWant != !!R || (R && (R->First < 0 || R->First + R->Num > 64 || R->Size.X <= 0 || R->Size.Y < R->Size.X))) Bad += FString::Printf(TEXT("%s/%s "), W.Name, NameOf(By));
                if (R) for (int32 I = 0; I < R->Num; ++I) Used.Add(R->First + I);
            }
        }
        Check(TEXT("Таблица: у каждого удара своя картинка"), Bad.IsEmpty(), Bad.IsEmpty() ? FString::Printf(TEXT("использовано %d картинок из 64"), Used.Num()) : Bad);
        Check(TEXT("Таблица: на листе нет лишних картинок"), Used.Num() == 64, FString::FromInt(Used.Num()));
        const FObolonMarkRow *P = Rules->FindMark(S::Concrete, M::Pistol), *A = Rules->FindMark(S::Concrete, M::Auto), *R = Rules->FindMark(S::Concrete, M::Rifle);
        Check(TEXT("Таблица: чем крупнее калибр, тем крупнее след, и вариантов не меньше двух"), P && A && R && P->Size.Y < A->Size.X && A->Size.Y < R->Size.X && P->Num > 1 && A->Num > 1 && R->Num > 1, TEXT("бетон"));
    }, [](float) { return true; });

    // Щит из материала города в полутора метрах.
    struct FWall { S On; const TCHAR* Mat; const TCHAR* Name; };
    static const FWall Walls_[] = {{S::Concrete, TEXT("concrete"), TEXT("Бетон")}, {S::Asphalt, TEXT("asphalt"), TEXT("Асфальт")}, {S::Metal, TEXT("metal"), TEXT("Металл")}, {S::Wood, TEXT("wood"), TEXT("Дерево")}, {S::Glass, TEXT("glass"), TEXT("Стекло")}, {S::Ground, TEXT("ground"), TEXT("Земля")}};
    auto Board = [this](const TCHAR* Mat, float Ahead, float Yaw = 0)
    {
        ClearProps();
        AStaticMeshActor* A = Prop(TEXT("Cube"), FVector(-3500 + Ahead, 0, 125), FVector(20, 400, 250), FRotator(0, Yaw, 0));
        A->GetStaticMeshComponent()->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/District/Materials/MI_%s.MI_%s"), Mat, Mat)));
    };
    auto Ready = [this](const TCHAR* Gun, int32 Ammo = 30)
    {
        ReleaseAll();
        Layout(0, 0);
        Place(-3500);
        PC->SetControlRotation(FRotator(-4, 0, 0));
        Me()->Stats->Refill();
        ObolonArm(Me(), {FString(Gun)}, Ammo);
    };
    auto Fx = [this] { return AObolonFx::Get(this); };
    Wait(1, [this] { Dummy->SetActorLocation(FVector(-600, 1500, 5000)); });

    struct FGun { const TCHAR* Id; M By; float Ahead; };
    const TSharedRef<FLaid> Laid = MakeShared<FLaid>();
    const TSharedRef<int32> Had = MakeShared<int32>(0);
    for (const FWall& Wall : Walls_)
    {
        for (const FGun& Gun : {FGun{TEXT("Makarov"), M::Pistol, 400}, FGun{TEXT("AK47"), M::Auto, 400}, FGun{TEXT("Kar98k"), M::Rifle, 400}, FGun{TEXT("Saiga"), M::Shot, 600}, FGun{TEXT("SawedOff"), M::Torn, 190}})
        {
            Wait(1.3f, [Board, Ready, Wall, Gun] { Board(Wall.Mat, Gun.Ahead); Ready(Gun.Id, 5); });
            Then([this, Had, Fx] { *Had = Fx()->NumMarks() + Fx()->NumPocks(); Me()->RaiseGun(); Key(EKeys::LeftMouseButton, true); }, [=, this](float T)
            {
                if (T > .05f) Key(EKeys::LeftMouseButton, false);
                if (T < .4f) return false;
                const FLaid L = Read(Fx()->GetLastMark());
                const int32 More = Fx()->NumMarks() + Fx()->NumPocks() - *Had;
                // После дроби в упор последняя дробина следа не оставляет: смотрится число следов.
                const bool bOk = Gun.By == M::Torn ? More >= 1 && More <= 3 : Fits(L, Wall.On, Gun.By) && (Gun.By == M::Shot ? More > 3 || Fx()->NumPocks() >= Rules->MostShot : More >= 1);
                Check(FString::Printf(TEXT("%s: %s"), Wall.Name, NameOf(Gun.By)), bOk && Fx()->GetLastSurface() == Wall.On, FString::Printf(TEXT("%s, новых следов %d, покрытие %d"), *Say(L), More, int32(Fx()->GetLastSurface())));
                return true;
            });
        }
        for (const bool bKnife : {false, true}) for (const bool bHeavy : {false, true})
        {
            if (bKnife && bHeavy) continue;
            const M By = bKnife ? M::Knife : bHeavy ? M::Heavy : M::Fist;
            Wait(1.3f, [Board, Ready, Wall, bKnife] { Board(Wall.Mat, 68); Ready(bKnife ? TEXT("ArmyKnife") : TEXT("Fists")); });
            Then([this, Had, Laid, Fx] { *Laid = FLaid(); *Had = Fx()->NumMarks() + Fx()->NumBits(); Key(EKeys::LeftMouseButton, true); }, [=, this](float T)
            {
                if (T > (bHeavy ? .6f : .05f)) Key(EKeys::LeftMouseButton, false);
                if (const FLaid L = Read(Fx()->GetLastMark()); L.Cell >= 0) *Laid = L;
                if (T < (bHeavy ? 2.f : 1.1f)) return false;
                Check(FString::Printf(TEXT("%s: %s"), Wall.Name, NameOf(By)), Fits(*Laid, Wall.On, By) && Fx()->GetLastSurface() == Wall.On, FString::Printf(TEXT("%s, покрытие %d"), *Say(*Laid), int32(Fx()->GetLastSurface())));
                return true;
            });
            Wait(.1f, [this, Fx] { Fx()->Impact(FHitResult(), FObolonBlow{EObolonDamageKind::Blast}, false, false); }); // последний след забыт
        }
    }

    // Рикошет: борозда лежит по ходу пули.
    Wait(1.3f, [Board, Ready] { Board(TEXT("concrete"), 300, 78); Ready(TEXT("AK47"), 5); });
    Then([this] { Key(EKeys::LeftMouseButton, true); }, [=, this](float T)
    {
        if (T > .05f) Key(EKeys::LeftMouseButton, false);
        if (T < .4f) return false;
        const FLaid L = Read(Fx()->GetLastMark());
        const FVector Way = FVector::VectorPlaneProject(L.At - Me()->GetActorLocation(), L.Normal).GetSafeNormal();
        const float Off = float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FMath::Abs(Way | L.Along), 0., 1.))));
        Check(TEXT("Рикошет под острым углом"), Fits(L, S::Concrete, M::Graze) && Off < 12, FString::Printf(TEXT("%s, от хода пули %.0f°"), *Say(L), Off));
        return true;
    });

    // Два магазина «Сайги» подряд: дробь не вытесняет остальные следы и не копится сверх своего предела. Сколько занимает самый долгий кадр.
    struct FLoad { double Was = 0, Worst = 0, Sum = 0; int32 N = 0, Marks = 0, Shots = 0, Most = 0; bool bSecond = false; };
    const TSharedRef<FLoad> Load = MakeShared<FLoad>();
    Wait(1.3f, [Board, Ready] { Board(TEXT("concrete"), 500); Ready(TEXT("AK47"), 12); });
    Wait(1.5f, [this] { Key(EKeys::LeftMouseButton, true); });
    Wait(1.5f, [this] { ReleaseAll(); Me()->Arsenal->AddInstance(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("Saiga")), 92), true); });
    Then([this, Load, Fx] { *Load = FLoad(); Load->Marks = Fx()->NumMarks(); Load->Was = FPlatformTime::Seconds(); }, [=, this](float T)
    {
        const double Now = FPlatformTime::Seconds(), Took = Now - Load->Was;
        Load->Was = Now;
        if (T > .2f) { Load->Worst = FMath::Max(Load->Worst, Took); Load->Sum += Took; ++Load->N; }
        Load->Most = FMath::Max(Load->Most, Fx()->NumPocks());
        // Полуавтомат: нажатие на каждый выстрел.
        const int32 Beat = int32(T * 7);
        Key(EKeys::LeftMouseButton, Beat % 2 == 0 && Me()->Arsenal->GetAmmo() > 0);
        if (!Me()->Arsenal->GetAmmo() && !Load->bSecond) { Load->bSecond = true; ++Load->Shots; Me()->Arsenal->AddInstance(FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("Saiga")), 92), true); return false; }
        if ((Me()->Arsenal->GetAmmo() || T < 1) && T < 25) return false;
        ReleaseAll();
        Check(TEXT("Два магазина «Сайги» подряд: следы"), Load->Most > 40 && Load->Most <= Rules->MostShot && Fx()->NumMarks() == Load->Marks && Load->Marks > 5, FString::Printf(TEXT("дроби %d из %d, остальных было %d, стало %d"), Load->Most, Rules->MostShot, Load->Marks, Fx()->NumMarks()));
        Check(TEXT("Два магазина «Сайги» подряд: самый долгий кадр"), Load->Worst < .05, FString::Printf(TEXT("%.1f мс, обычный %.1f мс"), Load->Worst * 1000, Load->Sum / FMath::Max(1, Load->N) * 1000));
        return true;
    });

    // Охрана стреляет тем же путём: след от её автомата такой же.
    const TSharedRef<TWeakObjectPtr<AObolonGuard>> Man = MakeShared<TWeakObjectPtr<AObolonGuard>>();
    Wait(1.5f, [this, Man, Board, Ready]
    {
        Board(TEXT("metal"), 400);
        Ready(TEXT("Fists"));
        FObolonCellObject O;
        O.ObjectId = TEXT("Probe.Marks.Guard");
        O.Params = {{TEXT("Npc"), TEXT("Guard")}, {TEXT("Look"), TEXT("0 0")}};
        O.Transform = FTransform(FRotator::ZeroRotator, Me()->GetActorLocation() + FVector(0, 120, 0));
        AObolonGuard* G = GetWorld()->SpawnActorDeferred<AObolonGuard>(AObolonGuard::StaticClass(), O.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        G->AutoPossessAI = EAutoPossessAI::Disabled;
        G->Setup(O);
        G->FinishSpawning(O.Transform);
        G->Appear(true);
        G->SetActorLocationAndRotation(O.Transform.GetLocation(), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
        *Man = G;
    });
    Then([this, Man, Had, Fx]
    {
        *Had = Fx()->NumMarks();
        UObolonArsenal* A = Man->IsValid() ? Man->Get()->FindComponentByClass<UObolonArsenal>() : nullptr;
        if (!A) return;
        // Без зоны он спит: оружие убрано, и достать его некому.
        A->Unstow(TEXT("Calm"));
        A->SetComponentTickEnabled(true);
        A->GetBag()->Clear();
        FObolonWeaponInstance Gun = FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(TEXT("AK47")), 92);
        Gun.CurrentAmmo = 30;
        A->AddInstance(Gun, true);
    }, [=, this](float T)
    {
        UObolonArsenal* A = Man->IsValid() ? Man->Get()->FindComponentByClass<UObolonArsenal>() : nullptr;
        if (A && T > 1.5f && T < 1.9f) A->SetTrigger(true); else if (A) A->SetTrigger(false);
        if (T < 2.3f) return false;
        const FLaid L = Read(Fx()->GetLastMark());
        Check(TEXT("Выстрел охраны"), Fx()->NumMarks() > *Had && Fits(L, S::Metal, M::Auto), FString::Printf(TEXT("%s, новых следов %d, выстрелов %d, патронов %d"), *Say(L), Fx()->NumMarks() - *Had, A ? A->GetShotCount() : -1, A ? A->GetAmmo() : -1));
        if (Man->IsValid()) Man->Get()->Destroy();
        return true;
    });
    // Полминуты спустя стена чистая.
    Then([] {}, [=, this](float T)
    {
        if (T < Rules->Life + .5f) return false;
        int32 Left = 0;
        for (TObjectIterator<UDecalComponent> It; It; ++It) Left += It->GetWorld() == GetWorld() && IsValid(*It) && It->GetDecalMaterial() && It->GetDecalMaterial()->GetName() == TEXT("M_HitMark");
        Check(TEXT("Через полминуты следов нет"), !Left, FString::FromInt(Left));
        ClearProps();
        return true;
    });
}
