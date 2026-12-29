#include "ObolonDaylight.h"

namespace
{
    constexpr float Rise = 5.5f, Set = 21, Day = Set - Rise, Dark = 24 - Day;
    float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }

    /** Плавная кривая по точкам: между ними линейно, поэтому рывков нет. */
    template <typename T, int32 N> T Along(const TPair<float, T> (&Keys)[N], float X)
    {
        if (X <= Keys[0].Key) return Keys[0].Value;
        for (int32 I = 1; I < N; ++I)
            if (X <= Keys[I].Key) return FMath::Lerp(Keys[I - 1].Value, Keys[I].Value, (X - Keys[I - 1].Key) / (Keys[I].Key - Keys[I - 1].Key));
        return Keys[N - 1].Value;
    }
    /** Часов после заката, 0–8,5; днём меньше нуля. */
    float Past(float Hours) { return Hours >= Set ? Hours - Set : Hours < Rise ? Hours + 24 - Set : -1; }
}

float FObolonHour::Angle(float Hours) { return FMath::Sin((Hours - Rise) * PI / Day); }

float FObolonHour::Night(float Hours)
{
    // Сумерки: с 20:20 до 22:00 и с 4:30 до 6:10.
    return Hours > 12 ? Smooth(20.35f, 22.f, Hours) : 1 - Smooth(4.5f, 6.15f, Hours);
}

FObolonHour::FObolonHour(float Hours, float Gloom, float Mist)
{
    const UObolonDaylight& D = UObolonDaylight::Get();
    const float A = Angle(Hours), N = Night(Hours), P = Past(Hours);
    // Солнце днём идёт прежней дорогой. Ночью — под землёй, так, чтобы утром выйти там, где взошло: на небе остаётся вечерняя и утренняя заря.
    const float From = Rise * 12 - 167, To = Set * 12 - 167;
    if (P < 0) Sun = FRotator(-A * 57, From + (Hours - Rise) * 12, 0);
    else Sun = FRotator(FMath::Sin(P * PI / Dark) * 57 * Dark / Day, To + P * (360 - (To - From)) / Dark, 0);
    SunPower = 9.5f * FMath::Max(0.f, A) * Smooth(-.01f, .08f, A) * FMath::Lerp(1.f, .19f, Gloom);
    static const TPair<float, FLinearColor> Tones[] = {{0.f, FLinearColor(1, .44f, .22f)}, {.2f, FLinearColor(1, .57f, .32f)}, {.5f, FLinearColor(1, .6f, .35f)}, {.75f, FLinearColor(1, .9f, .8f)}, {.95f, FLinearColor(1, .95f, .9f)}};
    SunColor = Along(Tones, A);

    // Луна выходит, когда солнца уже нет, и к рассвету гаснет: двух теней сразу не бывает.
    const float Up = P < 0 ? 0 : Smooth(.1f, 1.3f, P) * (1 - Smooth(Dark - 1.3f, Dark - .1f, P));
    MoonPower = D.MoonPower * Up * FMath::Lerp(1.f, .55f, Gloom);
    MoonColor = D.MoonColor;
    const float Walk = FMath::Clamp(P / Dark, 0.f, 1.f);
    Moon = FRotator(-(26 + 26 * FMath::Sin(Walk * PI)), -120 + Walk * 100, 0);

    Fog = FMath::Lerp(.012f, .041f, Mist);
    static const TPair<float, FLinearColor> Airs[] = {{0.f, FLinearColor(.45f, .57f, .68f)}, {.55f, FLinearColor(.16f, .19f, .29f)}, {1.f, FLinearColor(.018f, .024f, .05f)}};
    FogColor = Along(Airs, N);

    const TPair<float, float> Eye[] = {{0.f, D.DuskEv}, {.35f, FMath::Lerp(D.DuskEv, D.DayEv, .55f)}, {.8f, D.DayEv}};
    Ev = FMath::Lerp(Along(Eye, A), D.NightEv, N * N) - Gloom * .5f * (1 - N);
    const TPair<float, float> Fills[] = {{0.f, D.DuskFill}, {.35f, FMath::Lerp(D.DuskFill, D.DayFill, .4f)}, {.8f, D.DayFill}};
    Fill = FMath::Lerp(Along(Fills, A), D.NightFill * FMath::Lerp(1.f, .55f, Gloom), N * N * N); // сумерки ещё светлые: и свет неба, и глаз догоняют ночь позже, чем темнеет купол
    EvRoom = FMath::Lerp(D.RoomDayEv, D.RoomNightEv, N);
    Span = FMath::Lerp(D.DaySpan, D.NightSpan, N);
}
