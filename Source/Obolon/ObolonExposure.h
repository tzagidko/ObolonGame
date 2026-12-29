#pragma once
#include "CoreMinimal.h"

/** Экспозиция последнего кадра, в ступенях (log2). Для съёмки и проверок: пока Watch не вызван, ничего не делает. */
struct OBOLON_API FObolonExposure
{
    static void Watch();
    static float Get();
};
