// Характер лошади: доверие, ласка, корм, свист, испуг. Docs/Architecture/HorseTrust.md. Проверка: Tools\MeasureJump.ps1 -City -Only Card
#include "ObolonHorseMind.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGuide.h"
#include "ObolonHorse.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonRider.h"
#include "ObolonSky.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "AnimationRuntime.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "ObolonHorseMind"

namespace ObolonMind
{
    // Исходная поза, оси лошади: вперёд, вправо, вверх от земли, см. Измерено по SK_Horse.
    static const FVector Lips(155, 0, 149), NeckRoot(74, 0, 152);
    // Герой гладит на высоте своей груди и подбородка, какой бы рослой ни была лошадь: от PatTop до PatLow над землёй. Стоит у её плеча, вполоборота к голове.
    constexpr float PatTop = 160, PatLow = 140, PatStand = 47, PatFace = 30;
    /** Середина шеи сбоку на этой высоте исходной позы: вперёд, вправо, вверх. */
    FVector NeckAt(double Z)
    {
        static const FVector2D Wide[] = {{128, 26.7}, {140, 21}, {148, 20}, {160, 17.6}, {172, 15.1}, {180, 14}};
        int32 I = 1;
        while (I < UE_ARRAY_COUNT(Wide) - 1 && Z > Wide[I].X) ++I;
        return FVector(78 + (Z - 144) * .52, FMath::Lerp(Wide[I - 1].Y, Wide[I].Y, FMath::Clamp((Z - Wide[I - 1].X) / (Wide[I].X - Wide[I - 1].X), 0., 1.)), Z);
    }
    constexpr float PatStroke = 1.15f, PatTime = 3.2f, EatTime = 2.7f, PalmUp = 116, PalmOut = 45;
    static const FName HeadBone(TEXT("Head"));
    float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
}

UObolonHorseMind::UObolonHorseMind()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

AObolonHorseCharacter* UObolonHorseMind::Horse() const { return Cast<AObolonHorseCharacter>(GetOwner()); }

void UObolonHorseMind::BeginPlay()
{
    Super::BeginPlay();
    bFree = !AObolonCity::IsStaged();
    if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) Ear = All->OnNoise.AddUObject(this, &UObolonHorseMind::Heard);
    if (Name.IsEmpty()) Name = FText::FromString(NameFor(GetOwner()->GetFName()));
    if (Breed.IsEmpty()) Breed = FText::FromString(BreedFor(Horse()->GetSize()));
    Plan(FMath::FRandRange(float(RoamPause.X), float(RoamPause.Y)));
}

void UObolonHorseMind::EndPlay(const EEndPlayReason::Type Reason)
{
    StopCare();
    if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) All->OnNoise.Remove(Ear);
    Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- Имя и доверие

FString UObolonHorseMind::NameFor(FName Id)
{
    const auto& All = GetDefault<UObolonHorseMind>()->Names;
    return All.Num() ? All[FCrc::StrCrc32(*Id.ToString()) % uint32(All.Num())] : FString(TEXT("Лошадь"));
}

FString UObolonHorseMind::BreedFor(float Size)
{
    const auto& All = GetDefault<UObolonHorseMind>()->Breeds;
    const int32 I = Size < .97f ? 0 : Size > 1.03f ? 2 : 1;
    return All.IsValidIndex(I) ? All[I] : FString();
}

void UObolonHorseMind::Setup(const FObolonCellObject& Object)
{
    const FString N = Object.Param(TEXT("Name")), B = Object.Param(TEXT("Breed"));
    Name = FText::FromString(N.IsEmpty() ? NameFor(Object.ObjectId) : N);
    Breed = FText::FromString(B.IsEmpty() ? BreedFor(float(Object.Number(TEXT("Size"), 1))) : B);
}

void UObolonHorseMind::Save(FObolonMountSaveState& Own) const
{
    Own.Trust = Trust;
    Own.PatDay = PatDay;
    Own.FedDay = FedDay;
}

void UObolonHorseMind::Load(const FObolonMountSaveState& Own)
{
    StopCare();
    Halt();
    Trust = FMath::Clamp(Own.Trust, 0, MaxTrust);
    PatDay = Own.PatDay;
    FedDay = Own.FedDay;
}

void UObolonHorseMind::SetTrust(int32 To)
{
    To = FMath::Clamp(To, 0, MaxTrust);
    if (To == Trust) return;
    Trust = To;
    Horse()->GetSeat()->Touch();
}

int32 UObolonHorseMind::Today() const
{
    const AObolonCity* City = AObolonCity::Get(this);
    return City && City->GetSky() ? City->GetSky()->GetState().Days : 0;
}

void UObolonHorseMind::Warm(int32& LastDay)
{
    if (LastDay == Today()) return;
    LastDay = Today();
    const int32 Was = Trust;
    SetTrust(Trust + 1);
    Horse()->GetSeat()->Touch();
    if (Trust == Was) return;
    static const TCHAR* Now[] = {TEXT(""), TEXT("{0} привыкает к вам: больше не уйдёт"), TEXT("{0} доверяет вам: придёт на свист"), TEXT("{0} верит вам во всём: стрельба больше не испугает")};
    if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Say(FText::Format(FText::FromString(Now[Trust]), Name));
}

// ---------------------------------------------------------------- Панель

FName UObolonHorseMind::FindFood(const UObolonInventory* Bag)
{
    for (const FName& F : GetDefault<UObolonHorseMind>()->Foods) if (Bag && Bag->Has(F) > 0) return F;
    return NAME_None;
}

void UObolonHorseMind::FillCard(const AObolonCharacter* Who, FObolonCard& Card) const
{
    static const TCHAR* How[] = {TEXT("Не знает вас"), TEXT("Привыкла к вам"), TEXT("Доверяет вам"), TEXT("Предана вам")};
    const AObolonHorseCharacter* H = Horse();
    const auto* Mounts = UObolonMountSubsystem::Get(this);
    const FObolonHorseCoat* Coat = Mounts ? Mounts->FindCoat(H->GetCoat()) : nullptr;
    Card.Name = Name;
    Card.About = FText::FromString(Breed.ToString() + (Coat && !Coat->Title.IsEmpty() ? TEXT(", ") + Coat->Title.ToString() : FString()));
    Card.State = FText::FromString(FString(How[Trust]) + (FedDay == Today() ? TEXT(", сыта") : TEXT("")));
    Card.Pips = Trust;
    Card.PipsMax = MaxTrust;
    const FText Busy = H->GetSeat()->GetRider() ? LOCTEXT("Ridden", "Под всадником") : H->IsMountDown() ? LOCTEXT("Down", "Лошадь упала") : IsBusy() || H->GetSeat()->IsLed(true) ? LOCTEXT("Busy", "Подождите") : FText();
    Card.Add(TEXT("Pat"), EObolonInteractionType::Custom, LOCTEXT("Pat", "Погладить"), Busy);
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    const FName F = P && Who ? FindFood(P->Inventory) : NAME_None;
    const FObolonItemDefinition* D = F.IsNone() ? nullptr : UObolonInventory::Define(F);
    Card.Add(TEXT("Feed"), EObolonInteractionType::Pickup, D ? FText::Format(LOCTEXT("Feed", "Покормить: {0} ({1})"), D->DisplayName, P->Inventory->Has(F)) : LOCTEXT("Feed0", "Покормить"),
        F.IsNone() ? LOCTEXT("NoFood", "Нужны яблоко, морковь или хлеб") : Busy);
}

bool UObolonHorseMind::Pick(AObolonCharacter* Who, FName Id)
{
    if (Id == TEXT("Pat")) return StartCare(Who, EObolonHorseCare::Pat);
    if (Id != TEXT("Feed")) return false;
    const AObolonPlayer* P = AObolonPlayer::Get(this);
    return StartCare(Who, EObolonHorseCare::Feed, P ? FindFood(P->Inventory) : NAME_None);
}

// ---------------------------------------------------------------- Ласка и корм

FVector UObolonHorseMind::OnBody(FName Bone, const FVector& Rest) const
{
    const AObolonHorseCharacter* H = Horse();
    const USkeletalMeshComponent* Mesh = H->GetMesh();
    const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
    const int32 I = Asset ? Asset->GetRefSkeleton().FindBoneIndex(Bone) : INDEX_NONE;
    if (I == INDEX_NONE) return H->GetSeat()->GetGround() + H->GetActorRotation().RotateVector(Rest * H->GetSize());
    // В файле лошадь смотрит в минус X.
    const FVector Local = FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset->GetRefSkeleton(), I).InverseTransformPosition(FVector(-Rest.X, -Rest.Y, Rest.Z));
    return Mesh->GetSocketTransform(Bone).TransformPosition(Local);
}

FVector UObolonHorseMind::GetMuzzle() const { return OnBody(ObolonMind::HeadBone, ObolonMind::Lips); }

// Пока за лошадью ухаживают или она идёт сама, поза считается, даже если её никто не видит.
void UObolonHorseMind::Watch(bool bOn)
{
    AObolonHorseCharacter* H = Horse();
    if (!H->GetSeat()->GetRider()) H->GetMesh()->VisibilityBasedAnimTickOption = bOn ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    if (bOn) SetComponentTickEnabled(true);
}

bool UObolonHorseMind::FindFront(const AObolonCharacter* Who, FVector& Out, float& Yaw) const
{
    const AObolonHorseCharacter* H = Horse();
    const float S = H->GetSize(), Radius = Who->GetCapsuleComponent()->GetScaledCapsuleRadius(), Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Ground = H->GetSeat()->GetGround();
    const FRotator Course(0, H->GetActorRotation().Yaw, 0);
    const FVector Root = Ground + Course.RotateVector(FVector(ObolonMind::NeckRoot.X, 0, 0) * S);
    const FVector Mine = Course.UnrotateVector(Who->GetFeet() - Root);
    const float Now = FMath::Clamp(FMath::RadiansToDegrees(float(FMath::Atan2(Mine.Y, Mine.X))), -58.f, 58.f), Hand = Now < 0 ? -1.f : 1.f;
    // Ладонь ниже морды: шея опускается, и губы оказываются ближе, чем у стоящей.
    const double Long = 76 * S, Down = ObolonMind::NeckRoot.Z * S - ObolonMind::PalmUp - 5, Reach = FMath::Sqrt(FMath::Max(FMath::Square(Long) - FMath::Square(Down), FMath::Square(Long * .6)));
    FCollisionQueryParams Q = H->GetSeat()->Query(TEXT("ObolonFeed"));
    Q.AddIgnoredActor(Who);
    for (const float Turn : {Now, 0.f, 30 * Hand, 58 * Hand, -30 * Hand, -58 * Hand})
    {
        const FVector Dir = Course.RotateVector(FRotator(0, Turn, 0).Vector());
        const FVector At = Root + Dir * (Reach + ObolonMind::PalmOut - 3 * FMath::Clamp((S - .92f) / .08f, 0.f, 1.f)); // к высокой чуть ближе: недостающее добирает рука
        double Z;
        if (!H->GetSeat()->FindFloor(At, 60, 60, Z)) continue;
        if (GetWorld()->OverlapBlockingTestByChannel(FVector(At.X, At.Y, Z + Half + 6), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half - 4), Q)) continue;
        Out = FVector(At.X, At.Y, Z);
        Yaw = (-Dir).Rotation().Yaw;
        return true;
    }
    return false;
}

bool UObolonHorseMind::StartCare(AObolonCharacter* Who, EObolonHorseCare To, FName What)
{
    AObolonHorseCharacter* H = Horse();
    if (!Who || To == EObolonHorseCare::None || IsBusy() || H->GetSeat()->GetRider() || H->IsMountDown() || H->GetSeat()->IsLed(true) || Who->Stats->IsDead() || !Who->Mount->IsOnFoot() || Who->IsActing() || Who->GetCharacterMovement()->IsFalling()) return false;
    if (To == EObolonHorseCare::Feed && What.IsNone()) return false;
    const float S = H->GetSize(), Radius = Who->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector Ground = H->GetSeat()->GetGround();
    const FRotator Course(0, H->GetActorRotation().Yaw, 0);
    auto At = [&](float X, float Y) { return Ground + Course.RotateVector(FVector(X * S, Y, 0)); };
    const FVector Mine = Course.UnrotateVector(Who->GetFeet() - Ground);
    Side = Mine.Y < 0 ? -1 : 1;
    const float Off = 30 * S + Radius + 3, Wide = Off + 30;
    Steps.Reset();
    if (Mine.X < -60 * S && FMath::Abs(Mine.Y) < Wide) Steps.Add(At(-100, Side * Wide)); // обходит круп
    if (To == EObolonHorseCare::Pat)
    {
        // Спереди морда: сначала вбок от неё.
        if (Mine.X > 100 * S && FMath::Abs(Mine.Y) < Wide) Steps.Add(At(112, Side * Wide));
        Steps.Add(At(ObolonMind::PatStand, Side * Off));
        StandYaw = Course.Yaw - (90 - ObolonMind::PatFace) * Side;
    }
    else
    {
        FVector Front;
        if (!FindFront(Who, Front, StandYaw)) { if (AObolonPlayer* P = AObolonPlayer::Get(this)) P->Say(LOCTEXT("NoRoom", "К морде не подойти")); return false; }
        if (Mine.X < 60 * S) Steps.Add(At(84, Side * Wide));
        Steps.Add(Front);
    }
    Who->Interaction->CloseCard();
    Who->Smoking->Interrupt();
    Who->SetCaring(this);
    Hero = Who;
    Care = To;
    Food = What;
    Time = Eaten = -1;
    Walked = Weight = Let = 0;
    Beat = 0;
    Palm = FVector::ZeroVector;
    bHeldMove = Who->WantsMove();
    H->WakeUp();
    Watch(true);
    return true;
}

void UObolonHorseMind::StopCare()
{
    if (Care == EObolonHorseCare::None) return;
    Care = EObolonHorseCare::None;
    Let = Weight;
    if (Hero.IsValid() && Let <= .02f) Hero->SetCaring(nullptr);
    Time = Eaten = -1;
    Weight = 0;
    if (Morsel) Morsel->SetVisibility(false);
    Hush(.25f);
}

void UObolonHorseMind::Hush(float Seconds)
{
    if (Chewing.IsValid()) { if (Seconds > 0) Chewing->FadeOut(Seconds, 0); else Chewing->Stop(); }
    Chewing = nullptr;
}

void UObolonHorseMind::PlayAt(const TCHAR* Sound, const FVector& At, float Volume) const
{
    USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Sound/City/%s.%s"), Sound, Sound), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (AObolonFx* Fx = S ? AObolonFx::Get(this) : nullptr) Fx->Play(S, At, Volume);
}

void UObolonHorseMind::TickHero(AObolonCharacter* Who, float Dt)
{
    AObolonHorseCharacter* H = Horse();
    if (Care == EObolonHorseCare::None) { if ((Let -= 5 * Dt) <= 0) Who->SetCaring(nullptr); return; }
    if (!Who->WantsMove()) bHeldMove = false;
    const UCharacterMovementComponent* M = Who->GetCharacterMovement();
    if ((Who->WantsMove() && !bHeldMove) || Who->WantsFire() || !Who->Mount->IsOnFoot() || Who->Stats->IsDead() || Who->IsActing() || (Who->bIsCrouched && Walked > .4f) || M->IsFalling() || H->GetSeat()->GetRider() || H->IsMountDown()) { StopCare(); return; }
    if (Time < 0)
    {
        // Подходит шагом. Не дошёл за шесть секунд — значит, туда не пройти.
        if ((Walked += Dt) > 6) { StopCare(); return; }
        const bool bLast = Steps.Num() <= 1;
        if (!Steps.Num() || Who->StepTo(Steps[0], bLast ? StandYaw : float((Steps[0] - Who->GetFeet()).Rotation().Yaw), Dt, bLast ? 3 : 24))
        {
            if (Steps.Num()) Steps.RemoveAt(0);
            if (!Steps.Num()) Time = 0;
        }
        return;
    }
    Time += Dt;
    const FQuat Turned = FRotator(0, StandYaw, 0).Quaternion();
    if (Care == EObolonHorseCare::Pat)
    {
        using namespace ObolonMind;
        Weight = Smooth(0, .5f, Time) * (1 - Smooth(PatTime - .65f, PatTime, Time));
        if (Beat < 2 && Time > .4f + Beat * PatStroke) { PlayAt(Beat ? TEXT("S_HorsePat2") : TEXT("S_HorsePat1"), Palm, .7f); ++Beat; }
        if (Beat == 2 && Time > 1.9f) { H->Answer(); ++Beat; }
        if (Time < PatTime) return;
        StopCare();
        Warm(PatDay);
        return;
    }
    // Корм: ладонь впереди, лошадь тянется к ней (Aim), дотянулась — берёт.
    const bool bAte = Eaten >= 0;
    if (!Morsel)
    {
        Morsel = NewObject<UStaticMeshComponent>(GetOwner());
        Morsel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Morsel->SetUsingAbsoluteLocation(true);
        Morsel->SetUsingAbsoluteRotation(true);
        Morsel->SetUsingAbsoluteScale(true);
        Morsel->SetupAttachment(GetOwner()->GetRootComponent());
        Morsel->RegisterComponent();
    }
    if (!bAte)
    {
        const FObolonItemDefinition* D = UObolonInventory::Define(Food);
        if (UStaticMesh* Mesh = D ? D->Mesh.LoadSynchronous() : nullptr; Mesh != Morsel->GetStaticMesh()) Morsel->SetStaticMesh(Mesh);
        Morsel->SetVisibility(Time > .3f);
        Morsel->SetWorldLocationAndRotation(Palm + FVector(0, 0, 2.6), Turned);
        const double Off = FVector::Dist(GetMuzzle(), Palm + FVector(0, 0, 5));
        if (Time > .8f && (Off < 9 || Time > 3.2f))
        {
            AObolonPlayer* P = AObolonPlayer::Get(this);
            if (!P || !P->Inventory->Remove(Food)) { StopCare(); return; }
            Eaten = Time;
            Morsel->SetVisibility(false);
            // Запись жевания — петля: она идёт, пока её не остановит Hush.
            Hush(0);
            USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Obolon/Sound/City/S_HorseEat.S_HorseEat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (AObolonFx* Fx = AObolonFx::Get(this)) Chewing = Fx->Voice(Sound, GetOwner(), .8f, FMath::FRandRange(.95f, 1.05f));
            if (Chewing.IsValid()) Chewing->SetWorldLocation(GetMuzzle());
        }
    }
    if (bAte && Time > Eaten + ObolonMind::EatTime - .5f) Hush(.5f); // вместе с движением челюсти, см. Aim
    Weight = ObolonMind::Smooth(0, .5f, Time) * (bAte ? 1 - ObolonMind::Smooth(.35f, .95f, Time - Eaten) : 1);
    if (!bAte || Time < Eaten + ObolonMind::EatTime) return;
    StopCare();
    H->Answer();
    Warm(FedDay);
}

// Как держится рука, которая гладит: локоть опущен и чуть в стороне от тела, запястье не гнётся дальше своего предела и по дороге к шее.
// К шее и обратно ладонь идёт дугой перед грудью: по прямой она прошла бы у самого плеча, и рука сложилась бы вдвое.
void UObolonHorseMind::Bear(FObolonRiderPose& P, int32 S, float Yaw, float Part)
{
    const FQuat Turned = FRotator(0, Yaw, 0).Quaternion();
    (S ? P.ElbowRight : P.ElbowLeft) += Turned.RotateVector(FVector(0, S ? .5 : -.5, -1)).GetSafeNormal() * Part;
    P.Wrist = FMath::Max(P.Wrist, Part);
    P.Hand(S) += Turned.RotateVector(FVector(13, S ? 5 : -5, 0)) * (4 * Part * (1 - Part));
}

// Рука героя: на шее или с кормом перед мордой. Туловище подаётся вперёд, если до точки не хватает руки.
void UObolonHorseMind::Pose(FObolonRiderPose& P, float Yaw)
{
    if (!Hero.IsValid()) return;
    if (Care == EObolonHorseCare::None && Let > 0) { const FTransform T = LastPalm * Hero->GetActorTransform(); ObolonRider::Take(P, LastHand, T.GetLocation(), T.GetRotation(), .06f, Let); if (bPatted) Bear(P, LastHand, Yaw, Let); return; }
    if (!IsTouching()) return;
    using namespace ObolonMind;
    const AObolonHorseCharacter* H = Horse();
    const FQuat Turned = FRotator(0, Yaw, 0).Quaternion();
    int32 S = 1;
    float Grip = .06f;
    FQuat Turn;
    FVector At;
    if (Care == EObolonHorseCare::Pat)
    {
        S = Side > 0 ? 1 : 0; // та рука, что ближе к голове лошади
        const float Stroke = FMath::Fmod(FMath::Max(0.f, Time - .3f), PatStroke) / PatStroke;
        // Вниз по шее ладонь лежит, назад возвращается над шерстью.
        const float Down = Smooth(0, .68f, Stroke) * (1 - Smooth(.68f, 1, Stroke)), Lift = FMath::Sin(UE_PI * FMath::Clamp((Stroke - .68f) / .32f, 0.f, 1.f));
        // Кожа шеи идёт за тремя костями: внизу за грудью, выше за первой и второй костью шеи.
        auto On = [&](const FVector& Rest)
        {
            const FVector R(Rest.X, Rest.Y * Side, Rest.Z);
            const double High = FMath::Clamp((R.Z - 156) / 20, 0., 1.), Low = FMath::Clamp((154 - R.Z) / 20, 0., 1.);
            const FVector Mid = OnBody(TEXT("Neck_01"), R);
            return High > 0 ? FMath::Lerp(Mid, OnBody(TEXT("Neck_02"), R), High) : Low > 0 ? FMath::Lerp(Mid, OnBody(TEXT("Chest"), R), Low) : Mid;
        };
        const double Z = FMath::Lerp(PatTop, PatLow, Down) / H->GetSize();
        const FVector Rest = NeckAt(Z), Spot = On(Rest);
        const FVector Up = (On(NeckAt(Z + 4)) - On(NeckAt(Z - 4))).GetSafeNormal(), Ahead = (On(Rest + FVector(4, 0, 0)) - Spot).GetSafeNormal();
        const FVector Off = ((Ahead ^ Up) * -Side).GetSafeNormal(); // от шеи к герою
        At = Spot + Off * (2.4 + 3.5 * Lift);
        // Пальцы продолжают предплечье: оно поднимается к шее почти отвесно, поэтому и они смотрят вверх. За осью шеи не идут: лошадь её наклоняет, а рука остаётся где была.
        Turn = FRotationMatrix::MakeFromYX(S ? Off : -Off, FVector::UpVector + H->GetActorForwardVector() * .06).ToQuat();
        P.Head = FQuat::Slerp(P.Head.Quaternion(), FRotator(-6, Yaw + (S ? 30 : -30), 0).Quaternion(), Weight * .8f).Rotator(); // смотрит на морду
    }
    else
    {
        const FVector Feet = Hero->GetFeet();
        const FVector Rest = Feet + Turned.RotateVector(FVector(PalmOut, 7, PalmUp));
        // Последние сантиметры ладонь идёт навстречу губам. Лошадь сама не дотянулась (стоит боком) — рука тянется дальше.
        const FVector Lip = GetMuzzle() - FVector(0, 0, 5), Off = Lip - Rest;
        At = Rest + Off.GetClampedToMaxSize(14 + 14 * Smooth(1.3f, 2.4f, Time)) * Smooth(.6f, 1.2f, Time);
        Turn = FRotationMatrix::MakeFromXY(Turned.RotateVector(FVector(.97, 0, .22)), Turned.RotateVector(FVector(.22, 0, -.97))).ToQuat(); // ладонью вверх
        P.Head = FQuat::Slerp(P.Head.Quaternion(), (GetMuzzle() - (P.Hips + FVector(0, 0, 62))).Rotation().Quaternion(), Weight * .8f).Rotator();
    }
    const FVector Arm0 = P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, S ? 16 : -16, 45));
    const double Far = FVector::Dist(Arm0, At);
    P.Body.Pitch -= FMath::Clamp(float(Far - 48) * 1.1f, 0.f, 13.f) * Weight;
    P.Curl += FMath::Clamp(float(Far - 48) * .5f, 0.f, 6.f) * Weight;
    const FVector Arm = P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, S ? 16 : -16, 45));
    Palm = Arm + (At - Arm).GetClampedToMaxSize(57);
    ObolonRider::Take(P, S, Palm, Turn, Grip, Weight);
    bPatted = Care == EObolonHorseCare::Pat;
    if (bPatted) Bear(P, S, Yaw, Weight);
    LastHand = S;
    LastPalm = FTransform(Turn, Palm).GetRelativeTransform(Hero->GetActorTransform());
}

// Голова лошади: к ладони — по ошибке между губами и целью, к человеку — на глаз.
void UObolonHorseMind::Aim(float Dt)
{
    const AObolonHorseCharacter* H = Horse();
    const float Now = GetWorld()->GetTimeSeconds();
    const FVector Root = H->GetSeat()->GetGround() + FRotator(0, H->GetActorRotation().Yaw, 0).RotateVector(ObolonMind::NeckRoot * H->GetSize());
    auto Local = [&](const FVector& P) { return H->GetActorRotation().UnrotateVector(P - Root); };
    FObolonHorseHead Want;
    float Rate = 3;
    if (Care == EObolonHorseCare::Feed && Time >= 0 && Eaten < 0)
    {
        const FVector A = Local(GetMuzzle()), B = Local(Palm.IsZero() ? Hero->GetActorLocation() : Palm + FVector(0, 0, 5));
        const float Part = 1 - FMath::Exp(-5 * Dt), Go = ObolonMind::Smooth(.15f, .9f, Time);
        const float Yaw = FMath::RadiansToDegrees(float(FMath::Atan2(B.Y, B.X) - FMath::Atan2(A.Y, A.X))), Pitch = FMath::RadiansToDegrees(float(FMath::Atan2(A.Z, A.Size2D()) - FMath::Atan2(B.Z, B.Size2D())));
        Head.Yaw = FMath::Clamp(Head.Yaw + FMath::Clamp(Yaw, -40.f, 40.f) * Part * Go, -75.f, 75.f);
        Head.Pitch = FMath::Clamp(Head.Pitch + FMath::Clamp(Pitch, -40.f, 40.f) * Part * Go, -20.f, 60.f);
        Head.Jaw = FMath::Lerp(Head.Jaw, Time > .7f ? 6.f : 0.f, Part);
        return;
    }
    if (Care == EObolonHorseCare::Feed && Eaten >= 0)
    {
        // Жуёт с опущенной головой, потом поднимает её.
        const float T = Time - Eaten;
        Want.Pitch = Head.Pitch * (1 - ObolonMind::Smooth(.5f, 1.6f, T));
        Want.Yaw = Head.Yaw * (1 - ObolonMind::Smooth(.5f, 1.8f, T));
        Want.Jaw = 4.5f * (1 - FMath::Cos(T * 2 * UE_PI * 1.7f)) * (1 - ObolonMind::Smooth(2.2f, 2.7f, T));
        Rate = 14;
        Head.Pitch = FMath::Lerp(Head.Pitch, Want.Pitch, FMath::Min(1.f, Dt * 2.2f));
        Head.Yaw = FMath::Lerp(Head.Yaw, Want.Yaw, FMath::Min(1.f, Dt * 2.2f));
        Head.Jaw = FMath::Lerp(Head.Jaw, Want.Jaw, 1 - FMath::Exp(-Rate * Dt));
        return;
    }
    if (Care == EObolonHorseCare::Pat && Time >= 0)
    {
        Want.Yaw = Side * 20 * ObolonMind::Smooth(.3f, 1.1f, Time);
        Want.Pitch = 7 + 5 * FMath::Sin(Time * 2.6f); // кивает в такт руке
    }
    else if (Glance.IsValid() && Now < GlanceTill)
    {
        const FVector B = Local(Glance->GetActorLocation() + FVector(0, 0, 60));
        Want.Yaw = FMath::Clamp(FMath::RadiansToDegrees(float(FMath::Atan2(B.Y, B.X))) * .75f, -48.f, 48.f);
    }
    const float Part = 1 - FMath::Exp(-Rate * Dt);
    Head.Yaw = FMath::Lerp(Head.Yaw, Want.Yaw, Part);
    Head.Pitch = FMath::Lerp(Head.Pitch, Want.Pitch, Part);
    Head.Jaw = FMath::Lerp(Head.Jaw, 0.f, Part);
}

// Дел нет и голова вернулась: до следующего раза кадр не тратит.
void UObolonHorseMind::Quiet()
{
    if (IsBusy() || GetWorld()->GetTimeSeconds() < GlanceTill || FMath::Abs(Head.Yaw) + FMath::Abs(Head.Pitch) + FMath::Abs(Head.Jaw) > .3f) return;
    Head = FObolonHorseHead();
    Watch(false);
    SetComponentTickEnabled(false);
}

// ---------------------------------------------------------------- Свой ход

void UObolonHorseMind::Plan(float Seconds) { GetWorld()->GetTimerManager().SetTimer(RoamTimer, this, &UObolonHorseMind::Stroll, FMath::Max(1.f, Seconds), false); }

// Своя функция, а не лямбда: Plan переставляет таймер, из которого она вызвана, и захваченное лямбдой в этот миг уже освобождено.
void UObolonHorseMind::Stroll()
{
    Plan(FMath::FRandRange(float(RoamPause.X), float(RoamPause.Y)));
    if (bFree) Roam();
}

void UObolonHorseMind::RiderChanged(bool bRider)
{
    StopCare();
    Halt();
    Glance = nullptr;
    GlanceTill = 0;
    if (bRider) { Head = FObolonHorseHead(); return; }
    Home = FVector2D(Horse()->GetSeat()->GetGround());
    Plan(FMath::FRandRange(8.f, 15.f)); // чужая лошадь ждать не станет
}

bool UObolonHorseMind::IsClear(const FVector2D& From, const FVector2D& To) const
{
    const AObolonHorseCharacter* H = Horse();
    const UObolonMountSeat* Seat = H->GetSeat();
    const double Ground = Seat->GetGround().Z;
    const float S = H->GetSize();
    const int32 N = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(From, To) / 150));
    double Z = Ground;
    for (int32 I = 1; I <= N; ++I)
    {
        const FVector2D P = FMath::Lerp(From, To, double(I) / N);
        double Next;
        if (Seat->CheckPlace(P, Z) != EObolonMountBar::None || !Seat->FindFloor(FVector(P, Z), 60, 90, Next)) return false;
        Z = Next;
    }
    FHitResult Hit;
    return !GetWorld()->SweepSingleByChannel(Hit, FVector(From, Ground + 95 * S), FVector(To, Z + 95 * S), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(44 * S), Seat->Query(TEXT("ObolonHorseRoam")));
}

void UObolonHorseMind::Follow(TArray<FVector2D>&& Line, EGoing Why)
{
    Way = MoveTemp(Line);
    Leg = 0;
    Slow = 0;
    Going = Why;
    bReady = Way.Num() > 0;
    Horse()->WakeUp();
    Watch(true);
}

void UObolonHorseMind::Halt()
{
    Going = EGoing::None;
    bReady = false;
    Way.Reset();
    Caller = nullptr;
    Search = {};
}

bool UObolonHorseMind::Roam()
{
    const AObolonHorseCharacter* H = Horse();
    const UObolonMountSeat* Seat = H->GetSeat();
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const APawn* Man = PC ? PC->GetPawn() : nullptr;
    if (Trust > 0 || IsBusy() || Seat->GetRider() || Seat->IsTied() || H->IsMountDown() || !Man || FVector::Dist(Man->GetActorLocation(), H->GetActorLocation()) > 7000) return false;
    const FVector2D Me(Seat->GetGround());
    if (Home.IsZero()) Home = Me;
    // От человека, но не дальше RoamRadius от места, где её оставили.
    const FVector2D Away = (Me - FVector2D(Man->GetActorLocation())).GetSafeNormal();
    for (int32 I = 0; I < 8; ++I)
    {
        const FVector2D To = Me + (I < 5 ? Away : FVector2D(1, 0)).GetRotated(I < 5 ? FMath::FRandRange(-70., 70.) : FMath::FRandRange(0., 360.)) * FMath::FRandRange(350., 750.);
        if (FVector2D::Distance(To, Home) > RoamRadius * 100 || !IsClear(Me, To)) continue;
        Follow({To}, EGoing::Roam);
        return true;
    }
    return false;
}

void UObolonHorseMind::Flee(const FVector& From)
{
    const AObolonHorseCharacter* H = Horse();
    StopCare();
    Halt();
    const FVector2D Me(H->GetSeat()->GetGround()), Away = (Me - FVector2D(From)).GetSafeNormal();
    const FVector2D Dir = Away.IsNearlyZero() ? FVector2D(H->GetActorForwardVector()) : Away;
    // Прямо от выстрела, а если там стена — вбок. Совсем некуда — остаётся и мечется на месте.
    for (const float Far : {1.f, .6f, .35f}) for (const float Turn : {0.f, 25.f, -25.f, 50.f, -50.f, 80.f, -80.f})
    {
        const FVector2D To = Me + Dir.GetRotated(Turn) * FearRun * 100 * Far;
        if (!IsClear(Me, To)) continue;
        Follow({To}, EGoing::Flee);
        Home = To;
        return;
    }
}

void UObolonHorseMind::Heard(const FObolonNoiseEvent& N)
{
    if (!bFree || N.Loudness < FearLoudness || N.Tag == TEXT("Step") || N.Tag == TEXT("Whistle")) return;
    AObolonHorseCharacter* H = Horse();
    if (Trust >= MaxTrust || H->IsMountDown() || FVector::DistSquared(N.At, H->GetActorLocation()) > FMath::Square(FearRange * 100)) return;
    // Под седлом страх держит всадник, на привязи — верёвка: лошадь только подаёт голос и переступает.
    if (H->GetSeat()->GetRider()) { H->Answer(); return; }
    if (H->GetSeat()->IsTied()) { StopCare(); H->Startle(); return; }
    if (Going == EGoing::Flee) return;
    H->Startle();
    Flee(N.At);
}

void UObolonHorseMind::Route(const FVector2D& To)
{
    Goal = To;
    const FVector2D Me(Horse()->GetSeat()->GetGround());
    const EGoing Why = Going == EGoing::Carry ? EGoing::Carry : EGoing::Come;
    if (FVector2D::Distance(Me, To) < 3000 && IsClear(Me, To)) { Follow({To}, Why); return; }
    const UObolonGuide* Guide = UObolonGuide::Get(this);
    const TSharedPtr<const FObolonWays> Ways = Guide ? Guide->GetWays() : nullptr;
    if (!Ways) { Follow({To}, Why); return; }
    // Поиск идёт в стороне: на кадре его не видно.
    Search = UE::Tasks::Launch(TEXT("ObolonHorseWay"), [Ways, Me, To] { return Ways->Find(Me / 100, To / 100, EObolonWayMode::Ride); });
}

bool UObolonHorseMind::Come(AObolonCharacter* To)
{
    const AObolonHorseCharacter* H = Horse();
    if (!To || Trust < 2 || H->GetSeat()->GetRider() || H->GetSeat()->IsTied() || H->IsMountDown()) return false;
    StopCare();
    Halt();
    Going = EGoing::Come;
    Caller = To;
    Spent = 0;
    Stuck = 0;
    Watch(true);
    Horse()->WakeUp();
    Route(FVector2D(To->GetFeet()));
    return true;
}

void UObolonHorseMind::Carry(const FVector2D& To)
{
    StopCare();
    Halt();
    Going = EGoing::Carry;
    Stuck = 0;
    Watch(true);
    Horse()->WakeUp();
    Route(To);
}

EObolonHorseGait UObolonHorseMind::Lead(float Dt, float& Steer)
{
    using G = EObolonHorseGait;
    AObolonHorseCharacter* H = Horse();
    const FVector2D Me(H->GetSeat()->GetGround());
    Steer = 0;
    if (Going == EGoing::Come && Caller.IsValid())
    {
        const double Off = FVector2D::Distance(Me, FVector2D(Caller->GetFeet()));
        if (Off < 260 || (Spent += Dt) > 90)
        {
            Glance = Caller;
            GlanceTill = GetWorld()->GetTimeSeconds() + 7;
            if (Off < 260) H->Answer();
            Home = Me;
            Halt();
            return G::Idle;
        }
        if (FVector2D::Distance(Goal, FVector2D(Caller->GetFeet())) > FMath::Max(300., Off * .3) && !Search.IsValid()) Route(FVector2D(Caller->GetFeet()));
    }
    if (!Way.IsValidIndex(Leg)) { Halt(); return G::Idle; }
    const float Pace = H->GetMountSpeed();
    const double Near = Leg + 1 < Way.Num() ? 170 + Pace * .35 : 90;
    if (FVector2D::Distance(Me, Way[Leg]) < Near)
    {
        if (++Leg >= Way.Num())
        {
            if (Going == EGoing::Come && Caller.IsValid() && ++Stuck < 5) { Route(FVector2D(Caller->GetFeet())); return G::Walk; }
            Halt();
            return G::Idle;
        }
    }
    const FVector2D To = Way[Leg] - Me;
    const float Off = FMath::FindDeltaAngleDegrees(float(H->GetActorRotation().Yaw), FMath::RadiansToDegrees(float(FMath::Atan2(To.Y, To.X))));
    Steer = FMath::Clamp(Off / 22, -1.f, 1.f);
    if (FMath::Abs(Off) > 55) { Slow = 0; return Pace > 60 ? G::Walk : G::Idle; } // разворачивается на месте
    // Идёт, но стоит: упёрлась. Обходит то с одной, то с другой стороны.
    Slow = Pace < 25 ? Slow + Dt : 0;
    if (Slow > 1.3f)
    {
        Slow = 0;
        if ((Going != EGoing::Come && Going != EGoing::Carry) || ++Stuck > 5) { Halt(); return G::Idle; }
        const FVector2D Dir = To.GetSafeNormal();
        for (const float Turn : {Stuck % 2 ? 60.f : -60.f, Stuck % 2 ? -60.f : 60.f, 100.f, -100.f, 170.f})
            if (const FVector2D Aside = Me + Dir.GetRotated(Turn) * 380; IsClear(Me, Aside)) { Way.Insert(Aside, Leg); break; }
        return G::Idle;
    }
    double Left = To.Size();
    for (int32 I = Leg + 1; I < Way.Num() && Left < 2500; ++I) Left += FVector2D::Distance(Way[I - 1], Way[I]);
    if (Going == EGoing::Roam || Going == EGoing::Carry) return G::Walk;
    if (Going == EGoing::Flee) return Left > 500 ? G::Gallop : G::Walk;
    return Left > 2200 && FMath::Abs(Off) < 20 ? G::Gallop : Left > 650 ? G::Trot : G::Walk;
}

UObolonHorseMind* UObolonHorseMind::Whistle(AObolonCharacter* Who)
{
    if (!Who || Who->Stats->IsDead() || !Who->Mount->IsOnFoot()) return nullptr;
    const FVector At = Who->GetPawnViewLocation();
    if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Obolon/Sound/City/S_Whistle.S_Whistle"), nullptr, LOAD_NoWarn | LOAD_Quiet)) if (AObolonFx* Fx = AObolonFx::Get(Who)) Fx->Play(S, At, .9f, true);
    ObolonNoise::Make(Who, At, 55, TEXT("Whistle")); // свист слышит и охрана
    UObolonHorseMind* Best = nullptr;
    const UObolonHorseMind* Held = nullptr;
    double Least = FMath::Square(GetDefault<UObolonHorseMind>()->CallRange * 100.);
    for (TActorIterator<AObolonHorseCharacter> It(Who->GetWorld()); It; ++It)
    {
        UObolonHorseMind* Mind = It->GetMind();
        const double D = FVector::DistSquared(It->GetActorLocation(), At);
        if (Mind->GetTrust() < 2 || D > Least || It->GetSeat()->GetRider() || It->IsMountDown()) continue;
        if (It->GetSeat()->IsTied()) { Held = Mind; continue; }
        Best = Mind;
        Least = D;
    }
    AObolonPlayer* P = AObolonPlayer::Get(Who);
    if (Best && Best->Come(Who)) return Best;
    if (Held) Held->Horse()->Startle();
    if (P) P->Say(Held ? FText::Format(LOCTEXT("Tied", "{0} на привязи"), Held->GetName()) : LOCTEXT("Nobody", "Никто не откликнулся"));
    return nullptr;
}

void UObolonHorseMind::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if (Care != EObolonHorseCare::None && !Hero.IsValid()) StopCare();
    if (Search.IsValid() && Search.IsCompleted())
    {
        const FObolonRoute R = Search.GetResult();
        Search = {};
        if (Going == EGoing::Come || Going == EGoing::Carry)
        {
            TArray<FVector2D> Line;
            for (int32 I = 1; I < R.Line.Num(); ++I) Line.Add(R.Line[I] * 100);
            if (!Line.Num()) Line.Add(Goal);
            Follow(MoveTemp(Line), Going);
        }
    }
    Aim(FMath::Min(Dt, .1f));
    Quiet();
}

#undef LOCTEXT_NAMESPACE
