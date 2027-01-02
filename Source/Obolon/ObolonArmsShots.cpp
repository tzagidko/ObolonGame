// Снимки боевой системы: как герой держит, носит, перезаряжает и как выглядят меню и износ. Только с ключом -ObolonArmsShots (Tools\\ArmsShots.ps1).
// -ArmsOnly=Hold+Aim+Reload+Body+Blow+Wear+Screen+Room+Guard+Fx — только эти части. Результат: Saved/ArmsShots/<часть>_<имя>.png.
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonDrunk.h"
#include "ObolonCombat.h"
#include "ObolonExplore.h"
#include "ObolonMedicine.h"
#include "ObolonHorse.h"
#include "ObolonScabbard.h"
#include "ObolonMelee.h"
#include "ObolonMountComponent.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "ObolonWeaponWheel.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ShaderCompiler.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "ObolonFx.h"
#include "ObolonFace.h"
#include "ObolonGuard.h"
#include "ObolonGuide.h"
#include "ObolonMap.h"
#include "ObolonHome.h"
#include "ObolonInteract.h"
#include "NiagaraSystem.h"
#include "ObolonMotion.h"
#include "ObolonVan.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Tickable.h"
#include "UnrealClient.h"

namespace
{
struct FObolonArmsShots : public FTickableGameObject
{
    /** Do выполняется в начале шага, снимок — через Wait секунд. bOwn — своя камера игрока и интерфейс, иначе Eye и Look в осях героя от земли. */
    struct FShot { TFunction<void()> Do; float Wait; FString Name; FVector Eye, Look; bool bOwn = false; };
    TArray<FShot> Shots;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;
    TWeakObjectPtr<ACameraActor> Cam;
    TArray<TWeakObjectPtr<AActor>> Stand;
    TWeakObjectPtr<AObolonHorseCharacter> Horse;
    TWeakObjectPtr<AActor> Frame; // вместо героя: чьи оси и чьё место у камеры
    int32 At = 0;
    float Clock = 0;
    bool bReady = false, bDone = false, bBegun = false;
    FString Dir, Only;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonArmsShots, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonArmsShots")); return bOn && !bDone; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    void Key(const FKey& K, bool bDown) const { PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0)); }
    void Add(const FString& Name, const FVector& Eye, const FVector& Look, float Wait, TFunction<void()> Do = [] {}, bool bOwn = false) { Shots.Add({MoveTemp(Do), Wait, Name, Eye, Look, bOwn}); }
    bool Part(const TCHAR* Name) const { return Only.IsEmpty() || (TEXT("+") + Only + TEXT("+")).Contains(FString::Printf(TEXT("+%s+"), Name)); }

    static FObolonWeaponInstance Make(const TCHAR* Id, float Durability = 92, const TArray<FName>& Parts = {})
    {
        FObolonWeaponInstance I = FObolonWeaponInstance::Make(UObolonGearLibrary::Get()->FindWeapon(FName(Id)), Durability);
        I.InstalledAttachments = Parts;
        return I;
    }
    void Empty() const
    {
        UObolonArsenal* A = Me()->Arsenal;
        TArray<FGuid> All;
        for (const FObolonSlot& S : A->GetSlots()) All.Add(S.Item.InstanceID);
        FObolonWeaponInstance Out;
        for (const FGuid& Id : All) A->TakeInstance(Id, Out);
    }
    /** В руках только это. */
    void Hold(const TCHAR* Id, const TArray<FName>& Parts = {}, int32 Ammo = -1) const
    {
        Empty();
        UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(FName(Id));
        if (!W) { UE_LOG(LogTemp, Error, TEXT("ArmsShots: no %s"), Id); return; }
        if (W->WeaponCategory == EObolonWeaponCategory::Fists) Me()->Arsenal->EquipSpecial(nullptr);
        else if (W->IsThrown()) { AObolonPlayer::Get(Me())->Inventory->Add(FName(Id), 2); Me()->Arsenal->EquipSpecial(W); }
        else
        {
            FObolonWeaponInstance I = Make(Id, 92, Parts);
            if (Ammo >= 0) I.CurrentAmmo = Ammo;
            Me()->Arsenal->AddInstance(I, true);
            AObolonPlayer::Get(Me())->Inventory->AddRounds(W->AmmoType, 200, 200);
        }
    }
    void ReleaseSmoke() const { for (const FKey& K : {EKeys::X, EKeys::V, EKeys::RightMouseButton, EKeys::LeftMouseButton}) Key(K, false); }
    void Wear(const TArray<FName>& Ids, float Share = 1) const
    {
        TArray<FObolonGearItem> Items;
        for (const FName& Id : Ids) if (const UObolonArmor* A = UObolonGearLibrary::Get()->FindArmor(Id)) { FObolonGearItem G = FObolonGearItem::Make(A); G.Durability *= Share; Items.Add(G); }
        Me()->Equipment->SetItems(Items);
    }

    void Plan()
    {
        const FVector Front(210, 120, 165), Body(10, 0, 118), Side(40, 250, 140), Back(-235, 105, 165), LeftBack(-215, -130, 165);
        static const TCHAR* Guns[] = {TEXT("AK47"), TEXT("VulkanM"), TEXT("Saiga"), TEXT("SawedOff"), TEXT("Hopak"), TEXT("Kar98k"), TEXT("Makarov"), TEXT("Beretta"), TEXT("Revolver"), TEXT("C96")};
        static const TCHAR* Rest[] = {TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife"), TEXT("Fists"), TEXT("GrenadeFrag"), TEXT("ChargeRemote")};
        // Снимается оружие, а не сумка: места не считаются. Свою вместимость показывает часть Bag.
        Add(FString(), Front, Body, 2.5f, [this] { Wear({}); AObolonPlayer::Get(Me())->Inventory->bUnlimited = !Part(TEXT("Bag")); });
        if (Part(TEXT("Hold")))
            for (int32 I = 0; I < 16; ++I)
            {
                const TCHAR* Id = I < 10 ? Guns[I] : Rest[I - 10];
                Add(FString(TEXT("Hold_")) + Id, Front, Body, 1.6f, [this, Id] { Hold(Id); });
            }
        if (Part(TEXT("Aim")))
        {
            for (int32 I = 0; I < 10; ++I)
            {
                const TCHAR* Id = Guns[I];
                Add(FString(), Side, Body, 1.5f, [this, Id] { Hold(Id); Key(EKeys::RightMouseButton, true); });
                Add(FString(TEXT("Aim_")) + Id, Side, FVector(40, 0, 135), .2f);
                Add(FString(TEXT("AimF_")) + Id, FVector(215, -135, 160), FVector(35, 0, 135), .1f);
            }
            Add(FString(), Side, Body, .2f, [this] { Key(EKeys::RightMouseButton, false); });
        }
        if (Part(TEXT("Reload")))
        {
            Add(FString(), Side, Body, 1.f, [this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0], 180); }); // спиной к лошади: в неё герой стрелять не станет, а полный магазин не меняют
            for (int32 I = 0; I < 10; ++I)
            {
                const TCHAR* Id = Guns[I];
                const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(Id);
                const float T = W ? W->ReloadTime : 2;
                Add(FString(), Side, Body, 1.4f, [this, Id] { Hold(Id); });
                Add(FString(), Side, Body, .15f, [this] { Key(EKeys::LeftMouseButton, true); });
                Add(FString(), Side, Body, 1.2f, [this] { Key(EKeys::LeftMouseButton, false); });
                const FVector Eye(170, -110, 150), To(20, 0, 125);
                Add(FString::Printf(TEXT("Reload_%s_1"), Id), Eye, To, T * .3f, [this, Id]
                {
                    UObolonArsenal* A = Me()->Arsenal;
                    if (!A->Reload()) UE_LOG(LogTemp, Error, TEXT("ArmsShots: %s не перезаряжается: патронов %d, запас %d, спуск закрыт %d"), Id, A->GetAmmo(), A->GetReserve(), A->IsFireBarred());
                });
                Add(FString::Printf(TEXT("Reload_%s_2"), Id), Eye, To, T * .22f);
                Add(FString::Printf(TEXT("Reload_%s_3"), Id), Eye, To, T * .3f);
            }
            Add(FString(), Side, Body, 1.f, [this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0], 0); });
        }
        if (Part(TEXT("Body")))
        {
            struct FSet { const TCHAR* Name; TArray<FName> Gear; TArray<const TCHAR*> Arms; };
            const TArray<FSet> Sets = {
                {TEXT("Light"), {TEXT("VestLight"), TEXT("Mask"), TEXT("Gloves")}, {TEXT("AK47"), TEXT("Kar98k"), TEXT("Makarov"), TEXT("Beretta"), TEXT("ArmyKnife")}},
                {TEXT("Heavy"), {TEXT("VestHeavy"), TEXT("Helmet"), TEXT("KneePads"), TEXT("Gloves"), TEXT("Backpack")}, {TEXT("VulkanM"), TEXT("Saiga"), TEXT("Revolver"), TEXT("KitchenKnife")}},
                {TEXT("Home"), {TEXT("VestHomemade"), TEXT("Backpack")}, {TEXT("Hopak"), TEXT("SawedOff"), TEXT("C96"), TEXT("CardKnife")}},
                {TEXT("Jacket"), {TEXT("Jacket"), TEXT("Helmet"), TEXT("Mask")}, {TEXT("Saiga"), TEXT("VulkanM")}}};
            for (const FSet& S : Sets)
            {
                Add(FString::Printf(TEXT("Body_%s_front"), S.Name), Front, FVector(0, 0, 105), 2.f, [this, S]
                {
                    Empty();
                    Wear(S.Gear);
                    for (const TCHAR* Id : S.Arms) Me()->Arsenal->AddInstance(Make(Id, 92), false);
                    Me()->Arsenal->EquipSpecial(nullptr);
                });
                Add(FString::Printf(TEXT("Body_%s_back"), S.Name), Back, FVector(0, 0, 105), .2f);
                Add(FString::Printf(TEXT("Body_%s_left"), S.Name), LeftBack, FVector(0, 0, 105), .2f);
                Add(FString::Printf(TEXT("Body_%s_crouch"), S.Name), Back, FVector(0, 0, 75), .7f, [this] { Key(EKeys::LeftControl, true); });
                Add(FString(), Back, Body, .5f, [this] { Key(EKeys::LeftControl, false); });
            }
            Add(FString(), Back, Body, .1f, [this] { Wear({}); });
        }
        if (Part(TEXT("Rear")))
        {
            // Со спины — каждое сочетание брони и рюкзака, пары стволов по кругу; у каждого сочетания две пары, одна из них с обрезом.
            struct FTop { const TCHAR* Key; TArray<FName> Value; };
            struct FPack { const TCHAR* Key; FName Value; };
            const TArray<FTop> Tops = {{TEXT("Coat"), {}}, {TEXT("Light"), {TEXT("VestLight")}}, {TEXT("Home"), {TEXT("VestHomemade")}}, {TEXT("Heavy"), {TEXT("VestHeavy"), TEXT("Helmet")}}, {TEXT("Jacket"), {TEXT("Jacket")}}, {TEXT("Cape"), {TEXT("CapeHood")}}};
            const TArray<FPack> Packs = {{TEXT("none"), NAME_None}, {TEXT("small"), TEXT("BackpackSmall")}, {TEXT("big"), TEXT("Backpack")}};
            static const TCHAR* Pairs[][2] = {{TEXT("AK47"), TEXT("Kar98k")}, {TEXT("Hopak"), TEXT("VulkanM")}, {TEXT("Kar98k"), TEXT("Saiga")}, {TEXT("VulkanM"), TEXT("AK47")}, {TEXT("Saiga"), TEXT("Hopak")}};
            static const TCHAR* Others[] = {TEXT("Kar98k"), TEXT("AK47"), TEXT("Saiga"), TEXT("VulkanM"), TEXT("Hopak")};
            int32 N = 0;
            for (const FTop& T : Tops) for (const FPack& B : Packs)
            {
                for (int32 K = 0; K < 2; ++K)
                {
                    const TCHAR* First = K ? TEXT("SawedOff") : Pairs[N % 5][0];
                    const TCHAR* Second = K ? Others[N % 5] : Pairs[N % 5][1];
                    TArray<FName> Gear = T.Value;
                    if (!B.Value.IsNone()) Gear.Add(B.Value);
                    Add(FString::Printf(TEXT("Rear_%02d%d_%s_%s_%s+%s"), N, K, T.Key, B.Key, First, Second), K ? LeftBack : Back, FVector(0, 0, 105), 1.f, [this, Gear, First, Second]
                    {
                        Empty();
                        Wear(Gear);
                        for (const TCHAR* Id : {First, Second}) Me()->Arsenal->AddInstance(Make(Id, 92), false);
                        Me()->Arsenal->EquipSpecial(nullptr);
                    });
                }
                ++N;
            }
            // Сбоку и в седле: рюкзак, ствол рядом с ним, петля, чехол. Второй ствол уходит в чехол сам.
            struct FSide { const TCHAR* Name; TArray<FName> Gear; const TCHAR* Guns[2]; float Size; };
            static const TArray<FSide> Sides = {{TEXT("small"), {TEXT("BackpackSmall")}, {TEXT("VulkanM"), TEXT("Kar98k")}, .92f}, {TEXT("mid"), {TEXT("Backpack"), TEXT("VestLight")}, {TEXT("AK47"), TEXT("Hopak")}, 1}, {TEXT("big"), {TEXT("BackpackLarge")}, {TEXT("Hopak"), TEXT("Saiga")}, 1.08f}};
            for (const FSide& V : Sides)
            {
                Add(FString::Printf(TEXT("Rear_side_%s_left"), V.Name), FVector(-30, -190, 130), FVector(-10, 0, 110), 1.f, [this, V]
                {
                    Empty();
                    Wear(V.Gear);
                    for (const TCHAR* Id : V.Guns) Me()->Arsenal->AddInstance(Make(Id, 92), false);
                    Me()->Arsenal->EquipSpecial(nullptr);
                });
                Add(FString::Printf(TEXT("Rear_side_%s_right"), V.Name), FVector(-30, 190, 130), FVector(-10, 0, 110), .2f);
                Add(FString::Printf(TEXT("Rear_side_%s_hand"), V.Name), LeftBack, FVector(0, 0, 105), 1.6f, [this] { Me()->Arsenal->EquipInstance(FGuid(Me()->Arsenal->GetSlots()[0].Item.InstanceID)); });
                Add(FString(), Back, Body, 1.4f, [this] { Me()->Arsenal->EquipSpecial(nullptr); });
                Add(FString(), Back, Body, 1.3f, [this, V]
                {
                    FObolonCellObject O;
                    O.Params.Add(TEXT("Size"), FString::SanitizeFloat(V.Size));
                    const FTransform At(Me()->GetActorRotation(), Me()->GetActorLocation() + Me()->GetActorRightVector() * 130 + FVector(0, 0, 10));
                    AObolonHorseCharacter* H = GetTickableGameObjectWorld()->SpawnActorDeferred<AObolonHorseCharacter>(AObolonHorseCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                    H->Setup(O);
                    H->FinishSpawning(At);
                    Horse = H;
                    Me()->Mount->TryMount(H);
                });
                for (int32 K = 0; K < 4; ++K) Add(FString::Printf(TEXT("Rear_seat_%s_stow%d"), V.Name, K + 1), FVector(-170, 270, 120), FVector(0, 10, 20), .42f);
                Add(FString::Printf(TEXT("Rear_seat_%s_back"), V.Name), FVector(-330, 60, 130), FVector(0, 0, 20), 1.2f);
                Add(FString::Printf(TEXT("Rear_seat_%s_right"), V.Name), FVector(-20, 340, 60), FVector(0, 0, 5), .2f);
                Add(FString::Printf(TEXT("Rear_seat_%s_left"), V.Name), FVector(-60, -340, 80), FVector(-10, 0, 10), .2f);
                Add(FString(), Back, Body, 2.f, [this] { Me()->Mount->TryDismount(); });
                Add(FString(), Back, Body, .5f, [this] { if (Horse.IsValid()) Horse->Destroy(); });
            }
            Add(FString(), Back, Body, .1f, [this] { Wear({}); });
        }
        if (Part(TEXT("Blow")))
        {
            struct FBlow { const TCHAR* Id; bool bHeavy; };
            for (const FBlow& B : {FBlow{TEXT("ArmyKnife"), false}, FBlow{TEXT("KitchenKnife"), true}, FBlow{TEXT("CardKnife"), false}, FBlow{TEXT("Fists"), false}, FBlow{TEXT("Fists"), true}})
            {
                const FString N = FString::Printf(TEXT("Blow_%s%s"), B.Id, B.bHeavy ? TEXT("_heavy") : TEXT(""));
                const UObolonWeapon* W = UObolonGearLibrary::Get()->FindWeapon(B.Id);
                const float T = W ? (B.bHeavy ? W->Melee.HeavyTime : W->Melee.LightTime) : .5f;
                Add(FString(), Side, Body, 1.2f, [this, B] { Hold(B.Id); });
                Add(N + TEXT("_1"), Side, Body, T * .28f, [this, B] { Me()->Melee->Strike(B.bHeavy); });
                Add(N + TEXT("_2"), Side, Body, T * .16f);
                Add(N + TEXT("_3"), Side, Body, T * .2f);
                Add(FString(), Side, Body, 1.f);
                Add(N + TEXT("_block"), Front, Body, .4f, [this] { Me()->Melee->SetBlock(true); });
                Add(FString(), Side, Body, .3f, [this] { Me()->Melee->SetBlock(false); });
            }
            // Удар прикладом: им дерётся охрана, поза у всех одна.
            for (const TCHAR* Id : {TEXT("AK47"), TEXT("Saiga")}) for (const bool bFront : {false, true})
            {
                const FString N = FString::Printf(TEXT("Blow_Butt_%s%s"), Id, bFront ? TEXT("_f") : TEXT(""));
                const FVector From = bFront ? Front : Side;
                const float T = Me()->Melee->ButtTime;
                Add(FString(), From, Body, 1.2f, [this, Id] { Hold(Id); });
                Add(N + TEXT("_1"), From, Body, T * .28f, [this] { Me()->Melee->Butt(); });
                Add(N + TEXT("_2"), From, Body, T * .17f);
                Add(N + TEXT("_3"), From, Body, T * .17f);
            }
            Add(FString(), Front, Body, 1.2f, [this] { Hold(TEXT("GrenadeSmoke")); });
            Add(TEXT("Blow_Throw_1"), Side, Body, .5f, [this] { Me()->Throwing->Press(); });
            Add(TEXT("Blow_Throw_2"), Side, Body, .2f, [this] { Me()->Throwing->Release(); });
            Add(TEXT("Blow_Throw_3"), Side, Body, .2f);
            Add(FString(), Front, Body, 4.f);
            Add(TEXT("Blow_Bandage"), Front, Body, 1.f, [this] { AObolonPlayer::Get(Me())->Inventory->Add(TEXT("Bandage"), 2); Me()->Effects->Add(ObolonEffect::Bleeding); Me()->Medicine->Use(TEXT("Bandage")); });
            Add(FString(), Front, Body, 2.f);
        }
        if (Part(TEXT("Wear")))
        {
            Add(TEXT("Wear_state"), FVector(-60, 0, 175), FVector(300, 0, 110), 1.2f, [this]
            {
                Me()->SetActorHiddenInGame(true);
                Empty();
                static const float D[] = {100, 65, 38, 12};
                static const TCHAR* Row[] = {TEXT("AK47"), TEXT("Kar98k"), TEXT("Makarov"), TEXT("KitchenKnife")};
                for (int32 I = 0; I < 4; ++I) for (int32 J = 0; J < 4; ++J) Hang(Make(Row[I], D[J]), FVector(190, -105 + J * 78, 170 - I * 34));
            });
            Add(TEXT("Wear_near1"), FVector(105, -98, 162), FVector(190, -98, 162), .3f);
            Add(TEXT("Wear_near4"), FVector(105, 136, 162), FVector(190, 136, 162), .3f);
            Add(TEXT("Wear_parts"), FVector(-20, 0, 160), FVector(300, 0, 115), 1.f, [this]
            {
                Clear();
                const TArray<FObolonWeaponInstance> All = {
                    Make(TEXT("AK47"), 90, {TEXT("Collimator"), TEXT("SilencerRifle"), TEXT("GripVertical"), TEXT("Flashlight"), TEXT("StockLight")}), Make(TEXT("AK47"), 60, {TEXT("PaintTeal"), TEXT("Optic"), TEXT("MagExtended"), TEXT("Brake")}),
                    Make(TEXT("VulkanM"), 90, {TEXT("Optic"), TEXT("SilencerRifle"), TEXT("GripAngled"), TEXT("Laser"), TEXT("PaintSand")}), Make(TEXT("VulkanM"), 40, {TEXT("Collimator"), TEXT("BarrelLong"), TEXT("Brake"), TEXT("MagExtended")}),
                    Make(TEXT("Saiga"), 85, {TEXT("Collimator"), TEXT("MagExtended"), TEXT("LookStickers"), TEXT("GripVertical")}), Make(TEXT("Hopak"), 80, {TEXT("Optic"), TEXT("LookCloth"), TEXT("Laser"), TEXT("StockLight")}),
                    Make(TEXT("Beretta"), 85, {TEXT("Collimator"), TEXT("SilencerPistol"), TEXT("Flashlight"), TEXT("MagExtended")}), Make(TEXT("Makarov"), 70, {TEXT("SilencerPistol"), TEXT("Laser"), TEXT("PaintRust")}), Make(TEXT("Kar98k"), 75, {TEXT("Optic"), TEXT("BarrelLong"), TEXT("LookTape")})};
                for (int32 I = 0; I < All.Num(); ++I) Hang(All[I], FVector(190, I < 6 ? -105 + (I % 2) * 125 : -110 + (I - 6) * 78, I < 6 ? 175 - I / 2 * 34 : 66));
            });
            // Пистолеты вблизи, голые и с модификациями: одна серия, а не четыре разных.
            Add(TEXT("Wear_pistols"), FVector(48, 0, 160), FVector(190, 0, 160), 1.f, [this]
            {
                Clear();
                static const TCHAR* Row[] = {TEXT("Makarov"), TEXT("Beretta"), TEXT("Revolver"), TEXT("C96")};
                const TArray<FName> Parts[] = {{TEXT("SilencerPistol"), TEXT("Laser")}, {TEXT("Collimator"), TEXT("Flashlight"), TEXT("MagExtended")}, {TEXT("Flashlight"), TEXT("LookTape")}, {TEXT("Laser"), TEXT("LookCloth")}};
                for (int32 J = 0; J < 4; ++J) for (int32 I = 0; I < 2; ++I) Hang(Make(Row[J], 95, I ? Parts[J] : TArray<FName>()), FVector(190, -71 + J * 42, 178 - I * 34));
            });
            Add(FString(), Front, Body, .2f, [this] { Clear(); Me()->SetActorHiddenInGame(false); });
        }
        if (Part(TEXT("Screen")))
        {
            Add(TEXT("Screen_1hud"), Front, Body, 2.f, [this]
            {
                Empty();
                Wear({TEXT("VestLight"), TEXT("Helmet")}, .55f);
                UObolonArsenal* A = Me()->Arsenal;
                for (const TCHAR* Id : {TEXT("AK47"), TEXT("Saiga"), TEXT("Makarov"), TEXT("Beretta"), TEXT("Revolver"), TEXT("C96"), TEXT("Hopak"), TEXT("ArmyKnife"), TEXT("CardKnife")})
                    A->AddInstance(Make(Id, 70, FString(Id) == TEXT("Beretta") ? TArray<FName>{TEXT("SilencerPistol"), TEXT("Laser")} : TArray<FName>()), false);
                A->AddInstance(Make(TEXT("AK47"), 30, {TEXT("Collimator"), TEXT("PaintTeal")}), true);
                UObolonInventory* Bag = AObolonPlayer::Get(Me())->Inventory;
                for (const TCHAR* Id : {TEXT("GrenadeFrag"), TEXT("GrenadeSmoke"), TEXT("ChargeRemote"), TEXT("Bandage")}) Bag->Add(Id, 2);
                { FObolonStatsState St = Me()->Stats->GetState(); St.Health = 24; Me()->Stats->SetState(St); }
                Me()->Effects->Add(ObolonEffect::Bleeding);
            }, true);
            Add(TEXT("Screen_2aim"), Front, Body, .6f, [this] { Key(EKeys::RightMouseButton, true); }, true);
            Add(FString(), Front, Body, .4f, [this] { Key(EKeys::RightMouseButton, false); }, true);
            Add(TEXT("Screen_3wheel"), Front, Body, .35f, [this] { Me()->Wheel->Open(); Me()->Wheel->SetSector(1); }, true);
            Add(TEXT("Screen_4pistol"), Front, Body, .12f, [this] { Me()->Wheel->SetSector(0); }, true);
            Add(TEXT("Screen_5knife"), Front, Body, .12f, [this] { Me()->Wheel->SetSector(6); }, true);
            Add(FString(), Front, Body, .5f, [this] { Me()->Wheel->Close(true); }, true);
            // Удар слева сзади, поиск, присед, пустеющий магазин.
            Add(TEXT("Screen_6hurt"), Front, Body, .25f, [this]
            {
                Me()->Arsenal->EquipPlace(EObolonWeaponPlace::Secondary);
                { FObolonStatsState St = Me()->Stats->GetState(); St.Health = 90; Me()->Stats->SetState(St); }
                Me()->Crouch();
                for (const float Side : {-140.f, 35.f})
                {
                    FObolonStrike Hit;
                    Hit.Damage = 14;
                    Hit.Kind = EObolonDamageKind::Bullet;
                    Hit.Zone = EObolonHitZone::Chest;
                    Hit.Direction = -FRotator(0, Me()->GetViewRotation().Yaw + Side, 0).Vector();
                    ObolonCombat::Deliver(Me(), Hit, nullptr);
                }
                Me()->Arsenal->MarkHit(true, false);
                if (auto* Stealth = Me()->GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) Stealth->Report(Me(), 62, EObolonAlert::Searching);
            }, true);
            Add(FString(), Front, Body, 1.3f, [this]
            {
                if (auto* Stealth = Me()->GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) Stealth->Forget(Me());
                Me()->UnCrouch();
                FObolonWeaponInstance Long = Make(TEXT("Kar98k"), 88, {TEXT("Optic")});
                Long.CurrentAmmo = 2;
                Me()->Arsenal->AddInstance(Long, true);
                AObolonPlayer::Get(Me())->Inventory->AddRounds(TEXT("AmmoHeavy"), 40, 40);
            }, true);
            Add(TEXT("Screen_7reload"), Front, Body, 1.1f, [this] { Me()->Arsenal->Reload(); }, true);
            Add(FString(), Front, Body, 2.5f, [] {}, true);
            Add(TEXT("Screen_8scope"), Front, Body, 1.8f, [this] { Key(EKeys::RightMouseButton, true); }, true);
            Add(FString(), Front, Body, .4f, [this] { Key(EKeys::RightMouseButton, false); }, true);
            Add(TEXT("Screen_9heal"), Front, Body, .9f, [this] { Me()->Effects->Add(ObolonEffect::Bleeding); Me()->Medicine->Use(TEXT("Bandage")); }, true);
            Add(FString(), Front, Body, 2.4f, [] {}, true);
            Add(TEXT("ScreenB_bag"), Front, Body, .8f, [this]
            {
                auto* P = AObolonPlayer::Get(Me());
                for (const TCHAR* Id : {TEXT("VestHeavy"), TEXT("Mask")}) P->Inventory->AddGear(FObolonGearItem::Make(UObolonGearLibrary::Get()->FindArmor(Id)));
                P->ToggleInventory();
            }, true);
            Add(FString(), Front, Body, .3f, [this] { AObolonPlayer::Get(Me())->ClosePanel(); }, true);
        }
        if (Part(TEXT("Map")))
        {
            // Обе карты с путём до рынка: миникарта, большая карта целиком, вблизи и список мест.
            auto Big = [this](float Zoom) { return [this, Zoom] { if (auto* Hud = Cast<AObolonHUD>(PC->GetHUD())) { if (!Hud->IsBigMapOpen()) Hud->SetBigMap(true); Hud->GetMapUse().Zoom = Zoom; } }; };
            Add(FString(), Front, Body, 5.f, [this] { Empty(); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 40); }, true);
            Add(TEXT("Map_1mini"), Front, Body, 2.f, [this] { if (auto* G = UObolonGuide::Get(this->Me())) if (const FObolonPlace* P = G->FindPlace(TEXT("Market"))) G->SetGoal(P->At, P->Id); }, true);
            Add(TEXT("Map_2big"), Front, Body, .6f, Big(2.2f), true);
            Add(TEXT("Map_3near"), Front, Body, .4f, Big(6), true);
            Add(TEXT("Map_4whole"), Front, Body, .4f, Big(1), true);
            Add(FString(), Front, Body, .3f, [this] { if (auto* Hud = Cast<AObolonHUD>(PC->GetHUD())) Hud->SetBigMap(false); if (auto* G = UObolonGuide::Get(this->Me())) G->ClearGoal(); }, true);
        }
        if (Part(TEXT("Bag")))
        {
            // Рюкзаки и разгрузка на герое, окно снаряжения с ячейками.
            for (const TCHAR* Id : {TEXT("BackpackSmall"), TEXT("Backpack"), TEXT("BackpackLarge")})
            {
                Add(FString(TEXT("Bag_")) + Id, Back, Body, .8f, [this, Id] { Wear({Id, TEXT("Rig")}); });
                Add(FString(TEXT("BagS_")) + Id, Side, Body, .1f);
            }
            Add(TEXT("Bag_Rig"), Front, Body, .3f);
            Add(TEXT("Bag_RigVest"), Front, Body, .6f, [this] { Wear({TEXT("VestLight"), TEXT("Rig"), TEXT("BackpackSmall")}); });
            Add(TEXT("BagWindow_1"), Front, Body, 1.5f, [this]
            {
                Wear({TEXT("Jacket"), TEXT("BackpackLarge"), TEXT("Rig")});
                UObolonInventory* Bag = AObolonPlayer::Get(Me())->Inventory;
                Bag->Clear();
                Bag->AddWeapon(Make(TEXT("AK47"), 92));
                Bag->AddWeapon(Make(TEXT("Beretta"), 85));
                Bag->AddWeapon(Make(TEXT("ArmyKnife"), 100));
                Bag->AddWeapon(Make(TEXT("Makarov"), 60));
                Bag->AddWeapon(Make(TEXT("C96"), 60));
                Bag->AddRounds(TEXT("AmmoRifle"), 75);
                Bag->AddRounds(TEXT("AmmoPistol"), 24);
                for (const auto& P : {TPair<const TCHAR*, int32>(TEXT("Water"), 2), {TEXT("Canned"), 3}, {TEXT("Medkit"), 1}, {TEXT("Bandage"), 4}, {TEXT("Painkiller"), 3}, {TEXT("GrenadeFrag"), 2}, {TEXT("Coupon"), 140}, {TEXT("KeyMarket"), 1}}) Bag->Add(P.Key, P.Value);
                AObolonPlayer::Get(Me())->ToggleInventory();
            }, true);
            Add(TEXT("BagWindow_2"), Front, Body, .5f, [this] { Key(EKeys::Right, true); }, true);
            Add(FString(), Front, Body, .3f, [this] { Key(EKeys::Right, false); AObolonPlayer::Get(Me())->ClosePanel(); }, true);
        }
        if (Part(TEXT("Smoke")))
        {
            // Курение: закуривает, держит, затягивается, бросает — с пустыми руками, с автоматом и с пистолетом.
            const FVector Close(118, 62, 162), Face(8, 4, 148), Prof(35, -135, 155), Low(30, 0, 125);
            auto Lit = [this](float Burnt) { Me()->Smoking->Restore(TEXT("CigKashtan"), Burnt); };
            auto Tidy = [this] { ReleaseSmoke(); };
            Add(FString(), Close, Face, 1.5f, [this]
            {
                Empty();
                Wear({TEXT("Jacket"), TEXT("BackpackSmall")});
                UObolonInventory* Bag = AObolonPlayer::Get(Me())->Inventory;
                for (const TCHAR* Id : {TEXT("CigObrii"), TEXT("CigKashtan"), TEXT("CigTuman")}) Bag->Add(Id, 12);
                Bag->Add(TEXT("Lighter"), 1);
                City->PlaceOnFoot(Me(), City->GetPlaces()[0], 180);
            });
            Add(TEXT("Smoke_a0"), Close, Face, .45f, [this] { Me()->Smoking->LightUp(TEXT("CigKashtan")); });
            for (int32 I = 1; I < 7; ++I) Add(FString::Printf(TEXT("Smoke_a%d"), I), Close, Face, I == 3 ? .3f : .42f);
            Add(TEXT("Smoke_b1hand"), Close, Face, 1.2f);
            Add(TEXT("Smoke_b2front"), FVector(210, 60, 150), Body, .1f);
            Add(TEXT("Smoke_b3side"), FVector(40, 170, 150), Low, .1f);
            Add(FString(), Close, Face, .45f, [this] { Key(EKeys::X, true); });
            Add(TEXT("Smoke_c1puff"), Close, Face, .8f);
            Add(TEXT("Smoke_c2puff"), FVector(60, 120, 158), Face, .1f);
            Add(TEXT("Smoke_c3breath"), Close, Face, .45f, [this] { Key(EKeys::X, false); });
            Add(TEXT("Smoke_c4breath"), FVector(60, 130, 158), FVector(25, 0, 150), .3f);
            for (const TCHAR* Id : {TEXT("AK47"), TEXT("Beretta")})
            {
                const FString N = Id;
                Add(FString(), Close, Face, 2.2f, [this, Id, Lit] { Hold(Id); Lit(.1f); });
                Add(TEXT("Smoke_d1") + N, Close, Face, .1f);
                Add(TEXT("Smoke_d2") + N, Front, Body, .1f);
                Add(FString(), Close, Face, .5f, [this] { Key(EKeys::RightMouseButton, true); Key(EKeys::X, true); });
                Add(TEXT("Smoke_d3") + N, FVector(105, 85, 160), Face, .6f);
                Add(FString(), Close, Face, .8f, [this, Tidy] { Tidy(); });
                Add(TEXT("Smoke_e1") + N, FVector(210, -90, 150), Low, .1f, [this] { Key(EKeys::V, true); });
                Add(TEXT("Smoke_e2") + N, FVector(210, -90, 150), Low, .1f, [this] { Key(EKeys::V, false); });
                Add(TEXT("Smoke_e3") + N, FVector(210, -90, 150), Low, .12f);
                Add(TEXT("Smoke_e4") + N, FVector(210, -90, 150), Low, .12f);
                Add(FString(), Close, Face, 1.f, [this, Lit] { Lit(.1f); });
                Add(TEXT("Smoke_f1") + N, FVector(210, -90, 150), Low, .8f, [this] { Key(EKeys::V, true); });
                Add(FString(), Close, Face, .8f, [this] { Key(EKeys::V, false); });
            }
            Add(FString(), Close, Face, 2.2f, [this, Lit] { Empty(); Lit(.1f); });
            Add(TEXT("Smoke_g0"), FVector(210, 90, 150), Low, .1f, [this] { Key(EKeys::V, true); });
            Add(TEXT("Smoke_g1"), FVector(210, 90, 150), Low, .1f, [this] { Key(EKeys::V, false); });
            Add(TEXT("Smoke_g2"), FVector(210, 90, 150), Low, .1f);
            Add(TEXT("Smoke_g3"), FVector(210, 90, 150), Low, .1f);
            Add(TEXT("Smoke_h1butt"), Close, Face, 1.f, [this]
            {
                // Окурок у ног, крупно.
                const FTransform T(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation());
                AObolonCigaretteProjectile::Launch(Me(), FTransform(T.TransformPosition(FVector(60, 45, -40))), FVector(0, 0, -30), .3f, true);
            });
            Add(TEXT("Smoke_h2butt"), FVector(88, 72, 22), FVector(60, 45, 4), 1.4f);
        }
        if (Part(TEXT("Pinch")))
        {
            // Кисти крупно: пачка, зажигалка, сигарета между пальцев.
            const FVector Eye(92, 20, 128), Mid(20, 6, 112), Up(80, 34, 156), Lips(12, 2, 152);
            Add(FString(), Eye, Mid, 1.5f, [this]
            {
                Empty();
                Wear({});
                UObolonInventory* Bag = AObolonPlayer::Get(Me())->Inventory;
                Bag->Add(TEXT("CigKashtan"), 12);
                Bag->Add(TEXT("Lighter"), 1);
                City->PlaceOnFoot(Me(), City->GetPlaces()[0], 180);
            });
            Add(TEXT("Pinch_a0pack"), Eye, Mid, .42f, [this] { Me()->Smoking->LightUp(TEXT("CigKashtan")); });
            Add(TEXT("Pinch_a1pull"), Eye, Mid, .25f);
            Add(TEXT("Pinch_a2lips"), Up, Lips, .4f);
            Add(TEXT("Pinch_a3fire"), Up, Lips, .6f);
            Add(TEXT("Pinch_a4fire"), FVector(70, -70, 150), FVector(16, 0, 146), .2f);
            Add(TEXT("Pinch_b1hold"), Eye, Mid, 3.f);
            Add(TEXT("Pinch_b2hold"), FVector(45, 85, 128), FVector(26, 16, 110), .1f);
            Add(TEXT("Pinch_b3hold"), FVector(24, 40, 150), FVector(27, 17, 106), .1f);
            Add(FString(), Up, Lips, .4f, [this] { Key(EKeys::X, true); });
            Add(TEXT("Pinch_c1puff"), Up, Lips, .6f);
            Add(TEXT("Pinch_c2puff"), FVector(30, 90, 152), Lips, .1f);
            Add(FString(), Up, Lips, 1.6f, [this] { Key(EKeys::X, false); });
            Add(TEXT("Pinch_d1ready"), FVector(110, 60, 150), FVector(20, 15, 140), .7f, [this] { Key(EKeys::V, true); });
            Add(FString(), Up, Lips, .5f, [this] { Key(EKeys::V, false); });
        }
        if (Part(TEXT("Ring")))
        {
            // Интерфейс: сигареты в нижней ячейке, значок с остатком, прицеливание броска.
            Add(FString(), Front, Body, 1.5f, [this]
            {
                Hold(TEXT("AK47"));
                Me()->Arsenal->AddInstance(Make(TEXT("Beretta"), 80), false);
                UObolonInventory* Bag = AObolonPlayer::Get(Me())->Inventory;
                for (const TCHAR* Id : {TEXT("CigObrii"), TEXT("CigKashtan"), TEXT("CigTuman")}) Bag->Add(Id, 12);
                Bag->Add(TEXT("Lighter"), 1);
            }, true);
            Add(FString(), Front, Body, .4f, [this] { Key(EKeys::Tab, true); }, true);
            Add(TEXT("Ring_1cigs"), Front, Body, .4f, [this] { Me()->Wheel->SetSector(UObolonWeaponWheelComponent::SmokeSector); }, true);
            Add(FString(), Front, Body, .4f, [this] { Me()->Wheel->SetSector(1); Key(EKeys::Tab, false); }, true);
            Add(TEXT("Ring_2mark"), Front, Body, 1.5f, [this] { Me()->Smoking->Restore(TEXT("CigKashtan"), .35f); }, true);
            Add(TEXT("Ring_3aim"), Front, Body, 1.f, [this] { Me()->GetController()->SetControlRotation(FRotator(-8, Me()->GetActorRotation().Yaw, 0)); Key(EKeys::V, true); }, true);
            Add(FString(), Front, Body, .5f, [this] { Key(EKeys::V, false); }, true);
            Add(FString(), Front, Body, 1.8f, [this] { Empty(); Me()->Smoking->Restore(TEXT("CigKashtan"), .1f); }, true);
            Add(TEXT("Ring_4hand"), Front, Body, .4f, [this] { Key(EKeys::X, true); }, true);
            Add(FString(), Front, Body, 1.f, [this] { Key(EKeys::X, false); }, true);
            Add(TEXT("Ring_5aim"), Front, Body, 1.f, [this] { Key(EKeys::V, true); }, true);
            Add(FString(), Front, Body, .5f, [this] { Key(EKeys::V, false); }, true);
            Add(FString(), Front, Body, .4f, [this] { Me()->Smoking->Restore(TEXT("CigKashtan"), .1f); Key(EKeys::Tab, true); }, true);
            Add(TEXT("Ring_6out"), Front, Body, .4f, [this] { Me()->Wheel->SetSector(UObolonWeaponWheelComponent::SmokeSector); }, true);
            Add(FString(), Front, Body, .4f, [this] { Me()->Wheel->SetSector(1); Key(EKeys::Tab, false); }, true);
        }
        if (Part(TEXT("Card")))
        {
            // Панель на ПКМ у лошади, ласка и корм.
            Add(FString(), Front, Body, 2.f, [this]
            {
                Empty();
                AObolonPlayer::Get(Me())->Inventory->Add(TEXT("Apple"), 2);
                const FTransform At(FRotator(0, Me()->GetActorRotation().Yaw + 90, 0), Me()->GetActorLocation() + Me()->GetActorForwardVector() * 150 + FVector(0, 0, 10));
                AObolonHorseCharacter* H = GetTickableGameObjectWorld()->SpawnActorDeferred<AObolonHorseCharacter>(AObolonHorseCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                H->Setup(FObolonCellObject());
                H->FinishSpawning(At);
                Horse = H;
            }, true);
            Add(TEXT("Card_1panel"), Front, Body, 1.4f, [this] { Key(EKeys::RightMouseButton, true); }, true);
            Add(FString(), Front, Body, .4f, [this] { Key(EKeys::RightMouseButton, false); }, true);
            for (const TCHAR* Id : {TEXT("Pat"), TEXT("Feed")})
            {
                Add(FString(), Front, Body, .1f, [this, Id] { if (auto* H = Cast<AObolonHorseCharacter>(Horse.Get())) H->PickAction(Me(), Id); });
                for (int32 K = 1; K <= 3; ++K) Add(FString::Printf(TEXT("Card_%s_%d"), Id, K), FVector(-60, 260, 160), FVector(70, 0, 120), 1.3f);
                Add(FString(), Front, Body, 3.f);
            }
            // Рука на шее крупно: сбоку и из-за плеча.
            Add(FString(), Front, Body, 1.9f, [this] { if (auto* H = Cast<AObolonHorseCharacter>(Horse.Get())) H->PickAction(Me(), TEXT("Pat")); });
            Add(TEXT("Card_Arm_1side"), FVector(0, 150, 165), FVector(30, 10, 138), .3f);
            Add(TEXT("Card_Arm_2back"), FVector(-80, 95, 200), FVector(35, 10, 140), .5f);
            Add(FString(), Front, Body, 3.f);
            Add(FString(), Front, Body, .3f, [this] { if (Horse.IsValid()) Horse->Destroy(); });
        }
        if (Part(TEXT("Back")))
        {
            // Стоит к лошади спиной и убирает автомат в чехол: сначала лицом. Потом так же достаёт. Камера стоит у лошади.
            Add(FString(), Front, Body, 2.f, [this]
            {
                Hold(TEXT("AK47"));
                const FTransform At(Me()->GetActorRotation(), Me()->GetActorLocation() - Me()->GetActorRightVector() * 125 + Me()->GetActorForwardVector() * 35 + FVector(0, 0, 10));
                AObolonHorseCharacter* H = GetTickableGameObjectWorld()->SpawnActorDeferred<AObolonHorseCharacter>(AObolonHorseCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                H->Setup(FObolonCellObject());
                H->FinishSpawning(At);
                Horse = Cast<AObolonHorseCharacter>(H);
                Frame = H;
            });
            const FVector Near(-215, 330, 75), Man(-35, 95, 15);
            for (const TCHAR* Way : {TEXT("put"), TEXT("take")})
            {
                Add(FString::Printf(TEXT("Back_%s_0"), Way), Near, Man, .6f, [this] { Me()->TurnBody(FMath::FindDeltaAngleDegrees(float(Me()->GetActorRotation().Yaw), float(Horse->GetActorRotation().Yaw) + 90)); });
                Add(FString::Printf(TEXT("Back_%s_1"), Way), Near, Man, .12f, [this] { Horse->GetCase()->UseBeside(Me()); });
                for (int32 K = 2; K < 10; ++K) Add(FString::Printf(TEXT("Back_%s_%d"), Way, K), Near, Man, K < 5 ? .12f : .2f);
                Add(FString(), Near, Man, 1.5f);
            }
            Add(FString(), Front, Body, .3f, [this] { Frame.Reset(); if (Horse.IsValid()) Horse->Destroy(); });
        }
        if (Part(TEXT("Drink")))
        {
            // Глотки, шаткая стойка, кадр на каждой стадии, утро на лавке.
            const FVector Close(118, 62, 162), Face(8, 4, 145), Prof(35, -150, 155), Wide(230, 130, 165);
            for (const TCHAR* Id : {TEXT("Beer"), TEXT("Ryvok"), TEXT("Water")})
            {
                Add(FString(), Close, Face, .1f, [this, Id] { Empty(); Wear({TEXT("Jacket")}); Me()->Drunk->Sleep(); if (FName(Id) == TEXT("Water")) Me()->Drunk->Drink(2); AObolonPlayer::Get(Me())->Inventory->Add(Id, 1); Me()->Medicine->Use(Id); });
                for (int32 K = 1; K <= 4; ++K)
                {
                    Add(FString::Printf(TEXT("Drink_%s_%d"), Id, K), Close, Face, .4f);
                    Add(FString::Printf(TEXT("Drink_%s_%ds"), Id, K), Prof, Face, .3f);
                }
                Add(FString(), Close, Face, 3.f);
            }
            for (const float Level : {0.f, 1.5f, 3.5f, 5.5f})
            {
                const int32 N = FMath::RoundToInt(Level);
                Add(FString::Printf(TEXT("Drink_view_%d"), N), Wide, Body, 4.f, [this, Level] { Hold(TEXT("AK47")); Me()->Drunk->Sleep(); if (Level > 0) Me()->Drunk->Drink(Level); }, true);
                Add(FString::Printf(TEXT("Drink_body_%d"), N), Wide, Body, .3f);
            }
            Add(FString(), Wide, Body, 1.5f, [this] { Me()->Drunk->Sleep(); Me()->Drunk->Drink(7); }, true);
            Add(TEXT("Drink_out_1"), Wide, Body, .6f, [] {}, true);
            for (int32 K = 2; K <= 9; ++K) Add(FString::Printf(TEXT("Drink_out_%d"), K), Wide, Body, 1.2f, [] {}, true);
        }
        if (Part(TEXT("Kiosk")))
        {
            // Ларёк и бабка: издали, у окошка, с оружием, без генератора.
            auto Use = [this](const TCHAR* Id) { if (AActor* A = UObolonWorldRegistrySubsystem::Get(Me())->GetCellObjectActor(Id)) IObolonUsable::Execute_OnUsed(A, Me()); };
            Add(FString(), Front, Body, 12.f, [this]
            {
                Empty();
                if (const auto* O = UObolonWorldRegistrySubsystem::Get(Me())->FindObject(TEXT("KSK.Vendor")))
                    City->PlaceAt(Me(), O->Transform.TransformPosition(FVector(190, 0, 30)), FRotator(0, O->Transform.Rotator().Yaw + 180, 0));
            }, true);
            Add(TEXT("Kiosk_1far"), FVector(-520, -330, 210), FVector(170, 0, 125), .5f);
            Add(TEXT("Kiosk_2left"), FVector(-60, -520, 190), FVector(260, 0, 125), .2f);
            Add(TEXT("Kiosk_3front"), FVector(-330, 40, 165), FVector(200, 0, 140), .2f);
            Add(TEXT("Kiosk_4granny"), FVector(80, 30, 160), FVector(200, 0, 148), .2f);
            Add(TEXT("Kiosk_5back"), FVector(760, 300, 230), FVector(300, 0, 110), .2f);
            Add(TEXT("Kiosk_6own"), Front, Body, .5f, [] {}, true);
            Add(TEXT("Kiosk_7gun"), FVector(-330, -160, 165), FVector(200, 0, 140), 2.5f, [this] { Hold(TEXT("AK47")); });
            Add(TEXT("Kiosk_8trade"), Front, Body, 2.5f, [this, Use] { Me()->Arsenal->EquipSpecial(nullptr); }, true);
            Add(TEXT("Kiosk_8window"), Front, Body, 2.f, [this, Use] { auto* Bag = AObolonPlayer::Get(Me())->Inventory.Get(); Bag->bUnlimited = false; Bag->Clear(); Bag->Add(TEXT("Coupon"), 60); Bag->Add(TEXT("BottleEmpty"), 2); Use(TEXT("KSK.Vendor")); }, true);
            Add(TEXT("Kiosk_9dark"), FVector(-520, -330, 210), FVector(170, 0, 125), 4.f, [this, Use] { AObolonPlayer::Get(Me())->ClosePanel(); Use(TEXT("KSK.Generator")); });
            Add(FString(), Front, Body, 3.f, [Use] { Use(TEXT("KSK.Generator")); });
        }
        if (Part(TEXT("Close")))
        {
            // Всё оружие с 35 см, как на осмотре: оба бока, сверху и сзади, открытое — с магазином в гнезде и без.
            static const TCHAR* All[] = {TEXT("Revolver"), TEXT("Makarov"), TEXT("Beretta"), TEXT("C96"), TEXT("AK47"), TEXT("VulkanM"), TEXT("Saiga"), TEXT("Hopak"), TEXT("Kar98k"), TEXT("SawedOff"), TEXT("ArmyKnife"), TEXT("KitchenKnife"), TEXT("CardKnife")};
            const FVector Mark(160, 0, 150);
            Add(FString(), Front, Body, 2.f, [this] { Empty(); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 20); Me()->SetActorHiddenInGame(true); });
            for (const TCHAR* Id : All)
            {
                const FString Name = Id;
                auto Turn = [this, Name, Mark](const FRotator& R, float Open) -> TFunction<void()>
                {
                    return [this, Name, Mark, R, Open]
                    {
                        Clear();
                        Hang(Make(*Name, 92), Mark);
                        AActor* A = Stand.Last().Get();
                        auto* D = A->FindComponentByClass<UObolonWeaponDisplayComponent>();
                        D->MoveAction(0, Open);
                        D->MoveMagazine(D->GetMagazineHome(Open));
                        if (Open > 0) D->ShowMagazine(D->GetWeapon()->GetAnim().Reload == EObolonReloadStyle::Cylinder || D->GetWeapon()->GetAnim().Reload == EObolonReloadStyle::Break, true);
                        // Середина оружия — против камеры: длинное видно по частям, от рукояти вперёд.
                        const FQuat Q = FRotator(0, Me()->GetActorRotation().Yaw, 0).Quaternion() * R.Quaternion();
                        const FVector Mid(FMath::Clamp(D->GetBox().GetCenter().X, -2., 9.), 0, D->GetBox().GetCenter().Z);
                        A->SetActorRotation(Q);
                        A->AddActorWorldOffset(-Q.RotateVector(Mid));
                    };
                };
                const FVector Eye = Mark - FVector(38, 0, 0);
                Add(TEXT("Close_") + Name + TEXT("_1left"), Eye, Mark, .25f, Turn(FRotator(0, -90, 0), 0));
                Add(TEXT("Close_") + Name + TEXT("_2right"), Eye, Mark, .25f, Turn(FRotator(0, 90, 0), 0));
                Add(TEXT("Close_") + Name + TEXT("_3top"), Eye, Mark, .25f, Turn(FRotator(-50, -12, 0), 0));
                Add(TEXT("Close_") + Name + TEXT("_4open"), Eye, Mark, .25f, Turn(FRotator(-30, -50, 25), 1));
            }
            Add(FString(), Front, Body, .2f, [this] { Clear(); Me()->SetActorHiddenInGame(false); });
        }
        if (Part(TEXT("Marks")))
        {
            // Следы: по щиту на покрытие, на каждом — все удары рядами: пистолет, автомат, винтовка; дробь, дробь в упор, рикошет автомата; нож, кулак, тяжёлый удар.
            Add(FString(), Front, Body, 2.f, [this] { Empty(); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 200); Me()->SetActorHiddenInGame(true); });
            for (const TCHAR* Mat : {TEXT("concrete"), TEXT("wall_panel"), TEXT("asphalt"), TEXT("metal"), TEXT("car_2"), TEXT("wood"), TEXT("glass"), TEXT("ground")})
            {
                const FString Name = Mat;
                Add(TEXT("Marks_") + Name, FVector(0, 0, 130), FVector(140, 0, 130), .5f, [this, Name]
                {
                    Clear();
                    const FTransform Base(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation() - FVector(0, 0, 88));
                    const FVector Ahead = Base.GetUnitAxis(EAxis::X), Right = Base.GetUnitAxis(EAxis::Y);
                    auto* A = GetTickableGameObjectWorld()->SpawnActor<AStaticMeshActor>(Base.TransformPosition(FVector(150, 0, 130)), Base.Rotator());
                    A->SetMobility(EComponentMobility::Movable);
                    A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
                    A->GetStaticMeshComponent()->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/District/Materials/MI_%s.MI_%s"), *Name, *Name)));
                    A->SetActorScale3D(FVector(.2, 2.6, 1.5));
                    Stand.Add(A);
                    using K = EObolonDamageKind;
                    using C = EObolonCase;
                    auto Hit = [&](double Y, double Z, FObolonBlow Blow)
                    {
                        FHitResult H;
                        FCollisionQueryParams Q(TEXT("ShotsMarks"), true);
                        Q.bReturnPhysicalMaterial = Q.bReturnFaceIndex = true;
                        const FVector To = Base.TransformPosition(FVector(150, Y, 130 + Z));
                        if (!GetTickableGameObjectWorld()->LineTraceSingleByChannel(H, To - Ahead * 60, To, ECC_Visibility, Q)) return;
                        if (Blow.Way.IsNearlyZero()) Blow.Way = Ahead;
                        AObolonFx::Get(Me())->Impact(H, Blow, false, false);
                    };
                    for (int32 I = 0; I < 2; ++I)
                    {
                        Hit(-86 + I * 13, 34, {K::Bullet, C::Pistol});
                        Hit(-36 + I * 22, 34, {K::Bullet, C::Auto});
                        Hit(30 + I * 34, 34, {K::Bullet, C::Rifle});
                        Hit(-86, -38 - I * 9, {K::Blade, C::Auto, false, true, (Right + FVector(0, 0, .5 - I) + Ahead).GetSafeNormal()});
                        Hit(20 + I * 40, 2 - I * 6, {K::Bullet, I ? C::Rifle : C::Auto, false, true, (Right * 4 + FVector(0, 0, -.6) + Ahead).GetSafeNormal()});
                    }
                    FRandomStream R(7);
                    for (int32 I = 0; I < 9; ++I) Hit(-80 + R.FRandRange(-13, 13), -2 + R.FRandRange(-13, 13), {K::Pellet, C::Shot});
                    Hit(-26, -2, {K::Pellet, C::Shot, false, true, Ahead, 120});
                    Hit(-26, -42, {K::Blunt});
                    Hit(28, -42, {K::Blunt, C::Auto, true});
                });
                Add(TEXT("Marks_") + Name + TEXT("_side"), FVector(95, 95, 150), FVector(140, 10, 128), .15f);
            }
            Add(FString(), Front, Body, .2f, [this] { Clear(); Me()->SetActorHiddenInGame(false); });
            // Как это видит игрок: очередь, дробь и нож по стене в паре метров.
            for (const TCHAR* Id : {TEXT("AK47"), TEXT("Saiga"), TEXT("Kar98k")})
            {
                Add(FString(), Front, Body, 1.6f, [this, Id]
                {
                    Clear();
                    Hold(Id);
                    const FTransform Base(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation() - FVector(0, 0, 88));
                    auto* A = GetTickableGameObjectWorld()->SpawnActor<AStaticMeshActor>(Base.TransformPosition(FVector(330, 0, 150)), Base.Rotator());
                    A->SetMobility(EComponentMobility::Movable);
                    A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
                    A->GetStaticMeshComponent()->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/District/Materials/MI_wall_panel.MI_wall_panel")));
                    A->SetActorScale3D(FVector(.3, 7, 3.4));
                    Stand.Add(A);
                });
                Add(FString(), Front, Body, .7f, [this] { Key(EKeys::LeftMouseButton, true); }, true);
                Add(FString(TEXT("Marks_zplayer_")) + Id, Front, Body, .5f, [this] { Key(EKeys::LeftMouseButton, false); }, true);
            }
            Add(FString(), Front, Body, .2f, [this] { Clear(); Empty(); });
        }
        if (Part(TEXT("Inspect")))
        {
            // Осмотр глазами героя, как его видит игрок, и один кадр со стороны. Патроны разные: видно, что показано заряженное на самом деле.
            struct FLooked { const TCHAR* Id; int32 Ammo; TArray<float> At; };
            const TArray<FLooked> All = {{TEXT("Revolver"), 4, {.15f, .5f, 1.5f, 2.2f, 3.05f, 4.4f}}, {TEXT("Makarov"), 3, {.3f, 1.1f, 1.9f, 2.7f, 3.5f, 4.6f}}, {TEXT("Beretta"), 0, {.3f, 1.1f, 1.9f, 2.7f, 3.5f, 4.6f}}, {TEXT("C96"), 3, {.5f, 1.1f, 2.f, 2.8f, 3.5f, 4.5f}},
                {TEXT("AK47"), 12, {.6f, 1.7f, 2.4f, 3.6f, 4.5f, 5.3f}}, {TEXT("VulkanM"), 1, {.6f, 1.4f, 2.7f, 3.7f, 4.5f, 5.3f}}, {TEXT("Saiga"), 3, {.6f, 1.7f, 2.4f, 3.6f, 4.5f, 5.3f}}, {TEXT("Hopak"), 1, {.6f, 1.7f, 2.4f, 3.6f, 4.5f, 5.3f}}, {TEXT("Kar98k"), 3, {.6f, 1.8f, 2.4f, 3.f, 3.9f, 5.f}},
                {TEXT("SawedOff"), 1, {.6f, 1.4f, 2.1f, 2.9f, 3.5f, 4.6f}}, {TEXT("ArmyKnife"), 0, {.5f, 1.5f, 2.5f, 3.2f, 4.2f, 4.6f}}, {TEXT("KitchenKnife"), 0, {.5f, 1.5f, 2.5f, 3.2f, 4.2f, 4.6f}}, {TEXT("CardKnife"), 0, {.5f, 1.5f, 2.5f, 3.2f, 4.2f, 4.6f}}, {TEXT("Fists"), 0, {.5f, 1.2f, 1.7f, 2.3f, 3.1f, 3.9f}}};
            Add(FString(), Front, Body, 2.5f, [this] { Wear({}); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 20); });
            for (const FLooked& Gun : All)
            {
                const FString Name = Gun.Id;
                Add(FString(), Front, Body, 1.7f, [this, Name, Ammo = Gun.Ammo] { Hold(*Name, {}, Ammo); });
                for (int32 K = 0; K < Gun.At.Num(); ++K)
                    Add(FString::Printf(TEXT("Inspect_%s_%d"), *Name, K), Front, Body, (Gun.At[K] - (K ? Gun.At[K - 1] : 0)) / UObolonInspectSettings::Get().Pace, K ? TFunction<void()>([] {}) : TFunction<void()>([this] { Me()->ObolonInspect(); }), true);
                Add(FString(), Front, Body, 2.4f, [] {}, true);
            }
        }
        if (Part(TEXT("Idle")))
        {
            // Действия в покое: лицо и руки в главных фазах, спереди и сбоку. Второе время — от начала движения.
            struct FPhase { const TCHAR* Move; TArray<float> At; };
            const TArray<FPhase> Phases = {{TEXT("Chin"), {1.2f, 2.1f, 2.9f, 4.4f}}, {TEXT("Warm"), {1.3f, 2.6f, 4.2f, 4.8f}}, {TEXT("Face"), {1.2f, 2.5f, 3.3f, 4.f}}, {TEXT("Pockets"), {.9f, 1.4f, 2.3f, 3.8f}},
                {TEXT("Dust"), {.55f, .9f, 1.95f, 2.4f}}, {TEXT("Hair"), {.6f, 1.f, 1.95f, 2.3f}}, {TEXT("Nape"), {.5f, 1.2f, 2.f, 2.6f}}, {TEXT("Knuckles"), {.8f, 1.35f, 2.6f, 3.6f}}, {TEXT("Nose"), {.5f, .9f, 1.3f, 1.7f}}};
            const FVector Near(150, 62, 158), NearTo(6, 0, 140), Beside(20, -165, 156), BesideTo(8, 0, 140), Low(165, 75, 130), LowTo(4, 0, 112), LowBeside(30, -185, 128), LowBesideTo(4, 0, 112);
            Add(FString(), Near, NearTo, 2.5f, [this] { Hold(TEXT("Fists")); Wear({}); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 20); });
            for (const FPhase& Phase : Phases)
            {
                const FString Name = Phase.Move;
                const bool bLow = Name == TEXT("Pockets");
                for (const bool bSide : {false, true})
                {
                    Add(FString(), Near, NearTo, 1.2f);
                    for (int32 K = 0; K < Phase.At.Num(); ++K)
                        Add(FString::Printf(TEXT("Idle_%s_%d%s"), *Name, K, bSide ? TEXT("side") : TEXT("front")), bSide ? bLow ? LowBeside : Beside : bLow ? Low : Near, bSide ? bLow ? LowBesideTo : BesideTo : bLow ? LowTo : NearTo,
                            Phase.At[K] - (K ? Phase.At[K - 1] : 0), K ? TFunction<void()>([] {}) : TFunction<void()>([this, Name] { Me()->ObolonFidget(Name); }));
                    Add(FString(), Near, NearTo, 2.2f);
                }
            }
        }
        if (Part(TEXT("Wind")))
        {
            // Плащ, волосы, грива: штиль, ветер с разных сторон, бег и остановка, прыжок, седло. Ветер дует почти вдоль X, его сторону задаёт поворот героя.
            auto Blow = [](float Power) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("obolon.Wind"))) V->Set(Power, ECVF_SetByConsole); };
            const FVector WSide(30, 330, 125), WFront(290, 130, 130), WBack(-290, 110, 130), Mid(0, 0, 92), Head(55, 75, 172), HeadTo(0, 0, 162);
            auto Face = [this](float Yaw) { Me()->bWindyShot = true; City->PlaceOnFoot(Me(), City->GetPlaces()[0], Yaw); };
            Add(TEXT("Wind_00calm_side"), WSide, Mid, 2.f, [this, Blow, Face] { Hold(TEXT("Fists")); Wear({}); Blow(0); Face(0); });
            Add(TEXT("Wind_00calm_back"), WBack, Mid, .1f);
            Add(TEXT("Wind_00calm_head"), Head, HeadTo, .1f);
            static const TCHAR* Ways[] = {TEXT("tail"), TEXT("right"), TEXT("head"), TEXT("left")};
            for (int32 I = 0; I < 4; ++I)
            {
                Add(FString::Printf(TEXT("Wind_1%d%s_side"), I, Ways[I]), WSide, Mid, 4.f, [Blow, Face, I] { Blow(1.8f); Face(20 + 90 * I); });
                Add(FString::Printf(TEXT("Wind_1%d%s_front"), I, Ways[I]), WFront, Mid, .1f);
                Add(FString::Printf(TEXT("Wind_1%d%s_back"), I, Ways[I]), WBack, Mid, .1f);
                Add(FString::Printf(TEXT("Wind_1%d%s_zhead"), I, Ways[I]), Head, HeadTo, .1f);
            }
            Add(TEXT("Wind_20gun_back"), WBack, Mid, 3.f, [this, Face] { Me()->Arsenal->AddInstance(Make(TEXT("Kar98k"), 92), false); Me()->Arsenal->EquipSpecial(nullptr); Face(20); });
            Add(TEXT("Wind_21cape_side"), WSide, Mid, 3.f, [this] { Empty(); Wear({TEXT("CapeHood")}); });
            Add(TEXT("Wind_22helmet_zhead"), Head, HeadTo, 3.f, [this] { Wear({TEXT("Helmet")}); });
            Add(FString(), WSide, Mid, 1.5f, [this, Blow, Face] { Wear({}); Blow(0); Face(0); });
            Add(TEXT("Wind_30start_side"), WSide, Mid, .35f, [this] { Key(EKeys::W, true); Key(EKeys::LeftShift, true); });
            Add(TEXT("Wind_31sprint_side"), WSide, Mid, 1.1f);
            Add(TEXT("Wind_31sprint_back"), WBack, Mid, .1f);
            Add(TEXT("Wind_31sprint_zhead"), Head, HeadTo, .1f);
            Add(TEXT("Wind_32stop1_side"), WSide, Mid, .3f, [this] { Key(EKeys::W, false); Key(EKeys::LeftShift, false); });
            for (int32 K = 2; K < 5; ++K) Add(FString::Printf(TEXT("Wind_32stop%d_side"), K), WSide, Mid, .2f);
            Add(FString(), WFront, Mid, 1.5f);
            Add(FString(), WFront, Mid, .4f, [this] { Key(EKeys::S, true); });
            for (int32 K = 0; K < 3; ++K) Add(FString::Printf(TEXT("Wind_33turn%d_front"), K), WFront, Mid, .1f, [this] { Key(EKeys::S, false); });
            Add(FString(), WSide, Mid, 1.5f);
            Add(FString(), WSide, Mid, .2f, [this] { Key(EKeys::SpaceBar, true); });
            for (int32 K = 0; K < 5; ++K) Add(FString::Printf(TEXT("Wind_34jump%d_side"), K), WSide, Mid, .17f, [this] { Key(EKeys::SpaceBar, false); });
            // Лошадь: стоит на ветру, потом галоп и остановка.
            const FVector HSide(20, 620, 110), HTo(20, 0, 60), HBack(-470, 260, 130), HNeck(190, 230, 170), HNeckTo(95, 0, 115);
            Add(TEXT("Wind_40horse_side"), HSide, HTo, 5.f, [this, Blow, Face]
            {
                Blow(1.8f);
                Face(110);
                const FTransform At(FRotator(0, 110, 0), Me()->GetActorLocation() + FVector(0, 0, 10));
                AObolonHorseCharacter* H = GetTickableGameObjectWorld()->SpawnActorDeferred<AObolonHorseCharacter>(AObolonHorseCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                H->Setup(FObolonCellObject());
                H->FinishSpawning(At);
                Horse = H;
                Frame = H;
                Me()->Mount->Restore(H);
            });
            Add(TEXT("Wind_40horse_back"), HBack, HTo, .1f);
            Add(TEXT("Wind_40horse_neck"), HNeck, HNeckTo, .1f);
            Add(FString(), HSide, HTo, .5f, [this, Blow] { Blow(0); Key(EKeys::W, true); });
            Add(FString(), HSide, HTo, .2f, [this] { Key(EKeys::LeftShift, true); });
            Add(FString(), HSide, HTo, .2f, [this] { Key(EKeys::LeftShift, false); });
            Add(TEXT("Wind_41gallop_side"), HSide, HTo, 2.2f, [this] { Key(EKeys::LeftShift, true); });
            Add(TEXT("Wind_41gallop_back"), HBack, HTo, .1f);
            Add(FString(), HSide, HTo, .6f, [this] { Key(EKeys::LeftShift, false); Key(EKeys::W, false); Key(EKeys::S, true); });
            for (int32 K = 0; K < 5; ++K) Add(FString::Printf(TEXT("Wind_42stop%d_side"), K), HSide, HTo, .22f);
            Add(FString(), Front, Body, .5f, [this, Blow] { Key(EKeys::S, false); Blow(-1); Me()->Mount->Abort(); Frame.Reset(); if (Horse.IsValid()) Horse->Destroy(); Me()->bWindyShot = false; City->PlaceOnFoot(Me(), City->GetPlaces()[0], 0); });
        }
        if (Part(TEXT("Seat")))
        {
            // Перила лоджии, лавка у подъезда, стена: герой пользуется ими сам.
            auto Go = [this](FVector Feet, float Yaw) { return [this, Feet, Yaw] { Empty(); City->PlaceAt(Me(), Feet, FRotator(0, Yaw, 0)); }; };
            auto Lit = [this] { Me()->Smoking->Restore(TEXT("CigKashtan"), .1f); };
            const auto& Home = UObolonHomeSettings::Get();
            // Сразу к краю и за дело: дорога до него проверяется в помещениях.
            auto Use = [this](bool bSeat)
            {
                return [this, bSeat]
                {
                    for (TActorIterator<AObolonRail> It(GetTickableGameObjectWorld()); It; ++It)
                    {
                        if (It->IsSeat() != bSeat) continue;
                        const FTransform Edge = It->GetEdge();
                        const FVector At = Edge.GetLocation() - Edge.GetUnitAxis(EAxis::X) * (It->GetStand() + (bSeat ? -10 : 8));
                        Me()->SetActorLocation(FVector(At.X, At.Y, Edge.GetLocation().Z + (bSeat ? 48 : -12)), false, nullptr, ETeleportType::TeleportPhysics);
                        IObolonUsable::Execute_OnUsed(*It, Me());
                        return;
                    }
                    UE_LOG(LogTemp, Error, TEXT("ArmsShots: no rail"));
                };
            };
            Add(FString(), Front, Body, 8.f, Go(Home.Feet, Home.Yaw));
            Add(FString(), Front, Body, 1.2f, Lit);
            Add(FString(), Front, Body, 2.4f, Use(false));
            Add(TEXT("Seat_1rail"), FVector(-150, 120, 165), FVector(10, 0, 110), .1f);
            Add(TEXT("Seat_2rail"), FVector(160, 90, 150), FVector(10, 0, 118), .1f);
            Add(TEXT("Seat_3own"), Front, Body, .3f, [] {}, true);
            Add(TEXT("Seat_3throw"), Front, Body, .9f, [this] { FRotator R = Me()->GetControlRotation(); R.Pitch = -14; Me()->GetController()->SetControlRotation(R); Key(EKeys::V, true); }, true);
            Add(FString(), Front, Body, .8f, [this] { Key(EKeys::V, false); });
            Add(FString(), Front, Body, 1.4f, [this] { Key(EKeys::S, true); });
            Add(FString(), Front, Body, 7.f, [this, Go] { Key(EKeys::S, false); Go(FVector(79140, -45106, 531), 180)(); });
            Add(FString(), Front, Body, 1.f, Lit);
            Add(FString(), Front, Body, 2.8f, Use(true));
            Add(TEXT("Seat_4bench"), FVector(190, 110, 120), FVector(0, 0, 75), .1f);
            Add(TEXT("Seat_5bench"), FVector(20, 210, 110), FVector(0, 0, 75), .9f, [this] { Key(EKeys::X, true); });
            Add(FString(), Front, Body, 1.4f, [this] { Key(EKeys::X, false); Key(EKeys::W, true); });
            Add(FString(), Front, Body, .5f, [this] { Key(EKeys::W, false); });
        }
        if (Part(TEXT("Room")))
        {
            // Оружейная на рынке: герой у стен с разных сторон, камера — в осях комнаты.
            auto Go = [this](float X, float Y, float Yaw) { return [this, X, Y, Yaw] { Empty(); City->PlaceAt(Me(), FVector(X * 100, Y * 100, 647), FRotator(0, Yaw, 0)); }; };
            Add(FString(), Front, Body, 6.f, Go(-52.3f, 45.2f, 0));
            Add(FString(), Front, Body, .3f, [this] { Me()->SetActorHiddenInGame(true); });
            Add(TEXT("Room_1west"), FVector(200, 20, 165), FVector(-300, 0, 120), .6f);
            Add(TEXT("Room_2east"), FVector(-200, -20, 165), FVector(300, 0, 120), .6f);
            Add(TEXT("Room_3north"), FVector(20, 230, 165), FVector(0, -360, 110), .6f);
            Add(TEXT("Room_4south"), FVector(-20, -230, 165), FVector(0, 380, 110), .6f);
            Add(TEXT("Room_5corner"), FVector(-270, 330, 210), FVector(200, -250, 90), .6f);
            Add(TEXT("Room_6corner"), FVector(260, -340, 210), FVector(-200, 250, 90), .6f);
            Add(FString(), Front, Body, .3f, [this] { Me()->SetActorHiddenInGame(false); });
            Add(TEXT("Room_7own"), Front, Body, 1.f, [] {}, true);
        }
        if (Part(TEXT("Fx")))
        {
            Add(FString(), Side, Body, 1.f, [this] { City->PlaceOnFoot(Me(), City->GetPlaces()[0], 180); }); // спиной к лошади: в неё герой стрелять не станет
            for (const TCHAR* Id : {TEXT("AK47"), TEXT("SawedOff"), TEXT("Beretta")})
            {
                Add(FString(), Side, Body, 1.8f, [this, Id] { Hold(Id); Key(EKeys::RightMouseButton, true); });
                Add(FString(TEXT("Fx_1shot_")) + Id, FVector(60, 300, 150), FVector(90, 0, 135), .02f, [this] { Key(EKeys::LeftMouseButton, true); });
                Add(FString(TEXT("Fx_2after_")) + Id, FVector(60, 300, 150), FVector(90, 0, 135), .1f, [this] { Key(EKeys::LeftMouseButton, false); });
            }
            Add(FString(), Side, Body, .3f, [this] { Key(EKeys::RightMouseButton, false); });
            Add(FString(), Front, Body, .5f, [] { for (const TCHAR* K : {TEXT("Concrete"), TEXT("Metal"), TEXT("Wood"), TEXT("Glass"), TEXT("Carpet")}) LoadObject<UPhysicalMaterial>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Audio/PM_%s.PM_%s"), K, K))->AddToRoot(); }); // чтение с диска не должно съесть кадр
            // Попадания в разные покрытия: ряд щитов перед камерой.
            Add(TEXT("Fx_3hits"), FVector(120, 0, 150), FVector(330, 0, 130), .07f, [this]
            {
                Me()->SetActorHiddenInGame(true);
                const FTransform Base(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation() - FVector(0, 0, 88));
                static const TCHAR* Kinds[] = {TEXT("Concrete"), TEXT("Metal"), TEXT("Wood"), TEXT("Glass"), TEXT("Carpet")};
                for (int32 I = 0; I < 5; ++I)
                {
                    FHitResult Hit;
                    Hit.ImpactPoint = Hit.Location = Base.TransformPosition(FVector(330, -110 + I * 55, 130));
                    Hit.ImpactNormal = Hit.Normal = -Base.GetUnitAxis(EAxis::X);
                    Hit.PhysMaterial = LoadObject<UPhysicalMaterial>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Audio/PM_%s.PM_%s"), Kinds[I], Kinds[I]));
                    for (int32 K = 0; K < 3; ++K) AObolonFx::Get(Me())->Impact(Hit, FObolonBlow{EObolonDamageKind::Bullet}, false, false);
                }
            });
            Add(FString(), Front, Body, 1.f, [this] { Me()->SetActorHiddenInGame(false); });
            Add(FString(), Front, Body, 3.5f, [this] { AObolonFx::Get(Me())->Blast(Me()->GetActorLocation() + Me()->GetActorForwardVector() * 1400 - FVector(0, 0, 85), 200); }); // собрать материал следа заранее
            Add(TEXT("Fx_4blast"), FVector(-300, 260, 220), FVector(600, 0, 90), .09f, [this] { AObolonFx::Get(Me())->Blast(Me()->GetActorLocation() + Me()->GetActorForwardVector() * 700 - FVector(0, 0, 85), 500); });
            Add(TEXT("Fx_5blast"), FVector(-300, 260, 220), FVector(600, 0, 90), .35f);
            Add(FString(), Front, Body, 3.f);
            Add(TEXT("Fx_6smoke"), FVector(-300, 260, 220), FVector(600, 0, 90), 3.f, [this] { AObolonFx::Get(Me())->Cloud(Me()->GetActorLocation() + Me()->GetActorForwardVector() * 700 - FVector(0, 0, 85), 420, 6); });
        }
        if (Part(TEXT("Guard")))
        {
            Add(FString(), Front, Body, 6.f, [this] { Hold(TEXT("AK47")); City->PlaceOnFoot(Me(), FVector2D(101, 24), 0); });
            for (int32 I = 0; I < 5; ++I)
                Add(FString::Printf(TEXT("Guard_%d"), I + 1), FVector(230, 130, 40), FVector(0, 0, 25), .5f, [this, I]
                {
                    int32 N = 0;
                    for (TActorIterator<AObolonGuard> It(GetTickableGameObjectWorld()); It; ++It) if (N++ == I) Frame = *It;
                });
            Add(FString(), Front, Body, .2f, [this] { Frame.Reset(); });
        }
        if (Part(TEXT("People")))
        {
            // Все типы людей в ряд: лица, вещи и силуэт. Группа из восьми — нет ли одинаковых, видна ли роль издалека.
            static const TCHAR* Roles[] = {TEXT("Guard"), TEXT("Sentry"), TEXT("Fighter"), TEXT("Stormer"), TEXT("Marksman"), TEXT("Marauder"), TEXT("Boss")};
            Add(FString(), Front, Body, 5.f, [this] { Empty(); City->PlaceOnFoot(Me(), FVector2D(116, 33), 90); Me()->SetActorHiddenInGame(true); });
            for (const TCHAR* R : Roles)
            {
                const FString N = FString::Printf(TEXT("People_%s"), R);
                Add(N + TEXT("_1front"), FVector(255, 90, 62), FVector(0, 0, 8), 1.6f, [this, R] { Clear(); Frame = Man(R, TEXT(""), FVector(0, 0, 88), 0); });
                Add(N + TEXT("_2back"), FVector(-235, 130, 62), FVector(0, 0, 8), .2f);
                Add(N + TEXT("_3face"), FVector(76, 26, 76), FVector(0, 0, 73), .2f);
            }
            static const TCHAR* Band[] = {TEXT("Sentry"), TEXT("Fighter"), TEXT("Marauder"), TEXT("Boss"), TEXT("Stormer"), TEXT("Marksman"), TEXT("Fighter"), TEXT("Sentry")};
            static const TCHAR* Looks[] = {TEXT("0 0"), TEXT("0 0"), TEXT("0 0"), TEXT("0 0"), TEXT("0 0"), TEXT("0 0"), TEXT("1 1"), TEXT("2 1")};
            Add(TEXT("People_group_near"), FVector(620, 0, 170), FVector(0, 0, 100), 1.6f, [this] { Clear(); Frame.Reset(); for (int32 I = 0; I < 8; ++I) Man(Band[I], Looks[I], FVector((I % 2) * -60, -315 + I * 90, 88), 0); });
            Add(TEXT("People_group_back"), FVector(-620, 0, 170), FVector(0, 0, 100), .3f);
            Add(TEXT("People_group_40m"), FVector(2300, 0, 190), FVector(0, 0, 100), .5f);
            Add(FString(), Front, Body, .2f, [this] { Clear(); Me()->SetActorHiddenInGame(false); });
        }
        if (Part(TEXT("Face")))
        {
            // Каждое состояние лица: герой и все люди вблизи, у героя — и с полутора метров.
            auto Set = [](AActor* A, EObolonMood Mood) { if (auto* F = A ? A->FindComponentByClass<UObolonFaceComponent>() : nullptr) F->Force(Mood); };
            Add(FString(), Front, Body, 5.f, [this] { Empty(); City->PlaceOnFoot(Me(), FVector2D(116, 33), 90); });
            for (int32 I = 0; I < int32(EObolonMood::Count); ++I)
            {
                const FString N = FString::Printf(TEXT("Face_a%02d%s"), I, *UObolonFaceComponent::NameOf(EObolonMood(I)).ToString());
                Add(N, FVector(62, 9, 162), FVector(6, 0, 161), I ? 1.1f : 2.f, [this, Set, I] { Set(Me(), EObolonMood(I)); });
            }
            Add(TEXT("Face_b1calm"), FVector(160, 20, 165), FVector(6, 0, 158), .8f, [this, Set] { Set(Me(), EObolonMood::Calm); });
            Add(TEXT("Face_b2pain"), FVector(160, 20, 165), FVector(6, 0, 158), .8f, [this, Set] { Set(Me(), EObolonMood::Pain); });
            Add(FString(), Front, Body, .2f, [this, Set] { Set(Me(), EObolonMood::Count); Me()->SetActorHiddenInGame(true); });
            // Пятеро лиц: покой, боль, тревога, гибель.
            static const TCHAR* Heads[][2] = {{TEXT("Sentry"), TEXT("0 0")}, {TEXT("Sentry"), TEXT("1 0")}, {TEXT("Sentry"), TEXT("2 0")}, {TEXT("Stormer"), TEXT("0 0")}, {TEXT("Boss"), TEXT("0 0")}};
            for (int32 H = 0; H < UE_ARRAY_COUNT(Heads); ++H)
            {
                Add(FString(), Front, Body, .3f, [this, H] { Clear(); Frame = Man(Heads[H][0], Heads[H][1], FVector(0, 0, 88), 0); });
                for (const EObolonMood Mood : {EObolonMood::Calm, EObolonMood::Pain, EObolonMood::Alert, EObolonMood::Hit})
                    Add(FString::Printf(TEXT("Face_c%d%s"), H, *UObolonFaceComponent::NameOf(Mood).ToString()), FVector(62, 9, 74), FVector(6, 0, 73), 1.1f, [this, Set, Mood] { Set(Frame.Get(), Mood); });
            }
            Add(FString(), Front, Body, .2f, [this] { Clear(); Frame.Reset(); Me()->SetActorHiddenInGame(false); });
        }
        Add(FString(), Front, Body, .3f);
    }

    /** Человек по описанию DA_NPC_*, без разума: стоит, где поставили. Место — в осях героя. */
    AActor* Man(const TCHAR* Npc, const TCHAR* Picks, const FVector& Where, float Yaw)
    {
        const FTransform Base(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation() - FVector(0, 0, 88));
        FObolonCellObject O;
        O.ObjectId = FName(*FString::Printf(TEXT("Shots.%s.%d"), Npc, Stand.Num()));
        O.Params = {{TEXT("Npc"), Npc}, {TEXT("Look"), Picks}};
        O.Transform = FTransform(Base.GetRotation() * FRotator(0, Yaw, 0).Quaternion(), Base.TransformPosition(Where));
        AObolonGuard* G = GetTickableGameObjectWorld()->SpawnActorDeferred<AObolonGuard>(AObolonGuard::StaticClass(), O.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        G->AutoPossessAI = EAutoPossessAI::Disabled;
        G->Setup(O);
        G->FinishSpawning(O.Transform);
        // Без зоны охранник спит и не виден.
        G->Appear(true);
        G->SetActorLocationAndRotation(O.Transform.GetLocation(), O.Transform.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
        G->Motion->Load();
        Stand.Add(G);
        return G;
    }

    void Hang(const FObolonWeaponInstance& Item, const FVector& Where)
    {
        const FTransform Base(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation() - FVector(0, 0, 88));
        AActor* A = GetTickableGameObjectWorld()->SpawnActor<AActor>();
        auto* D = NewObject<UObolonWeaponDisplayComponent>(A);
        A->SetRootComponent(D);
        D->RegisterComponent();
        D->Show(Item);
        A->SetActorLocationAndRotation(Base.TransformPosition(Where), Base.TransformRotation(FRotator(0, 90, 0).Quaternion()));
        Stand.Add(A);
    }
    void Clear() { for (auto& A : Stand) if (A.IsValid()) A->Destroy(); Stand.Reset(); }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        const bool bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
        if (!bReady)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 5 || bCompiling) return;
            FParse::Value(FCommandLine::Get(), TEXT("ArmsOnly="), Only);
            Dir = FPaths::ProjectSavedDir() / TEXT("ArmsShots");
            Cam = W->SpawnActor<ACameraActor>();
            Cam->GetCameraComponent()->bConstrainAspectRatio = false;
            Cam->GetCameraComponent()->SetFieldOfView(62);
            if (City->GetCar()) City->GetCar()->SetAt(City->GetPlaces()[1], 0);
            City->PlaceOnFoot(Me(), City->GetPlaces()[0], 0);
            Plan();
            GAreScreenMessagesEnabled = false;
            bReady = true;
        }
        if (!Shots.IsValidIndex(At) || !Me()) { bDone = true; FPlatformMisc::RequestExit(false); return; }
        const FShot& S = Shots[At];
        if (!bBegun) { bBegun = true; Clock = 0; S.Do(); }
        else if (bCompiling) return; // новые материалы: время шага стоит
        Clock += Dt;
        if (PC->GetHUD()) PC->GetHUD()->bShowHUD = S.bOwn;
        if (S.bOwn) PC->SetViewTarget(Me());
        else
        {
            const FTransform Base = Frame.IsValid() ? FTransform(FRotator(0, Frame->GetActorRotation().Yaw, 0), Frame->GetActorLocation()) : FTransform(FRotator(0, Me()->GetActorRotation().Yaw, 0), Me()->GetActorLocation() - FVector(0, 0, Me()->GetSimpleCollisionHalfHeight()));
            const FVector Eye = Base.TransformPosition(S.Eye), Look = Base.TransformPosition(S.Look);
            Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
            PC->SetViewTarget(Cam.Get());
        }
        if (Clock < S.Wait) return;
        if (S.Name.StartsWith(TEXT("Fx_1shot")) && Me()->Arsenal->GetTimeSinceShot() > .03f && Clock < 1) return; // рисунок вспышки сменяется каждую сотую секунды: снимок в кадре выстрела
        if (!S.Name.IsEmpty()) FScreenshotRequest::RequestScreenshot(Dir / S.Name + TEXT(".png"), S.bOwn, false);
        bBegun = false;
        ++At;
    }
};
FObolonArmsShots GObolonArmsShots;
}
