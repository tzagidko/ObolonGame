#include "ObolonMount.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonGuard.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInterior.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonStand.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Animation/Skeleton.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ReferenceSkeleton.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonMount, Log, All);

// ---------------------------------------------------------------- Примитивы

UStaticMeshComponent* ObolonShape::Add(AActor* Owner, USceneComponent* Parent, int32 Type, const FVector& At, const FVector& Size, uint32 RGB, const FRotator& Turn)
{
    static const TCHAR* Names[] = {TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Engine/BasicShapes/Sphere.Sphere")};
    UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
    C->SetupAttachment(Parent);
    C->SetMobility(EComponentMobility::Movable);
    C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Names[FMath::Clamp(Type, 0, 2)]));
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetRelativeTransform(FTransform(Turn, At, Size / 100));
    C->bReceivesDecals = false;
    if (AObolonCity* City = AObolonCity::Get(Owner)) C->SetMaterial(0, City->Tint(RGB));
    C->RegisterComponent();
    return C;
}

// ---------------------------------------------------------------- Столкновения падающих тел

bool ObolonFall::Sweep(const UWorld* World, const FCollisionQueryParams& Query, const FVector& From, const FVector& To, float Size, FVector& Hit, FVector& Normal)
{
    if (FVector::DistSquared(From, To) < 1e-6) return false;
    FHitResult H;
    if (!World->SweepSingleByChannel(H, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Size), Query)) return false;
    Normal = H.bStartPenetrating ? H.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector) : H.ImpactNormal;
    // Уже внутри — выходит кратчайшим путём; иначе останавливается у самой преграды, не касаясь её.
    Hit = H.bStartPenetrating ? From + Normal * (FMath::Min(H.PenetrationDepth, 12.f) + .1) : H.Location + Normal * .1;
    return true;
}

// ---------------------------------------------------------------- Фигура всадника

UObolonRiderFigure::UObolonRiderFigure()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UObolonRiderFigure::Build(USkeletalMesh* Model)
{
    if (Body || Parts.Num() || (Model && Bind(Model))) return;
    // Туловище, голова, затем по две кости: левая и правая рука, левая и правая нога.
    static const uint32 Colours[] = {0x3b4a5c, 0xd9a47c, 0x3b4a5c, 0xd9a47c, 0x3b4a5c, 0xd9a47c, 0x23262b, 0x23262b, 0x23262b, 0x23262b};
    for (int32 I = 0; I < 10; ++I)
    {
        UStaticMeshComponent* C = ObolonShape::Add(GetOwner(), this, I == 0 ? 0 : I == 1 ? 2 : 1, FVector::ZeroVector, FVector(20), Colours[I]);
        C->SetUsingAbsoluteLocation(true);
        C->SetUsingAbsoluteRotation(true);
        C->SetUsingAbsoluteScale(true);
        Parts.Add(C);
    }
}

void UObolonRiderFigure::Build(const TSoftObjectPtr<USkeletalMesh>& Model)
{
    USkeletalMesh* Loaded = FPackageName::DoesPackageExist(Model.GetLongPackageName()) ? Model.LoadSynchronous() : nullptr;
    static bool bTold = false;
    if (!Loaded && !bTold)
    {
        bTold = true;
        UE_LOG(LogObolonMount, Error, TEXT("Модели игрока %s нет, вместо неё фигура из примитивов. Откройте проект в редакторе: Tools/Mounts/UE_Rider.py импортирует её сам."), *Model.ToString());
    }
    Build(Loaded);
}

bool UObolonRiderFigure::Bind(USkeletalMesh* Model)
{
    const FReferenceSkeleton& Bones = Model->GetRefSkeleton();
    RestLocal = Bones.GetRefBonePose();
    RestWhole = RestLocal;
    Parents.Reset();
    for (int32 I = 0; I < Bones.GetNum(); ++I)
    {
        Parents.Add(Bones.GetParentIndex(I));
        if (Parents[I] != INDEX_NONE) RestWhole[I] = RestLocal[I] * RestWhole[Parents[I]];
    }
    const bool bFits = Rig.Init([&](FName Name, FVector& Place)
    {
        const int32 I = Bones.FindBoneIndex(Name);
        if (I == INDEX_NONE) return false;
        Place = RestWhole[I].GetLocation();
        return true;
    });
    if (!bFits)
    {
        UE_LOG(LogObolonMount, Warning, TEXT("%s: в скелете нет нужных костей, всадник останется из примитивов"), *Model->GetName());
        return false;
    }
    Driven.Init(INDEX_NONE, Bones.GetNum());
    for (int32 K = 0; K < FObolonRiderRig::Count; ++K)
        if (const int32 I = Bones.FindBoneIndex(FObolonRiderRig::NameOf(K)); I != INDEX_NONE) Driven[I] = K;
    JawBone = Bones.FindBoneIndex(TEXT("jaw"));
    EyeBone[0] = Bones.FindBoneIndex(TEXT("eye_l"));
    EyeBone[1] = Bones.FindBoneIndex(TEXT("eye_r"));
    auto Morph = [Model](const TCHAR* Name) { int32 M = INDEX_NONE; return Model->FindMorphTargetAndIndex(Name, M) ? M : int32(INDEX_NONE); };
    const bool bHero = Morph(ObolonFace::Mark) != INDEX_NONE;
    // Записи движений сняты под исходную позу скелета. У героя пальцы стоят иначе, и отсчитанные от его собственной позы они вывернулись бы.
    ClipLocal = RestLocal;
    if (const USkeleton* Shared = bHero ? Model->GetSkeleton() : nullptr)
        for (int32 I = 0; I < Bones.GetNum(); ++I)
            if (const int32 K = Shared->GetReferenceSkeleton().FindBoneIndex(Bones.GetBoneName(I)); K != INDEX_NONE) ClipLocal[I].SetRotation(Shared->GetReferenceSkeleton().GetRefBonePose()[K].GetRotation());
    ClipTurn.SetNum(Bones.GetNum());
    for (int32 I = 0; I < Bones.GetNum(); ++I) ClipTurn[I] = Parents[I] != INDEX_NONE ? ClipTurn[Parents[I]] * ClipLocal[I].GetRotation() : ClipLocal[I].GetRotation();

    Links.Reset();
    for (int32 I = 0; I < ObolonFace::Count; ++I)
    {
        if (!bHero) { if (const int32 M = Morph(*ObolonFace::NameOf(I).ToString()); M != INDEX_NONE) Links.Add({I, M, 1}); continue; }
        for (const ObolonFace::FShape& S : ObolonFace::ShapesOf(I)) if (const int32 M = Morph(*S.Name.ToString()); M != INDEX_NONE) Links.Add({I, M, S.Part});
    }
    LipsPart = Morph(TEXT("lipsPart"));
    LipsPress[0] = Morph(TEXT("mouthPressLeft"));
    LipsPress[1] = Morph(TEXT("mouthPressRight"));
    if (bHero)
    {
        FQuat Axes[30];
        bool bAll = true;
        for (int32 K = 0; K < 30; ++K)
        {
            const int32 I = Driven.Find(FObolonRiderRig::Fingers + K);
            if (I != INDEX_NONE) Axes[K] = RestWhole[I].GetRotation(); else bAll = false;
        }
        if (bAll) Rig.SetHinges(Axes);
    }
    Body = NewObject<UPoseableMeshComponent>(GetOwner());
    Body->SetupAttachment(this);
    Body->SetUsingAbsoluteLocation(true);
    Body->SetUsingAbsoluteRotation(true);
    Body->SetUsingAbsoluteScale(true);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetSkinnedAssetAndUpdate(Model);
    Body->BoundsScale = 1.7f; // наклоны, падение, нога через круп
    Body->bReceivesDecals = false;
    Body->RegisterComponent();
    return true;
}

void UObolonRiderFigure::Show(const UObject* Who, FSource InSource, const UObolonRiderFigure* From, float Seconds)
{
    if (!Who || !InSource) { Hide(); return; }
    if (Who != Driver.Get()) { Rag.Stop(); Blend = 1; }
    if (From && From != this && From->Body && Body)
    {
        Before = From->Rig;
        BeforeAt = From->Body->GetComponentLocation();
        Blend = 0;
        BlendTime = Seconds;
        const AActor* Man = Cast<AActor>(Who);
        Anchor = Man;
        AnchorAt = Man ? Man->GetActorLocation() : FVector::ZeroVector;
    }
    Driver = Who;
    Source = MoveTemp(InSource);
    Rig.Forget();
    // Ветер шевелит только игрока; пересел — подол и волосы начинают с покоя.
    const UActorComponent* Part = Cast<UActorComponent>(Who);
    if (const AObolonCharacter* Hero = Cast<AObolonCharacter>(Part ? Part->GetOwner() : Cast<AActor>(Who)); Body && Hero && !Cast<AObolonGuard>(Hero) && !Cloth.IsOn()) Cloth.Begin(Body);
    Cloth.Reset();
    SetComponentTickEnabled(true);
    if (!Rag.IsActive()) Update(0); // уже в этом кадре: прежняя фигура исчезает одновременно
}

void UObolonRiderFigure::Hide()
{
    Rag.Stop();
    Blend = 1;
    Driver = nullptr;
    Source = nullptr;
    SetComponentTickEnabled(false);
    Reveal(false);
}

FTransform UObolonRiderFigure::GetPalm(int32 S) const
{
    if (!Body) return FTransform(Last.HandTurn(S), Last.Hand(S));
    const FTransform Palm = Rig.GetPalm(S);
    return FTransform(Palm.GetRotation(), Palm.GetLocation() + Body->GetComponentLocation());
}

FTransform UObolonRiderFigure::GetSole(int32 S) const
{
    if (!Body) return FTransform(Last.FootTurn(S), Last.Foot(S));
    const FTransform Sole = Rig.GetSole(S);
    return FTransform(Sole.GetRotation(), Sole.GetLocation() + Body->GetComponentLocation());
}

bool UObolonRiderFigure::FindBone(FName Name, FTransform& Out) const
{
    if (!Body) return false;
    const int32 I = Body->GetBoneIndex(Name);
    if (I == INDEX_NONE || !RestWhole.IsValidIndex(I)) return false;
    const FTransform Now = Body->GetSocketTransform(Name);
    Out = FTransform(Now.GetRotation() * RestWhole[I].GetRotation().Inverse() * Rig.GetRestBody(), Now.GetLocation());
    return true;
}

bool UObolonRiderFigure::FindBodyPoint(FName Bone, const FTransform& At, FTransform& Out) const
{
    if (!Body) return false;
    const int32 I = Body->GetBoneIndex(Bone);
    if (I == INDEX_NONE || !RestWhole.IsValidIndex(I)) return false;
    Out = (At * FTransform(Rig.GetRestBody())).GetRelativeTransform(RestWhole[I]) * Body->GetSocketTransform(Bone);
    return true;
}

bool UObolonRiderFigure::Carry(USceneComponent* What, FName Bone, const FTransform& At) const
{
    if (!Body || !What) return false;
    const int32 I = Body->GetBoneIndex(Bone);
    if (I == INDEX_NONE || !RestWhole.IsValidIndex(I)) return false;
    if (What->GetAttachParent() != Body || What->GetAttachSocketName() != Bone)
    {
        if (What->IsRegistered()) What->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Bone);
        else What->SetupAttachment(Body, Bone);
    }
    What->SetRelativeTransform((At * FTransform(Rig.GetRestBody())).GetRelativeTransform(RestWhole[I]));
    What->SetVisibility(bShown, true);
    return true;
}

void UObolonRiderFigure::Reveal(bool bOn)
{
    if (bShown == bOn) return;
    bShown = bOn;
    if (Body) Body->SetVisibility(bOn, true); // вместе с бронёй и оружием на теле
    if (Shade) Shade->SetVisibility(bOn && bHeadless);
    for (UStaticMeshComponent* C : Parts) if (C) C->SetVisibility(bOn);
}

void UObolonRiderFigure::SetHeadless(bool bOn)
{
    if (!Body || bHeadless == bOn) return;
    bHeadless = bOn;
    if (bOn && !Shade)
    {
        Shade = NewObject<UPoseableMeshComponent>(GetOwner());
        Shade->SetupAttachment(Body);
        Shade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shade->SetSkinnedAssetAndUpdate(Cast<USkeletalMesh>(Body->GetSkinnedAsset()));
        Shade->BoundsScale = Body->BoundsScale;
        Shade->bReceivesDecals = false;
        Shade->SetRenderInMainPass(false);
        Shade->SetRenderInDepthPass(false);
        Shade->RegisterComponent();
    }
    if (bOn) for (int32 I = 0; I < Body->GetNumMaterials(); ++I) Shade->SetMaterial(I, Body->GetMaterial(I));
    if (Shade) Shade->SetVisibility(bShown && bOn);
    Body->SetCastShadow(!bOn);
}

FVector UObolonRiderFigure::GetHead() const
{
    return Last.Hips + (Body ? Rig.At[FObolonRiderRig::Head] - Rig.PelvisAt : Last.Body.Quaternion().GetUpVector() * 68);
}

void UObolonRiderFigure::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    double Player = 0;
    const FObolonGuardCost Cost(bThrift ? FObolonGuardCost::Pose : Player);
    Super::TickComponent(Dt, Type, Fn);
    Owed += Dt;
    if (const float Wait = bThrift && Body && !Rag.IsActive() && Blend >= 1 ? GetWait() : 0; Owed + Dt * .5f < Wait)
    {
        // Между позами тело и оружие едут за капсулой как есть; тело, которого не видно, ждёт следующей позы.
        if (!bRests) { BodyAt = Body->GetComponentLocation(); TowAt = Tow.IsValid() ? Tow->GetComponentLocation() : FVector::ZeroVector; Moved = FVector::ZeroVector; }
        bRests = true;
        if (const FVector Now = GetOwner() ? GetOwner()->GetActorLocation() - OwnerAt : FVector::ZeroVector; !Now.Equals(Moved, .1))
        {
            Moved = Now;
            if (Wait < .1f) Body->SetWorldLocation(BodyAt + Moved);
            if (Tow.IsValid()) Tow->SetWorldLocation(TowAt + Moved);
        }
        return;
    }
    Dt = Owed;
    Owed = 0;
    bRests = false;
    Update(Dt);
    if (bThrift && GetOwner()) OwnerAt = GetOwner()->GetActorLocation();
}

float UObolonRiderFigure::GetWait()
{
    static const bool bBlind = FParse::Param(FCommandLine::Get(), TEXT("ObolonThrift"));
    bUnseen = false;
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager) return 0;
    // В прицеле далёкий так же велик, как близкий без него.
    const double Far = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Last.Hips) * FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * .5)) / .84;
    Away = Far;
    if (Far < 600) return 0;
    bUnseen = bBlind || (FApp::CanEverRender() && GetWorld()->GetTimeSeconds() - Body->GetLastRenderTimeOnScreen() > .3f);
    if (bUnseen) return Body->WasRecentlyRendered(.3f) ? .05f : .12f;
    // Идущий шагом и стоящий на двадцати метрах и тридцать поз в секунду выглядят так же, бегущему нужно больше.
    const bool bRuns = GetOwner() && GetOwner()->GetVelocity().SizeSquared2D() > 250 * 250;
    return Far > 8000 ? .05f : Far > (bRuns ? 4500 : 2200) ? .033f : 0;
}

void UObolonRiderFigure::Update(float Dt)
{
    FObolonRiderPose P;
    if (!Driver.IsValid() || !Source) { Reveal(false); return; }
    if (Rag.IsActive()) Tumble(Dt);
    else if (!Source(P)) { Reveal(false); return; }
    else
    {
        Blend = FMath::Min(1.f, Blend + Dt / FMath::Max(.01f, BlendTime));
        // Моргает раз в несколько секунд.
        if ((NextBlink -= Dt) < 0) NextBlink = FMath::FRandRange(1.8f, 5.5f);
        const float Wink = !bFace || bBlinksNow ? FMath::Clamp(1 - FMath::Abs(NextBlink - .09f) / .09f, 0.f, 1.f) : 0;
        P.Blink = FMath::Max(P.Blink, Wink); // прищур уже мог задать тот, кто дал позу
        if (Body && Links.Num())
        {
            // У модели с каналами мимики веки закрывает канал: он ведёт их вокруг глаза, а кость — вокруг прямой.
            Mimic(bFace ? Wink : P.Blink);
            P.Blink = 0;
        }
        Pose(P, Dt);
        if (Dt > 0) for (int32 S = 0; S < 2; ++S)
        {
            const FVector Now = GetSole(S).GetLocation();
            SoleSpeed[S] = ((Now - SoleWas[S]) / Dt).GetClampedToMaxSize(1500);
            SoleWas[S] = Now;
        }
    }
    // Камера вплотную к голове: в начале посадки, в конце высадки и у стены.
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    double Off = MAX_dbl;
    if (PC && PC->PlayerCameraManager)
    {
        const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(), Skull = GetHead();
        Off = bHideByBody ? FMath::PointDistToSegment(Eye, Skull + FVector(0, 0, 10), Last.Hips) : FVector::Dist(Eye, Skull);
    }
    Reveal(Off > (bShown || !bHideByBody ? HideNear : HideNear + 8)); // запас, чтобы у стены не мигала
    if (Cloth.IsOn())
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObPoseCloth);
        using R = FObolonRiderRig;
        const FVector Origin = Body->GetComponentLocation();
        Cloth.Step(GetWorld(), {Origin + Rig.At[R::Head], Origin + Rig.PelvisAt, Rig.Turn[R::Head], Rig.Turn[R::Pelvis], Dt});
    }
    TRACE_CPUPROFILER_EVENT_SCOPE(ObPoseGun);
    if (OnPosed) OnPosed(*this);
}

bool UObolonRiderFigure::StartFall(const FVector& Velocity, const FVector& Spin, const FVector& Safe, const AActor* Rider)
{
    if (!Body) return false;
    Whose = Rider;
    Before = Rig;
    BeforeAt = Body->GetComponentLocation();
    Anchor = nullptr;
    Blend = 0;
    BlendTime = .12f;
    Ache = 0;
    FCollisionQueryParams Q(TEXT("ObolonRiderFall"), false, Rider);
    Q.AddIgnoredActor(GetOwner());
    Rag.Start(Rig, BeforeAt, Velocity, Spin, Safe, [&](const FVector& A, const FVector& B, float Size, FVector& Hit, FVector& Normal) { return ObolonFall::Sweep(GetWorld(), Q, A, B, Size, Hit, Normal); });
    return true;
}

void UObolonRiderFigure::Tumble(float Dt)
{
    FCollisionQueryParams Q(TEXT("ObolonRiderFall"), false, Whose.Get());
    Q.AddIgnoredActor(GetOwner());
    if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(GetOwner())) Horse->GetFallBalls(Rag.Others);
    Rag.Step(FMath::Min(Dt, .1f), [&](const FVector& A, const FVector& B, float Size, FVector& Hit, FVector& Normal) { return ObolonFall::Sweep(GetWorld(), Q, A, B, Size, Hit, Normal); });
    const FVector Origin = Rag.GetPelvis() - Rig.Rest[FObolonRiderRig::Pelvis];
    Rag.Apply(Rig, Origin);
    Blend = FMath::Min(1.f, Blend + Dt / BlendTime);
    if (Blend < 1)
    {
        // Первые мгновения — от позы седока, но место уже своё.
        FObolonRiderRig From = Before;
        const FVector Shift = Rig.PelvisAt - From.PelvisAt;
        Rig.BlendFrom(From, Shift, FMath::SmoothStep(0.f, 1.f, Blend));
    }
    Last.Hips = Origin + Rig.PelvisAt;
    Body->SetWorldLocationAndRotation(Origin, FQuat::Identity);
    Skin(Origin);
    // Удар тела о стену или землю.
    Ache -= Dt;
    if (const float Hit = Rag.TakeHit(); Hit > 260 && Ache <= 0)
    {
        Ache = .16f;
        if (AObolonFx* Fx = AObolonFx::Get(this)) Fx->Play(ObolonState::Sound(TEXT("StepCarpet1")), Last.Hips, FMath::Clamp(Hit / 700, .4f, 1.4f));
    }
}

void UObolonRiderFigure::EndFall(float Seconds)
{
    if (!Rag.IsActive() || !Body) return;
    Rag.Stop();
    Rig.Forget();
    Before = Rig;
    BeforeAt = Body->GetComponentLocation();
    Anchor = nullptr;
    Blend = 0;
    BlendTime = Seconds;
}

void UObolonRiderFigure::Bone(int32 Index, const FVector& A, const FVector& B, float Width)
{
    if (!Parts.IsValidIndex(Index) || !Parts[Index]) return;
    const FVector Line = B - A;
    Parts[Index]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Line.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)).ToQuat(), (A + B) / 2, FVector(Width, Width, FMath::Max(1., Line.Size())) / 100));
}

// Плечо или бедро в A, кисть или стопа в B, сгиб в сторону Bend.
void UObolonRiderFigure::Limb(int32 First, const FVector& A, const FVector& B, float Upper, float Lower, const FVector& Bend)
{
    const FVector Dir = (B - A).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
    const double D = FMath::Clamp((B - A).Size(), 1., double(Upper + Lower) - .5);
    const double Along = FMath::Clamp((D * D + Upper * Upper - Lower * Lower) / (2 * D), -double(Upper), double(Upper));
    const FVector Side = (Bend - Dir * FVector::DotProduct(Bend, Dir)).GetSafeNormal();
    const FVector Middle = A + Dir * Along + Side * FMath::Sqrt(FMath::Max(0., double(Upper) * Upper - Along * Along));
    Bone(First, A, Middle, 11);
    Bone(First + 1, Middle, A + Dir * D, 9);
}

bool UObolonRiderFigure::SeesFace(float Range) const
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!bShown || !Body || !PC || !PC->PlayerCameraManager) return false;
    FTransform Head;
    if (!FindBone(TEXT("head"), Head)) return false;
    // В прицеле далёкий так же велик, как близкий без него.
    const FVector To = PC->PlayerCameraManager->GetCameraLocation() - Head.GetLocation();
    if (To.Size() * FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * .5)) / .84 > Range) return false;
    if (FVector::DotProduct(To.GetSafeNormal(), Head.GetUnitAxis(EAxis::X)) < -.35) return false; // затылок
    return !FApp::CanEverRender() || GetWorld()->GetTimeSeconds() - Body->GetLastRenderTimeOnScreen() < .3f;
}

void UObolonRiderFigure::Mimic(float Closed)
{
    const USkeletalMesh* Model = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
    if (!Model) return;
    const auto& All = Model->GetMorphTargets();
    Body->MorphTargetWeights.Init(0, All.Num()); // SetNumZeroed прежние числа не стирает, а ниже они складываются
    Body->ActiveMorphTargets.Reset();
    for (const FLink& L : Links)
    {
        if (!All.IsValidIndex(L.Morph)) continue;
        const int32 I = L.Channel;
        float W = bFace ? Face.Weight[I] : 0;
        if (I == ObolonFace::BlinkL || I == ObolonFace::BlinkR) W = FMath::Max(W, Closed);
        // Прищур и подъём щеки тоже поднимают нижнее веко: вместе с закрытым глазом они увели бы его сквозь верхнее.
        else if (I == ObolonFace::SquintL || I == ObolonFace::SquintR || I == ObolonFace::CheekRaiseL || I == ObolonFace::CheekRaiseR) W *= 1 - .8f * Closed;
        // Одну форму могут просить два канала: губы в стороны — общий, внутренний край брови — и подъём, и боль.
        float& Shape = Body->MorphTargetWeights[L.Morph];
        Shape = FMath::Min(1.f, Shape + W * L.Part);
    }
    if (bFace && All.IsValidIndex(LipsPart)) Body->MorphTargetWeights[LipsPart] = .7f * FMath::SmoothStep(1.f, 8.f, Face.Jaw) * (1 - Face.Press);
    for (const int32 M : LipsPress) if (bFace && All.IsValidIndex(M)) Body->MorphTargetWeights[M] = Face.Press;
    for (int32 M = 0; M < All.Num(); ++M) if (Body->MorphTargetWeights[M] > .004f) Body->ActiveMorphTargets.Add(All[M], M);
}

void UObolonRiderFigure::Skin(const FVector& Origin)
{
    // Челюсть и глаза — от головы: на сколько лицо попросило.
    const FQuat Skull = Rig.Turn[FObolonRiderRig::Head];
    const FVector Right = Skull.RotateVector(Rig.GetRestBody().GetRightVector()), Above = Skull.RotateVector(Rig.GetRestBody().GetUpVector());
    // Рта внутри у героя нет: шире пяти градусов между губ видна полоска кожи. Дальше вместо челюсти размыкаются губы (Mimic).
    const float Drop = !bFace ? 0 : IsHero() && Face.Jaw > 3 ? 3 + 2 * (1 - FMath::Exp((3 - Face.Jaw) / 2)) : Face.Jaw;
    const FQuat Mouth = FQuat(Right, FMath::DegreesToRadians(Drop)), Look = FQuat(Above, FMath::DegreesToRadians(bFace ? Face.Gaze.X : 0)) * FQuat(Right, FMath::DegreesToRadians(bFace ? -Face.Gaze.Y : 0));
    // Повороты заданы в пространстве компонента; кости, о которых Rig не знает, идут за родителем.
    TArray<FQuat, TInlineAllocator<80>> Turn, Whole;
    Turn.SetNum(Parents.Num());
    Whole.SetNum(Parents.Num());
    for (int32 I = 0; I < Parents.Num() && I < Body->BoneSpaceTransforms.Num(); ++I)
    {
        const int32 Up = Parents[I], K = Driven[I];
        Turn[I] = K != INDEX_NONE ? Rig.Turn[K] : Up != INDEX_NONE ? Turn[Up] : FQuat::Identity;
        if (bFace && K == INDEX_NONE && I == JawBone) Turn[I] = Mouth * Turn[I];
        if (bFace && K == INDEX_NONE && (I == EyeBone[0] || I == EyeBone[1])) Turn[I] = Look * Turn[I];
        Whole[I] = Turn[I] * RestWhole[I].GetRotation();
        FTransform Local = RestLocal[I];
        Local.SetRotation((Up != INDEX_NONE ? Whole[Up].Inverse() * Whole[I] : Whole[I]).GetNormalized());
        if (K == FObolonRiderRig::Pelvis) Local.SetLocation(Up != INDEX_NONE ? RestWhole[Up].InverseTransformPosition(Rig.PelvisAt) : Rig.PelvisAt);
        Body->BoneSpaceTransforms[I] = Local;
    }
    if (bHeadless && Shade)
    {
        Shade->BoneSpaceTransforms = Body->BoneSpaceTransforms;
        Shade->RefreshBoneTransforms();
        for (int32 I = 0; I < Driven.Num(); ++I) if (Driven[I] == FObolonRiderRig::Neck) Body->BoneSpaceTransforms[I].SetScale3D(FVector(.001)); // с шеей: иначе из ворота торчит обрубок
    }
    Body->RefreshBoneTransforms();
}

void UObolonRiderFigure::Dress()
{
    using R = FObolonRiderRig;
    const USkeletalMesh* Model = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
    const USkeleton* Bones = Model ? Model->GetSkeleton() : nullptr;
    float Sum = 0;
    for (const auto& P : Mix.Parts) Sum += P.Weight;
    if (!Bones || Sum <= .01f) return;
    const FQuat Facing = Mix.Facing * FRotator(0, -90, 0).Quaternion(); // скелет смотрит вдоль Y
    TArray<FQuat, TInlineAllocator<96>> Whole;
    Whole.SetNum(RestLocal.Num());
    for (int32 I = 0; I < RestLocal.Num(); ++I)
    {
        const int32 Up = Parents[I], K = Driven[I];
        FQuat Local = ClipLocal[I].GetRotation();
        const bool bLeg = K >= R::Thigh && K <= R::Foot || K >= R::ThighR && K <= R::FootR || K == R::Toes || K == R::ToesR;
        const int32 B = bLeg ? INDEX_NONE : Bones->GetReferenceSkeleton().FindBoneIndex(Model->GetRefSkeleton().GetBoneName(I));
        if (B != INDEX_NONE)
        {
            FQuat Sum4(0, 0, 0, 0);
            for (const auto& P : Mix.Parts)
            {
                FTransform T = ClipLocal[I];
                P.Motion->GetBoneTransform(T, FSkeletonPoseBoneIndex(B), double(P.Time), false);
                const FQuat Q = T.GetRotation();
                Sum4 += Q * ((Q | Local) < 0 ? -P.Weight : P.Weight);
            }
            Local = Sum4.GetNormalized();
        }
        Whole[I] = Up != INDEX_NONE ? Whole[Up] * Local : Local;
        // Веки моргают сами, таз и ноги держат опору.
        if (K == INDEX_NONE || bLeg || K == R::Pelvis || (K >= R::LidTop && K < R::Fingers)) continue;
        // Голова наполовину остаётся на взгляде.
        const float Part = Mix.Part * (K == R::Head ? .5f : K == R::Neck ? .75f : 1.f);
        const FQuat Was = Rig.Turn[K];
        Rig.Turn[K] = MixPath.Step(K, Was, (Facing * Whole[I] * ClipTurn[I].Inverse()).GetNormalized(), Part);
        if (K == R::Head) for (int32 L = R::LidTop; L < R::Fingers; ++L) Rig.Turn[L] = Rig.Turn[K] * Was.Inverse() * Rig.Turn[L];
    }
    for (int32 I = R::Spine1; I <= R::Head; ++I) Rig.Child(I, I - 1);
    const FVector Fore = Mix.Facing.GetForwardVector(), Side = Mix.Facing.GetRightVector();
    for (int32 S = 0; S < 2; ++S)
    {
        if (Mix.Open[S] != 0 || Mix.Swing[S] != 0 || Mix.Bend[S] != 0)
        {
            auto Turned = [&](const FVector& Axis, float Degrees) { return FQuat(Axis, FMath::DegreesToRadians(Degrees * Mix.Part)); };
            const FQuat Whole_ = Turned(Fore, S ? Mix.Open[S] : -Mix.Open[S]) * Turned(Side, -Mix.Swing[S]), Low = Whole_ * Turned(Side, -Mix.Bend[S]);
            Rig.Turn[R::UpperArm + S * R::Side] = Whole_ * Rig.Turn[R::UpperArm + S * R::Side];
            for (const int32 K : {R::LowerArm + S * R::Side, R::Hand + S * R::Side}) Rig.Turn[K] = Low * Rig.Turn[K];
            for (int32 K = R::Fingers + 15 * S; K < R::Fingers + 15 * S + 15; ++K) Rig.Turn[K] = Low * Rig.Turn[K];
        }
        Rig.Child(R::Clavicle + S * R::Side, R::Spine3);
        for (const int32 I : {R::UpperArm, R::LowerArm, R::Hand}) Rig.Child(I + S * R::Side, I + S * R::Side - 1);
        Rig.Slack[S] = FQuat::Slerp(Rig.Slack[S], FQuat::Identity, Mix.Part);
    }
}

// Записи сняты с шагом в 1/30 секунды и между снимками идут по прямой. Среднее по соседним убирает излом на каждом снимке.
static void Softly(const UAnimSequence* Motion, FTransform& Local, int32 Bone, double Time)
{
    const double Long = Motion->GetPlayLength();
    FTransform A = Local, B = Local, C = Local;
    Motion->GetBoneTransform(A, FSkeletonPoseBoneIndex(Bone), FMath::Clamp(Time - 1. / 60, 0., Long), false);
    Motion->GetBoneTransform(B, FSkeletonPoseBoneIndex(Bone), FMath::Clamp(Time, 0., Long), false);
    Motion->GetBoneTransform(C, FSkeletonPoseBoneIndex(Bone), FMath::Clamp(Time + 1. / 60, 0., Long), false);
    const FQuat Q = B.GetRotation();
    auto Near = [&Q](const FQuat& X) { return (X | Q) < 0 ? X * -1. : X; };
    Local = FTransform((Near(A.GetRotation()) + Q * 2. + Near(C.GetRotation())).GetNormalized(), (A.GetLocation() + B.GetLocation() * 2 + C.GetLocation()) / 4, B.GetScale3D());
}

FVector UObolonRiderFigure::GetClipSole(const UAnimSequence* Motion, float Time, const FTransform& At, int32 S) const
{
    FObolonRiderRig Own = Rig;
    Read(Motion, Time, At, FVector::ZeroVector, Own);
    return Own.GetSole(S).GetLocation();
}

FVector UObolonRiderFigure::GetClipPelvis(const UAnimSequence* Motion, float Time) const
{
    const USkeletalMesh* Model = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
    const USkeleton* Bones = Model ? Model->GetSkeleton() : nullptr;
    FTransform At;
    for (int32 I = Bones && Motion ? Driven.Find(FObolonRiderRig::Pelvis) : INDEX_NONE; I != INDEX_NONE; I = Parents[I])
    {
        FTransform Local = RestLocal[I];
        const int32 B = Bones->GetReferenceSkeleton().FindBoneIndex(Model->GetRefSkeleton().GetBoneName(I));
        if (B != INDEX_NONE) Softly(Motion, Local, B, Time);
        At = At * Local;
    }
    return At.GetLocation();
}

void UObolonRiderFigure::Sample(const UAnimSequence* Motion, double Time, FBones& Whole) const
{
    const USkeletalMesh* Model = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
    const USkeleton* Bones = Model ? Model->GetSkeleton() : nullptr;
    Whole.SetNum(ClipLocal.Num());
    for (int32 I = 0; I < ClipLocal.Num(); ++I)
    {
        FTransform Local = ClipLocal[I];
        const int32 B = Bones ? Bones->GetReferenceSkeleton().FindBoneIndex(Model->GetRefSkeleton().GetBoneName(I)) : INDEX_NONE;
        if (B != INDEX_NONE) Softly(Motion, Local, B, Time);
        Whole[I] = Parents[I] != INDEX_NONE ? Local * Whole[Parents[I]] : Local;
    }
}

void UObolonRiderFigure::Read(const UAnimSequence* Motion, double Time, const FTransform& At, const FVector& Origin, FObolonRiderRig& Own) const
{
    using R = FObolonRiderRig;
    FBones Whole;
    Sample(Motion, Time, Whole);
    for (int32 I = 0; I < RestLocal.Num(); ++I)
    {
        const int32 K = Driven[I];
        if (K == INDEX_NONE) continue;
        Own.Turn[K] = (At.GetRotation() * Whole[I].GetRotation() * ClipTurn[I].Inverse()).GetNormalized();
        if (K == R::Pelvis) Own.At[K] = Own.PelvisAt = At.TransformPosition(Whole[I].GetLocation()) - Origin;
    }
    // Суставы — по костям героя: у снятого человека они другой длины, и рука, которую ведут к краю, дёрнулась бы.
    for (int32 I = R::Spine1; I <= R::Head; ++I) Own.Child(I, I - 1);
    for (int32 S = 0; S < 2; ++S)
    {
        const int32 K = S * R::Side;
        Own.Child(R::Clavicle + K, R::Spine3);
        for (const int32 I : {R::UpperArm, R::LowerArm, R::Hand}) Own.Child(I + K, I + K - 1);
        Own.Child(R::Thigh + K, R::Pelvis);
        for (const int32 I : {R::Calf, R::Foot}) Own.Child(I + K, I + K - 1);
    }
}

void UObolonRiderFigure::Learn(const UAnimSequence* Motion)
{
    using R = FObolonRiderRig;
    if (!Motion || !Body || Lifts.Of == Motion) return;
    Lifts = FLifts();
    Lifts.Of = Motion;
    constexpr float Clear = 5; // от сустава до кожи
    constexpr int32 Wide = 4;  // за сколько шестидесятых секунды рука начинает подниматься
    const int32 Count = FMath::CeilToInt(Motion->GetPlayLength() * 60) + 1;
    TArray<float> Deep[2][2];
    R Own = Rig;
    for (int32 I = 0; I < Count; ++I)
    {
        Read(Motion, I / 60., FTransform::Identity, FVector::ZeroVector, Own);
        for (int32 S = 0; S < 2; ++S)
            for (int32 J = 0; J < 2; ++J) Deep[S][J].Add(FMath::Max(0.f, Clear - float(Own.At[(J ? R::LowerArm : R::Hand) + S * R::Side].Z)));
    }
    for (int32 S = 0; S < 2; ++S)
        for (int32 J = 0; J < 2; ++J)
        {
            // Худшее из соседних кадров, потом дважды среднее по вдвое меньшему окну: нигде не меньше нужного и без изломов.
            auto Pass = [Count](const TArray<float>& From, int32 Half, bool bWorst)
            {
                TArray<float> To;
                for (int32 I = 0; I < Count; ++I)
                {
                    float V = 0;
                    for (int32 K = -Half; K <= Half; ++K) { const float X = From[FMath::Clamp(I + K, 0, Count - 1)]; V = bWorst ? FMath::Max(V, X) : V + X / (2 * Half + 1); }
                    To.Add(V);
                }
                return To;
            };
            Lifts.By[S][J] = Pass(Pass(Pass(Deep[S][J], Wide, true), Wide / 2, false), Wide / 2, false);
        }
}

void UObolonRiderFigure::Play(const FVector& Origin)
{
    using R = FObolonRiderRig;
    R Own = Rig;
    Read(Clip.Motion, Clip.Time, Clip.At, Origin, Own);
    // Моргание — расчётное, пальцы на рукояти тоже: оружие остаётся в кулаке.
    auto Keep = [&](int32 First, int32 Count, int32 Parent) { for (int32 K = First; K < First + Count; ++K) Own.Turn[K] = Own.Turn[Parent] * Rig.Turn[Parent].Inverse() * Rig.Turn[K]; };
    Keep(R::LidTop, 4, R::Head);
    if (Clip.bArmed) Keep(R::Fingers + 15, 15, R::HandR);
    if (Clip.Busy > 0)
    {
        // Рука держится за грудь клипа, а движется как в расчёте. Убрала оружие — расчёт уже ведёт её к бедру, а она идёт сразу к клипу.
        const bool bLeads = Clip.Busy >= 1 || bBusyFresh;
        const FQuat Trunk = Own.Turn[R::Spine3], Upper = Own.Turn[R::UpperArmR], Lower = Own.Turn[R::LowerArmR], Fist = Own.Turn[R::HandR];
        auto Ease = [&](int32 K, int32 Of, const FQuat& Was)
        {
            const FQuat Local = Was.Inverse() * Own.Turn[K];
            if (bLeads)
            {
                BusyOff[K] = Rig.Turn[Of].Inverse() * Rig.Turn[K] * Local.Inverse();
                if (BusyOff[K].W < 0) BusyOff[K] = BusyOff[K] * -1.;
            }
            Own.Turn[K] = (Own.Turn[Of] * FQuat::Slerp(FQuat::Identity, BusyOff[K], Clip.Busy) * Local).GetNormalized();
        };
        Ease(R::ClavicleR, R::Spine3, Trunk);
        Ease(R::UpperArmR, R::Spine3, Trunk);
        Ease(R::LowerArmR, R::UpperArmR, Upper);
        Ease(R::HandR, R::LowerArmR, Lower);
        for (int32 K = R::Fingers + 15; K < R::Fingers + 30; ++K) Ease(K, R::HandR, Fist);
        for (const int32 K : {R::ClavicleR, R::UpperArmR, R::LowerArmR, R::HandR}) Own.Child(K, K == R::ClavicleR ? R::Spine3 : K - 1);
    }
    bBusyFresh = Clip.Busy <= 0;
    const FVector Ground = Clip.Floor.GetNormal();
    if (!Ground.IsZero()) Learn(Clip.Motion);
    for (int32 S = 0; S < 2; ++S)
    {
        Own.Pull(S, Clip.Wrist[S] - Origin, Clip.Pull[S]);
        if (!Ground.IsZero())
        {
            auto Lift = [&](int32 J) { const TArray<float>& By = Lifts.By[S][J]; const float X = FMath::Clamp(Clip.Time * 60, 0.f, float(By.Num() - 1)); const int32 I = FMath::Min(int32(X), By.Num() - 2); return FMath::Lerp(By[I], By[I + 1], X - I); };
            const float Wrist = Lift(0), Elbow = Lift(1);
            if (Wrist > 0 || Elbow > 0) Own.Pull(S, Own.At[R::Hand + S * R::Side] + Ground * FMath::Max(Wrist, Elbow * .5f), 1, Ground * (Elbow * 1.5f));
        }
        Own.Slack[S] = FQuat::Slerp(Rig.Slack[S], FQuat::Identity, Clip.Weight);
    }
    FVector Sole[2];
    if (Clip.bFeet) for (int32 S = 0; S < 2; ++S)
    {
        Sole[S] = Own.GetSole(S).GetLocation() + Clip.Feet[S];
        const double Low = Clip.Ground - 1.5 - Origin.Z, Over = Sole[S].Z - Low;
        Sole[S].Z = Low + .5 * (Over + FMath::Sqrt(Over * Over + 2.25));
    }
    Own.BlendFrom(Rig, FVector::ZeroVector, Clip.Weight);
    Figured = FTransform(Rig.Turn[R::Spine3], Origin + Rig.At[R::Spine3]);
    Shown = FTransform(Own.Turn[R::Spine3], Origin + Own.At[R::Spine3]);
    bTwoChests = true;
    if (Clip.bFeet) for (int32 S = 0; S < 2; ++S) Own.Stand(S, Sole[S], 3.2f);
    // Клип тает, а ноги уже идут сами: стопа стоит там, где её держит расчёт, а не скользит между двумя походками.
    if (Clip.bSteps) for (int32 S = 0; S < 2; ++S) Own.Stand(S, Last.Foot(S) - Origin, 3.2f * Clip.Weight);
    Rig = Own;
    Last.Hips = Origin + Rig.PelvisAt;
}

void UObolonRiderFigure::Clear(float Dt)
{
    using R = FObolonRiderRig;
    const FQuat Chest = Rig.Turn[R::Spine3] * Rig.GetRestBody();
    const FVector Ahead = Chest.GetAxisX(), Right = Chest.GetAxisY();
    auto Point = [&](const FVector& At, int32 Bone) { return Rig.At[Bone] + Rig.Turn[Bone].RotateVector(Rig.GetRestBody().RotateVector(At) - Rig.Rest[Bone]); };
    for (int32 S = 0; S < 2; ++S)
    {
        const FVector Arm = Rig.At[R::UpperArm + S * R::Side], Elbow = Rig.At[R::LowerArm + S * R::Side], Hand = Rig.At[R::Hand + S * R::Side], Out = ((S ? Right : -Right) + Ahead * .9).GetSafeNormal(); // локоть уходит наружу и вперёд: назад рука отмахивает короче
        float Want = 0;
        if (Free > 0) for (const FBar& B : Bars)
        {
            const FVector From = Point(B.From, B.Bone), To = Point(B.To, B.Bone);
            for (int32 I = 0; I < 9; ++I)
            {
                const FVector At = I < 4 ? FMath::Lerp(Arm, Elbow, .55 + I * .15) : FMath::Lerp(Elbow, Hand, (I - 3) / 5.);
                const FVector Off = At - FMath::ClosestPointOnSegment(At, From, To);
                const double Along = Off | Out, Lack = B.Near * B.Near - Off.SizeSquared();
                if (Lack <= 0 || Along < -B.Near * .9) continue;
                Want = FMath::Max(Want, float((FMath::Sqrt(Along * Along + Lack) - Along) / FMath::Max(20., FVector::Dist(At, Arm))));
            }
        }
        Want = FMath::Min(Want, .42f) * Free;
        if (Dt > 0) Spread[S] = FMath::FInterpTo(Spread[S], Want, Dt, Want > Spread[S] ? 24.f : 7.f);
        if (Spread[S] > .002f) Rig.Spread(S, ((Elbow - Arm) ^ Out).GetSafeNormal(UE_SMALL_NUMBER, Ahead), Spread[S]);
    }
}

void UObolonRiderFigure::Pose(const FObolonRiderPose& P, float Dt)
{
    Last = P;
    if (Body)
    {
        const FVector Origin = P.Hips - Rig.Rest[FObolonRiderRig::Pelvis];
        Body->SetWorldLocationAndRotation(Origin, FQuat::Identity);
        { TRACE_CPUPROFILER_EVENT_SCOPE(ObPoseSolve); Rig.Solve(P, Origin, Dt); }
        if (Mix.Part > 0) Dress();
        MixPath.bFresh = Mix.Part <= 0 || Mix.Part >= 1; // до следующего перехода сторона снова ближайшая
        bTwoChests = false;
        if (Clip.Motion && Clip.Weight > 0) Play(Origin);
        if (Blend < 1) Rig.BlendFrom(Before, BeforeAt - Origin + (Anchor.IsValid() ? Anchor->GetActorLocation() - AnchorAt : FVector::ZeroVector), FMath::SmoothStep(0.f, 1.f, Blend));
        { TRACE_CPUPROFILER_EVENT_SCOPE(ObPoseClear); Clear(Dt); }
        { TRACE_CPUPROFILER_EVENT_SCOPE(ObPoseSkin); Skin(Origin); }
        // Меряем по костям движка, а не по расчёту.
        Miss = 0;
        if (bThrift) return;
        if (Clip.Motion && Clip.Weight > 0) return; // тело ведёт клип, цели позы ни при чём
        for (int32 S = 0; S < 2; ++S)
        {
            const int32 Hand = FObolonRiderRig::Hand + S * FObolonRiderRig::Side, Foot = FObolonRiderRig::Foot + S * FObolonRiderRig::Side;
            const FVector Palm = Body->GetSocketLocation(FObolonRiderRig::NameOf(Hand)) + Rig.Hold[S];
            const FVector Sole = Body->GetSocketLocation(FObolonRiderRig::NameOf(Foot)) + P.FootTurn(S).Quaternion().RotateVector(FVector(9, 0, -Rig.Rest[Foot].Z));
            Miss = FMath::Max3(Miss, Mix.Part > 0 ? 0.f : float(FVector::Dist(Palm, P.Hand(S))), float(FVector::Dist(Sole, P.Foot(S))));
        }
        return;
    }
    if (Parts.Num() < 10) return;
    const FQuat Q = P.Body.Quaternion();
    const FVector F = Q.GetForwardVector(), R = Q.GetRightVector(), U = Q.GetUpVector();
    const FVector Neck = P.Hips + U * 52;
    if (Parts[0]) Parts[0]->SetWorldTransform(FTransform(Q, P.Hips + U * 26, FVector(.22, .38, .54)));
    if (Parts[1]) Parts[1]->SetWorldTransform(FTransform(Q, Neck + U * 16 + F * 2, FVector(.21, .19, .25)));
    Limb(2, Neck - U * 5 - R * 21, P.HandLeft, 30, 28, -U - R * .6);
    Limb(4, Neck - U * 5 + R * 21, P.HandRight, 30, 28, -U + R * .6);
    Limb(6, P.Hips - R * 10, P.FootLeft, 46, 46, F - R * .3);
    Limb(8, P.Hips + R * 10, P.FootRight, 46, 46, F + R * .3);
}

// ---------------------------------------------------------------- Камера

UObolonMountArm::UObolonMountArm()
{
    TargetArmLength = 420;
    bDoCollisionTest = true;
    ProbeSize = 14;
    bEnableCameraLag = true;
    CameraLagSpeed = 14;
    CameraLagMaxDistance = 90;
    bUseCameraLagSubstepping = true;
}

void UObolonMountArm::BeginPlay()
{
    Super::BeginPlay();
    Shoulder = SocketOffset.Z;
    Aside = SocketOffset.Y;
    SetComponentTickEnabled(false);
}

void UObolonMountArm::Follow(AObolonCharacter* Rider)
{
    Whom = Rider;
    Bob = Swing = 0;
    Jerk = FVector2D::ZeroVector;
    SetComponentTickEnabled(Rider != nullptr);
}

void UObolonMountArm::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    if (const AObolonCharacter* Rider = Whom.Get()) SetWorldRotation(Rider->GetControlRotation() + FRotator(0, Swing, 0));
    SocketOffset.Y = Aside + Jerk.X * BobIntensity;
    SocketOffset.Z = Shoulder + (Bob + Jerk.Y) * BobIntensity;
    Super::TickComponent(Dt, Type, Fn);
}

// ---------------------------------------------------------------- Транспорт для кнопки «взаимодействие»

bool IObolonMountable::CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const
{
    const EObolonMountFail No = Who ? Who->Mount->CanMount(Cast<AActor>(_getUObject())) : EObolonMountFail::Unavailable;
    Why = UObolonMountComponent::Reason(No);
    return No == EObolonMountFail::None;
}

bool IObolonMountable::EnterVehicle(AObolonCharacter* Who) { return Who && Who->Mount->TryMount(Cast<AActor>(_getUObject())); }

bool IObolonMountable::CanExitVehicle(FText& Why) const
{
    FTransform At;
    const EObolonMountFail Now = GetSeat()->CheckDismount(), No = Now != EObolonMountFail::None ? Now : GetExitTransform(At) ? EObolonMountFail::None : EObolonMountFail::NoRoom;
    Why = UObolonMountComponent::Reason(No);
    return No == EObolonMountFail::None;
}

bool IObolonMountable::ExitVehicle()
{
    AObolonCharacter* Rider = GetSeat()->GetRider();
    return Rider && Rider->Mount->TryDismount();
}

bool IObolonMountable::GetExitTransform(FTransform& Out) const
{
    const AObolonCharacter* Rider = GetSeat()->GetRider();
    FVector Centre;
    if (!Rider || !Rider->Mount->FindDismountSpot(Centre)) return false;
    Out = FTransform(FRotator(0, GetSeat()->GetOwner()->GetActorRotation().Yaw, 0), Centre - FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
    return true;
}

// ---------------------------------------------------------------- Седок

UObolonMountSeat::UObolonMountSeat()
{
    EnterText = FText::FromString(TEXT("Сесть"));
    ExitText = FText::FromString(TEXT("Сойти"));
}

FObolonMountSetup UObolonMountSeat::GetSetup() const
{
    FObolonMountSetup S = Saddle;
    S.Seat = Carrier ? Carrier.Get() : const_cast<UObolonMountSeat*>(this);
    S.Socket = Carrier ? CarrierSocket : NAME_None;
    S.HalfSize = FVector2D(HalfSize);
    return S;
}

EObolonMountFail UObolonMountSeat::CheckMount(const AObolonCharacter* Who) const
{
    if (!bUsable) return EObolonMountFail::Unavailable;
    if (Rider && Rider != Who) return EObolonMountFail::Occupied;
    if (IsLed(true)) return EObolonMountFail::Moving;
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    if (M && M->IsMountDown()) return EObolonMountFail::Unavailable;
    return M && (M->IsMountAirborne() || FMath::Abs(M->GetMountSpeed()) > 100) ? EObolonMountFail::Moving : EObolonMountFail::None;
}

EObolonMountFail UObolonMountSeat::CheckDismount() const
{
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    return M && (M->IsMountAirborne() || FMath::Abs(M->GetMountSpeed()) > DismountSpeed) ? EObolonMountFail::Moving : EObolonMountFail::None;
}

bool UObolonMountSeat::Reserve(AObolonCharacter* Who)
{
    if (!Who || (Rider && Rider != Who)) return false;
    Untie(true); // верхом и на привязи сразу не бывает
    Rider = Who;
    if (IObolonMountable* M = Cast<IObolonMountable>(GetOwner())) M->OnRiderChanged(Who);
    return true;
}

void UObolonMountSeat::Release(AObolonCharacter* Who)
{
    if (!Rider || Rider != Who) return;
    Rider = nullptr;
    ShowFigure(nullptr);
    AActor* Owner = GetOwner();
    if (!Owner || Owner->IsActorBeingDestroyed()) return;
    if (IObolonMountable* M = Cast<IObolonMountable>(Owner)) M->OnRiderChanged(nullptr);
    Track(true);
}

void UObolonMountSeat::Describe(const AActor* User, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    D.DisplayName = MountName;
    D.ObjectID = ObjectId;
    D.MaxDistance = S.VehicleDistance;
    D.Priority = S.PriorityVehicle;
    ObolonUse::Fill(D, TEXT("Mount.Enter"), EObolonInteractionType::Mount, IsTied() && !TiedEnterText.IsEmpty() ? TiedEnterText : EnterText);
    if (IsTied() && !IsLed(true)) D.AlternateText = UntieText;
    // Busy — игрок в прыжке или его ещё ставит город: это доли секунды, подсказка из-за них не мигает.
    const EObolonMountFail Why = Who ? Who->Mount->CanMount(GetOwner()) : EObolonMountFail::Unavailable;
    if (Why != EObolonMountFail::None && Why != EObolonMountFail::Busy) ObolonUse::Deny(D, UObolonMountComponent::Reason(Why));
}

void UObolonMountSeat::DescribeExit(FObolonInteractionData& D) const
{
    if (CheckDismount() != EObolonMountFail::None) return;
    D.DisplayName = MountName;
    D.ObjectID = ObjectId;
    ObolonUse::Fill(D, TEXT("Mount.Exit"), EObolonInteractionType::Dismount, ExitText);
}

void UObolonMountSeat::ShowFigure(const UObolonMountComponent* From, const UObolonRiderFigure* Was)
{
    if (From && !Figure)
    {
        Figure = NewObject<UObolonRiderFigure>(GetOwner());
        Figure->SetupAttachment(GetOwner()->GetRootComponent());
        Figure->RegisterComponent();
        // Модель импортирует редактор при первом запуске (Tools/Mounts/UE_Rider.py): до этого её может не быть.
        Figure->Build(RiderMesh);
        Figure->Hide();
    }
    if (!Figure) return;
    if (From) Figure->Show(From, [From](FObolonRiderPose& P) { return From->GetFigurePose(P); }, Was);
    else Figure->Hide();
}

// ---------------------------------------------------------------- Земля

FVector UObolonMountSeat::GetGround() const { return GetOwner()->GetActorLocation() - FVector(0, 0, FootOffset); }
FTransform UObolonMountSeat::GetGroundTransform() const { return FTransform(FRotator(0, GetOwner()->GetActorRotation().Yaw, 0), GetGround()); }

FCollisionQueryParams UObolonMountSeat::Query(const TCHAR* Name) const
{
    FCollisionQueryParams Q(FName(Name), false, GetOwner());
    if (Rider) Q.AddIgnoredActor(Rider);
    if (Beside.IsValid()) Q.AddIgnoredActor(Beside.Get());
    return Q;
}

bool UObolonMountSeat::FindFloor(const FVector& At, float Up, float Down, double& Z) const
{
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, Up), At - FVector(0, 0, Down), ECC_Pawn, Query(TEXT("ObolonMountFloor")))) return false;
    if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < .64) return false;
    Z = Hit.ImpactPoint.Z;
    return true;
}

EObolonMountBar UObolonMountSeat::CheckPlace(const FVector2D& P, double Z) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City) return EObolonMountBar::None; // карта района: только коллизия
    const FVector2D Metres = P / 100;
    if (City->ReadGrid(Metres) & 0x2000) return EObolonMountBar::Wall;
    if (!City->Allows(Metres)) return EObolonMountBar::Edge;
    // Открытые помещения (рынок, проходы) в сетке не отмечены.
    if (const auto* Rooms = UObolonInteriorSubsystem::Get(this); Rooms && !Rooms->InteriorAt(FVector(P, Z + 90)).IsNone()) return EObolonMountBar::Wall;
    return City->NearestUnbuilt(Metres) < 1 ? EObolonMountBar::Edge : EObolonMountBar::None;
}

void UObolonMountSeat::MoveTo(FVector2D P, float Yaw)
{
    AActor* Owner = GetOwner();
    Untie(false);
    if (IObolonMountable* M = Cast<IObolonMountable>(Owner)) M->HaltMount();
    const AObolonCity* City = AObolonCity::Get(this);
    const double Z = City ? City->GroundZ(P) : GetGround().Z;
    Owner->SetActorLocationAndRotation(FVector(P * 100, Z + FootOffset), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    Owner->SetActorTickEnabled(true);
    bMoved = true;
    bSettled = false;
    TriedAt = GiveUpAt = 0;
    Track(true);
}

/** Что мешает стоять здесь. Z — земля. Пусто — место свободно. */
FString UObolonMountSeat::TakenBy(const FVector& At, double Z) const
{
    FCollisionQueryParams Q = Query(TEXT("ObolonMountSettle"));
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (const APawn* Player = PC->GetPawn()) Q.AddIgnoredActor(Player); // его город ставит отдельно
    const FVector Half(HalfSize.X, HalfSize.Y, FMath::Max(5., HalfSize.Z - 11)); // ниже 22 см — бордюр и неровности
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByChannel(Hits, FVector(At.X, At.Y, Z + 22 + Half.Z), GetOwner()->GetActorQuat(), ECC_Pawn, FCollisionShape::MakeBox(Half), Q);
    for (const FOverlapResult& O : Hits)
        if (const auto* C = Cast<UStaticMeshComponent>(O.GetComponent()); O.bBlockingHit) return FString::Printf(TEXT("%s/%s"), *GetNameSafe(O.GetActor()), C ? *GetNameSafe(C->GetStaticMesh()) : *GetNameSafe(O.GetComponent()));
    return FString();
}

bool UObolonMountSeat::Settle()
{
    if (bSettled) return true;
    AActor* Owner = GetOwner();
    if (IsTied())
    {
        const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
        const auto* Mounts = UObolonMountSubsystem::Get(this);
        // Стойку убрали из города, место сломано или его занял другой: дальше стоит сам по себе.
        const AObolonMountStand* Stand = FindStand();
        const FObolonStandSlot* Slot = Stand ? Stand->GetSlot(StandSlot) : nullptr;
        if (!Registry || !Registry->FindObject(StandId) || (Stand && (!Slot || Slot->bBroken)) || (Mounts && Mounts->FindAt(StandId, StandSlot, ObjectId) != NAME_None)) { UE_LOG(LogObolonMount, Warning, TEXT("%s: place %d of %s is gone"), *ObjectId.ToString(), StandSlot, *StandId.ToString()); Untie(false); }
        else
        {
            const FTransform Place = Stand ? Stand->GetPlace(StandSlot) : GetGroundTransform();
            const AObolonCity* Map = AObolonCity::Get(this);
            double Z = 0;
            if (Map && Map->NearestUnbuilt(FVector2D(Place.GetLocation()) / 100) < 2) return false;
            Beside = const_cast<AObolonMountStand*>(Stand);
            if (!FindFloor(Place.GetLocation(), 150, 350, Z)) return false;
            Owner->SetActorLocationAndRotation(FVector(Place.GetLocation().X, Place.GetLocation().Y, Z + FootOffset), Place.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
            bSettled = true;
            GiveUpAt = 0;
            Track(true);
            return true;
        }
    }
    const FVector Base = GetGround();
    const AObolonCity* City = AObolonCity::Get(this);
    if (City && City->NearestUnbuilt(FVector2D(Base) / 100) < 2) return false;
    // Коллизия земли готовится в фоне и появляется позже самой ячейки: не нашли пол — пробуем ещё, а не падаем под карту.
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < TriedAt + .2) return false;
    TriedAt = Now;
    if (GiveUpAt <= 0) GiveUpAt = Now + 30;
    // Земля строится частями, и соседняя часть бывает готова раньше: первые секунды ждём пол на своём месте, а не уходим к соседнему.
    double Z = 0;
    if (Now < GiveUpAt - 22 && !FindFloor(Base, 150, 350, Z)) return false;
    // Сначала само место, потом круги вокруг: там мог появиться предмет или стена.
    FString Why;
    for (int32 Lap = 0; Lap < 9; ++Lap) for (int32 K = 0; K < (Lap ? 12 : 1); ++K)
    {
        const FVector At = Base + FRotator(0, K * 30, 0).Vector() * Lap * 70;
        const FString No = CheckPlace(FVector2D(At), At.Z) != EObolonMountBar::None ? TEXT("wall or edge") : !FindFloor(At, 150, 350, Z) ? TEXT("no floor") : TakenBy(At, Z);
        if (!No.IsEmpty()) { if (!Lap) Why = No; continue; }
        if (Lap) UE_LOG(LogObolonMount, Log, TEXT("%s: place %s is taken (%s), stands %.1f m away"), *ObjectId.ToString(), *(Base / 100).ToString(), *Why, Lap * .7);
        Owner->SetActorLocation(FVector(At.X, At.Y, Z + FootOffset), false, nullptr, ETeleportType::TeleportPhysics);
        bSettled = true;
        GiveUpAt = 0;
        Track(true);
        // Обломки, скамейки и кусты ячейка ставит позже земли: когда встанут, место проверяется ещё раз.
        if (!Rider) GetWorld()->GetTimerManager().SetTimer(Recheck, this, &UObolonMountSeat::CheckClear, .5f, true);
        return true;
    }
    if (Now > GiveUpAt)
    {
        UE_LOG(LogObolonMount, Warning, TEXT("%s: no free place around %s"), *Owner->GetName(), *Base.ToString());
        GiveUpAt = Now + 30; // остаётся на месте и ждёт дальше: лучше так, чем внутри стены
    }
    return false;
}

void UObolonMountSeat::CheckClear()
{
    const FVector Ground = GetGround();
    const AObolonCity* City = AObolonCity::Get(this);
    const bool bWait = bSettled && !Rider && City && City->NearestPlain(FVector2D(Ground) / 100) < 2;
    if (bWait) return;
    GetWorld()->GetTimerManager().ClearTimer(Recheck);
    if (!bSettled || Rider || IsTied() || bLed || TakenBy(Ground, Ground.Z).IsEmpty()) return;
    if (IObolonMountable* M = Cast<IObolonMountable>(GetOwner())) M->HaltMount();
    GetOwner()->SetActorTickEnabled(true);
    bSettled = false;
    TriedAt = GiveUpAt = 0;
}

// ---------------------------------------------------------------- Коновязь и парковка

FVector2D UObolonMountSeat::At(const FWay& W, double S)
{
    const double Q = S * S, C = Q * S;
    return W.A * (2 * C - 3 * Q + 1) + W.Ta * (C - 2 * Q + S) + W.B * (3 * Q - 2 * C) + W.Tb * (C - Q);
}

// Сначала поворачивается с места на путь, потом идёт вдоль него, в конце смотрит как стойка.
float UObolonMountSeat::Heading(const FWay& W, double S)
{
    if (!W.bAlong) return W.YawA + FMath::FindDeltaAngleDegrees(W.YawA, W.YawB) * S;
    const FVector2D D = At(W, FMath::Min(1., S + .02)) - At(W, FMath::Max(0., S - .02));
    const float Along = D.IsNearlyZero(.01) ? W.YawB : FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
    const float First = W.YawA + FMath::FindDeltaAngleDegrees(W.YawA, Along) * FMath::SmoothStep(0., .3, S);
    return First + FMath::FindDeltaAngleDegrees(First, W.YawB) * FMath::SmoothStep(.72, 1., S);
}

bool UObolonMountSeat::IsClear(const FWay& W, const FCollisionQueryParams& Q) const
{
    double Z = GetGround().Z;
    const FVector Half(HalfSize.X - 8, FMath::Max(8., HalfSize.Y - 4), FMath::Max(5., HalfSize.Z - 20));
    const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector2D::Distance(W.A, W.B) / 45), 4, 24);
    for (int32 I = 1; I <= Steps; ++I)
    {
        const double S = double(I) / Steps;
        const FVector2D P = At(W, S);
        double Next;
        if (CheckPlace(P, Z) != EObolonMountBar::None || !FindFloor(FVector(P, Z), 45, 70, Next)) return false;
        Z = Next;
        if (GetWorld()->OverlapBlockingTestByChannel(FVector(P, Z + 40 + Half.Z), FRotator(0, Heading(W, S), 0).Quaternion(), ECC_Pawn, FCollisionShape::MakeBox(Half), Q)) return false;
    }
    return true;
}

bool UObolonMountSeat::FindWay(const FTransform& To, const AActor* Stand, const AActor* User)
{
    FCollisionQueryParams Q = Query(TEXT("ObolonMountLead"));
    if (Stand) Q.AddIgnoredActor(Stand);
    if (User) Q.AddIgnoredActor(User);
    const FVector Ground = GetGround(), Goal = To.GetLocation();
    const FVector2D Face(To.GetRotation().GetForwardVector()), Now(GetOwner()->GetActorForwardVector());
    const double D = FVector2D::Distance(FVector2D(Ground), FVector2D(Goal));
    // Прямо, шире, с заходом сзади, сначала туда, куда смотрит сейчас.
    static const double Last[] = {1, 1.8, 2.6, 1.2, 0}, First[] = {0, 0, 0, 1, 0};
    for (int32 I = 0; I < 5; ++I)
    {
        FWay W;
        W.A = FVector2D(Ground);
        W.B = FVector2D(Goal);
        const FVector2D Entry = W.B - Face * FMath::Min(260., D * .8);
        W.Tb = Face * FMath::Min(D, 320.) * Last[I];
        W.Ta = First[I] > 0 ? Now * FMath::Min(D, 260.) : (Entry - W.A) * FMath::Max(1., Last[I]);
        W.YawA = GetOwner()->GetActorRotation().Yaw;
        W.YawB = To.Rotator().Yaw;
        if (D < 45 || I == 4) W.bAlong = false; // уже почти на месте: сдвигается боком
        if (!W.bAlong) W.Ta = W.Tb = W.B - W.A;
        if (I == 4 && D > 260) break;
        if (!IsClear(W, Q)) continue;
        double Long = 0;
        for (int32 K = 0; K < 8; ++K) Long += FVector2D::Distance(At(W, K / 8.), At(W, (K + 1) / 8.));
        W.Seconds = FMath::Max3(.7, Long / 135, FMath::Abs(FMath::FindDeltaAngleDegrees(W.YawA, W.YawB)) / 80.);
        Way = W;
        return true;
    }
    return false;
}

bool UObolonMountSeat::TieTo(const AObolonMountStand* Stand, int32 Slot, AActor* User)
{
    if (!Stand || Rider || IsTied() || !Stand->GetSlot(Slot)) return false;
    StandId = Stand->GetId();
    StandSlot = Slot;
    Beside = const_cast<AObolonMountStand*>(Stand);
    Go(Way, User, false);
    return true;
}

void UObolonMountSeat::Go(const FWay& W, AActor* User, bool bSmall)
{
    if (IObolonMountable* M = Cast<IObolonMountable>(GetOwner())) M->HaltMount();
    Way = W;
    bLed = true;
    bFidget = bSmall;
    LedFor = Waited = LeadSpeed = 0;
    bMoved = bSettled = true;
    bYield = User != nullptr;
    if (AObolonCharacter* Who = Cast<AObolonCharacter>(User)) Passer = Who;
    GetOwner()->SetActorTickEnabled(true);
}

bool UObolonMountSeat::Fidget(const FVector2D& Shift, float Turn, float Seconds)
{
    const AObolonMountStand* Stand = FindStand();
    if (!IsTied() || bLed || Rider || !bSettled || !Stand) return false;
    const FTransform To = FTransform(FRotator(0, Turn, 0), FVector(Shift, 0)) * Stand->GetPlace(StandSlot);
    FWay W;
    W.A = FVector2D(GetGround());
    W.B = FVector2D(To.GetLocation());
    W.Ta = W.Tb = W.B - W.A;
    W.YawA = GetOwner()->GetActorRotation().Yaw;
    W.YawB = To.Rotator().Yaw;
    W.bAlong = false;
    W.Seconds = Seconds;
    if (!IsClear(W, Query(TEXT("ObolonMountFidget")))) return false;
    Go(W, nullptr, true);
    return true;
}

bool UObolonMountSeat::Lead(float Dt)
{
    if (!bLed) return false;
    AActor* Owner = GetOwner();
    const FVector Was = GetGround();
    // Игрок стоит на пути: ждёт, пока отойдёт, а потом проходит, не толкая.
    if (AObolonCharacter* Who = Passer.Get(); Who && bYield)
    {
        const double S = FMath::Min(1., (LedFor + .35) / Way.Seconds);
        const FVector L = FTransform(FRotator(0, Heading(Way, S), 0), FVector(At(Way, S), Was.Z)).InverseTransformPositionNoScale(Who->GetActorLocation());
        if (FMath::Abs(L.X) < HalfSize.X + 60 && FMath::Abs(L.Y) < HalfSize.Y + 38)
        {
            if (Waited <= 0) if (AObolonPlayer* P = AObolonPlayer::Get(Who)) P->Say(FText::FromString(TEXT("Отойдите немного: вы стоите на пути")));
            if ((Waited += Dt) < 2.2f) { LeadSpeed = 0; return true; }
            Who->MoveIgnoreActorAdd(Owner);
            GetWorld()->GetTimerManager().SetTimer(PartTimer, this, &UObolonMountSeat::Part, .25f, true);
        }
    }
    LedFor += Dt;
    const double T = FMath::Min(1., double(LedFor) / FMath::Max(.05f, Way.Seconds)), S = T * T * (3 - 2 * T);
    const FVector2D P = At(Way, S);
    double Z;
    if (!FindFloor(FVector(P, Was.Z), 60, 90, Z)) Z = Was.Z;
    Owner->SetActorLocationAndRotation(FVector(P, Z + FootOffset), FRotator(0, Heading(Way, S), 0), false, nullptr, ETeleportType::TeleportPhysics);
    LeadSpeed = Dt > 0 ? FVector::Dist2D(Was, GetGround()) / Dt : 0;
    if (T < 1) { Track(false); return true; }
    const bool bFar = !bFidget;
    bLed = bFidget = false;
    LeadSpeed = 0;
    if (!IsTied()) Beside = nullptr; // отошёл от стойки: дальше она такая же преграда, как все
    Track(true);
    if (AObolonMountStand* Stand = bFar && IsTied() ? FindStand() : nullptr) Stand->SlotChanged(StandSlot);
    return true;
}

void UObolonMountSeat::Part()
{
    AObolonCharacter* Who = Passer.Get();
    if (Who && !Who->Mount->IsRiding())
    {
        const FVector L = GetGroundTransform().InverseTransformPositionNoScale(Who->GetActorLocation());
        if (FMath::Abs(L.X) < HalfSize.X + 45 && FMath::Abs(L.Y) < HalfSize.Y + 45) return;
    }
    if (Who) Who->MoveIgnoreActorRemove(GetOwner());
    GetWorld()->GetTimerManager().ClearTimer(PartTimer);
}

void UObolonMountSeat::Untie(bool bBack)
{
    if (!IsTied()) return;
    AObolonMountStand* Stand = FindStand();
    const int32 Slot = StandSlot;
    Beside = Stand;
    StandId = NAME_None;
    StandSlot = INDEX_NONE;
    bLed = bFidget = false;
    bMoved = true;
    const IObolonMountable* M = Cast<IObolonMountable>(GetOwner());
    if (bBack && Stand && M && M->GetKind() == EObolonMountKind::Scooter)
    {
        // Колесо выходит из фиксатора назад; пока не вышло, стойка не мешает.
        FWay W;
        W.YawA = W.YawB = GetOwner()->GetActorRotation().Yaw;
        W.A = FVector2D(GetGround());
        W.bAlong = false;
        for (const double Back : {95., 70., 45.})
        {
            W.B = W.A - FVector2D(GetOwner()->GetActorForwardVector()) * Back;
            W.Ta = W.Tb = W.B - W.A;
            W.Seconds = Back / 210;
            FCollisionQueryParams Q = Query(TEXT("ObolonMountBack"));
            if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (const APawn* Who = PC->GetPawn()) Q.AddIgnoredActor(Who);
            if (!IsClear(W, Q)) continue;
            Go(W, nullptr, false);
            break;
        }
    }
    if (!bLed) Beside = nullptr;
    GetOwner()->SetActorTickEnabled(true);
    Track(true);
    if (Stand) Stand->SlotChanged(Slot);
}

AObolonMountStand* UObolonMountSeat::FindStand() const
{
    const auto* Registry = IsTied() ? UObolonWorldRegistrySubsystem::Get(this) : nullptr;
    return Registry ? Cast<AObolonMountStand>(Registry->GetCellObjectActor(StandId)) : nullptr;
}

// ---------------------------------------------------------------- Реестр мира и сохранение

void UObolonMountSeat::Track(bool bAlways)
{
    if (Rider) bMoved = true;
    const FIntPoint Now = UObolonWorldRegistrySubsystem::CellAt(GetOwner()->GetActorLocation());
    if (Now == Cell && !bAlways) return;
    Cell = Now;
    if (auto* Registry = ObjectId.IsNone() ? nullptr : UObolonWorldRegistrySubsystem::Get(this)) Registry->NotifyObjectMoved(ObjectId);
}

void UObolonMountSeat::Setup(const FObolonCellObject& Object)
{
    ObjectId = Object.ObjectId;
    const FString Stand = Object.Param(TEXT("Stand"));
    HomeStand = Stand.IsEmpty() ? NAME_None : FName(*Stand);
    HomeSlot = FCString::Atoi(*Object.Param(TEXT("Slot")));
}

void UObolonMountSeat::Save(FObolonCellObjectState& State, FObolonMountSaveState Own) const
{
    State.bMoved = bMoved;
    if (!bMoved) return; // нетронутый транспорт известен из списка мест
    State.Transform = FTransform(FRotator(0, GetOwner()->GetActorRotation().Yaw, 0), GetOwner()->GetActorLocation());
    Own.Class = FSoftClassPath(GetOwner()->GetClass());
    Own.bOccupied = Rider != nullptr;
    Own.Rider = Rider ? FName(TEXT("Player")) : NAME_None;
    if (IsTied() && !Rider)
    {
        const bool bHorse = Own.Kind == EObolonMountKind::Horse;
        (bHorse ? Own.HitchingPostID : Own.ParkingStationID) = StandId;
        Own.ParkingSlotID = FName(*FString::FromInt(StandSlot));
        (bHorse ? Own.bTethered : Own.bParked) = true;
    }
    ObolonState::Pack(Own, State);
}

// Место уже поставил реестр. Седок возвращается отдельно (AObolonPlayer), здесь транспорт свободен.
void UObolonMountSeat::Load(const FObolonCellObjectState& State, FObolonMountSaveState& Own)
{
    bMoved = State.bMoved;
    bSettled = false;
    TriedAt = GiveUpAt = 0;
    ObolonState::Unpack(State, Own);
    bLed = bFidget = false;
    Beside = nullptr;
    StandId = bMoved ? Own.Stand() : HomeStand;
    StandSlot = StandId.IsNone() ? INDEX_NONE : bMoved ? Own.Slot() : HomeSlot;
    GetOwner()->SetActorTickEnabled(true);
}
