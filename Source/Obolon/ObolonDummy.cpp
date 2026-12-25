#include "ObolonDummy.h"
#include "ObolonCombat.h"
#include "ObolonStats.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AObolonDummy::AObolonDummy()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false; // работает только во время реакции
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Feet")));
    Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
    Figure->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto Part = [this](const TCHAR* Name, UStaticMesh* Mesh, float Z, FVector Size)
    {
        UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        C->SetupAttachment(Figure);
        C->SetRelativeLocation(FVector(0, 0, Z));
        C->SetRelativeScale3D(Size / 100);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        ObolonUse::Mark(C);
        C->SetStaticMesh(Mesh);
        return C;
    };
    Body = Part(TEXT("Body"), Cylinder.Object, 101, FVector(50, 50, 94));
    Body->ComponentTags.Add(TEXT("Torso"));
    Head = Part(TEXT("Head"), Sphere.Object, 163, FVector(32, 32, 34));
    Head->ComponentTags.Add(TEXT("Head"));
    for (int32 I = 0; I < 4; ++I)
    {
        static const TCHAR* Names[] = {TEXT("ArmL"), TEXT("ArmR"), TEXT("LegL"), TEXT("LegR")};
        const bool bArm = I < 2;
        UStaticMeshComponent* C = Part(Names[I], Cylinder.Object, bArm ? 108 : 21, bArm ? FVector(12, 12, 62) : FVector(17, 17, 66)); // ноги чуть уходят в землю, чтобы не висеть на неровностях
        C->SetRelativeLocation(FVector(0, (I % 2 ? 1 : -1) * (bArm ? 33 : 12), C->GetRelativeLocation().Z));
        C->ComponentTags.Add(bArm ? TEXT("Arm") : TEXT("Leg"));
        Limbs.Add(C);
    }
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
    Label->SetupAttachment(RootComponent);
    Label->SetRelativeLocation(FVector(0, 0, 205));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(36);
    Label->SetText(FText::FromString(TEXT("100")));
    Stats = CreateDefaultSubobject<UObolonStats>(TEXT("Stats"));
    Combat = CreateDefaultSubobject<UObolonCombatComponent>(TEXT("Combat"));
    Status = CreateDefaultSubobject<UObolonStatusEffectComponent>(TEXT("Status"));
}

void AObolonDummy::BeginPlay()
{
    Super::BeginPlay();
    Stats->OnHealthChanged.AddDynamic(this, &AObolonDummy::ShowHealth);
    Stats->OnDied.AddDynamic(this, &AObolonDummy::Fall);
    Combat->OnWounded.AddUObject(this, &AObolonDummy::React);
}

void AObolonDummy::ShowHealth(float Value, float)
{
    Label->SetText(FText::AsNumber(FMath::CeilToInt(Value)));
}

// Лежащая мишень не должна толкать игрока.
void AObolonDummy::Solid(bool bOn)
{
    TArray<UStaticMeshComponent*> All = {Body.Get(), Head.Get()};
    for (UStaticMeshComponent* C : Limbs) All.Add(C);
    for (UStaticMeshComponent* C : All) C->SetCollisionResponseToChannel(ECC_Pawn, bOn ? ECR_Block : ECR_Ignore);
}

void AObolonDummy::React(const FObolonWound& Wound)
{
    if (Wound.bKill) return; // падение — отдельная реакция
    Flinch.Hit(Wound, GetActorTransform());
    SetActorTickEnabled(true);
}

void AObolonDummy::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Stats->IsDead()) { SetActorTickEnabled(false); return; }
    const bool bGoes = Flinch.Step(Dt);
    Figure->SetRelativeLocationAndRotation(Flinch.GetShift(), FRotator(-Flinch.GetLean().X, Flinch.GetTwist(), Flinch.GetLean().Y));
    if (!bGoes) SetActorTickEnabled(false);
}

void AObolonDummy::Fall()
{
    Solid(false);
    Flinch.Reset();
    Figure->SetRelativeLocationAndRotation(FVector(0, 0, 25), FRotator(90, 0, 0));
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonDummy::Restore, 3);
}

void AObolonDummy::Restore()
{
    GetWorldTimerManager().ClearTimer(Timer);
    Solid(true);
    Flinch.Reset();
    Status->Stop();
    Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
    Stats->Refill();
}

void AObolonDummy::OnUsed_Implementation(AActor*) { Restore(); }

void AObolonDummy::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    D.DisplayName = FText::FromString(TEXT("Мишень"));
    ObolonUse::Fill(D, TEXT("Dummy.Repair"), EObolonInteractionType::Repair, FText::FromString(TEXT("Починить")));
}
