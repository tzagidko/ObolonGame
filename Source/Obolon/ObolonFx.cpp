#include "ObolonFx.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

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

void AObolonFx::Impact(const FHitResult& Hit, bool bTarget, bool bSound)
{
    const FVector N = Hit.ImpactNormal;
    for (int32 I = 0; I < 9 && Bits.Num() < ObolonFx::MaxBits; ++I)
    {
        const bool bSpark = bTarget || I < 4; // остальное — пыль и крошка
        FBit B;
        B.Pos = Hit.ImpactPoint + N * 2;
        B.Velocity = FMath::VRandCone(N, 1.f) * FMath::FRandRange(120.f, bSpark ? 620.f : 280.f);
        B.Rotation = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0);
        B.Color = bTarget ? FLinearColor(9, 1.6f, 0.4f) : bSpark ? FLinearColor(14, 8, 2) : FLinearColor(0.45f, 0.42f, 0.38f);
        B.Size = FMath::FRandRange(1.f, bSpark ? 2.2f : 4.f);
        B.Life = FMath::FRandRange(0.12f, 0.4f);
        Bits.Add(B);
    }
    if (bSound) Play(ImpactSound, Hit.ImpactPoint, 0.7f);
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

void AObolonFx::Play(USoundBase* Sound, FVector At, float Volume, bool bNear)
{
    if (Sound) UGameplayStatics::PlaySoundAtLocation(this, Sound, At, Volume, FMath::FRandRange(0.95f, 1.05f), 0, bNear ? Near : Falloff);
}

void AObolonFx::Tick(float Dt)
{
    Super::Tick(Dt);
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
