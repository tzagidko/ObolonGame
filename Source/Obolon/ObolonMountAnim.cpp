#include "ObolonMountAnim.h"
#include "ObolonCharacter.h"
#include "ObolonHorseMind.h"
#include "ObolonMountComponent.h"
#include "Animation/AnimNodeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"

void UObolonHorseAnimInstance::NativeUpdateAnimation(float Dt)
{
    Super::NativeUpdateAnimation(Dt);
    const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(TryGetPawnOwner()); // в окне редактора анимаций хозяина нет
    if (!Horse) return;
    const FObolonHorseAnim A = Horse->GetAnim();
    Speed = A.Speed;
    Direction = A.Direction;
    Acceleration = A.Acceleration;
    TurnRate = A.TurnRate;
    Slope = A.Slope;
    CurrentGait = A.CurrentGait;
    bIsMounted = A.bIsMounted;
    bIsMoving = A.bIsMoving;
    bIsStopping = A.bIsStopping;
    bIsFalling = A.bIsFalling;
}

// ---------------------------------------------------------------- Лошадь без Animation Blueprint

void UObolonHorseMotion::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    static const TCHAR* Names[Count] = {TEXT("Walk"), TEXT("Trot"), TEXT("Canter"), TEXT("Gallop"), TEXT("Trample"), TEXT("Idle"), TEXT("Rest"), TEXT("Jump"), TEXT("CrashR"), TEXT("CrashL")};
    Clips.Init(nullptr, Count);
    const USkeletalMeshComponent* Body = GetSkelMeshComponent();
    const USkeletalMesh* Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
    if (!Mesh) return;
    const FString Folder = FPackageName::GetLongPackagePath(Mesh->GetOutermost()->GetName());
    for (int32 I = 0; I < Count; ++I)
    {
        const FString Name = FString(TEXT("A_Horse_")) + Names[I], Package = Folder / Name;
        if (FPackageName::DoesPackageExist(Package)) Clips[I] = LoadObject<UAnimSequence>(nullptr, *(Package + TEXT(".") + Name));
        if (Clips[I] && Clips[I]->GetSkeleton() != Mesh->GetSkeleton()) Clips[I] = nullptr; // чужой скелет
    }
    // Лошади рядом не дышат в такт.
    IdleTime = FMath::FRand() * 8;
    Wait = 6 + FMath::FRand() * 14;
}

int32 UObolonHorseMotion::GetClipCount() const
{
    int32 N = 0;
    for (const UAnimSequence* Clip : Clips) N += Clip != nullptr;
    return N;
}

void UObolonHorseMotion::NativeUpdateAnimation(float Dt)
{
    Super::NativeUpdateAnimation(Dt);
    const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(TryGetPawnOwner());
    if (!Horse || Clips.Num() != Count) return;
    auto Ease = [Dt](float& Value, float To, float Rate) { Value = FMath::Lerp(Value, To, 1 - FMath::Exp(-Rate * Dt)); };
    auto Length = [this](EClip I) { return Clips[I] ? Clips[I]->GetPlayLength() : 1.f; };

    const bool bTurning = !bIsFalling && Speed < 30 && FMath::Abs(TurnRate) > 12, bStill = !bIsMounted && !bIsFalling && Speed < 5 && !bTurning;
    Ease(Move, FMath::SmoothStep(0.f, 60.f, Speed), 8);
    Ease(Turn, bTurning ? 1.f : 0.f, 6);
    // Прыжок входит за 0,16 с, а выходит за 0,38 с, мягко в начале и в конце. После касания клип доигрывает до конца, а не замирает.
    Air = bIsFalling ? FMath::Min(1.f, Air + Dt / .16f) : FMath::Max(0.f, Air - Dt / .38f);
    Leap = bIsFalling ? Horse->GetLeap() : FMath::Min(1.f, Leap + Dt * 2.5f);
    // Падение перекрывает всё сразу, а в конце переходит в покой: клип кончается той же стойкой.
    if (Horse->GetCrash() >= 0) { CrashTime = Horse->GetCrash(); bCrashLeft = Horse->IsCrashLeft(); Crash = FMath::Min(1.f, Crash + Dt / .1f); }
    else { CrashTime += Dt; Crash = FMath::Max(0.f, Crash - Dt / .4f); }
    const float Lie = FMath::SmoothStep(0.f, 1.f, Crash), Keep = 1 - Lie;
    Ease(Neck, bIsFalling ? 0.f : FMath::Clamp(TurnRate * .32f, -26.f, 26.f), 4); // смотрит, куда поворачивает
    IdleTime = FMath::Fmod(IdleTime + Dt, Length(Idle));
    TurnTime = FMath::Fmod(TurnTime + Dt * FMath::Clamp(FMath::Abs(TurnRate) / 70, .4f, 1.4f) * 1.1f * Length(Trample), Length(Trample));
    // Оставленная лошадь время от времени опускает голову.
    if (!bStill) { RestTime = -1; Wait = FMath::Max(Wait, 5.f); }
    else if (RestTime >= 0) { if ((RestTime += Dt) >= Length(Rest)) { RestTime = -1; Wait = 8 + FMath::FRand() * 18; } }
    else if ((Wait -= Dt) <= 0) RestTime = 0;
    Ease(Relax, RestTime >= 0 && RestTime < Length(Rest) - .4f ? 1.f : 0.f, 6);

    TArray<FObolonClipShare>& Parts = GetProxyOnGameThread<FObolonHorseMotionProxy>().Parts;
    Parts.Reset();
    auto Add = [&](EClip I, float Time, float Weight)
    {
        Weight *= I == CrashR || I == CrashL ? Lie : Keep;
        if (Weight > .01f && Clips[I]) Parts.Add({Clips[I], FMath::Clamp(Time, 0.f, Clips[I]->GetPlayLength()), Weight});
    };
    // Аллюры сменяются постепенно, даже если скорость изменилась рывком. Пока ног не видно в шаге, доли встают сразу.
    float Share[4];
    Horse->MixGaits(Speed, Share);
    for (int32 I = 0; I < 4; ++I) if (Air >= 1 || Move < .02f) Gaits[I] = Share[I]; else Ease(Gaits[I], Share[I], 7);
    const float Fly = FMath::SmoothStep(0.f, 1.f, Air), Ground = 1 - Fly, Stand = Ground * (1 - Move), Quiet = Stand * (1 - Turn);
    Add(Idle, IdleTime, Quiet * (1 - Relax));
    Add(Rest, FMath::Max(0.f, RestTime), Quiet * Relax);
    Add(Trample, TurnTime, Stand * Turn);
    for (int32 I = 0; I < 4; ++I) Add(EClip(I), Horse->GetPhase() * Length(EClip(I)), Ground * Move * Gaits[I]);
    Add(Jump, Leap * Length(Jump), Fly);
    Add(bCrashLeft ? CrashL : CrashR, CrashTime, 1);
    FObolonHorseMotionProxy& Proxy = GetProxyOnGameThread<FObolonHorseMotionProxy>();
    // К человеку, к ладони и жевание — поверх клипов: UObolonHorseMind.
    const FObolonHorseHead Head = Horse->GetMind()->GetHead();
    Proxy.Neck = (Neck + Head.Yaw) * Keep;
    Proxy.Bow = Head.Pitch * Keep;
    Proxy.Jaw = Head.Jaw * Keep;
    Proxy.Side = Horse->GetMesh()->GetComponentQuat().UnrotateVector(Horse->GetActorRightVector());
    if (!Horse->GetLimp(Proxy.LimpShare, Proxy.LimpTurns, Proxy.LimpPelvis)) Proxy.LimpShare = 0;

    // Ветер и рывки. Далеко, за кадром и пока лежит — только клипы; потом пружины начинают с нуля.
    const USkeletalMeshComponent* Mesh = Horse->GetMesh();
    const FVector At = Horse->GetActorLocation();
    const APlayerController* PC = Horse->GetWorld()->GetFirstPlayerController();
    const double Far = UObolonWind::Get().HorseFar * 100, Off = PC && PC->PlayerCameraManager ? FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), At) : 0;
    const bool bSeen = Off < Far && (!FApp::CanEverRender() || Mesh->WasRecentlyRendered(.4f)), bDown = Crash > 0 || Proxy.LimpShare > 0;
    HairShare = bSeen ? FMath::FInterpConstantTo(HairShare, bDown ? 0.f : 1.f, Dt, 2.5f) : 0;
    FVector Way = Dt > 0 ? (At - HairAt) / Dt : FVector::ZeroVector;
    if (Way.SizeSquared() > FMath::Square(4000.)) { Hair.Reset(); Way = FVector::ZeroVector; } // перенос
    Way.Z = bIsFalling ? Horse->GetVelocity().Z : 0; // ступени и бордюры — не рывок
    HairAt = At;
    Hair.Step(Horse->GetWorld(), At, Way, Mesh->GetComponentQuat(), HairShare * (1 - FMath::SmoothStep(.85f, 1.f, float(Off / Far))), Dt);
    Proxy.Hair = Hair.Get();
    Proxy.Ahead = Mesh->GetComponentQuat().UnrotateVector(Horse->GetActorForwardVector());
}

bool FObolonHorseMotionProxy::Evaluate(FPoseContext& Output)
{
    float Sum = 0;
    for (const FObolonClipShare& Part : Parts)
    {
        const FAnimExtractContext At(double(Part.Time), false);
        Sum += Part.Weight;
        if (Sum == Part.Weight)
        {
            FAnimationPoseData Data(Output);
            Part.Clip->GetAnimationPose(Data, At);
            continue;
        }
        FPoseContext Next(this);
        FAnimationPoseData Data(Next);
        Part.Clip->GetAnimationPose(Data, At);
        for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex()) Output.Pose[Bone].BlendWith(Next.Pose[Bone], Part.Weight / Sum);
    }
    if (Sum <= 0) return false; // клипов нет: поза покоя

    if (FMath::Abs(Neck) >= .1f || FMath::Abs(Bow) >= .1f || Jaw >= .1f) TurnNeck(Output);
    if (!Hair.IsStill()) BlowHair(Output);
    if (LimpShare > 0) GoLimp(Output);
    return true;
}

// Шея и голова поворачивают вокруг вертикали и наклоняются вокруг бока поверх любого клипа. Рот открывает челюсть.
void FObolonHorseMotionProxy::TurnNeck(FPoseContext& Output) const
{
    static const FName Names[] = {TEXT("Neck_01"), TEXT("Neck_02"), TEXT("Neck_03"), TEXT("Head"), TEXT("Jaw")};
    static const float Shares[] = {.3f, .27f, .23f, .2f, 0};
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    for (int32 I = 0; I < 5; ++I)
    {
        const float Down = I == 4 ? Jaw : Bow * Shares[I];
        const int32 Index = Bones.GetPoseBoneIndexForBoneName(Names[I]);
        if (Index == INDEX_NONE) continue;
        const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
        if (Bone.GetInt() == INDEX_NONE) continue; // выпала из уровня детализации
        FQuat Turn = Output.Pose[Bone].GetRotation();
        for (FCompactPoseBoneIndex Up = Bones.GetParentBoneIndex(Bone); Up.GetInt() != INDEX_NONE; Up = Bones.GetParentBoneIndex(Up)) Turn = Output.Pose[Up].GetRotation() * Turn;
        const FQuat Bend = FQuat(FVector::UpVector, FMath::DegreesToRadians(Neck * Shares[I])) * FQuat(Side, FMath::DegreesToRadians(Down));
        Output.Pose[Bone].SetRotation((Output.Pose[Bone].GetRotation() * (Turn.Inverse() * Bend * Turn)).GetNormalized());
    }
}

// Каждая кость пряди поворачивается на свою долю туда, куда её отнесло; кончик берёт отставшую пружину.
void FObolonHorseMotionProxy::BlowHair(FPoseContext& Output)
{
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    if (LocksOf != Bones.GetSerialNumber())
    {
        LocksOf = Bones.GetSerialNumber();
        Locks.Reset();
        const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
        auto Add = [&](const FString& Name, const FString& Next, const FString& Before, float Share, float Late, float Phase, int8 Side, bool bTail)
        {
            const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(*Name));
            if (Mesh == INDEX_NONE) return;
            const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
            if (Bone.GetInt() == INDEX_NONE) return; // выпала из уровня детализации
            // Вдоль пряди — к следующей кости; у последней так же, как у предыдущей: оси у них общие.
            const int32 After = Ref.FindBoneIndex(FName(*(Next.IsEmpty() ? Name : Next)));
            FVector Along = Next.IsEmpty() && Before.IsEmpty() ? FVector(0, -1, 0) : After != INDEX_NONE ? Ref.GetRefBonePose()[After].GetTranslation().GetSafeNormal() : FVector(0, -1, 0);
            Locks.Add({Bone.GetInt(), Along, Share, Late, Phase, Side, bTail});
        };
        for (int32 I = 0; I < 5; ++I) for (int32 S = 0; S < 2; ++S)
        {
            const FString First = FString::Printf(TEXT("Mane_%d_01_%s"), I, S ? TEXT("R") : TEXT("L")), Second = FString::Printf(TEXT("Mane_%d_02_%s"), I, S ? TEXT("R") : TEXT("L"));
            Add(First, Second, FString(), .45f, 0, I * .17f + S * .4f, S ? 1 : -1, false);
            Add(Second, FString(), First, .55f, 1, I * .17f + S * .4f + .16f, S ? 1 : -1, false);
        }
        Add(TEXT("Forelock"), FString(), FString(), .8f, .4f, .3f, 0, false);
        static const float Shares[] = {.05f, .09f, .13f, .15f, .16f, .16f, .14f, .12f};
        for (int32 I = 0; I < 8; ++I) Add(FString::Printf(TEXT("Tail_%02d"), I + 1), I < 7 ? FString::Printf(TEXT("Tail_%02d"), I + 2) : FString(), TEXT("Tail"), Shares[I], I / 7.f, -I * .11f, 0, true);
        Locks.Sort([](const FLock& A, const FLock& B) { return A.Bone < B.Bone; }); // родители раньше детей
    }
    if (!Locks.Num()) return;
    TArray<FQuat, TInlineAllocator<128>> Whole;
    Whole.SetNumUninitialized(Output.Pose.GetNumBones());
    int32 Next = 0;
    const FVector Up = (Ahead ^ Side).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
    {
        const FCompactPoseBoneIndex Above = Bones.GetParentBoneIndex(Bone);
        const FQuat Parent = Above.GetInt() != INDEX_NONE ? Whole[Above.GetInt()] : FQuat::Identity;
        FQuat Turn = Parent * Output.Pose[Bone].GetRotation();
        if (Next < Locks.Num() && Locks[Next].Bone == Bone.GetInt())
        {
            const FLock& L = Locks[Next++];
            const FVector (&Shift)[2] = L.bTail ? Hair.Tail : Hair.Mane;
            FVector To = FMath::Lerp(Shift[0], Shift[1], double(L.Late));
            const float Wave = FMath::Sin((L.bTail ? Hair.TailPhase : Hair.ManePhase) * UE_TWO_PI + L.Phase * UE_TWO_PI);
            auto Press = [&To](const FVector& Out, double Least) { const double In = To | Out; if (In < 0) To -= Out * (In + Least * (1 - FMath::Exp(In / Least))); };
            if (L.bTail)
            {
                To += Side * (Wave * Hair.TailShake) + Up * (.4 * Hair.TailShake * Wave);
                Press(-Ahead, 7); // к крупу прижимается, но не входит в него
            }
            else if (L.Side)
            {
                const FVector Out = Side * L.Side;
                To += Out * (Hair.ManeShake * (.5f + .5f * Wave));
                Press(Out, 1.5); // к шее то же
            }
            else To += Ahead * (Wave * Hair.ManeShake * .5f);
            const FVector Along = Turn.RotateVector(L.Along), Axis = Along ^ To;
            // Сдвиг вдоль пряди её не гнёт: остаётся то, что поперёк.
            if (const double Across = Axis.Size(); Across > .01)
            {
                Turn = FQuat(Axis / Across, FMath::DegreesToRadians(Across * L.Share)) * Turn;
                Output.Pose[Bone].SetRotation((Parent.Inverse() * Turn).GetNormalized());
            }
        }
        Whole[Bone.GetInt()] = Turn;
    }
}

// Кости с телом встают по физике, остальные — хвост, грива, уши — едут за ними.
void FObolonHorseMotionProxy::GoLimp(FPoseContext& Output) const
{
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    const TArray<FName>& Names = FObolonHorseBody::Bones();
    const int32 Num = Output.Pose.GetNumBones();
    TArray<int32, TInlineAllocator<128>> Own;
    TArray<FTransform, TInlineAllocator<128>> Whole;
    Own.Init(INDEX_NONE, Num);
    Whole.SetNum(Num);
    for (int32 I = 0; I < Names.Num() && I < LimpTurns.Num(); ++I)
    {
        const int32 Index = Bones.GetPoseBoneIndexForBoneName(Names[I]);
        const FCompactPoseBoneIndex Bone = Index != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index)) : FCompactPoseBoneIndex(INDEX_NONE);
        if (Bone.GetInt() != INDEX_NONE) Own[Bone.GetInt()] = I;
    }
    for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
    {
        const FCompactPoseBoneIndex Up = Bones.GetParentBoneIndex(Bone);
        const FTransform Parent = Up.GetInt() != INDEX_NONE ? Whole[Up.GetInt()] : FTransform::Identity;
        FTransform& Local = Output.Pose[Bone];
        if (const int32 I = Own[Bone.GetInt()]; I != INDEX_NONE)
        {
            const FTransform Now = Local * Parent;
            Local.SetRotation((Parent.GetRotation().Inverse() * FQuat::Slerp(Now.GetRotation(), LimpTurns[I], LimpShare)).GetNormalized());
            if (I == 0) Local.SetLocation(Parent.InverseTransformPosition(FMath::Lerp(Now.GetLocation(), LimpPelvis, double(LimpShare)))); // Pelvis — первый в списке
        }
        Whole[Bone.GetInt()] = Local * Parent;
    }
}

// ---------------------------------------------------------------- Всадник

void UObolonRiderAnimInstance::NativeUpdateAnimation(float Dt)
{
    Super::NativeUpdateAnimation(Dt);
    const AObolonCharacter* Who = Cast<AObolonCharacter>(TryGetPawnOwner());
    if (!Who) return;
    State = Who->Mount->GetState();
    bRiding = Who->Mount->IsMounted();
    const IObolonMountable* M = Cast<IObolonMountable>(Who->Mount->GetMount());
    MountSpeed = M ? M->GetMountSpeed() : 0;
    if (!M) return;
    Kind = M->GetKind();
    Pose = M->GetRiderPose();
    if (const AObolonHorseCharacter* H = Cast<AObolonHorseCharacter>(Who->Mount->GetMount())) Horse = H->GetAnim();
}
