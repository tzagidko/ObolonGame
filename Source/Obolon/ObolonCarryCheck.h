#pragma once
#include "CoreMinimal.h"

class AObolonCharacter;

/** Меряет, как длинное оружие лежит на теле: по настоящим сеткам героя, вещей и оружия. Только для проверок, сборка — редакторская. */
namespace ObolonCarryCheck
{
    struct FFit
    {
        FString Name;          // какое оружие
        float Deep = 0;        // самая глубокая точка внутри тела, ног или вещей, см
        float Arm = 0;         // то же внутри рук: они ходят мимо оружия
        float Air = 1e6f;      // самое близкое место до поверхности, см
        FVector At = FVector::ZeroVector; // где глубже всего, в осях стоящего человека
        FVector AirAt = FVector::ZeroVector; // где ближе всего до поверхности
        bool bGear = false;    // вошло в вещь, а не в тело
        FString Thing;         // в какую вещь
        const TCHAR* Limb = TEXT(""); // в какую часть тела
        float Room = 0;        // на сколько градусов ствол отвело от таза и ног
        float Top = 0;         // верх оружия над затылком стоящего, см: меньше нуля — ниже
        float Ride = 1e6f;     // самое близкое место до лошади и седла, см; меньше нуля — вошло
        FVector RideAt = FVector::ZeroVector;
        float Aside = 0;       // на сколько дуло левее или правее позвоночника, см
    };
    /** По одной записи на каждое оружие за спиной. */
    TArray<FFit> Measure(const AObolonCharacter* Man);
}
