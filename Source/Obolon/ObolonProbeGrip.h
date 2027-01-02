#pragma once
#include "CoreMinimal.h"
#include "ObolonProbeBody.h"

class AObolonCharacter;

namespace ObolonProbeBody
{
    /** Насколько кожа кистей заходит в оружие. Считает сама, по моделям: таблице хватов не верит. */
    struct FPoke
    {
        float Deep[2] = {0, 0}, At[2] = {0, 0};           // глубже всего, см, и когда
        FString Who[2];                                   // каким пальцем и во что
        /** Сколько сантиметров было от левой (правой у продольного затвора) кисти до рукояти, когда та сдвинулась; −1 — не сдвигалась. */
        float Hook = -1, HookLeft = -1;
        float Changes = 0;                                // то же, пока оружие берут с места и вешают обратно: кисть там повёрнута, как пускает рука
        int32 N = 0;
        void Watch(const AObolonCharacter* Man, FSkin& Skin, float T, float Cycle = 0);
        float Most() const { return FMath::Max(Deep[0], Deep[1]); }
        FString Say() const;
    };
}
