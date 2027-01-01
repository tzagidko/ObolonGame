#include "ObolonInteraction.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonMountComponent.h"
#include "ObolonMedicine.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "ObolonInteraction"

// ---------------------------------------------------------------- Клавиши

FText UObolonInteractionSettings::KeyText(const TArray<FKey>& Keys, bool bGamepad)
{
    for (const FKey& K : Keys) if (K.IsGamepadKey() == bGamepad) return K.GetDisplayName(false);
    return Keys.Num() ? Keys[0].GetDisplayName(false) : FText();
}

bool UObolonInteractionSettings::JustPressed(const APlayerController* PC, const TArray<FKey>& Keys)
{
    for (const FKey& K : Keys) if (PC && PC->WasInputKeyJustPressed(K)) return true;
    return false;
}

// ---------------------------------------------------------------- Описание действия

void ObolonUse::Mark(UPrimitiveComponent* C, bool bSolid)
{
    C->SetCollisionResponseToChannel(Ray, bSolid ? ECR_Block : ECR_Ignore);
    C->SetCollisionResponseToChannel(Target, ECR_Overlap);
}

void ObolonUse::Fill(FObolonInteractionData& D, const TCHAR* Id, EObolonInteractionType Type, const FText& Action, float Hold)
{
    D.InteractionID = Id;
    D.InteractionType = Type;
    D.ActionText = Action;
    D.Duration = Hold;
    D.bRequiresHold = Hold > 0;
    D.bEnabled = true;
}

void ObolonUse::Deny(FObolonInteractionData& D, const FText& Why, FName Item)
{
    D.bEnabled = false;
    D.FailureText = Why;
    D.RequiredItemID = Item;
    D.Duration = 0;
    D.bRequiresHold = false;
}

bool ObolonUse::Describe(const AActor* Actor, const AActor* User, FObolonInteractionData& Data)
{
    if (!IsValid(Actor) || Actor->IsHidden() || Actor->IsActorBeingDestroyed()) return false;
    Data.MaxDistance = UObolonInteractionSettings::Get().UsualDistance;
    if (const IObolonUsable* U = Cast<IObolonUsable>(Actor)) U->GetInteractionData(User, Data);
    else if (Actor->Implements<UObolonUsable>()) Fill(Data, TEXT("Use"), EObolonInteractionType::Use, LOCTEXT("Use", "Использовать"));
    else return false;
    // Имя в реестре мира стоит первой меткой актора.
    if (Data.ObjectID.IsNone() && Actor->Tags.Num()) Data.ObjectID = Actor->Tags[0];
    return Data.InteractionType != EObolonInteractionType::None || !Data.FailureText.IsEmpty();
}

// Старые объекты: подсказка этапа 2 превращается в полные данные.
void IObolonUsable::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    using T = EObolonInteractionType;
    const EObolonPrompt P = GetPrompt(User, D.DisplayName);
    const FText Word = ObolonText::Prompt(P);
    switch (P)
    {
    case EObolonPrompt::None:
        if (D.DisplayName.IsEmpty()) ObolonUse::Fill(D, TEXT("Use"), T::Use, LOCTEXT("Use", "Использовать"));
        else ObolonUse::Deny(D, D.DisplayName);
        break;
    case EObolonPrompt::Locked: case EObolonPrompt::Blocked: case EObolonPrompt::NeedKey: case EObolonPrompt::NoPower: case EObolonPrompt::Loading:
        ObolonUse::Fill(D, TEXT("Use"), T::Use, FText()); ObolonUse::Deny(D, Word); break;
    case EObolonPrompt::Enter: ObolonUse::Fill(D, TEXT("Enter"), T::Enter, Word); break;
    case EObolonPrompt::Exit: ObolonUse::Fill(D, TEXT("Exit"), T::Exit, Word); break;
    case EObolonPrompt::Open: ObolonUse::Fill(D, TEXT("Open"), T::Open, Word); break;
    case EObolonPrompt::Close: ObolonUse::Fill(D, TEXT("Close"), T::Close, Word); break;
    case EObolonPrompt::Inspect: ObolonUse::Fill(D, TEXT("Inspect"), T::Inspect, Word); break;
    case EObolonPrompt::Take: ObolonUse::Fill(D, TEXT("Take"), T::Pickup, Word); break;
    case EObolonPrompt::SwitchOn: ObolonUse::Fill(D, TEXT("SwitchOn"), T::SwitchOn, Word); break;
    case EObolonPrompt::SwitchOff: ObolonUse::Fill(D, TEXT("SwitchOff"), T::SwitchOff, Word); break;
    default: ObolonUse::Fill(D, TEXT("Climb"), T::Climb, Word); break;
    }
}

void IObolonUsable::FillCard(const AActor* User, FObolonCard& Card) const
{
    FObolonInteractionData D;
    GetInteractionData(User, D);
    Card.Name = D.DisplayName;
    Card.State = D.Details;
    if (D.InteractionType == EObolonInteractionType::None) return;
    // Запертое: слово действия пустое, показывается причина.
    Card.Add(TEXT("Main"), D.InteractionType, D.ActionText.IsEmpty() ? LOCTEXT("Use", "Использовать") : D.ActionText, D.bEnabled ? FText() : D.FailureText);
    if (!D.AlternateText.IsEmpty()) Card.Add(TEXT("Alternate"), EObolonInteractionType::Use, D.AlternateText);
}

bool ObolonUse::FillCard(const AActor* Actor, const AActor* User, FObolonCard& Card)
{
    FObolonInteractionData D;
    if (!Describe(Actor, User, D)) return false;
    const IObolonUsable* U = Cast<IObolonUsable>(Actor);
    if (U && !U->HasCard()) return false;
    Card = FObolonCard();
    if (U) U->FillCard(User, Card); else Card.Add(TEXT("Main"), D.InteractionType, D.ActionText);
    if (Card.Name.IsEmpty()) Card.Name = D.DisplayName;
    return Card.Actions.Num() > 0;
}

void IObolonUsable::Interact(AActor* User) { Execute_OnUsed(_getUObject(), User); }

void IObolonUsable::RefuseInteraction(AActor*) { if (const AActor* Me = Cast<AActor>(_getUObject())) ObolonState::Play(Me, TEXT("Deny"), .5f); }

void IObolonUsable::GetHighlightParts(TArray<UMeshComponent*>& Parts) const
{
    if (const AActor* Me = Cast<AActor>(_getUObject())) Me->GetComponents(Parts);
}

// ---------------------------------------------------------------- Компонент

UObolonInteractionComponent::UObolonInteractionComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics; // после CameraArm: камера и персонаж уже на своих местах
}

UObolonInteractionComponent* UObolonInteractionComponent::Get(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    const APlayerController* P = World ? World->GetFirstPlayerController() : nullptr;
    const APawn* Pawn = P ? P->GetPawn() : nullptr;
    return Pawn ? Pawn->FindComponentByClass<UObolonInteractionComponent>() : nullptr;
}

void UObolonInteractionComponent::BeginPlay()
{
    Super::BeginPlay();
    Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Obolon/Interaction/M_InteractHighlight.M_InteractHighlight"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (const auto* Who = Cast<AObolonCharacter>(GetOwner()))
    {
        LastHealth = Who->Stats->GetHealth();
        Who->Stats->OnHealthChanged.AddDynamic(this, &UObolonInteractionComponent::Hurt);
    }
}

void UObolonInteractionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsInteracting()) CancelInteraction(EObolonInteractionCancel::PlayerState);
    ClearFocusedObject();
    Super::EndPlay(Reason);
}

void UObolonInteractionComponent::Hurt(float Value, float)
{
    if (Value < LastHealth) HurtAt = GetWorld()->GetTimeSeconds();
    if (Value < LastHealth && UObolonInteractionSettings::Get().bCancelOnDamage && IsInteracting()) CancelInteraction(EObolonInteractionCancel::Damage);
    LastHealth = Value;
}

bool UObolonInteractionComponent::PlayerIsFree() const
{
    const auto* Who = Cast<AObolonCharacter>(GetOwner());
    if (!Who || Who->IsHidden() || !Who->IsPlayerControlled() || Who->Stats->IsDead() || !Who->Mount->IsOnFoot()) return false;
    const AObolonCity* City = AObolonCity::Get(this);
    return !City || !City->IsHolding(); // во время переноса мир вокруг ещё собирается
}

bool UObolonInteractionComponent::Look(FVector& From, FVector& Dir) const
{
    const auto* Who = Cast<AObolonCharacter>(GetOwner());
    if (!Who) return false;
    Who->GetLookRay(From, Dir);
    return true;
}

double UObolonInteractionComponent::DistanceTo(const FVector& Point) const
{
    const auto* Who = CastChecked<AObolonCharacter>(GetOwner());
    const FVector L = Who->GetActorLocation();
    const double Feet = L.Z - Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Eye = Who->GetPawnViewLocation().Z;
    return FVector::Dist(FVector(L.X, L.Y, FMath::Clamp(Point.Z, Feet, FMath::Max(Feet, Eye))), Point);
}

// Преграды — от глаз героя, а не от камеры: выглянув камерой из-за угла, до двери не дотянуться.
bool UObolonInteractionComponent::Sees(const AActor* Object, const FVector& Point) const
{
    const FVector From = CastChecked<APawn>(GetOwner())->GetPawnViewLocation();
    ++Traces;
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonSee"), false, GetOwner());
    if (!GetWorld()->LineTraceSingleByChannel(Hit, From, Point, ObolonUse::Ray, Q)) return true;
    for (const AActor* A = Hit.GetActor(); A; A = A->GetAttachParentActor()) if (A == Object) return true;
    return FVector::DistSquared(Hit.ImpactPoint, Point) < 9; // точка лежит на самой преграде: предмет на столе
}

void UObolonInteractionComponent::Search(FFound& Best) const
{
    const auto& S = UObolonInteractionSettings::Get();
    FVector From, Dir;
    if (!PlayerIsFree() || !Look(From, Dir)) return;
    const AActor* Me = GetOwner();
    TSet<const AActor*, DefaultKeyFuncs<const AActor*>, TInlineSetAllocator<16>> Seen;

    auto Consider = [&](AActor* A, const UPrimitiveComponent* C, FVector Point, bool bDirect)
    {
        while (A && !A->Implements<UObolonUsable>()) A = A->GetAttachParentActor();
        bool bKnown = false;
        if (A) Seen.Add(A, &bKnown);
        if (!A || bKnown || A == Me) return;
        FFound F;
        F.Actor = A;
        F.bDirect = bDirect;
        if (!ObolonUse::Describe(A, Me, F.Data) || !F.Data.IsShown()) return;
        double Off = 0;
        if (!bDirect && C)
        {
            // Ближайшая к лучу точка объекта.
            const FBox B = C->Bounds.GetBox();
            const FVector On = From + Dir * FMath::Clamp((C->Bounds.Origin - From) | Dir, 0., S.SearchDistance + 150.);
            Point = B.GetClosestPointTo(On);
            Off = FMath::PointDistToLine(Point, Dir, From);
        }
        if (const IObolonUsable* U = Cast<IObolonUsable>(A)) F.Point = U->GetInteractionPoint(Point); else F.Point = Point;
        const double D = DistanceTo(F.Point);
        if (D > F.Data.MaxDistance) return;
        if (F.Data.bRequiresLineOfSight && !Sees(A, F.Point))
        {
            if (!bDirect || F.Point == Point || !Sees(A, Point)) return;
            F.Point = Point; // середины не видно, а место под прицелом видно
        }
        F.Score = .5f * F.Data.Priority / 100 + .6f * FMath::Max(0., 1 - Off / (2 * S.SphereRadius)) + .25f * (1 - D / FMath::Max(1.f, F.Data.MaxDistance)) + (bDirect ? .6f : 0) + (F.Data.bEnabled ? .15f : 0)
            + (C && C->Bounds.SphereRadius < 28 ? .1f : 0) + (A == Focus.Get() ? S.Stickiness : 0);
        if (!Best.Actor || F.Score > Best.Score) Best = MoveTemp(F);
    };

    // Луч начинается у плеча или над головой, а не в глазах: на столько он и длиннее. Дальше руки всё равно не достать — это проверяет DistanceTo.
    const double Long = S.SearchDistance + FVector::Dist(From, CastChecked<APawn>(Me)->GetPawnViewLocation());
    ++Traces;
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonUse"), false, Me);
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * Long, ObolonUse::Ray, Q);
    if (bHit) Consider(Hit.GetActor(), Hit.GetComponent(), Hit.ImpactPoint, true);
    // Сфера помогает попасть по мелочи рядом с прицелом. Дальше преграды под прицелом она не идёт.
    ++Traces;
    TArray<FHitResult> Near;
    const double Reach = bHit ? FMath::Min(Long, double(Hit.Distance + S.SphereRadius)) : Long;
    GetWorld()->SweepMultiByChannel(Near, From, From + Dir * Reach, FQuat::Identity, ObolonUse::Target, FCollisionShape::MakeSphere(S.SphereRadius), Q);
    for (const FHitResult& H : Near) Consider(H.GetActor(), H.GetComponent(), H.ImpactPoint, false);
    // Под прицелом ничего нет: на самокат или лошадь рядом можно сесть, не целясь.
    if (AActor* Ride = Best.Actor ? nullptr : CastChecked<AObolonCharacter>(Me)->Mount->GetCandidate()) 
    {
        Consider(Ride, nullptr, Ride->GetActorLocation(), false);
        // Взгляд проходит через него — значит, смотрит: у самоката под лучом почти ничего нет, одна стойка.
        const FBox Body = Ride->GetComponentsBoundingBox().ExpandBy(12);
        Best.bLooked = FMath::LineBoxIntersection(Body, From, From + Dir * (S.SearchDistance + 150.), Dir * (S.SearchDistance + 150.));
    }
}

AActor* UObolonInteractionComponent::FindInteractionTarget(FObolonInteractionData* Data, FVector* Point) const
{
    FFound Best;
    if (!bBlocked) Search(Best);
    if (Data) *Data = Best.Data;
    if (Point) *Point = Best.Point;
    return Best.Actor;
}

bool UObolonInteractionComponent::ValidateInteraction(const AActor* Object, FObolonInteractionData& Data, FText& Why, float Slack) const
{
    Data = FObolonInteractionData();
    if (!ObolonUse::Describe(Object, GetOwner(), Data)) { Why = LOCTEXT("Gone", "Недоступно"); return false; }
    if (DistanceTo(FocusPoint) > Data.MaxDistance + Slack) { Why = LOCTEXT("Far", "Слишком далеко"); return false; }
    if (Data.bRequiresLineOfSight && !Sees(Object, FocusPoint)) { Why = LOCTEXT("Hidden", "Не видно"); return false; }
    if (!Data.bEnabled) { Why = Data.FailureText; return false; }
    return true;
}

void UObolonInteractionComponent::SetState(EObolonInteractionState To) { State = To; }

void UObolonInteractionComponent::SetFocusedObject(AActor* Object, const FObolonInteractionData& Data)
{
    LostFor = 0;
    const bool bNew = Focus.Get() != Object, bChanged = bNew || !Current.SameAs(Data);
    if (bNew)
    {
        ++Switches;
        Focus = Object;
        Highlight(Object);
        Settle = 0;
        SetState(EObolonInteractionState::Focused);
    }
    else if (bChanged) Highlight(Object); // у стойки под взглядом уже другое место
    Current = Data;
    if (Settle <= 0 || bNew) SetState(Data.bEnabled ? EObolonInteractionState::Available : EObolonInteractionState::Unavailable);
    if (!bChanged) return;
    OnInteractionTargetChanged.Broadcast(Object, Current);
    OnInteractionAvailable.Broadcast(Object, Current.bEnabled, Current);
}

void UObolonInteractionComponent::ClearFocusedObject()
{
    Turned = nullptr;
    const bool bHad = !Focus.IsExplicitlyNull();
    Highlight(nullptr);
    Focus = nullptr;
    Current = FObolonInteractionData();
    Held = LostFor = Settle = 0;
    SetState(EObolonInteractionState::Idle);
    if (bHad) OnInteractionTargetChanged.Broadcast(nullptr, Current);
}

void UObolonInteractionComponent::UpdateInteractionTarget(bool bNow)
{
    if (IsInteracting() || bCompleting || IsTurning()) return; // во время удержания и поворота к нему объект не меняется
    FObolonInteractionData Data;
    FVector Point;
    if (AActor* A = FindInteractionTarget(&Data, &Point)) { FocusPoint = Point; SetFocusedObject(A, Data); return; }
    // Подсказка держится ещё мгновение, чтобы не мигать на краю объекта. Исчезнувший объект — сразу.
    if (Focus.IsExplicitlyNull()) return;
    LostFor += 1 / FMath::Max(1.f, UObolonInteractionSettings::Get().SearchRate);
    if (bNow || !Focus.IsValid() || LostFor > UObolonInteractionSettings::Get().HideDelay) ClearFocusedObject();
}

bool UObolonInteractionComponent::StartInteraction()
{
    bHeld = true;
    if (IsInteracting() || IsTurning() || bCompleting || bBlocked || !PlayerIsFree()) return false;
    CloseCard();
    UpdateInteractionTarget(true);
    return Begin(Focus.Get());
}

bool UObolonInteractionComponent::Begin(AActor* A)
{
    if (!A) return false;
    AActor* Me = GetOwner();
    FText Why;
    IObolonUsable* U = Cast<IObolonUsable>(A);
    const bool bOk = ValidateInteraction(A, Current, Why);
    if (bOk && Current.Duration <= 0 && Turns(TEXT("Main"), [this] { Begin(Focus.Get()); })) return true; // с удержанием поворот идёт вместе с ним
    if (!bOk || (U && !U->BeginInteraction(Me)))
    {
        if (Why.IsEmpty()) Why = LOCTEXT("Busy", "Сейчас нельзя");
        SetState(EObolonInteractionState::Failed);
        Settle = .35f;
        if (U) U->RefuseInteraction(Me);
        OnInteractionFailed.Broadcast(A, Why);
        return false;
    }
    Held = 0;
    if (Current.Duration <= 0) { CompleteInteraction(); return true; }
    SetState(EObolonInteractionState::InProgress);
    OnInteractionStarted.Broadcast(A, Current.Duration);
    ObolonState::Play(A, Current.InteractionType == EObolonInteractionType::Search ? TEXT("Search") : TEXT("Handle"), .35f);
    return true;
}

bool UObolonInteractionComponent::Turns(FName Action, TFunction<void()> Go)
{
    auto* Who = Cast<AObolonCharacter>(GetOwner());
    const IObolonUsable* U = Cast<IObolonUsable>(Focus.Get());
    if (bTurned || !Who || (U && !U->WantsFacing(Who, Action)) || Who->FaceTo(FocusPoint)) return false;
    Turned = MoveTemp(Go);
    TurnedFor = 0;
    return true;
}

void UObolonInteractionComponent::UpdateTurn(float Dt)
{
    auto* Who = CastChecked<AObolonCharacter>(GetOwner());
    if (!Focus.IsValid() || Who->WantsFire()) { Turned = nullptr; return; }
    // Не смог повернуться за секунду — действует так: нажатие не теряется, а рука за спину всё равно не пойдёт.
    // В седло — совсем лицом: дальше тело ведёт уже посадка.
    if (!Who->FaceTo(FocusPoint, Current.InteractionType == EObolonInteractionType::Mount ? 15 : 50) && (TurnedFor += Dt) < 1) return;
    const TFunction<void()> Go = MoveTemp(Turned);
    Turned = nullptr;
    TGuardValue<bool> Guard(bTurned, true);
    Go();
}

void UObolonInteractionComponent::Face(FName Action, const FVector& Point) const
{
    auto* Who = Cast<AObolonCharacter>(GetOwner());
    const IObolonUsable* U = Cast<IObolonUsable>(Focus.Get());
    if (Who && (!U || U->WantsFacing(Who, Action))) Who->FaceTo(Point);
}

void UObolonInteractionComponent::StopInteraction()
{
    bHeld = false;
    if (IsInteracting() && Current.bCanCancel) CancelInteraction(EObolonInteractionCancel::Released);
}

void UObolonInteractionComponent::CancelInteraction(EObolonInteractionCancel Why)
{
    Turned = nullptr;
    if (!IsInteracting()) return;
    AActor* A = Focus.Get();
    Held = 0;
    SetState(EObolonInteractionState::Cancelled);
    Settle = .2f;
    if (IObolonUsable* U = Cast<IObolonUsable>(A)) U->CancelInteraction(GetOwner(), Why);
    OnInteractionCancelled.Broadcast(A, Why);
    if (!A) ClearFocusedObject();
}

void UObolonInteractionComponent::UpdateInteractionProgress(float Dt)
{
    if (!IsInteracting()) return;
    AActor* A = Focus.Get();
    if (!A || A->IsActorBeingDestroyed()) { CancelInteraction(EObolonInteractionCancel::ObjectGone); return; }
    if (!PlayerIsFree()) { CancelInteraction(EObolonInteractionCancel::PlayerState); return; }
    const auto* Who = CastChecked<AObolonCharacter>(GetOwner());
    if (Who->WantsFire() || Who->Arsenal->IsReloading()) { CancelInteraction(EObolonInteractionCancel::OtherAction); return; }
    if ((SearchLeft -= Dt) <= 0)
    {
        const auto& S = UObolonInteractionSettings::Get();
        SearchLeft = 1 / FMath::Max(1.f, S.SearchRate);
        FObolonInteractionData Now;
        FVector From, Dir;
        Look(From, Dir);
        if (!ObolonUse::Describe(A, Who, Now) || Now.InteractionID != Current.InteractionID || !Now.bEnabled) { CancelInteraction(EObolonInteractionCancel::Changed); return; }
        if (DistanceTo(FocusPoint) > Now.MaxDistance + S.HoldSlack) { CancelInteraction(EObolonInteractionCancel::TooFar); return; }
        if (Now.bRequiresLineOfSight && ((Dir | (FocusPoint - From).GetSafeNormal()) < .64 || !Sees(A, FocusPoint))) { CancelInteraction(EObolonInteractionCancel::LostSight); return; }
    }
    Face(TEXT("Main"), FocusPoint);
    Held += Dt;
    OnInteractionProgress.Broadcast(A, GetProgress());
    if (IsInteracting() && Held >= Current.Duration) CompleteInteraction();
}

void UObolonInteractionComponent::CompleteInteraction()
{
    AActor* A = Focus.Get();
    if (!A || bCompleting) return;
    TGuardValue<bool> Guard(bCompleting, true); // действие не может вызвать само себя
    const FName Id = Current.ObjectID;
    SetState(EObolonInteractionState::Completed);
    Settle = .3f;
    ++Done;
    if (IObolonUsable* U = Cast<IObolonUsable>(A)) U->Interact(GetOwner()); else IObolonUsable::Execute_OnUsed(A, GetOwner());
    Held = 0;
    OnInteractionCompleted.Broadcast(IsValid(A) ? A : nullptr, Id);
    SearchLeft = 0;
}

bool UObolonInteractionComponent::StartAlternate()
{
    if (IsInteracting() || IsTurning() || bCompleting || bBlocked || !PlayerIsFree()) return false;
    UpdateInteractionTarget(true);
    IObolonUsable* U = Cast<IObolonUsable>(Focus.Get());
    if (!U || Current.AlternateText.IsEmpty()) return false;
    if (Turns(TEXT("Alternate"), [this] { StartAlternate(); })) return true;
    U->InteractAlternate(GetOwner());
    SearchLeft = 0;
    return true;
}

void UObolonInteractionComponent::SetBlocked(bool bIn, EObolonInteractionCancel Why)
{
    bBlocked = bIn;
    if (!bIn) return;
    CloseCard();
    CancelInteraction(Why);
    ClearFocusedObject();
}

void UObolonInteractionComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if (IsInteracting()) { UpdateInteractionProgress(Dt); return; }
    if (!PlayerIsFree()) { CloseCard(); if (!Focus.IsExplicitlyNull()) ClearFocusedObject(); return; }
    Settle -= Dt;
    CardShake = FMath::Max(0.f, CardShake - Dt / .3f);
    if (IsTurning()) { UpdateTurn(Dt); return; }
    if (bCard) { UpdateCard(Dt); return; }
    if (!Focus.IsExplicitlyNull() && !Focus.IsValid()) ClearFocusedObject(); // ячейка ушла вместе с объектом
    if ((SearchLeft -= Dt) > 0) return;
    SearchLeft = 1 / FMath::Max(1.f, UObolonInteractionSettings::Get().SearchRate);
    UpdateInteractionTarget();
}

// ---------------------------------------------------------------- Панель на ПКМ

// ПКМ — это ещё прицел и блок. Панель берёт её, только когда целиться нечем и не в кого.
bool UObolonInteractionComponent::IsCalm() const
{
    const auto* Who = Cast<AObolonCharacter>(GetOwner());
    if (!Who || bBlocked || !PlayerIsFree() || Who->IsActing() || Who->Medicine->IsBusy()) return false;
    const UObolonWeapon* W = Who->Arsenal->GetWeapon();
    if (W && W->WeaponCategory != EObolonWeaponCategory::Fists) return false;
    const auto& S = UObolonInteractionSettings::Get();
    if (GetWorld()->GetTimeSeconds() - HurtAt < S.CardAfterHurt) return false;
    const auto* Stealth = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    return !Stealth || !Stealth->IsFight(Who->GetActorLocation(), S.CardFightDistance);
}

FString UObolonInteractionComponent::TellCard() const
{
    const auto* Who = Cast<AObolonCharacter>(GetOwner());
    const auto* Stealth = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    const auto& S = UObolonInteractionSettings::Get();
    FFound Best;
    Search(Best);
    return FString::Printf(TEXT("%s; предмет %s, смотрит %d, до него %.0f см, виден %d; занят %d/%d, свободен %d, действует %d, лечится %d, оружие %d, ранен %.1f с назад, бой %d"), bCard ? TEXT("открыта") : TEXT("закрыта"), *GetNameSafe(Best.Actor), Best.bLooked,
        Best.Actor ? DistanceTo(Best.Point) : -1., Best.Actor && Sees(Best.Actor, Best.Point), IsInteracting(), bCompleting, !bBlocked && PlayerIsFree(), Who->IsActing(), Who->Medicine->IsBusy(), Who->Arsenal->GetWeapon() ? int32(Who->Arsenal->GetWeapon()->WeaponCategory) : -1,
        GetWorld()->GetTimeSeconds() - HurtAt, Stealth && Stealth->IsFight(Who->GetActorLocation(), S.CardFightDistance));
}

FVector UObolonInteractionComponent::CardPoint() const { return Focus.IsValid() ? Focus->GetActorTransform().TransformPosition(CardAt) : FocusPoint; }

bool UObolonInteractionComponent::OpenCard()
{
    if (bCard) return true;
    if (IsInteracting() || IsTurning() || bCompleting || !IsCalm()) return false;
    FFound Best;
    Search(Best);
    if (!Best.Actor || !Best.bLooked || DistanceTo(Best.Point) > UObolonInteractionSettings::Get().CardDistance || !Sees(Best.Actor, Best.Point)) return false;
    FObolonCard New;
    if (!ObolonUse::FillCard(Best.Actor, GetOwner(), New)) return false;
    Card = MoveTemp(New);
    FocusPoint = Best.Point;
    SetFocusedObject(Best.Actor, Best.Data);
    CardAt = Best.Actor->GetActorTransform().InverseTransformPosition(FocusPoint);
    CardRow = 0;
    CardHeld = CardHold = CardShake = SearchLeft = 0;
    bCard = true;
    ObolonState::Play(GetOwner(), TEXT("Handle"), .2f);
    return true;
}

void UObolonInteractionComponent::CloseCard()
{
    if (!bCard) return;
    bCard = false;
    CardHeld = CardHold = SearchLeft = 0;
}

void UObolonInteractionComponent::MoveCard(int32 Step)
{
    if (!bCard || !Card.Actions.Num()) return;
    CardRow = (CardRow + Step % Card.Actions.Num() + Card.Actions.Num()) % Card.Actions.Num();
    CardHeld = CardHold = 0;
}

bool UObolonInteractionComponent::PickCard(int32 Row)
{
    if (Row == INDEX_NONE) Row = CardRow;
    if (!bCard || bCompleting || IsTurning() || !Card.Actions.IsValidIndex(Row)) return false;
    AActor* A = Focus.Get();
    ObolonUse::FillCard(A, GetOwner(), Card); // за долю секунды всё могло измениться
    if (!A || !Card.Actions.IsValidIndex(Row)) return false;
    CardRow = Row;
    CardHeld = CardHold = 0;
    const FObolonCardAction& Action = Card.Actions[Row];
    if (!Action.Why.IsEmpty())
    {
        CardShake = 1;
        if (IObolonUsable* U = Cast<IObolonUsable>(A)) U->RefuseInteraction(GetOwner());
        OnInteractionFailed.Broadcast(A, Action.Why);
        return false;
    }
    if (Action.Hold > 0) { CardHold = Action.Hold; ObolonState::Play(A, TEXT("Handle"), .35f); return true; }
    DoCard(Action.Id);
    return true;
}

void UObolonInteractionComponent::DoCard(FName Id)
{
    AActor* A = Focus.Get();
    IObolonUsable* U = Cast<IObolonUsable>(A);
    if (!A) return;
    CardHeld = CardHold = 0;
    if (Id == TEXT("Main")) { FocusPoint = CardPoint(); CloseCard(); Begin(A); return; }
    if (!U) return;
    if (bCard) FocusPoint = CardPoint();
    if (Turns(Id, [this, Id] { DoCard(Id); })) return;
    {
        TGuardValue<bool> Guard(bCompleting, true);
        if (Id == TEXT("Alternate")) U->InteractAlternate(GetOwner()); else U->PickAction(GetOwner(), Id);
        ++Done;
    }
    SearchLeft = 0;
}

void UObolonInteractionComponent::UpdateCard(float Dt)
{
    AActor* A = Focus.Get();
    if (!A || A->IsActorBeingDestroyed() || !IsCalm()) { CloseCard(); return; }
    if (CardHold > 0 && Card.Actions.IsValidIndex(CardRow)) Face(Card.Actions[CardRow].Id, CardPoint());
    if (CardHold > 0 && (CardHeld += Dt) >= CardHold && Card.Actions.IsValidIndex(CardRow)) DoCard(FName(Card.Actions[CardRow].Id));
    if (!bCard || (SearchLeft -= Dt) > 0) return;
    const auto& S = UObolonInteractionSettings::Get();
    SearchLeft = 1 / FMath::Max(1.f, S.SearchRate);
    const FVector At = CardPoint();
    const FName Was = Card.Actions.IsValidIndex(CardRow) ? Card.Actions[CardRow].Id : NAME_None;
    if (DistanceTo(At) > S.CardDistance + S.HoldSlack || !Sees(A, At) || !ObolonUse::FillCard(A, GetOwner(), Card)) { CloseCard(); return; }
    // Строк стало меньше или больше: выбранной остаётся та же.
    const int32 Now = Card.Actions.IndexOfByPredicate([Was](const FObolonCardAction& X) { return X.Id == Was; });
    if (Now == INDEX_NONE || !Card.Actions[Now].Why.IsEmpty()) CardHeld = CardHold = 0;
    CardRow = Now == INDEX_NONE ? FMath::Clamp(CardRow, 0, Card.Actions.Num() - 1) : Now;
}

// ---------------------------------------------------------------- Подсветка

// Накладной материал поверх своего: обводка мира (M_ObolonInk) остаётся одна, сквозь стены он не виден.
void UObolonInteractionComponent::Highlight(AActor* Object)
{
    for (int32 I = 0; I < Lit.Num(); ++I)
        if (UMeshComponent* C = Lit[I].Get(); C && C->GetOverlayMaterial() == Glow) C->SetOverlayMaterial(LitBefore[I]);
    Lit.Reset();
    LitBefore.Reset();
    if (!Object || !Glow || !UObolonInteractionSettings::Get().bHighlight || GetNetMode() == NM_DedicatedServer) return;
    TArray<UMeshComponent*> Parts;
    if (const IObolonUsable* U = Cast<IObolonUsable>(Object)) U->GetHighlightParts(Parts);
    for (UMeshComponent* C : Parts)
    {
        if (!C || !C->IsVisible()) continue;
        Lit.Add(C);
        LitBefore.Add(C->GetOverlayMaterial());
        C->SetOverlayMaterial(Glow);
    }
}

#undef LOCTEXT_NAMESPACE
