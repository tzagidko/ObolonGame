#include "ObolonHome.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonInteractPrivate.h"
#include "ObolonInterior.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace ObolonObj;

bool UObolonHomeSettings::StartsHere(const UObject* Context)
{
    const auto& S = Get();
    const AObolonCity* City = AObolonCity::Get(Context);
    const auto* Rooms = UObolonInteriorSubsystem::Get(Context);
    if (!City || !City->IsLoaded() || !Rooms || Rooms->InteriorAt(S.Feet + FVector(0, 0, 90)).IsNone()) return false;
    FString Asked;
    if (FParse::Value(FCommandLine::Get(), TEXT("ObolonStart="), Asked)) return Asked.Equals(TEXT("Home"), ESearchCase::IgnoreCase);
    return S.bStartAtHome && !FString(FCommandLine::Get()).Contains(TEXT("-Obolon"));
}

// ---------------------------------------------------------------- Подоконник

AObolonRail::AObolonRail()
{
    PrimaryActorTick.bCanEverTick = false;
    Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
    RootComponent = Trigger;
}

void AObolonRail::Setup(const FObolonCellObject& O)
{
    RailID = O.ObjectId;
    Title = FText::FromString(O.Param(TEXT("Name"), TEXT("Перила")));
    bSeat = O.Number(TEXT("Seat")) != 0;
    Stand = O.Number(TEXT("Stand"), bSeat ? -24 : Stand); // перед лавкой, а не за ней
    if (bSeat) Half = FMath::Max(6.f, float(O.Number(TEXT("SizeY"), 40)) - 28);
    Trigger->SetBoxExtent(FVector(O.Number(TEXT("SizeX"), 12), O.Number(TEXT("SizeY"), 40), O.Number(TEXT("SizeZ"), 6)));
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    ObolonUse::Mark(Trigger);
}

void AObolonRail::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    Base(D, RailID, Title, S.PriorityRest, S.UsualDistance);
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    const bool bOn = Who && Who->IsLeaning();
    ObolonUse::Fill(D, bOn ? TEXT("Rail.Leave") : TEXT("Rail.Lean"), EObolonInteractionType::Use, T(bSeat ? (bOn ? TEXT("Встать") : TEXT("Сесть")) : bOn ? TEXT("Отойти") : TEXT("Облокотиться")));
}

void AObolonRail::OnUsed_Implementation(AActor* User)
{
    AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    if (!Who) return;
    if (Who->IsLeaning()) Who->StopLean(); else Who->LeanOn(this);
}
