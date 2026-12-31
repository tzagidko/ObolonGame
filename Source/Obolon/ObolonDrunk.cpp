#include "ObolonDrunk.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGuide.h"
#include "ObolonHorse.h"
#include "ObolonHorseMind.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonMantle.h"
#include "ObolonMedicine.h"
#include "ObolonMenu.h"
#include "ObolonMount.h"
#include "ObolonMountable.h"
#include "ObolonMountComponent.h"
#include "ObolonRider.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace ObolonTipsy
{
    /** Губы на голове в исходной позе — там же, где у курильщика. */
    static const FTransform Lips(FRotator(-9, 13, 0), FVector(9.7, 1.5, 157.1));
    /** Что в руке: модель, высота горлышка, где держит ладонь, см. Чем открывается. */
    struct FDrink { const TCHAR* Item; const TCHAR* Model; double Neck, Hold; const TCHAR* Open; const TCHAR* Then; };
    static const FDrink Drinks[] = {
        {TEXT("Beer"), TEXT("SM_Item_Beer"), 25, 8.5, TEXT("BottleOpen"), TEXT("BeerFizz")},
        {TEXT("Ryvok"), TEXT("SM_Item_Ryvok"), 16, 7.5, TEXT("CanOpen"), TEXT("BeerFizz")},
        {TEXT("Water"), TEXT("SM_Item_Water"), 24, 8.5, TEXT("BottleOpen"), nullptr}};
    static const FDrink& DrinkOf(FName Item) { for (const FDrink& D : Drinks) if (Item == D.Item) return D; return Drinks[0]; }
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromZX(Up, Forward).ToQuat(); } // точно по оси бутылки
    static float Ease(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
    static constexpr float SitHeight = 48; // сиденье лавки, см
    static constexpr float RiseTime = 1.7f;
}

// ---------------------------------------------------------------- Кадр

bool UObolonSwayModifier::ModifyCamera(float, FMinimalViewInfo& View)
{
    if (FMath::Abs(Amount) < .01f) return false;
    const double T = GetWorld()->GetTimeSeconds();
    // Только вокруг оси взгляда: точка под прицелом с места не сходит.
    View.Rotation.Roll += Amount * (.72 * FMath::Sin(T * .93) + .28 * FMath::Sin(T * 2.17 + 1.3));
    View.FOV *= 1 + .006 * Amount * FMath::Sin(T * .61 + .7);
    return false;
}

// ---------------------------------------------------------------- Сколько выпито

UObolonDrunkComponent::UObolonDrunkComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // только пока есть от чего
}

UObolonDrunkComponent* UObolonDrunkComponent::Of(const AActor* Actor)
{
    const AObolonCharacter* C = Cast<AObolonCharacter>(Actor);
    return C ? C->Drunk.Get() : nullptr;
}

AObolonCharacter* UObolonDrunkComponent::Who() const { return Cast<AObolonCharacter>(GetOwner()); }
APlayerController* UObolonDrunkComponent::Player() const { return Who() ? Cast<APlayerController>(Who()->GetController()) : nullptr; }

void UObolonDrunkComponent::BeginPlay()
{
    Super::BeginPlay();
    if (Who()) Who()->Effects->OnChanged.AddDynamic(this, &UObolonDrunkComponent::Changed);
}

void UObolonDrunkComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    // Кадр и тушь общие для всей игры: новый герой не должен получить их пьяными.
    if (Camera) Camera->Amount = 0;
    if (Wave > 0 || Double > 0) if (AObolonCity* City = AObolonCity::Get(this)) City->SetWave(0, 0);
    Super::EndPlay(Reason);
}

float UObolonDrunkComponent::GetLevel() const { return Who() ? Who()->Effects->GetStrength(ObolonEffect::Drunk) : 0; }
int32 UObolonDrunkComponent::GetShown() const { return Who() && Who()->Effects->Has(ObolonEffect::Rush) ? 0 : GetStage(); }

int32 UObolonDrunkComponent::StageOf(float Level) const
{
    if (Level <= 0) return 0;
    for (int32 I = 0; I + 1 < Stages.Num(); ++I) if (Level <= Stages[I].Upto) return I + 1;
    return Stages.Num();
}

FText UObolonDrunkComponent::NameOf(int32 Stage) const { return FText::FromString(Stages.IsValidIndex(Stage - 1) ? Stages[Stage - 1].Name : FString()); }

void UObolonDrunkComponent::SetLevel(float To)
{
    To = FMath::Max(0.f, To);
    Who()->Effects->SetStrength(ObolonEffect::Drunk, To, FMath::Max(1, StageOf(To)));
}

void UObolonDrunkComponent::Drink(float Bottles)
{
    if (!Who() || Who()->Stats->IsDead()) return;
    SetLevel(GetLevel() + Bottles);
    Since = 0;
}

void UObolonDrunkComponent::Rush() { if (Who()) Who()->Effects->Add(ObolonEffect::Rush); }

void UObolonDrunkComponent::Sleep()
{
    if (!Who()) return;
    Who()->Effects->Remove(ObolonEffect::Rush);
    SetLevel(0);
    bRushed = false;
    Told = 0;
}

bool UObolonDrunkComponent::IsFight() const
{
    const auto* Stealth = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    return Stealth && Stealth->IsFight(GetOwner()->GetActorLocation(), FightRange * 100);
}

void UObolonDrunkComponent::Changed() { if (Who() && Who()->IsPlayerControlled() && (GetLevel() > 0 || Who()->Effects->Has(ObolonEffect::Rush) || Wave > 0 || Gait > 0)) SetComponentTickEnabled(true); }

void UObolonDrunkComponent::Say(const FString& Text) const { if (AObolonPlayer* P = AObolonPlayer::Get(this); P && !Text.IsEmpty()) P->Say(FText::FromString(Text)); }

void UObolonDrunkComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* P = Who();
    if (!P || !P->IsPlayerControlled()) { if (!IsOut()) SetComponentTickEnabled(false); return; }
    if (P->Stats->IsDead())
    {
        // Убит, пока лежал: контроллер достанется новому герою, и тот должен ходить.
        if (bHeld) Player()->SetIgnoreMoveInput(false);
        bHeld = false;
        Out = EOut::None;
        Seated = 0;
        return;
    }
    const bool bRush = P->Effects->Has(ObolonEffect::Rush);
    if (bRushed && !bRush && GetLevel() > 0) { Told = GetStage(); Say(TEXT("«Ривок» кончился: всё выпитое вернулось")); }
    bRushed = bRush;
    // Под «Ривком» кровь не чистится: он только прячет.
    if (!bRush && !IsOut() && GetLevel() > 0 && (Since += Dt) >= .5f)
    {
        SetLevel(GetLevel() - Since / FMath::Max(1.f, BottleSeconds));
        Since = 0;
    }
    const int32 Now = GetShown();
    if (Now > Told && Now < Stages.Num() && !IsOut()) Say(Stages[Now - 1].Says);
    if (!bRush) Told = Now;
    if (Out != EOut::None) TickOut(Dt);
    else if (Stages.Num() && Now >= Stages.Num()) Faint();
    Show(Dt);
}

// ---------------------------------------------------------------- Что видно

void UObolonDrunkComponent::Show(float Dt)
{
    AObolonCharacter* P = Who();
    const FObolonDrunkStage* Row = GetRow();
    auto To = [Dt](float& Value, float Want) { Value = FMath::FInterpTo(Value, Want, Dt, 1.1f); if (FMath::Abs(Value - Want) < .004f) Value = Want; };
    const float WasWave = Wave, WasDouble = Double;
    To(Wave, Row ? Row->Wave : 0);
    To(Double, Row ? Row->Double : 0);
    To(Sway, Row ? Row->Sway : 0);
    To(Drift, Row ? Row->Drift : 0);
    To(Gait, Row ? Row->Gait : 0);
    if (Wave != WasWave || Double != WasDouble) if (AObolonCity* City = AObolonCity::Get(this)) City->SetWave(Wave, Double);
    const APlayerController* PC = Player();
    if (PC && PC->PlayerCameraManager && (!Camera || Camera->IsDisabled() || !PC->PlayerCameraManager->FindCameraModifierByClass(UObolonSwayModifier::StaticClass()))) Camera = Cast<UObolonSwayModifier>(PC->PlayerCameraManager->AddNewCameraModifier(UObolonSwayModifier::StaticClass()));
    if (Camera) Camera->Amount = Sway * UObolonVideo::Get().Sway / 100.f;

    // Спотыкается только на бегу.
    if (Trip > 0) Trip = FMath::Max(0.f, Trip - Dt);
    else if (Row && Row->Trip > 0 && P->IsSprinting() && P->GetCharacterMovement()->IsMovingOnGround() && (TripIn -= Dt) <= 0)
    {
        Trip = .85f;
        TripIn = Row->Trip * FMath::FRandRange(.7f, 1.3f);
        ObolonNoise::Make(P, P->GetFeet(), 60, TEXT("Step"));
        ObolonState::Play(P, TEXT("StepDebris1"), .6f);
    }
    // Икает: со второй стадии, и это слышно рядом.
    if (GetShown() >= 2 && !IsOut() && !P->Medicine->IsBusy() && (Hiccup -= Dt) <= 0)
    {
        Hiccup = FMath::FRandRange(11.f, 26.f);
        ObolonState::Play(P, TEXT("Hiccup"), .55f);
        ObolonNoise::Make(P, P->GetPawnViewLocation(), 22, TEXT("Hiccup"));
    }
    if (Out == EOut::None && Seated <= 0 && GetLevel() <= 0 && !P->Effects->Has(ObolonEffect::Rush) && Wave <= 0 && Double <= 0 && Sway <= 0 && Drift <= 0 && Gait <= 0 && Trip <= 0) SetComponentTickEnabled(false);
}

float UObolonDrunkComponent::GetDrift() const
{
    if (Drift <= 0) return 0;
    const double T = GetWorld()->GetTimeSeconds();
    return Drift * float(.75 * FMath::Sin(T * .83) + .25 * FMath::Sin(T * 2.05 + .6));
}

float UObolonDrunkComponent::GetWander() const
{
    const FObolonDrunkStage* Row = GetRow();
    return Row && Row->Wander > 0 ? 1 + Row->Wander * .5f * (1 + FMath::Sin(float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 1000.)) * 1.7f)) : 1;
}

float UObolonDrunkComponent::GetMoveScale() const { return Trip > .15f ? .45f : 1; }

// ---------------------------------------------------------------- Тело

void UObolonDrunkComponent::Pose(FObolonRiderPose& P, float Yaw)
{
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    const double T = GetWorld()->GetTimeSeconds();
    if (Gait > .01f)
    {
        // Таз ходит кругом, корпус отстаёт от него, голова держится прямее корпуса.
        const float Side = float(FMath::Sin(T * 1.27) + .4 * FMath::Sin(T * 2.6 + .8)), Fore = float(FMath::Sin(T * 1.02 + 1.9));
        P.Hips += Way.RotateVector(FVector(.45 * Fore, .75 * Side, -.12 * FMath::Abs(Side)) * Gait);
        P.Body.Roll += Gait * .8f * Side;
        P.Body.Pitch += Gait * .55f * Fore;
        P.Head.Roll += Gait * .9f * float(FMath::Sin(T * 1.27 - .7));
        P.Head.Pitch -= Gait * .6f;
        P.Blink = FMath::Max(P.Blink, FMath::Min(.5f, Gait * .07f));
    }
    if (Trip > 0)
    {
        // Нога зацепилась: корпус летит вперёд, руки выбрасывает перед собой, дальше догоняет себя шагами.
        const float A = FMath::Sin(PI * FMath::Clamp(1 - Trip / .85f, 0.f, 1.f));
        P.Body.Pitch -= 24 * A;
        P.Hips += Way.RotateVector(FVector(6, 0, -9) * A);
        for (int32 S = 0; S < 2; ++S) P.Hand(S) += Way.RotateVector(FVector(17, S ? 9 : -9, 7) * A);
    }
    if (Seated > .01f)
    {
        const FVector Ground = Bed.At;
        ObolonRider::Rest(P, ObolonRider::ERest::Sit, Ground, ObolonTipsy::SitHeight, Bed.Yaw, SeatTime, Seated);
        P.Head.Pitch -= 16 * FMath::Clamp(1.4f - SeatTime * .5f, 0.f, 1.f) * Seated; // голова ещё висит
        P.Blink = FMath::Max(P.Blink, FMath::Clamp(1.6f - SeatTime * .7f, 0.f, 1.f) * Seated);
    }
}

bool UObolonDrunkComponent::PoseDown(FObolonRiderPose& P) const
{
    if (Out != EOut::Rises) return false;
    const FVector Middle = GetOwner()->GetActorLocation(), Ground = Who()->GetFeet();
    const float Up = FMath::SmoothStep(.2f, 1.6f, Clock);
    P = ObolonRider::Tumble(Middle, Ground, DownYaw, Clock, (bProne ? 1.f : -1.f) * (1 - Up), 1, Up, 0);
    return true;
}

void UObolonDrunkComponent::PoseDrink(FObolonRiderPose& P, float Yaw, FName Item, float Time, float Seconds, float W, float Dt)
{
    using namespace ObolonTipsy;
    const AObolonCharacter* Man = Who();
    const UObolonRiderFigure* F = Man ? Man->GetFigure() : nullptr;
    if (!F || W <= 0) { Holding = NAME_None; return; }
    const FDrink& D = DrinkOf(Item);
    const FQuat Course = FRotator(0, Yaw, 0).Quaternion();
    if (FTransform M; Dt > 0 && F->FindBodyPoint(TEXT("head"), Lips, M))
    {
        const FVector Now = Course.UnrotateVector(M.GetLocation() - F->GetPose().Hips);
        LipsAt = LipsAt.IsZero() ? Now : FMath::Lerp(LipsAt, Now, FMath::Min(1., Dt * 25.));
    }
    const FVector Mouth = LipsAt.IsZero() ? FVector(11, 1.5, 63) : LipsAt;
    // Достал с пояса, открыл перед собой, поднёс, пьёт глотками, опустил.
    const float Pull = .35f, Open = .85f, Up = 1.35f, End = FMath::Max(Up + .6f, Seconds - .35f);
    if (Holding.IsNone() && Time > 0 && Time < Seconds) { bOpened = false; Gulps = 0; }
    Holding = Time > .22f ? Item : NAME_None;
    if (Dt > 0 && Time > 0 && !bOpened && Time >= Open)
    {
        bOpened = true;
        ObolonState::Play(Man, D.Open, .6f);
        if (D.Then) ObolonState::Play(Man, D.Then, .45f);
    }
    const float Lift = Ease(Open + .12f, Up, Time) * (1 - Ease(End, Seconds, Time));
    // Глоток раз в две трети секунды: горлышко чуть выше и сразу назад.
    const float Beat = (Time - Up - .1f) / .66f;
    if (Dt > 0 && Beat > Gulps && Time < End - .15f) { ++Gulps; ObolonState::Play(Man, TEXT("Gulp"), .5f); }
    const float Swallow = Beat > 0 && Time < End ? FMath::Square(FMath::Sin(PI * FMath::Frac(Beat))) : 0;
    Tilt = Ease(Up - .15f, Up + .8f, Time) * (1 - Ease(End - .1f, Seconds, Time));

    struct FKey { FVector At; FQuat Turn; float Grip; };
    auto Mix = [](const FKey& A, const FKey& B, float K) { return FKey{FMath::Lerp(A.At, B.At, double(K)), FQuat::Slerp(A.Turn, B.Turn, K), FMath::Lerp(A.Grip, B.Grip, K)}; };
    const FKey Belt{FVector(4, 21, 2), Frame(FVector(.9, -.1, -.3), FVector(.3, 0, .95)), .5f};
    const FKey Here{FVector(27, 5, 20), Frame(FVector(.45, -.88, 0), FVector(.1, .1, .99)), .55f};
    // Ось бутылки от донышка к горлышку: сначала почти стоит, потом донышко уходит вверх.
    const FVector Axis = FMath::Lerp(FVector(-.74, -.1, .66), FVector(-.93, -.12, -.3 - .1 * Swallow), double(Tilt)).GetSafeNormal();
    FKey Lip;
    Lip.Turn = Frame(FVector(-.12, -.97, .1), Axis);
    Lip.At = Mouth + FVector(1.2, 0, -.4) - Axis * (D.Neck - D.Hold);
    Lip.Grip = .55f;
    const FKey Right = Mix(Mix(Belt, Here, Ease(.15f, Pull + .2f, Time)), Lip, Lift);
    // Левая снимает крышку и опускается.
    const FKey Cap{Here.At + Here.Turn.RotateVector(FVector(0, 0, D.Neck - D.Hold)) + FVector(1, -4, 2 + 5 * Ease(Open - .05f, Open + .15f, Time)), Frame(FVector(.2, .85, -.45), FVector(.75, .15, .6)), .75f};
    const float Helps = Ease(.2f, Open - .15f, Time) * (1 - Ease(Open + .1f, Open + .5f, Time));
    ObolonRider::Take(P, 1, P.Hips + Course.RotateVector(Right.At), Course * Right.Turn, Right.Grip, FMath::SmoothStep(0.f, 1.f, W));
    if (Helps > 0) ObolonRider::Take(P, 0, P.Hips + Course.RotateVector(Cap.At), Course * Cap.Turn, Cap.Grip, Helps * W);
    P.Head.Pitch += (17 * Tilt + 3 * Swallow) * W - 9 * W * Helps;
    P.Head.Yaw = FMath::Lerp(P.Head.Yaw, P.Head.Yaw + FMath::FindDeltaAngleDegrees(float(P.Head.Yaw), Yaw), Lift * W);
}

void UObolonDrunkComponent::Place()
{
    using namespace ObolonTipsy;
    const AObolonCharacter* P = Who();
    const UObolonRiderFigure* F = P ? P->GetFigure() : nullptr;
    const bool bShow = F && F->IsShown() && !Holding.IsNone() && P->Medicine->GetWeight() > .3f;
    if (P && P->Medicine->GetWeight() <= 0) Holding = NAME_None;
    if (!bShow) { if (Bottle && Bottle->IsVisible()) Bottle->SetVisibility(false); return; }
    const FDrink& D = DrinkOf(Holding);
    if (!Bottle)
    {
        Bottle = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("DrinkInHand"), RF_Transient);
        Bottle->SetupAttachment(F->GetBody());
        Bottle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bottle->SetCanEverAffectNavigation(false);
        Bottle->RegisterComponent();
    }
    if (Bottle->GetAttachParent() != F->GetBody()) Bottle->AttachToComponent(F->GetBody(), FAttachmentTransformRules::KeepWorldTransform);
    const FString Path = FString::Printf(TEXT("/Game/Obolon/Interiors/Decorations/%s.%s"), D.Model, D.Model);
    if (!Bottle->GetStaticMesh() || Bottle->GetStaticMesh()->GetName() != D.Model) Bottle->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
    const FTransform Palm = F->GetPalm(1);
    Bottle->SetWorldLocationAndRotation(Palm.GetLocation() - Palm.GetRotation().RotateVector(FVector(0, 0, D.Hold)), Palm.GetRotation());
    if (!Bottle->IsVisible()) Bottle->SetVisibility(true);
    FTransform Mouth;
    LipsGap = Tilt > .8f && Bottle->GetStaticMesh() && F->FindBodyPoint(TEXT("head"), Lips, Mouth) ? float(FVector::Dist(Bottle->GetComponentTransform().TransformPosition(FVector(0, 0, D.Neck)), Mouth.GetLocation())) : -1;
}

// ---------------------------------------------------------------- Верхом

void UObolonDrunkComponent::Drive(FObolonMountInput& Input, AActor* Ride, float Dt)
{
    AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Ride);
    const int32 Now = GetShown();
    if (!Horse)
    {
        // Самокат виляет, пока едет: чаще, чем ведёт пешего, поэтому в сторону не увозит.
        const double T = GetWorld()->GetTimeSeconds();
        const IObolonMountable* M = Cast<IObolonMountable>(Ride);
        if (Drift > 0 && M && FMath::Abs(M->GetMountSpeed()) > 60) Input.Steer = FMath::Clamp(Input.Steer + Drift * 1.5f * float(.8 * FMath::Sin(T * 2.3) + .2 * FMath::Sin(T * 5.1)), -1.f, 1.f);
        return;
    }
    UObolonHorseMind* Mind = Horse->GetMind();
    if (Now < 2 || IsOut())
    {
        if (Mind->IsCarrying()) Mind->Halt();
        PostAt = 0;
        return;
    }
    // Лошадь сама знает дорогу. Всадник только сидит: повод и пятки она не слушает.
    if (!Mind->IsCarrying())
    {
        const double Time = GetWorld()->GetTimeSeconds();
        if (PostAt <= 0) { Say(FString::Printf(TEXT("%s сама везёт вас к коновязи"), *Mind->GetName().ToString())); PostAt = Time; }
        if (Time < PostAt) { Input = FObolonMountInput(); return; }
        PostAt = Time + 6;
        const FVector2D Me(Horse->GetActorLocation());
        const FObolonPlace* Post = nullptr;
        double Least = 1e12;
        if (const UObolonGuide* Guide = UObolonGuide::Get(this))
            for (const FObolonPlace& Place : Guide->GetPlaces())
                if (const double Off = FVector2D::DistSquared(Place.At * 100, Me); Place.Kind == EObolonPlace::Hitch && Off < Least) { Least = Off; Post = &Place; }
        if (!Post) return; // коновязей на карте нет: правит как умеет
        if (Least > FMath::Square(PostRange * 100)) Mind->Carry(Post->At * 100);
    }
    Input = FObolonMountInput();
}

// ---------------------------------------------------------------- Отключка

const TArray<UObolonDrunkComponent::FBench>& UObolonDrunkComponent::Benches()
{
    static TArray<FBench> List;
    static bool bRead = false;
    if (bRead) return List;
    bRead = true;
    TArray<FString> Rows;
    const FString File = FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/Benches.txt");
    if (!FFileHelper::LoadFileToStringArray(Rows, *File)) UE_LOG(LogTemp, Error, TEXT("%s: benches are not read"), *File);
    for (const FString& Row : Rows)
    {
        TArray<FString> V;
        if (Row.ParseIntoArrayWS(V) < 4) continue;
        List.Add({FVector(FCString::Atod(*V[0]), FCString::Atod(*V[1]), FCString::Atod(*V[2])) * 100, FCString::Atof(*V[3])});
    }
    return List;
}

const UObolonDrunkComponent::FBench* UObolonDrunkComponent::FindBench(const FVector& Near) const
{
    const FBench* Best = nullptr;
    double Least = 1e18;
    for (const FBench& B : Benches()) if (const double D = FVector::DistSquared2D(B.At, Near); D < Least) { Least = D; Best = &B; }
    return Best;
}

/** Руки, ноги и кнопки: всё, что держало героя, отпускает его. */
void UObolonDrunkComponent::Hold(bool bOn)
{
    if (bHeld == bOn) return;
    bHeld = bOn;
    AObolonCharacter* P = Who();
    if (APlayerController* PC = Player()) PC->SetIgnoreMoveInput(bOn);
    P->Interaction->SetBlocked(bOn, EObolonInteractionCancel::PlayerState);
    P->Arsenal->SetBlocked(TEXT("Drunk"), bOn);
}

void UObolonDrunkComponent::Faint()
{
    AObolonCharacter* P = Who();
    if (IsOut() || !P || P->Stats->IsDead() || P->Mantle->IsActive()) return;
    if (AObolonPlayer* Me = Cast<AObolonPlayer>(P->GetController())) Me->ClosePanel();
    if (!P->Mount->IsOnFoot()) P->Mount->Abort();
    StoodAt = P->GetFeet();
    const bool bFight = IsFight();
    Drop();
    Clock = 0;
    Out = bFight ? EOut::Lies : EOut::Falls;
    if (bFight) return;
    if (const APlayerController* PC = Player(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0, 1, 1.5f, FLinearColor::Black, false, true);
}

void UObolonDrunkComponent::Abort()
{
    AObolonCharacter* P = Who();
    if (!IsOut() || !P) return;
    P->Recollect(0);
    P->ShowBody();
    P->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    if (const APlayerController* PC = Player(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
    Hold(false);
    Out = EOut::None;
    Seated = 0;
}

void UObolonDrunkComponent::Drop()
{
    AObolonCharacter* P = Who();
    const FVector Speed = P->GetVelocity();
    P->ReleaseKeys();
    P->StopLean();
    P->Medicine->Cancel();
    P->Arsenal->SetTrigger(false);
    P->Arsenal->SetAim(false);
    P->Arsenal->CancelReload();
    P->Smoking->DropCigarette();
    Hold(true);
    // Ноги подкосились: оседает вперёд, а не летит.
    P->GoLimp(Speed * .5 + P->GetActorForwardVector() * 45, P->GetActorRightVector() * .9);
    UCharacterMovementComponent* M = P->GetCharacterMovement();
    M->StopMovementImmediately();
    M->DisableMovement();
    P->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); // пулю ловит само тело
}

// Тело улеглось: капсула встаёт рядом, откуда можно идти, дальше поза поднимает героя с земли.
void UObolonDrunkComponent::GetUp()
{
    AObolonCharacter* P = Who();
    UCapsuleComponent* Body = P->GetCapsuleComponent();
    const FObolonRiderBody& Fall = P->GetFigure()->GetFall();
    const float Half = Body->GetScaledCapsuleHalfHeight();
    const FVector Lies = Fall.IsActive() ? Fall.GetPelvis() : P->GetActorLocation();
    bProne = !Fall.IsActive() || Fall.IsProne();
    DownYaw = Fall.IsActive() ? Fall.GetYaw() : P->GetActorRotation().Yaw;
    FVector Feet = StoodAt;
    FCollisionQueryParams Q(TEXT("ObolonDrunk"), false, P);
    if (FHitResult Hit; GetWorld()->LineTraceSingleByChannel(Hit, Lies + FVector(0, 0, 40), Lies - FVector(0, 0, 160), ECC_Pawn, Q) && Hit.ImpactNormal.Z > .7
        && !GetWorld()->OverlapBlockingTestByChannel(Hit.ImpactPoint + FVector(0, 0, Half + 4), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Body->GetScaledCapsuleRadius(), Half), Q)) Feet = Hit.ImpactPoint;
    P->SetActorLocationAndRotation(Feet + FVector(0, 0, Half + 3), FRotator(0, DownYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    P->Recollect(.7f);
    Out = EOut::Rises;
    Clock = 0;
}

void UObolonDrunkComponent::Morning()
{
    AObolonCharacter* P = Who();
    AObolonCity* City = AObolonCity::Get(this);
    AObolonPlayer* Me = Cast<AObolonPlayer>(P->GetController());
    // Талоны, и только они: оружие, ключи и вещи задания на месте.
    static const FName Money(TEXT("Coupon"));
    const int32 Had = Me ? Me->Inventory->Has(Money) : 0;
    Lost = FMath::FloorToInt(Had * MostLost * FMath::FRandRange(.55f, 1.f));
    if (Lost > 0) Me->Inventory->Remove(Money, Lost);
    Sleep();
    P->Effects->Remove(ObolonEffect::Bleeding);
    P->Effects->Remove(ObolonEffect::HeavyBleeding);
    P->Stats->Recover(P->Stats->MaxStamina);
    const FVector Where = P->GetActorLocation();
    P->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    P->Recollect(0);
    P->ShowBody();
    P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    const FBench* B = FindBench(Where);
    if (City)
    {
        float Hours = FMath::Fmod(WakeHour - City->GetHours() + 24, 24.f);
        if (Hours < 3) Hours += 24; // напился под утро — проспал сутки
        City->AddHours(Hours);
    }
    if (B && City)
    {
        Bed = *B;
        const FVector Front = Bed.At + FRotator(0, Bed.Yaw, 0).RotateVector(FVector(62, 0, 0));
        City->PlaceAt(P, Front, FRotator(-9, Bed.Yaw + 152, 0)); // кадр спереди и чуть сбоку: видно, где проснулся
        Seated = 1;
        SeatTime = 0;
    }
    Out = EOut::Dark;
    Clock = 0;
}

void UObolonDrunkComponent::TickOut(float Dt)
{
    AObolonCharacter* P = Who();
    Clock += Dt;
    const FObolonRiderBody* Fall = P->GetFigure() ? &P->GetFigure()->GetFall() : nullptr;
    if ((Out == EOut::Falls || Out == EOut::Lies) && Fall && Fall->IsActive()) P->SetActorLocation(Fall->GetPelvis() + FVector(0, 0, 20), false, nullptr, ETeleportType::TeleportPhysics);
    switch (Out)
    {
    case EOut::Falls:
        if (Clock > 2.1f) Morning();
        break;
    case EOut::Dark:
    {
        // Темно, пока соседние дома не встали на места.
        const AObolonCity* City = AObolonCity::Get(this);
        if (Clock < 1.1f || (City && City->IsHolding() && Clock < 25)) break;
        if (Seated > 0) P->SetActorRotation(FRotator(0, Bed.Yaw, 0));
        if (const APlayerController* PC = Player(); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1, 0, 1.8f, FLinearColor::Black, false, false);
        ObolonState::Play(P, TEXT("Hiccup"), .4f);
        Say(Lost > 0 ? FString::Printf(TEXT("Утро. Голова гудит, вчерашнего не вспомнить. Пропало талонов: %d"), Lost) : FString(TEXT("Утро. Голова гудит, вчерашнего не вспомнить. Карманы целы")));
        Out = EOut::Wakes;
        Clock = SeatTime = 0;
        break;
    }
    case EOut::Wakes:
        SeatTime += Dt;
        if (Clock < 3.2f) break;
        Seated = FMath::Max(0.f, Seated - Dt * .8f);
        if (Seated > 0) break;
        Hold(false);
        Out = EOut::None;
        break;
    case EOut::Lies:
        if (Clock < FallSeconds && Fall && Fall->IsActive()) break;
        GetUp();
        break;
    case EOut::Rises:
        if (Clock < ObolonTipsy::RiseTime) break;
        Out = EOut::None;
        // Упал — и немного протрезвел: сразу снова не валится.
        if (Stages.Num() > 1) SetLevel(FMath::Min(GetLevel(), Stages[Stages.Num() - 2].Upto - .05f));
        P->ShowBody();
        P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Hold(false);
        break;
    default: break;
    }
}
