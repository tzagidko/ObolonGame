#include "ObolonVanCare.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonRider.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonVan.h"
#include "ObolonVanMove.h"
#include "ObolonVanSound.h"
#include "ObolonWeapon.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonVanCare, Log, All);

namespace ObolonVanWork
{
    /** Горловина бака за водительской дверью: наружный край крышки, в осях машины. */
    const FVector Cap(64, -102, 101);
    /** Льёт, стоя лицом к носу машины: канистра поперёк груди, горлышком к баку. */
    const FVector2D PourSpot(28, -137);
    /** Канистра SM_Item_Canister в своих осях: горлышко, ручка, дно. */
    const FVector Neck(0, 13.5, 43.5), Handle(0, -2, 42.5), Base(0, -9, -1);
    constexpr float PourTilt = 65;
    /** Переднее колесо: ось и наружная сторона; герой присел на столько от середины машины. */
    const FVector2D Hub(126, 97);
    constexpr double HubZ = 41, WheelSpot = 143;
    /** Багажник: где тянет ручку, куда отходит от створок и где стоит между ними. */
    const FVector2D PullSpot(-279, 37), BackSpot(-344, 16), InSpot(-264, 0);
    /** Ручка правой створки; петля у неё на (-216, 80). */
    const FVector Lever(-223, 36, 119.5);
    const FVector2D Hinge(-216, 80);
    /** Край пола, на который он опирается. */
    const FVector Sill(-217, 17, 92);
    constexpr float Swing = 86;
    float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
    /** Кузов с запасом на плечи: сквозь него дороги нет. */
    constexpr double LongX = 262, WideY = 112;
    bool Crosses(const FVector2D& A, const FVector2D& B)
    {
        double T0 = 0, T1 = 1;
        const FVector2D D = B - A;
        for (int32 I = 0; I < 2; ++I)
        {
            const double Half = I ? WideY : LongX, P = A[I], V = D[I];
            if (FMath::Abs(V) < 1e-6) { if (FMath::Abs(P) >= Half) return false; continue; }
            double In = (-Half - P) / V, Out = (Half - P) / V;
            if (In > Out) Swap(In, Out);
            T0 = FMath::Max(T0, In);
            T1 = FMath::Min(T1, Out);
        }
        return T0 < T1;
    }
}
using namespace ObolonVanWork;

AObolonVan* UObolonVanCare::Van() const { return CastChecked<AObolonVan>(GetOwner()); }
FTransform UObolonVanCare::Ground() const { return Van()->GetSeat()->GetGroundTransform(); }
void UObolonVanCare::Say(const TCHAR* Text) const { if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Say(FText::FromString(Text)); }

void UObolonVanCare::Place(EObolonVanWork To, const AObolonCharacter* Who, FVector& Spot, float& Yaw) const
{
    const FTransform G = Ground();
    const float Course = float(G.Rotator().Yaw);
    FVector2D At = PourSpot;
    Yaw = Course;
    if (To == EObolonVanWork::Engine || To == EObolonVanWork::Body)
    {
        const double Out = Who && G.InverseTransformPosition(Who->GetActorLocation()).Y > 0 ? 1 : -1;
        At = FVector2D(Hub.X, WheelSpot * Out);
        Yaw = Course - 90 * float(Out);
    }
    else if (To == EObolonVanWork::Trunk) At = PullSpot;
    Spot = G.TransformPosition(FVector(At, 0));
}

bool UObolonVanCare::HasRoom(const AActor* But) const
{
    FCollisionQueryParams Q = Van()->GetSeat()->Query(TEXT("ObolonVanTrunk"));
    if (But) Q.AddIgnoredActor(But);
    const FTransform G = Ground();
    const double Room = UObolonVanSettings::Get().TrunkRoom, Tail = -253;
    const AObolonCity* City = AObolonCity::Get(this);
    const FVector Mid = G.TransformPosition(FVector(Tail - Room / 2, 0, 122));
    return (!City || City->Allows(FVector2D(G.TransformPosition(FVector(Tail - Room, 0, 0))) / 100))
        && !GetWorld()->OverlapBlockingTestByChannel(Mid, G.GetRotation(), ECC_Pawn, FCollisionShape::MakeBox(FVector(Room / 2 - 1, 62, 76)), Q);
}

void UObolonVanCare::Route(const FVector& From, const FVector& To, TArray<FVector>& Out) const
{
    const FTransform G = Ground();
    const FVector2D A(G.InverseTransformPosition(From)), B(G.InverseTransformPosition(To));
    const FVector2D Corner[] = {{302, -152}, {302, 152}, {-302, 152}, {-302, -152}};
    TArray<FVector2D> Best;
    double Least = Crosses(A, B) ? MAX_dbl : 0;
    for (int32 I = 0; I < 4 && Least > 0; ++I)
    {
        if (Crosses(A, Corner[I])) continue;
        if (!Crosses(Corner[I], B)) { const double L = FVector2D::Distance(A, Corner[I]) + FVector2D::Distance(Corner[I], B); if (L < Least) { Least = L; Best = {Corner[I]}; } }
        for (const int32 J : {(I + 1) % 4, (I + 3) % 4})
            if (!Crosses(Corner[J], B)) { const double L = FVector2D::Distance(A, Corner[I]) + FVector2D::Distance(Corner[I], Corner[J]) + FVector2D::Distance(Corner[J], B); if (L < Least) { Least = L; Best = {Corner[I], Corner[J]}; } }
    }
    Out.Reset();
    for (const FVector2D& P : Best) Out.Add(G.TransformPosition(FVector(P, 0)));
    Out.Add(To);
}

bool UObolonVanCare::Start(AObolonCharacter* Who, EObolonVanWork To, bool bKey)
{
    AObolonVan* Car = Van();
    if (!Who || To == EObolonVanWork::None || IsBusy() || Car->GetSeat()->GetRider() || FMath::Abs(Car->GetKmh()) > .5f || Who->Stats->IsDead() || !Who->Mount->IsOnFoot() || Who->IsActing() || Who->GetCharacterMovement()->IsFalling())
    {
        UE_LOG(LogObolonVanCare, Verbose, TEXT("Busy %d, rider %d, %.1f km/h, falls %d"), IsBusy(), Car->GetSeat()->GetRider() != nullptr, Car->GetKmh(), Who && Who->GetCharacterMovement()->IsFalling());
        return false;
    }
    FVector Spot;
    Place(To, Who, Spot, StandYaw);
    FCollisionQueryParams Q = Car->GetSeat()->Query(TEXT("ObolonVanWork"));
    Q.AddIgnoredActor(Who);
    // Пол ищет сам: герой может уже стоять на этом месте.
    FHitResult Floor;
    const bool bFloor = GetWorld()->LineTraceSingleByChannel(Floor, Spot + FVector(0, 0, 60), Spot - FVector(0, 0, 90), ECC_Pawn, Q) && Floor.ImpactNormal.Z > .7;
    const double Z = bFloor ? Floor.ImpactPoint.Z : 0;
    const AObolonCity* City = AObolonCity::Get(this);
    const bool bTrunk = To == EObolonVanWork::Trunk;
    if (bTrunk ? !HasRoom(Who) : (City && !City->Allows(FVector2D(Spot) / 100)) || !bFloor || GetWorld()->OverlapBlockingTestByChannel(FVector(Spot.X, Spot.Y, Z + 96), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30, 88), Q))
    {
        UE_LOG(LogObolonVanCare, Verbose, TEXT("No room at %s, floor %.0f"), *Spot.ToCompactString(), Z);
        Say(bTrunk ? TEXT("Двери не открыть") : TEXT("Не подойти: тесно"));
        return false;
    }
    Side = Ground().InverseTransformPosition(Spot).Y > 0 ? 1 : -1;
    Who->Interaction->CloseCard();
    Who->Smoking->Interrupt();
    Who->SetCaring(this);
    Hero = Who;
    Work = Was = To;
    bByKey = bKey;
    Route(Who->GetFeet(), Spot, Steps);
    Time = -1;
    Walked = Weight = Let = Since = 0;
    Click = .7f;
    Stage = EStage::Pull;
    bHeldMove = Who->WantsMove();
    bGoal[0] = bGoal[1] = false;
    Car->SetActorTickEnabled(true);
    return true;
}

void UObolonVanCare::HideProps() { for (UStaticMeshComponent* C : {Can.Get(), Bar.Get(), Head.Get()}) if (C) C->SetVisibility(false); }

void UObolonVanCare::StopCare()
{
    if (!IsBusy()) return;
    UE_LOG(LogObolonVanCare, Verbose, TEXT("Work %d ends at %.2f s, walked %.1f s"), int32(Work), Time, Walked);
    const bool bWindow = Work == EObolonVanWork::Trunk && Stage == EStage::Open;
    Work = EObolonVanWork::None;
    Let = Weight;
    Weight = 0;
    Time = -1;
    if (AObolonCharacter* Who = Hero.Get())
    {
        if (Who->bIsCrouched) Who->UnCrouch();
        if (Let <= .02f) Who->SetCaring(nullptr);
    }
    if (Let <= .02f) HideProps();
    if (Bar) Bar->SetVisibility(false);
    if (Head) Head->SetVisibility(false);
    if (AObolonPlayer* P = bWindow ? AObolonPlayer::Get(this) : nullptr) P->ClosePanel();
}

void UObolonVanCare::Finish()
{
    const EObolonVanWork Done = Work;
    AObolonCharacter* Who = Hero.Get();
    if (!IsAtWork() && Done != EObolonVanWork::Pour) { StopCare(); return; }
    StopCare();
    if (Done == EObolonVanWork::Pour) Van()->Refuel(Who);
    else if (Done == EObolonVanWork::Engine || Done == EObolonVanWork::Body) Van()->Mend(Done == EObolonVanWork::Body);
}

float UObolonVanCare::GetShare() const
{
    if (!IsAtWork() || bByKey || Work == EObolonVanWork::Trunk) return -1;
    const auto& S = UObolonVanSettings::Get();
    return FMath::Clamp(Time / (Work == EObolonVanWork::Pour ? S.PourTime : S.RepairTime), 0.f, 1.f);
}

bool UObolonVanCare::Walk(AObolonCharacter* Who, float Dt, float Near)
{
    if (!Steps.Num()) return true;
    const FVector Way = (Steps[0] - Who->GetFeet()) * FVector(1, 1, 0);
    const bool bLast = Steps.Num() == 1;
    if (Way.Size() > (bLast ? 90 : 35)) { Who->AddMovementInput(Way.GetSafeNormal(), 1); return false; }
    if (!bLast) { Steps.RemoveAt(0); return false; }
    if (!Who->StepTo(Steps[0], StandYaw, Dt, Near)) return false;
    Steps.Reset();
    return true;
}

void UObolonVanCare::TickHero(AObolonCharacter* Who, float Dt)
{
    if (!IsBusy())
    {
        if (Let < .5f) HideProps();
        if ((Let -= 4 * Dt) <= 0) { HideProps(); Who->SetCaring(nullptr); }
        return;
    }
    if (!Who->WantsMove()) bHeldMove = false;
    if ((Who->WantsMove() && !bHeldMove) || Who->WantsFire() || !Who->Mount->IsOnFoot() || Who->Stats->IsDead() || Who->IsActing() || Who->GetCharacterMovement()->IsFalling() || Van()->GetSeat()->GetRider()) { StopCare(); return; }
    if (Time < 0)
    {
        // Не дошёл за восемь секунд — значит, не пройти.
        if ((Walked += Dt) > 8) { Say(TEXT("Не подойти")); StopCare(); return; }
        if (!Walk(Who, Dt, 3)) return;
        Time = 0;
        if (Work == EObolonVanWork::Engine || Work == EObolonVanWork::Body) Who->Crouch();
    }
    Time += Dt;
    const auto& S = UObolonVanSettings::Get();
    switch (Work)
    {
    case EObolonVanWork::Pour:
        Weight = Smooth(0, .45f, Time);
        if (!bByKey && Time >= S.PourTime) Finish();
        break;
    case EObolonVanWork::Engine: case EObolonVanWork::Body:
        Weight = Smooth(.25f, .8f, Time);
        // Ключ ходит туда и обратно, щёлкает вразнобой.
        if ((Click -= Dt) <= 0 && Time > .8f) { Click = FMath::FRandRange(.45f, .95f); Van()->Sound->Play(TEXT("Ratchet"), .8f, 3); Since = Time; }
        Turn = FMath::FInterpTo(Turn, Time - Since < .3f ? 1.f : 0.f, Dt, 9);
        if (Time >= S.RepairTime) Finish();
        break;
    case EObolonVanWork::Trunk: TickTrunk(Who, Dt); break;
    default: break;
    }
}

void UObolonVanCare::TickTrunk(AObolonCharacter* Who, float Dt)
{
    const FTransform G = Ground();
    auto To = [&](const FVector2D& P) { Steps = {G.TransformPosition(FVector(P, 0))}; };
    Since += Dt;
    switch (Stage)
    {
    case EStage::Pull:
        Weight = Smooth(0, .3f, Time);
        if (Time < .34f) break;
        Stage = EStage::Back;
        Since = 0;
        To(BackSpot);
        break;
    case EStage::Back:
        // Рука ведёт правую створку, пока достаёт, дальше та идёт сама; левая — следом.
        Leaf[1] = Swing * Smooth(0, 1.15f, Since);
        Leaf[0] = Swing * Smooth(.3f, 1.25f, Since);
        Weight = 1 - Smooth(.24f, .5f, Since);
        Walk(Who, Dt, 3);
        if (Since < 1) break;
        Stage = EStage::In;
        To(InSpot);
        break;
    case EStage::In:
        Leaf[1] = Swing * Smooth(0, 1.15f, Since);
        Leaf[0] = Swing * Smooth(.3f, 1.25f, Since);
        Weight = 0;
        if (Since > 6) { StopCare(); break; }
        if (!Walk(Who, Dt, 4) || Since < 1.25f) break;
        Stage = EStage::Open;
        Since = 0;
        if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->OpenPanel(GetOwner());
        break;
    case EStage::Open: Weight = Smooth(0, .4f, Since); break;
    case EStage::Out:
        Weight = FMath::Max(0.f, 1 - Since * 4);
        if (Walk(Who, Dt, 5) || Since > 1.6f) { Weight = 0; StopCare(); }
        break;
    }
}

void UObolonVanCare::Shut()
{
    if (Work != EObolonVanWork::Trunk || Stage != EStage::Open) return;
    Stage = EStage::Out;
    Since = 0;
    bHeldMove = true;
    Steps = {Ground().TransformPosition(FVector(BackSpot, 0))};
}

void UObolonVanCare::TickLeaves(float Dt)
{
    if (!IsTrunkOpen() || Work == EObolonVanWork::Trunk) { Turn = Work == EObolonVanWork::Trunk ? 0 : Turn; return; }
    // Захлопываются, когда в проёме никого; правая первой.
    if (const AObolonCharacter* Who = Hero.Get(); Who && Who->Mount->IsOnFoot() && !Who->Stats->IsDead() && !Van()->GetSeat()->GetRider())
    {
        const FVector At = Ground().InverseTransformPosition(Who->GetFeet());
        if (At.X < -215 && At.X > -318 && FMath::Abs(At.Y) < 78 && (Walked += Dt) < 12) return;
    }
    Leaf[0] = FMath::Max(0.f, Leaf[0] - 190 * Dt);
    Leaf[1] = FMath::Max(0.f, Leaf[1] - 215 * Dt);
}

UStaticMeshComponent* UObolonVanCare::Prop(TObjectPtr<UStaticMeshComponent>& C, UStaticMesh* Mesh)
{
    if (!C)
    {
        C = NewObject<UStaticMeshComponent>(GetOwner());
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetUsingAbsoluteLocation(true);
        C->SetUsingAbsoluteRotation(true);
        C->SetUsingAbsoluteScale(true);
        C->SetupAttachment(GetOwner()->GetRootComponent());
        C->RegisterComponent();
    }
    if (Mesh && C->GetStaticMesh() != Mesh) C->SetStaticMesh(Mesh);
    C->SetVisibility(true);
    return C;
}

// Кисти стоят на самих предметах, предметы — на машине, поэтому руки до них доходят точно.
void UObolonVanCare::Pose(FObolonRiderPose& P, float Yaw)
{
    AObolonCharacter* Who = Hero.Get();
    if (!Who) return;
    const float Part = IsBusy() ? Weight : Let;
    if (Part <= 0) return;
    const FTransform Me(Who->GetActorQuat(), Who->GetActorLocation()), Car(Van()->Model->GetComponentQuat(), Van()->Model->GetComponentLocation());
    if (!IsBusy())
    {
        for (int32 S = 0; S < 2; ++S) if (bHeldIt[S]) { const FTransform T = Last[S] * Me; ObolonRider::Take(P, S, T.GetLocation(), T.GetRotation(), .5f, Part); }
        if (Can && Can->IsVisible()) Can->SetWorldLocation(Can->GetComponentLocation() - FVector(0, 0, 60) * GetWorld()->GetDeltaSeconds());
        return;
    }
    auto Hold = [&](int32 S, const FVector& At, const FQuat& Way, float Grip, float Much)
    {
        ObolonRider::Take(P, S, At, Way, Grip, Much);
        Goal[S] = At;
        bGoal[S] = Much > .98f;
        bHeldIt[S] = Much > .02f;
        Last[S] = FTransform(Way, At).GetRelativeTransform(Me);
    };
    const FQuat Q = Car.GetRotation(), Turned = FRotator(0, Yaw, 0).Quaternion();
    auto Lean = [&](float Pitch, float Curl, const FVector& Hips) { P.Body.Pitch -= Pitch * Part; P.Curl += Curl * Part; P.Hips += Turned.RotateVector(Hips) * Part; };
    bGoal[0] = bGoal[1] = bHeldIt[0] = bHeldIt[1] = false;
    if (Work == EObolonVanWork::Pour)
    {
        // Поднимает канистру к баку и наклоняет; чем меньше осталось, тем круче.
        const float Full = UObolonVanSettings::Get().PourTime, Up = Smooth(.3f, .85f, Time), Tilt = FMath::DegreesToRadians(FMath::Lerp(8.f, PourTilt + 12 * Smooth(1, Full, Time), Up) + 1.2f * FMath::Sin(Time * 5) * Up);
        const FVector Out(0, 1, 0), Top(0, 0, 1), Y = Out * FMath::Cos(Tilt) - Top * FMath::Sin(Tilt), Z = Out * FMath::Sin(Tilt) + Top * FMath::Cos(Tilt);
        const FQuat Own = FRotationMatrix::MakeFromYZ(Y, Z).ToQuat();
        const FVector Mouth = FMath::Lerp(Cap + FVector(0, -15, -4), Cap, double(Up));
        const FTransform Thing = FTransform(Own, Mouth - Own.RotateVector(Neck)) * Car;
        const FObolonItemDefinition* D = UObolonInventory::Define(TEXT("Canister"));
        if (UStaticMeshComponent* C = Prop(Can, D ? D->Mesh.LoadSynchronous() : nullptr)) { C->SetVisibility(Time > .12f); C->SetWorldTransform(Thing); }
        Lean(7, 5, FVector(2, 0, -1));
        const FVector WY = Q.RotateVector(Y), WZ = Q.RotateVector(Z), WX = Q.GetForwardVector();
        Hold(1, Thing.TransformPosition(Handle), FRotationMatrix::MakeFromXZ(WX, -WY).ToQuat(), .85f, Part);
        // Под дно берётся, когда канистра уже поднята: до опущенной не достать.
        Hold(0, Thing.TransformPosition(Base), FRotationMatrix::MakeFromXY(WX, WZ).ToQuat(), .3f, Part * Smooth(.55f, .95f, Time));
        P.Head = FQuat::Slerp(P.Head.Quaternion(), (Car.TransformPosition(Cap) - (P.Hips + FVector(0, 0, 62))).Rotation().Quaternion(), Part * .75f).Rotator();
        return;
    }
    if (Work == EObolonVanWork::Trunk)
    {
        if (Stage == EStage::Pull || Stage == EStage::Back)
        {
            // Ручка идёт по дуге вместе со створкой.
            const FVector2D Arm = FVector2D(Lever) - Hinge;
            const double A = FMath::DegreesToRadians(Leaf[1]);
            const FVector At(Hinge.X + Arm.X * FMath::Cos(A) + Arm.Y * FMath::Sin(A), Hinge.Y - Arm.X * FMath::Sin(A) + Arm.Y * FMath::Cos(A), Lever.Z);
            const FVector In = FRotator(0, -Leaf[1], 0).RotateVector(FVector(1, 0, 0));
            Lean(6, 3, FVector(4, 0, 0));
            Hold(1, Car.TransformPosition(At + In * -2), (Q * FRotationMatrix::MakeFromXZ(In, FVector(0, 0, 1) ^ In).ToQuat()), .8f, Part);
            return;
        }
        // Оперся о край пола и перебирает вещи.
        const float T = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 100.));
        Lean(17 + 1.2f * FMath::Sin(T * 1.3f), 8, FVector(0, 0, -3));
        for (int32 S = 0; S < 2; ++S)
        {
            const FVector At = Sill + FVector(3 * (S ? FMath::Sin(T * 1.9f) : 0), S ? 0 : -2 * Sill.Y, 0);
            Hold(S, Car.TransformPosition(At), Q * FRotationMatrix::MakeFromXZ(FVector(.95, 0, -.3), FVector(.1, S ? -1 : 1, 0)).ToQuat(), .25f, Part);
        }
        return;
    }
    // Ремонт: правая на ключе у ступицы, левая на шине.
    const FVector Mid(Hub.X, (Hub.Y + 3) * Side, HubZ);
    const float A = FMath::DegreesToRadians(FMath::Lerp(72.f, 34.f, Turn));
    const FVector Along(Side * FMath::Cos(A), 0, FMath::Sin(A)), ToWheel(0, -Side, 0);
    Lean(-4, 2, FVector(-3, 0, 0));
    static const TCHAR* Shape = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
    UStaticMesh* Rod = LoadObject<UStaticMesh>(nullptr, Shape);
    auto Put = [&](TObjectPtr<UStaticMeshComponent>& C, const FVector& From, const FVector& Way, double Long, double Thick)
    {
        if (UStaticMeshComponent* X = Prop(C, Rod))
        {
            X->SetWorldTransform(FTransform(Q * FRotationMatrix::MakeFromZ(Way).ToQuat(), Car.TransformPosition(From + Way * (Long / 2)), FVector(Thick / 100, Thick / 100, Long / 100)));
            if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Obolon/Mounts/Van/M_Van.M_Van")); M && X->GetMaterial(0) != M) X->SetMaterial(0, M);
        }
    };
    Put(Bar, Mid, Along, 24, 2.2);
    Put(Head, Mid + ToWheel * 8, -ToWheel, 10, 4.4);
    Hold(1, Car.TransformPosition(Mid + Along * 18), Q * FRotationMatrix::MakeFromXZ(ToWheel, Along).ToQuat(), .88f, Part);
    Hold(0, Car.TransformPosition(FVector(Hub.X - 27. * Side, 95. * Side, HubZ + 25)), Q * FRotationMatrix::MakeFromYX(ToWheel, FVector(-.45 * Side, 0, .9)).ToQuat(), .15f, Part);
    P.Head = FQuat::Slerp(P.Head.Quaternion(), (Car.TransformPosition(Mid) - (P.Hips + FVector(0, 0, 62))).Rotation().Quaternion(), Part * .8f).Rotator();
}
