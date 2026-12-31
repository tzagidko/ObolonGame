// Проверка звука города. Tools\MeasureJump.ps1 -City -Only Sound — место, час, погода, плавная смена, редкие звуки. Описание: Docs/World/Ambience.md.
// Звука здесь нет (-nosound): сверяется, что и как громко должно играть. По этим же числам Tools/Sound/listen.py сводит записи для прослушивания.
#include "ObolonProbeStands.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ObolonAmbience.h"
#include "ObolonHome.h"
#include "ObolonSky.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void AObolonProbe::AddSoundChecks()
{
    struct FScene { const TCHAR* Name; const TCHAR* Place; FVector2D At; float Hour; const TCHAR* Sky; TArray<FString> Any; TArray<FString> Not; float Up = 0; bool bHome = false; };
    static const TArray<FScene> Scenes = {
        {TEXT("двор днём"), TEXT("Yard"), FVector2D(780, -480), 12, TEXT("Fair"), {TEXT("S_Amb_Yard"), TEXT("S_Amb_Day_Birds")}, {TEXT("S_Amb_CityNight1"), TEXT("S_Amb_RainStreet"), TEXT("S_Amb_River")}},
        {TEXT("двор ночью"), TEXT("Yard"), FVector2D(780, -480), 1, TEXT("Fair"), {TEXT("S_Amb_CityNight1"), TEXT("S_Amb_Night_Crickets"), TEXT("S_Amb_Night_Hum")}, {TEXT("S_Amb_Yard"), TEXT("S_Amb_Day_Birds")}},
        {TEXT("набережная"), TEXT("Embankment"), FVector2D(0, 0), 12, TEXT("Fair"), {TEXT("S_Amb_River")}, {TEXT("S_Amb_Yard"), TEXT("S_Amb_CityNight1")}},
        {TEXT("проспект"), TEXT("Avenue"), FVector2D(0, 0), 12, TEXT("Clear"), {TEXT("S_Amb_CityDay"), TEXT("S_Amb_Day_Wind")}, {TEXT("S_Amb_Yard"), TEXT("S_Amb_River")}},
        {TEXT("квартира, сухо"), TEXT("Room"), FVector2D(0, 0), 12, TEXT("Clear"), {TEXT("S_Amb_Room1"), TEXT("S_Amb_Room2")}, {TEXT("S_Amb_RainWindow"), TEXT("S_Amb_RainStreet")}, 0, true},
        {TEXT("крыша в ветер"), TEXT("Roof"), FVector2D(780, -480), 12, TEXT("Rain"), {TEXT("S_Amb_WindStrong")}, {TEXT("S_Amb_Yard")}, 40},
        {TEXT("квартира в дождь"), TEXT("Room"), FVector2D(0, 0), 12, TEXT("Rain"), {TEXT("S_Amb_RainWindow")}, {TEXT("S_Amb_Yard"), TEXT("S_Amb_WindStrong")}, 0, true}};
    struct FMem { float Jump = 0, Took = 0, Sum = 0; TMap<FString, float> Was; int32 Calls = 0; FString Out; };
    const TSharedRef<FMem> M = MakeShared<FMem>();
    auto Sound = [this] { return UObolonAmbience::Get(this); };
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1) || Late(T); };
    auto Now = [](float) { return true; };
    auto Said = [Sound] { FString S; for (const auto& V : Sound()->GetVoices()) S += FString::Printf(TEXT("%s %.2f "), *V.Key, V.Value); return S.TrimEnd(); };
    // Ближайшая к герою клетка нужного места, на суше.
    auto Find = [this, Sound](FName Place, float Shore0, float Shore1)
    {
        const FVector2D Mid(300, 0);
        FVector2D Best = Mid;
        double Near = 1e9;
        for (double X = -1200; X < 1600; X += 8) for (double Y = -1300; Y < 1500; Y += 8)
        {
            const FVector2D P(X, Y);
            const float W = Sound()->WaterAt(P);
            if (Sound()->PlaceAt(P) != Place || W < Shore0 || W > Shore1 || FVector2D::Distance(P, Mid) > Near) continue;
            Best = P;
            Near = FVector2D::Distance(P, Mid);
        }
        return Best;
    };
    for (const FScene& S : Scenes)
    {
        Then([=, this]
        {
            City->SetHours(S.Hour);
            City->SetWeather(S.Sky);
            const auto& Home = UObolonHomeSettings::Get();
            FVector2D At = S.At;
            if (At.IsZero() && !S.bHome) At = S.Place == FString(TEXT("Embankment")) ? Find(S.Place, 8, 17) : Find(S.Place, 80, 300);
            if (S.bHome) City->PlaceAt(Me(), Home.Feet, FRotator(0, Home.Yaw, 0));
            else City->PlaceOnFoot(Me(), At, 0);
        }, Ready);
        // Крыша: герой висит на высоте, местом занята только проверка звука.
        Then([=, this] { if (S.Up > 0) { Me()->GetCharacterMovement()->SetMovementMode(MOVE_Flying); Me()->SetActorLocation(Me()->GetActorLocation() + FVector(0, 0, S.Up * 100), false, nullptr, ETeleportType::TeleportPhysics); } M->Was = Sound()->GetVoices(); M->Jump = 0; }, [=, this](float T)
        {
            const TMap<FString, float> Is = Sound()->GetVoices();
            for (const auto& V : Is) M->Jump = FMath::Max(M->Jump, FMath::Abs(V.Value - M->Was.FindRef(V.Key)));
            for (const auto& V : M->Was) if (!Is.Contains(V.Key)) M->Jump = FMath::Max(M->Jump, V.Value);
            M->Was = Is;
            return T > Sound()->Fade + 1.5f;
        });
        Then([=, this]
        {
            const TMap<FString, float> Is = Sound()->GetVoices();
            bool bAny = false, bNot = true;
            for (const FString& L : S.Any) bAny |= Is.FindRef(L) > .05f;
            for (const FString& L : S.Not) bNot &= Is.FindRef(L) < .002f;
            Check(FString::Printf(TEXT("Звук, %s: своё место и свои петли"), S.Name), Sound()->GetPlace() == S.Place && bAny && bNot, FString::Printf(TEXT("%s: %s; герой %s, глаза %s, земля %.0f см"), *Sound()->GetPlace().ToString(), *Said(), *(Me()->GetActorLocation() / 100).ToCompactString(), *(PC->PlayerCameraManager->GetCameraLocation() / 100).ToCompactString(), City->GroundZ(FVector2D(Me()->GetActorLocation()) / 100)));
            Check(FString::Printf(TEXT("Звук, %s: смена плавная"), S.Name), M->Jump < .02f, FString::Printf(TEXT("за кадр громкость менялась не больше чем на %.3f"), M->Jump));
            M->Out += FString::Printf(TEXT("%s|%s\n"), S.Name, *Said());
            M->Calls = Sound()->GetCalls().Num();
            if (S.Up > 0) Me()->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        }, Now);
        // Двадцать редких звуков подряд: свои для места и ни одного дважды кряду.
        for (int32 I = 0; I < 20; ++I) Then([Sound] { Sound()->CallNow(); }, [](float T) { return T > .05f; });
        Then([=, this]
        {
            const TArray<FString>& All = Sound()->GetCalls();
            int32 Twice = 0;
            bool bOwn = true;
            TSet<FString> Kinds;
            for (int32 I = M->Calls; I < All.Num(); ++I)
            {
                Twice += I > 0 && All[I] == All[I - 1];
                Kinds.Add(All[I]);
                bOwn &= !(S.Hour > 6 && All[I].StartsWith(TEXT("S_Owl"))) && !(S.Hour < 6 && (All[I].StartsWith(TEXT("S_Tit")) || All[I].StartsWith(TEXT("S_Crow")))) && !(S.bHome && All[I].StartsWith(TEXT("S_Tit")));
            }
            Check(FString::Printf(TEXT("Редкие звуки, %s: свои для места и часа, без повтора подряд"), S.Name), All.Num() - M->Calls >= 12 && !Twice && bOwn && Kinds.Num() > 1, FString::Printf(TEXT("%d, повторов %d: %s"), All.Num() - M->Calls, Twice, *FString::Join(Kinds.Array(), TEXT(" "))));
            M->Out += TEXT("  ") + FString::Join(Kinds.Array(), TEXT(" ")) + TEXT("\n");
        }, Now);
    }
    Then([=, this]
    {
        Check(TEXT("Между редкими звуками 10–60 с, смена места за 3–5 с"), Sound()->Pause.X >= 10 && Sound()->Pause.Y <= 60 && Sound()->Fade >= 3 && Sound()->Fade <= 5, FString::Printf(TEXT("%.0f–%.0f с, %.0f с"), Sound()->Pause.X, Sound()->Pause.Y, Sound()->Fade));
        FFileHelper::SaveStringToFile(M->Out, *(FPaths::ProjectSavedDir() / TEXT("Ambience.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        City->SetHours(12);
        City->SetWeather(TEXT("Clear"));
    }, Now);
}
