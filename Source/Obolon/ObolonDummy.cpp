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
    Body = Part(TEXT("Body"), Cylinder.Object, 68, FVector(50, 50, 160)); // чуть уходит в землю, чтобы не висеть на неровностях
    Head = Part(TEXT("Head"), Sphere.Object, 163, FVector(32, 32, 34));
    Head->ComponentTags.Add(TEXT("Head"));
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
    Label->SetupAttachment(RootComponent);
    Label->SetRelativeLocation(FVector(0, 0, 205));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(36);
    Label->SetText(FText::FromString(TEXT("100")));
    Stats = CreateDefaultSubobject<UObolonStats>(TEXT("Stats"));
    Combat = CreateDefaultSubobject<UObolonCombatComponent>(TEXT("Combat"));
    Combat->bEffects = false; // деревянная: ни крови, ни оглушения
}

void AObolonDummy::BeginPlay()
{
    Super::BeginPlay();
    Stats->OnHealthChanged.AddDynamic(this, &AObolonDummy::ShowHealth);
    Stats->OnDied.AddDynamic(this, &AObolonDummy::Fall);
}

void AObolonDummy::ShowHealth(float Value, float)
{
    Label->SetText(FText::AsNumber(FMath::CeilToInt(Value)));
}

void AObolonDummy::Fall()
{
    // Лежащая мишень не должна толкать игрока.
    for (UStaticMeshComponent* C : {Body.Get(), Head.Get()}) C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    Figure->SetRelativeLocationAndRotation(FVector(0, 0, 25), FRotator(90, 0, 0));
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonDummy::Restore, 3);
}

void AObolonDummy::Restore()
{
    GetWorldTimerManager().ClearTimer(Timer);
    for (UStaticMeshComponent* C : {Body.Get(), Head.Get()}) C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
    Stats->Refill();
}

void AObolonDummy::OnUsed_Implementation(AActor*) { Restore(); }

void AObolonDummy::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    D.DisplayName = FText::FromString(TEXT("Мишень"));
    ObolonUse::Fill(D, TEXT("Dummy.Repair"), EObolonInteractionType::Repair, FText::FromString(TEXT("Починить")));
}
