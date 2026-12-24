#include "ObolonReins.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

namespace ObolonReins
{
    enum { Neck1, Neck2, Neck3, Chest, HeadL, HeadR };
    constexpr int32 Smooth = 6; // отрезков между опорными точками
    constexpr double Width = 1.9, Thick = .5;
    /** Опорные точки в исходной позе, см: вперёд, вбок, вверх. Шея с гривой здесь ровно на столько широкая. */
    struct FHeld { int32 Bone; double F, Y, Z; };
    static const FHeld Side[] = {{Neck3, 105, 12.5, 166.5}, {Neck2, 92, 17.5, 170}, {Neck1, 76, 18.5, 174.5}};
}

UObolonReins::UObolonReins(const FObjectInitializer& Init) : Super(Init)
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    bReceivesDecals = false;
    SetCullDistance(6000);
}

bool UObolonReins::Bind(USkeletalMeshComponent* Horse)
{
    static const TCHAR* Bones[] = {TEXT("Neck_01"), TEXT("Neck_02"), TEXT("Neck_03"), TEXT("Chest"), TEXT("BitL"), TEXT("BitR")};
    const FReferenceSkeleton& Ref = Horse->GetSkeletalMeshAsset()->GetRefSkeleton();
    for (int32 I = 0; I < 6; ++I)
    {
        Names[I] = FName(Bones[I]);
        const int32 Bone = Ref.FindBoneIndex(Names[I]);
        if (Bone == INDEX_NONE) return false;
        Back[I] = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Bone).Inverse();
    }
    for (const TCHAR* Name : {TEXT("ReinL"), TEXT("ReinR")}) if (Ref.FindBoneIndex(FName(Name)) == INDEX_NONE) return false;
    // Модель может смотреть вдоль любой оси: перёд и право — по удилам.
    const FVector L = Back[4].Inverse().GetLocation(), R = Back[5].Inverse().GetLocation(), Mid = (L + R) / 2;
    Fwd = FVector(Mid.X, Mid.Y, 0).GetSafeNormal();
    Right = (R - L).GetSafeNormal();
    Body = Horse;
    AddTickPrerequisiteComponent(Horse);
    return true;
}

FVector UObolonReins::On(int32 Bone, const FVector& Rest) const
{
    const FVector InModel = Fwd * Rest.X + Right * Rest.Y + FVector(0, 0, Rest.Z);
    return Body->GetSocketTransform(Names[Bone]).TransformPosition(Back[Bone].TransformPosition(InModel));
}

void UObolonReins::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if (!Body) return;
    Held = FMath::FInterpConstantTo(Held, bHeld ? 1.f : 0.f, Dt, 3.f);
    if (bBuilt && !Body->WasRecentlyRendered(.5f)) return;
    Lay();
}

void UObolonReins::Lay()
{
    using namespace ObolonReins;
    const float Grab = FMath::SmoothStep(0.f, 1.f, Held);
    const FTransform Turn = Body->GetComponentTransform();
    const FVector WRight = Turn.TransformVectorNoScale(Right), WFwd = Turn.TransformVectorNoScale(Fwd);
    // Левое кольцо, шея, левая рука, петля, правая рука, шея, правое кольцо. Вместе с точкой — куда смотрит плоская сторона.
    TArray<FVector, TInlineAllocator<16>> Knots, Flat;
    auto Add = [&](const FVector& P, const FVector& N) { Knots.Add(P); Flat.Add(N); };
    auto Hand = [&](int32 S)
    {
        const double Out = S ? 1 : -1;
        return FMath::Lerp(On(Chest, FVector(47, 10.5 * Out, 174)), Body->GetSocketLocation(S ? TEXT("ReinR") : TEXT("ReinL")), double(Grab));
    };
    const FVector HandL = Hand(0), HandR = Hand(1);
    const double Lift = 1.2 * Grab;
    Add(Body->GetSocketLocation(Names[HeadL]) - WRight * 1.4, -WRight);
    for (const FHeld& H : Side) Add(On(H.Bone, FVector(H.F, -H.Y, H.Z + Lift)), -WRight);
    Add(HandL, -WRight);
    Add(FMath::Lerp(On(Chest, FVector(51, 0, 174.5)), (HandL + HandR) / 2 - FVector(0, 0, 4.5) + WFwd * 1.5, double(Grab)), WFwd);
    Add(HandR, WRight);
    for (int32 I = 2; I >= 0; --I) Add(On(Side[I].Bone, FVector(Side[I].F, Side[I].Y, Side[I].Z + Lift)), WRight);
    Add(Body->GetSocketLocation(Names[HeadR]) + WRight * 1.4, WRight);

    // Гладкая кривая через точки и плоский ремень вдоль неё: по восемь вершин на сечение, у каждой грани свои.
    Points.Reset();
    Normals.Reset();
    Tangents.Reset();
    const FTransform Mine = GetComponentTransform();
    const int32 Spans = Knots.Num() - 1, Rings = Spans * Smooth + 1;
    Length = 0;
    FVector Last = Knots[0];
    for (int32 R = 0; R < Rings; ++R)
    {
        const int32 I = FMath::Min(R / Smooth, Spans - 1);
        const double T = double(R - I * Smooth) / Smooth, T2 = T * T, T3 = T2 * T;
        const FVector& A = Knots[FMath::Max(0, I - 1)];
        const FVector& B = Knots[I];
        const FVector& C = Knots[I + 1];
        const FVector& D = Knots[FMath::Min(Spans, I + 2)];
        const FVector P = (B * 2 + (C - A) * T + (A * 2 - B * 5 + C * 4 - D) * T2 + (B * 3 - A - C * 3 + D) * T3) / 2;
        const FVector Along = ((C - A) + (A * 2 - B * 5 + C * 4 - D) * (2 * T) + (B * 3 - A - C * 3 + D) * (3 * T2)).GetSafeNormal(UE_SMALL_NUMBER, C - B);
        const FVector Out = FMath::Lerp(Flat[I], Flat[I + 1], T), N = (Out - Along * (Out | Along)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), W = FVector::CrossProduct(Along, N);
        Length += float((P - Last).Size());
        Last = P;
        const FVector Corner[] = {P + W * (Width / 2) + N * (Thick / 2), P - W * (Width / 2) + N * (Thick / 2), P - W * (Width / 2) - N * (Thick / 2), P + W * (Width / 2) - N * (Thick / 2)};
        const FVector Face[] = {N, -W, -N, W};
        const FProcMeshTangent Tangent(Mine.InverseTransformVectorNoScale(Along), false);
        for (int32 F = 0; F < 4; ++F)
        {
            const FVector Normal = Mine.InverseTransformVectorNoScale(Face[F]);
            for (const FVector& V : {Corner[F], Corner[(F + 1) % 4]})
            {
                Points.Add(Mine.InverseTransformPosition(V));
                Normals.Add(Normal);
                Tangents.Add(Tangent);
            }
        }
    }
    if (bBuilt)
    {
        UpdateMeshSection(0, Points, Normals, Uvs, TArray<FColor>(), Tangents);
        return;
    }
    bBuilt = true;
    Uvs.Init(FVector2D(.625, .5), Points.Num()); // тёмная кожа в T_HorseTack
    for (int32 R = 0; R + 1 < Rings; ++R)
        for (int32 F = 0; F < 4; ++F)
        {
            const int32 A = R * 8 + F * 2, B = A + 1, C = A + 8, D = A + 9;
            Faces.Append({A, C, B, B, C, D});
        }
    CreateMeshSection(0, Points, Faces, Normals, Uvs, TArray<FColor>(), Tangents, false);
}
