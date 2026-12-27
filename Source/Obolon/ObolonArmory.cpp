#include "ObolonArmory.h"
#include "ObolonCharacter.h"
#include "ObolonInteractPrivate.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInterface.h"

using namespace ObolonObj;

namespace
{
    AObolonCharacter* HeroOf(const AActor* User) { return const_cast<AObolonCharacter*>(Cast<AObolonCharacter>(User)); }

    FString Percent(float Value) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value)); }

    /** «Использованное, 70% · 30 патронов · Коллиматор, Глушитель» */
    FString Describe(const FObolonWeaponInstance& I)
    {
        const UObolonWeapon* W = I.GetWeapon();
        if (!W) return FString();
        FString Out = FString::Printf(TEXT("%s, %s"), *ObolonWeaponText::Wear(I.GetWear()).ToString(), *Percent(I.Durability));
        if (W->IsGun()) Out += FString::Printf(TEXT(" · патронов %d/%d"), I.CurrentAmmo, FObolonWeaponRuntimeStats::Compute(W, I).MagazineSize);
        FString Parts;
        for (const FName A : I.InstalledAttachments) if (const auto* M = UObolonGearLibrary::Get()->FindAttachment(A)) Parts += (Parts.IsEmpty() ? TEXT("") : TEXT(", ")) + M->DisplayName.ToString();
        return Parts.IsEmpty() ? Out : Out + TEXT(" · ") + Parts;
    }

    /** Куртка и разгрузка висят на том же манекене, что и бронежилет. */
    EObolonGearSlot PlaceOf(EObolonGearSlot S) { return S == EObolonGearSlot::Jacket || S == EObolonGearSlot::Rig ? EObolonGearSlot::Torso : S; }

    const FObolonGearItem* WornFor(const AObolonCharacter& Who, EObolonGearSlot S)
    {
        const FObolonGearItem* G = Who.Equipment->GetWorn(S);
        for (const EObolonGearSlot Other : {EObolonGearSlot::Torso, EObolonGearSlot::Rig, EObolonGearSlot::Jacket}) if (!G && PlaceOf(S) == EObolonGearSlot::Torso) G = Who.Equipment->GetWorn(Other);
        return G;
    }

    void StowGear(const AActor* From, const FObolonGearItem& G) { if (AObolonPlayer* P = AObolonPlayer::Get(From)) P->Stow(G); }

    FString DescribeGear(const FObolonGearItem& I)
    {
        const UObolonArmor* A = I.GetArmor();
        if (!A) return FString();
        return A->MaxDurability > 0 ? FString::Printf(TEXT("защита %s · прочность %d/%d"), *Percent(A->Protection * 100), FMath::RoundToInt(I.Durability), FMath::RoundToInt(A->MaxDurability)) : ObolonGearText::Slot(A->Slot).ToString();
    }


    TArray<EObolonWeaponCategory> CategoriesOf(const FString& Letters)
    {
        TArray<EObolonWeaponCategory> Out;
        for (const TCHAR C : Letters)
            switch (C)
            {
            case 'A': Out.Add(EObolonWeaponCategory::Automatic); break;
            case 'S': Out.Add(EObolonWeaponCategory::Shotgun); break;
            case 'R': Out.Add(EObolonWeaponCategory::Rifle); break;
            case 'P': Out.Add(EObolonWeaponCategory::Pistol); break;
            case 'M': Out.Add(EObolonWeaponCategory::Melee); break;
            default: break;
            }
        return Out;
    }

    /** Что делает модификация: «шум −65%, урон −5%». */
    FString EffectOf(const UObolonWeaponAttachment& A)
    {
        FString Out;
        auto Put = [&](const TCHAR* Name, float Scale)
        {
            const int32 P = FMath::RoundToInt((Scale - 1) * 100);
            if (P) Out += FString::Printf(TEXT("%s%s %s%d%%"), Out.IsEmpty() ? TEXT("") : TEXT(", "), Name, P > 0 ? TEXT("+") : TEXT("−"), FMath::Abs(P));
        };
        Put(TEXT("урон"), A.DamageScale);
        Put(TEXT("дальность"), A.RangeScale);
        Put(TEXT("разброс"), A.SpreadScale);
        Put(TEXT("разброс с прицелом"), A.AimSpreadScale);
        Put(TEXT("отдача"), A.RecoilScale);
        Put(TEXT("магазин"), A.MagazineScale);
        Put(TEXT("перезарядка"), A.ReloadScale);
        Put(TEXT("время прицеливания"), A.AimTimeScale);
        Put(TEXT("шум"), A.NoiseScale);
        Put(TEXT("вспышка"), A.FlashScale);
        if (A.bScope) Out += Out.IsEmpty() ? TEXT("оптика") : TEXT(", оптика");
        if (A.bLight) Out += Out.IsEmpty() ? TEXT("свет, клавиша N") : TEXT(", свет, клавиша N");
        if (A.bLaser) Out += Out.IsEmpty() ? TEXT("луч, клавиша N") : TEXT(", луч, клавиша N");
        return Out.IsEmpty() ? FString(TEXT("внешний вид")) : Out;
    }
}

// ---------------------------------------------------------------- Стойка

AObolonWeaponRack::AObolonWeaponRack()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    RootComponent = Body;
    Solid(Body);
    Mark = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mark"));
    Mark->SetupAttachment(Body);
    Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mark->SetCastShadow(false);
    Mark->SetCanEverAffectNavigation(false);
    Mark->bReceivesDecals = false;
}

void AObolonWeaponRack::Setup(const FObolonCellObject& O)
{
    RackID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Оружейная стойка")));
    if (const FString Size = O.Param(TEXT("Mark")); !Size.IsEmpty()) MarkSize = VectorOf(Size);
    // Сам кубик прозрачен: рисуется только подсветка поверх него.
    Mark->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    if (UMaterialInterface* Clear = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/Materials/M_RackMark.M_RackMark"), nullptr, LOAD_NoWarn | LOAD_Quiet)) Mark->SetMaterial(0, Clear); ;
    Mark->SetVisibility(false);
    Mark->SetRelativeScale3D(MarkSize / 100);

    TArray<FString> List;
    O.Param(TEXT("Slots")).ParseIntoArray(List, TEXT(";"));
    for (int32 I = 0; I < List.Num(); ++I)
    {
        TArray<FString> F, N;
        List[I].ParseIntoArray(F, TEXT("|"));
        if (F.Num() < 3) continue;
        F[0].ParseIntoArray(N, TEXT(" "));
        if (N.Num() != 6) continue;
        FObolonWeaponRackSlot& S = Slots.AddDefaulted_GetRef();
        S.SlotID = FName(*FString::Printf(TEXT("%s.%02d"), *RackID.ToString(), I + 1));
        S.At = FTransform(FRotator(FCString::Atod(*N[3]), FCString::Atod(*N[4]), FCString::Atod(*N[5])), FVector(FCString::Atod(*N[0]), FCString::Atod(*N[1]), FCString::Atod(*N[2])));
        S.Align = F[1] == TEXT("Stand") ? EObolonRackAlign::Stand : F[1] == TEXT("Lay") ? EObolonRackAlign::Lay : F[1] == TEXT("Body") ? EObolonRackAlign::Body : EObolonRackAlign::Hang;
        if (F[2].RemoveFromStart(TEXT("g:")))
        {
            S.bGear = true;
            const int64 V = StaticEnum<EObolonGearSlot>()->GetValueByNameString(F[2]);
            S.GearSlot = V == INDEX_NONE ? EObolonGearSlot::Torso : EObolonGearSlot(V);
        }
        else S.Allowed = CategoriesOf(F[2]);
        if (F.Num() > 3) S.Length = FCString::Atof(*F[3]);
    }
    List.Reset();
    O.Param(TEXT("Items")).ParseIntoArray(List, TEXT(";"));
    for (const FString& Line : List)
    {
        FString Where, What;
        if (!Line.Split(TEXT("="), &Where, &What) || !Slots.IsValidIndex(FCString::Atoi(*Where) - 1)) continue;
        FObolonWeaponRackSlot& S = Slots[FCString::Atoi(*Where) - 1];
        TArray<FString> F;
        What.ParseIntoArray(F, TEXT(":"));
        // ID постоянный: этот предмет один на весь мир, сколько бы раз комнату ни загружали.
        const FGuid Id = FGuid::NewDeterministicGuid(S.SlotID.ToString() + F[0]);
        if (S.bGear)
        {
            if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(FName(*F[0])))
            {
                S.Gear = FObolonGearItem::Make(A);
                S.Gear.InstanceID = Id;
                if (F.Num() > 1) S.Gear.Durability = A->MaxDurability * FCString::Atof(*F[1]) / 100;
            }
            continue;
        }
        const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(*F[0]));
        if (!W) continue;
        S.Weapon = FObolonWeaponInstance::Make(W, F.Num() > 1 ? FCString::Atof(*F[1]) : 100);
        S.Weapon.InstanceID = Id;
        if (F.Num() > 2) S.Weapon.CurrentAmmo = FCString::Atoi(*F[2]);
        if (F.Num() > 3) { TArray<FString> A; F[3].ParseIntoArray(A, TEXT("+")); for (const FString& X : A) S.Weapon.InstalledAttachments.Add(FName(*X)); }
    }
}

void AObolonWeaponRack::BeginPlay()
{
    Super::BeginPlay();
    ShowAll();
}

void AObolonWeaponRack::LoadCellState(const FObolonCellObjectState& Saved)
{
    FObolonRackSaveState S;
    if (!ObolonState::Unpack(Saved, S)) return;
    bTouched = true;
    for (FObolonWeaponRackSlot& Mine : Slots)
    {
        const FObolonRackSlotSave* Was = S.Slots.FindByPredicate([&](const FObolonRackSlotSave& X) { return X.SlotID == Mine.SlotID; });
        Mine.Weapon = Was ? Was->Weapon : FObolonWeaponInstance();
        Mine.Gear = Was ? Was->Gear : FObolonGearItem();
    }
    if (HasActorBegunPlay()) ShowAll();
}

void AObolonWeaponRack::SaveCellState(FObolonCellObjectState& Saved) const
{
    if (!bTouched) return;
    FObolonRackSaveState S;
    S.RackID = RackID;
    for (const FObolonWeaponRackSlot& Mine : Slots) if (Mine.IsOccupied()) S.Slots.Add({Mine.SlotID, Mine.Weapon, Mine.Gear});
    ObolonState::Pack(S, Saved);
}

int32 AObolonWeaponRack::CountOccupied() const
{
    int32 N = 0;
    for (const FObolonWeaponRackSlot& S : Slots) N += S.IsOccupied();
    return N;
}

void AObolonWeaponRack::ShowSlot(int32 I)
{
    FObolonWeaponRackSlot& S = Slots[I];
    S.State = I == Active ? EObolonRackSlotState::Choosing : S.IsOccupied() ? EObolonRackSlotState::Occupied : EObolonRackSlotState::Free;
    for (UStaticMeshComponent* C : S.GearParts) if (C) C->DestroyComponent();
    S.GearParts.Reset();
    if (!S.Weapon.IsValid()) { if (S.Display) S.Display->DestroyComponent(); S.Display = nullptr; }
    if (GetNetMode() == NM_DedicatedServer) return;
    if (S.Weapon.IsValid())
    {
        if (!S.Display)
        {
            S.Display = NewObject<UObolonWeaponDisplayComponent>(this, NAME_None, RF_Transient);
            S.Display->DetailDistance = 900;
            S.Display->SetupAttachment(Body);
            S.Display->RegisterComponent();
        }
        S.Display->Show(S.Weapon);
        // Точка места — про модель целиком, а начало модели оружия — в рукояти: сдвигаем по габаритам вместе с модификациями.
        const FBox B = S.Display->GetBox();
        // Висит на крючках за рукоять и цевьё: по высоте меряем от рукояти, прицел сверху или магазин снизу оружие не сдвигают.
        const UObolonWeapon* W = S.Weapon.GetWeapon();
        FVector Shift(-B.GetCenter().X, -B.GetCenter().Y, W && W->IsMelee() ? 0 : -3);
        if (S.Align == EObolonRackAlign::Stand) Shift = FVector(-B.Min.X, -B.GetCenter().Y, -B.GetCenter().Z);
        else if (S.Align == EObolonRackAlign::Lay) Shift = FVector(-B.GetCenter().X, -B.Min.Y, -B.GetCenter().Z);
        S.Display->SetRelativeTransform(FTransform(Shift) * S.At);
    }
    else if (const UObolonArmor* A = S.Gear.GetArmor())
    {
        const auto* Points = GetDefault<UObolonEquipmentComponent>();
        for (const FObolonGearPart& P : A->Parts)
        {
            UStaticMesh* Mesh = P.Mesh.LoadSynchronous();
            if (!Mesh) continue;
            const FObolonBodyPoint* At = Points->Points.Find(P.Point);
            UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
            C->SetupAttachment(Body);
            C->SetStaticMesh(Mesh);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCanEverAffectNavigation(false);
            C->SetRelativeTransform((At ? At->At : FTransform::Identity) * S.At);
            C->RegisterComponent();
            C->SetCustomPrimitiveDataFloat(0, 1 - S.Gear.GetShare());
            C->SetCustomPrimitiveDataFloat(1, float(GetTypeHash(S.Gear.InstanceID) % 997) / 997);
            C->SetCustomPrimitiveDataVector4(2, FVector4(1, 1, 1, 0));
            S.GearParts.Add(C);
        }
    }
}

FVector AObolonWeaponRack::PointOf(int32 I) const
{
    const FObolonWeaponRackSlot& S = Slots[I];
    FVector At = S.At.GetLocation();
    if (S.Align == EObolonRackAlign::Stand) At += S.At.GetRotation().GetForwardVector() * 45;
    if (S.Align == EObolonRackAlign::Body) At.Z += S.GearSlot == EObolonGearSlot::Head ? 172 : S.GearSlot == EObolonGearSlot::Back ? 118 : 128;
    return GetActorTransform().TransformPosition(At);
}

FVector AObolonWeaponRack::GetInteractionPoint(const FVector& Hit) const { return Slots.IsValidIndex(Looked) ? PointOf(Looked) : Hit; }

int32 AObolonWeaponRack::FindSlot(const AActor* User) const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (!Who || Slots.IsEmpty()) return Slots.IsEmpty() ? INDEX_NONE : 0;
    const FVector From = Who->Camera->GetComponentLocation(), Way = Who->GetViewRotation().Vector();
    int32 Best = 0;
    double Least = MAX_dbl;
    for (int32 I = 0; I < Slots.Num(); ++I)
    {
        // Длинное оружие — отрезок, а не точка: в него легко попасть и у края.
        const FObolonWeaponRackSlot& S = Slots[I];
        const FVector C = PointOf(I), Along = GetActorTransform().TransformVectorNoScale(S.At.GetRotation().GetForwardVector()) * (S.bGear ? 0 : FMath::Max(8.f, S.Length * .32f));
        FVector A, B;
        FMath::SegmentDistToSegmentSafe(From, From + Way * 600, C - Along, C + Along, A, B);
        double D = FVector::Dist(A, B);
        if (I == Looked) D -= 2.5; // у границы двух мест выбор не дрожит
        if (D < Least) { Least = D; Best = I; }
    }
    return Best;
}

bool AObolonWeaponRack::Fits(int32 I, const FObolonWeaponInstance& Item, FText* Why) const
{
    auto No = [&](const TCHAR* Text) { if (Why) *Why = T(Text); return false; };
    const UObolonWeapon* W = Item.GetWeapon();
    if (!Slots.IsValidIndex(I) || !W) return No(TEXT("нет такого места"));
    const FObolonWeaponRackSlot& S = Slots[I];
    if (S.bGear) return No(TEXT("место для экипировки"));
    if (!S.Allowed.Contains(W->WeaponCategory)) return No(TEXT("не для этого места"));
    if (S.Length > 0)
        if (const UStaticMesh* M = W->WeaponMesh.LoadSynchronous(); M && M->GetBoundingBox().GetSize().X > S.Length) return No(TEXT("слишком длинное"));
    return true;
}

bool AObolonWeaponRack::HasAnything(const AActor* User, int32 I) const
{
    const UObolonInventory* Bag = BagOf(this);
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (!Bag || !Slots.IsValidIndex(I)) return false;
    if (Slots[I].bGear)
    {
        return (Who && WornFor(*Who, Slots[I].GearSlot)) || Bag->GetGear().ContainsByPredicate([&](const FObolonGearItem& G) { const UObolonArmor* A = G.GetArmor(); return A && PlaceOf(A->Slot) == PlaceOf(Slots[I].GearSlot); });
    }
    return Bag->GetWeapons().ContainsByPredicate([&](const FObolonSlot& S) { return Fits(I, S.Item); });
}

void AObolonWeaponRack::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    const auto& Set = UObolonInteractionSettings::Get();
    const int32 I = Looked = FindSlot(User);
    Base(D, RackID, Title, Set.PriorityStorage, Set.UsualDistance + 40);
    if (I == INDEX_NONE) { D.bEnabled = false; return; }
    const FObolonWeaponRackSlot& S = Slots[I];
    const FString Number = Slots.Num() > 1 ? FString::Printf(TEXT(" · место %d"), I + 1) : FString();
    if (S.IsOccupied())
    {
        const UObolonWeapon* W = S.Weapon.GetWeapon();
        const UObolonArmor* A = S.Gear.GetArmor();
        ObolonUse::Fill(D, *FString::Printf(TEXT("Rack.Take.%d"), I), EObolonInteractionType::Pickup, T(TEXT("Забрать")));
        D.DisplayName = W ? W->DisplayName : A ? A->DisplayName : Title;
        D.Details = FText::FromString(W ? Describe(S.Weapon) : DescribeGear(S.Gear));
        if (HasAnything(User, I)) D.AlternateText = T(TEXT("Заменить"));
        return;
    }
    ObolonUse::Fill(D, *FString::Printf(TEXT("Rack.Put.%d"), I), EObolonInteractionType::Storage, S.bGear ? T(TEXT("Повесить экипировку")) : T(TEXT("Положить оружие")));
    D.DisplayName = FText::FromString(Title.ToString() + (S.bGear ? TEXT(" · ") + ObolonGearText::Slot(S.GearSlot).ToString().ToLower() : Number));
    if (!HasAnything(User, I)) { D.bEnabled = false; D.FailureText = S.bGear ? T(TEXT("Нет подходящей экипировки")) : T(TEXT("Нет подходящего оружия")); }
}

void AObolonWeaponRack::GetHighlightParts(TArray<UMeshComponent*>& Parts) const
{
    if (!Slots.IsValidIndex(Looked)) return;
    const FObolonWeaponRackSlot& S = Slots[Looked];
    if (S.Display) for (UStaticMeshComponent* C : S.Display->GetParts()) Parts.Add(C);
    for (UStaticMeshComponent* C : S.GearParts) Parts.Add(C);
    if (Parts.Num()) return;
    FTransform At = S.At;
    if (S.Align == EObolonRackAlign::Stand) At.AddToTranslation(S.At.GetRotation().GetForwardVector() * 45);
    if (S.bGear) { Parts.Add(Body); return; }
    Mark->SetRelativeTransform(FTransform(At.GetRotation(), At.GetLocation(), MarkSize / 100));
    Mark->SetVisibility(true);
    Parts.Add(Mark);
}

void AObolonWeaponRack::OnUsed_Implementation(AActor* User)
{
    const int32 I = FindSlot(User);
    if (!Slots.IsValidIndex(I)) return;
    if (Slots[I].IsOccupied()) { Take(I, User); return; }
    InteractAlternate(User);
}

void AObolonWeaponRack::InteractAlternate(AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    const int32 I = FindSlot(User);
    if (!P || !Slots.IsValidIndex(I) || !HasAnything(User, I)) return;
    Active = I;
    Slots[I].State = EObolonRackSlotState::Choosing;
    P->OpenPanel(this);
}

void AObolonWeaponRack::PanelClosed()
{
    const int32 I = Active;
    Active = INDEX_NONE;
    if (Slots.IsValidIndex(I)) Slots[I].State = Slots[I].IsOccupied() ? EObolonRackSlotState::Occupied : EObolonRackSlotState::Free;
}

void AObolonWeaponRack::FillPage(FObolonPanelPage& Page) const
{
    const UObolonInventory* Bag = BagOf(this);
    if (!Bag || !Slots.IsValidIndex(Active)) return;
    const FObolonWeaponRackSlot& S = Slots[Active];
    const bool bSwap = S.IsOccupied();
    Page.Title = Title;
    if (bSwap)
    {
        const UObolonWeapon* W = S.Weapon.GetWeapon();
        const UObolonArmor* A = S.Gear.GetArmor();
        Page.Text = FText::FromString(FString::Printf(TEXT("Сейчас здесь: %s — %s"), W ? *W->DisplayName.ToString() : A ? *A->DisplayName.ToString() : TEXT(""), W ? *Describe(S.Weapon) : *DescribeGear(S.Gear)));
    }
    Page.Heads[0] = FText::FromString(FString::Printf(TEXT("Место %d: что %s"), Active + 1, bSwap ? TEXT("положить взамен") : TEXT("положить")));
    Page.Verb = bSwap ? T(TEXT("Заменить")) : T(TEXT("Положить"));
    if (S.bGear)
    {
        const AObolonPlayer* P = AObolonPlayer::Get(this);
        const AObolonCharacter* Who = P ? Cast<AObolonCharacter>(P->GetPawn()) : nullptr;
        if (const FObolonGearItem* Worn = Who ? WornFor(*Who, S.GearSlot) : nullptr) Page.Rows[0].Add({ObolonRow::Of(Worn->InstanceID), FText::FromString(Worn->GetArmor()->DisplayName.ToString() + TEXT(" (надето)")), FText::FromString(DescribeGear(*Worn))});
        for (const FObolonGearItem& G : Bag->GetGear()) if (const UObolonArmor* A = G.GetArmor()) Page.Rows[0].Add({ObolonRow::Of(G.InstanceID), A->DisplayName, FText::FromString(DescribeGear(G)), PlaceOf(A->Slot) == PlaceOf(S.GearSlot)});
        return;
    }
    for (const FObolonSlot& W : Bag->GetWeapons())
    {
        FText Why;
        const bool bFits = Fits(Active, W.Item, &Why);
        Page.Rows[0].Add({ObolonRow::Of(W.Item.InstanceID), W.Weapon->DisplayName, bFits ? FText::FromString(Describe(W.Item)) : Why, bFits});
    }
}

bool AObolonWeaponRack::Pick(int32, FName Row, bool, AActor* User)
{
    if (!Put(Active, ObolonRow::Id(Row), User)) { ObolonState::Play(this, TEXT("Deny"), .5f); return true; }
    return false;
}

bool AObolonWeaponRack::Put(int32 I, FGuid Id, AActor* User)
{
    AObolonCharacter* Who = HeroOf(User);
    UObolonInventory* Bag = BagOf(this);
    if (!Bag || !Who || !Slots.IsValidIndex(I)) return false;
    FObolonWeaponRackSlot& S = Slots[I];
    if (S.bGear)
    {
        FObolonGearItem New;
        const FObolonGearItem* Worn = WornFor(*Who, S.GearSlot);
        if (Worn && Worn->InstanceID == Id) { const UObolonArmor* A = Worn->GetArmor(); Who->Equipment->TakeOff(A ? A->Slot : S.GearSlot, New); }
        else
        {
            const FObolonGearItem* G = Bag->GetGear().FindByPredicate([&](const FObolonGearItem& X) { return X.InstanceID == Id; });
            if (!G || !G->GetArmor() || PlaceOf(G->GetArmor()->Slot) != PlaceOf(S.GearSlot) || !Bag->RemoveGear(Id, New)) return false;
        }
        // Снятое с манекена сразу надевается: руки у игрока уже на нём.
        if (S.Gear.IsValid()) { FObolonGearItem Old; if (Who->Equipment->Wear(S.Gear, &Old)) StowGear(this, Old); }
        S.Gear = New;
    }
    else
    {
        const FObolonSlot* Mine = Bag->FindWeapon(Id);
        if (!Mine || !Fits(I, Mine->Item)) return false;
        FObolonWeaponInstance New;
        const bool bHeld = Who->Arsenal->GetItemId() == Id; // отдал то, что в руках, — взял другое в руки
        if (!Who->Arsenal->TakeInstance(Id, New)) return false;
        const FObolonWeaponInstance Old = S.Weapon;
        S.Weapon = New;
        // Одно ушло — для другого место точно есть.
        if (Old.IsValid() && !Who->Arsenal->AddInstance(Old, bHeld)) { S.Weapon = Old; Who->Arsenal->AddInstance(New, bHeld); return false; }
    }
    bTouched = true;
    ShowSlot(I);
    ObolonState::Play(this, TEXT("RackPut"), .8f);
    Who->ReachFor(PointOf(I));
    return true;
}

bool AObolonWeaponRack::Take(int32 I, AActor* User)
{
    AObolonCharacter* Who = HeroOf(User);
    UObolonInventory* Bag = BagOf(this);
    if (!Bag || !Who || !Slots.IsValidIndex(I) || !Slots[I].IsOccupied()) return false;
    FObolonWeaponRackSlot& S = Slots[I];
    if (S.Weapon.IsValid())
    {
        if (!Who->Arsenal->AddInstance(S.Weapon, false)) { Say(this, T(UObolonInventory::SizeOf(S.Weapon.GetWeapon()) ? TEXT("Нет места") : TEXT("Спина занята: второй ремень есть на разгрузке"))); return false; }
        S.Weapon = FObolonWeaponInstance();
    }
    else
    {
        FObolonGearItem Old;
        if (!Who->Equipment->Wear(S.Gear, &Old)) return false;
        StowGear(this, Old);
        S.Gear = FObolonGearItem();
    }
    bTouched = true;
    ShowSlot(I);
    ObolonState::Play(this, TEXT("RackTake"), .8f);
    Who->ReachFor(PointOf(I));
    return true;
}

// ---------------------------------------------------------------- Верстак

AObolonWorkbench::AObolonWorkbench()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    RootComponent = Body;
    Solid(Body);
}

void AObolonWorkbench::Setup(const FObolonCellObject& O)
{
    BenchID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Верстак")));
    At = FTransform(FRotator(0, O.Number(TEXT("Turn"), 90), -90), VectorOf(O.Param(TEXT("At"), TEXT("0 0 92"))));
    RepairPoints = O.Number(TEXT("Repair"), 25);
}

void AObolonWorkbench::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, BenchID, Title, S.PriorityStorage, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Bench.Open"), EObolonInteractionType::Repair, T(TEXT("Работать с оружием")));
    const UObolonInventory* Bag = BagOf(this);
    if (!Bag || Bag->GetWeapons().IsEmpty()) { D.bEnabled = false; D.FailureText = T(TEXT("Нет оружия")); }
}

void AObolonWorkbench::GetHighlightParts(TArray<UMeshComponent*>& Parts) const { Parts.Add(Body); }

void AObolonWorkbench::OnUsed_Implementation(AActor* User)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    AObolonCharacter* Who = HeroOf(User);
    const UObolonInventory* Bag = BagOf(this);
    if (!P || !Who || !Bag || Bag->GetWeapons().IsEmpty()) return;
    Worker = Who;
    const FGuid InHand = Who->Arsenal->GetItemId();
    Who->Arsenal->Stow(TEXT("Bench"), true);
    P->OpenPanel(this);
    Choose(InHand.IsValid() ? InHand : Bag->GetWeapons()[0].Item.InstanceID);
    P->RefreshPanel();
}

// Оружие с тела переходит на верстак: двух видимых копий одного экземпляра не бывает.
void AObolonWorkbench::Choose(const FGuid& Id)
{
    Chosen = Id;
    if (AObolonCharacter* Who = Worker.Get()) Who->Equipment->SetAside(Id);
    UObolonInventory* Bag = BagOf(this);
    const FObolonSlot* S = Bag && Id.IsValid() ? Bag->FindWeapon(Id) : nullptr;
    if (!S) { if (Display) Display->DestroyComponent(); Display = nullptr; return; }
    if (!Display)
    {
        Display = NewObject<UObolonWeaponDisplayComponent>(this, NAME_None, RF_Transient);
        Display->SetupAttachment(Body);
        Display->RegisterComponent();
    }
    Display->Show(S->Item);
    const FBox B = Display->GetBox();
    Display->SetRelativeTransform(FTransform(FVector(-B.GetCenter().X, -B.Min.Y, -B.GetCenter().Z)) * At);
}

void AObolonWorkbench::PanelClosed()
{
    Choose(FGuid());
    if (AObolonCharacter* Who = Worker.Get()) Who->Arsenal->Unstow(TEXT("Bench"));
    Worker = nullptr;
}

void AObolonWorkbench::FillPage(FObolonPanelPage& Page) const
{
    UObolonInventory* Bag = BagOf(this);
    if (!Bag) return;
    Page.Title = Title;
    Page.Verb = T(TEXT("Выбрать"));
    Page.Heads[0] = T(TEXT("Оружие"));
    for (const FObolonSlot& S : Bag->GetWeapons()) Page.Rows[0].Add({ObolonRow::Of(S.Item.InstanceID), FText::FromString((S.Item.InstanceID == Chosen ? TEXT("▸ ") : TEXT("")) + S.Weapon->DisplayName.ToString()), FText::FromString(Describe(S.Item))});
    const FObolonSlot* S = Bag->FindWeapon(Chosen);
    // Надетую защиту чинят здесь же.
    const AObolonPlayer* Player = AObolonPlayer::Get(this);
    const auto* Who = Player ? Cast<AObolonCharacter>(Player->GetPawn()) : nullptr;
    if (Who) for (const FObolonGearItem& G : Who->Equipment->GetItems())
        if (const UObolonArmor* A = G.GetArmor(); A && A->MaxDurability > 0) Page.Rows[0].Add({ObolonRow::Of(G.InstanceID), FText::FromString((G.InstanceID == Chosen ? TEXT("▸ ") : TEXT("")) + A->DisplayName.ToString()), FText::FromString(DescribeGear(G))});
    Page.Heads[1] = T(TEXT("Что сделать"));
    if (!S)
    {
        const TArray<FObolonGearItem> Worn = Who ? Who->Equipment->GetItems() : TArray<FObolonGearItem>();
        const FObolonGearItem* G = Worn.FindByPredicate([&](const FObolonGearItem& X) { return X.InstanceID == Chosen; });
        if (!G || !G->GetArmor()) return;
        const int32 Plates = Bag->Has(TEXT("Metal"));
        const bool bSound = G->Durability >= G->GetArmor()->MaxDurability - .5f;
        Page.Text = FText::FromString(G->GetArmor()->DisplayName.ToString() + TEXT(": ") + DescribeGear(*G));
        Page.Rows[1].Add({TEXT("Repair"), T(TEXT("Починить")), bSound ? T(TEXT("чинить нечего")) : Plates ? FText::FromString(FString::Printf(TEXT("+%d за металл, есть %d"), FMath::RoundToInt(RepairPoints), Plates)) : T(TEXT("нужен металл")), !bSound && Plates > 0});
        return;
    }
    const FObolonWeaponRuntimeStats R = FObolonWeaponRuntimeStats::Compute(S->Weapon, S->Item);
    Page.Text = FText::FromString(S->Weapon->IsGun()
        ? FString::Printf(TEXT("%s: урон %d, магазин %d, перезарядка %.1f с, шум %d"), *S->Weapon->DisplayName.ToString(), FMath::RoundToInt(R.Damage), R.MagazineSize, R.ReloadTime, FMath::RoundToInt(R.Noise))
        : FString::Printf(TEXT("%s: урон %d"), *S->Weapon->DisplayName.ToString(), FMath::RoundToInt(R.Damage)));
    const int32 Metal = Bag->Has(TEXT("Metal"));
    const bool bWhole = S->Item.Durability >= S->Weapon->DurabilityMax - .5f;
    Page.Rows[1].Add({TEXT("Repair"), T(TEXT("Починить")), bWhole ? T(TEXT("чинить нечего")) : Metal ? FText::FromString(FString::Printf(TEXT("+%d%% за металл, есть %d"), FMath::RoundToInt(RepairPoints), Metal)) : T(TEXT("нужен металл")), !bWhole && Metal > 0});
    for (const FName Id : S->Item.InstalledAttachments)
        if (const auto* A = UObolonGearLibrary::Get()->FindAttachment(Id)) Page.Rows[1].Add({FName(*(TEXT("Off.") + Id.ToString())), FText::FromString(TEXT("Снять: ") + A->DisplayName.ToString()), FText::FromString(EffectOf(*A))});
    for (const auto& I : Bag->GetItems())
        if (const auto* A = UObolonGearLibrary::Get()->FindAttachment(I.Key); A && A->Fits(S->Weapon) && !S->Item.InstalledAttachments.Contains(I.Key)) Page.Rows[1].Add({FName(*(TEXT("On.") + I.Key.ToString())), FText::FromString(TEXT("Поставить: ") + A->DisplayName.ToString()), FText::FromString(EffectOf(*A))});
}

bool AObolonWorkbench::Pick(int32 Column, FName Row, bool, AActor* User)
{
    AObolonCharacter* Who = HeroOf(User);
    UObolonInventory* Bag = BagOf(this);
    if (!Who || !Bag) return false;
    if (Column == 0) { Choose(ObolonRow::Id(Row)); ObolonState::Play(this, TEXT("RackPut"), .6f); return true; }
    FString Text = Row.ToString();
    bool bDone = false;
    if (Row == TEXT("Repair")) bDone = Bag->Has(TEXT("Metal")) > 0 && (Who->Arsenal->Repair(Chosen, RepairPoints) || Who->Equipment->Repair(Chosen, RepairPoints)) && Bag->Remove(TEXT("Metal"), 1);
    else if (Text.RemoveFromStart(TEXT("Off.")))
    {
        const FName Id(*Text);
        if (const auto* A = UObolonGearLibrary::Get()->FindAttachment(Id); A && Bag->Room(Id) > 0) bDone = Who->Arsenal->FitAttachment(Chosen, A->Type, NAME_None) && Bag->Add(Id, 1) > 0;
        else Say(this, T(TEXT("В сумке нет места")));
    }
    else if (Text.RemoveFromStart(TEXT("On.")))
    {
        const FName Id(*Text);
        const auto* A = UObolonGearLibrary::Get()->FindAttachment(Id);
        FName Old;
        if (A && Bag->Has(Id) > 0 && Who->Arsenal->FitAttachment(Chosen, A->Type, Id, &Old))
        {
            Bag->Remove(Id, 1);
            if (!Old.IsNone()) Bag->Add(Old, 1);
            bDone = true;
        }
    }
    if (bDone) Choose(Chosen); // модель на верстаке — уже с новой деталью
    ObolonState::Play(this, bDone ? TEXT("BenchWork") : TEXT("Deny"), .7f);
    return true;
}
