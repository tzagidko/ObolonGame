#pragma once
#include "CoreMinimal.h"

/** Кривая через ключи для движений, записанных таблицей: действия в покое (ObolonFidget.cpp) и осмотр оружия (ObolonInspect.cpp). */
namespace ObolonKeys
{
    /** Без перелёта: рука у точки касания не проскакивает дальше неё (монотонный сплайн Фритча — Карлсона). At — время ключа, Value — его N чисел. */
    template<int32 N, typename GetT, typename GetV>
    void Curve(int32 Num, float T, GetT&& At, GetV&& Value, double (&Out)[N])
    {
        int32 K = 0;
        while (K < Num - 1 && At(K + 1) <= T) ++K;
        double P[4][N];
        if (T <= At(0) || K >= Num - 1) { Value(K, Out); return; }
        for (int32 I = 0; I < 4; ++I) if (const int32 J = K - 1 + I; J >= 0 && J < Num) Value(J, P[I]);
        const double H = At(K + 1) - At(K), S = (T - At(K)) / H;
        for (int32 C = 0; C < N; ++C)
        {
            const double Now = (P[2][C] - P[1][C]) / H;
            auto Slope = [&](double A, double B, double Ha, double Hb)
            {
                if (A * B <= 0) return 0.;
                const double Wa = 2 * Hb + Ha, Wb = Hb + 2 * Ha;
                return (Wa + Wb) / (Wa / A + Wb / B);
            };
            const double M0 = K > 0 ? Slope((P[1][C] - P[0][C]) / (At(K) - At(K - 1)), Now, At(K) - At(K - 1), H) : 0;
            const double M1 = K + 2 < Num ? Slope(Now, (P[3][C] - P[2][C]) / (At(K + 2) - At(K + 1)), H, At(K + 2) - At(K + 1)) : 0;
            Out[C] = P[1][C] * (1 + 2 * S) * (1 - S) * (1 - S) + M0 * H * S * (1 - S) * (1 - S) + P[2][C] * S * S * (3 - 2 * S) + M1 * H * S * S * (S - 1);
        }
    }
}
