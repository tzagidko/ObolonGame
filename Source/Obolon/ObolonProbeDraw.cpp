#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonMount.h"
#include "ObolonSling.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/**
 * Доставание и убирание: Tools\MeasureJump.ps1 -Carry [-Scene достаёт], отчёт там же, где зазоры. Каждый кадр: пока рука не дошла, оружие висит на месте;
 * дальше хотя бы одна ладонь на нём; оно не прыгает, не проходит сквозь голову и грудь, а ремень — сквозь шею и предплечья.
 */
namespace ObolonProbeDraw
{
    struct FWorst
    {
        float V, At = 0;
        void Up(float New, float T) { if (New > V) { V = New; At = T; } }
        void Low(float New, float T) { if (New < V) { V = New; At = T; } }
    };
    struct FDraw
    {
        FWorst Lost{0}, Slip{0}, Pace{0}, Spin{0}, Jerk{0}, Head{99}, Chest{99}, Neck{99}, Arm{99}, Reach{0};
        int32 Frames = 0, Drawn = 0, Stowed = 0;
        FTransform Was;
        FVector Speed = FVector::ZeroVector;
        FName WasId;
        bool bWas = false, bQuick = false, bRuns = false;

        void Read(const AObolonCharacter* C, float Dt)
        {
            const UObolonArsenal* A = C->Arsenal;
            const UObolonWeapon* W = A->GetHandWeapon();
            const UObolonRiderFigure* F = C->GetFigure();
            const bool bDoes = W && W->IsGun() && A->GetEquipLeft() > 0 && C->GetHeld().bPath;
            if (!bDoes) { bWas = false; return; }
            // Всё — из позы этого кадра: сами модели встанут на место в его конце, и на бегу разница больше десяти сантиметров.
            using R = FObolonRiderRig;
            const FVector Origin = F->GetBody()->GetComponentLocation();
            auto At = [F, &Origin](int32 Bone) { return FTransform(F->GetJoint(Bone) + Origin); };
            const FTransform Hips(F->GetPose().Body.Quaternion(), F->GetJoint(R::Pelvis) + Origin), NeckAt = At(R::Neck), HeadAt = At(R::Head), ShoulderR = At(R::UpperArmR), Elbow[2] = {At(R::LowerArm), At(R::LowerArmR)};
            ++Frames;
            const bool bStow = A->IsStowing();
            const float T = bStow ? -A->GetStow() : A->GetDraw(), Part = FMath::Abs(T); // в отчёте убирание — с минусом
            (bStow ? Stowed : Drawn) = 1;
            const FTransform Gun = C->GetHeld().Gun;
            const FVector Right = F->GetPalm(1).GetLocation(), Left = F->GetPalm(0).GetLocation(), Fore = C->GetGun()->GetPoint(TEXT("Grip_Left"), FVector(30, 0, 1)).GetLocation();
            // Левая может сдвинуться по цевью: мерить до его оси.
            FVector Grip = FVector::ZeroVector, Under = Fore, Stock(8, Fore.Y, Fore.Z);
            C->GetGrips().Seat(EObolonGrip::Grip, Grip);
            if (C->GetGrips().Seat(EObolonGrip::Fore, Under)) Stock = FVector(8, Under.Y, Under.Z);
            C->GetGrips().Seat(EObolonGrip::Back, Stock); // у ложи ось другая: она толще цевья
            const double OnGrip = FMath::PointDistToSegment(Right, Gun.GetLocation(), Gun.TransformPosition(Grip)), // за спиной — за верх рукояти, в руке — где стоит по таблице
                OnFore = FMath::Min(FMath::PointDistToSegment(Left, Gun.TransformPosition(Stock), Gun.TransformPosition(Under)), FMath::PointDistToSegment(Left, Gun.TransformPosition(Under), Gun.TransformPosition(FVector(Fore.X + 6, Under.Y, Under.Z))));
            const float Hold = float(FMath::Min(OnGrip, OnFore));
            if (!bStow && Part < .24f) { if (FTransform Place; C->Equipment->FindPlace(A->GetHandPlace(), C->GetGun(), Place)) Slip.Up(float(FVector::Dist(Place.GetLocation(), Gun.GetLocation())), T); }
            else if (bStow || Part > .28f) Lost.Up(Hold, T);
            // Рукоять от плеча: дальше руки не достать.
            Reach.Up(float(OnGrip < 3 ? FVector::Dist(Gun.GetLocation(), ShoulderR.GetLocation()) : 0), T);
            const FTransform Rel(Hips.GetRotation().Inverse() * Gun.GetRotation(), C->GetActorRotation().UnrotateVector(Gun.GetLocation() - Hips.GetLocation()));
            if (bWas && WasId == W->GetWeaponID() && Dt > 0)
            {
                const FVector Now = (Rel.GetLocation() - Was.GetLocation()) / Dt;
                Pace.Up(float(Now.Size()), T);
                Spin.Up(float(FMath::RadiansToDegrees(Rel.GetRotation().AngularDistance(Was.GetRotation()))) / Dt, T);
                Jerk.Up(float((Now - Speed).Size()) * Dt, T);
                Speed = Now;
            }
            else Speed = FVector::ZeroVector;
            static const bool bPlaces = FParse::Param(FCommandLine::Get(), TEXT("HandsTrace"));
            if (FTransform Place; bPlaces && Part < .45f && C->Equipment->FindPlace(A->GetHandPlace(), C->GetGun(), Place))
                UE_LOG(LogTemp, Display, TEXT("Место %s %.2f: %s, таз %s, поворот %.1f, рукоять %s, шаг %.4f"), *W->GetWeaponID().ToString(), T, *(Place.GetLocation() - C->GetActorLocation()).ToCompactString(), *(Hips.GetLocation() - C->GetActorLocation()).ToCompactString(), C->GetActorRotation().Yaw, *(Gun.GetLocation() - C->GetActorLocation()).ToCompactString(), Dt);
            Was = Rel;
            WasId = W->GetWeaponID();
            bWas = true;
            const FBox Box = C->GetGun()->GetBox();
            const FVector Up = (NeckAt.GetLocation() - Hips.GetLocation()).GetSafeNormal(), Crown = HeadAt.GetLocation() + Up * 12;
            for (int32 I = 0; I <= 12; ++I)
            {
                const FVector P = Gun.TransformPosition(FVector(FMath::Lerp(Box.Min.X, Box.Max.X, I / 12.), 0, 2));
                const float Near = float(FMath::PointDistToSegment(P, NeckAt.GetLocation(), Crown));
                static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("HandsTrace"));
                if (bTrace && I % 6 == 0) UE_LOG(LogTemp, Display, TEXT("Достаёт %s %.2f: точка %d %s, шея %s, до головы %.1f"), *W->GetWeaponID().ToString(), T, I, *C->GetActorRotation().UnrotateVector(P - Hips.GetLocation()).ToCompactString(), *C->GetActorRotation().UnrotateVector(NeckAt.GetLocation() - Hips.GetLocation()).ToCompactString(), Near);
                if (bStow ? Part > .28f : Part < .72f) Head.Low(Near, T); // у плеча приклад рядом со щекой, так и надо
                if (bStow ? Part < .6f : Part > .5f) Chest.Low(float(FMath::PointDistToSegment(P, Hips.GetLocation() + Up * 6, NeckAt.GetLocation() - Up * 14)), T);
            }
            if (const UObolonSling* S = C->GetGun()->GetSling(); S && S->IsVisible())
            {
                const TArray<FVector>& L = S->GetLine();
                // Тело, рука и ремень — все из прошлого кадра: шаг этого кадра двинул только саму модель оружия.
                for (int32 I = 2; I + 2 < L.Num(); ++I)
                {
                    Neck.Low(float(FMath::PointDistToSegment(L[I], NeckAt.GetLocation(), Crown)), T);
                    for (int32 K = 0; K < 2; ++K) Arm.Low(float(FMath::PointDistToSegment(L[I], Elbow[K].GetLocation(), F->GetPalm(K).GetLocation())), T);
                }
            }
        }
        // Тот же путь вдвое быстрее — это вдвое больше скорость и вчетверо больше рывок.
        // Ладонь: 4 см — левая доворачивается вокруг цевья раскрытой и на несколько кадров отходит от его оси на 3,7.
        bool Ok() const { return Frames > 20 && Drawn && Stowed && Lost.V < 4 && Slip.V < (bRuns ? 3.5f : 2.f) && Pace.V < (bQuick ? 1100 : 700) && Spin.V < (bQuick ? 2000 : 1300) && Jerk.V < (bQuick ? 11.f : bRuns ? 4.f : 2.5f) && Head.V > 9 && Chest.V > 9 && Neck.V > 7 && Arm.V > 3; }
        FString Say() const
        {
            return FString::Printf(TEXT("кадров %d, ладонь от оружия %.1f см (%.2f), до касания сдвинулось %.1f (%.2f), %.0f см/с (%.2f), %.0f °/с (%.2f), рывок %.2f см (%.2f); "), Frames, Lost.V, Lost.At, Slip.V, Slip.At, Pace.V, Pace.At, Spin.V, Spin.At, Jerk.V, Jerk.At)
                + FString::Printf(TEXT("до головы %.0f (%.2f), до оси груди %.0f (%.2f); ремень до шеи %.0f (%.2f), до предплечья %.1f (%.2f); рука вытянута на %.0f (%.2f)"), Head.V, Head.At, Chest.V, Chest.At, Neck.V, Neck.At, Arm.V, Arm.At, Reach.V, Reach.At);
        }
    };
}
void ObolonCarryWear(AObolonCharacter* Man, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods);
bool ObolonCarryWanted(const FString& Name);
using namespace ObolonProbeDraw;

void AObolonProbe::AddDrawChecks()
{
    struct FGear { const TCHAR* Name; TArray<FName> Items; };
    static const TArray<FGear> Gears = {{TEXT("пальто"), {}}, {TEXT("жилет"), {TEXT("VestLight")}}, {TEXT("тяжёлый"), {TEXT("VestHeavy"), TEXT("Helmet")}}, {TEXT("рюкзак"), {TEXT("Backpack")}}};
    struct FMove { const TCHAR* Name; TArray<FKey> Keys; };
    static const TArray<FMove> Moves = {{TEXT("стоя"), {}}, {TEXT("шагом"), {EKeys::W}}, {TEXT("бегом"), {EKeys::W, EKeys::LeftShift}}, {TEXT("в приседе"), {EKeys::LeftControl}}, {TEXT("быстро, с зажатым прицелом"), {EKeys::RightMouseButton}}};
    // Двое на спине: первое достал, сменил на второе, убрал, достал второе снова, сменил на первое, убрал.
    static const int32 Order[] = {0, 1, -1, 1, 0, -1};
    auto Scene = [this](const FString& Name, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FKey>& Keys)
    {
        if (!ObolonCarryWanted(Name)) return;
        const TSharedRef<FDraw> D = MakeShared<FDraw>();
        D->bQuick = Keys.Contains(EKeys::RightMouseButton);
        D->bRuns = Keys.Contains(EKeys::W);
        const TSharedRef<int32> Step = MakeShared<int32>(0);
        const TSharedRef<float> Next = MakeShared<float>(.3f);
        Wait(.8f, [this, Gear, Ids] { ClearProps(); Layout(0, 0); Place(-6000); ObolonCarryWear(Me(), Gear, Ids, {}); });
        Then([this, Keys] { for (const FKey& K : Keys) Key(K, true); }, [=, this](float T)
        {
            UObolonArsenal* A = Me()->Arsenal;
            D->Read(Me(), GetWorld()->GetDeltaSeconds());
            if (A->GetEquipLeft() > 0) { *Next = T + .25f; return false; }
            if (T < *Next) return false;
            if (*Step < int32(UE_ARRAY_COUNT(Order)))
            {
                const int32 I = Order[(*Step)++];
                *Next = T + .25f;
                if (I < 0) A->EquipSpecial(nullptr);
                else for (const FObolonSlot& S : A->GetSlots()) if (S.Item.WeaponID == FName(*Ids[I])) { A->EquipInstance(FGuid(S.Item.InstanceID)); break; }
                return false;
            }
            Check(Name, D->Ok(), D->Say());
            ReleaseAll();
            return true;
        });
    };
    const TArray<TArray<FString>> Pairs = {{TEXT("AK47"), TEXT("Kar98k")}, {TEXT("Saiga"), TEXT("Hopak")}, {TEXT("VulkanM"), TEXT("AK47")}, {TEXT("Kar98k"), TEXT("VulkanM")}, {TEXT("SawedOff"), TEXT("Saiga")}};
    for (const FGear& G : Gears) for (const TArray<FString>& P : Pairs) Scene(FString::Printf(TEXT("Достаёт стоя, %s, %s + %s"), G.Name, *P[0], *P[1]), G.Items, P, {});
    for (int32 M = 1; M < Moves.Num(); ++M) for (const FGear& G : {Gears[0], Gears[3]}) for (const TArray<FString>& P : {Pairs[0], Pairs[4]})
        Scene(FString::Printf(TEXT("Достаёт %s, %s, %s + %s"), Moves[M].Name, G.Name, *P[0], *P[1]), G.Items, P, Moves[M].Keys);
}
