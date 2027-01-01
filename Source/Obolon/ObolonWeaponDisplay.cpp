#include "ObolonWeaponDisplay.h"
#include "ObolonInspect.h"
#include "ObolonRider.h"
#include "ObolonSling.h"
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
    for (UStaticMeshComponent* C : Rounds) if (C) C->DestroyComponent();
    Rounds.Reset();
    RoundOf.Reset();
    for (UStaticMeshComponent* C : Parts) if (C) C->DestroyComponent();
    Parts.Reset();
    if (Weapon && Weapon->WeaponMesh.IsNull()) FObolonPart::Build(this, {});
    if (Lamp) { Lamp->DestroyComponent(); Lamp = nullptr; }
    if (Sling) { Sling->DestroyComponent(); Sling = nullptr; }
    Base = Magazine = Action = Ray = Spent = nullptr;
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
        Bare = Body->GetBoundingBox();
        auto Usually = [this](const UStaticMesh* M, const FTransform& At) { if (M) Bare += M->GetBoundingBox().TransformBy(At); };
        // Установленные модификации заменяют стандартные части: магазин, приклад, рукоятку.
        const UObolonWeaponAttachment* Clip = In.GetAttachment(EObolonAttachmentType::Magazine);
        UStaticMesh* ClipMesh = Clip ? Clip->GetMesh(In.WeaponID) : nullptr;
        MagazineAt = GetPoint(TEXT("Magazine"));
        Magazine = Add(ClipMesh ? ClipMesh : Weapon->MagazineMesh.LoadSynchronous(), MagazineAt, false);
        const EObolonReloadStyle Style = Weapon->AnimationSet ? Weapon->AnimationSet->Reload : EObolonReloadStyle::Magazine;
        bLoose = Style == EObolonReloadStyle::Clip || Style == EObolonReloadStyle::Cylinder;
        if (!bLoose) Usually(Weapon->MagazineMesh.LoadSynchronous(), MagazineAt);
        ShowMagazine(true);
        ActionAt = GetPoint(TEXT("Action"));
        Action = Add(Weapon->ActionMesh.LoadSynchronous(), ActionAt, true);
        for (const FObolonAttachmentSlot& Slot : Weapon->AttachmentSlots)
        {
            if (Slot.Type == EObolonAttachmentType::Magazine) continue;
            const UObolonWeaponAttachment* A = In.GetAttachment(Slot.Type);
            const TSoftObjectPtr<UStaticMesh>* Usual = Weapon->StandardParts.Find(Slot.Type);
            UStaticMesh* Stock = Usual ? Usual->LoadSynchronous() : nullptr;
            UStaticMesh* Mesh = A ? A->GetMesh(In.WeaponID) : Stock;
            Usually(Stock, Slot.Offset * GetPoint(Slot.Point));
            if (Mesh) Add(Mesh, Slot.Offset * GetPoint(Slot.Point), Slot.Type != EObolonAttachmentType::Stock && Slot.Type != EObolonAttachmentType::Barrel);
            if (A) MuzzleShift += A->MuzzleShift;
        }
    }
    else FObolonPart::Build(this, Weapon->Parts); // прежние модели из простых фигур
    if (!Bare.IsValid) Bare = GetBox();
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
    // Продольный затвор: сначала рукоять вверх, потом назад.
    const bool bLifts = !Weapon->ActionTurn.IsNearlyZero() && !Weapon->ActionTravel.IsNearlyZero();
    const float Lift = bLifts ? FMath::Min(1.f, Part / ObolonRider::LiftPart) : Part, Run = bLifts ? FMath::Max(0.f, (Part - ObolonRider::LiftPart) / (1 - ObolonRider::LiftPart)) : Part;
    FTransform T(FQuat::Slerp(FQuat::Identity, Weapon->ActionTurn.Quaternion(), Lift), Weapon->ActionTravel * Run);
    if (bSwings && Open > 0) T = T * FTransform(-Weapon->ActionPivot) * FTransform(FQuat::Slerp(FQuat::Identity, Weapon->ActionOpen.Quaternion(), Open)) * FTransform(Weapon->ActionPivot);
    return T * ActionAt;
}

void UObolonWeaponDisplayComponent::MoveAction(float Cycle, float Open, float Spin) { if (Action && Weapon) Action->SetRelativeTransform(GetAction(Cycle, Open, Spin)); }

FTransform UObolonWeaponDisplayComponent::GetAction(float Cycle, float Open, float Spin) const
{
    if (!Weapon) return ActionAt;
    return Spin == 0 ? GetMoved(Cycle, Open) : FTransform(FRotator(0, 0, Spin)) * GetMoved(Cycle, Open);
}

void UObolonWeaponDisplayComponent::ShowRounds(int32 Ammo, int32 Full, float Open)
{
    if (!Weapon || !Base) return;
    const TArray<FObolonShownRound>& All = UObolonInspectSettings::Get().Rounds;
    if (!RoundOf.Num())
    {
        for (int32 I = 0; I < All.Num(); ++I)
        {
            const FObolonShownRound& R = All[I];
            UStaticMeshComponent* On = R.On == TEXT("Action") ? Action : R.On == TEXT("Magazine") ? Magazine : Base;
            if (R.Weapon != Weapon->WeaponID || !On) continue;
            RoundOf.Add(I);
            UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
            C->SetupAttachment(On);
            C->SetMobility(EComponentMobility::Movable);
            C->SetStaticMesh(R.Mesh.LoadSynchronous());
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCanEverAffectNavigation(false);
            C->SetGenerateOverlapEvents(false);
            C->bReceivesDecals = false;
            C->SetCastShadow(false);
            C->SetRelativeTransform(FTransform(FQuat::Identity, R.At, R.Size));
            C->SetHiddenInGame(true);
            C->RegisterComponent();
            Rounds.Add(C);
        }
        if (!RoundOf.Num()) RoundOf.Add(INDEX_NONE); // у этого оружия показывать нечего
    }
    for (int32 I = 0; I < Rounds.Num(); ++I)
    {
        const bool bHide = !All.IsValidIndex(RoundOf[I]) || !All[RoundOf[I]].IsSeen(Ammo, Full, Open);
        if (Rounds[I]->bHiddenInGame != bHide) Rounds[I]->SetHiddenInGame(bHide);
    }
}

int32 UObolonWeaponDisplayComponent::CountRounds() const
{
    int32 N = 0;
    for (const UStaticMeshComponent* C : Rounds) N += C && !C->bHiddenInGame;
    return N;
}

void UObolonWeaponDisplayComponent::HideRounds() { for (UStaticMeshComponent* C : Rounds) if (C && !C->bHiddenInGame) C->SetHiddenInGame(true); }

FVector UObolonWeaponDisplayComponent::GetKnob(float Open) const
{
    const UStaticMesh* M = Action ? Action->GetStaticMesh() : nullptr;
    if (!M || !Weapon) return FVector(9, 4, 5);
    if (const UStaticMeshSocket* S = M->FindSocket(TEXT("Knob"))) return GetMoved(0, Open).TransformPosition(S->RelativeLocation);
    // Без точки — тот бок детали, что выступает дальше.
    const FBox B = M->GetBoundingBox();
    return GetMoved(0, Open).TransformPosition(FVector(B.GetCenter().X, (B.Max.Y > -B.Min.Y ? B.Max.Y : B.Min.Y) * .88, 0));
}

FVector UObolonWeaponDisplayComponent::GetHinge() const { return ActionAt.GetLocation() + (Weapon ? Weapon->ActionPivot : FVector::ZeroVector); }

void UObolonWeaponDisplayComponent::ShowSpent(bool bOn)
{
    if (bOn && !Spent && Weapon) Spent = Add(Weapon->EmptyMesh.LoadSynchronous(), MagazineAt, true);
    if (Spent && Spent->bHiddenInGame == bOn) Spent->SetHiddenInGame(!bOn);
}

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

bool UObolonWeaponDisplayComponent::FindSling(FTransform& Front, FTransform& Rear) const
{
    if (!Weapon || Weapon->Sling == EObolonSlingLook::None) return false;
    // Антабка может быть и на прикладе, и на стволах обреза: сокет ищется во всех частях.
    static const FName Names[] = {TEXT("Sling_Front"), TEXT("Sling_Rear")};
    bool bHas[2] = {};
    for (const UStaticMeshComponent* C : Parts)
        for (int32 I = 0; I < 2; ++I)
            if (const UStaticMeshSocket* S = !bHas[I] && C && C->GetStaticMesh() ? C->GetStaticMesh()->FindSocket(Names[I]) : nullptr)
            {
                (I ? Rear : Front) = FTransform(S->RelativeRotation, S->RelativeLocation) * C->GetRelativeTransform();
                bHas[I] = true;
            }
    // Приклад сменили на такой, у которого антабки нет: петля вокруг его шейки.
    if (bHas[0] && !bHas[1]) { Rear = FTransform(FVector(Bare.Min.X * .55, 0, -1)); bHas[1] = true; }
    return bHas[0] && bHas[1];
}

void UObolonWeaponDisplayComponent::LaySling(const UObolonRiderFigure* Man, TConstArrayView<FVector> Worn, float On, float Dt)
{
    if (!Weapon || Weapon->Sling == EObolonSlingLook::None) { HideSling(); return; }
    if (!Sling)
    {
        Sling = NewObject<UObolonSling>(GetOwner(), NAME_None, RF_Transient);
        Sling->SetupAttachment(this);
        Sling->Look = Weapon->Sling;
        Sling->RegisterComponent();
    }
    Sling->Lay(*this, Man, Worn, On, Dt);
}

void UObolonWeaponDisplayComponent::HideSling() { if (Sling && Sling->IsVisible()) Sling->SetVisibility(false); }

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
