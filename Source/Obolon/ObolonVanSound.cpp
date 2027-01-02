#include "ObolonVanSound.h"
#include "ObolonVanMove.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace ObolonVanVoice
{
    const TCHAR* const Dir = TEXT("/Game/Obolon/Mounts/Van/Sound/S_Car_");
    const TCHAR* const Scooter = TEXT("/Game/Obolon/Mounts/Scooter/S_Scooter_");
    const TCHAR* const Names[UObolonVanSound::Loops] = {TEXT("Idle"), TEXT("Low"), TEXT("Mid"), TEXT("High"), TEXT("Coast"), TEXT("Crank"), TEXT("Asphalt"), TEXT("Gravel"), TEXT("Wipers"), TEXT("Pour"), TEXT("Rattle")};
    /** При каких оборотах записаны петли мотора. */
    constexpr float Recorded[5] = {800, 1800, 2750, 3500, 2750};
    /** Тише этого — молчит. */
    constexpr float Still = .01f;
}

const TCHAR* UObolonVanSound::NameOf(int32 I) { return I >= 0 && I < Loops ? ObolonVanVoice::Names[I] : TEXT(""); }

USoundBase* UObolonVanSound::Find(const FString& Name, const TCHAR* From)
{
    const FString Package = From + Name;
    if (const TObjectPtr<USoundBase>* Old = Known.Find(Package)) return *Old;
    USoundBase* S = FPackageName::DoesPackageExist(Package) ? LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package))) : nullptr;
    return Known.Add(Package, S);
}

void UObolonVanSound::Load()
{
    if (Falloff) return;
    Falloff = NewObject<USoundAttenuation>(this);
    Falloff->Attenuation.AttenuationShapeExtents = FVector(700, 0, 0); // камера за кормой — внутри
    Falloff->Attenuation.FalloffDistance = 5500;
    for (int32 I = 0; I < Loops; ++I)
    {
        UAudioComponent* C = nullptr;
        if (USoundBase* S = Find(NameOf(I), I == Rattle ? ObolonVanVoice::Scooter : ObolonVanVoice::Dir))
        {
            C = NewObject<UAudioComponent>(GetOwner());
            C->SetupAttachment(this);
            C->bAutoActivate = false;
            C->SetSound(S);
            C->AttenuationSettings = Falloff;
            C->RegisterComponent();
        }
        Voices.Add(C);
    }
}

int32 UObolonVanSound::CountFiles() const { int32 N = 0; for (const UAudioComponent* C : Voices) N += C != nullptr; return N; }
int32 UObolonVanSound::CountLoops() const { int32 N = 0; for (const float V : Loud) N += V > ObolonVanVoice::Still; return N; }

void UObolonVanSound::EndPlay(const EEndPlayReason::Type Reason)
{
    Hush();
    Super::EndPlay(Reason);
}

void UObolonVanSound::Hush()
{
    for (UAudioComponent* C : Voices) if (C && C->IsPlaying()) C->Stop();
    for (const auto& C : {Starter, Tyres}) if (C.IsValid()) C->Stop();
    for (float& V : Loud) V = 0;
    bSkids = false;
}

bool UObolonVanSound::IsQuiet() const { return CountLoops() == 0 && !bSkids; }

void UObolonVanSound::Blend(float Rpm, float Gas, float (&Out)[5])
{
    const float A = FMath::SmoothStep(950.f, 1450.f, Rpm), B = FMath::SmoothStep(1950.f, 2550.f, Rpm), C = FMath::SmoothStep(2850.f, 3350.f, Rpm);
    // Газ отпущен, а обороты держит дорога: накат.
    const float Roll = (1 - Gas) * FMath::SmoothStep(900.f, 1500.f, Rpm);
    const float Share[5] = {1 - A, A * (1 - B), A * B * (1 - C), A * B * C, 0};
    for (int32 I = 0; I < 5; ++I) Out[I] = FMath::Sqrt(I == Coast ? Roll : Share[I] * (1 - Roll));
}

void UObolonVanSound::Sing(const FNow& N, float Dt)
{
    const auto& S = UObolonVanSettings::Get();
    Effort = FMath::FInterpTo(Effort, N.bMotor && !N.bCough ? N.Gas : 0.f, Dt, 7);
    Since += Dt;
    Ducked = FMath::Max(0.f, Ducked - Dt);
    float Want[Loops] = {}, Motor[5];
    Blend(N.Rpm, Effort, Motor);
    // Первые секунды мотор слышен из записи запуска. Дали газ раньше — петли вступают сразу.
    const float Ready = FMath::Max(FMath::SmoothStep(1.8f, 3.2f, Since), FMath::SmoothStep(.8f, 1.2f, Since) * Effort);
    const float Power = N.bMotor ? S.MotorVolume * FMath::Lerp(.5f, 1.f, Effort) * Ready * (Ducked > 0 ? .35f : 1.f) * (N.bCough ? .45f : 1.f) : 0;
    for (int32 I = 0; I < 5; ++I)
    {
        Want[I] = Motor[I] * Power;
        Tone[I] = FMath::Clamp(N.Rpm / ObolonVanVoice::Recorded[I], .65f, 1.5f);
    }
    const float V = FMath::Clamp(FMath::Abs(N.Kmh) / S.RoadKmh, 0.f, 1.f), Roll = FMath::Pow(V, .7f) * S.RoadVolume;
    Want[Crank] = N.bCrank ? .8f * S.NoiseVolume : 0;
    Want[Asphalt] = N.bRoad ? Roll : 0;
    Want[Gravel] = N.bRoad ? 0 : FMath::Min(1.f, Roll * 1.6f);
    Want[Wipers] = N.bWipe ? .45f * S.NoiseVolume : 0;
    Want[Pour] = N.bPour ? .8f * S.NoiseVolume : 0;
    Want[Rattle] = N.Loose * FMath::Min(1.f, V * 2.5f) * .6f * S.NoiseVolume;
    Tone[Crank] = Tone[Wipers] = Tone[Pour] = 1;
    Tone[Asphalt] = .75f + .45f * V;
    Tone[Gravel] = .8f + .5f * V;
    Tone[Rattle] = .7f + .3f * V;
    for (int32 I = 0; I < Loops; ++I)
    {
        // Стихает быстрее, чем разгорается; к нулю подходит за конечное время, поэтому ни одна петля не остаётся играть еле слышно.
        Loud[I] = Want[I] > Loud[I] ? FMath::FInterpTo(Loud[I], Want[I], Dt, 9) : FMath::Max(Want[I], FMath::FInterpTo(Loud[I], Want[I], Dt, 11) - .15f * Dt);
        UAudioComponent* C = Voices.IsValidIndex(I) ? Voices[I].Get() : nullptr;
        if (!C) continue;
        if (Loud[I] > ObolonVanVoice::Still)
        {
            C->SetVolumeMultiplier(Loud[I]);
            C->SetPitchMultiplier(Tone[I]);
            if (!C->IsPlaying()) C->Play(I == Wipers || I == Crank ? 0.f : FMath::FRandRange(0.f, 3.f)); // взмах начинается вместе с дворником
        }
        else if (C->IsPlaying()) C->Stop();
    }
}

UAudioComponent* UObolonVanSound::Play(const TCHAR* Name, float Volume, int32 Count, float Pitch, const TCHAR* From)
{
    const FString Full = Count > 1 ? FString::Printf(TEXT("%s%d"), Name, FMath::RandRange(1, Count)) : FString(Name);
    Played.Add(Full);
    if (Played.Num() > 400) Played.RemoveAt(0, 200);
    USoundBase* S = Find(Full, From ? From : ObolonVanVoice::Dir);
    return S ? UGameplayStatics::SpawnSoundAttached(S, this, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, Volume * UObolonVanSettings::Get().NoiseVolume, Pitch * FMath::FRandRange(.97f, 1.03f), 0, Falloff) : nullptr;
}

void UObolonVanSound::Start()
{
    Since = 0;
    Starter = Play(TEXT("Start"), .9f);
}

void UObolonVanSound::Stop(bool bStalled)
{
    if (Starter.IsValid()) Starter->FadeOut(.15f, 0);
    Starter = nullptr;
    Play(bStalled ? TEXT("Stall") : TEXT("Stop"), .8f);
    for (int32 I = 0; I < 5; ++I) Loud[I] = FMath::Min(Loud[I], .15f); // дальше — запись
}

void UObolonVanSound::Rev()
{
    Ducked = 1.5f;
    Play(TEXT("Rev"), .9f);
}

void UObolonVanSound::Skid(bool bOn, bool bRoad)
{
    if (bOn == bSkids) return;
    bSkids = bOn;
    if (bOn) { Tyres = Play(bRoad ? TEXT("Skid") : TEXT("GravelStop"), .8f); return; }
    if (Tyres.IsValid()) Tyres->FadeOut(.25f, 0);
    Tyres = nullptr;
}
