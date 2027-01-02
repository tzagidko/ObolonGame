#pragma once
#include "ObolonCharacter.h"
#include "ObolonMount.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"

/** Настоящая кожа и суставы героя для проверок: действия в покое (ObolonProbeIdle.cpp) и осмотр оружия (ObolonProbeInspect.cpp). */
namespace ObolonProbeBody
{
    /** Кожа кисти и головы модели героя. */
    struct FSkin
    {
        TArray<int32> Hand[2];
        TArray<FIntVector> Head;
        TArray<FVector3f> Now;
        TArray<FMatrix44f> Bones;
        bool Read(UPoseableMeshComponent* Body)
        {
            const USkeletalMesh* Mesh = Body ? Cast<USkeletalMesh>(Body->GetSkinnedAsset()) : nullptr;
            const FSkeletalMeshRenderData* Data = Mesh ? Mesh->GetResourceForRendering() : nullptr;
            if (!Data || !Data->LODRenderData.Num()) return false;
            const FSkeletalMeshLODRenderData& Lod = Data->LODRenderData[0];
            const FSkinWeightVertexBuffer& Weights = *Lod.GetSkinWeightVertexBuffer();
            const int32 Num = Lod.StaticVertexBuffers.PositionVertexBuffer.GetNumVertices();
            if (!Num || !Lod.StaticVertexBuffers.PositionVertexBuffer.GetVertexData()) return false;
            if (!Hand[0].Num())
            {
                const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
                TArray<uint8> Kind; // 1 и 2 — кисти, 3 — голова
                Kind.SetNumZeroed(Num);
                for (const FSkelMeshRenderSection& Part : Lod.RenderSections) for (uint32 V = Part.BaseVertexIndex; V < Part.BaseVertexIndex + Part.NumVertices; ++V)
                {
                    float Sum[4] = {};
                    for (uint32 I = 0; I < Weights.GetMaxBoneInfluences(); ++I)
                    {
                        const float W = Weights.GetBoneWeight(V, I) / 65535.f;
                        if (W <= 0) continue;
                        const FString Name = Ref.GetBoneName(Part.BoneMap[Weights.GetBoneIndex(V, I)]).ToString();
                        const bool bFist = Name.StartsWith(TEXT("hand_")) || Name.StartsWith(TEXT("thumb")) || Name.StartsWith(TEXT("index")) || Name.StartsWith(TEXT("middle")) || Name.StartsWith(TEXT("ring")) || Name.StartsWith(TEXT("pinky"));
                        if (bFist) Sum[Name.EndsWith(TEXT("_r")) ? 2 : 1] += W;
                        else if (Name == TEXT("head") || Name == TEXT("jaw")) Sum[3] += W;
                    }
                    for (int32 K = 1; K < 4; ++K) if (Sum[K] > .6f) Kind[V] = uint8(K);
                }
                for (int32 V = 0; V < Num; ++V) if (Kind[V] == 1 || Kind[V] == 2) Hand[Kind[V] - 1].Add(V);
                TArray<uint32> Index;
                Lod.MultiSizeIndexContainer.GetIndexBuffer(Index);
                for (int32 I = 0; I + 2 < Index.Num(); I += 3) if (Kind[Index[I]] == 3 && Kind[Index[I + 1]] == 3 && Kind[Index[I + 2]] == 3) Head.Add(FIntVector(Index[I], Index[I + 1], Index[I + 2]));
            }
            Body->CacheRefToLocalMatrices(Bones);
            USkinnedMeshComponent::ComputeSkinnedPositions(Body, Now, Bones, Lod, Weights);
            return Now.Num() == Num && Hand[0].Num() && Head.Num();
        }
        /** От точки в осях компонента до кожи головы; внутри — меньше нуля. */
        float Away(const FVector& P) const
        {
            double Least = 1e12, Side = 1;
            for (const FIntVector& T : Head)
            {
                const FVector A(Now[T.X]), B(Now[T.Y]), C(Now[T.Z]);
                if (FVector::DistSquared(A, P) > FMath::Square(FMath::Sqrt(FMath::Min(Least, 1e8)) + 6)) continue;
                const FVector To = P - FMath::ClosestPointOnTriangleToPoint(P, A, B, C);
                if (const double D = To.SizeSquared(); D < Least) { Least = D; Side = To | ((C - A) ^ (B - A)); }
            }
            return float(FMath::Sqrt(Least)) * (Side < 0 && Least < 100 ? -1 : 1);
        }
        /** От кожи кисти S до кожи головы; внутри — меньше нуля. */
        float Gap(int32 S, FVector& Deepest) const
        {
            FBox3f Near(ForceInit);
            for (const int32 V : Hand[S]) Near += Now[V];
            Near = Near.ExpandBy(4);
            float Best = 1e6, Deep = 0;
            TArray<FIntVector, TInlineAllocator<512>> Close;
            for (const FIntVector& T : Head) if (FBox3f B(ForceInit); (B += Now[T.X], B += Now[T.Y], B += Now[T.Z], B.Intersect(Near))) Close.Add(T);
            for (const int32 V : Hand[S])
            {
                const FVector P(Now[V]);
                double Least = 1e12, Side = 1;
                for (const FIntVector& T : Close)
                {
                    const FVector A(Now[T.X]), B(Now[T.Y]), C(Now[T.Z]), Q = FMath::ClosestPointOnTriangleToPoint(P, A, B, C), To = P - Q;
                    const double D = To.SizeSquared();
                    const FVector N = ((C - A) ^ (B - A)).GetSafeNormal();
                    // У ребра ближайших треугольников два: верит тому, который смотрит на точку прямее.
                    const double Same = 1e-4 + 2e-3 * FMath::Min(Least, D); // у частой сетки расстояния до соседей расходятся уже на погрешность
                    if (D < Least - Same) { Least = D; Side = To | N; }
                    else if (D < Least + Same)
                    {
                        Least = FMath::Min(Least, D);
                        if (FMath::Abs(To | N) > FMath::Abs(Side)) Side = To | N;
                    }
                }
                const float D = float(FMath::Sqrt(Least));
                if (Side < 0 && D < 3 && D > Deep) { Deep = D; Deepest = P; }
                Best = FMath::Min(Best, D);
            }
            return Deep > .02f ? -Deep : Best;
        }
    };

    /** Что видно за одно движение. */
    struct FSeen
    {
        FVector Was[2];
        float Gap = -1e6, GapAt = 0, Deep = 1e6, DeepAt = 0, Bend = 0, BendAt = 0, Twist = 0, TwistAt = 0, Fast = 0, FastAt = 0, Body = 1e6, Turn = 0;
        float Ended = -1, HeadWas = 0, Blink = 0, Pucker = 0;
        FVector Where = FVector::ZeroVector;      // где на кисти она глубже всего: к пальцам, поперёк ладони, к большому пальцу
        int32 N = 0;
        void Arms(const AObolonCharacter* C, float T, float Dt)
        {
            using R = FObolonRiderRig;
            const UObolonRiderFigure* F = C->GetFigure();
            const FObolonRiderPose& P = F->GetPose();
            const FQuat Way = FRotator(0, C->GetActorRotation().Yaw, 0).Quaternion();
            ++N;
            for (int32 S = 0; S < 2; ++S)
            {
                const int32 K = S * R::Side;
                const FVector Upper = F->GetJoint(R::LowerArm + K) - F->GetJoint(R::UpperArm + K), Fore = (F->GetJoint(R::Hand + K) - F->GetJoint(R::LowerArm + K)).GetSafeNormal();
                const FTransform Palm = F->GetPalm(S);
                const float B = float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Fore | Palm.GetRotation().GetForwardVector(), -1., 1.))));
                if (B > Bend) { Bend = B; BendAt = T; }
                const FVector Z = Palm.GetRotation().GetUpVector(), Ref = -(Upper - Fore * (Upper | Fore)), Thumb = Z - Fore * (Z | Fore);
                if (Ref.Size() > 9 && Thumb.Size() > .45) if (const float Now = float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Ref.GetSafeNormal() | Thumb.GetSafeNormal(), -1., 1.)))); Now > Twist) { Twist = Now; TwistAt = T; }
                const FVector At = Way.UnrotateVector(Palm.GetLocation() - P.Hips);
                if (N > 1 && Dt > 0) if (const float V = float((At - Was[S]).Size()) / Dt; V > Fast) { Fast = V; FastAt = T; }
                Was[S] = At;
                Body = FMath::Min(Body, float(FMath::PointDistToSegment(Palm.GetLocation(), P.Hips, P.Hips + P.Body.Quaternion().GetUpVector() * 48)));
            }
        }
    };
}
