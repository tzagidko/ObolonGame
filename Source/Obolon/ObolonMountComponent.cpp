#include "ObolonMountComponent.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonDrunk.h"
#include "ObolonExplore.h"
#include "ObolonHorse.h"
#include "ObolonInteraction.h"
#include "ObolonMount.h"
#include "ObolonRider.h"
#include "ObolonScabbard.h"
#include "ObolonStats.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

UObolonMountComponent::UObolonMountComponent() { PrimaryComponentTick.bCanEverTick = true; }

AObolonCharacter* UObolonMountComponent::Who() const { return Cast<AObolonCharacter>(GetOwner()); }
APlayerController* UObolonMountComponent::Player() const { return Who() ? Cast<APlayerController>(Who()->GetController()) : nullptr; }

void UObolonMountComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bWatching && Watched.IsValid()) if (const IObolonMountable* M = Cast<IObolonMountable>(Watched.Get())) M->GetSeat()->ShowFigure(nullptr);
    // Персонаж уходит (возрождение, закрытие мира): место в транспорте освобождается.
    if (IsValid(Ride))
    {
        Ride->OnEndPlay.RemoveDynamic(this, &UObolonMountComponent::OnRideEnded);
        if (const IObolonMountable* M = Face()) if (UObolonMountSeat* Seat = M->GetSeat()) Seat->Release(Who());
    }
    Ride = nullptr;
    State = EObolonMountState::OnFoot;
    Super::EndPlay(Reason);
}

void UObolonMountComponent::SetState(EObolonMountState To)
{
    State = To;
    Clock = 0;
    OnStateChanged.Broadcast(State, Ride.Get());
}

FText UObolonMountComponent::Reason(EObolonMountFail Why)
{
    static const TCHAR* Lines[] = {TEXT(""), TEXT(""), TEXT("Подойдите ближе"), TEXT("Отсюда не достать"), TEXT("Занято"), TEXT("Сначала нужно остановиться"), TEXT("Сейчас не сесть"), TEXT("Здесь негде встать")};
    return FText::FromString(Lines[FMath::Min(int32(Why), int32(UE_ARRAY_COUNT(Lines)) - 1)]);
}

void UObolonMountComponent::Tell(EObolonMountFail Why) const
{
    const FText Text = Reason(Why);
    if (AObolonPlayer* P = Cast<AObolonPlayer>(Player()); P && !Text.IsEmpty()) P->Say(Text);
}

// ---------------------------------------------------------------- Ввод и камера

void UObolonMountComponent::SetupInput(UEnhancedInputComponent* E)
{
    // Действия общие и привязаны всегда, но приходят, только пока подключена раскладка: своя у каждого вида транспорта.
    Contexts.Reset();
    Keys = nullptr;
    for (EObolonMountKind Kind : {EObolonMountKind::Scooter, EObolonMountKind::Horse, EObolonMountKind::Other, EObolonMountKind::Car})
        Contexts.Add(Kind, NewObject<UInputMappingContext>(this, MakeUniqueObjectName(this, UInputMappingContext::StaticClass(), Kind == EObolonMountKind::Scooter ? TEXT("IMC_Scooter") : Kind == EObolonMountKind::Horse ? TEXT("IMC_Horse") : TEXT("IMC_Mount"))));
    auto Action = [this](const TCHAR* Name, EInputActionValueType Type, std::initializer_list<FKey> List)
    {
        UInputAction* A = NewObject<UInputAction>(this, MakeUniqueObjectName(this, UInputAction::StaticClass(), Name));
        A->ValueType = Type;
        for (const auto& Pair : Contexts) for (const FKey& K : List) Pair.Value->MapKey(A, K);
        return A;
    };
    UInputAction* DriveA = Action(TEXT("IA_MountDrive"), EInputActionValueType::Axis2D, {});
    auto Direction = [&](FKey Key, bool bForward, bool bNegate)
    {
        for (const auto& Pair : Contexts)
        {
            FEnhancedActionKeyMapping& Map = Pair.Value->MapKey(DriveA, Key);
            if (bNegate) Map.Modifiers.Add(NewObject<UInputModifierNegate>(Pair.Value));
            if (bForward) Map.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Pair.Value)); // X -> Y
        }
    };
    Direction(EKeys::W, true, false);
    Direction(EKeys::S, true, true);
    Direction(EKeys::D, false, false);
    Direction(EKeys::A, false, true);
    E->BindAction(DriveA, ETriggerEvent::Triggered, this, &UObolonMountComponent::OnDrive);
    E->BindAction(DriveA, ETriggerEvent::Completed, this, &UObolonMountComponent::OnDriveEnd);
    E->BindAction(Action(TEXT("IA_MountLook"), EInputActionValueType::Axis2D, {EKeys::Mouse2D}), ETriggerEvent::Triggered, this, &UObolonMountComponent::OnLook);
    // Прыжок и тормоз там же, где пешком прыжок и присед. В машине не прыгают: пробел тормозит, а C меняет камеру.
    UInputAction *JumpA = Action(TEXT("IA_MountJump"), EInputActionValueType::Boolean, {}), *BrakeA = Action(TEXT("IA_MountBrake"), EInputActionValueType::Boolean, {EKeys::LeftControl});
    UInputAction *ViewA = Action(TEXT("IA_MountView"), EInputActionValueType::Boolean, {}), *HonkA = Action(TEXT("IA_MountHonk"), EInputActionValueType::Boolean, {});
    for (const auto& Pair : Contexts)
    {
        const bool bCar = Pair.Key == EObolonMountKind::Car;
        Pair.Value->MapKey(bCar ? BrakeA : JumpA, EKeys::SpaceBar);
        Pair.Value->MapKey(bCar ? ViewA : BrakeA, EKeys::C);
        if (bCar) Pair.Value->MapKey(HonkA, EKeys::LeftMouseButton);
    }
    E->BindAction(JumpA, ETriggerEvent::Started, this, &UObolonMountComponent::JumpOn);
    E->BindAction(ViewA, ETriggerEvent::Started, this, &UObolonMountComponent::OnView);
    E->BindAction(HonkA, ETriggerEvent::Started, this, &UObolonMountComponent::HonkOn);
    E->BindAction(HonkA, ETriggerEvent::Completed, this, &UObolonMountComponent::HonkOff);
    E->BindAction(BrakeA, ETriggerEvent::Started, this, &UObolonMountComponent::BrakeOn);
    E->BindAction(BrakeA, ETriggerEvent::Completed, this, &UObolonMountComponent::BrakeOff);
    UInputAction* BoostA = Action(TEXT("IA_MountBoost"), EInputActionValueType::Boolean, {EKeys::LeftShift});
    E->BindAction(BoostA, ETriggerEvent::Started, this, &UObolonMountComponent::BoostOn);
    E->BindAction(BoostA, ETriggerEvent::Completed, this, &UObolonMountComponent::BoostOff);
    // Сходят той же кнопкой, что и садятся: она задана в настройках взаимодействия.
    UInputAction* LeaveA = Action(TEXT("IA_Dismount"), EInputActionValueType::Boolean, {});
    for (const auto& Pair : Contexts) for (const FKey& K : UObolonInteractionSettings::Get().InteractKeys) Pair.Value->MapKey(LeaveA, K);
    E->BindAction(LeaveA, ETriggerEvent::Started, this, &UObolonMountComponent::OnLeave);
    // Чехол у седла — на второй клавише взаимодействия, только верхом.
    UInputAction* CaseA = NewObject<UInputAction>(this, MakeUniqueObjectName(this, UInputAction::StaticClass(), TEXT("IA_MountCase")));
    CaseA->ValueType = EInputActionValueType::Boolean;
    for (const FKey& K : UObolonInteractionSettings::Get().AlternateKeys) Contexts[EObolonMountKind::Horse]->MapKey(CaseA, K);
    E->BindAction(CaseA, ETriggerEvent::Started, this, &UObolonMountComponent::OnCase);
}

void UObolonMountComponent::OnCase()
{
    // На галопе обе руки на поводьях.
    if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Ride.Get()); Horse && Horse->GetCase() && IsMounted() && Horse->GetGait() != EObolonHorseGait::Gallop && !Horse->IsMountAirborne()) Horse->GetCase()->UseMounted(Who());
}

void UObolonMountComponent::OnDrive(const FInputActionValue& Value)
{
    const FVector2D V = Value.Get<FVector2D>();
    Input.Throttle = FMath::Clamp(float(V.Y), -1.f, 1.f);
    Input.Steer = FMath::Clamp(float(V.X), -1.f, 1.f);
}

void UObolonMountComponent::OnLook(const FInputActionValue& Value)
{
    const FVector2D V = Value.Get<FVector2D>() * LookSensitivity;
    if (V.IsNearlyZero()) return;
    SinceLook = 0;
    Who()->AddControllerYawInput(V.X);
    Who()->AddControllerPitchInput(-V.Y);
}

// Клавиши, нажатые до переключения, движок не считает нажатыми, пока их не отпустят: одно нажатие E не сажает и не высаживает сразу.
void UObolonMountComponent::SetDriving(bool bOn)
{
    Input = FObolonMountInput();
    IObolonMountable* M = Face();
    if (M) M->DriveMount(Input);
    const APlayerController* PC = Player();
    auto* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
    if (!Sub) return;
    if (Keys) Sub->RemoveMappingContext(Keys);
    Keys = nullptr;
    if (!bOn || !M) return;
    const TObjectPtr<UInputMappingContext>* Found = Contexts.Find(M->GetKind());
    if (!Found) return;
    Keys = *Found;
    Sub->AddMappingContext(Keys, 0);
}

void UObolonMountComponent::Look(AActor* At, float Blend, bool bLock)
{
    if (APlayerController* PC = Player()) PC->SetViewTargetWithBlend(At, Blend, VTBlend_EaseInOut, 2, bLock);
}

// Камера поворачивает вместе с транспортом, мышь добавляет своё, а на ходу взгляд сам возвращается вперёд.
void UObolonMountComponent::Follow(float Dt)
{
    APlayerController* PC = Player();
    if (!PC) return;
    const float Yaw = Ride->GetActorRotation().Yaw;
    FRotator R = PC->GetControlRotation();
    R.Yaw += FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
    LastYaw = Yaw;
    SinceLook += Dt;
    float Rest = Setup.ViewPitch;
    FRotator Turn = FRotator(R.Pitch, R.Yaw - Yaw, 0).GetNormalized();
    if (Face()->LimitView(Turn, Rest)) R = FRotator(Turn.Pitch, Yaw + Turn.Yaw, 0);
    if (SinceLook > LookReturn && Ride->GetVelocity().Size2D() > 100)
    {
        const float Part = FMath::Min(1.f, Dt * 2.5f);
        R.Yaw += FMath::FindDeltaAngleDegrees(float(R.Yaw), Yaw) * Part;
        R.Pitch = FMath::Lerp(FRotator::NormalizeAxis(R.Pitch), double(Rest), Part);
    }
    PC->SetControlRotation(R);
}

// ---------------------------------------------------------------- Поиск и посадка

void UObolonMountComponent::Scan()
{
    Candidate = nullptr;
    const AObolonCharacter* P = Who();
    if (!P || !Player()) return;
    TArray<FOverlapResult> Near;
    FCollisionObjectQueryParams Types(ECC_Vehicle);
    Types.AddObjectTypesToQuery(ECC_Pawn); // животное может быть обычным персонажем движка
    GetWorld()->OverlapMultiByObjectType(Near, P->GetActorLocation(), FQuat::Identity, Types, FCollisionShape::MakeSphere(300), FCollisionQueryParams(TEXT("ObolonMountScan"), false, P));
    double Best = MAX_dbl;
    for (const FOverlapResult& O : Near)
    {
        AActor* A = O.GetActor();
        if (!A || !A->Implements<UObolonUsable>() || !A->Implements<UObolonMountable>()) continue;
        const double D = FVector::DistSquared(A->GetActorLocation(), P->GetActorLocation());
        if (D < Best && CanMount(A) == EObolonMountFail::None) { Best = D; Candidate = A; }
    }
}

EObolonMountFail UObolonMountComponent::CanMount(AActor* Target) const
{
    const AObolonCharacter* P = Who();
    const APlayerController* PC = Player();
    const AObolonCity* City = AObolonCity::Get(this);
    if (!IsOnFoot() || !P || !PC || P->Stats->IsDead() || PC->IsMoveInputIgnored() || (City && City->IsHolding()) || !P->GetCharacterMovement()->IsMovingOnGround()) return EObolonMountFail::Busy;
    const IObolonMountable* M = Cast<IObolonMountable>(Target);
    if (!M || !IsValid(Target) || Target->IsActorBeingDestroyed()) return EObolonMountFail::Unavailable;
    const UObolonMountSeat* Place = M->GetSeat();
    if (!Place) return EObolonMountFail::Unavailable;
    if (const EObolonMountFail Why = Place->CheckMount(P); Why != EObolonMountFail::None) return Why;
    const FObolonMountSetup S = Place->GetSetup();
    const FVector Seat = S.Seat->GetSocketLocation(S.Socket), Eye = P->GetPawnViewLocation();
    if (FVector::Dist2D(Seat, P->GetActorLocation()) > S.Reach || FMath::Abs(Place->GetGround().Z - (P->GetActorLocation().Z - P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) > 120) return EObolonMountFail::TooFar;
    FCollisionQueryParams Q(TEXT("ObolonMountReach"), false, P);
    Q.AddIgnoredActor(Target);
    return GetWorld()->LineTraceTestByChannel(Eye, Seat + FVector(0, 0, 40), ECC_Visibility, Q) ? EObolonMountFail::Hidden : EObolonMountFail::None;
}

bool UObolonMountComponent::TryMount(AActor* Target)
{
    if (const EObolonMountFail Why = CanMount(Target); Why != EObolonMountFail::None) { Tell(Why); return false; }
    if (!Begin(Target, -1)) return false;
    SetState(EObolonMountState::Mounting);
    // Пешая фигура скрыта в Begin, эта появляется в том же кадре и в той же позе.
    if (const IObolonMountable* M = Face()) M->GetSeat()->ShowFigure(this, Who()->GetFigure());
    Who()->DressBody();
    Play(Setup.MountMontage);
    return true;
}

bool UObolonMountComponent::Restore(AActor* Target)
{
    const IObolonMountable* M = Cast<IObolonMountable>(Target);
    if (!IsOnFoot() || !IsValid(Target) || !M || !M->GetSeat() || !Who() || Who()->Stats->IsDead() || M->GetSeat()->CheckMount(Who()) != EObolonMountFail::None) return false;
    if (!Begin(Target, 0)) return false;
    Sit();
    return true;
}

// Общее начало посадки. Проверки уже прошли. Blend — время перехода камеры, меньше нуля — из настроек транспорта.
bool UObolonMountComponent::Begin(AActor* Target, float Blend)
{
    AObolonCharacter* P = Who();
    UCharacterMovementComponent* Move = P->GetCharacterMovement();
    if (P->bIsCrouched)
    {
        Move->UnCrouch(false); // без движения персонаж сам уже не выпрямится
        if (P->bIsCrouched) { Tell(EObolonMountFail::NoRoom); return false; }
    }
    UObolonMountSeat* Seat = Cast<IObolonMountable>(Target)->GetSeat();
    if (!Seat->Reserve(P)) { Tell(EObolonMountFail::Occupied); return false; }

    Ride = Target;
    Ride->OnEndPlay.AddDynamic(this, &UObolonMountComponent::OnRideEnded);
    Setup = Seat->GetSetup();
    RideAt = RideGround();
    Candidate = nullptr;
    // Садится из той позы, в которой его видно: с полушага, из приседа, с оружием в руках.
    Beside = P->GetFigure() && P->GetFigure()->IsShown() ? P->GetFigure()->GetPose() : ObolonRider::Stand(P->GetActorLocation() - FVector(0, 0, P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), P->GetActorRotation().Yaw);
    P->ResetView(); // дальше взгляд ведёт камера транспорта
    bHadCollision = P->GetActorEnableCollision();
    bHadYaw = P->bUseControllerRotationYaw;
    bWasHidden = P->IsHidden();
    P->SetFootControls(false);
    Move->StopMovementImmediately();
    Move->DisableMovement();
    P->SetActorEnableCollision(false);
    P->bUseControllerRotationYaw = false;
    Hide(true);
    Attach(Blend < 0 ? FMath::Min(Setup.MountTime, .7f) : Blend);
    return true;
}

FTransform UObolonMountComponent::RideGround() const
{
    const IObolonMountable* M = IsValid(Ride) ? Face() : nullptr;
    return M && M->GetSeat() ? M->GetSeat()->GetGroundTransform() : RideAt;
}

// Человек в кадре один: либо пешая фигура персонажа, либо фигура седла. Модель у них общая, а GetMesh() персонажа пуст.
void UObolonMountComponent::Hide(bool bOn, const UObolonRiderFigure* Was)
{
    AObolonCharacter* P = Who();
    P->SetActorHiddenInGame(bOn || bWasHidden);
    // Оружие — на тело: в седле руки заняты. Сошёл — достаёт то же самое.
    if (bOn) { P->Arsenal->Stow(TEXT("Mount"), true); P->HideBody(); }
    else { P->ShowBody(Was); P->Arsenal->Unstow(TEXT("Mount")); }
}

void UObolonMountComponent::Play(UAnimMontage* Montage) const
{
    UAnimInstance* Anim = Montage && Who()->GetMesh() ? Who()->GetMesh()->GetAnimInstance() : nullptr;
    if (Anim) Anim->Montage_Play(Montage);
}

void UObolonMountComponent::Attach(float Blend)
{
    AObolonCharacter* P = Who();
    P->AttachToComponent(Setup.Seat, FAttachmentTransformRules::KeepWorldTransform, Setup.Socket);
    From = P->GetRootComponent()->GetRelativeTransform();
    LastYaw = Ride->GetActorRotation().Yaw;
    SinceLook = 0;
    if (APlayerController* PC = Player()) PC->SetControlRotation(FRotator(Setup.ViewPitch, LastYaw + (Blend > 0 ? Face()->GetStageYaw() : 0.f), 0));
    if (!Setup.bOwnCamera) return;
    Look(Ride, Blend);
    bLooking = true;
}

void UObolonMountComponent::Sit(bool bFresh)
{
    AObolonCharacter* P = Who();
    P->SetFootControls(false); // кнопки, нажатые в том же кадре, что и E
    P->SetActorRelativeLocation(Setup.Offset);
    P->SetActorRelativeRotation(FRotator::ZeroRotator);
    if (const IObolonMountable* M = Face()) M->GetSeat()->ShowFigure(this);
    P->DressBody();
    SetDriving(true);
    SetState(EObolonMountState::Mounted);
    if (const AObolonHorseCharacter* Horse = bFresh ? Cast<AObolonHorseCharacter>(Ride.Get()) : nullptr; Horse && Horse->GetCase()) Horse->GetCase()->UseMounted(P, true);
}

// ---------------------------------------------------------------- Высадка

FCollisionShape UObolonMountComponent::Body() const
{
    // Размер стоящего персонажа, даже если сейчас он в приседе.
    const UCapsuleComponent* C = GetDefault<AObolonCharacter>(Who()->GetClass())->GetCapsuleComponent();
    return FCollisionShape::MakeCapsule(C->GetUnscaledCapsuleRadius(), C->GetUnscaledCapsuleHalfHeight());
}

bool UObolonMountComponent::IsFree(const FVector& Centre, const AActor* Ignore) const
{
    FCollisionQueryParams Q(TEXT("ObolonDismount"), false, Who());
    if (Ignore) Q.AddIgnoredActor(Ignore);
    return !GetWorld()->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, Body(), Q);
}

bool UObolonMountComponent::CheckSpot(const FVector& Base, const FVector& P, FVector& Centre) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    const FVector2D Metres = FVector2D(P) / 100;
    if (City && !City->Allows(Metres)) return false; // здание, вода, край района, спуск в переход
    UWorld* World = GetWorld();
    FCollisionQueryParams Q(TEXT("ObolonDismount"), false, Who());
    if (IsValid(Ride)) Q.AddIgnoredActor(Ride);
    if (Dropped.IsValid()) Q.AddIgnoredActor(Dropped.Get());
    FHitResult Floor;
    if (!World->LineTraceSingleByChannel(Floor, P + FVector(0, 0, 60), P - FVector(0, 0, 120), ECC_Pawn, Q) || Floor.bStartPenetrating || Floor.ImpactNormal.Z < .7) return false;
    if (City && Floor.ImpactPoint.Z < City->GroundZ(Metres, Floor.ImpactPoint.Z) - 60) return false; // под землёй; дорога под путепроводом — не под землёй
    for (double H : {60., 130.}) // между транспортом и этим местом нет стены или забора
        if (World->LineTraceTestByChannel(Base + FVector(0, 0, H), Floor.ImpactPoint + FVector(0, 0, H), ECC_Pawn, Q)) return false;
    Centre = Floor.ImpactPoint + FVector(0, 0, Body().GetCapsuleHalfHeight() + 2.5);
    // Сам транспорт здесь тоже препятствие, если он ещё на месте.
    return IsFree(Centre, IsValid(Ride) && Ride->IsActorBeingDestroyed() ? Ride.Get() : nullptr);
}

bool UObolonMountComponent::FindDismountSpot(FVector& Centre) const
{
    if (!Who() || !GetWorld()) return false;
    const FTransform Now = RideGround();
    const FTransform At(FRotator(0, Now.Rotator().Yaw, 0), Now.GetLocation());
    // Слева, справа, сзади, спереди, потом углы; если занято — те же места дальше от транспорта.
    static const FVector2D Sides[] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    TArray<FVector> Doors;
    if (const IObolonMountable* M = IsValid(Ride) ? Face() : nullptr) M->FindExits(Doors);
    for (const FVector& D : Doors) if (CheckSpot(At.GetLocation(), D, Centre)) return true;
    for (int32 Lap = 0; Lap < 4; ++Lap)
    {
        const FVector2D Out = Setup.HalfSize + FVector2D(Body().GetCapsuleRadius() + 12 + Lap * 45);
        for (const FVector2D& S : Sides) if (CheckSpot(At.GetLocation(), At.TransformPosition(FVector(S.X * Out.X, S.Y * Out.Y, 0)), Centre)) return true;
    }
    return false;
}

bool UObolonMountComponent::TryDismount()
{
    IObolonMountable* M = Face();
    if (!IsMounted() || !M) return false;
    if (const EObolonMountFail Why = M->GetSeat()->CheckDismount(); Why != EObolonMountFail::None) { Tell(Why); return false; }
    if (!FindDismountSpot(Exit)) { Tell(EObolonMountFail::NoRoom); return false; }
    AObolonCharacter* P = Who();
    SetDriving(false);
    // Встаёт почти туда, куда смотрел, а камера за время высадки приходит ему за спину.
    const float RideYaw = Ride->GetActorRotation().Yaw;
    ExitFrom = P->GetControlRotation().GetNormalized();
    ExitYaw = RideYaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(RideYaw, float(ExitFrom.Yaw)), -45.f, 45.f);
    const float Takes = M->Leave(Exit - FVector(0, 0, Body().GetCapsuleHalfHeight() + 2.5));
    if (Takes >= 0) { Setup.DismountTime = Takes; ExitYaw = RideYaw + M->GetStageYaw(); }
    Beside = ObolonRider::Stand(Exit - FVector(0, 0, Body().GetCapsuleHalfHeight() + 2.5), ExitYaw); // сюда слезает
    P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    From = P->GetActorTransform();
    if (Takes < 0) // иначе камера остаётся снаружи, пока он слезает
    {
        if (bLooking) Look(P, Setup.DismountTime);
        bLooking = false;
    }
    SetState(EObolonMountState::Dismounting);
    Play(Setup.DismountMontage);
    return true;
}

void UObolonMountComponent::Release(float Blend)
{
    AObolonCharacter* P = Who();
    SetDriving(false);
    if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Ride.Get()); Horse && Horse->GetCase()) Horse->GetCase()->Finish();
    if (IsValid(Ride)) Ride->OnEndPlay.RemoveDynamic(this, &UObolonMountComponent::OnRideEnded);
    P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    const UObolonRiderFigure* Was = nullptr;
    if (const IObolonMountable* M = Face()) if (UObolonMountSeat* Seat = M->GetSeat()) { Was = Seat->GetFigure(); Seat->Release(P); }
    const bool bWasLooking = bLooking;
    bLooking = false;
    P->SetActorRotation(FRotator(0, P->GetControlRotation().Yaw, 0));
    P->bUseControllerRotationYaw = bHadYaw;
    Hide(false, Was);
    P->SetActorEnableCollision(bHadCollision);
    if (bWasLooking)
    {
        // Всю поездку пешая камера стояла там, где игрок садился: сначала на место, потом в кадр. Ride ещё здесь, транспорт ей не мешает.
        P->CameraArm->Place();
        Look(P, Blend, true);
    }
    Ride = nullptr;
}

void UObolonMountComponent::StandAt(const FVector& Centre, bool bKeepCamera)
{
    AObolonCharacter* P = Who();
    P->SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
    P->GetCharacterMovement()->StopMovementImmediately();
    P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    P->SetActorRotation(FRotator(0, P->GetControlRotation().Yaw, 0)); // камера — за спиной
    P->ResetView(bKeepCamera);
    P->SetFootControls(true);
    SetState(EObolonMountState::OnFoot);
}

void UObolonMountComponent::Abort()
{
    if (IsOnFoot() || !Who()) return;
    if (State == EObolonMountState::Falling) { Land(); return; }
    FVector At = Who()->GetActorLocation();
    if (!GetWorld()->bIsTearingDown) FindDismountSpot(At);
    Release();
    StandAt(At);
}

// ---------------------------------------------------------------- Падение и потеря транспорта

void UObolonMountComponent::ThrowOff(FVector Velocity, bool bWatch)
{
    if (IsRiding()) Fall(Velocity, bWatch);
}

// Падаем с того места, где сидели; если там стена — встаём рядом; если негде — место ищет город.
void UObolonMountComponent::Fall(const FVector& Velocity, bool bWatch)
{
    AObolonCharacter* P = Who();
    AActor* Old = IsValid(Ride) ? Ride.Get() : nullptr;
    RideAt = RideGround();
    if (!Old || !GetFigurePose(Thrown)) Thrown = ObolonRider::Stand(P->GetActorLocation() - FVector(0, 0, 90), P->GetActorRotation().Yaw);
    ThrownAt = P->GetActorLocation();
    FVector At = P->GetActorLocation();
    // С физикой тела место не важно: оно само не пройдёт сквозь стену. Безопасная точка — середина транспорта.
    const IObolonMountable* Carrier = Cast<IObolonMountable>(Old);
    const bool bLimpable = bWatch && Player() && Carrier && !Old->IsActorBeingDestroyed() && Carrier->GetSeat()->GetFigure() && Carrier->GetSeat()->GetFigure()->IsSkinned();
    const FVector Safe = Old ? Old->GetActorLocation() + FVector(0, 0, 40) : At;
    const bool bHere = bLimpable || IsFree(At, Old), bFound = bHere || FindDismountSpot(At); // пока транспорт ещё числится за нами
    bRisen = bFaced = false;
    const bool bWatched = bHere && bWatch && Player() && Old && !Old->IsActorBeingDestroyed();
    Release(bWatched ? .35f : 0); // дальше кадр ведёт пешая камера: летит за телом и обходит то, что его закрыло
    if (bHere)
    {
        if (Old && !Old->IsActorBeingDestroyed()) { Dropped = Old; P->MoveIgnoreActorAdd(Old); }
        P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        P->GetCharacterMovement()->Velocity = Velocity;
        Down = 0;
        FallYaw = StandYaw = Velocity.SizeSquared2D() > 1 ? float(Velocity.Rotation().Yaw) : float(P->GetControlRotation().Yaw);
        SetState(EObolonMountState::Falling);
        Play(Setup.FallMontage);
        if (!bWatched) return;
        Watched = Old;
        bWatching = true;
        ScoutAt = ScoutSpeed = 0;
        Scout = float(P->GetControlRotation().Yaw);
        Hide(true);
        if (const IObolonMountable* M = Cast<IObolonMountable>(Old)) M->GetSeat()->ShowFigure(this);
        P->DressBody();
        if (UObolonRiderFigure* Man = bLimpable ? Fallen() : nullptr)
        {
            // Летит кувырком через голову; дальше решают стены, земля и сама лошадь.
            const FVector Way = Velocity.GetSafeNormal2D();
            bLimp = Man->StartFall(Velocity, FVector(-Way.Y, Way.X, 0) * 2.2, Safe, P);
            if (bLimp)
            {
                P->GetCharacterMovement()->DisableMovement(); // капсула только едет за телом
                P->SetActorEnableCollision(false);
            }
        }
        Watch(0);
        return;
    }
    StandAt(At);
    if (AObolonCity* City = bFound ? nullptr : AObolonCity::Get(this)) City->PlaceOnFoot(P, FVector2D(RideAt.GetLocation()) / 100, P->GetControlRotation().Yaw, RideAt.GetLocation().Z);
}

UObolonRiderFigure* UObolonMountComponent::Fallen() const
{
    const IObolonMountable* M = bWatching ? Cast<IObolonMountable>(Watched.Get()) : nullptr;
    return M ? M->GetSeat()->GetFigure() : nullptr;
}

void UObolonMountComponent::RiseUp()
{
    AObolonCharacter* P = Who();
    UObolonRiderFigure* Man = Fallen();
    const FVector Lies = Man->GetFall().GetPelvis();
    bProne = Man->GetFall().IsProne();
    FallYaw = Man->GetFall().GetYaw();
    // Капсула должна поместиться целиком: у стены встаёт на шаг в сторону от неё.
    FVector Centre = P->GetActorLocation();
    bool bFound = false;
    for (int32 Ring = 0; Ring <= 6 && !bFound; ++Ring)
        for (int32 I = 0; I < (Ring ? 12 : 1) && !bFound; ++I)
            bFound = CheckSpot(Lies - FVector(0, 0, 10), Lies + FRotator(0, I * 30, 0).Vector() * (Ring * 22), Centre);
    if (!bFound) FindDismountSpot(Centre);
    P->CameraArm->Slide();
    P->SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
    P->SetActorEnableCollision(bHadCollision);
    // Камера потом зайдёт за спину. Если там лошадь или стена, встаёт вполоборота: ближайшая сторона, откуда его видно.
    StandYaw = FallYaw;
    for (int32 I = 0; I <= 12; ++I)
        if (const float Try = FallYaw + (I % 2 ? 30.f : -30.f) * ((I + 1) / 2); SeesFrom(Try, -9)) { StandYaw = Try; break; }
    Man->EndFall(.75f);
    bLimp = false;
    bRisen = true;
    Down = 0;
}

float UObolonMountComponent::GetRecover() const
{
    const AObolonCharacter* P = Who();
    if (State != EObolonMountState::Falling || bWatching || !P || P->GetCharacterMovement()->IsFalling()) return 0;
    return 1 - FMath::SmoothStep(.3f, 1.f, Down / FMath::Max(.01f, RecoverTime));
}

FObolonRiderPose UObolonMountComponent::Tumble() const
{
    const AObolonCharacter* P = Who();
    const FVector Middle = P->GetActorLocation(), Ground = Middle - FVector(0, 0, P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (bRisen)
    {
        // Физика закончилась: переходит из того положения, в котором лежит, и встаёт.
        const float Rise = FMath::SmoothStep(.25f, WatchedRecoverTime - .15f, Down);
        // Поворачивается ещё на четвереньках, пока ступни не встали.
        const float Yaw = FallYaw + FMath::FindDeltaAngleDegrees(FallYaw, StandYaw) * FMath::SmoothStep(0.f, .5f, Rise);
        return ObolonRider::Tumble(Middle, Ground, Yaw, Clock, (bProne ? 1.f : -1.f) * (1 - Rise), 1, Rise, 0);
    }
    // Летит головой вперёд, падает плашмя, лежит, встаёт за последнюю секунду.
    const float Dive = FMath::SmoothStep(0.f, .4f, Clock), Drop = FMath::SmoothStep(0.f, .16f, Down), Up = FMath::SmoothStep(WatchedRecoverTime - 1.05f, WatchedRecoverTime - .1f, Down);
    FObolonRiderPose Seated = Thrown; // первые мгновения ещё в позе седока
    for (FVector* Point : {&Seated.Hips, &Seated.HandLeft, &Seated.HandRight, &Seated.FootLeft, &Seated.FootRight}) *Point += Middle - ThrownAt;
    return ObolonRider::Mix(Seated, ObolonRider::Tumble(Middle, Ground, FallYaw, Clock, Dive * (1 - Up), Drop, Up, (1 - Drop) * Dive), FMath::SmoothStep(0.f, .22f, Clock));
}

bool UObolonMountComponent::GetFigurePose(FObolonRiderPose& P) const
{
    if (State == EObolonMountState::Falling) { if (bWatching && Who()) P = Tumble(); return bWatching; }
    const IObolonMountable* M = IsRiding() && IsValid(Ride) ? Face() : nullptr;
    if (!M || !Setup.Seat) return false;
    P = M->GetRiderPose();
    if (const AObolonCharacter* Man = Who(); Man && Man->GetFigure() && Man->GetFigure()->IsHero()) for (int32 S = 0; S < 2; ++S) FObolonGrips::Round(P, S, M->GetGripRadius());
    if (State == EObolonMountState::Mounted)
    {
        if (const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Ride.Get()); Horse && Horse->GetCase()) Horse->GetCase()->Pose(P);
        return true;
    }
    if (M->IsStaged()) { M->Board(P, Beside, State == EObolonMountState::Dismounting, Clock); return true; }
    const float Part = State == EObolonMountState::Mounting ? Clock / FMath::Max(.01f, Setup.MountTime) : 1 - Clock / FMath::Max(.01f, Setup.DismountTime);
    P = ObolonRider::Climb(Beside, P, FTransform(Ride->GetActorQuat(), Setup.Seat->GetSocketLocation(Setup.Socket)), M->GetKind() == EObolonMountKind::Horse, Part);
    return true;
}

void UObolonMountComponent::FaceUp()
{
    if (bFaced) return;
    bFaced = true;
    AObolonCharacter* P = Who();
    APlayerController* PC = Player();
    if (!PC) return;
    const FRotator View = P->GetViewRotation();
    PC->SetControlRotation(FRotator(View.Pitch, StandYaw, 0));
    P->SetActorRotation(FRotator(0, StandYaw, 0));
    P->ViewFrom(float(View.Yaw));
}

bool UObolonMountComponent::SeesFrom(float Yaw, float Pitch) const
{
    const AObolonCharacter* P = Who();
    const FRotator View(Pitch, Yaw, 0);
    const FVector Pivot = P->CameraArm->GetPivot(View), Eye = Pivot - View.Vector() * P->CameraArm->Distance, Body_ = P->GetActorLocation() + FVector(0, 0, 5);
    const FCollisionQueryParams Q(TEXT("ObolonFallView"), false, P);
    return !GetWorld()->LineTraceTestByChannel(Eye, Body_, ECC_Visibility, Q) && !GetWorld()->SweepTestByChannel(Pivot, Eye, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(25), Q);
}

// Лошадь или стена закрыли упавшего — камера обходит его туда, откуда видно. Встал — заходит за спину.
void UObolonMountComponent::Watch(float Dt)
{
    AObolonCharacter* P = Who();
    APlayerController* PC = Player();
    if (!PC) return;
    if (bFaced)
    {
        FRotator R = PC->GetControlRotation();
        R.Pitch = FMath::FInterpTo(float(FRotator::NormalizeAxis(R.Pitch)), -9.f, Dt, 3.f); // как при обычной ходьбе: чуть сверху
        PC->SetControlRotation(R);
        if (Down > .3f) P->ViewBack(Dt);
        return;
    }
    FRotator R = PC->GetControlRotation();
    if ((ScoutAt -= Dt) <= 0)
    {
        ScoutAt = .1f;
        if (!SeesFrom(Scout, -19))
            for (int32 I = 1; I <= 12; ++I)
            {
                // По очереди вправо и влево от нынешнего взгляда, всё дальше.
                const float Try = float(R.Yaw) + (I % 2 ? 30.f : -30.f) * ((I + 1) / 2);
                if (SeesFrom(Try, -19)) { Scout = Try; break; }
            }
    }
    const float Left = FMath::FindDeltaAngleDegrees(float(R.Yaw), Scout);
    ScoutSpeed = FMath::FInterpTo(ScoutSpeed, FMath::Clamp(Left * 5, -230.f, 230.f), Dt, 9);
    R.Yaw += ScoutSpeed * Dt;
    R.Pitch = FMath::FInterpTo(float(FRotator::NormalizeAxis(R.Pitch)), -19.f, Dt, 3.f);
    R.Roll = 0;
    PC->SetControlRotation(R);
}

void UObolonMountComponent::StopWatch()
{
    if (!bWatching) return;
    const UObolonRiderFigure* Was = Fallen();
    if (bLimp) Who()->SetActorEnableCollision(bHadCollision);
    bWatching = bLimp = false;
    if (Watched.IsValid())
    {
        if (const IObolonMountable* M = Cast<IObolonMountable>(Watched.Get())) M->GetSeat()->ShowFigure(nullptr);
    }
    Watched = nullptr;
    Hide(false, Was);
}

void UObolonMountComponent::Land()
{
    StopWatch();
    AObolonCharacter* P = Who();
    FVector At = P->GetActorLocation();
    if (!GetWorld()->bIsTearingDown && !IsFree(At, nullptr)) { P->CameraArm->Slide(); FindDismountSpot(At); } // приземлился в сам транспорт
    if (Dropped.IsValid()) P->MoveIgnoreActorRemove(Dropped.Get());
    Dropped = nullptr;
    StandAt(At, true); // камера давно пешая: повторная установка только дёрнула бы её
}

void UObolonMountComponent::OnRideEnded(AActor* Actor, EEndPlayReason::Type Reason)
{
    if (Actor != Ride || !Who()) return;
    // Мир закрывается: искать место уже не нужно.
    if (Reason != EEndPlayReason::Destroyed && Reason != EEndPlayReason::RemovedFromWorld) { Ride = nullptr; State = EObolonMountState::OnFoot; return; }
    Fall(Actor->GetVelocity() * .5);
}

// ---------------------------------------------------------------- Кадр

void UObolonMountComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    AObolonCharacter* P = Who();
    if (!P) return;
    if (IsRiding() && !IsValid(Ride)) { Fall(FVector::ZeroVector); return; }
    Clock += Dt;
    switch (State)
    {
    case EObolonMountState::OnFoot:
        if ((ScanLeft -= Dt) > 0) break;
        ScanLeft = .1f;
        Scan();
        break;
    case EObolonMountState::Mounting:
    {
        const float A = FMath::SmoothStep(0.f, 1.f, Clock / FMath::Max(.01f, Setup.MountTime));
        P->SetActorRelativeLocation(FMath::Lerp(From.GetLocation(), Setup.Offset, double(A)));
        P->SetActorRelativeRotation(FQuat::Slerp(From.GetRotation(), FQuat::Identity, A));
        if (APlayerController* PC = Face()->IsStaged() ? Player() : nullptr)
        {
            // Камера показывает дверь, а к концу посадки уже стоит за машиной.
            LastYaw = Ride->GetActorRotation().Yaw;
            PC->SetControlRotation(FRotator(Setup.ViewPitch, LastYaw + Face()->GetStageYaw() * (1 - FMath::SmoothStep(.62f, 1.f, Clock / FMath::Max(.01f, Setup.MountTime))), 0));
        }
        if (Clock >= Setup.MountTime) Sit(true);
        break;
    }
    case EObolonMountState::Mounted:
        RideAt = RideGround();
        if (IObolonMountable* M = Face())
        {
            FObolonMountInput Real = Input;
            P->Drunk->Drive(Real, Ride, Dt); // пьяного лошадь везёт сама, самокат под ним виляет
            M->DriveMount(Real);
        }
        Input.bJump = false;
        Follow(Dt);
        break;
    case EObolonMountState::Dismounting:
    {
        const float A = FMath::SmoothStep(0.f, 1.f, Clock / FMath::Max(.01f, Setup.DismountTime));
        P->SetActorLocation(FMath::Lerp(From.GetLocation(), Exit, double(A)), false, nullptr, ETeleportType::TeleportPhysics);
        const float Aim = Face()->IsStaged() ? FMath::SmoothStep(0.f, .45f, Clock / FMath::Max(.01f, Setup.DismountTime)) : A;
        if (APlayerController* PC = Player()) PC->SetControlRotation(FRotator(FMath::Lerp(ExitFrom.Pitch, -8., double(Aim)), ExitFrom.Yaw + FMath::FindDeltaAngleDegrees(float(ExitFrom.Yaw), ExitYaw) * Aim, 0));
        if (bLooking && Setup.DismountTime - Clock < .6f)
        {
            // Почти сошёл: пешая камера встаёт за спину того места, где он окажется.
            P->SetActorLocation(Exit, false, nullptr, ETeleportType::TeleportPhysics);
            P->CameraArm->Place();
            Look(P, FMath::Max(.1f, Setup.DismountTime - Clock));
            bLooking = false;
        }
        if (Clock < Setup.DismountTime) break;
        // За это время место могли занять: ищем другое, а если его нет — обратно в седло.
        if (!IsFree(Exit, nullptr) && !FindDismountSpot(Exit)) { Attach(Setup.MountTime); Sit(); Tell(EObolonMountFail::NoRoom); break; }
        Release();
        StandAt(Exit);
        break;
    }
    case EObolonMountState::Falling:
        if (UObolonRiderFigure* Man = bLimp ? Fallen() : nullptr)
        {
            const FObolonRiderBody& Fall_ = Man->GetFall();
            // Капсула спрятана и едет за телом: по ней идут камера, карта и подгрузка города.
            if (Fall_.IsActive()) P->SetActorLocation(Fall_.GetPelvis() + FVector(0, 0, 20), false, nullptr, ETeleportType::TeleportPhysics);
            if (!Fall_.IsActive() || (Fall_.GetTime() > .8f && Fall_.GetStill() > .25f) || Fall_.GetTime() > 2.6f) RiseUp();
        }
        else if (P->GetCharacterMovement()->IsMovingOnGround() || P->GetCharacterMovement()->MovementMode == MOVE_None) Down += Dt; // лежит
        if (bWatching && !bLimp && Down > 0) FaceUp(); // тело улеглось, место под ним найдено
        if (bWatching && Watched.IsValid()) Watch(Dt);
        else StopWatch(); // транспорт исчез вместе с фигурой всадника
        if (Down > (bWatching ? WatchedRecoverTime : RecoverTime) || Clock > 6) Land();
        break;
    }
}
