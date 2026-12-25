#include "ObolonWeaponDisplay.h"
#include "ObolonWeapon.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

UObolonWeaponDisplayComponent::UObolonWeaponDisplayComponent() { PrimaryComponentTick.bCanEverTick = false; }

UStaticMeshComponent* UObolonWeaponDisplayComponent::Add(UStaticMesh* Mesh, const FTransform& At, bool bSmall)
{
    if (!Mesh) return nullptr;
    UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
    C->SetupAttachment(this);
    C->SetMobility(EComponentMobility::Movable);
    C->SetStaticMesh(Mesh);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->SetGenerateOverlapEvents(false);
    C->bReceivesDecals = false;
    C->SetRelativeTransform(At);
    if (bSmall && DetailDistance > 0) C->SetCullDistance(DetailDistance);
    C->SetVisibleFlag(IsVisible());
    C->SetHiddenInGame(bHiddenInGame);
    C->RegisterComponent();
    Parts.Add(C);
    return C;
}

void UObolonWeaponDisplayComponent::Clear()
{
    for (UStaticMeshComponent* C : Parts) if (C) C->DestroyComponent();
    Parts.Reset();
    if (Weapon && Weapon->WeaponMesh.IsNull()) FObolonPart::Build(this, {});
    if (Lamp) { Lamp->DestroyComponent(); Lamp = nullptr; }
    Base = Magazine = Action = Ray = nullptr;
    Weapon = nullptr;
    Item = FObolonWeaponInstance();
    MuzzleShift = 0;
}

void UObolonWeaponDisplayComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    Clear();
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UObolonWeaponDisplayComponent::Show(const FObolonWeaponInstance& In)
{
    if (Weapon && In.InstanceID == Item.InstanceID && In.GetLookKey() == Item.GetLookKey())
    {
        const bool bWorn = In.Durability != Item.Durability;
        Item = In;
        if (bWorn) SetWear(In.Durability);
        return;
    }
    const bool bWasOn = bDevice;
    Clear();
    Weapon = In.GetWeapon();
    if (!Weapon) return;
    Item = In;
    if (UStaticMesh* Body = Weapon->WeaponMesh.LoadSynchronous())
    {
        Base = Add(Body, FTransform::Identity, false);
        // Установленные модификации заменяют стандартные части: магазин, приклад, рукоятку.
        const UObolonWeaponAttachment* Clip = In.GetAttachment(EObolonAttachmentType::Magazine);
        UStaticMesh* ClipMesh = Clip ? Clip->GetMesh(In.WeaponID) : nullptr;
        MagazineAt = GetPoint(TEXT("Magazine"));
        Magazine = Add(ClipMesh ? ClipMesh : Weapon->MagazineMesh.LoadSynchronous(), MagazineAt, false);
        const EObolonReloadStyle Style = Weapon->AnimationSet ? Weapon->AnimationSet->Reload : EObolonReloadStyle::Magazine;
        bLoose = Style == EObolonReloadStyle::Clip || Style == EObolonReloadStyle::Cylinder;
        ShowMagazine(true);
        ActionAt = GetPoint(TEXT("Action"));
        Action = Add(Weapon->ActionMesh.LoadSynchronous(), ActionAt, true);
        for (const FObolonAttachmentSlot& Slot : Weapon->AttachmentSlots)
        {
            if (Slot.Type == EObolonAttachmentType::Magazine) continue;
            const UObolonWeaponAttachment* A = In.GetAttachment(Slot.Type);
            UStaticMesh* Mesh = A ? A->GetMesh(In.WeaponID) : nullptr;
            if (!Mesh && !A) { const TSoftObjectPtr<UStaticMesh>* Usual = Weapon->StandardParts.Find(Slot.Type); Mesh = Usual ? Usual->LoadSynchronous() : nullptr; }
            if (Mesh) Add(Mesh, Slot.Offset * GetPoint(Slot.Point), Slot.Type != EObolonAttachmentType::Stock && Slot.Type != EObolonAttachmentType::Barrel);
            if (A) MuzzleShift += A->MuzzleShift;
        }
    }
    else FObolonPart::Build(this, Weapon->Parts); // прежние модели из простых фигур
    SetWear(In.Durability);
    if (bWasOn) SetDevice(true);
}

void UObolonWeaponDisplayComponent::SetWear(float Durability)
{
    Item.Durability = Durability;
    const UObolonWeaponAttachment* Paint = Item.GetAttachment(EObolonAttachmentType::Look);
    const FLinearColor Colour = Paint ? Paint->Paint : FLinearColor(1, 1, 1, 0);
    // Царапины лежат у каждого экземпляра по-своему, но всегда одинаково.
    const float Seed = float(GetTypeHash(Item.InstanceID) % 997) / 997;
    for (UStaticMeshComponent* C : Parts)
    {
        if (!C) continue;
        C->SetCustomPrimitiveDataFloat(0, 1 - FMath::Clamp(Durability, 0.f, 100.f) / 100);
        C->SetCustomPrimitiveDataFloat(1, Seed);
        C->SetCustomPrimitiveDataVector4(2, FVector4(Colour.R, Colour.G, Colour.B, Colour.A));
    }
}

bool UObolonWeaponDisplayComponent::HasPoint(FName Name) const { return Base && Base->GetStaticMesh() && Base->GetStaticMesh()->FindSocket(Name); }

FTransform UObolonWeaponDisplayComponent::GetPoint(FName Name, const FVector& Fallback) const
{
    FTransform T(Fallback);
    if (const UStaticMeshSocket* S = Base && Base->GetStaticMesh() ? Base->GetStaticMesh()->FindSocket(Name) : nullptr) T = FTransform(S->RelativeRotation, S->RelativeLocation);
    else if (Name == TEXT("Muzzle") && Weapon) T = FTransform(Weapon->Muzzle);
    if (Name == TEXT("Muzzle")) T.AddToTranslation(T.GetRotation().GetForwardVector() * MuzzleShift);
    return T;
}

FTransform UObolonWeaponDisplayComponent::GetMagazineHome(float Open) const
{
    if (!Action || !Weapon || Weapon->ActionOpen.IsNearlyZero()) return MagazineAt;
    return MagazineAt * ActionAt.Inverse() * GetMoved(0, Open);
}

void UObolonWeaponDisplayComponent::MoveMagazine(const FTransform& At) { if (Magazine) Magazine->SetRelativeTransform(At); }

void UObolonWeaponDisplayComponent::ShowMagazine(bool bOn, bool bLoading) { if (Magazine) Magazine->SetHiddenInGame(!bOn || (bLoose && !bLoading)); }

FTransform UObolonWeaponDisplayComponent::GetMoved(float Cycle, float Open) const
{
    Open = FMath::Clamp(Open, 0.f, 1.f);
    const bool bSwings = !Weapon->ActionOpen.IsNearlyZero();
    const float Part = FMath::Clamp(bSwings ? Cycle : FMath::Max(Cycle, Open), 0.f, 1.f);
    FTransform T(FQuat::Slerp(FQuat::Identity, Weapon->ActionTurn.Quaternion(), Part), Weapon->ActionTravel * Part);
    if (bSwings && Open > 0) T = T * FTransform(-Weapon->ActionPivot) * FTransform(FQuat::Slerp(FQuat::Identity, Weapon->ActionOpen.Quaternion(), Open)) * FTransform(Weapon->ActionPivot);
    return T * ActionAt;
}

void UObolonWeaponDisplayComponent::MoveAction(float Cycle, float Open) { if (Action && Weapon) Action->SetRelativeTransform(GetMoved(Cycle, Open)); }

FVector UObolonWeaponDisplayComponent::GetRack() const
{
    if (!Weapon || !Action) return FVector(4, 0, 6);
    return GetPoint(TEXT("Rack"), GetPoint(TEXT("Sight"), FVector(0, 0, 8)).GetLocation() + FVector(-.5, 0, -3)).GetLocation();
}

bool UObolonWeaponDisplayComponent::HasDevice() const
{
    const UObolonWeaponAttachment* A = Item.GetAttachment(EObolonAttachmentType::Device);
    return A && (A->bLight || A->bLaser);
}

void UObolonWeaponDisplayComponent::SetDevice(bool bOn)
{
    const UObolonWeaponAttachment* A = Item.GetAttachment(EObolonAttachmentType::Device);
    bDevice = bOn && HasDevice();
    const FTransform At = GetPoint(TEXT("Device"));
    if (bDevice && A->bLight && !Lamp)
    {
        Lamp = NewObject<USpotLightComponent>(GetOwner(), NAME_None, RF_Transient);
        Lamp->SetupAttachment(this);
        Lamp->SetRelativeLocation(At.GetLocation() + FVector(9, 0, 0));
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(30);
        Lamp->SetAttenuationRadius(2400);
        Lamp->SetOuterConeAngle(20);
        Lamp->SetInnerConeAngle(6);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }
    if (bDevice && A->bLaser && !Ray)
    {
        Ray = Add(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")), FTransform::Identity, false);
        Ray->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/Materials/M_Laser.M_Laser"), nullptr, LOAD_NoWarn | LOAD_Quiet));
        Ray->SetCastShadow(false);
        Ray->SetRelativeTransform(FTransform(FRotator(90, 0, 0), At.GetLocation() + FVector(8 + 400, 0, 0), FVector(.004, .004, 8)));
    }
    if (Lamp) Lamp->SetVisibility(bDevice && IsVisible());
    if (Ray) Ray->SetVisibility(bDevice && IsVisible());
}

const TArray<UStaticMeshComponent*> UObolonWeaponDisplayComponent::GetParts() const
{
    TArray<UStaticMeshComponent*> Out;
    for (UStaticMeshComponent* C : Parts) if (C && C != Ray) Out.Add(C);
    return Out;
}

FBox UObolonWeaponDisplayComponent::GetBox() const
{
    FBox Box(ForceInit);
    for (const UStaticMeshComponent* C : GetParts()) if (C->GetStaticMesh() && !(bLoose && C == Magazine)) Box += C->GetStaticMesh()->GetBoundingBox().TransformBy(C->GetRelativeTransform());
    return Box;
}
