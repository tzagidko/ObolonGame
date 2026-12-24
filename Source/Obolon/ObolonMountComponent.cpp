#include "ObolonMountComponent.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonInteraction.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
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
    for (EObolonMountKind Kind : {EObolonMountKind::Scooter, EObolonMountKind::Horse, EObolonMountKind::Other})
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
    // Прыжок и тормоз там же, где пешком прыжок и присед.
    E->BindAction(Action(TEXT("IA_MountJump"), EInputActionValueType::Boolean, {EKeys::SpaceBar}), ETriggerEvent::Started, this, &UObolonMountComponent::JumpOn);
    UInputAction* BrakeA = Action(TEXT("IA_MountBrake"), EInputActionValueType::Boolean, {EKeys::LeftControl, EKeys::C});
    E->BindAction(BrakeA, ETriggerEvent::Started, this, &UObolonMountComponent::BrakeOn);
    E->BindAction(BrakeA, ETriggerEvent::Completed, this, &UObolonMountComponent::BrakeOff);
    UInputAction* BoostA = Action(TEXT("IA_MountBoost"), EInputActionValueType::Boolean, {EKeys::LeftShift});
    E->BindAction(BoostA, ETriggerEvent::Started, this, &UObolonMountComponent::BoostOn);
    E->BindAction(BoostA, ETriggerEvent::Completed, this, &UObolonMountComponent::BoostOff);
    // Сходят той же кнопкой, что и садятся: она задана в настройках взаимодействия.
    UInputAction* LeaveA = Action(TEXT("IA_Dismount"), EInputActionValueType::Boolean, {});
    for (const auto& Pair : Contexts) for (const FKey& K : UObolonInteractionSettings::Get().InteractKeys) Pair.Value->MapKey(LeaveA, K);
    E->BindAction(LeaveA, ETriggerEvent::Started, this, &UObolonMountComponent::OnLeave);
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

void UObolonMountComponent::Look(AActor* At, float Blend)
{
    if (APlayerController* PC = Player()) PC->SetViewTargetWithBlend(At, Blend, VTBlend_EaseInOut, 2);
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
    if (SinceLook > LookReturn && Ride->GetVelocity().Size2D() > 100)
    {
        const float Part = FMath::Min(1.f, Dt * 2.5f);
        R.Yaw += FMath::FindDeltaAngleDegrees(float(R.Yaw), Yaw) * Part;
        R.Pitch = FMath::Lerp(FRotator::NormalizeAxis(R.Pitch), double(Setup.ViewPitch), Part);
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
    bHadCollision = P->GetActorEnableCollision();
    bHadYaw = P->bUseControllerRotationYaw;
    bWasHidden = P->IsHidden();
    P->SetFootControls(false);
    Move->StopMovementImmediately();
    Move->DisableMovement();
    P->SetActorEnableCollision(false);
    P->bUseControllerRotationYaw = false;
    Hide(true);
    Attach(Blend < 0 ? Setup.MountTime : Blend);
    return true;
}

FTransform UObolonMountComponent::RideGround() const
{
    const IObolonMountable* M = IsValid(Ride) ? Face() : nullptr;
    return M && M->GetSeat() ? M->GetSeat()->GetGroundTransform() : RideAt;
}

// Скелетной модели у персонажа пока нет: он прячется, а в седле сидит временная фигура. С моделью останется видимым сам, без оружия в руках.
void UObolonMountComponent::Hide(bool bOn)
{
    AObolonCharacter* P = Who();
    if (P->GetMesh() && P->GetMesh()->GetSkeletalMeshAsset()) P->ShowGun(!bOn);
    else P->SetActorHiddenInGame(bOn || bWasHidden);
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
    if (APlayerController* PC = Player()) PC->SetControlRotation(FRotator(Setup.ViewPitch, LastYaw, 0));
    if (!Setup.bOwnCamera) return;
    Look(Ride, Blend);
    bLooking = true;
}

void UObolonMountComponent::Sit()
{
    AObolonCharacter* P = Who();
    P->SetFootControls(false); // кнопки, нажатые в том же кадре, что и E
    P->SetActorRelativeLocation(Setup.Offset);
    P->SetActorRelativeRotation(FRotator::ZeroRotator);
    if (P->IsHidden() && Setup.bOwnCamera) if (const IObolonMountable* M = Face()) M->GetSeat()->ShowFigure(true); // из своих глаз фигура закрыла бы вид
    SetDriving(true);
    SetState(EObolonMountState::Mounted);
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
    for (int32 Lap = 0; Lap < 4; ++Lap)
    {
        const FVector2D Out = Setup.HalfSize + FVector2D(Body().GetCapsuleRadius() + 12 + Lap * 45);
        for (const FVector2D& S : Sides) if (CheckSpot(At.GetLocation(), At.TransformPosition(FVector(S.X * Out.X, S.Y * Out.Y, 0)), Centre)) return true;
    }
    return false;
}

bool UObolonMountComponent::TryDismount()
{
    const IObolonMountable* M = Face();
    if (!IsMounted() || !M) return false;
    if (const EObolonMountFail Why = M->GetSeat()->CheckDismount(); Why != EObolonMountFail::None) { Tell(Why); return false; }
    if (!FindDismountSpot(Exit)) { Tell(EObolonMountFail::NoRoom); return false; }
    AObolonCharacter* P = Who();
    SetDriving(false);
    M->GetSeat()->ShowFigure(false);
    P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    From = P->GetActorTransform();
    if (bLooking) Look(P, Setup.DismountTime);
    bLooking = false;
    SetState(EObolonMountState::Dismounting);
    Play(Setup.DismountMontage);
    return true;
}

void UObolonMountComponent::Release()
{
    AObolonCharacter* P = Who();
    SetDriving(false);
    if (IsValid(Ride)) Ride->OnEndPlay.RemoveDynamic(this, &UObolonMountComponent::OnRideEnded);
    P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (const IObolonMountable* M = Face()) if (UObolonMountSeat* Seat = M->GetSeat()) Seat->Release(P);
    if (bLooking) Look(P, 0);
    bLooking = false;
    P->SetActorRotation(FRotator(0, P->GetControlRotation().Yaw, 0));
    P->bUseControllerRotationYaw = bHadYaw;
    Hide(false);
    P->SetActorEnableCollision(bHadCollision);
    Ride = nullptr;
}

void UObolonMountComponent::StandAt(const FVector& Centre)
{
    AObolonCharacter* P = Who();
    P->SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
    P->GetCharacterMovement()->StopMovementImmediately();
    P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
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

void UObolonMountComponent::ThrowOff(FVector Velocity)
{
    if (IsRiding()) Fall(Velocity);
}

// Падаем с того места, где сидели; если там стена — встаём рядом; если негде — место ищет город.
void UObolonMountComponent::Fall(const FVector& Velocity)
{
    AObolonCharacter* P = Who();
    AActor* Old = IsValid(Ride) ? Ride.Get() : nullptr;
    RideAt = RideGround();
    FVector At = P->GetActorLocation();
    const bool bHere = IsFree(At, Old), bFound = bHere || FindDismountSpot(At); // пока транспорт ещё числится за нами
    Release();
    if (bHere)
    {
        if (Old && !Old->IsActorBeingDestroyed()) { Dropped = Old; P->MoveIgnoreActorAdd(Old); }
        P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        P->GetCharacterMovement()->Velocity = Velocity;
        Down = 0;
        SetState(EObolonMountState::Falling);
        Play(Setup.FallMontage);
        return;
    }
    StandAt(At);
    if (AObolonCity* City = bFound ? nullptr : AObolonCity::Get(this)) City->PlaceOnFoot(P, FVector2D(RideAt.GetLocation()) / 100, P->GetControlRotation().Yaw, RideAt.GetLocation().Z);
}

void UObolonMountComponent::Land()
{
    AObolonCharacter* P = Who();
    FVector At = P->GetActorLocation();
    if (!GetWorld()->bIsTearingDown && !IsFree(At, nullptr)) FindDismountSpot(At); // приземлился в сам транспорт
    if (Dropped.IsValid()) P->MoveIgnoreActorRemove(Dropped.Get());
    Dropped = nullptr;
    StandAt(At);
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
        if (Clock >= Setup.MountTime) Sit();
        break;
    }
    case EObolonMountState::Mounted:
        RideAt = RideGround();
        if (IObolonMountable* M = Face()) M->DriveMount(Input);
        Input.bJump = false;
        Follow(Dt);
        break;
    case EObolonMountState::Dismounting:
    {
        const float A = FMath::SmoothStep(0.f, 1.f, Clock / FMath::Max(.01f, Setup.DismountTime));
        P->SetActorLocation(FMath::Lerp(From.GetLocation(), Exit, double(A)), false, nullptr, ETeleportType::TeleportPhysics);
        if (Clock < Setup.DismountTime) break;
        // За это время место могли занять: ищем другое, а если его нет — обратно в седло.
        if (!IsFree(Exit, nullptr) && !FindDismountSpot(Exit)) { Attach(Setup.MountTime); Sit(); Tell(EObolonMountFail::NoRoom); break; }
        Release();
        StandAt(Exit);
        break;
    }
    case EObolonMountState::Falling:
        if (P->GetCharacterMovement()->IsMovingOnGround()) Down += Dt; // лежит
        if (Down > RecoverTime || Clock > 6) Land();
        break;
    }
}
