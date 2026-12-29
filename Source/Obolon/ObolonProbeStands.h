#pragma once
// Общее для проверок коновязей (ObolonProbeHitching.cpp) и парковок самокатов (ObolonProbeParking.cpp).
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonHorse.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonProbe.h"
#include "ObolonScooter.h"
#include "ObolonStand.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ObolonProbeStand
{
    inline UObolonWorldRegistrySubsystem* Reg(const UObject* W) { return UObolonWorldRegistrySubsystem::Get(W); }
    inline AObolonMountStand* Stand(const UObject* W, FName Id) { return Cast<AObolonMountStand>(Reg(W)->GetCellObjectActor(Id)); }
    inline UObolonMountSeat* Seat(const UObject* W, FName Id)
    {
        const IObolonMountable* M = Cast<IObolonMountable>(Reg(W)->GetCellObjectActor(Id));
        return M ? M->GetSeat() : nullptr;
    }
    /** Насколько транспорт не на своём месте: сантиметры на плоскости и градусы. */
    inline FVector2D Off(const AObolonMountStand* S, const UObolonMountSeat* M, int32 I)
    {
        if (!S || !M) return FVector2D(1e4, 180);
        const FTransform P = S->GetPlace(I);
        return FVector2D(FVector::Dist2D(P.GetLocation(), M->GetGround()), FMath::Abs(FMath::FindDeltaAngleDegrees(P.Rotator().Yaw, M->GetGroundTransform().Rotator().Yaw)));
    }
    /** Акторов с этим ID. */
    inline int32 Copies(UWorld* World, FName Id)
    {
        int32 N = 0;
        for (TActorIterator<APawn> It(World); It; ++It) N += !It->IsActorBeingDestroyed() && It->ActorHasTag(Id);
        return N;
    }
    inline FString Said(const AActor* What, const AActor* Who, bool& bGood, FString* Other = nullptr)
    {
        FObolonInteractionData D;
        bGood = What && ObolonUse::Describe(What, Who, D) && D.bEnabled;
        if (Other) *Other = D.AlternateText.ToString();
        return D.bEnabled ? D.ActionText.ToString() : D.FailureText.ToString();
    }
    inline FObolonCellObject Record(FName Id, UClass* Class, FName Category, const FTransform& At, const TMap<FName, FString>& Params)
    {
        FObolonCellObject O;
        O.ObjectId = Id;
        O.Category = Category;
        O.ActorClass = Class;
        O.Transform = At;
        O.Params = Params;
        return O;
    }
    /** -ProbeSize=1.08: проверочная лошадь такого роста. */
    inline TMap<FName, FString> Tall(bool bHorse = true)
    {
        float S = 1;
        FParse::Value(FCommandLine::Get(), TEXT("ProbeSize="), S);
        return bHorse ? TMap<FName, FString>{{TEXT("Size"), FString::SanitizeFloat(S)}} : TMap<FName, FString>();
    }
    inline const TCHAR* YesNo(bool b) { return b ? TEXT("да") : TEXT("нет"); }
}
