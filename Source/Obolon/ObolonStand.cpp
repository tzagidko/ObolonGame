#include "ObolonStand.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonHorse.h"
#include "ObolonInteractPrivate.h"
#include "ObolonInterior.h"
#include "ObolonMount.h"
#include "ObolonMountSubsystem.h"
#include "ObolonScooter.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- Верёвка

void UObolonRopeComponent::Hide()
{
    bLaid = false;
    if (Tube) Tube->SetVisibility(false);
}

void UObolonRopeComponent::Lay(const FVector& A, const FVector& B, double Floor, const FTransform& Body, int32 Rings, float Sway)
{
    Rings = FMath::Clamp(Rings, 4, 32);
    const double D = FVector::Dist(A, B);
    // Парабола той же длины, что верёвка: чем дальше лошадь, тем меньше провисание, а натянутая — прямая.
    Sag = D < Length ? FMath::Min(FMath::Sqrt(3. * D * (Length - D) / 8), Length * .45) : 0;
    const FVector Side = FVector(-(B - A).Y, (B - A).X, 0).GetSafeNormal();
    Line.SetNum(Rings + 1);
    for (int32 I = 0; I <= Rings; ++I)
    {
        const double T = double(I) / Rings, Bow = 4 * T * (1 - T);
        FVector P = FMath::Lerp(A, B, T) - FVector(0, 0, Sag * Bow) + Side * (Sway * Bow * Sag * .05);
        if (I && I < Rings)
        {
            P.Z = FMath::Max(P.Z, Floor + Radius + .5);
            // Грудь и передние ноги: верёвка обходит их спереди.
            FVector L = Body.InverseTransformPosition(P);
            if (FMath::Abs(L.Y) < 48 && L.X < 98 && L.X > -120 && L.Z < 165) { L.X = 98; P = Body.TransformPosition(L); }
        }
        Line[I] = P;
    }

    constexpr int32 Sides = 6;
    TArray<FVector> V, N;
    TArray<int32> F;
    TArray<FVector2D> UV;
    TArray<FColor> C;
    TArray<FProcMeshTangent> Tan;
    V.Reserve((Rings + 1) * Sides);
    N.Reserve((Rings + 1) * Sides);
    const FTransform Own = GetComponentTransform();
    for (int32 I = 0; I <= Rings; ++I)
    {
        const FVector Dir = (Line[FMath::Min(I + 1, Rings)] - Line[FMath::Max(I - 1, 0)]).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
        FVector X, Y;
        // Одна и та же опора у всех колец: труба не перекручивается.
        X = (Side.IsNearlyZero() ? FVector::RightVector : Side);
        X = (X - Dir * (X | Dir)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        Y = Dir ^ X;
        for (int32 K = 0; K < Sides; ++K)
        {
            const double Q = UE_TWO_PI * K / Sides;
            const FVector Out = X * FMath::Cos(Q) + Y * FMath::Sin(Q);
            V.Add(Own.InverseTransformPosition(Line[I] + Out * Radius));
            N.Add(Own.InverseTransformVectorNoScale(Out));
        }
    }
    if (!Tube)
    {
        Tube = NewObject<UProceduralMeshComponent>(GetOwner());
        Tube->SetupAttachment(this);
        Tube->bUseComplexAsSimpleCollision = false;
        Tube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tube->SetCanEverAffectNavigation(false);
        Tube->RegisterComponent();
    }
    if (Built != Rings)
    {
        for (int32 I = 0; I < Rings; ++I) for (int32 K = 0; K < Sides; ++K)
        {
            const int32 P = I * Sides + K, Q = I * Sides + (K + 1) % Sides;
            F.Append({P, Q, P + Sides, Q, Q + Sides, P + Sides});
        }
        UV.SetNumZeroed(V.Num());
        Tube->CreateMeshSection(0, V, F, N, UV, C, Tan, false);
        if (AObolonCity* City = AObolonCity::Get(this)) Tube->SetMaterial(0, City->Tint(Colour));
        Built = Rings;
    }
    else Tube->UpdateMeshSection(0, V, N, UV, C, Tan);
    if (!bLaid) Tube->SetVisibility(true);
    bLaid = true;
}

// ---------------------------------------------------------------- Общее

namespace ObolonStand
{
    TArray<TArray<double>> Rows(const FString& Text)
    {
        TArray<TArray<double>> Out;
        TArray<FString> List, One;
        Text.ParseIntoArray(List, TEXT(";"));
        for (const FString& S : List)
        {
            S.TrimStartAndEnd().ParseIntoArray(One, TEXT(" "));
            TArray<double>& R = Out.AddDefaulted_GetRef();
            for (const FString& N : One) R.Add(FCString::Atod(*N));
            while (R.Num() < 3) R.Add(0);
        }
        return Out;
    }
    UObolonMountSeat* SeatOf(AActor* A)
    {
        const IObolonMountable* M = Cast<IObolonMountable>(A);
        return M ? M->GetSeat() : nullptr;
    }
}

AObolonMountStand::AObolonMountStand()
{
    PrimaryActorTick.bCanEverTick = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    ObolonObj::Solid(Body);
}

void AObolonMountStand::Setup(const FObolonCellObject& Object)
{
    StandID = Object.ObjectId;
    Cell = Object.Cell;
    Title = FText::FromString(Object.Param(TEXT("Name")));
    ObolonObj::SetBody(this, Body, Object.Param(TEXT("Mesh")));
    bDamaged = Object.Number(TEXT("Damaged")) > 0;
    Reach = Object.Number(TEXT("Reach"), Reach);
    InteractionDistance = Object.Number(TEXT("Distance"), InteractionDistance);
    const TArray<TArray<double>> Places = ObolonStand::Rows(Object.Param(TEXT("Slots"))), Points = ObolonStand::Rows(Object.Param(TEXT("Ties"))), Bad = ObolonStand::Rows(Object.Param(TEXT("Bad")).Replace(TEXT(" "), TEXT(";")));
    Slots.Reset();
    for (int32 I = 0; I < Places.Num(); ++I)
    {
        FObolonStandSlot& S = Slots.AddDefaulted_GetRef();
        S.Place = FTransform(FRotator(0, Places[I][2], 0), FVector(Places[I][0], Places[I][1], 0));
        S.Tie = Points.IsValidIndex(I) ? FVector(Points[I][0], Points[I][1], Points[I][2]) : FVector(0, Places[I][1], 100);
        S.bBroken = bDamaged;
    }
    for (const TArray<double>& B : Bad) if (Slots.IsValidIndex(int32(B[0]))) Slots[int32(B[0])].bBroken = true;
}

FTransform AObolonMountStand::GetPlace(int32 I) const
{
    if (!Slots.IsValidIndex(I)) return GetActorTransform();
    FTransform T = Slots[I].Place * GetActorTransform();
    T.SetRotation(FRotator(0, T.Rotator().Yaw, 0).Quaternion()); // стойка может стоять по уклону, транспорт найдёт землю сам
    return T;
}

bool AObolonMountStand::PlaceOf(const FObolonCellObject& Object, int32 I, FTransform& Out)
{
    const TArray<TArray<double>> Places = ObolonStand::Rows(Object.Param(TEXT("Slots")));
    if (!Places.IsValidIndex(I) || Places[I].Num() < 3) return false;
    Out = FTransform(FRotator(0, Places[I][2], 0), FVector(Places[I][0], Places[I][1], 0)) * Object.Transform;
    Out.SetRotation(FRotator(0, Out.Rotator().Yaw, 0).Quaternion());
    return true;
}

FVector AObolonMountStand::GetTie(int32 I) const { return GetActorTransform().TransformPosition(Slots.IsValidIndex(I) ? Slots[I].Tie : FVector(0, 0, 100)); }

FName AObolonMountStand::GetOccupant(int32 I) const
{
    const auto* Mounts = UObolonMountSubsystem::Get(this);
    return Mounts ? Mounts->FindAt(StandID, I) : NAME_None;
}

TArray<int32> AObolonMountStand::GetOccupiedSlots() const
{
    TArray<int32> Out;
    for (int32 I = 0; I < Slots.Num(); ++I) if (!GetOccupant(I).IsNone()) Out.Add(I);
    return Out;
}

int32 AObolonMountStand::FindFree(int32 Near) const
{
    int32 Best = INDEX_NONE;
    for (int32 I = 0; I < Slots.Num(); ++I)
        if (!Slots[I].bBroken && GetOccupant(I).IsNone() && (Best == INDEX_NONE || FMath::Abs(I - Near) < FMath::Abs(Best - Near))) Best = I;
    return Best;
}

int32 AObolonMountStand::Aimed(const AActor* User) const
{
    int32 Best = INDEX_NONE;
    double Least = MAX_dbl;
    FVector Eye = User ? User->GetActorLocation() : GetActorLocation();
    FRotator Turn = FRotator::ZeroRotator;
    if (const APawn* P = Cast<APawn>(User)) { Eye = P->GetPawnViewLocation(); Turn = P->GetViewRotation(); }
    if (const AObolonCharacter* Who = Cast<AObolonCharacter>(User)) { FVector Dir; Who->GetLookRay(Eye, Dir); } // под прицелом, как и сама подсказка
    for (int32 I = 0; I < Slots.Num(); ++I)
    {
        const double D = FMath::PointDistToSegment(GetTie(I), Eye, Eye + Turn.Vector() * 650);
        if (D < Least) { Least = D; Best = I; }
    }
    return Best;
}

AActor* AObolonMountStand::FindMount(int32 Slot, bool& bFallen) const
{
    bFallen = false;
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!Registry) return nullptr;
    const FVector At = GetPlace(Slot).GetLocation();
    AActor* Best = nullptr;
    double Least = Reach;
    for (const FName Id : Registry->GetObjects(UObolonMountSubsystem::Category))
    {
        AActor* A = Registry->GetCellObjectActor(Id);
        const IObolonMountable* M = Cast<IObolonMountable>(A);
        const UObolonMountSeat* Seat = M ? M->GetSeat() : nullptr;
        if (!Seat || M->GetKind() != GetKind() || Seat->GetRider() || Seat->IsTied() || Seat->IsLed() || M->IsMountDown() || M->IsMountAirborne() || FMath::Abs(M->GetMountSpeed()) > 5) continue;
        const FVector Ground = Seat->GetGround();
        const double D = FVector::Dist2D(Ground, At);
        if (D > Least || FMath::Abs(Ground.Z - At.Z) > 160) continue;
        Least = D;
        Best = A;
        const AObolonScooterPawn* S = Cast<AObolonScooterPawn>(A);
        bFallen = S && S->IsToppled();
    }
    return Best;
}

AObolonMountStand::FPlan AObolonMountStand::Plan(const AActor* User) const
{
    FPlan P;
    P.Slot = Aimed(User);
    if (!bUsable || bDamaged || P.Slot == INDEX_NONE) { P.Act = EObolonStandAct::Broken; return P; }
    bool bFallen = false;
    AActor* Mount = FindMount(P.Slot, bFallen);
    const bool bTaken = !GetOccupant(P.Slot).IsNone();
    if (!Mount)
    {
        P.Act = bTaken ? EObolonStandAct::Take : Slots[P.Slot].bBroken ? EObolonStandAct::Broken : EObolonStandAct::NoMount;
        return P;
    }
    if (!bTaken && Slots[P.Slot].bBroken) { P.Act = EObolonStandAct::Broken; return P; }
    if (bTaken) P.Slot = FindFree(P.Slot);
    if (P.Slot == INDEX_NONE) { P.Slot = Aimed(User); P.Act = EObolonStandAct::Busy; return P; }
    P.Mount = Mount;
    if (bFallen) { P.Act = EObolonStandAct::Fallen; return P; }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Seen.Slot != P.Slot || Seen.Mount != P.Mount || Now > SeenAt + .5 || Now < SeenAt)
    {
        Seen = P;
        Seen.Act = ObolonStand::SeatOf(Mount)->FindWay(GetPlace(P.Slot), this, User) ? EObolonStandAct::Put : EObolonStandAct::NoWay;
        SeenAt = Now;
    }
    P.Act = Seen.Act;
    return P;
}

void AObolonMountStand::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    const FPlan P = Plan(User);
    const bool bGood = P.Act == EObolonStandAct::Put || P.Act == EObolonStandAct::Take;
    ObolonObj::Base(D, StandID, Title, UObolonInteractionSettings::Get().PriorityVehicle + 1, InteractionDistance);
    ObolonUse::Fill(D, P.Act == EObolonStandAct::Take ? TEXT("Stand.Take") : TEXT("Stand.Put"), EObolonInteractionType::Use, Words(bGood ? P.Act : EObolonStandAct::Put), P.Act == EObolonStandAct::Put ? HoldTime() : 0);
    if (!bGood) ObolonUse::Deny(D, Words(P.Act));
    Detail(D, P);
}

void AObolonMountStand::OnUsed_Implementation(AActor* User)
{
    SeenAt = -1; // за время удержания на пути мог кто-то встать
    const FPlan P = Plan(User);
    if (P.Act == EObolonStandAct::Put) { if (!Put(P.Mount.Get(), P.Slot, User)) ObolonObj::Say(User, Words(EObolonStandAct::NoWay)); }
    else if (P.Act == EObolonStandAct::Take) Take(P.Slot, User);
    else ObolonObj::Say(User, Words(P.Act));
}

bool AObolonMountStand::Put(AActor* Mount, int32 I, AActor* User)
{
    UObolonMountSeat* Seat = ObolonStand::SeatOf(Mount);
    const IObolonMountable* M = Cast<IObolonMountable>(Mount);
    if (!Seat || M->GetKind() != GetKind() || !bUsable || bDamaged || !Slots.IsValidIndex(I) || Slots[I].bBroken || !GetOccupant(I).IsNone() || Seat->IsTied() || Seat->GetRider()) return false;
    if (!Seat->FindWay(GetPlace(I), this, User) || !Seat->TieTo(this, I, User)) return false;
    ObolonState::Play(this, GetKind() == EObolonMountKind::Horse ? TEXT("Search") : TEXT("Lever"), .6f);
    SlotChanged(I);
    return true;
}

bool AObolonMountStand::Take(int32 I, AActor* User)
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    UObolonMountSeat* Seat = Registry ? ObolonStand::SeatOf(Registry->GetCellObjectActor(GetOccupant(I))) : nullptr;
    if (!Seat || Seat->GetRider()) return false;
    Seat->Untie(true);
    ObolonState::Play(this, GetKind() == EObolonMountKind::Horse ? TEXT("Search") : TEXT("Handle"), .6f);
    return true;
}

void AObolonMountStand::GetHighlightParts(TArray<UMeshComponent*>& Parts) const { Parts.Add(Body); }

// ---------------------------------------------------------------- Коновязь

AObolonHitchingPost::AObolonHitchingPost()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork; // голова уже повернулась
    Title = FText::FromString(TEXT("Коновязь"));
}

FText AObolonHitchingPost::Words(EObolonStandAct Act) const
{
    static const TCHAR* Lines[] = {TEXT(""), TEXT("Привязать лошадь"), TEXT("Отвязать лошадь"), TEXT("Место занято"), TEXT("Коновязь повреждена"), TEXT("Рядом нет лошади"), TEXT(""), TEXT("Лошади сюда не подойти")};
    return ObolonObj::T(Lines[int32(Act)]);
}

void AObolonHitchingPost::Setup(const FObolonCellObject& Object)
{
    Super::Setup(Object);
    RopeLength = Object.Number(TEXT("Rope"), RopeLength);
    TArray<FString> List;
    Object.Param(TEXT("Tint"), TEXT("b79a6a")).ParseIntoArray(List, TEXT(" "));
    Tints.Reset();
    for (const FString& S : List) Tints.Add(FParse::HexNumber(*S));
}

void AObolonHitchingPost::BeginPlay()
{
    Super::BeginPlay();
    Ropes.SetNum(Slots.Num());
    Knots.SetNum(Slots.Num());
    GetWorldTimerManager().SetTimer(Timer, this, &AObolonHitchingPost::Look, .5f, true, .1f); // лошадь появляется и уходит вместе со своей ячейкой
}

void AObolonHitchingPost::SlotChanged(int32 I) { Look(); }

// Есть ли кого держать: пока у стойки никого нет, она не тикает.
void AObolonHitchingPost::Look()
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    bool bAny = false;
    for (int32 I = 0; I < Slots.Num() && Registry; ++I)
    {
        const UObolonMountSeat* Seat = ObolonStand::SeatOf(Registry->GetCellObjectActor(GetOccupant(I)));
        const bool bOn = Seat && Seat->IsTied() && !Seat->IsLed(true);
        bAny |= bOn;
        if (bOn && !Ropes[I])
        {
            Ropes[I] = NewObject<UObolonRopeComponent>(this);
            Ropes[I]->SetupAttachment(Body);
            Ropes[I]->Length = RopeLength;
            Ropes[I]->Colour = Tints.Num() ? Tints[I % Tints.Num()] : 0xb79a6a;
            Ropes[I]->RegisterComponent();
            Knots[I] = NewObject<UStaticMeshComponent>(this);
            Knots[I]->SetupAttachment(Body);
            Knots[I]->SetStaticMesh(ObolonObj::MeshOf(TEXT("/Game/Obolon/Props/Hitching/SM_HitchRopeKnot")));
            Knots[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Knots[I]->SetRelativeLocation(Slots[I].Tie);
            Knots[I]->RegisterComponent();
        }
        if (Knots[I]) Knots[I]->SetVisibility(bOn);
        if (!bOn && Ropes[I]) Ropes[I]->Hide();
    }
    if (bAny != IsActorTickEnabled()) SetActorTickEnabled(bAny);
}

void AObolonHitchingPost::Tick(float Dt)
{
    Super::Tick(Dt);
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    if (!PC || !PC->PlayerCameraManager || !Registry) return;
    const double Far = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation());
    const bool bNear = Far < RopeNear;
    SetActorTickInterval(bNear ? 0.f : Far < RopeFar ? .1f : .5f);
    for (int32 I = 0; I < Slots.Num(); ++I)
    {
        if (!Ropes.IsValidIndex(I) || !Ropes[I]) continue;
        const AObolonHorseCharacter* Horse = Cast<AObolonHorseCharacter>(Registry->GetCellObjectActor(GetOccupant(I)));
        if (!Horse || !Horse->GetSeat()->IsTied() || Horse->GetSeat()->IsLed(true) || Far > RopeFar) { Ropes[I]->Hide(); continue; }
        FTransform Ground = Horse->GetSeat()->GetGroundTransform();
        Ground.SetScale3D(Horse->GetActorScale3D()); // грудь и ноги — от роста лошади
        Ropes[I]->Lay(GetTie(I), Horse->GetHalterRing(), Ground.GetLocation().Z, Ground, bNear ? 16 : 7, FMath::Sin(GetWorld()->GetTimeSeconds() * 1.3 + I * 2));
        ++Updates;
    }
}

// ---------------------------------------------------------------- Парковка самокатов

AObolonScooterParking::AObolonScooterParking()
{
    Title = FText::FromString(TEXT("Парковка самокатов"));
    Reach = 700;
}

FText AObolonScooterParking::Words(EObolonStandAct Act) const
{
    static const TCHAR* Lines[] = {TEXT(""), TEXT("Припарковать самокат"), TEXT("Выкатить самокат"), TEXT("Место занято"), TEXT("Место повреждено"), TEXT("Рядом нет самоката"), TEXT("Сначала поднимите самокат"), TEXT("Самокат сюда не провести")};
    return ObolonObj::T(Lines[int32(Act)]);
}

void AObolonScooterParking::Setup(const FObolonCellObject& Object)
{
    Super::Setup(Object);
    if (const FString* P = Object.Params.Find(TEXT("Power"))) Power = FName(**P);
    bChargingSupported = Object.Number(TEXT("Charge")) > 0;
    ChargeRate = Object.Number(TEXT("Rate"), ChargeRate * 60) / 60;
    LampAt.Reset();
    for (const TArray<double>& P : ObolonStand::Rows(Object.Param(TEXT("Lamps")))) LampAt.Add(FVector(P[0], P[1], P[2]));
    LightAt.Reset();
    for (const TArray<double>& P : ObolonStand::Rows(Object.Param(TEXT("Light")))) LightAt = FVector(P[0], P[1], P[2]);
}

void AObolonScooterParking::BeginPlay()
{
    Super::BeginPlay();
    for (const FVector& At : LampAt)
    {
        auto* L = NewObject<UStaticMeshComponent>(this);
        L->SetupAttachment(Body);
        L->SetRelativeLocation(At);
        L->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        L->SetCastShadow(false);
        L->RegisterComponent();
        Lamps.Add(L);
    }
    if (LightAt)
    {
        Light = NewObject<UPointLightComponent>(this);
        Light->SetupAttachment(Body);
        Light->SetRelativeLocation(*LightAt);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(7);
        Light->SetLightColor(FLinearColor(1.f, .8f, .55f));
        Light->SetAttenuationRadius(650);
        Light->SetSourceRadius(6);
        Light->SetCastShadows(false);
        Light->MaxDrawDistance = 5500;
        Light->MaxDistanceFadeRange = 1200;
        Light->SetVisibility(false);
        Light->RegisterComponent();
    }
    if (LampAt.Num() || Light) GetWorldTimerManager().SetTimer(Timer, this, &AObolonScooterParking::Show, 1, true);
    Show();
}

bool AObolonScooterParking::IsPowerAvailable() const
{
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    return !Power.IsNone() && Rooms && Rooms->HasPower(Power);
}

int32 AObolonScooterParking::GetLamp(int32 I) const
{
    if (!Slots.IsValidIndex(I) || Slots[I].bBroken || !CanCharge()) return 2;
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    const AObolonScooterPawn* S = Registry ? Cast<AObolonScooterPawn>(Registry->GetCellObjectActor(GetOccupant(I))) : nullptr;
    return S && S->IsCharging() ? 0 : 1;
}

void AObolonScooterParking::Show()
{
    static const TCHAR* Models[] = {TEXT("/Game/Obolon/Props/ScooterParking/SM_ScooterDock_Lamp_On"), TEXT("/Game/Obolon/Props/ScooterParking/SM_ScooterDock_Lamp_Free"), TEXT("/Game/Obolon/Props/ScooterParking/SM_ScooterDock_Lamp_Off")};
    for (int32 I = 0; I < Lamps.Num(); ++I)
        if (UStaticMesh* Mesh = ObolonObj::MeshOf(Models[GetLamp(I)]); Mesh && Lamps[I] && Lamps[I]->GetStaticMesh() != Mesh) Lamps[I]->SetStaticMesh(Mesh);
    if (Light && Light->IsVisible() != IsPowerAvailable()) Light->SetVisibility(IsPowerAvailable());
}

void AObolonScooterParking::Detail(FObolonInteractionData& D, const FPlan& P) const
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    const AActor* A = P.Mount.IsValid() ? P.Mount.Get() : Registry ? Registry->GetCellObjectActor(GetOccupant(P.Slot)) : nullptr;
    const AObolonScooterPawn* S = Cast<AObolonScooterPawn>(A);
    if (!S) { if (bChargingSupported && !IsPowerAvailable()) D.Details = ObolonObj::T(TEXT("Зарядка обесточена")); return; }
    const FString Charge = FString::Printf(TEXT("Заряд %.0f %%"), S->GetCharge());
    D.Details = FText::FromString(S->IsCharging() ? Charge + TEXT(", заряжается") : bChargingSupported && !IsPowerAvailable() ? Charge + TEXT(", зарядка обесточена") : Charge);
}
