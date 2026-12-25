#include "ObolonWeaponInstance.h"
#include "ObolonEquipment.h"
#include "ObolonWeapon.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"

FObolonWeaponInstance FObolonWeaponInstance::Make(const UObolonWeapon* Weapon, float Durability)
{
    FObolonWeaponInstance I;
    if (!Weapon) return I;
    I.InstanceID = FGuid::NewGuid();
    I.WeaponID = Weapon->GetWeaponID();
    I.CurrentAmmo = Weapon->IsGun() ? Weapon->MagazineSize : 0;
    I.Durability = FMath::Clamp(Durability, 0.f, 100.f);
    return I;
}

UObolonWeapon* FObolonWeaponInstance::GetWeapon() const { return WeaponID.IsNone() ? nullptr : UObolonGearLibrary::Get()->FindWeapon(WeaponID); }

UObolonWeaponAttachment* FObolonWeaponInstance::GetAttachment(EObolonAttachmentType Type) const
{
    for (const FName& Id : InstalledAttachments) if (UObolonWeaponAttachment* A = UObolonGearLibrary::Get()->FindAttachment(Id); A && A->Type == Type) return A;
    return nullptr;
}

FString FObolonWeaponInstance::Pack() const
{
    FString Mods;
    for (const FName& A : InstalledAttachments) Mods += (Mods.IsEmpty() ? TEXT("") : TEXT(",")) + A.ToString();
    return FString::Printf(TEXT("%s;%s;%d;%.3f;%s;%s"), *InstanceID.ToString(EGuidFormats::Digits), *WeaponID.ToString(), CurrentAmmo, Durability, *Mods, SkinID.IsNone() ? TEXT("") : *SkinID.ToString());
}

bool FObolonWeaponInstance::Unpack(const FString& Line, FObolonWeaponInstance& Out)
{
    TArray<FString> F;
    Line.ParseIntoArray(F, TEXT(";"), false);
    if (F.Num() < 6) return false;
    FObolonWeaponInstance I;
    if (!FGuid::ParseExact(F[0], EGuidFormats::Digits, I.InstanceID)) return false;
    I.WeaponID = FName(*F[1]);
    I.CurrentAmmo = FMath::Max(0, FCString::Atoi(*F[2]));
    I.Durability = FMath::Clamp(FCString::Atof(*F[3]), 0.f, 100.f);
    TArray<FString> Mods;
    F[4].ParseIntoArray(Mods, TEXT(","));
    for (const FString& M : Mods) I.InstalledAttachments.Add(FName(*M));
    if (!F[5].IsEmpty()) I.SkinID = FName(*F[5]);
    if (!I.IsValid()) return false;
    Out = I;
    return true;
}

FString FObolonWeaponInstance::GetLookKey() const
{
    TArray<FName> Mods = InstalledAttachments;
    Mods.Sort(FNameLexicalLess());
    FString Key = WeaponID.ToString() + TEXT("_") + FString::FromInt(int32(GetWear())) + TEXT("_") + SkinID.ToString();
    for (const FName& M : Mods) Key += TEXT("_") + M.ToString();
    return Key;
}

// ---------------------------------------------------------------- Модификации

bool UObolonWeaponAttachment::Fits(const UObolonWeapon* Weapon) const
{
    if (!Weapon || AttachmentID.IsNone()) return false;
    const FName Id = Weapon->GetWeaponID();
    if (Weapons.Num() && !Weapons.Contains(Id)) return false;
    if (Categories.Num() && !Categories.Contains(Weapon->WeaponCategory)) return false;
    if (Weapon->AllowedAttachments.Num() && !Weapon->AllowedAttachments.Contains(AttachmentID)) return false;
    if (Type == EObolonAttachmentType::Look) return Weapon->IsGun() || Weapon->WeaponCategory == EObolonWeaponCategory::Melee;
    const FObolonAttachmentSlot* Slot = Weapon->AttachmentSlots.FindByPredicate([this](const FObolonAttachmentSlot& S) { return S.Type == Type; });
    return Slot && (Slot->Allowed.IsEmpty() || Slot->Allowed.Contains(AttachmentID));
}

UStaticMesh* UObolonWeaponAttachment::GetMesh(FName WeaponID) const
{
    const TSoftObjectPtr<UStaticMesh>* Own = MeshFor.Find(WeaponID);
    return (Own ? *Own : Mesh).LoadSynchronous();
}

FObolonWeaponRuntimeStats FObolonWeaponRuntimeStats::Compute(const UObolonWeapon* W, const FObolonWeaponInstance& Item)
{
    FObolonWeaponRuntimeStats R;
    if (!W) return R;
    R.Damage = W->Damage;
    R.HeadMultiplier = W->HeadMultiplier;
    R.Range = W->Range;
    R.MagazineSize = W->MagazineSize;
    R.ReloadTime = W->ReloadTime;
    R.EquipTime = W->EquipTime;
    R.SpreadScale = FMath::Lerp(1.5f, .5f, FMath::Clamp(W->Accuracy / 100, 0.f, 1.f)); // 50 — числа разброса как записаны
    R.AimMultiplier = W->AimMultiplier;
    R.RecoilUp = W->RecoilUp;
    R.RecoilSide = W->RecoilSide;
    R.AimFOV = W->AimFOV;
    R.AimTime = W->AimTime;
    R.AimSpeed = W->AimSpeed;
    R.Weight = W->Weight;
    R.Noise = W->Noise;
    R.FlashSize = W->FlashSize;
    float Magazine = 1;
    for (const FName& Id : Item.InstalledAttachments)
    {
        const UObolonWeaponAttachment* A = UObolonGearLibrary::Get()->FindAttachment(Id);
        if (!A) continue;
        R.Damage *= A->DamageScale;
        R.Range *= A->RangeScale;
        Magazine *= A->MagazineScale;
        R.ReloadTime *= A->ReloadScale;
        R.EquipTime *= A->EquipScale;
        R.SpreadScale *= A->SpreadScale;
        R.AimMultiplier *= A->AimSpreadScale;
        R.RecoilUp *= A->RecoilScale;
        R.RecoilSide *= A->RecoilScale;
        R.AimFOV *= A->AimFOVScale;
        R.AimTime *= A->AimTimeScale;
        R.Weight += A->Weight;
        R.Noise *= A->NoiseScale;
        R.FlashSize *= A->FlashScale;
        R.bSuppressed |= A->bSuppressed;
        R.bScope |= A->bScope;
    }
    R.MagazineSize = FMath::Max(1, FMath::RoundToInt32(R.MagazineSize * Magazine));
    // Износ: до 75 % незаметен, дальше разброс и отдача растут, перезарядка чуть дольше.
    const float Worn = FMath::Clamp((75 - Item.Durability) / 75, 0.f, 1.f);
    R.SpreadScale *= 1 + .6f * Worn;
    R.RecoilUp *= 1 + .2f * Worn;
    R.RecoilSide *= 1 + .35f * Worn;
    R.ReloadTime *= 1 + .15f * Worn;
    return R;
}

// ---------------------------------------------------------------- Библиотека

UObolonGearLibrary* UObolonGearLibrary::Get() { return GEngine->GetEngineSubsystem<UObolonGearLibrary>(); }

void UObolonGearLibrary::Read()
{
    if (bRead) return;
    bRead = true;
    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
#if WITH_EDITOR
    Registry.ScanPathsSynchronous({TEXT("/Game/Weapons")});
#endif
    TArray<FAssetData> Found;
    Registry.GetAssetsByPath(TEXT("/Game/Weapons"), Found, true);
    for (const FAssetData& D : Found)
    {
        const UClass* Class = D.GetClass();
        if (!Class || !Class->IsChildOf<UDataAsset>()) continue;
        UObject* Asset = D.GetAsset();
        if (UObolonWeapon* W = Cast<UObolonWeapon>(Asset)) Weapons.Add(W->GetWeaponID(), W);
        else if (UObolonWeaponAttachment* A = Cast<UObolonWeaponAttachment>(Asset)) Attachments.Add(A->AttachmentID, A);
        else if (UObolonArmor* G = Cast<UObolonArmor>(Asset)) Armors.Add(G->GearID, G);
    }
    UE_LOG(LogTemp, Display, TEXT("Obolon gear: %d weapons, %d attachments, %d armours"), Weapons.Num(), Attachments.Num(), Armors.Num());
}

UObolonWeapon* UObolonGearLibrary::FindWeapon(FName Id) { Read(); return Weapons.FindRef(Id); }
UObolonWeaponAttachment* UObolonGearLibrary::FindAttachment(FName Id) { Read(); return Attachments.FindRef(Id); }
UObolonArmor* UObolonGearLibrary::FindArmor(FName Id) { Read(); return Armors.FindRef(Id); }

TArray<UObolonWeaponAttachment*> UObolonGearLibrary::GetFitting(const UObolonWeapon* Weapon, EObolonAttachmentType Type)
{
    Read();
    TArray<UObolonWeaponAttachment*> Out;
    for (const auto& P : Attachments) if (P.Value && P.Value->Type == Type && P.Value->Fits(Weapon)) Out.Add(P.Value);
    Out.Sort([](const UObolonWeaponAttachment& A, const UObolonWeaponAttachment& B) { return A.AttachmentID.LexicalLess(B.AttachmentID); });
    return Out;
}

// ---------------------------------------------------------------- Надписи

FText ObolonWeaponText::Category(EObolonWeaponCategory C)
{
    static const TCHAR* Names[] = {TEXT("Пистолеты"), TEXT("Автоматы"), TEXT("Дробовики"), TEXT("Винтовки"), TEXT("Метательные"), TEXT("Устройства"), TEXT("Ближний бой"), TEXT("Кулаки")};
    return FText::FromString(Names[FMath::Min(int32(C), 7)]);
}

FText ObolonWeaponText::Ammo(FName Type)
{
    static const TMap<FName, const TCHAR*> Names = {{TEXT("AmmoPistol"), TEXT("Пистолетные патроны")}, {TEXT("AmmoMagnum"), TEXT("Револьверные патроны")}, {TEXT("AmmoRifle"), TEXT("Автоматные патроны")},
        {TEXT("AmmoLight"), TEXT("Малокалиберные патроны")}, {TEXT("AmmoShell"), TEXT("Патроны с дробью")}, {TEXT("AmmoHeavy"), TEXT("Винтовочные патроны")}};
    const TCHAR* const* Name = Names.Find(Type);
    return FText::FromString(Name ? *Name : *Type.ToString());
}

FText ObolonWeaponText::Wear(EObolonWearLevel W)
{
    static const TCHAR* Names[] = {TEXT("Отличное"), TEXT("Использованное"), TEXT("Изношенное"), TEXT("Повреждённое")};
    return FText::FromString(Names[FMath::Min(int32(W), 3)]);
}

FText ObolonWeaponText::Attachment(EObolonAttachmentType T)
{
    static const TCHAR* Names[] = {TEXT("Прицел"), TEXT("Дульное устройство"), TEXT("Магазин"), TEXT("Рукоятка"), TEXT("Ствол"), TEXT("Приклад"), TEXT("Устройство"), TEXT("Внешний вид")};
    return FText::FromString(Names[FMath::Min(int32(T), 7)]);
}

FLinearColor ObolonWeaponText::CategoryColor(EObolonWeaponCategory C)
{
    static const uint32 Colours[] = {0xF2C230, 0xF08A24, 0xD8402E, 0x8A5CC8, 0x3F78D0, 0x2FB3A8, 0x6DAF46, 0x96663C};
    return FLinearColor::FromSRGBColor(FColor(Colours[FMath::Min(int32(C), 7)] | 0xFF000000));
}

FLinearColor ObolonWeaponText::WearColor(EObolonWearLevel W)
{
    static const uint32 Colours[] = {0x8EBE59, 0xE3C04A, 0xE08A33, 0xD04A34};
    return FLinearColor::FromSRGBColor(FColor(Colours[FMath::Min(int32(W), 3)] | 0xFF000000));
}
