#include "ObolonScabbard.h"
#include "ObolonCharacter.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonFx.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountable.h"
#include "ObolonRider.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "ObolonScabbard"

namespace
{
    const FName Case(TEXT("Scabbard"));
    constexpr float RideTime[2] = {1.7f, 2.2f}; // со спины справа; слева — оружие ещё переходит из руки в руку
    constexpr float BesideTime = .95f;
    const FVector Mouth(-32, 44, -30);          // Tools/Weapons/m_parts.py, SCABBARD
}

UObolonScabbard::UObolonScabbard()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    SetUsingAbsoluteScale(true);
}

void UObolonScabbard::Hang(USceneComponent* Model, FName Saddle, const FQuat& Turn, float Size)
{
    SetupAttachment(Model, Saddle);
    SetRelativeRotation(Turn);
    SetRelativeScale3D(FVector(Size));
    RegisterComponent();
    static const TSoftObjectPtr<UStaticMesh> Mesh(FSoftObjectPath(TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_SaddleScabbard.SM_Gear_SaddleScabbard")));
    Leather = NewObject<UStaticMeshComponent>(GetOwner());
    Leather->SetStaticMesh(Mesh.LoadSynchronous());
    Leather->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Leather->SetCullDistance(9000);
    Leather->SetupAttachment(this);
    Leather->RegisterComponent();
    Gun = NewObject<UObolonWeaponDisplayComponent>(GetOwner());
    Gun->SetUsingAbsoluteScale(true);
    Gun->SetupAttachment(this);
    Gun->RegisterComponent();
    Rest();
}

void UObolonScabbard::EndPlay(const EEndPlayReason::Type Reason)
{
    // Ячейка выгружается посреди движения: у героя всё остаётся, как было до него.
    if (IsBusy()) End();
    Super::EndPlay(Reason);
}

bool UObolonScabbard::Fits(const UObolonWeapon* W) { return W && W->Mounts.Contains(Case); }

bool UObolonScabbard::FindPlace(const UObolonWeapon* W, FTransform& Out) const
{
    const FObolonMount* M = W ? W->Mounts.Find(Case) : nullptr;
    if (!M) return false;
    const FTransform& At = GetComponentTransform();
    Out = FTransform(At.GetRotation() * M->At.GetRotation(), At.TransformPosition(M->At.GetLocation()));
    return true;
}

void UObolonScabbard::SetItem(const FObolonWeaponInstance& In)
{
    Item = In;
    Rest(); // OnChanged молчит: так ставит только загрузка, лошадь от неё не меняется
}

// Оружие спокойно лежит в чехле. Пустой — модели нет.
void UObolonScabbard::Rest()
{
    if (!Gun) return;
    if (!Item.IsValid()) { Gun->Clear(); return; }
    Gun->Show(Item);
    if (FTransform At; FindPlace(Item.GetWeapon(), At)) Gun->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation());
    Gun->SetVisibility(true, true);
}

const FObolonWeaponInstance* UObolonScabbard::Choose(const AObolonCharacter* Who, bool bAuto) const
{
    const UObolonInventory* Bag = Who->Arsenal->GetBag();
    if (!Bag) return nullptr;
    // Пешком — то, что в руках. Со спины первым уходит второе.
    if (!bAuto) if (const FObolonWeaponInstance* I = Who->Arsenal->GetItem(); I && Fits(I->GetWeapon())) return I;
    for (const EObolonWeaponPlace P : {EObolonWeaponPlace::Secondary, EObolonWeaponPlace::Primary})
    {
        if (bAuto && P == EObolonWeaponPlace::Primary) break;
        if (const FObolonSlot* S = Bag->FindAt(P); S && Fits(S->Weapon)) return &S->Item;
    }
    return nullptr;
}

FText UObolonScabbard::GetAction(const AObolonCharacter* Who) const
{
    if (!Who || IsBusy() || !Leather) return FText();
    if (!IsEmpty()) return FText::Format(LOCTEXT("Take", "Достать {0} из чехла"), Item.GetWeapon() ? Item.GetWeapon()->DisplayName : FText());
    const FObolonWeaponInstance* I = Choose(Who, false);
    return I ? FText::Format(LOCTEXT("Put", "Убрать {0} в чехол"), I->GetWeapon()->DisplayName) : FText();
}

FText UObolonScabbard::WhyNot(const AObolonCharacter* Who) const
{
    if (!Who || IsEmpty() || !Who->Arsenal->GetBag() || Who->Arsenal->GetBag()->HasWeaponRoom(Item.GetWeapon())) return FText();
    return LOCTEXT("NoRoom", "Некуда повесить: сначала выложите другое оружие");
}

bool UObolonScabbard::IsBeside(const AObolonCharacter* Who) const
{
    if (!Who || !Leather || !Who->Mount->IsOnFoot() || IsBusy()) return false;
    const FTransform& At = GetComponentTransform();
    return At.InverseTransformPositionNoScale(Who->GetActorLocation()).Y >= 30 && FVector::Dist2D(Who->GetActorLocation(), At.TransformPosition(Mouth)) <= 125;
}

bool UObolonScabbard::IsReached(const AActor* User) const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    const APlayerController* PC = Who ? Cast<APlayerController>(Who->GetController()) : nullptr;
    if (!PC || !IsBeside(Who) || GetAction(Who).IsEmpty()) return false;
    const FTransform& At = GetComponentTransform();
    const FVector Top = At.TransformPosition(Mouth + FVector(-6, 0, 28)), Low = At.TransformPosition(Mouth + FVector(8, 0, -46));
    FVector Eye;
    FRotator Way;
    PC->GetPlayerViewPoint(Eye, Way);
    FVector On, Off;
    FMath::SegmentDistToSegment(Eye, Eye + Way.Vector() * 700, Top, Low, On, Off);
    return FVector::DistSquared(On, Off) < FMath::Square(24.);
}

void UObolonScabbard::Describe(const AActor* User, FObolonInteractionData& D) const
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(User);
    D.DisplayName = LOCTEXT("Name", "Чехол у седла");
    ObolonUse::Fill(D, TEXT("Mount.Scabbard"), IsEmpty() ? EObolonInteractionType::Storage : EObolonInteractionType::Pickup, GetAction(Who));
    if (const FText Why = WhyNot(Who); !Why.IsEmpty()) ObolonUse::Deny(D, Why);
}

// ---------------------------------------------------------------- Движения

// Пока рука занята, герой стоит на месте: иначе чехол уехал бы из-под руки.
void UObolonScabbard::Holds(bool bOn)
{
    if (bHolds == bOn) return;
    bHolds = bOn;
    if (APlayerController* PC = Hero.IsValid() ? Cast<APlayerController>(Hero->GetController()) : nullptr) PC->SetIgnoreMoveInput(bOn);
}

void UObolonScabbard::Begin(EPhase To, AObolonCharacter* Who, const FGuid& Id)
{
    Hero = Who;
    Moving = Id;
    Phase = To;
    Time = 0;
    bKnocked = false;
    SetComponentTickEnabled(true);
}

void UObolonScabbard::End()
{
    AObolonCharacter* Who = Hero.Get();
    Holds(false);
    if (Who)
    {
        Who->ReachCase(nullptr, FGuid());
        Who->Equipment->SetAside(FGuid());
        Who->Arsenal->OnPutAway = nullptr;
    }
    Phase = EPhase::None;
    Time = Full = 0;
    Moving = FGuid();
    Hero = nullptr;
    SetComponentTickEnabled(false);
    Rest();
    OnChanged.Broadcast();
}

// Кожа чехла. Папка звуков загружена заранее (UObolonPreload).
void UObolonScabbard::Knock() const
{
    USoundBase* S = LoadObject<USoundBase>(nullptr, Phase == EPhase::RideIn || Phase == EPhase::In ? TEXT("/Game/Obolon/Sound/City/S_LeatherStow.S_LeatherStow") : TEXT("/Game/Obolon/Sound/City/S_LeatherDraw.S_LeatherDraw"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (AObolonFx* Fx = S ? AObolonFx::Get(this) : nullptr) Fx->Play(S, Gun->GetComponentLocation(), .8f);
}

void UObolonScabbard::Accept()
{
    FObolonWeaponInstance Out;
    if (Hero.IsValid() && IsEmpty() && Hero->Arsenal->TakeInstance(FGuid(Moving), Out)) { Item = Out; Rest(); }
}

bool UObolonScabbard::Faces(AObolonCharacter* Who) const { return Who->FaceTo(GetComponentTransform().TransformPosition(Mouth), 30); }

bool UObolonScabbard::UseBeside(AObolonCharacter* Who)
{
    if (!Who || IsBusy() || !Who->Mount->IsOnFoot() || Who->Arsenal->IsStowed() || GetAction(Who).IsEmpty()) return false;
    if (const FText Why = WhyNot(Who); !Why.IsEmpty()) { if (AObolonPlayer* P = AObolonPlayer::Get(Who)) P->Say(Why); return false; }
    // Стоит спиной или боком: сначала поворачивается, иначе руки прошли бы сквозь тело.
    Begin(EPhase::Turn, Who, FGuid());
    Holds(true);
    if (!Faces(Who) || Start(Who)) return true;
    End();
    return false;
}

bool UObolonScabbard::Start(AObolonCharacter* Who)
{
    UObolonArsenal* A = Who->Arsenal;
    if (IsEmpty())
    {
        const FObolonWeaponInstance* I = A->IsStowed() ? nullptr : Choose(Who, false);
        if (!I) return false;
        const FGuid Id = I->InstanceID;
        // Висит за спиной: сначала в руки, оттуда в чехол.
        const bool bHand = A->GetItemId() == Id && A->GetEquipLeft() <= 0;
        if (!bHand) A->EquipInstance(Id);
        Begin(EPhase::Fetch, Who, Id);
        return true;
    }
    if (A->IsStowed() || !WhyNot(Who).IsEmpty()) return false;
    const FObolonWeaponInstance I = Item;
    Who->Equipment->SetAside(I.InstanceID); // до рук он ещё в чехле, а не за спиной
    if (!A->AddInstance(I, false)) { Who->Equipment->SetAside(FGuid()); return false; }
    Item = FObolonWeaponInstance();
    Begin(EPhase::Out, Who, I.InstanceID);
    Who->ReachCase(this, I.InstanceID);
    A->EquipInstance(I.InstanceID);
    A->Slow(BesideTime);
    return true;
}

bool UObolonScabbard::UseMounted(AObolonCharacter* Who, bool bAuto)
{
    if (!Who || IsBusy() || !Who->Mount->IsMounted() || (bAuto && !IsEmpty())) return false;
    if (IsEmpty())
    {
        const FObolonWeaponInstance* I = Choose(Who, bAuto);
        const FObolonSlot* S = I ? Who->Arsenal->GetBag()->FindWeapon(I->InstanceID) : nullptr;
        if (!S || !UObolonEquipmentComponent::IsBack(S->Place)) return false;
        Gun->Show(S->Item);
        FTransform At;
        if (!Who->Equipment->FindPlace(S->Place, Gun, At)) { Gun->Clear(); return false; }
        bLeft = Who->Equipment->HangsLeft(S->Place, Gun);
        Gun->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation());
        Begin(EPhase::RideIn, Who, S->Item.InstanceID);
        Full = RideTime[bLeft];
        Who->Equipment->SetAside(Moving);
        return true;
    }
    if (const FText Why = WhyNot(Who); !Why.IsEmpty()) { if (AObolonPlayer* P = AObolonPlayer::Get(Who)) P->Say(Why); return false; }
    const FObolonWeaponInstance I = Item;
    Who->Equipment->SetAside(I.InstanceID);
    if (!Who->Arsenal->AddInstance(I, false)) { Who->Equipment->SetAside(FGuid()); return false; }
    Item = FObolonWeaponInstance();
    // Крепление на спине свободно — сразу туда, а не в рюкзак.
    Who->Arsenal->GetBag()->PlaceWeapon(I.InstanceID);
    const FObolonSlot* S = Who->Arsenal->GetBag()->FindWeapon(I.InstanceID);
    bLeft = S && Who->Equipment->HangsLeft(S->Place, Gun);
    Begin(EPhase::RideOut, Who, I.InstanceID);
    Full = RideTime[bLeft];
    return true;
}

void UObolonScabbard::Finish()
{
    if (!IsBusy()) return;
    if (Phase == EPhase::RideIn || Phase == EPhase::In) Accept();
    End();
}

void UObolonScabbard::Pose(FObolonRiderPose& P)
{
    if ((Phase != EPhase::RideIn && Phase != EPhase::RideOut) || !Hero.IsValid()) return;
    const FObolonSlot* S = Hero->Arsenal->GetBag()->FindWeapon(Moving);
    ObolonRider::FSaddleMove M;
    if (!S || !FindPlace(S->Weapon, M.Case)) return;
    // Из рюкзака на теле его не видно: тогда рука просто уходит за спину.
    if (!UObolonEquipmentComponent::IsBack(S->Place) || !Hero->Equipment->FindPlace(S->Place, Gun, M.Worn)) M.Worn = FTransform(P.Body.Quaternion(), P.Hips + P.Body.Quaternion().RotateVector(FVector(-22, 10, 30)));
    M.Fore = Gun->GetPoint(TEXT("Grip_Left"), FVector(28, 0, 1)).GetLocation();
    M.At = GetProgress();
    M.bIn = Phase == EPhase::RideIn;
    M.bLeft = bLeft;
    const FTransform At = ObolonRider::AtSaddle(P, M);
    Gun->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation());
}

void UObolonScabbard::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* Who = Hero.Get();
    if (!IsBusy()) { SetComponentTickEnabled(false); return; }
    if (Phase == EPhase::Turn)
    {
        Time += Dt;
        if (!Who || !Who->Mount->IsOnFoot() || Who->Stats->IsDead() || Time > 1.5f || (Faces(Who) && !Start(Who))) End();
        return;
    }
    if (!Who || !Who->Arsenal->GetBag() || Who->Arsenal->GetBag()->IndexOf(Moving) == INDEX_NONE) { End(); return; } // выбросил или погиб
    Time += Dt;
    UObolonArsenal* A = Who->Arsenal;
    if (Phase > EPhase::Turn) Faces(Who); // доворачивается, пока рука уже идёт
    switch (Phase)
    {
    case EPhase::RideIn:
    case EPhase::RideOut:
        if (!Who->Mount->IsMounted()) { Finish(); return; }
        if (!bKnocked && Time > Full * (Phase == EPhase::RideIn ? .8f : .2f)) { bKnocked = true; Knock(); }
        if (Time >= Full) Finish();
        break;
    case EPhase::Fetch:
        if (Time > 3 || !Who->Mount->IsOnFoot()) { End(); return; }
        if (A->GetItemId() != Moving || A->GetEquipLeft() > 0) break;
        // В руках: теперь к чехлу. Экземпляр уходит из сумки в тот же кадр, когда рука его отпустила.
        Phase = EPhase::In;
        Time = 0;
        Who->ReachCase(this, Moving);
        A->OnPutAway = [Me = TWeakObjectPtr<UObolonScabbard>(this)](const FGuid& Id) { if (Me.IsValid() && Me->Phase == EPhase::In && Id == Me->Moving) { Me->Accept(); Me->Knock(); } };
        A->Equip(INDEX_NONE);
        A->Slow(BesideTime);
        break;
    case EPhase::In: // сюда попадает, если убрать не дали
        if (Time > 3) End();
        break;
    case EPhase::Out:
        // Пока в руке другое, это ещё видно в чехле.
        if (A->GetHandItem().InstanceID == Moving && !Gun->IsEmpty()) { Knock(); Gun->Clear(); }
        if (Time > 4 || (A->GetHandItem().InstanceID == Moving && A->GetEquipLeft() <= 0)) End();
        break;
    default: break;
    }
}

#undef LOCTEXT_NAMESPACE
