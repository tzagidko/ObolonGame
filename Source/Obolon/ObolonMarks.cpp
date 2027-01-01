#include "ObolonMarks.h"
#include "ObolonCombat.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace ObolonMarks
{
    /** Какую долю клетки листа занимает рисунок: FILL в Tools/Weapons/hits.py. */
    constexpr float Fill = .88f;
    /** Глубже не рисует: стена снимка и её столкновения расходятся на сантиметры. */
    constexpr float Deep = 8;
    /** Больше этого, см, — уже не доска, а весь дом одной моделью. */
    constexpr double Plank = 300;
}

const FObolonMarkRow* UObolonMarkSettings::FindMark(EObolonSurface On, EObolonMark By) const
{
    const FObolonMarkSkin* Skin = FindSkin(On);
    return !Skin || By == EObolonMark::None ? nullptr : Marks.FindByPredicate([&](const FObolonMarkRow& R) { return R.On == Skin->As && R.By == By && R.Num > 0; });
}

const FObolonMarkBits& UObolonMarkSettings::BitsOf(EObolonMark By) const
{
    static const FObolonMarkBits Plain;
    const FObolonMarkBits* Found = Bits.FindByPredicate([By](const FObolonMarkBits& B) { return B.By == By; });
    return Found ? *Found : Plain;
}

EObolonMark UObolonMarkSettings::KindOf(const FObolonBlow& Blow, const FVector& N) const
{
    using M = EObolonMark;
    switch (Blow.Kind)
    {
    case EObolonDamageKind::Blade: return M::Knife;
    case EObolonDamageKind::Blunt: return Blow.bHeavy ? M::Heavy : M::Fist;
    case EObolonDamageKind::Bullet: case EObolonDamageKind::Pellet: break;
    default: return M::None;
    }
    if (!Blow.Way.IsNearlyZero() && FMath::Abs(Blow.Way.GetSafeNormal() | N) < FMath::Sin(FMath::DegreesToRadians(GrazeAngle))) return M::Graze;
    if (Blow.Kind == EObolonDamageKind::Pellet) return Blow.Range < TornWithin ? M::Torn : M::Shot;
    return Blow.Case == EObolonCase::Pistol ? M::Pistol : Blow.Case == EObolonCase::Auto ? M::Auto : M::Rifle;
}

FVector UObolonMarkSettings::GrainOf(const FHitResult& Hit)
{
    const FVector N = Hit.ImpactNormal;
    const auto* C = Cast<UStaticMeshComponent>(Hit.GetComponent());
    if (const UStaticMesh* Mesh = C ? C->GetStaticMesh().Get() : nullptr)
    {
        FTransform At = C->GetComponentTransform();
        if (const auto* Many = Cast<UInstancedStaticMeshComponent>(C)) Many->GetInstanceTransform(Hit.Item, At, true);
        const FVector Half = FVector(Mesh->GetBounds().BoxExtent) * At.GetScale3D().GetAbs();
        FVector Best = FVector::ZeroVector;
        if (Half.GetMax() * 2 < ObolonMarks::Plank)
            for (const EAxis::Type A : {EAxis::X, EAxis::Y, EAxis::Z})
                if (const FVector Side = FVector::VectorPlaneProject(At.GetUnitAxis(A), N) * Half.GetComponentForAxis(A); Side.SizeSquared() > Best.SizeSquared()) Best = Side;
        if (!Best.IsNearlyZero()) return Best.GetSafeNormal();
    }
    return FVector::VectorPlaneProject(FMath::Abs(N.Z) < .7 ? FVector::UpVector : FVector::ForwardVector, N).GetSafeNormal();
}

void AObolonFx::Stamp(const FHitResult& Hit, const FObolonBlow& Blow, EObolonMark By)
{
    const UObolonMarkSettings& Rules = UObolonMarkSettings::Get();
    const FObolonMarkRow* Row = Rules.FindMark(LastSurface, By);
    LastMark = nullptr;
    if (!Row || !Sheet || !Hit.GetComponent()) return;
    const FVector N = Hit.ImpactNormal, Any = FQuat(N, FMath::FRandRange(0., UE_DOUBLE_TWO_PI)).RotateVector(FVector::VectorPlaneProject(FMath::Abs(N.Z) < .7 ? FVector::UpVector : FVector::ForwardVector, N).GetSafeNormal());
    const FVector Flat = FVector::VectorPlaneProject(Blow.Way.GetSafeNormal(), N);
    const bool bWall = FMath::Abs(N.Z) < .7;
    float Size = float(FMath::FRandRange(Row->Size.X, Row->Size.Y)), Shake = 5;
    FVector U = Any;
    switch (Row->Turn)
    {
    case EObolonMarkTurn::Along: if (Flat.SizeSquared() > .01) U = Flat; break;
    case EObolonMarkTurn::Across: U = bWall ? N ^ FVector::UpVector : Flat.SizeSquared() > .01 ? N ^ Flat : Any; Shake = 14; break;
    case EObolonMarkTurn::Grain: U = UObolonMarkSettings::GrainOf(Hit); break;
    default: Shake = 0; break;
    }
    if (By == EObolonMark::Graze) { Shake = 0; Size *= Blow.Kind == EObolonDamageKind::Pellet ? Rules.GrazeShot : float(Rules.GrazeLong[Blow.Case == EObolonCase::Pistol ? 0 : Blow.Case == EObolonCase::Auto ? 1 : 2]); }
    U = U.GetSafeNormal().RotateAngleAxis(FMath::FRandRange(-Shake, Shake), N);

    // Картинка U идёт вдоль Z декали, смотрит декаль по X — в стену.
    const float Half = Size / 2 / ObolonMarks::Fill;
    UDecalComponent* D = UGameplayStatics::SpawnDecalAttached(Sheet, FVector(ObolonMarks::Deep, Half, Half), Hit.GetComponent(), NAME_None, Hit.ImpactPoint, FRotationMatrix::MakeFromXZ(-N, U).Rotator(), EAttachLocation::KeepWorldPosition, Rules.Life);
    if (!D) return;
    // Размер — в сантиметрах мира, как бы ни был растянут предмет.
    D->SetUsingAbsoluteScale(true);
    D->SetRelativeScale3D(FVector::OneVector);
    const FLinearColor Edge = Rules.FindSkin(LastSurface)->Edge;
    // Номер картинки и плотность — в красном, цвет скола — в остальных: материал один на все следы (M_HitMark).
    D->SetDecalColor(FLinearColor(Row->First + FMath::RandRange(0, Row->Num - 1) + FMath::Clamp(Row->Hold, 0.f, .95f), Edge.R, Edge.G, Edge.B));
    D->SetFadeScreenSize(.001f);
    D->SetFadeOut(FMath::Max(0.f, Rules.Life - Rules.Fade), Rules.Fade, false);
    LastMark = D;
    // Старые уступают место новым. У дроби свой счёт: очередь из «Сайги» не стирает остальные следы.
    const bool bShot = Blow.Kind == EObolonDamageKind::Pellet;
    TArray<TWeakObjectPtr<UDecalComponent>>& Ring = bShot ? Pocks : Marks;
    Ring.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& M) { return !M.IsValid(); });
    for (const int32 Most = bShot ? Rules.MostShot : Rules.Most; Ring.Num() && Ring.Num() >= Most; Ring.RemoveAt(0)) Ring[0]->DestroyComponent();
    Ring.Add(D);
}
