#include "ObolonGear.h"

const UObolonGear* UObolonGear::Get()
{
    static TWeakObjectPtr<UObolonGear> Cached; // спрашивают на каждой смене и в каждом кадре окна: диск не трогаем
    if (!Cached.IsValid()) Cached = LoadObject<UObolonGear>(nullptr, TEXT("/Game/Weapons/DA_Gear.DA_Gear"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    return Cached.Get();
}

UObolonWeapon* UObolonGear::FindWeapon(FName Id) const
{
    if (!Id.IsNone()) for (UObolonWeapon* W : Weapons) if (W && W->ItemID == Id) return W;
    return nullptr;
}

bool UObolonGear::IsAmmo(FName Id) const
{
    return !Id.IsNone() && Weapons.ContainsByPredicate([Id](const UObolonWeapon* W) { return W && W->AmmoType == Id; });
}

void UObolonGear::Supply(FName ObjectId, TMap<FName, int32>& Items)
{
    if (const UObolonGear* G = Get())
        for (const FObolonSupply& S : G->Supplies) if (S.ObjectId == ObjectId) for (const auto& I : S.Items) Items.FindOrAdd(I.Key) += I.Value;
}

// ---------------------------------------------------------------- Экземпляр и итоговые числа

FObolonSlot FObolonSlot::Make(UObolonWeapon* W, int32 InReserve)
{
    FObolonSlot S;
    S.Weapon = W;
    S.Id = FGuid::NewGuid();
    if (!W) return S;
    S.Ammo = W->UsesAmmo() ? W->MagazineSize : 0;
    S.Reserve = FMath::Clamp(InReserve, 0, W->MaxReserve);
    if (W->Variance > 0)
    {
        // Свои поправки вытекают из номера: повторно их не бросают.
        FRandomStream Rng(int32(GetTypeHash(S.Id)));
        S.Tweak.Spread = 1 + Rng.FRandRange(-W->Variance, W->Variance);
        S.Tweak.Recoil = 1 + Rng.FRandRange(-W->Variance, W->Variance);
    }
    return S;
}

FObolonGunStats FObolonGunStats::Of(const FObolonSlot& Slot)
{
    FObolonGunStats S;
    const UObolonWeapon* W = Slot.Weapon;
    if (!W) return S;
    // 1. Файл настроек.
    S.Damage = W->Damage;
    S.HeadMultiplier = W->HeadMultiplier;
    S.Range = W->Range;
    S.RoundsPerMinute = W->RoundsPerMinute;
    S.ReloadTime = W->ReloadTime;
    S.EquipTime = W->EquipTime;
    S.BaseSpread = W->BaseSpread;
    S.SpreadPerShot = W->SpreadPerShot;
    S.MaxShotSpread = W->MaxShotSpread;
    S.MoveSpread = W->MoveSpread;
    S.AirSpread = W->AirSpread;
    S.AimMultiplier = W->AimMultiplier;
    S.RecoilUp = W->RecoilUp;
    S.RecoilSide = W->RecoilSide;
    S.AimFOV = W->AimFOV;
    S.AimSpeed = W->AimSpeed;
    S.AimTime = W->AimTime;
    S.KickBack = W->KickBack;
    S.FlashSize = W->FlashSize;
    S.MagazineSize = W->MagazineSize;
    // 2. Поправки экземпляра.
    float Spread = Slot.Tweak.Spread, Recoil = Slot.Tweak.Recoil, Magazine = 1;
    // 3. Модификации: порядок мест постоянный, поэтому итог не зависит от порядка установки.
    if (const UObolonGear* G = Slot.Mods.Num() ? UObolonGear::Get() : nullptr)
        for (int32 I = 0; I <= int32(EObolonModSlot::Tuning); ++I)
        {
            const FName* Id = Slot.Mods.Find(EObolonModSlot(I));
            const FObolonMod* M = Id ? G->FindMod(*Id) : nullptr;
            if (!M) continue;
            S.Damage *= M->Damage;
            S.Range *= M->Range;
            S.RoundsPerMinute *= M->Rate;
            Spread *= M->Spread;
            S.AimMultiplier *= M->AimSpread;
            Recoil *= M->Recoil;
            S.ReloadTime *= M->ReloadTime;
            S.AimTime *= M->AimTime;
            Magazine *= M->Magazine;
            S.AimFOV *= M->AimFOV;
            S.bSilenced |= M->bSilencer;
            if (M->Place == EObolonModSlot::Muzzle) S.ExtraLength += M->Length;
        }
    // 4. Износ.
    const float Worn = 1 - FMath::Clamp(Slot.Condition, 0.f, 1.f);
    Spread *= 1 + W->WearSpread * Worn;
    S.Damage *= 1 - FMath::Clamp(W->WearDamage, 0.f, .9f) * Worn;
    S.BaseSpread *= Spread;
    S.SpreadPerShot *= Spread;
    S.MaxShotSpread *= Spread;
    S.RecoilUp *= Recoil;
    S.RecoilSide *= Recoil;
    S.KickBack *= FMath::Sqrt(Recoil);
    if (S.bSilenced) { S.FlashSize *= .15f; S.Loudness = .32f; }
    // 5. Пределы.
    S.Damage = FMath::Max(0.f, S.Damage);
    S.Range = FMath::Clamp(S.Range, 50.f, 100000.f);
    S.RoundsPerMinute = FMath::Clamp(S.RoundsPerMinute, 1.f, 1500.f);
    S.ReloadTime = FMath::Max(.1f, S.ReloadTime);
    S.AimTime = FMath::Max(.01f, S.AimTime);
    S.AimFOV = FMath::Clamp(S.AimFOV, 15.f, 90.f);
    S.MagazineSize = FMath::Max(1, FMath::RoundToInt32(W->MagazineSize * Magazine));
    return S;
}

// ---------------------------------------------------------------- Надписи

FString ObolonText::ModSlot(EObolonModSlot S)
{
    static const TCHAR* Names[] = {TEXT("прицел"), TEXT("дуло"), TEXT("магазин"), TEXT("рукоятка"), TEXT("ствол"), TEXT("механизм")};
    return Names[FMath::Min(int32(S), int32(UE_ARRAY_COUNT(Names)) - 1)];
}

FString ObolonText::Harm(EObolonHarm H)
{
    static const TCHAR* Names[] = {TEXT("прочее"), TEXT("пули"), TEXT("клинок"), TEXT("удар"), TEXT("взрыв")};
    return Names[FMath::Min(int32(H), int32(UE_ARRAY_COUNT(Names)) - 1)];
}

FString ObolonText::Weapon(const FObolonSlot& Slot)
{
    const UObolonWeapon* W = Slot.Weapon;
    if (!W) return FString();
    const FObolonGunStats S = FObolonGunStats::Of(Slot);
    FString T = FString::Printf(TEXT("%s: урон %.0f"), *W->DisplayName.ToString(), S.Damage);
    if (W->Pellets > 1) T += FString::Printf(TEXT(" × %d"), W->Pellets);
    if (W->Attack == EObolonAttack::Shot) T += FString::Printf(TEXT(", разброс %.2f°, магазин %d"), S.BaseSpread, S.MagazineSize);
    if (W->WearPerAttack > 0) T += FString::Printf(TEXT(", состояние %d %%"), FMath::CeilToInt(Slot.Condition * 100));
    return T;
}

FString ObolonText::Armor(const FObolonArmor& A)
{
    FString T;
    for (const auto& P : A.Protection) if (P.Value > 0) T += FString::Printf(TEXT("%s%s %.0f %%"), T.IsEmpty() ? TEXT("") : TEXT(", "), *Harm(P.Key), P.Value * 100);
    return T;
}
