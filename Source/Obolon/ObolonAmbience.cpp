#include "ObolonAmbience.h"
#include "Obolon.h"
#include "ObolonDaylight.h"
#include "ObolonInterior.h"
#include "ObolonMenu.h"
#include "ObolonSky.h"
#include "ObolonVan.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Misc/PackageName.h"

namespace
{
    const FName Street(TEXT("Street")), Roof(TEXT("Roof")), Underpass(TEXT("Underpass")), Room(TEXT("Room")), Stairwell(TEXT("Stairwell")), Cab(TEXT("Cab"));
    /** Номера из Tools/Sound/zones.py. */
    const FName Zone[] = {TEXT("Yard"), TEXT("Avenue"), TEXT("Embankment"), TEXT("Park"), TEXT("Works")};
    bool IsClosed(FName Place) { return Place == Room || Place == Stairwell || Place == Underpass || Place == Cab; }
}

UObolonAmbience* UObolonAmbience::Get(const UObject* Context)
{
    const UWorld* W = Context ? Context->GetWorld() : nullptr;
    return W ? W->GetSubsystem<UObolonAmbience>() : nullptr;
}

bool UObolonAmbience::Load()
{
    if (bRead) return Zones.Num() > 0;
    bRead = true;
    TArray<uint8> B;
    const FString File = FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/Zones.bin");
    if (!FFileHelper::LoadFileToArray(B, *File) || B.Num() < 24 || FMemory::Memcmp(B.GetData(), "OBZN", 4)) { UE_LOG(LogTemp, Error, TEXT("%s: sound zones are not read"), *File); return false; }
    float Head[3];
    uint32 Size[2];
    FMemory::Memcpy(Head, B.GetData() + 4, 12);
    FMemory::Memcpy(Size, B.GetData() + 16, 8);
    if (B.Num() != 24 + int64(Size[0]) * Size[1] * 2) return false;
    Corner = FVector2D(Head[0], Head[1]);
    Step = Head[2];
    Wide = int32(Size[0]);
    Tall = int32(Size[1]);
    Zones = TArray<uint8>(B.GetData() + 24, Wide * Tall);
    Water = TArray<uint8>(B.GetData() + 24 + Wide * Tall, Wide * Tall);
    return true;
}

FName UObolonAmbience::PlaceAt(FVector2D P) const
{
    const FIntPoint C(FMath::FloorToInt((P.X - Corner.X) / Step), FMath::FloorToInt((P.Y - Corner.Y) / Step));
    return C.X >= 0 && C.Y >= 0 && C.X < Wide && C.Y < Tall ? Zone[FMath::Min<int32>(Zones[C.Y * Wide + C.X], UE_ARRAY_COUNT(Zone) - 1)] : Zone[0];
}

float UObolonAmbience::WaterAt(FVector2D P) const
{
    const FIntPoint C(FMath::FloorToInt((P.X - Corner.X) / Step), FMath::FloorToInt((P.Y - Corner.Y) / Step));
    return C.X >= 0 && C.Y >= 0 && C.X < Wide && C.Y < Tall ? Water[C.Y * Wide + C.X] : 255;
}

USoundBase* UObolonAmbience::Find(const FString& Name)
{
    if (const auto* Was = Known.Find(Name)) return *Was;
    USoundBase* S = nullptr;
    for (const FString& F : Folders)
    {
        if (!FPackageName::DoesPackageExist(F / Name)) continue; // попытка прочитать то, чего нет, останавливает кадр
        S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *F, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (S) break;
    }
    Known.Add(Name, S);
    return S;
}

bool UObolonAmbience::Is(const TArray<FName>& Places, FName Where) const { return Places.Contains(Where) || (!IsClosed(Where) && Places.Contains(Street)); }

float UObolonAmbience::Share(FName Hour, FName Weather) const
{
    const float H = Hour.IsNone() ? 1 : Hour == TEXT("Night") ? Night : 1 - Night;
    const float W = Weather.IsNone() ? 1 : Weather == TEXT("Rain") ? Rain : 1 - Rain;
    return H * W;
}

TMap<FString, float> UObolonAmbience::GetVoices() const
{
    TMap<FString, float> Out;
    for (const auto& V : Voices) if (V.Value.Now > .001f) Out.Add(V.Key, V.Value.Now);
    return Out;
}

void UObolonAmbience::Deinitialize()
{
    for (auto& P : Players) if (IsValid(P.Value)) P.Value->Stop();
    Players.Reset();
    Super::Deinitialize();
}

// Где уши, который час и какая погода: отсюда желаемая громкость каждой петли.
void UObolonAmbience::Hear(const FVector& Eye)
{
    const AObolonCity* City = AObolonCity::Get(this);
    const FVector2D P(Eye.X / 100, Eye.Y / 100);
    Night = FObolonHour::Night(City->GetHours());
    if (const UObolonSky* Sky = City->GetSky()) { Rain = FMath::Clamp(Sky->Look().Wet, 0.f, 1.f); Wind = Sky->Look().Wind; }

    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    const FObolonInteriorDefinition* In = Rooms ? Rooms->Find(Rooms->GetOccupied()) : nullptr;
    const double Above = (Eye.Z - City->GroundZ(P)) / 100; // м
    Outside = PlaceAt(P);
    if (In && In->Acoustics != TEXT("Open")) Place = In->Acoustics == TEXT("Stairwell") ? Stairwell : Room;
    else if (Above < -.8) Place = Underpass;
    else Place = Above > RoofHeight ? Roof : Outside;
    // Камера в салоне машины: улица глуше, дождь стучит по крыше.
    if (const AObolonVan* Car = City->GetCar(); Car && Car->IsInside() && !In) Place = Cab;

    for (auto& V : Voices) V.Value.Want = 0;
    Picked.SetNum(Beds.Num());
    const bool bClosed = IsClosed(Place);
    const float Shore = WaterAt(P);
    for (int32 I = 0; I < Beds.Num(); ++I)
    {
        const FObolonAmbientBed& B = Beds[I];
        const bool bHere = Is(B.Places, Place), bThrough = !bHere && bClosed && Place != Underpass && Is(B.Places, Outside);
        float V = bHere ? B.Volume : bThrough ? B.Volume * Muffle : 0;
        V *= Share(B.Hour, B.Weather) * FMath::Lerp(1.f, FMath::Clamp((Wind - .5f) / 1.3f, 0.f, 1.f), B.Wind);
        if (B.Water > 0) V *= FMath::Square(FMath::Clamp(1 - (Shore - 6) / B.Water, 0.f, 1.f));
        if (V < .004f)
        {
            // Слой уснул и затих: в следующий раз может проснуться другая петля.
            if (Picked[I] > 0) { const FVoice* Was = Voices.Find(B.Loops[Picked[I] - 1]); if (!Was || Was->Now < .001f) Picked[I] = 0; }
            continue;
        }
        if (!Picked[I])
        {
            TArray<int32> Ready;
            for (int32 K = 0; K < B.Loops.Num(); ++K) if (Find(B.Loops[K])) Ready.Add(K);
            if (!Ready.Num()) continue;
            Picked[I] = Ready[FMath::RandHelper(Ready.Num())] + 1;
        }
        FVoice& To = Voices.FindOrAdd(B.Loops[Picked[I] - 1]);
        if (V > To.Want) { To.Want = V; To.bMuffled = bThrough; }
    }
}

// Один редкий звук: список места по весам, в нём — любой, кроме прошлого, со случайной стороны.
void UObolonAmbience::Call(const FVector& Eye)
{
    TArray<const FObolonAmbientCall*> Fit;
    float Sum = 0;
    for (const FObolonAmbientCall& C : Rare)
    {
        const float S = Is(C.Places, Place) ? C.Chance * Share(C.Hour, C.Weather) : 0;
        if (S < .02f) continue;
        Fit.Add(&C);
        Sum += S;
    }
    float Roll = FMath::FRand() * Sum;
    for (const FObolonAmbientCall* C : Fit)
    {
        Roll -= C->Chance * Share(C->Hour, C->Weather);
        if (Roll > 0 && C != Fit.Last()) continue;
        TArray<FString> Ready;
        for (const FString& S : C->Sounds) if (S != Last && Find(S)) Ready.Add(S);
        if (!Ready.Num()) return;
        Last = Ready[FMath::RandHelper(Ready.Num())];
        Calls.Add(Last);
        const float Loud = C->Volume * UObolonVideo::Get().Ambience / 100.f;
        if (Loud <= 0 || !GetWorld()->GetAudioDeviceRaw()) return;
        const FVector To = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(C->Far.X, C->Far.Y) * 100 + FVector(0, 0, FMath::FRandRange(100.f, 900.f));
        if (!Falloff)
        {
            Falloff = NewObject<USoundAttenuation>(this);
            Falloff->Attenuation.AttenuationShapeExtents = FVector(1200, 0, 0);
            Falloff->Attenuation.FalloffDistance = 14000;
        }
        UGameplayStatics::PlaySoundAtLocation(this, Find(Last), Eye + To, Loud, FMath::FRandRange(.95f, 1.05f), 0, Falloff);
        return;
    }
}

void UObolonAmbience::Tick(float Dt)
{
    Super::Tick(Dt);
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City || !PC || !PC->PlayerCameraManager || City->IsHolding() || !Load()) return;
    const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
    if ((Look -= Dt) <= 0) { Look = .25f; Hear(Eye); }
    if ((Wait -= Dt) <= 0) { Wait = FMath::FRandRange(Pause.X, Pause.Y); Call(Eye); }

    const float Loud = UObolonVideo::Get().Ambience / 100.f;
    const bool bSounds = GetWorld()->GetAudioDeviceRaw() != nullptr;
    for (auto& [Name, V] : Voices)
    {
        // Ровный ход: до новой громкости — за Fade секунд, какой бы тихой ни была петля.
        if (FMath::Abs(V.Want - V.Goal) > .01f || V.Rate <= 0) { V.Goal = V.Want; V.Rate = FMath::Max(.05f, FMath::Abs(V.Want - V.Now)) / FMath::Max(.1f, Fade); }
        V.Now = FMath::FInterpConstantTo(V.Now, V.Want, Dt, V.Rate);
        if (!bSounds) continue;
        TObjectPtr<UAudioComponent>& Who = Players.FindOrAdd(Name);
        const float Now = V.Now * Loud;
        if (Now < .001f) { if (IsValid(Who) && Who->IsPlaying()) Who->Stop(); continue; }
        if (!IsValid(Who))
        {
            Who = UGameplayStatics::CreateSound2D(this, Find(Name), .001f, 1, 0, nullptr, false, false);
            if (!Who) continue;
            Who->bAllowSpatialization = false;
            Who->bIsUISound = false;
        }
        // С середины: иначе каждый вход во двор начинался бы с одной и той же птицы.
        if (!Who->IsPlaying()) Who->Play(FMath::FRandRange(0.f, FMath::Max(0.f, Who->Sound->GetDuration() - 1)));
        Who->SetVolumeMultiplier(Now);
        Who->SetLowPassFilterEnabled(V.bMuffled);
        Who->SetLowPassFilterFrequency(MuffleCut);
    }
}
