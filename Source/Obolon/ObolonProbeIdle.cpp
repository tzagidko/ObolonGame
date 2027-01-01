#include "ObolonProbe.h"
#include "ObolonCharacter.h"
#include "ObolonDummy.h"
#include "ObolonEquipment.h"
#include "ObolonFidget.h"
#include "ObolonMount.h"
#include "ObolonProbeStands.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/SkeletalMeshRenderData.h"

/**
 * Действия в покое: Tools\MeasureJump.ps1 -Idle -Fps 60, отчёт в Saved/IdleProbe_60.txt. Меряется настоящая кожа: вершины кисти против
 * треугольников головы в той позе, которую видит игрок. Ладонь ложится на лицо не дальше сантиметра и не входит в него.
 */
namespace ObolonProbeIdle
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
                    if (D < Least - 1e-4) { Least = D; Side = To | N; }
                    else if (D < Least + 1e-4 && FMath::Abs(To | N) > FMath::Abs(Side)) Side = To | N;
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
        float Gap = -1e6, GapAt = 0, Deep = 1e6, DeepAt = 0, Bend = 0, BendAt = 0, Twist = 0, Fast = 0, FastAt = 0, Body = 1e6, Turn = 0;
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
                if (Ref.Size() > 9 && Thumb.Size() > .45) Twist = FMath::Max(Twist, float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Ref.GetSafeNormal() | Thumb.GetSafeNormal(), -1., 1.)))));
                const FVector At = Way.UnrotateVector(Palm.GetLocation() - P.Hips);
                if (N > 1 && Dt > 0) if (const float V = float((At - Was[S]).Size()) / Dt; V > Fast) { Fast = V; FastAt = T; }
                Was[S] = At;
                Body = FMath::Min(Body, float(FMath::PointDistToSegment(Palm.GetLocation(), P.Hips, P.Hips + P.Body.Quaternion().GetUpVector() * 48)));
            }
        }
    };
    /** Когда и какая рука у лица или волос. */
    struct FTouch { EObolonFidget Move; int32 Hand; float From, To; };
    const FTouch Touches[] = {{EObolonFidget::Chin, 0, .95f, 1.45f}, {EObolonFidget::Chin, 0, 1.9f, 2.3f}, {EObolonFidget::Warm, 0, .9f, 2.9f}, {EObolonFidget::Warm, 1, .9f, 2.9f}, {EObolonFidget::Face, 0, .85f, 4.15f},
        {EObolonFidget::Hair, 0, .65f, 1.15f}, {EObolonFidget::Hair, 1, 2.f, 2.35f}, {EObolonFidget::Nape, 0, .9f, 2.25f}, {EObolonFidget::Nose, 0, .65f, 1.6f}};
}
using namespace ObolonProbeIdle;

void AObolonProbe::AddIdleChecks()
{
    int32 Fps = 60;
    FParse::Value(FCommandLine::Get(), TEXT("fps="), Fps);
    ReportName = FString::Printf(TEXT("IdleProbe_%d.txt"), Fps);
    const UObolonIdle& Rules = UObolonIdle::Get();
    const TSharedRef<FSkin> Skin = MakeShared<FSkin>();
    const TSharedRef<FSeen> See = MakeShared<FSeen>();
    auto Ready = [this](const TCHAR* Gun)
    {
        ReleaseAll();
        ClearProps();
        Layout(0, 0);
        Place(-3500);
        PC->SetControlRotation(FRotator(-10, 0, 0));
        Me()->Stats->Refill();
        ObolonArm(Me(), {FString(Gun)}, 3);
    };
    auto Doing = [this] { return Me()->GetFidget().GetMove(); };
    Wait(1, [this] { Dummy->SetActorLocation(FVector(-600, 1500, 5000)); });

    for (int32 K = 1; K < int32(EObolonFidget::Count); ++K)
    {
        const EObolonFidget Move = EObolonFidget(K);
        const FString Name = FObolonFidget::NameOf(Move);
        // До конца: касания, суставы, скорость кистей.
        Wait(1.4f, [Ready] { Ready(TEXT("Fists")); });
        Then([this, See, Name] { *See = FSeen(); Me()->ObolonFidget(Name); }, [this, See, Skin, Doing, Move, Name](float T)
        {
            const float Dt = GetWorld()->GetDeltaSeconds(), At = Me()->GetFidget().GetTime();
            if (Move == EObolonFidget::Pockets && T < .1f && Me()->GetFidget().GetLong() > 20.5f) See->Ended = 1e6;
            See->Arms(Me(), T, Dt);
            // Взгляд мышью движение не прерывает.
            if (T > .5f && T < 1) Mouse(4);
            if (Doing() == Move) for (const FTouch& Touch : Touches)
            {
                if (Touch.Move != Move || At < Touch.From || At > Touch.To || (See->N % 3)) continue;
                if (!Skin->Read(Me()->GetFigure()->GetBody())) { See->Gap = 1e6; continue; }
                FVector Where = FVector::ZeroVector;
                const float Gap = Skin->Gap(Touch.Hand, Where);
                if (Gap > See->Gap) { See->Gap = Gap; See->GapAt = At; }
                if (Gap < See->Deep) { See->Deep = Gap; See->DeepAt = At; if (Gap < 0) See->Where = Me()->GetFigure()->GetPalm(Touch.Hand).InverseTransformPositionNoScale(Me()->GetFigure()->GetBody()->GetComponentTransform().TransformPosition(Where)); }
            }
            if (Doing() == Move) { See->Ended = T; return T > 25; }
            if (T < See->Ended + .6f) return false;
            const bool bTouches = See->Deep < 1e5;
            // У губ сложенные ладони: до лица от них два-три сантиметра. Волосы мягкие: пальцы заходят в них, а не лежат сверху.
            const float Far = Move == EObolonFidget::Warm ? 3.2f : 1.f, Inside = Move == EObolonFidget::Hair || Move == EObolonFidget::Nape ? 1.5f : .5f;
            Check(FString::Printf(TEXT("%s: до конца"), *Name), See->Ended > 1.5f && See->Bend < 75 && See->Twist < 130 && See->Fast < 750 && (!bTouches || (See->Gap <= Far && See->Deep >= -Inside)),
                FString::Printf(TEXT("%.1f с, до кожи %.1f…%.1f см (%.2f и %.2f с; %.0f %.0f %.0f), запястье %.0f° (%.2f с), предплечье %.0f°, кисть до %.0f см/с (%.2f с), до оси тела %.0f см"), See->Ended, bTouches ? See->Deep : 0, bTouches ? See->Gap : 0, See->DeepAt, See->GapAt, See->Where.X, See->Where.Y, See->Where.Z, See->Bend, See->BendAt, See->Twist, See->Fast, See->FastAt, See->Body));
            return true;
        });
        // Прервали шагом на каждой четверти.
        for (const float Part : {.25f, .5f, .75f})
        {
            Wait(1.2f, [Ready] { Ready(TEXT("Fists")); });
            const TSharedRef<FVector2f> When = MakeShared<FVector2f>(-1.f, 0.f);
            Then([this, See, Name, When] { *See = FSeen(); *When = FVector2f(-1, 0); Me()->ObolonFidget(Name); }, [this, See, Doing, Move, Name, Part, When](float T)
            {
                See->Arms(Me(), T, GetWorld()->GetDeltaSeconds());
                if (When->X < 0)
                {
                    if (Me()->GetFidget().GetTime() < Part * Me()->GetFidget().GetLong() && Doing() == Move) return false;
                    if (Doing() != Move) { Check(FString::Printf(TEXT("%s: прервано на %.0f%%"), *Name, Part * 100), false, TEXT("движение не шло")); return true; }
                    When->X = T;
                    *See = FSeen();
                    Key(EKeys::W, true);
                    return false;
                }
                if (When->Y <= 0 && Doing() == EObolonFidget::None) When->Y = T - When->X;
                if (T < When->X + 1) return false;
                ReleaseAll();
                Check(FString::Printf(TEXT("%s: прервано на %.0f%%"), *Name, Part * 100), When->Y > 0 && When->Y < .1f && See->Fast < 950 && See->Body > 8 && See->Bend < 75,
                    FString::Printf(TEXT("через %.2f с, кисть до %.0f см/с (%.2f с), до оси тела %.0f см, запястье %.0f°"), When->Y, See->Fast, See->FastAt - When->X, See->Body, See->Bend));
                return true;
            });
        }
    }

    // Само: первое через двадцать секунд, дальше каждые 15–35, два раза подряд не повторяется.
    struct FClock { TArray<float> Began, Ended; TArray<EObolonFidget> Moves; EObolonFidget Was = EObolonFidget::None; };
    const TSharedRef<FClock> Clock = MakeShared<FClock>();
    Wait(.5f, [Ready] { Ready(TEXT("Fists")); });
    Then([Clock] { *Clock = FClock(); }, [this, Clock, Doing, &Rules](float T)
    {
        const EObolonFidget Now = Doing();
        if (Now != Clock->Was)
        {
            if (Now != EObolonFidget::None) { Clock->Began.Add(T); Clock->Moves.Add(Now); }
            else Clock->Ended.Add(T);
            Clock->Was = Now;
        }
        if (Clock->Began.Num() < 7 && T < 400) return false;
        bool bOk = Clock->Began.Num() >= 7 && FMath::Abs(Clock->Began[0] + .5f - Rules.First) < 1.2f;
        FString Say;
        for (int32 I = 0; I < Clock->Began.Num(); ++I)
        {
            const float Rest = I ? Clock->Began[I] - Clock->Ended[I - 1] : Clock->Began[0];
            if (I) bOk &= Rest > Rules.EveryMin - .1f && Rest < Rules.EveryMax + .1f && Clock->Moves[I] != Clock->Moves[I - 1];
            Say += FString::Printf(TEXT("%s%s через %.0f с"), I ? TEXT(", ") : TEXT(""), FObolonFidget::NameOf(Clock->Moves[I]), Rest);
        }
        Check(TEXT("Стоит без дела с пустыми руками: действия начинаются сами"), bOk, Say);
        return true;
    });

    // Чем прерывается и когда не начинается.
    struct FStopBy { const TCHAR* Name; TFunction<void()> Do; };
    const TArray<FStopBy> Stops = {{TEXT("удар"), [this] { Key(EKeys::LeftMouseButton, true); }}, {TEXT("прицел"), [this] { Key(EKeys::RightMouseButton, true); }}, {TEXT("прыжок"), [this] { Tap(EKeys::SpaceBar); }},
        {TEXT("присед"), [this] { Key(EKeys::C, true); }}, {TEXT("урон"), [this] { Me()->ObolonHurt(3); }}, {TEXT("сумка"), [this] { Tap(EKeys::Tab); }}};
    for (const FStopBy& By : Stops)
    {
        Wait(3.5f, [Ready] { Ready(TEXT("Fists")); }); // после удара герой ещё стоит в стойке
        Then([this, See] { *See = FSeen(); Me()->ObolonFidget(TEXT("Face")); }, [this, See, By, Doing](float T)
        {
            if (T < 1.5f) return false;
            if (See->Ended < 0) { See->Ended = T; See->Blink = Doing() == EObolonFidget::Face; By.Do(); return false; }
            if (Doing() != EObolonFidget::None && T < See->Ended + 1) return false;
            Check(FString::Printf(TEXT("Прерывает %s"), By.Name), See->Blink > 0 && T - See->Ended < .15f, FString::Printf(TEXT("через %.2f с"), T - See->Ended));
            return true;
        });
        Wait(.5f, [this, By] { ReleaseAll(); if (!FCString::Strcmp(By.Name, TEXT("сумка"))) Tap(EKeys::Tab); });
    }
    Wait(1.2f, [Ready] { Ready(TEXT("Fists")); });
    Then([this]
    {
        auto All = [this] { FString S; for (int32 K = 1; K < int32(EObolonFidget::Count); ++K) if (Me()->CanFidget(EObolonFidget(K))) S += FString(S.IsEmpty() ? TEXT("") : TEXT(" ")) + FObolonFidget::NameOf(EObolonFidget(K)); return S; };
        auto Wear = [this](const TCHAR* Id) { if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(FName(Id))) Me()->Equipment->Wear(FObolonGearItem::Make(A)); };
        auto Bare = [this] { FObolonGearItem Old; for (const EObolonGearSlot S : UObolonEquipmentComponent::Wearable()) Me()->Equipment->TakeOff(S, Old); };
        Bare();
        const FString Free = All();
        Check(TEXT("Пустые руки: доступны все девять"), Free == TEXT("Chin Warm Face Pockets Dust Hair Nape Knuckles Nose"), Free);
        Wear(TEXT("Helmet"));
        const FString Hat = All();
        Check(TEXT("В шлеме волосы не поправляет"), !Hat.Contains(TEXT("Hair")) && Hat.Contains(TEXT("Nose")), Hat);
        Bare();
        Wear(TEXT("WeldMask"));
        const FString Mask = All();
        Check(TEXT("В маске не трогает лицо и не дует на руки"), !Mask.Contains(TEXT("Chin")) && !Mask.Contains(TEXT("Warm")) && !Mask.Contains(TEXT("Face")) && !Mask.Contains(TEXT("Nose")) && Mask.Contains(TEXT("Pockets")), Mask);
        Bare();
        Me()->Smoking->Restore(FName(TEXT("CigKashtan")), .05f);
        const FString Smoke = All();
        Check(TEXT("С сигаретой действий нет"), Smoke.IsEmpty(), Smoke);
        Me()->Smoking->DropCigarette();
    }, [](float T) { return T > .5f; });
    Wait(1.6f, [Ready] { Ready(TEXT("Makarov")); });
    Then([this]
    {
        FString S;
        for (int32 K = 1; K < int32(EObolonFidget::Count); ++K) if (Me()->CanFidget(EObolonFidget(K))) S += FString(FObolonFidget::NameOf(EObolonFidget(K))) + TEXT(" ");
        Check(TEXT("С опущенным пистолетом — только нос и затылок"), S == TEXT("Nape Nose "), S);
    }, [](float) { return true; });
    for (const EObolonFidget Move : {EObolonFidget::Nape, EObolonFidget::Nose})
    {
        const FString Name = FObolonFidget::NameOf(Move);
        Wait(1.4f, [Ready] { Ready(TEXT("Makarov")); });
        Then([this, See, Name] { *See = FSeen(); Me()->ObolonFidget(Name); }, [this, See, Name, Doing, Move](float T)
        {
            See->Arms(Me(), T, GetWorld()->GetDeltaSeconds());
            if (Doing() == Move) { See->Ended = T; return T > 20; }
            if (T < See->Ended + .5f) return false;
            Check(FString::Printf(TEXT("С пистолетом %s"), *Name), See->Ended > 1.5f && See->Bend < 75 && See->Twist < 130 && See->Fast < 750 && !Me()->IsGunFree(),
                FString::Printf(TEXT("%.1f с, запястье %.0f° (%.2f с), предплечье %.0f°, кисть до %.0f см/с (%.2f с)"), See->Ended, See->Bend, See->BendAt, See->Twist, See->Fast, See->FastAt));
            return true;
        });
    }
}
