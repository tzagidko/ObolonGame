#include "ObolonProbe.h"
#include "ObolonCarryCheck.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonHorse.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonScabbard.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

/**
 * Чехол у седла: Tools\MeasureJump.ps1 -Carry -Scene Чехол. На трёх лошадях разного роста герой садится, достаёт, убирает, сходит посреди движения,
 * берёт и убирает стоя рядом. В каждом кадре экземпляр ровно один: либо в сумке, либо в чехле.
 */
using namespace ObolonProbe;
void ObolonCarryWear(AObolonCharacter* Man, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods);
bool ObolonCarryWanted(const FString& Name);

namespace ObolonProbeCase
{
    struct FRun
    {
        TWeakObjectPtr<AObolonHorseCharacter> Horse;
        FGuid Id;               // второе оружие
        int32 Least = 9, Most = 0; // сколько раз экземпляр встретился за сцену
        double Jump = 0;        // самый большой рывок оружия относительно лошади за кадр, см
        double Reach = 0;       // дальше всего правая ладонь от рукояти, пока несёт она одна
        double Ride = 1e6, Deep = 0;
        FString What;
        FVector Was = FVector::ZeroVector;
        bool bWas = false;

        UObolonScabbard* Case() const { return Horse.IsValid() ? Horse->GetCase() : nullptr; }
        void Look(AObolonCharacter* Man)
        {
            const UObolonScabbard* C = Case();
            if (!C) return;
            const int32 N = int32(Man->Arsenal->GetBag()->IndexOf(Id) != INDEX_NONE) + int32(C->GetItem().InstanceID == Id);
            Least = FMath::Min(Least, N);
            Most = FMath::Max(Most, N);
            const bool bRides = C->IsBusy() && Man->Mount->IsMounted();
            if (bRides)
            {
                const FVector At = C->GetComponentTransform().InverseTransformPositionNoScale(C->GetGun()->GetComponentLocation());
                if (bWas) Jump = FMath::Max(Jump, FVector::Dist(At, Was));
                Was = At;
            }
            bWas = bRides;
        }
        void Fit(const AObolonCharacter* Man)
        {
            for (const ObolonCarryCheck::FFit& F : ObolonCarryCheck::Measure(Man))
            {
                if (!F.bCase) continue;
                if (F.Ride < Ride) { Ride = F.Ride; What = FString::Printf(TEXT("%.0f,%.0f,%.0f"), F.RideAt.X, F.RideAt.Y, F.RideAt.Z); }
                Deep = FMath::Max(Deep, double(F.Deep));
            }
        }
    };
}
using namespace ObolonProbeCase;

void AObolonProbe::AddCaseChecks()
{
    struct FScene { float Size; TArray<FName> Gear; TArray<FString> Guns; };
    static const TArray<FScene> Scenes = {{.92f, {}, {TEXT("AK47"), TEXT("Kar98k")}}, {.92f, {TEXT("Backpack")}, {TEXT("Saiga"), TEXT("Hopak")}}, {1, {}, {TEXT("Kar98k"), TEXT("VulkanM")}},
        {1, {TEXT("BackpackLarge"), TEXT("VestHeavy")}, {TEXT("Hopak"), TEXT("Saiga")}}, {1.08f, {TEXT("VestLight")}, {TEXT("VulkanM"), TEXT("AK47")}}};
    for (const FScene& S : Scenes)
    {
        const FString N = FString::Printf(TEXT("Чехол, рост %.2f, %s + %s: "), S.Size, *S.Guns[0], *S.Guns[1]);
        if (!ObolonCarryWanted(N)) continue;
        const TSharedRef<FRun> R = MakeShared<FRun>();
        auto Inside = [R] { return R->Case() && R->Case()->GetItem().InstanceID == R->Id; };
        auto Bagged = [this, R] { return Me()->Arsenal->GetBag()->IndexOf(R->Id) != INDEX_NONE; };
        auto Only = [R] { return R->Least == 1 && R->Most == 1; };
        auto Told = [R] { return FString::Printf(TEXT("экземпляров %d–%d, рывок за кадр %.1f см"), R->Least, R->Most, R->Jump); };
        auto Stopped = [this, R](float T) { R->Look(Me()); return (T > .5f && !R->Case()->IsBusy() && R->Horse->GetVelocity().Size() < 5) || T > 8; };

        Wait(.8f, [this, S] { ClearProps(); Layout(0, 0); Place(-7000); ObolonCarryWear(Me(), S.Gear, S.Guns, {}); });
        Then([this, S, R]
        {
            for (const FObolonSlot& G : Me()->Arsenal->GetSlots()) if (G.Item.WeaponID == FName(*S.Guns[1])) R->Id = G.Item.InstanceID;
            FObolonCellObject O;
            O.Params.Add(TEXT("Size"), FString::SanitizeFloat(S.Size));
            const FTransform At(FRotator::ZeroRotator, Me()->GetActorLocation() + FVector(0, 130, 10));
            AObolonHorseCharacter* H = GetWorld()->SpawnActorDeferred<AObolonHorseCharacter>(AObolonHorseCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            H->Setup(O);
            H->FinishSpawning(At);
            R->Horse = H;
            Me()->Mount->TryMount(H);
        }, [this, R](float T) { R->Look(Me()); return (T > 1.5f && !R->Case()->IsBusy()) || T > 6; });
        Then([this, N, R, Inside, Bagged, Only, Told]
        {
            Check(N + TEXT("второй ствол уходит при посадке"), Me()->Mount->IsMounted() && Inside() && !Bagged() && Only() && Me()->Arsenal->GetSlots().Num() == 1 && R->Jump < 14, Told());
            Key(EKeys::W, true);
        }, [this, R](float T)
        {
            if (T > 1.5f) Key(EKeys::LeftShift, true);
            R->Look(Me());
            if (int32(T * 60) % 6 == 0) R->Fit(Me());
            return T > 5;
        });
        Then([this, N, R]
        {
            Check(N + TEXT("на галопе не касается лошади и ноги"), R->Ride > .5 && R->Ride < 1e5 && R->Deep <= 2, FString::Printf(TEXT("до лошади %.1f см (%s), в ногу %.1f см"), R->Ride, *R->What, R->Deep));
            ReleaseAll();
        }, Stopped);
        // Достал и убрал из седла той же клавишей.
        Then([this, R] { R->Jump = 0; R->Case()->UseMounted(Me()); }, Stopped);
        Then([this, N, R, S, Inside, Bagged, Only, Told]
        {
            const FObolonSlot* G = Me()->Arsenal->GetBag()->FindWeapon(R->Id);
            Check(N + TEXT("достаёт из седла на спину"), !Inside() && Bagged() && Only() && G && UObolonEquipmentComponent::IsBack(G->Place) && Me()->Equipment->GetShown(G->Place) && R->Jump < 14, Told());
            R->Jump = 0;
            R->Case()->UseMounted(Me());
        }, Stopped);
        Then([this, N, R, Inside, Bagged, Only, Told]
        {
            Check(N + TEXT("убирает из седла"), Inside() && !Bagged() && Only() && R->Jump < 14, Told());
            R->Case()->UseMounted(Me());
        }, [R](float T) { return T > .5f; });
        // Сходит, не закончив: оружие остаётся там, куда шло.
        Then([this] { Me()->Mount->TryDismount(); }, [this, R](float T) { R->Look(Me()); return (Me()->Mount->IsOnFoot() && T > .5f) || T > 5; });
        Wait(.5f, [this, N, R, Inside, Bagged, Only, Told]
        {
            Check(N + TEXT("сошёл посреди движения"), Me()->Mount->IsOnFoot() && !R->Case()->IsBusy() && int32(Inside()) + int32(Bagged()) == 1 && Only(), Told());
            if (!Inside()) { FObolonWeaponInstance Out; Me()->Arsenal->TakeInstance(FGuid(R->Id), Out); R->Case()->SetItem(Out); }
            Me()->Arsenal->EquipSpecial(nullptr);
            // К чехлу: справа от лошади, лицом к нему.
            const FTransform Axes = R->Case()->GetComponentTransform();
            const FVector Side = Axes.TransformPosition(FVector(-8, 104, 0));
            Me()->SetActorLocation(FVector(Side.X, Side.Y, Me()->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(0, (Axes.GetLocation() - Side).Rotation().Yaw, 0));
        });
        Wait(.6f, [this, R]
        {
            const FTransform Axes = R->Case()->GetComponentTransform();
            FVector Eye;
            FRotator Way;
            PC->GetPlayerViewPoint(Eye, Way);
            PC->SetControlRotation((Axes.TransformPosition(FVector(-8, 43, -40)) - Eye).Rotation());
        });
        Then([this, N, R]
        {
            FObolonInteractionData D;
            ObolonUse::Describe(R->Horse.Get(), Me(), D);
            Check(N + TEXT("стоя рядом: подсказка про чехол"), D.InteractionType == EObolonInteractionType::Pickup && D.bEnabled, D.ActionText.ToString());
            R->Jump = 0;
            R->Case()->UseBeside(Me());
        }, [this, R](float T) { R->Look(Me()); return (T > .5f && !R->Case()->IsBusy()) || T > 6; });
        Then([this, N, R, Inside, Bagged, Only, Told]
        {
            Check(N + TEXT("стоя рядом берёт в руки"), !Inside() && Bagged() && Only() && Me()->Arsenal->GetItemId() == R->Id && Me()->Arsenal->GetHandItem().InstanceID == R->Id && !PC->IsMoveInputIgnored(), Told());
            R->Case()->UseBeside(Me());
        }, [this, R](float T) { R->Look(Me()); return (T > .5f && !R->Case()->IsBusy()) || T > 6; });
        Then([this, N, R, Inside, Bagged, Only, Told]
        {
            Check(N + TEXT("стоя рядом убирает"), Inside() && !Bagged() && Only() && Me()->Arsenal->GetHandItem().InstanceID != R->Id && !PC->IsMoveInputIgnored(), Told());
            // Запись лошади: другая лошадь с этой записью получает то же оружие; запись до чехла открывается пустой.
            FObolonCellObjectState Kept, Bare;
            R->Horse->SaveCellState(Kept);
            AObolonHorseCharacter* Two = GetWorld()->SpawnActor<AObolonHorseCharacter>(AObolonHorseCharacter::StaticClass(), R->Horse->GetActorLocation() + FVector(0, 900, 20), FRotator::ZeroRotator);
            Two->LoadCellState(Kept);
            const bool bSame = Two->GetCase()->GetItem().InstanceID == R->Id && Two->GetCase()->GetItem().CurrentAmmo == R->Case()->GetItem().CurrentAmmo;
            Two->LoadCellState(Bare);
            const bool bEmpty = Two->GetCase()->IsEmpty();
            Two->Destroy();
            Check(N + TEXT("содержимое хранится с лошадью"), bSame && bEmpty, FString::Printf(TEXT("то же оружие: %s, старая запись пустая: %s"), bSame ? TEXT("да") : TEXT("нет"), bEmpty ? TEXT("да") : TEXT("нет")));
            R->Horse->Destroy();
        }, [](float T) { return T > .2f; });
    }
    // Петля у рюкзака держится на оружии и уходит вместе с ним.
    for (const TCHAR* Pack : {TEXT("BackpackSmall"), TEXT("Backpack"), TEXT("BackpackLarge")})
    {
        const FString N = FString::Printf(TEXT("Петля, %s"), Pack);
        if (!ObolonCarryWanted(N)) continue;
        const TSharedRef<int32> Before = MakeShared<int32>(0);
        Wait(.9f, [this, Pack] { ClearProps(); Layout(0, 0); Place(-2500); ObolonCarryWear(Me(), {FName(Pack)}, {TEXT("AK47"), TEXT("Kar98k")}, {}); });
        Then([this, Before]
        {
            ObolonCarryCheck::LooseLoops(Me(), &Before.Get());
            Me()->Arsenal->EquipInstance(FGuid(Me()->Arsenal->GetSlots()[0].Item.InstanceID));
        }, [this](float T) { return T > .5f && Me()->Arsenal->GetEquipLeft() <= 0; });
        Wait(.3f, [this, N, Before]
        {
            int32 All = 0;
            const int32 Loose = ObolonCarryCheck::LooseLoops(Me(), &All);
            Check(N, Before.Get() == 2 && All == 1 && !Loose, FString::Printf(TEXT("за спиной двое — петель %d, один в руках — петель %d, пустых %d"), Before.Get(), All, Loose));
        });
    }
}
