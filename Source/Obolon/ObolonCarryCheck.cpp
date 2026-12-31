#include "ObolonCarryCheck.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonHorse.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountable.h"
#include "ObolonScabbard.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "MeshDescription.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "StaticMeshAttributes.h"
#endif

namespace ObolonCarryCheck
{
#if WITH_EDITOR
    /** Поверхность: середины мелких треугольников, куда они смотрят и какая это часть тела. */
    struct FSurface { TArray<FVector> At, Out; TArray<uint8> Gear, Limb; }; // Gear: 0 — тело, иначе номер вещи с единицы

    /** Крупный треугольник делится, пока сторона не станет короче двух с половиной сантиметров: иначе до его середины дальше, чем до него самого. */
    template <class T> static void Split(const FVector& X, const FVector& Y, const FVector& Z, const T& Add, int32 Left = 5)
    {
        if (Left <= 0 || FMath::Max3(FVector::DistSquared(X, Y), FVector::DistSquared(Y, Z), FVector::DistSquared(Z, X)) < 2.5 * 2.5) { Add((X + Y + Z) / 3); return; }
        const FVector A = (X + Y) / 2, B = (Y + Z) / 2, C = (Z + X) / 2;
        Split(X, A, C, Add, Left - 1); Split(A, Y, B, Add, Left - 1); Split(C, B, Z, Add, Left - 1); Split(A, B, C, Add, Left - 1);
    }

    static const TArray<FVector>& PointsOf(UStaticMesh* Mesh, TArray<FVector>* Outward = nullptr)
    {
        struct FShape { TArray<FVector> At, Out; };
        static TMap<FString, FShape> Known; // по имени: адрес выгруженной модели достаётся другой
        const FString Name = Mesh->GetPathName();
        FShape* S = Known.Find(Name);
        if (!S)
        {
            S = &Known.Add(Name);
            if (const FMeshDescription* D = Mesh->GetMeshDescription(0))
            {
                FStaticMeshConstAttributes A(*D);
                const TVertexAttributesConstRef<FVector3f> P = A.GetVertexPositions();
                for (const FTriangleID T : D->Triangles().GetElementIDs())
                {
                    const TArrayView<const FVertexID> V = D->GetTriangleVertices(T);
                    const FVector X(P[V[0]]), Y(P[V[1]]), Z(P[V[2]]);
                    const FVector N = ((Z - X) ^ (Y - X)).GetSafeNormal();
                    Split(X, Y, Z, [S, &N](const FVector& Mid) { S->At.Add(Mid); S->Out.Add(N); });
                }
            }
        }
        if (Outward) *Outward = S->Out;
        return S->At;
    }

    static void AddBody(const USkinnedMeshComponent* Body, FSurface& Out)
    {
        const USkeletalMesh* Mesh = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
        const FSkeletalMeshModel* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
        if (!Model || !Model->LODModels.Num()) return;
        const FSkeletalMeshLODModel& Lod = Model->LODModels[0];
        // Кость: из исходной позы — в мир.
        TArray<FTransform> To;
        const TArray<FMatrix44f>& Back = Mesh->GetRefBasesInvMatrix();
        for (int32 I = 0; I < Back.Num(); ++I) To.Add(FTransform(FMatrix(Back[I])) * Body->GetSocketTransform(Body->GetBoneName(I)));
        for (const FSkelMeshSection& S : Lod.Sections)
        {
            TArray<FVector> V;
            V.Reserve(S.SoftVertices.Num());
            for (const FSoftSkinVertex& Q : S.SoftVertices)
            {
                FVector P = FVector::ZeroVector;
                double Sum = 0;
                for (int32 K = 0; K < MAX_TOTAL_INFLUENCES; ++K)
                    if (Q.InfluenceWeights[K]) { P += To[S.BoneMap[Q.InfluenceBones[K]]].TransformPosition(FVector(Q.Position)) * Q.InfluenceWeights[K]; Sum += Q.InfluenceWeights[K]; }
                V.Add(Sum > 0 ? P / Sum : P);
            }
            for (uint32 T = 0; T < S.NumTriangles; ++T)
            {
                const uint32 I = S.BaseIndex + T * 3;
                const FVector X = V[Lod.IndexBuffer[I] - S.BaseVertexIndex], Y = V[Lod.IndexBuffer[I + 1] - S.BaseVertexIndex], Z = V[Lod.IndexBuffer[I + 2] - S.BaseVertexIndex];
                const FVector N = ((Z - X) ^ (Y - X)).GetSafeNormal();
                Split(X, Y, Z, [&Out, &N](const FVector& Mid) { Out.At.Add(Mid); Out.Out.Add(N); Out.Gear.Add(0); });
            }
        }
    }

    /** Ткань сзади от пояса до колен для UObolonEquipmentComponent::FindRoom: место в исходной позе, место у стоящего (оба в осях тела) и веса шести костей. */
    static void DumpCloth(const UObolonRiderFigure* F, const FTransform& Chest)
    {
        static const FName Bones[] = {TEXT("pelvis"), TEXT("spine_01"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r")};
        const UPoseableMeshComponent* Body = F->GetBody();
        const USkeletalMesh* Mesh = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
        const FSkeletalMeshModel* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
        FTransform Hips;
        if (!Model || !Model->LODModels.Num() || !F->FindBodyPoint(TEXT("pelvis"), FTransform::Identity, Hips)) return;
        const FSkeletalMeshLODModel& Lod = Model->LODModels[0];
        const TArray<FMatrix44f>& Back = Mesh->GetRefBasesInvMatrix();
        const FReferenceSkeleton& Tree = Mesh->GetRefSkeleton();
        TArray<FTransform> To;
        TArray<int32> Kind; // к какой из шести костей относится эта
        for (int32 I = 0; I < Back.Num(); ++I)
        {
            To.Add(FTransform(FMatrix(Back[I])) * Body->GetSocketTransform(Body->GetBoneName(I)));
            int32 K = INDEX_NONE;
            for (int32 B = I; B != INDEX_NONE && K == INDEX_NONE; B = Tree.GetParentIndex(B)) for (int32 N = 0; N < 6; ++N) if (Tree.GetBoneName(B) == Bones[N]) K = N;
            Kind.Add(FMath::Max(K, 0));
        }
        const FTransform Rest = To[Body->GetBoneIndex(TEXT("pelvis"))] * Hips.Inverse(); // из осей модели в оси тела
        struct FCloth { FVector At, Stand; float Weight[6]; };
        TMap<FIntVector, FCloth> Kept;
        for (const FSkelMeshSection& S : Lod.Sections)
        {
            TArray<FCloth> V;
            for (const FSoftSkinVertex& Q : S.SoftVertices)
            {
                FCloth C{Rest.TransformPosition(FVector(Q.Position)), FVector::ZeroVector, {}};
                double Sum = 0;
                for (int32 K = 0; K < MAX_TOTAL_INFLUENCES; ++K)
                    if (const double W = Q.InfluenceWeights[K]; W > 0) { const int32 B = S.BoneMap[Q.InfluenceBones[K]]; C.Stand += To[B].TransformPosition(FVector(Q.Position)) * W; C.Weight[Kind[B]] += float(W); Sum += W; }
                C.Stand = Chest.InverseTransformPosition(C.Stand / FMath::Max(1., Sum));
                for (float& W : C.Weight) W /= float(FMath::Max(1., Sum));
                V.Add(C);
            }
            for (uint32 T = 0; T < S.NumTriangles; ++T)
            {
                const uint32 I = S.BaseIndex + T * 3;
                const FCloth* X[3] = {&V[Lod.IndexBuffer[I] - S.BaseVertexIndex], &V[Lod.IndexBuffer[I + 1] - S.BaseVertexIndex], &V[Lod.IndexBuffer[I + 2] - S.BaseVertexIndex]};
                const double Long = FMath::Max3(FVector::Dist(X[0]->At, X[1]->At), FVector::Dist(X[1]->At, X[2]->At), FVector::Dist(X[2]->At, X[0]->At));
                const int32 N = FMath::Clamp(FMath::CeilToInt(Long / 2.5), 1, 12);
                for (int32 A = 0; A <= N; ++A) for (int32 B = 0; A + B <= N; ++B)
                {
                    const double W[3] = {double(A) / N, double(B) / N, 1 - double(A + B) / N};
                    FCloth C{FVector::ZeroVector, FVector::ZeroVector, {}};
                    for (int32 K = 0; K < 3; ++K) { C.At += X[K]->At * W[K]; C.Stand += X[K]->Stand * W[K]; for (int32 M = 0; M < 6; ++M) C.Weight[M] += float(X[K]->Weight[M] * W[K]); }
                    if (C.At.Z < 58 || C.At.Z > 106 || C.At.X > 2 || FMath::Abs(C.At.Y) > 34) continue;
                    // Из слоёв ткани и ног под ней — внешний.
                    FCloth& Old = Kept.FindOrAdd(FIntVector(FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(C.At.Y, -C.At.X)) / 9), 0, FMath::RoundToInt(C.At.Z / 3)), C);
                    if (C.At.SizeSquared2D() > Old.At.SizeSquared2D()) Old = C;
                }
            }
        }
        FString Text;
        for (const auto& P : Kept)
        {
            const FCloth& C = P.Value;
            Text += FString::Printf(TEXT("%.1f %.1f %.1f %.1f %.1f %.1f"), C.At.X, C.At.Y, C.At.Z, C.Stand.X, C.Stand.Y, C.Stand.Z);
            for (const float W : C.Weight) Text += FString::Printf(TEXT(" %.2f"), W);
            Text += TEXT("\n");
        }
        FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("Cloth.txt")));
    }
#endif

    static bool IsLoop(const UStaticMeshComponent* C) { return IsValid(C) && C->GetStaticMesh() && C->GetStaticMesh()->GetName() == TEXT("SM_Gear_Loop") && C->IsVisible(); }
    int32 LooseLoops(const AObolonCharacter* Man, int32* All)
    {
        int32 Loose = 0, Any = 0;
        for (const UStaticMeshComponent* C : Man->Equipment->GetRig())
        {
            if (!IsLoop(C)) continue;
            ++Any;
            const auto* Gun = Cast<UObolonWeaponDisplayComponent>(C->GetAttachParent());
            Loose += !Gun || Gun->IsEmpty() || !Gun->IsVisible();
        }
        if (All) *All = Any;
        return Loose;
    }

    TArray<FFit> Measure(const AObolonCharacter* Man)
    {
        TArray<FFit> List;
#if WITH_EDITOR
        const UObolonEquipmentComponent* E = Man ? Man->Equipment.Get() : nullptr;
        const UObolonRiderFigure* F = E ? E->GetFigure() : nullptr;
        FTransform Chest;
        if (!F || !F->GetBody() || !F->FindBodyPoint(TEXT("spine_03"), FTransform::Identity, Chest)) return List;
        FSurface Raw;
        AddBody(F->GetBody(), Raw);
        TArray<FString> Things = {FString()};
        for (const UStaticMeshComponent* C : E->GetModels())
        {
            if (!C || !C->GetStaticMesh()) continue;
            TArray<FVector> Out;
            const TArray<FVector>& At = PointsOf(C->GetStaticMesh(), &Out);
            const FTransform T = C->GetComponentTransform();
            Things.Add(C->GetStaticMesh()->GetName());
            for (int32 I = 0; I < At.Num(); ++I) { Raw.At.Add(T.TransformPosition(At[I])); Raw.Out.Add(T.TransformVectorNoScale(Out[I])); Raw.Gear.Add(uint8(Things.Num() - 1)); }
        }
        // Изнанка ткани и внутренние стенки не в счёт: только то, что смотрит от тела.
        static const FName Limbs[][2] = {{TEXT("pelvis"), TEXT("neck_01")}, {TEXT("thigh_l"), TEXT("calf_l")}, {TEXT("thigh_r"), TEXT("calf_r")}, {TEXT("calf_l"), TEXT("foot_l")}, {TEXT("calf_r"), TEXT("foot_r")},
            {TEXT("upperarm_l"), TEXT("lowerarm_l")}, {TEXT("upperarm_r"), TEXT("lowerarm_r")}, {TEXT("lowerarm_l"), TEXT("hand_l")}, {TEXT("lowerarm_r"), TEXT("hand_r")}, {TEXT("neck_01"), TEXT("head")}};
        static const TCHAR* const Names[] = {TEXT("туловище"), TEXT("бедро"), TEXT("бедро"), TEXT("голень"), TEXT("голень"), TEXT("плечо"), TEXT("плечо"), TEXT("предплечье"), TEXT("предплечье"), TEXT("голова")};
        TArray<TPair<FVector, FVector>> Axes;
        for (const auto& L : Limbs) { FTransform A, B; if (!F->FindBone(L[0], A) || !F->FindBone(L[1], B)) return List; Axes.Emplace(A.GetLocation(), B.GetLocation()); }
        FSurface Skin;
        FBox Around(ForceInit);
        for (int32 I = 0; I < Raw.At.Num(); ++I)
        {
            FVector Mid = Raw.At[I];
            double Near = 1e9;
            uint8 Which = 0;
            for (int32 K = 0; K < Axes.Num(); ++K)
            {
                if (Raw.Gear[I] && K > 4 && K < 9) continue; // вещи надеты на туловище
                const FVector Q = FMath::ClosestPointOnSegment(Raw.At[I], Axes[K].Key, Axes[K].Value);
                // Туловище толще рук: иначе бок спины достался бы висящей руке.
                if (const double D = FVector::Dist(Q, Raw.At[I]) - (K == 0 ? 14 : K < 5 ? 8 : 5); D < Near) { Near = D; Mid = Q; Which = uint8(K); }
            }
            if (((Raw.At[I] - Mid).GetSafeNormal() | Raw.Out[I]) < .15) continue;
            Skin.At.Add(Raw.At[I]); Skin.Out.Add(Raw.Out[I]); Skin.Gear.Add(Raw.Gear[I]); Skin.Limb.Add(Which);
        }
        // Лошадь с седлом: оружие не должно их задевать.
        FSurface Beast;
        const AActor* Ride = Man->Mount && Man->Mount->IsMounted() ? Man->Mount->GetMount() : nullptr;
        if (const IObolonMountable* Is = Cast<IObolonMountable>(Ride); Is && Is->GetKind() == EObolonMountKind::Horse)
            if (const USkeletalMeshComponent* M = Ride->FindComponentByClass<USkeletalMeshComponent>()) AddBody(M, Beast);
        // -DumpSeat: спина седока и лошадь под ним за всю сцену, для Tools/Weapons/mounts.py: 0 и 1 — в осях груди, 2 и 3 — таза (на нём висит обрез).
        static const bool bSeat = FParse::Param(FCommandLine::Get(), TEXT("DumpSeat"));
        if (bSeat && Beast.At.Num())
        {
            static TSet<FIntVector> Sets[4];
            static int32 Beat = 0;
            FTransform Hips = Chest;
            F->FindBodyPoint(TEXT("pelvis"), FTransform::Identity, Hips);
            auto Keep = [](TSet<FIntVector>& To, const FTransform& Axes, const FVector& At)
            {
                const FVector P = Axes.InverseTransformPositionNoScale(At);
                if (P.X < 8 && P.X > -120 && FMath::Abs(P.Y) < 70 && P.Z > 30 && P.Z < 165) To.Add(FIntVector(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z)));
            };
            for (int32 I = 0; I < Skin.At.Num(); ++I) if (!Skin.Gear[I] && (Skin.Limb[I] < 5 || Skin.Limb[I] == 9)) { Keep(Sets[0], Chest, Skin.At[I]); Keep(Sets[2], Hips, Skin.At[I]); }
            for (const FVector& P : Beast.At) { Keep(Sets[1], Chest, P); Keep(Sets[3], Hips, P); }
            if (++Beat % 60 == 0)
            {
                FString Text;
                for (int32 K = 0; K < 4; ++K) for (const FIntVector& P : Sets[K]) Text += FString::Printf(TEXT("%d %d %d %d\n"), K, P.X, P.Y, P.Z);
                FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("Seat.txt")));
            }
        }
        // -DumpBack: спина стоящего героя для Tools/Weapons/mounts.py.
        static bool bDumped = !FParse::Param(FCommandLine::Get(), TEXT("DumpBack"));
        if (!bDumped)
        {
            bDumped = true;
            FString Text;
            for (int32 I = 0; I < Skin.At.Num(); ++I) if (!Skin.Gear[I] && (Skin.Limb[I] < 5 || Skin.Limb[I] == 9)) { const FVector P = Chest.InverseTransformPositionNoScale(Skin.At[I]); Text += FString::Printf(TEXT("%.1f %.1f %.1f\n"), P.X, P.Y, P.Z); }
            FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("Back.txt")));
            DumpCloth(F, Chest);
        }
        // Сетка с шагом 6 см: ближайший треугольник ищется рядом, а не по всему телу.
        constexpr double Step = 6;
        TMap<FIntVector, TArray<int32>> Cells;
        auto Cell = [](const FVector& P) { return FIntVector(FMath::FloorToInt(P.X / Step), FMath::FloorToInt(P.Y / Step), FMath::FloorToInt(P.Z / Step)); };
        for (int32 I = 0; I < Skin.At.Num(); ++I) Cells.FindOrAdd(Cell(Skin.At[I])).Add(I);
        TMap<FIntVector, TArray<int32>> Hide;
        for (int32 I = 0; I < Beast.At.Num(); ++I) if (FVector::DistSquared(Beast.At[I], Chest.TransformPosition(FVector(-20, 0, 90))) < 130 * 130) Hide.FindOrAdd(Cell(Beast.At[I])).Add(I);
        struct FGun { const UObolonWeaponDisplayComponent* Gun; EObolonWeaponPlace Place; bool bCase; };
        TArray<FGun> Guns;
        for (const EObolonWeaponPlace Place : {EObolonWeaponPlace::Primary, EObolonWeaponPlace::Secondary}) Guns.Add({E->GetShown(Place), Place, false});
        if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Ride); Horse && Horse->GetCase() && !Horse->GetCase()->IsBusy()) Guns.Add({Horse->GetCase()->GetGun(), EObolonWeaponPlace::Pack, true});
        const int32 Sack = Things.IndexOfByPredicate([](const FString& N) { return N.Contains(TEXT("Backpack")); });
        TMap<FIntVector, TArray<int32>> Bag;
        if (Sack != INDEX_NONE) for (int32 I = 0; I < Skin.At.Num(); ++I) if (Skin.Gear[I] == Sack) Bag.FindOrAdd(Cell(Skin.At[I])).Add(I);
        for (const auto& [Gun, Place, bCase] : Guns)
        {
            if (!Gun || Gun->IsEmpty()) continue;
            FFit R;
            R.bCase = bCase;
            R.bHip = !bCase && Gun->GetWeapon()->Mounts.Contains(TEXT("Hip"));
            R.Lean = bCase ? 0 : float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(-Chest.InverseTransformVectorNoScale(Gun->GetForwardVector()).Z, -1., 1.))));
            double ToBag = Sack == INDEX_NONE || bCase ? 0 : 1e9;
            const UStaticMeshComponent* Loop = nullptr;
            for (const UStaticMeshComponent* C : E->GetRig()) if (IsLoop(C) && C->GetAttachParent() == Gun) Loop = C;
            const TArray<FVector> Held = Loop ? PointsOf(Loop->GetStaticMesh()) : TArray<FVector>();
            double ToLoop = Loop ? 1e9 : 0;
            R.Name = (bCase ? TEXT("чехол ") : TEXT("")) + Gun->GetWeapon()->GetWeaponID().ToString();
            R.Top = -1e6f;
            R.Room = E->GetRoom(Place);
            TSet<FIntVector> Seen;
            FVector ArmAt = FVector::ZeroVector;
            int32 ArmIs = 0;
            for (const UStaticMeshComponent* C : Gun->GetParts())
            {
                if (!C->GetStaticMesh() || C->bHiddenInGame) continue;
                for (const FVector& Local : PointsOf(C->GetStaticMesh()))
                {
                    const FVector P = C->GetComponentTransform().TransformPosition(Local);
                    bool bWas = false;
                    Seen.Add(FIntVector(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z)), &bWas); // по точке на сантиметр
                    if (bWas) continue;
                    const FVector Own = Chest.InverseTransformPositionNoScale(P);
                    if (!bCase) R.Top = FMath::Max(R.Top, float(Own.Z - 158));
                    int32 Best = INDEX_NONE;
                    double Near = 1e9;
                    const FIntVector At = Cell(P);
                    if (!bCase && Own.Z < 95 && FMath::Abs(Own.Y) > FMath::Abs(R.Aside)) R.Aside = float(Own.Y);
                    if (Bag.Num() && !bCase)
                        for (int32 X = -2; X <= 2; ++X) for (int32 Y = -2; Y <= 2; ++Y) for (int32 Z = -2; Z <= 2; ++Z)
                            if (const TArray<int32>* L = Bag.Find(At + FIntVector(X, Y, Z)))
                                for (const int32 I : *L) ToBag = FMath::Min(ToBag, FVector::DistSquared(Skin.At[I], P));
                    if (Held.Num()) for (int32 I = 0; I < Held.Num(); I += 3) ToLoop = FMath::Min(ToLoop, FVector::DistSquared(Loop->GetComponentTransform().TransformPosition(Held[I]), P));
                    if (Hide.Num())
                    {
                        int32 Coat = INDEX_NONE;
                        double Far = 1e9;
                        for (int32 X = -2; X <= 2; ++X) for (int32 Y = -2; Y <= 2; ++Y) for (int32 Z = -2; Z <= 2; ++Z)
                            if (const TArray<int32>* L = Hide.Find(At + FIntVector(X, Y, Z)))
                                for (const int32 I : *L) if (const double D = FVector::DistSquared(Beast.At[I], P); D < Far) { Far = D; Coat = I; }
                        if (Coat != INDEX_NONE)
                        {
                            const double Along = (P - Beast.At[Coat]) | Beast.Out[Coat], Off = Along < 0 && -Along > FMath::Sqrt(Far) * .7 ? Along : FMath::Sqrt(Far);
                            if (Off < R.Ride) { R.Ride = float(Off); R.RideAt = Own; }
                        }
                    }
                    for (int32 X = -2; X <= 2; ++X) for (int32 Y = -2; Y <= 2; ++Y) for (int32 Z = -2; Z <= 2; ++Z)
                        if (const TArray<int32>* L = Cells.Find(At + FIntVector(X, Y, Z)))
                            for (const int32 I : *L) if (const double D = FVector::DistSquared(Skin.At[I], P); D < Near) { Near = D; Best = I; }
                    if (Best == INDEX_NONE) continue;
                    // Мимо края вещи — снаружи, даже если край смотрит в другую сторону.
                    const double Far = FMath::Sqrt(Near);
                    double Along = (P - Skin.At[Best]) | Skin.Out[Best];
                    // У кромки лямки ближайшей бывает боковая грань. Внутри вещи точка та, для которой так говорят все грани рядом.
                    if (Along < 0 && Skin.Gear[Best])
                        for (int32 X = -2; X <= 2; ++X) for (int32 Y = -2; Y <= 2; ++Y) for (int32 Z = -2; Z <= 2; ++Z)
                            if (const TArray<int32>* L = Cells.Find(At + FIntVector(X, Y, Z)))
                                for (const int32 I : *L) if (Skin.Gear[I] == Skin.Gear[Best] && FVector::DistSquared(Skin.At[I], P) < FMath::Square(Far + 1)) Along = FMath::Max(Along, (P - Skin.At[I]) | Skin.Out[I]);
                    const double Off = Along < 0 && -Along < Far * .7 ? Far : Along;
                    if (const float Air = float(Off < 0 ? 0 : Far); Air < R.Air) { R.Air = Air; R.AirAt = Own; }
                    const int32 Which = Skin.Limb[Best];
                    if (Which >= 5 && Which < 9) { if (-Off > R.Arm) { R.Arm = float(-Off); ArmAt = Own; ArmIs = Which; } continue; }
                    if (-Off > R.Deep) { R.Deep = float(-Off); R.At = Own; R.bGear = Skin.Gear[Best] > 0; R.Thing = Things[Skin.Gear[Best]]; R.Limb = Names[Which]; }
                }
            }
            // -HandsTrace: где в этот миг суставы, в осях груди.
            static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("HandsTrace"));
            if (bTrace && R.Deep > 1.5f && !R.bGear)
            {
                FString Text;
                for (const TCHAR* N : {TEXT("pelvis"), TEXT("spine_01"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_l"), TEXT("foot_r")})
                {
                    FTransform B;
                    F->FindBone(N, B);
                    Text += TEXT(" ") + Chest.InverseTransformPositionNoScale(B.GetLocation()).ToCompactString();
                }
                FTransform Seat;
                F->FindBodyPoint(TEXT("pelvis"), FTransform(FVector(0, 0, 70)), Seat);
                UE_LOG(LogTemp, Display, TEXT("Внутрь %s %d %.1f %s в %s отведено %.1f |%s | %s"), *R.Name, int32(Place), R.Deep, R.Limb, *R.At.ToCompactString(), R.Room, *Text, *Chest.InverseTransformPositionNoScale(Seat.GetLocation()).ToCompactString());
            }
            if (bTrace && R.Arm > 2)
            {
                FString Text;
                for (const TCHAR* N : {TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r")})
                {
                    FTransform B;
                    F->FindBone(N, B);
                    Text += TEXT(" ") + Chest.InverseTransformPositionNoScale(B.GetLocation()).ToCompactString();
                }
                UE_LOG(LogTemp, Display, TEXT("Рука %s %d %.1f %s в %s отведено %.1f |%s | свободны %.2f, отведены %.2f %.2f"), *R.Name, int32(Place), R.Arm, Names[ArmIs], *ArmAt.ToCompactString(), R.Room, *Text, F->Free, F->GetSpread(0), F->GetSpread(1));
            }
            R.Pack = float(FMath::Min(99., FMath::Sqrt(ToBag)));
            R.Loop = float(FMath::Min(99., FMath::Sqrt(ToLoop)));
            List.Add(R);
        }
#endif
        return List;
    }
}
