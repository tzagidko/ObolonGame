#include "ObolonFx.h"
#include "ObolonMountable.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"

namespace ObolonFx
{
    constexpr float TracerSpeed = 30000, TracerLength = 420, TracerWidth = 1.6f;
    constexpr int32 MaxMarks = 120, MaxBits = 600;
}

AObolonFx::AObolonFx()
{
    PrimaryActorTick.bCanEverTick = true;
    Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bits"));
    SetRootComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->NumCustomDataFloats = 3; // цвет
    Glare = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glare")); // один на все взрывы
    Glare->SetupAttachment(Mesh);
    Glare->SetLightColor(FLinearColor(1, .6f, .25f));
    Glare->SetIntensity(90000);
    Glare->SetAttenuationRadius(1800);
    Glare->SetCastShadows(false);
    Glare->SetVisibility(false);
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
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/M_Fx.M_Fx")));
    Hole = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/M_BulletHole.M_BulletHole"));
    ImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/S_Impact.S_Impact"));
    // Всё, что звучит при выстреле, читается один раз здесь.
    auto Load = [](const FString& Name) { return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Sounds/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); };
    for (const TCHAR* Kind : {TEXT("Concrete"), TEXT("Metal"), TEXT("Wood"), TEXT("Flesh")}) for (int32 I = 1; I <= 3; ++I) Hits.Add(Load(FString::Printf(TEXT("S_Impact%s%d"), Kind, I)));
    for (int32 I = 1; I <= 2; ++I) Clinks.Add(Load(FString::Printf(TEXT("S_Casing%d"), I)));
    Few = NewObject<USoundConcurrency>(this);
    Few->Concurrency.MaxCount = 6;
    Few->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
    Falloff = NewObject<USoundAttenuation>(this);
    Falloff->Attenuation.AttenuationShapeExtents = FVector(400, 0, 0);
    Falloff->Attenuation.FalloffDistance = 7000;
    Near = NewObject<USoundAttenuation>(this);
    Near->Attenuation.AttenuationShapeExtents = FVector(140, 0, 0);
    Near->Attenuation.FalloffDistance = 2200;

    // Пылинка перед игроком заранее собирает шейдер искр.
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        FBit B;
        B.Pos = Eye + View.Vector() * 200;
        B.Velocity = FVector(0, 0, 250);
        B.Rotation = FRotator::ZeroRotator;
        B.Color = FLinearColor::Black;
        B.Size = 0.05f;
        B.Life = 0.5f;
        Bits.Add(B);
    }
}

void AObolonFx::Tracer(FVector From, FVector To, FLinearColor Color)
{
    const float Distance = FVector::Dist(From, To);
    if (Distance < 50 || Bits.Num() >= ObolonFx::MaxBits) return;
    FBit B;
    B.Pos = From;
    B.Velocity = (To - From) / Distance * ObolonFx::TracerSpeed;
    B.Rotation = B.Velocity.Rotation();
    B.Color = Color;
    B.Distance = Distance;
    Bits.Add(B);
}

EObolonSurface AObolonFx::SurfaceOf(const FHitResult& Hit, bool bTarget)
{
    const UPrimitiveComponent* C = Hit.GetComponent();
    if (C)
    {
        if (C->ComponentHasTag(TEXT("Metal"))) return EObolonSurface::Metal;
        if (C->ComponentHasTag(TEXT("Wood"))) return EObolonSurface::Wood;
        if (C->ComponentHasTag(TEXT("Concrete"))) return EObolonSurface::Concrete;
    }
    if (bTarget) return EObolonSurface::Living;
    // Физический материал задан у предметов помещений: 1 бетон, 2 дерево, 3 металл, 4 плитка, 5 стекло, 6 линолеум, 7 ковёр, 8 мусор.
    if (const UPhysicalMaterial* M = Hit.PhysMaterial.Get())
    {
        if (M->SurfaceType == SurfaceType2) return EObolonSurface::Wood;
        if (M->SurfaceType == SurfaceType3) return EObolonSurface::Metal;
        if (M->SurfaceType != SurfaceType_Default) return EObolonSurface::Concrete;
    }
    if (Cast<IObolonMountable>(Hit.GetActor()) || Cast<IObolonVehicle>(Hit.GetActor())) return EObolonSurface::Metal;
    // У домов и уличных вещей физического материала нет: выручает имя обычного.
    const UMaterialInterface* Skin = C && C->GetNumMaterials() == 1 ? C->GetMaterial(0) : nullptr;
    if (Skin)
    {
        const FString Name = Skin->GetName();
        for (const TCHAR* W : {TEXT("Metal"), TEXT("Steel"), TEXT("Iron"), TEXT("Rust")}) if (Name.Contains(W)) return EObolonSurface::Metal;
        for (const TCHAR* W : {TEXT("Wood"), TEXT("Bark"), TEXT("Plank"), TEXT("Trunk")}) if (Name.Contains(W)) return EObolonSurface::Wood;
    }
    return EObolonSurface::Concrete;
}

void AObolonFx::Impact(const FHitResult& Hit, bool bTarget, bool bSound, bool bMark)
{
    const FVector N = Hit.ImpactNormal.IsNearlyZero() ? FVector::UpVector : FVector(Hit.ImpactNormal);
    const EObolonSurface Kind = LastSurface = SurfaceOf(Hit, bTarget);
    // Искры, крошка и их цвет: металл сыплет искрами, дерево — щепой, живое — красным.
    static const int32 Bright[] = {4, 8, 0, 9};
    static const FLinearColor Dust[] = {FLinearColor(.45f, .42f, .38f), FLinearColor(.3f, .3f, .32f), FLinearColor(.42f, .24f, .1f), FLinearColor(.5f, .05f, .03f)};
    const int32 K = int32(Kind);
    for (int32 I = 0; I < 9 && Bits.Num() < ObolonFx::MaxBits; ++I)
    {
        const bool bSpark = I < Bright[K]; // остальное — пыль и крошка
        FBit B;
        B.Pos = Hit.ImpactPoint + N * 2;
        B.Velocity = FMath::VRandCone(N, 1.f) * FMath::FRandRange(120.f, bSpark ? 620.f : 280.f);
        B.Rotation = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0);
        B.Color = !bSpark ? Dust[K] : Kind == EObolonSurface::Living ? FLinearColor(9, 1.6f, 0.4f) : FLinearColor(14, 8, 2);
        B.Size = FMath::FRandRange(1.f, bSpark ? 2.2f : 4.f);
        B.Stretch = Kind == EObolonSurface::Wood ? FMath::FRandRange(2.f, 4.f) : 1;
        B.Life = FMath::FRandRange(0.12f, 0.4f);
        Bits.Add(B);
    }
    if (bSound)
    {
        const int32 At = K * 3 + FMath::RandHelper(3);
        USoundBase* S = Hits.IsValidIndex(At) && Hits[At] ? Hits[At].Get() : ImpactSound.Get();
        if (S) UGameplayStatics::PlaySoundAtLocation(this, S, Hit.ImpactPoint, .7f, FMath::FRandRange(.93f, 1.07f), 0, Falloff, Few);
    }
    if (!bMark) return;
    if (!Hole || !Hit.GetComponent()) return;

    FRotator R = (-N).Rotation();
    R.Roll = FMath::FRandRange(0.f, 360.f);
    const float Size = FMath::FRandRange(3.5f, 5.f);
    UDecalComponent* D = UGameplayStatics::SpawnDecalAttached(Hole, FVector(8, Size, Size), Hit.GetComponent(), NAME_None, Hit.ImpactPoint, R, EAttachLocation::KeepWorldPosition, 30);
    if (!D) return;
    D->SetFadeScreenSize(0.001f);
    D->SetFadeOut(26, 4, false);
    Marks.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& M) { return !M.IsValid(); });
    if (Marks.Num() >= ObolonFx::MaxMarks)
    {
        Marks[0]->DestroyComponent();
        Marks.RemoveAt(0);
    }
    Marks.Add(D);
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
        Bits.Add(B);
    }
}

void AObolonFx::Smoke(FVector At, FVector Drift, float Size)
{
    if (Bits.Num() >= ObolonFx::MaxBits / 2) return; // дым не вытесняет трассеры и искры
    FBit B;
    B.Pos = At + FMath::VRand() * Size * .3f;
    B.Velocity = Drift + FMath::VRand() * 14 + FVector(0, 0, 40);
    B.Rotation = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0);
    const float Grey = FMath::FRandRange(.035f, .09f);
    B.Color = FLinearColor(Grey, Grey, Grey * 1.05f);
    B.Size = Size * FMath::FRandRange(.6f, 1.2f);
    B.Weight = -.04f;
    B.Life = FMath::FRandRange(.8f, 1.6f);
    Bits.Add(B);
}

void AObolonFx::Casing(FVector At, FVector Velocity, float Size)
{
    if (Bits.Num() >= ObolonFx::MaxBits / 2) return;
    FHitResult Floor;
    FBit B;
    B.Pos = At;
    B.Velocity = Velocity;
    B.Rotation = Velocity.Rotation();
    B.Color = FLinearColor(.62f, .38f, .1f);
    B.Size = Size * .42f;
    B.Stretch = 2.4f;
    B.Life = 1.6f;
    B.Spin = FRotator(FMath::FRandRange(500.f, 1100.f), FMath::FRandRange(-500.f, 500.f), 0);
    const FVector Fall = At + Velocity * .35f;
    B.Floor = GetWorld()->LineTraceSingleByChannel(Floor, Fall, Fall - FVector(0, 0, 300), ECC_Pawn) ? Floor.ImpactPoint.Z + B.Size * .5 : At.Z - 300;
    Bits.Add(B);
}

void AObolonFx::DropMagazine(FVector At, FRotator Turn, FVector Velocity)
{
    const int32 Was = Bits.Num();
    Casing(At, Velocity, 5.5f);
    if (Bits.Num() == Was) return;
    FBit& B = Bits.Last();
    B.Rotation = Turn;
    B.Color = FLinearColor(.002f, .002f, .002f);
    B.Stretch = 4;
    B.Life = 2.6f;
    B.Spin = FRotator(FMath::FRandRange(60.f, 150.f), FMath::FRandRange(-60.f, 60.f), 0);
}

void AObolonFx::Blast(FVector At, float Radius, USoundBase* Sound)
{
    FBit B;
    B.Pos = At + FVector(0, 0, 20);
    B.Velocity = FVector::ZeroVector;
    B.Rotation = FRotator(30, 45, 10);
    B.Color = FLinearColor(28, 13, 3);
    B.Size = FMath::Min(170.f, Radius * .28f);
    B.Weight = 0;
    B.Life = .09f;
    if (Bits.Num() < ObolonFx::MaxBits) Bits.Add(B);
    Sparks(At, FVector(0, 0, 900), 46);
    for (int32 I = 0; I < 14; ++I) Smoke(At + FMath::VRand() * 50, FMath::VRand() * 130 + FVector(0, 0, 60), 70);
    Glare->SetWorldLocation(At + FVector(0, 0, 60));
    Glare->SetVisibility(true);
    GlareLeft = .1f;
    FHitResult Ground;
    if (Hole && GetWorld()->LineTraceSingleByChannel(Ground, At + FVector(0, 0, 20), At - FVector(0, 0, 120), ECC_Visibility, FCollisionQueryParams(TEXT("ObolonScorch"), true)))
        if (UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(this, Hole, FVector(20, 80, 80), Ground.ImpactPoint, (-Ground.ImpactNormal).Rotation(), 30)) D->SetFadeOut(26, 4, false);
    Play(Sound, At, 1);
}

UAudioComponent* AObolonFx::Play(USoundBase* Sound, FVector At, float Volume, bool bNear, float Pitch)
{
    return Sound ? UGameplayStatics::SpawnSoundAtLocation(this, Sound, At, FRotator::ZeroRotator, Volume, Pitch * FMath::FRandRange(0.95f, 1.05f), 0, bNear ? Near : Falloff) : nullptr;
}

void AObolonFx::Tick(float Dt)
{
    Super::Tick(Dt);
    if (GlareLeft > 0 && (GlareLeft -= Dt) <= 0) Glare->SetVisibility(false);
    if (Bits.IsEmpty() && Mesh->GetInstanceCount() == 0) return;
    TArray<FTransform> Where;
    TArray<FLinearColor> Colors;
    for (int32 I = Bits.Num() - 1; I >= 0; --I)
    {
        FBit& B = Bits[I];
        B.Age += Dt;
        if (B.Distance > 0)
        {
            // Полоска света летит от дула до точки попадания.
            const float Head = FMath::Min(B.Distance, B.Age * ObolonFx::TracerSpeed), Tail = FMath::Max(0.f, B.Age * ObolonFx::TracerSpeed - ObolonFx::TracerLength);
            if (Tail >= B.Distance) { Bits.RemoveAtSwap(I); continue; }
            const FVector Dir = B.Velocity.GetSafeNormal();
            Where.Emplace(B.Rotation, B.Pos + Dir * (Head + Tail) / 2, FVector(Head - Tail, ObolonFx::TracerWidth, ObolonFx::TracerWidth) / 100);
        }
        else
        {
            if (B.Age >= B.Life) { Bits.RemoveAtSwap(I); continue; }
            B.Velocity.Z -= 980 * B.Weight * Dt;
            B.Pos += B.Velocity * Dt;
            const float Left = 1 - B.Age / B.Life, Now = B.Size / 100 * (B.Weight < 0 ? FMath::Sqrt(FMath::Max(0.f, FMath::Sin(PI * Left))) : Left); // дым сперва растёт
            if (!B.Spin.IsZero())
            {
                B.Rotation += B.Spin * Dt;
                if (B.Pos.Z < B.Floor && B.Velocity.Z < 0)
                {
                    B.Pos.Z = B.Floor;
                    if (B.Velocity.Z < -120 && Clinks.Num()) if (USoundBase* S = Clinks[FMath::RandHelper(Clinks.Num())]) UGameplayStatics::PlaySoundAtLocation(this, S, B.Pos, .25f, FMath::FRandRange(.9f, 1.1f), 0, Near, Few);
                    B.Velocity = B.Velocity * FVector(.4, .4, -.35);
                    B.Spin = B.Velocity.Z > 40 ? B.Spin * .5f : FRotator(0, .01f, 0);
                    B.Rotation.Pitch = 0;
                }
                Where.Emplace(B.Rotation, B.Pos, FVector(B.Stretch, 1, 1) * B.Size / 100);
                Colors.Add(B.Color);
                continue;
            }
            if (B.Stretch > 1) B.Rotation = B.Velocity.Rotation();
            Where.Emplace(B.Rotation, B.Pos, FVector(Now * B.Stretch, Now, Now));
        }
        Colors.Add(B.Color);
    }
    Mesh->ClearInstances();
    Mesh->AddInstances(Where, false, true, false);
    for (int32 I = 0; I < Colors.Num(); ++I)
    {
        const float RGB[] = {Colors[I].R, Colors[I].G, Colors[I].B};
        Mesh->SetCustomData(I, MakeArrayView(RGB, 3), I == Colors.Num() - 1);
    }
}
