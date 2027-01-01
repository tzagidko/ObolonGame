#include "ObolonFx.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonInterior.h"
#include "ObolonMarks.h"
#include "ObolonWeapon.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "TimerManager.h"
#include "Sound/SoundBase.h"

namespace ObolonFx
{
    constexpr float TracerSpeed = 30000, TracerLength = 260, TracerWidth = 2.4f;
    constexpr int32 MaxBits = 600, MaxShells = 48, MaxPuffs = 160, MaxDrops = 4;
    constexpr float DropLife = 7;
    static const TCHAR* SurfaceNames[] = {TEXT("Concrete"), TEXT("Asphalt"), TEXT("Metal"), TEXT("Wood"), TEXT("Glass"), TEXT("Ground"), TEXT("Sand"), TEXT("Water"), TEXT("Armor"), TEXT("Flesh"), TEXT("Cloth")};
    // Крошка каждого покрытия: цвет, доля искр, размер, разлёт, жизнь, сколько, форма; затем рисунок в точке удара: какой, цвет, размер, жизнь.
    struct FChip { FLinearColor Color; float Sparks, Size, Speed, Life; int32 Count; EObolonBit Kind; EObolonCard Card; FLinearColor Tint; float Wide, Hold; };
    static const FChip Chips[] = {
        {FLinearColor(.45f, .42f, .38f), .3f, 4.6f, 300, .5f, 10, EObolonBit::Chip, EObolonCard::Dust, FLinearColor(.5f, .47f, .43f), 34, .5f},        // бетон
        {FLinearColor(.07f, .07f, .08f), .25f, 3.8f, 320, .5f, 9, EObolonBit::Chip, EObolonCard::Dust, FLinearColor(.17f, .17f, .18f), 24, .4f},       // асфальт
        {FLinearColor(.5f, .5f, .52f), .9f, 1.6f, 620, .3f, 11, EObolonBit::Chip, EObolonCard::Star, FLinearColor(14, 9, 3), 26, .13f},                // металл
        {FLinearColor(.42f, .24f, .1f), 0, 3.f, 280, .6f, 10, EObolonBit::Splinter, EObolonCard::Dust, FLinearColor(.46f, .32f, .19f), 20, .35f},      // дерево: щепки
        {FLinearColor(.55f, .8f, .82f), .1f, 4.2f, 340, .65f, 14, EObolonBit::Shard, EObolonCard::Star, FLinearColor(.72f, .88f, .9f), 24, .16f},      // стекло
        {FLinearColor(.13f, .085f, .045f), 0, 5.f, 330, .65f, 12, EObolonBit::Clod, EObolonCard::Dust, FLinearColor(.2f, .14f, .085f), 40, .55f},      // земля
        {FLinearColor(.62f, .5f, .3f), 0, 3.6f, 260, .5f, 10, EObolonBit::Clod, EObolonCard::Dust, FLinearColor(.62f, .5f, .32f), 44, .6f},            // песок
        {FLinearColor(.5f, .66f, .72f), 0, 3.6f, 420, .55f, 12, EObolonBit::Drop, EObolonCard::Splash, FLinearColor(.58f, .74f, .8f), 60, .5f},        // вода
        {FLinearColor(.2f, .22f, .2f), .7f, 1.8f, 480, .3f, 10, EObolonBit::Chip, EObolonCard::Star, FLinearColor(14, 9, 3), 20, .11f},                // броня
        {FLinearColor(.26f, .012f, .01f), 0, 2.6f, 190, .4f, 7, EObolonBit::Drop, EObolonCard::Puff, FLinearColor::Black, 0, 0},                       // тело
        {FLinearColor(.3f, .28f, .24f), 0, 2.6f, 160, .4f, 6, EObolonBit::Splinter, EObolonCard::Dust, FLinearColor(.36f, .34f, .3f), 12, .3f}};       // ткань
}

AObolonFx::AObolonFx()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    for (const TCHAR* Name : {TEXT("BitChip"), TEXT("BitSplinter"), TEXT("BitShard"), TEXT("BitClod"), TEXT("BitDrop"), TEXT("BitSpark"), TEXT("ShellPistol"), TEXT("ShellAuto"), TEXT("ShellRifle"), TEXT("ShellShot"), TEXT("Cards")})
    {
        auto* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        if (Forms.Num() < int32(EObolonBit::Num)) Forms.Add(C); else if (Shells.Num() < 4) Shells.Add(C); else Cards = C;
        C->SetupAttachment(RootComponent);
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);
        C->SetCanEverAffectNavigation(false);
        C->NumCustomDataFloats = C == Cards ? 4 : 3; // цвет, у карточки ещё кадр
    }
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(RootComponent);
    Glow->SetUsingAbsoluteLocation(true);
    Glow->SetCastShadows(false);
    Glow->SetVisibility(false);
}

AObolonFx* AObolonFx::Get(const UObject* Context)
{
    UWorld* World = Context->GetWorld();
    TActorIterator<AObolonFx> It(World);
    return It ? *It : World->SpawnActor<AObolonFx>();
}

void AObolonFx::BeginPlay()
{
    Super::BeginPlay();
    // Крошка освещена улицей, искры светятся сами: M_Bits решает по яркости цвета.
    auto Model = [](const TCHAR* Name)
    {
        UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Meshes/Fx/SM_Fx%s.SM_Fx%s"), Name, Name));
        if (!Found) UE_LOG(LogTemp, Error, TEXT("ObolonFx: no model SM_Fx%s"), Name);
        return Found;
    };
    const TCHAR* Bit[] = {TEXT("Chip"), TEXT("Splinter"), TEXT("Shard"), TEXT("Clod"), TEXT("Drop"), TEXT("Spark")};
    for (int32 I = 0; I < Forms.Num(); ++I) Forms[I]->SetStaticMesh(Model(Bit[I]));
    Cards->SetStaticMesh(Model(TEXT("Card")));
    const TCHAR* Cases[] = {TEXT("Pistol"), TEXT("Auto"), TEXT("Rifle"), TEXT("Shot")};
    for (int32 I = 0; I < Shells.Num(); ++I)
    {
        UStaticMesh* Case = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Meshes/Guns/SM_Case_%s.SM_Case_%s"), Cases[I], Cases[I]));
        if (!Case) UE_LOG(LogTemp, Error, TEXT("ObolonFx: no model of the spent case %s"), Cases[I]);
        Shells[I]->SetStaticMesh(Case);
    }
    Sheet = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/Materials/M_HitMark.M_HitMark"));
    Scorch = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/Materials/M_Scorch.M_Scorch"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    for (const TCHAR* Kind : {TEXT("Shell"), TEXT("Hull")})
        for (const TCHAR* On : {TEXT("Concrete"), TEXT("Metal"), TEXT("Wood"), TEXT("Ground")})
            ShellSounds.Add(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Sounds/S_%s%s.S_%s%s"), Kind, On, Kind, On), nullptr, LOAD_NoWarn | LOAD_Quiet));
    for (const TCHAR* Name : ObolonFx::SurfaceNames) Knocks.Add(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Sounds/S_Hit%s.S_Hit%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet));
    for (const TCHAR* Name : {TEXT("Concrete"), TEXT("Metal"), TEXT("Wood"), TEXT("Glass")}) Thumps.Add(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Sounds/S_Fist%s.S_Fist%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet));
    ImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Impact.S_Impact"));
    Falloff = NewObject<USoundAttenuation>(this);
    Falloff->Attenuation.AttenuationShapeExtents = FVector(400, 0, 0);
    Falloff->Attenuation.FalloffDistance = 7000;
    Near = NewObject<USoundAttenuation>(this);
    Near->Attenuation.AttenuationShapeExtents = FVector(140, 0, 0);
    Near->Attenuation.FalloffDistance = 2200;
    Away = NewObject<USoundAttenuation>(this);
    Away->Attenuation.AttenuationShapeExtents = FVector(6000, 0, 0);
    Away->Attenuation.FalloffDistance = 42000;
    Away->Attenuation.bAttenuateWithLPF = true;
    Away->Attenuation.LPFRadiusMin = 7000;
    Away->Attenuation.LPFRadiusMax = 40000;
    Away->Attenuation.LPFFrequencyAtMin = 16000;
    Away->Attenuation.LPFFrequencyAtMax = 1800;

    // Пылинки и клубок перед игроком заранее собирают шейдеры: иначе первый выстрел был бы серым.
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        for (int32 I = 0; I < int32(EObolonBit::Num); ++I)
        {
            FBit B;
            B.Pos = Eye + View.Vector() * 200;
            B.Velocity = FVector(0, 0, 250);
            B.Rotation = FRotator::ZeroRotator;
            B.Color = FLinearColor::Black;
            B.Size = 0.05f;
            B.Life = 0.5f;
            B.Kind = EObolonBit(I);
            Bits.Add(B);
        }
        Draw(EObolonCard::Puff, Eye + View.Vector() * 200, FVector::ZeroVector, .6f, .5f, FLinearColor::Black);
    }
}

float AObolonFx::GetDark() const
{
    FVector Sun;
    const AObolonCity* City = AObolonCity::Get(this);
    return City ? 1 - FMath::Clamp(City->GetDaylight(Sun), 0.f, 1.f) : 0;
}

void AObolonFx::Tracer(FVector From, FVector To, FLinearColor Color)
{
    const float Distance = FVector::Dist(From, To);
    if (Distance < 50 || Bits.Num() >= ObolonFx::MaxBits) return;
    FBit B;
    B.Pos = From;
    B.Velocity = (To - From) / Distance * ObolonFx::TracerSpeed;
    B.Rotation = B.Velocity.Rotation();
    // Ночью глаз привык к темноте: тот же след кажется ярче. Больше двадцати — M_Bits светит сильнее искры.
    B.Color = Color * FMath::Lerp(1.f, 1.7f, GetDark());
    B.Distance = Distance;
    B.Kind = EObolonBit::Spark;
    Bits.Add(B);
}

EObolonSurface AObolonFx::SurfaceOf(const FHitResult& Hit)
{
    using S = EObolonSurface;
    if (const UPhysicalMaterial* PM = Hit.PhysMaterial.Get())
    {
        // Номера из DefaultEngine.ini: Concrete, Wood, Metal, Tile, Glass, Linoleum, Carpet, Debris.
        static const S Known[] = {S::Concrete, S::Concrete, S::Wood, S::Metal, S::Concrete, S::Glass, S::Wood, S::Cloth, S::Concrete};
        if (const int32 I = int32(PM->SurfaceType); I > 0 && I < UE_ARRAY_COUNT(Known)) return Known[I];
    }
    const UPrimitiveComponent* C = Hit.GetComponent();
    if (!C) return S::Concrete;
    int32 Section = 0;
    UMaterialInterface* M = Hit.FaceIndex >= 0 ? C->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
    if (!M) M = C->GetMaterial(0);
    if (!M) return S::Concrete;
    static TMap<FName, S> Cache; // имена материалов не меняются
    const FName Key = M->GetFName();
    if (const S* Old = Cache.Find(Key)) return *Old;
    const FString Name = M->GetName() + TEXT(" ") + M->GetBaseMaterial()->GetName();
    static const TPair<const TCHAR*, S> Words[] = {
        {TEXT("Asphalt"), S::Asphalt}, {TEXT("Road"), S::Asphalt}, {TEXT("Glass"), S::Glass}, {TEXT("Window"), S::Glass}, {TEXT("Water"), S::Water}, {TEXT("River"), S::Water}, {TEXT("Sand"), S::Sand}, {TEXT("Beach"), S::Sand},
        {TEXT("Grass"), S::Ground}, {TEXT("Ground"), S::Ground}, {TEXT("Soil"), S::Ground}, {TEXT("Dirt"), S::Ground}, {TEXT("Terrain"), S::Ground}, {TEXT("Leaf"), S::Ground}, {TEXT("Bark"), S::Wood}, {TEXT("Tree"), S::Wood}, {TEXT("Wood"), S::Wood},
        {TEXT("Metal"), S::Metal}, {TEXT("Rust"), S::Metal}, {TEXT("Steel"), S::Metal}, {TEXT("Car"), S::Metal}, {TEXT("Weapon"), S::Metal}, {TEXT("Cloth"), S::Cloth}, {TEXT("Carpet"), S::Cloth}};
    S Found = S::Concrete;
    for (const auto& W : Words) if (Name.Contains(W.Key)) { Found = W.Value; break; }
    return Cache.Add(Key, Found);
}

void AObolonFx::Knock(EObolonSurface Surface, FVector At, float Volume)
{
    USoundBase* S = Knocks.IsValidIndex(int32(Surface)) ? Knocks[int32(Surface)].Get() : nullptr;
    Play(S ? S : ImpactSound.Get(), At, Volume);
}

void AObolonFx::Thump(EObolonSurface Surface, FVector At, float Volume)
{
    using S = EObolonSurface;
    const int32 I = Surface == S::Concrete || Surface == S::Asphalt ? 0 : Surface == S::Metal || Surface == S::Armor ? 1 : Surface == S::Wood ? 2 : Surface == S::Glass ? 3 : INDEX_NONE;
    if (Thumps.IsValidIndex(I) && Thumps[I]) Play(Thumps[I], At, Volume);
    else Knock(Surface, At, Volume * .6f); // земля, песок и ткань и так глухие
}

EObolonMark AObolonFx::Impact(const FHitResult& Hit, const FObolonBlow& Blow, bool bTarget, bool bSound, bool bArmor)
{
    const FVector N = Hit.ImpactNormal;
    const bool bFlesh = bTarget && !Hit.BoneName.IsNone(), bDummy = bTarget && !bFlesh; // живое тело; деревянная мишень искрит, как раньше
    LastSurface = bFlesh ? (bArmor ? EObolonSurface::Armor : EObolonSurface::Flesh) : SurfaceOf(Hit);
    const auto& Chip = ObolonFx::Chips[int32(LastSurface)];
    const UObolonMarkSettings& Rules = UObolonMarkSettings::Get();
    const EObolonMark By = Rules.KindOf(Blow, N);
    const bool bBare = By == EObolonMark::Fist || By == EObolonMark::Heavy;
    const FObolonMarkBits& Share = Rules.BitsOf(bFlesh ? EObolonMark::None : By); // по телу всё как было
    const int32 Count = FMath::RoundToInt32((bDummy ? 9 : Chip.Count) * Share.Crumbs);
    const float Sparks = (bDummy ? 1 : Chip.Sparks) * Share.Sparks;
    // От стены, а на рикошете — дальше по ходу пули.
    const FVector Out = By == EObolonMark::Graze ? (N + FVector::VectorPlaneProject(Blow.Way.GetSafeNormal(), N) * 1.6).GetSafeNormal() : N;
    for (int32 I = 0; I < Count && Bits.Num() < ObolonFx::MaxBits; ++I)
    {
        const bool bSpark = I < Count * Sparks; // остальное — пыль и крошка
        FBit B;
        B.Pos = Hit.ImpactPoint + N * 2;
        B.Velocity = FMath::VRandCone(Out, By == EObolonMark::Graze ? .5f : 1.f) * FMath::FRandRange(120.f, bSpark ? 620.f : Chip.Speed * (bBare ? .6f : 1));
        B.Rotation = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0);
        B.Color = bDummy && bSpark ? FLinearColor(9, 1.6f, 0.4f) : bSpark ? FLinearColor(14, 8, 2) : Chip.Color * FMath::FRandRange(.7f, 1.25f);
        B.Size = FMath::FRandRange(1.f, bSpark ? 2.2f : Chip.Size);
        B.Kind = bSpark ? EObolonBit::Spark : Chip.Kind;
        if (bSpark) B.Stretch = FMath::FRandRange(3.f, 6.f);
        else if (B.Kind == EObolonBit::Splinter) B.Stretch = 3;
        B.Life = FMath::FRandRange(0.12f, bSpark ? .4f : Chip.Life);
        Bits.Add(B);
    }
    // Звезда искр — только от железа: кулак и по металлу поднимает пыль.
    if (const float Wide = Chip.Wide * Share.Dust; Wide > 0)
    {
        const bool bDull = bBare && Chip.Card == EObolonCard::Star;
        Draw(bDull ? EObolonCard::Dust : Chip.Card, Hit.ImpactPoint, N, Wide * FMath::FRandRange(.85f, 1.2f), (bDull ? .4f : Chip.Hold) * FMath::FRandRange(.85f, 1.15f), bDull ? FLinearColor(.5f, .47f, .43f) : Chip.Tint);
    }
    if (bSound) { if (bBare && !bFlesh) Thump(LastSurface, Hit.ImpactPoint, .7f * Share.Loud); else Knock(LastSurface, Hit.ImpactPoint, .7f * Share.Loud); }
    LastMark = nullptr;
    // На теле и воде следов нет. Остальные сами пропадают через полминуты: дорога после боя остаётся чистой.
    if (Blow.bMark && !bFlesh) Stamp(Hit, Blow, By);
    return By;
}

bool AObolonFx::IsInside(FVector At) const
{
    if (const auto* Rooms = GetWorld()->GetSubsystem<UObolonInteriorSubsystem>(); Rooms && !Rooms->InteriorAt(At).IsNone()) return true;
    FHitResult Hit;
    return GetWorld()->LineTraceSingleByChannel(Hit, At, At + FVector(0, 0, 900), ECC_Visibility, FCollisionQueryParams(TEXT("ObolonRoof"), false));
}

EObolonCase AObolonFx::CaseOf(const UObolonWeapon* W)
{
    const FName Ammo = W ? W->GetAmmoType() : NAME_None;
    return Ammo == TEXT("AmmoShell") ? EObolonCase::Shot : Ammo == TEXT("AmmoHeavy") ? EObolonCase::Rifle : Ammo == TEXT("AmmoPistol") || Ammo == TEXT("AmmoMagnum") ? EObolonCase::Pistol : EObolonCase::Auto;
}

void AObolonFx::Shell(FVector At, FVector Velocity, const FQuat& Gun, EObolonCase Kind)
{
    if (Casings.Num() >= ObolonFx::MaxShells) Casings.RemoveAt(0);
    FCasing C;
    C.Pos = At;
    C.Velocity = Velocity;
    C.Rotation = (Gun * FQuat(FVector::YAxisVector, UE_HALF_PI)).Rotator(); // ось гильзы — вдоль ствола
    C.Spin = FRotator(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-500.f, 500.f), 0);
    C.Kind = Kind;
    // Пол меряется один раз: дальше гильза считает отскок сама.
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonShell"), true); // по треугольникам: иначе покрытия не узнать
    Q.bReturnPhysicalMaterial = Q.bReturnFaceIndex = true;
    C.Floor = GetWorld()->LineTraceSingleByChannel(Hit, At, At + Velocity * .3f - FVector(0, 0, 500), ECC_Visibility, Q) ? float(Hit.ImpactPoint.Z) : float(At.Z) - 500;
    if (Hit.bBlockingHit)
        switch (SurfaceOf(Hit))
        {
        case EObolonSurface::Metal: case EObolonSurface::Armor: C.On = 1; break;
        case EObolonSurface::Wood: C.On = 2; break;
        case EObolonSurface::Ground: case EObolonSurface::Sand: case EObolonSurface::Water: case EObolonSurface::Cloth: case EObolonSurface::Flesh: C.On = 3; break;
        default: break;
        }
    Casings.Add(C);
}

void AObolonFx::DropMagazine(const UStaticMeshComponent* Of, FVector Velocity)
{
    if (!Of || !Of->GetStaticMesh()) return;
    FDrop D;
    if (Fallen.Num() >= ObolonFx::MaxDrops) { D.Part = Fallen[0].Part; Fallen.RemoveAt(0); }
    else while (Fallen.ContainsByPredicate([&D](const FDrop& O) { return O.Part == D.Part; })) ++D.Part;
    if (!Magazines.IsValidIndex(D.Part))
    {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
        C->SetUsingAbsoluteLocation(true);
        C->SetUsingAbsoluteRotation(true);
        C->SetUsingAbsoluteScale(true);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(false);
        C->SetupAttachment(RootComponent);
        C->RegisterComponent();
        Magazines.Add(C);
        D.Part = Magazines.Num() - 1;
    }
    UStaticMeshComponent* C = Magazines[D.Part];
    C->SetStaticMesh(Of->GetStaticMesh());
    C->EmptyOverrideMaterials();
    for (int32 I = 0; I < Of->GetNumOverrideMaterials(); ++I) C->SetMaterial(I, Of->GetMaterial(I));
    const TArray<float>& Look = Of->GetCustomPrimitiveData().Data; // износ и краска
    for (int32 I = 0; I < Look.Num(); ++I) C->SetCustomPrimitiveDataFloat(I, Look[I]);
    D.At = Of->GetComponentTransform();
    D.Velocity = Velocity;
    D.Axis = D.At.GetRotation().GetRightVector();
    D.Spin = FMath::FRandRange(60.f, 150.f);
    D.Half = float(Of->GetStaticMesh()->GetBounds().BoxExtent.Y);
    FHitResult Hit;
    const FVector From = D.At.GetLocation();
    if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Velocity * .3f - FVector(0, 0, 500), ECC_Visibility, FCollisionQueryParams(TEXT("ObolonMagazine"), false))) { D.Floor = float(Hit.ImpactPoint.Z); D.Normal = Hit.ImpactNormal; }
    else D.Floor = float(From.Z) - 500;
    C->SetWorldTransform(D.At);
    C->SetHiddenInGame(false);
    Fallen.Add(D);
}

void AObolonFx::TickDrops(float Dt)
{
    for (int32 I = Fallen.Num() - 1; I >= 0; --I)
    {
        FDrop& D = Fallen[I];
        UStaticMeshComponent* C = Magazines[D.Part];
        if ((D.Age += Dt) > ObolonFx::DropLife) { C->SetHiddenInGame(true); Fallen.RemoveAt(I); continue; }
        if (!D.bRest)
        {
            D.Velocity.Z -= 980 * Dt;
            FVector Pos = D.At.GetLocation() + D.Velocity * Dt;
            FQuat Turn = D.At.GetRotation();
            // Лёг на бок: широкой стороной к земле, как бы она ни шла.
            const FVector Side = Turn.GetRightVector();
            const FQuat Flat = FQuat::FindBetweenNormals(Side, (Side | D.Normal) < 0 ? -D.Normal : D.Normal) * Turn;
            if (!D.bHit) Turn = FQuat(D.Axis, FMath::DegreesToRadians(D.Spin * Dt)) * Turn;
            else Turn = FQuat::Slerp(Turn, Flat, 1 - FMath::Exp(-14 * Dt));
            // До удара магазин висит концом вниз: он касается земли раньше своей середины.
            const float Low = D.Floor + D.Half + (D.bHit ? 0 : 5 * float(FMath::Abs(Turn.GetUpVector().Z)));
            if (Pos.Z < Low)
            {
                if (!D.bHit) { D.bHit = true; Knock(EObolonSurface::Metal, Pos, .16f); }
                Pos.Z = D.bHit ? FMath::Max(Pos.Z, double(D.Floor + D.Half)) : Low;
                if (D.Velocity.Z < -110) D.Velocity = FVector(D.Velocity.X * .4, D.Velocity.Y * .4, -D.Velocity.Z * .24);
                else { D.Velocity = FVector::ZeroVector; if (Turn.AngularDistance(Flat) < .03) { Turn = Flat; D.bRest = true; } }
            }
            D.At.SetLocation(Pos);
            D.At.SetRotation(Turn.GetNormalized());
        }
        FTransform Now = D.At;
        Now.MultiplyScale3D(FVector(FMath::Clamp((ObolonFx::DropLife - D.Age) / .5f, .01f, 1.f)));
        C->SetWorldTransform(Now);
    }
}

// Копии двигаем на месте: очистка и новая укладка каждый кадр пересоздавала бы меш целиком. Лишние копии ждут с нулевым размером.
static void Lay(UInstancedStaticMeshComponent* C, TArray<FTransform>& Where)
{
    if (Where.IsEmpty()) { if (C->GetInstanceCount()) C->ClearInstances(); return; }
    const FTransform Spare(FQuat::Identity, Where[0].GetLocation(), FVector::ZeroVector);
    if (const int32 Lacks = Where.Num() - C->GetInstanceCount(); Lacks > 0)
    {
        TArray<FTransform> More;
        More.Init(Spare, FMath::DivideAndRoundUp(Lacks, 16) * 16);
        C->AddInstances(More, false, true, false);
    }
    while (Where.Num() < C->GetInstanceCount()) Where.Add(Spare);
    C->BatchUpdateInstancesTransforms(0, Where, true, false, true); // false: с true движок пересоздал бы меш
}

void AObolonFx::TickShells(float Dt)
{
    TArray<FTransform> Where[4];
    bool bMoved[4] = {};
    const float Thick[] = {.5f, .57f, .6f, 1.12f}; // полтолщины: на ней гильза лежит
    for (int32 I = Casings.Num() - 1; I >= 0; --I)
    {
        FCasing& C = Casings[I];
        if ((C.Age += Dt) > 9) { bMoved[int32(C.Kind)] = true; Casings.RemoveAt(I); continue; }
        bMoved[int32(C.Kind)] |= !C.bRest || C.Age > 8.3f; // лежащие никуда не денутся, пока не начнут таять
        if (!C.bRest)
        {
            C.Velocity.Z -= 980 * Dt;
            C.Pos += C.Velocity * Dt;
            C.Rotation += C.Spin * Dt;
            const float Low = C.Floor + Thick[int32(C.Kind)];
            if (C.Pos.Z < Low)
            {
                C.Pos.Z = Low;
                const bool bFirst = C.Velocity.Z < -120;
                const bool bPlastic = C.Kind == EObolonCase::Shot;
                if (bFirst) if (USoundBase* Ring = ShellSounds[C.On + (bPlastic ? 4 : 0)]) Play(Ring, C.Pos, (bPlastic ? .16f : .24f) * FMath::Min(1.f, float(-C.Velocity.Z) / 260), true);
                C.Velocity = FVector(C.Velocity.X * .45, C.Velocity.Y * .45, -C.Velocity.Z * .32);
                C.Spin = C.Spin * .5f;
                if (!bFirst) { C.bRest = true; C.Rotation = FRotator(90, C.Rotation.Yaw, 0); }
            }
        }
        const float Fade = FMath::Clamp((9 - C.Age) / .6f, 0.f, 1.f);
        Where[int32(C.Kind)].Emplace(C.Rotation, C.Pos, FVector(Fade));
    }
    for (int32 I = 0; I < 4; ++I)
    {
        const int32 N = Where[I].Num();
        if (bMoved[I] || N != Laid[I]) Lay(Shells[I], Where[I]);
        Laid[I] = N;
    }
}

void AObolonFx::Light(FVector At, FLinearColor Color, float Power, float Reach, float Seconds)
{
    Glow->SetWorldLocation(At);
    Glow->SetLightColor(Color);
    Glow->SetAttenuationRadius(Reach);
    Glow->SetIntensity(Power);
    Glow->SetVisibility(true);
    GlowLeft = GlowFull = Seconds;
    GlowPower = Power;
}

void AObolonFx::Draw(EObolonCard Card, FVector At, FVector Up, float Size, float Life, FLinearColor Color)
{
    if (Puffs.Num() >= ObolonFx::MaxPuffs) return;
    FPuff P{At, Size, 0, Life, FMath::FRand(), Color, 0};
    P.Card = Card;
    P.Up = Up;
    Puffs.Add(P);
}

void AObolonFx::Blast(FVector At, float Radius)
{
    const float K = Radius / 600;
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (AObolonCharacter* Man = Cast<AObolonCharacter>(PC->GetPawn())) Man->FeelBlast(At, Radius);
    Light(At + FVector(0, 0, 60), FLinearColor(1, .58f, .24f), 60000, Radius * 3, .35f);
    Sparks(At + FVector(0, 0, 10), FVector(0, 0, 1300 * K), 46);
    // Нарисованная вспышка гаснет сразу, огненные клубы держатся чуть дольше, дым уходит вверх.
    Draw(EObolonCard::Fire, At + FVector(0, 0, 90 * K), FVector::ZeroVector, 640 * K, .3f, FLinearColor(12, 6, 1.4f));
    for (int32 I = 0; I < 5; ++I) Draw(EObolonCard::Fire, At + FMath::VRand() * 130 * K + FVector(0, 0, 80 * K), FVector::ZeroVector, FMath::FRandRange(180.f, 320.f) * K, FMath::FRandRange(.18f, .36f), FLinearColor(10, FMath::FRandRange(2.4f, 5.f), .5f));
    for (int32 I = 0; I < 7; ++I) Puffs.Add({At + FMath::VRand() * 90 * K + FVector(0, 0, 60), FMath::FRandRange(150.f, 260.f) * K, -FMath::FRandRange(0.f, .05f), FMath::FRandRange(.24f, .46f), FMath::FRand(), FLinearColor(10, FMath::FRandRange(1.8f, 4.6f), .4f), 120});
    for (int32 I = 0; I < 20; ++I)
    {
        const float G = FMath::FRandRange(.05f, .16f);
        Puffs.Add({At + FMath::VRand() * 130 * K + FVector(0, 0, 70), FMath::FRandRange(170.f, 340.f) * K, -FMath::FRandRange(.04f, .2f), FMath::FRandRange(1.1f, 2.6f), FMath::FRand(), FLinearColor(G, G * .96f, G * .94f), 90});
    }
    for (int32 I = 0; I < 40 && Bits.Num() < ObolonFx::MaxBits; ++I)
    {
        FBit B;
        B.Pos = At + FVector(0, 0, 8);
        B.Velocity = FMath::VRandCone(FVector::UpVector, 1.25f) * FMath::FRandRange(300.f, 1100.f) * K;
        B.Rotation = B.Velocity.Rotation();
        B.Color = FLinearColor(.12f, .1f, .08f) * FMath::FRandRange(.6f, 1.6f);
        B.Size = FMath::FRandRange(2.5f, 9.f);
        B.Life = FMath::FRandRange(.5f, 1.2f);
        B.Kind = I % 3 ? EObolonBit::Clod : EObolonBit::Chip;
        Bits.Add(B);
    }
    if (Scorch)
        if (UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(this, Scorch, FVector(40, Radius * .34f, Radius * .34f), At, FRotator(-90, FMath::FRandRange(0.f, 360.f), 0), 24)) D->SetFadeOut(18, 6, false); // пропадает, как и следы пуль
}

void AObolonFx::Flare(FVector At, float Radius)
{
    Light(At + FVector(0, 0, 40), FLinearColor(.92f, .96f, 1), 260000, Radius * 2.5f, .5f);
    Sparks(At, FVector(0, 0, 900), 30);
    Draw(EObolonCard::Star, At + FVector(0, 0, 40), FVector::ZeroVector, 420, .2f, FLinearColor(18, 19, 20));
    for (int32 I = 0; I < 3; ++I) Draw(EObolonCard::Fire, At + FMath::VRand() * 20 + FVector(0, 0, 30), FVector::ZeroVector, FMath::FRandRange(110.f, 190.f), .18f, FLinearColor(18, 19, 20));
}

void AObolonFx::Cloud(FVector At, float Radius, float Seconds)
{
    for (int32 I = 0; I < 46; ++I)
    {
        const FVector2D Flat = FMath::RandPointInCircle(Radius * .8f);
        const float High = FMath::FRandRange(30.f, 240.f), G = FMath::FRandRange(.4f, .56f);
        Puffs.Add({At + FVector(Flat.X, Flat.Y, High), FMath::FRandRange(210.f, 350.f), -FMath::FRandRange(0.f, 1.4f), Seconds + FMath::FRandRange(-.8f, 1.2f), FMath::FRand(), FLinearColor(G, G, G * 1.03f), 3});
    }
    while (Puffs.Num() > ObolonFx::MaxPuffs) Puffs.RemoveAt(0);
}

void AObolonFx::Wisp(FVector At, FVector Dir, float Heat)
{
    if (Puffs.Num() >= ObolonFx::MaxPuffs) return;
    const float G = FMath::FRandRange(.42f, .56f);
    Puffs.Add({At + Dir * 5 + FMath::VRand() * 1.5, FMath::FRandRange(8.f, 13.f) * (1 + Heat * .8f), 0, FMath::FRandRange(.4f, .65f) * (1 + Heat * .9f), FMath::FRand(), FLinearColor(G, G, G * 1.02f), 34, Dir * FMath::FRandRange(20.f, 46.f) + FMath::VRand() * 8});
}

void AObolonFx::Haze(FVector At, FVector Drift, float Size, float Life, float Rise, float Tone)
{
    if (Puffs.Num() < ObolonFx::MaxPuffs) Puffs.Add({At, Size, 0, Life, FMath::FRand(), FLinearColor(.62f, .64f, .66f) * Tone, Rise, Drift});
}

void AObolonFx::Drops(FVector At, int32 Count)
{
    for (int32 I = 0; I < Count && Bits.Num() < ObolonFx::MaxBits; ++I)
    {
        FBit B;
        B.Pos = At + FMath::VRand() * 4;
        B.Velocity = FMath::VRand() * 40;
        B.Rotation = FRotator::ZeroRotator;
        B.Color = FLinearColor(.22f, .01f, .008f);
        B.Size = FMath::FRandRange(1.f, 1.9f);
        B.Life = FMath::FRandRange(.35f, .55f);
        B.Kind = EObolonBit::Drop;
        B.Stretch = 1.4f;
        Bits.Add(B);
    }
}

// Каждый клуб — карточка с рисунком, лицом к камере. Кадры листа: 0–2 растёт, 3 стоит, 4–7 распадается на куски и тает.
// Дымовая завеса — те же клубы, только третий кадр держится, сколько ей положено.
void AObolonFx::TickPuffs(float Dt)
{
    if (GlowLeft > 0)
    {
        GlowLeft -= Dt;
        Glow->SetIntensity(GlowPower * FMath::Square(FMath::Max(0.f, GlowLeft / GlowFull)));
        if (GlowLeft <= 0) Glow->SetVisibility(false);
    }
    if (Puffs.IsEmpty() && Cards->GetInstanceCount() == 0) return;
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
    TArray<FTransform> Where;
    TArray<TTuple<FLinearColor, float>> Looks;
    for (int32 I = Puffs.Num() - 1; I >= 0; --I)
    {
        FPuff& P = Puffs[I];
        if ((P.Age += Dt) >= P.Life) { Puffs.RemoveAtSwap(I); continue; }
        if (P.Age <= 0) continue; // ещё не вырвался
        P.Pos.Z += P.Rise * Dt;
        if (!P.Drift.IsZero()) { P.Pos += P.Drift * Dt; P.Drift *= FMath::Exp(-1.9f * Dt); }
        const float In = FMath::Min(.5f, P.Life * .3f), Out = FMath::Min(1.8f, P.Life * .55f), Left = P.Life - P.Age;
        const float Frame = P.Age < In ? 3 * P.Age / In : Left < Out ? 3 + 5 * (1 - Left / Out) : 3;
        const FVector Look = (Eye - P.Pos).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        const bool bPuff = P.Card == EObolonCard::Puff;
        int32 Row = bPuff ? FMath::Min(3, int32(P.Phase * 4)) : int32(P.Card);
        float Size = P.Size * (bPuff ? 1.45f * (1 + .04f * FMath::Sin(P.Age * 1.7f + P.Phase * 6)) : 1);
        FVector At = P.Pos;
        FQuat Turn;
        if (!P.Up.IsZero() && (P.Card == EObolonCard::Dust || P.Card == EObolonCard::Splash))
        {
            // Пыль растёт от стены. Если смотреть прямо на стену, её веера не видно: там обычный клубок.
            if (FMath::Abs(Look | P.Up) < .82f)
            {
                Turn = FRotationMatrix::MakeFromZX(P.Up, Look).ToQuat();
                At += P.Up * Size * .42;
            }
            else
            {
                Turn = Look.ToOrientationQuat();
                Row = FMath::Min(3, int32(P.Phase * 4));
                Size *= .8f;
                At += P.Up * 3;
            }
        }
        else
        {
            // Искры разлетаются как попало, а свет на клубах всегда слева сверху: их сильно не повернуть.
            Turn = Look.ToOrientationQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(P.Card == EObolonCard::Star || P.Card == EObolonCard::Fire ? P.Phase * 360 : FMath::Frac(P.Phase * 7) * 32 - 16));
            if (!P.Up.IsZero()) At += Look * 4;
        }
        Where.Emplace(Turn, At, FVector(Size / 100));
        Looks.Emplace(P.Color, float(Row * 8 + FMath::Clamp(int32(Frame), 0, 7)));
    }
    Lay(Cards, Where);
    // Ярче единицы — огонь: M_FxPuff рисует его в полную силу от десяти.
    const float Fire = FMath::Lerp(1.f, .18f, GetDark());
    for (int32 I = 0; I < Looks.Num(); ++I)
    {
        const FLinearColor C = Looks[I].Get<0>() * (Looks[I].Get<0>().GetMax() > 1 ? Fire : 1);
        const float Data[] = {C.R, C.G, C.B, Looks[I].Get<1>()};
        Cards->SetCustomData(I, MakeArrayView(Data, 4), false);
    }
}

void AObolonFx::Sparks(FVector At, FVector Dir, int32 Count)
{
    const float Speed = Dir.Size();
    for (int32 I = 0; I < Count && Bits.Num() < ObolonFx::MaxBits; ++I)
    {
        FBit B;
        B.Pos = At + FMath::VRand() * 2;
        B.Velocity = FMath::VRandCone(Speed > 1 ? Dir / Speed : FVector::UpVector, .55f) * Speed * FMath::FRandRange(.45f, 1.15f);
        B.Rotation = B.Velocity.Rotation();
        B.Color = FLinearColor(16, FMath::FRandRange(5.f, 10.f), FMath::FRandRange(.8f, 3.f));
        B.Size = FMath::FRandRange(.5f, 1.1f);
        B.Stretch = FMath::FRandRange(3.f, 7.f);
        B.Life = FMath::FRandRange(.14f, .42f);
        B.Kind = EObolonBit::Spark;
        Bits.Add(B);
    }
}

void AObolonFx::Smoke(FVector At, FVector Drift, float Size)
{
    if (Puffs.Num() >= ObolonFx::MaxPuffs / 2) return; // дым мотора не вытесняет завесу и взрыв
    const float Grey = FMath::FRandRange(.05f, .12f);
    Puffs.Add({At + FMath::VRand() * Size * .3f, Size * FMath::FRandRange(1.f, 1.8f), 0, FMath::FRandRange(.8f, 1.6f), FMath::FRand(), FLinearColor(Grey, Grey, Grey * 1.05f), 46, Drift + FMath::VRand() * 14});
}

void AObolonFx::Play(USoundBase* Sound, FVector At, float Volume, bool bNear)
{
    if (Sound) UGameplayStatics::PlaySoundAtLocation(this, Sound, At, Volume, FMath::FRandRange(0.95f, 1.05f), 0, bNear ? Near : Falloff);
}

UAudioComponent* AObolonFx::Voice(USoundBase* Sound, AActor* On, float Volume, float Pitch)
{
    return Sound && On ? UGameplayStatics::SpawnSoundAttached(Sound, On->GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, Volume, Pitch, 0, Falloff) : nullptr;
}

float AObolonFx::GetListenerOff(FVector At) const
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    FVector Ear, Front, Right;
    if (!PC) return 0;
    PC->GetAudioListenerPosition(Ear, Front, Right);
    return float(FVector::Dist(Ear, At));
}

void AObolonFx::PlayFar(USoundBase* Sound, FVector At, float Volume)
{
    if (!Sound) return;
    ++Fars;
    FTimerHandle Later;
    GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, [this, Sound = TWeakObjectPtr<USoundBase>(Sound), At, Volume]
    {
        if (Sound.IsValid()) UGameplayStatics::PlaySoundAtLocation(this, Sound.Get(), At, Volume, FMath::FRandRange(.96f, 1.04f), 0, Away);
    }), FMath::Max(.001f, GetListenerOff(At) / 34300), false);
}

void AObolonFx::Tick(float Dt)
{
    Super::Tick(Dt);
    TickShells(Dt);
    TickDrops(Dt);
    TickPuffs(Dt);
    TArray<FTransform> Where[int32(EObolonBit::Num)];
    TArray<FLinearColor> Colors[int32(EObolonBit::Num)];
    for (int32 I = Bits.Num() - 1; I >= 0; --I)
    {
        FBit& B = Bits[I];
        const int32 Kind = int32(B.Kind);
        B.Age += Dt;
        if (B.Distance > 0)
        {
            // Штрих света летит от дула до точки попадания: спереди толстый, сзади сходит на нет.
            const float Head = FMath::Min(B.Distance, B.Age * ObolonFx::TracerSpeed), Tail = FMath::Max(0.f, B.Age * ObolonFx::TracerSpeed - ObolonFx::TracerLength);
            if (Tail >= B.Distance) { Bits.RemoveAtSwap(I); continue; }
            const FVector Dir = B.Velocity.GetSafeNormal();
            Where[Kind].Emplace(B.Rotation, B.Pos + Dir * (Head + Tail) / 2, FVector(Head - Tail, ObolonFx::TracerWidth, ObolonFx::TracerWidth) / 100);
        }
        else
        {
            if (B.Age >= B.Life) { Bits.RemoveAtSwap(I); continue; }
            B.Velocity.Z -= 980 * B.Weight * Dt;
            B.Pos += B.Velocity * Dt;
            const float Now = B.Size / 100 * (1 - B.Age / B.Life);
            if (B.Stretch > 1) B.Rotation = B.Velocity.Rotation();
            else if (B.Kind != EObolonBit::Spark) B.Rotation += FRotator(520, 340, 0) * Dt; // осколки кувыркаются
            Where[Kind].Emplace(B.Rotation, B.Pos, FVector(Now * B.Stretch, Now, Now));
        }
        Colors[Kind].Add(B.Color);
    }
    for (int32 K = 0; K < Forms.Num(); ++K)
    {
        if (Where[K].IsEmpty() && Forms[K]->GetInstanceCount() == 0) continue;
        Lay(Forms[K], Where[K]);
        for (int32 I = 0; I < Colors[K].Num(); ++I)
        {
            const float RGB[] = {Colors[K][I].R, Colors[K][I].G, Colors[K][I].B};
            Forms[K]->SetCustomData(I, MakeArrayView(RGB, 3), false);
        }
    }
}
