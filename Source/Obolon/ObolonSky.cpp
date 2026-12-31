#include "ObolonSky.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ObolonDaylight.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** Радиус купола, см: дальше 8,5 км, иначе тушь примет его за предмет и заштрихует. */
    constexpr double Reach = 1400000;
    /** Порог суммы шумов в ObolonSky.hlsl для доли неба 0, 0,1 ... 1. Пишет Tools/Env/sky.py, Cover.json. */
    constexpr float Covers[] = {1.0985f, .7801f, .6856f, .6141f, .5539f, .4988f, .4444f, .3842f, .3122f, .2166f, -.0934f};

    float Threshold(float Share)
    {
        const float At = FMath::Clamp(Share, 0.f, 1.f) * 10;
        const int32 I = FMath::Min(9, FMath::FloorToInt(At));
        return FMath::Lerp(Covers[I], Covers[I + 1], At - I);
    }
}

UObolonSky::UObolonSky()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"));
    Ball = Sphere.Object;
}

void UObolonSky::Start(AActor* City, USceneComponent* Base, bool bStaged)
{
    bFixed = bStaged;
    const auto* Paints = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Obolon/Sky/M_ObolonSky.M_ObolonSky"));
    FObolonSkyState New;
    New.Seed = bStaged ? 1 : (FMath::Rand32() & 0xffffff) | 1;
    SetState(New);
    if (!Paints || !Ball) { UE_LOG(LogTemp, Warning, TEXT("M_ObolonSky is missing. Run Tools/Env/Import.ps1 -Step Sky.")); return; }
    Paint = UMaterialInstanceDynamic::Create(const_cast<UMaterialInterface*>(Paints), this);
    Dome = NewObject<UStaticMeshComponent>(City, TEXT("SkyDome"));
    Dome->SetupAttachment(Base);
    Dome->SetStaticMesh(Ball);
    Dome->SetMaterial(0, Paint);
    Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Dome->SetCastShadow(false);
    Dome->SetCanEverAffectNavigation(false);
    Dome->SetReceivesDecals(false);
    Dome->bAffectDistanceFieldLighting = false;
    Dome->bAffectDynamicIndirectLighting = false; // в отражённый свет небо попадает через SkyLight, второй раз не нужно
    Dome->bVisibleInRayTracing = false;
    Dome->SetUsingAbsoluteLocation(true);
    Dome->SetUsingAbsoluteRotation(true);
    Dome->SetWorldScale3D(FVector(Reach / Ball->GetBounds().SphereRadius));
    Dome->RegisterComponent();
}

const FObolonWeatherState& UObolonSky::Of(FName Name) const
{
    static const FObolonWeatherState Plain;
    const auto& All = UObolonWeather::Get().States;
    if (const auto* S = All.FindByPredicate([Name](const FObolonWeatherState& W) { return W.Name == Name; })) return *S;
    return All.Num() ? All[0] : Plain;
}

void UObolonSky::SetState(const FObolonSkyState& To)
{
    State = To;
    if (!State.Seed) State.Seed = 1;
    State.Now = Of(State.Now.IsNone() ? FName(TEXT("Fair")) : State.Now).Name;
    From = Of(State.Was.IsNone() ? State.Now : State.Was);
    Blend();
}

void UObolonSky::Set(FName To)
{
    State.Now = Of(To).Name;
    State.Was = NAME_None;
    State.Share = 1;
    Blend();
}

void UObolonSky::Go(FName To)
{
    if (To == State.Now) return;
    // Смена посреди смены начинается с того, что на небе сейчас.
    From = Mix;
    State.Was = State.Now;
    State.Now = To;
    State.Share = 0;
}

void UObolonSky::ToggleRain()
{
    if (Of(State.Now).Chance <= 0) { Go(State.Dry.IsNone() ? FName(TEXT("Fair")) : State.Dry); return; }
    State.Dry = State.Now;
    Go(TEXT("Rain"));
}

void UObolonSky::Next()
{
    // Следующая погода и срок зависят только от зерна и номера смены: после загрузки очередь та же.
    const UObolonWeather& W = UObolonWeather::Get();
    FRandomStream R(State.Seed + 7919 * ++State.Changes);
    State.Left += FMath::Max(.5f, R.FRandRange(W.HoursMin, W.HoursMax));
    float All = 0;
    for (const auto& S : W.States) if (S.Name != State.Now) All += S.Chance;
    float Pick = R.FRand() * All;
    for (const auto& S : W.States) if (S.Name != State.Now && S.Chance > 0 && (Pick -= S.Chance) <= 0) { Go(S.Name); break; }
}

void UObolonSky::Blend()
{
    const FObolonWeatherState& To = Of(State.Now);
    const float S = FMath::SmoothStep(0.f, 1.f, State.Share);
    Mix.Name = To.Name;
    for (float FObolonWeatherState::* F : {&FObolonWeatherState::Cover, &FObolonWeatherState::High, &FObolonWeatherState::Dense, &FObolonWeatherState::Wind, &FObolonWeatherState::Gloom, &FObolonWeatherState::Mist, &FObolonWeatherState::Wet})
        Mix.*F = FMath::Lerp(From.*F, To.*F, S);
    Mix.Tint = FMath::Lerp(From.Tint, To.Tint, S);
}

bool UObolonSky::Advance(float GameHours, float Seconds)
{
    // Дождь идёт, пока его не выключат. Долгий сон проматывает и погоду: после него небо уже установилось.
    if (!bFixed && Of(State.Now).Chance > 0)
    {
        State.Left -= GameHours;
        while (State.Left <= 0) Next();
    }
    const bool bChanging = State.Share < 1;
    if (bChanging) { State.Share = GameHours > .5f ? 1 : FMath::Min(1.f, State.Share + Seconds / FMath::Max(1.f, UObolonWeather::Get().ChangeSeconds)); Blend(); }
    // Ветер дует, пока идут часы: остановленное небо не движется.
    if (GameHours > 0)
    {
        const double Step = Seconds * Mix.Wind * 1.1e-4;
        State.Low += FVector2D(.94, .34) * Step;
        State.High += FVector2D(.35, .9) * Step * .35;
        for (FVector2D* V : {&State.Low, &State.High}) *V = FVector2D(FMath::Fmod(V->X, 100.), FMath::Fmod(V->Y, 100.));
    }
    return bChanging;
}

void UObolonSky::Hide() { if (Dome) Dome->SetVisibility(false); }

void UObolonSky::Follow(const FVector& Eye)
{
    // Радиус четырнадцать километров: сдвиг на полсотни метров не виден, а двигать купол каждый кадр незачем.
    if (Dome && FVector::DistSquared(Dome->GetComponentLocation(), Eye) > FMath::Square(5000.)) Dome->SetWorldLocation(Eye);
}

void UObolonSky::Draw(const FObolonHour& H, float Hours)
{
    if (!Paint) return;
    const UObolonWeather& W = UObolonWeather::Get();
    auto Vec = [this](const TCHAR* Name, const FLinearColor& V) { Paint->SetVectorParameterValue(Name, V); };
    auto Num = [this](const TCHAR* Name, float V) { Paint->SetScalarParameterValue(Name, V); };
    const FVector ToSun = -H.Sun.Vector(), ToMoon = -H.Moon.Vector();
    FRandomStream R(State.Seed);
    const FLinearColor Seed(R.FRand(), R.FRand(), R.FRand(), R.FRand());
    const float Night = FObolonHour::Night(Hours), Angle = FObolonHour::Angle(Hours);
    FLinearColor Lit = (H.SunColor * H.SunPower + H.MoonColor * H.MoonPower * 1.6f) * W.CloudLight * Mix.Tint * (1 - .45f * Mix.Gloom);
    // Солнце уже село, а облака ещё подсвечены снизу: их свет гаснет позже земного.
    const float Dusk = FMath::SmoothStep(-.17f, .04f, Angle) * (1 - FMath::SmoothStep(.18f, .72f, Angle)), Warm = Dusk * (1 - .8f * Mix.Gloom);
    Lit += FLinearColor(1, .36f, .16f) * Dusk * .55f * (1 - Mix.Gloom);
    Vec(TEXT("SunDir"), FLinearColor(ToSun)); Vec(TEXT("MoonDir"), FLinearColor(ToMoon));
    Vec(TEXT("Glow"), FLinearColor(1, .42f, .19f) * Warm * 2.4f);
    // Весь купол: на закате розовеет, ночью темнее настоящего — иначе при ночной экспозиции небо как днём.
    Vec(TEXT("Whole"), FMath::Lerp(FMath::Lerp(FLinearColor::White, FLinearColor(1.06f, .84f, .87f), Warm), UObolonDaylight::Get().NightSky, Night));
    Vec(TEXT("Wind"), FLinearColor(State.Low.X, State.Low.Y, State.High.X, State.High.Y)); Vec(TEXT("Seed"), Seed);
    // Последнее число — ровная пелена за облаками: в пасмурную погоду просветов нет.
    Vec(TEXT("Cover"), FLinearColor(Threshold(Mix.Cover), Mix.Dense, 1 - Mix.High, FMath::SmoothStep(.55f, .86f, Mix.Cover)));
    auto Tone = [this, Warm](float K) { FLinearColor C = Mix.Tint * FMath::Lerp(FLinearColor::White, FLinearColor(1.12f, .86f, 1.f), Warm) * K; C.A = 1; return C; };
    Vec(TEXT("Bright"), Lit); Vec(TEXT("Middle"), Tone(1.15f)); FLinearColor Belly = Tone(FMath::Lerp(.8f, .45f, Mix.Dense));
    Belly.A = .24f * Dusk; // на закате брюхо облака тёплое, а не чёрно-синее: доля света, пробившегося снизу
    Vec(TEXT("Shade"), Belly);
    Vec(TEXT("SunDisc"), H.SunColor * 14 * FMath::SmoothStep(-.03f, .02f, Angle));
    const float MoonUp = H.MoonPower > 0 ? FMath::Clamp(H.MoonPower / FMath::Max(.001f, UObolonDaylight::Get().MoonPower), 0.f, 1.f) : 0;
    Vec(TEXT("MoonDisc"), FLinearColor(W.MoonLight, W.MoonLight * .97f, W.MoonLight * .86f, MoonUp));
    Num(TEXT("Day"), 1 - Night); Num(TEXT("Night"), Night); Num(TEXT("StarLight"), W.StarLight);
    // Полный оборот звёзд за сутки; лунный месяц — двенадцать игровых суток, в начале игры луна почти полная.
    Num(TEXT("Turn"), (Hours / 24) * 2 * PI); Num(TEXT("Phase"), 2 * PI * FMath::Frac((State.Days + (Hours < 12 ? 0 : 1) + 5) / 12.f));
}
