#include "ObolonCheckpoint.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonInteractPrivate.h"
#include "ObolonPen.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

using namespace ObolonObj;

UObolonCheckpointSubsystem* UObolonCheckpointSubsystem::Get(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UObolonCheckpointSubsystem>() : nullptr;
}

bool UObolonCheckpointSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const UWorld* World = Cast<UWorld>(Outer);
    return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld();
}

FString UObolonCheckpointSubsystem::SlotName() { return AObolonPlayer::GetSlot() + TEXT("_Checkpoint"); }
bool UObolonCheckpointSubsystem::Has() const { return UGameplayStatics::DoesSaveGameExist(SlotName(), 0); }

bool UObolonCheckpointSubsystem::Reach(FName Id, const FText& Title, bool bQuiet)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P || bWaiting || !P->SaveTo(SlotName(), Id, Title, bQuiet)) return false;
    Last = Id;
    Name = Title;
    At = GetWorld()->GetTimeSeconds();
    ++Count;
    return true;
}

bool UObolonCheckpointSubsystem::Load()
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (!P || !P->LoadFrom(SlotName())) return false;
    Finish();
    return true;
}

bool UObolonCheckpointSubsystem::PlayerDied(AObolonPlayer* P)
{
    if (!P || !AObolonCity::Get(this)) return false; // испытательная карта: возрождение на месте, как раньше
    if (bWaiting) return true;
    bWaiting = true;
    DiedAt = GetWorld()->GetTimeSeconds();
    if (!Screen) Screen = UObolonDeathWidget::Make(P);
    if (!Screen) return true;
    Screen->Rows.Reset();
    if (Has())
    {
        const float Ago = float(GetWorld()->GetTimeSeconds() - At);
        FString Text = TEXT("Загрузить контрольную точку");
        if (!Name.IsEmpty()) Text += TEXT(": ") + Name.ToString();
        if (Count) Text += Ago < 60 ? FString::Printf(TEXT(" — %.0f с назад"), Ago) : FString::Printf(TEXT(" — %.0f мин назад"), Ago / 60);
        Screen->Rows.Add({TEXT("E"), Text});
    }
    if (UGameplayStatics::DoesSaveGameExist(AObolonPlayer::GetSlot(), 0)) Screen->Rows.Add({TEXT("F7"), TEXT("Загрузить сохранение")});
    Screen->Rows.Add({TEXT("R"), TEXT("Очнуться у метро «Мінська»")});
    Screen->Reason.Reset();
    if (const auto* Who = Cast<AObolonCharacter>(P->GetPawn()))
    {
        const FObolonDamageReport& R = Who->Combat->GetLast();
        switch (GetWorld()->GetTimeSeconds() - R.Time < 6 ? R.Kind : EObolonDamageKind::Other)
        {
        case EObolonDamageKind::Bleeding: Screen->Reason = TEXT("Кровотечение. Бинт или аптечка остановили бы его."); break;
        case EObolonDamageKind::Blast: Screen->Reason = TEXT("Взрыв."); break;
        case EObolonDamageKind::Fall: Screen->Reason = TEXT("Падение."); break;
        case EObolonDamageKind::Bullet: case EObolonDamageKind::Pellet: Screen->Reason = R.Zone == EObolonHitZone::Head ? TEXT("Пуля в голову.") : TEXT("Огнестрельная рана."); break;
        case EObolonDamageKind::Blade: case EObolonDamageKind::Blunt: Screen->Reason = TEXT("Ближний бой."); break;
        default: break;
        }
    }
    Screen->bShow = true;
    return true;
}

void UObolonCheckpointSubsystem::Run(AObolonPlayer* P)
{
    if (!bWaiting || !P) return;
    if (GetWorld()->GetTimeSeconds() - DiedAt < .3) return; // то, что нажимали в бою, выбором не считается
    const auto& Set = UObolonInteractionSettings::Get();
    if ((Set.JustPressed(P, Set.InteractKeys) || P->WasInputKeyJustPressed(EKeys::Enter)) && Load()) return;
    if (P->WasInputKeyJustPressed(EKeys::F7) && P->LoadGame()) { Finish(); return; }
    if (P->WasInputKeyJustPressed(EKeys::R) || Set.JustPressed(P, Set.AlternateKeys)) Restart(P);
}

void UObolonCheckpointSubsystem::Restart(AObolonPlayer* P)
{
    if (P) P->Revive();
    Finish();
}

void UObolonCheckpointSubsystem::Finish()
{
    bWaiting = false;
    if (Screen) Screen->bShow = false;
}

// ---------------------------------------------------------------- Точка

AObolonCheckpoint::AObolonCheckpoint()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    RootComponent = Body;
    Solid(Body);
    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    Light->SetupAttachment(Body);
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetIntensity(1.6f);
    Light->SetAttenuationRadius(420);
    Light->SetLightColor(FLinearColor(1, .72f, .38f));
    Light->SetCastShadows(false);
    Light->SetVisibility(false);
    Zone = CreateDefaultSubobject<USphereComponent>(TEXT("Zone"));
    Zone->SetupAttachment(Body);
    Zone->SetSphereRadius(260);
    Zone->SetCollisionProfileName(TEXT("Trigger"));
    Zone->SetCanEverAffectNavigation(false);
}

void AObolonCheckpoint::Setup(const FObolonCellObject& O)
{
    PointID = O.ObjectId;
    SetBody(this, Body, O.Param(TEXT("Mesh")));
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Привал")));
    const float R = O.Number(TEXT("Radius"), 260);
    Zone->SetSphereRadius(FMath::Max(1.f, R));
    if (R <= 0) Zone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Light->SetRelativeLocation(VectorOf(O.Param(TEXT("LightAt"), TEXT("0 0 30"))));
}

void AObolonCheckpoint::BeginPlay()
{
    Super::BeginPlay();
    Zone->OnComponentBeginOverlap.AddDynamic(this, &AObolonCheckpoint::Near);
    Show();
}

void AObolonCheckpoint::Show()
{
    const auto* Points = UObolonCheckpointSubsystem::Get(this);
    const bool bLit = Points && Points->GetLast() == PointID;
    Light->SetVisibility(bLit);
    Body->SetOverlayMaterial(bLit ? MaterialOf(TEXT("MI_LampWarm")) : nullptr);
}

void AObolonCheckpoint::Near(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    const APawn* P = Cast<APawn>(Other);
    if (!P || !P->IsPlayerControlled() || GetWorldTimerManager().IsTimerActive(Timer)) return;
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonCheckpoint::Try, 1, true, .4f);
}

void AObolonCheckpoint::Try()
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const APawn* P = PC ? PC->GetPawn() : nullptr;
    const auto* Watch = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    if (!P || FVector::Dist(P->GetActorLocation(), GetActorLocation()) > Zone->GetScaledSphereRadius() + 150) { GetWorldTimerManager().ClearTimer(Timer); return; }
    // Ушёл недалеко и вернулся: ту же минуту второй раз не пишем.
    if (GetWorld()->GetTimeSeconds() - SavedAt < 60) { GetWorldTimerManager().ClearTimer(Timer); return; }
    if ((Watch && Watch->GetAlert() >= EObolonAlert::Searching) || !Save(true)) return;
    GetWorldTimerManager().ClearTimer(Timer);
}

bool AObolonCheckpoint::Save(bool bQuiet)
{
    auto* Points = UObolonCheckpointSubsystem::Get(this);
    if (!Points || !Points->Reach(PointID, Title, bQuiet)) return false;
    SavedAt = GetWorld()->GetTimeSeconds();
    Say(this, FText::FromString(TEXT("Контрольная точка: ") + Title.ToString()));
    ObolonState::Play(this, TEXT("Switch"), .5f);
    // Прежняя гаснет: видно, куда вернёшься.
    for (TActorIterator<AObolonCheckpoint> It(GetWorld()); It; ++It) It->Show();
    return true;
}

void AObolonCheckpoint::GetInteractionData(const AActor*, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, PointID, Title, S.PrioritySwitch, S.UsualDistance);
    ObolonUse::Fill(D, TEXT("Checkpoint.Save"), EObolonInteractionType::Use, T(TEXT("Сохранить у фонаря")));
}

void AObolonCheckpoint::GetHighlightParts(TArray<UMeshComponent*>& Parts) const { Parts.Add(Body); }

void AObolonCheckpoint::OnUsed_Implementation(AActor*)
{
    const auto* Watch = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    if (Watch && Watch->GetAlert() >= EObolonAlert::Alarmed) { Say(this, T(TEXT("Не сейчас: рядом бой"))); ObolonState::Play(this, TEXT("Deny"), .5f); return; }
    if (!Save(false)) Say(this, T(TEXT("Сейчас сохранить нельзя")));
}

// ---------------------------------------------------------------- Экран смерти

UObolonDeathWidget* UObolonDeathWidget::Make(APlayerController* Owner) { return ObolonPen::Create<UObolonDeathWidget>(Owner, TEXT("/Game/Weapons/UI/WBP_Death.WBP_Death_C"), 20); }

void UObolonDeathWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt);
    Fade = FMath::FInterpConstantTo(Fade, bShow ? 1.f : 0.f, FMath::Min(Dt, .05f), bShow ? 1.6f : 4);
}

int32 UObolonDeathWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    using namespace ObolonPen;
    Layer = Super::NativePaint(Args, Geo, Cull, Out, Layer, Style, bEnabled);
    if (Fade <= 0) return Layer;
    const FPoint Size(Geo.GetLocalSize());
    const float S = FMath::Min(Size.Y / 1080, Size.X / 1500);
    const FColor Ink(12, 11, 14), Bone(236, 226, 205), Blood(178, 38, 32), Amber(235, 161, 56);
    FPen Pen{Out, Geo, Layer + 1, Fade};
    Pen.Box(FPoint(0, 0), Size, Ink, .62f);
    // Рваная полоса поперёк экрана, как мазок кистью.
    const float Mid = Size.Y * .42f, H = 118 * S;
    TArray<FPoint> Band;
    for (int32 I = 0; I <= 24; ++I) Band.Add(FPoint(Size.X * I / 24, Mid - H * (.5f + .07f * FMath::Sin(I * 2.7f))));
    for (int32 I = 24; I >= 0; --I) Band.Add(FPoint(Size.X * I / 24, Mid + H * (.5f + .07f * FMath::Sin(I * 1.9f + 1))));
    // Веер из угла годится только для выпуклой фигуры: полоса складывается из столбиков.
    ++Pen.Layer;
    for (int32 I = 0; I < 24; ++I) Pen.Fill({Band[I], Band[I + 1], Band[48 - I], Band[49 - I]}, Blood, .86f);
    ++Pen.Layer;
    const FSlateFontInfo Big = Pen.Font(TEXT("Bold"), 46 * S, Ink, FMath::RoundToInt(4 * S)), Small = Pen.Font(TEXT("Bold"), 17 * S, Ink, FMath::RoundToInt(2 * S));
    const FString Head = TEXT("ВЫ ПОГИБЛИ");
    Pen.Text(Head, FPoint((Size.X - FPen::Measure(Head, Big).X) / 2, Mid - 42 * S), Big, Bone);
    if (!Reason.IsEmpty()) Pen.Text(Reason, FPoint((Size.X - FPen::Measure(Reason, Small).X) / 2, Mid + 72 * S), Small, Bone);
    float Y = Mid + 150 * S;
    for (const FRow& R : Rows)
    {
        const float W = FPen::Measure(R.Text, Small).X, K = FMath::Max(38 * S, FPen::Measure(R.Key, Small).X + 20 * S), X = (Size.X - W - K - 16 * S) / 2;
        Pen.Fill(Shard(FPoint(X, Y), FPoint(K, 36 * S), 6 * S), Amber);
        Pen.Line(Shard(FPoint(X, Y), FPoint(K, 36 * S), 6 * S), Ink, 2.5f * S, true);
        ++Pen.Layer;
        Pen.Text(R.Key, FPoint(X + (K - FPen::Measure(R.Key, Small).X) / 2, Y + 5 * S), Small, Bone);
        Pen.Text(R.Text, FPoint(X + K + 16 * S, Y + 5 * S), Small, Bone);
        Y += 50 * S;
    }
    return Pen.Layer;
}
