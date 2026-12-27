#pragma once
// Общее для ObolonInteract.cpp и ObolonObjects.cpp. Наружу не выходит.
#include "ObolonInteract.h"
#include "ObolonExplore.h"
#include "ObolonInteraction.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/Paths.h"

namespace ObolonObj
{
    inline UStaticMesh* MeshOf(const FString& Path)
    {
        return Path.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Path, *FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }
    inline UMaterialInterface* MaterialOf(const TCHAR* Name)
    {
        return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interaction/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }
    inline FVector VectorOf(const FString& Text)
    {
        TArray<FString> P;
        Text.ParseIntoArray(P, TEXT(" "));
        return P.Num() == 3 ? FVector(FCString::Atod(*P[0]), FCString::Atod(*P[1]), FCString::Atod(*P[2])) : FVector::ZeroVector;
    }
    inline FRotator RotatorOf(const FString& Text) { const FVector T = VectorOf(Text); return FRotator(T.X, T.Y, T.Z); }
    /** «Water:2 Canned» */
    inline TMap<FName, int32> ItemsOf(const FString& Text)
    {
        TMap<FName, int32> Out;
        TArray<FString> List;
        Text.ParseIntoArray(List, TEXT(" "));
        for (const FString& S : List)
        {
            FString Id, N;
            if (S.Split(TEXT(":"), &Id, &N)) Out.Add(FName(*Id), FMath::Max(1, FCString::Atoi(*N))); else Out.Add(FName(*S), 1);
        }
        return Out;
    }
    inline TArray<FName> NamesOf(const FString& Text)
    {
        TArray<FString> List;
        TArray<FName> Out;
        Text.ParseIntoArray(List, TEXT(" "));
        for (const FString& S : List) Out.Add(FName(*S));
        return Out;
    }
    /** Твёрдый видимый предмет, на который действует кнопка. */
    inline void Solid(UStaticMeshComponent* C)
    {
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        ObolonUse::Mark(C);
        C->SetCanEverAffectNavigation(false);
    }
    /** Дверца, крышка, рукоятка: луч её видит, игрока она не толкает. Двигается вместе с моделью, поэтому открытая дверца ловит луч там, где её видно. */
    inline void Touchable(UStaticMeshComponent* C)
    {
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        C->SetCollisionResponseToAllChannels(ECR_Ignore);
        C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        ObolonUse::Mark(C);
        C->SetCanEverAffectNavigation(false);
    }
    /** Модель предмета. Если у неё нет столкновений (радио, часы, матрас), прицел ловит её по габаритной коробке, а ходить она не мешает. */
    inline void SetBody(AActor* A, UStaticMeshComponent* Body, const FString& Path)
    {
        UStaticMesh* Mesh = MeshOf(Path);
        Body->SetStaticMesh(Mesh);
        if (!Mesh || (Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.GetElementCount())) return;
        const FBox B = Mesh->GetBoundingBox();
        auto* Box = NewObject<UBoxComponent>(A);
        Box->SetupAttachment(Body);
        Box->SetRelativeLocation(B.GetCenter());
        Box->SetBoxExtent(B.GetExtent().ComponentMax(FVector(4)));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        ObolonUse::Mark(Box, false); // коробка больше самой вещи: предмету за ней она прицел не закрывает
        Box->SetCanEverAffectNavigation(false);
        Box->RegisterComponent();
        A->AddInstanceComponent(Box);
    }
    inline FText T(const TCHAR* S) { return FText::FromString(S); }
    inline FText Needs(FName Item) { return FText::FromString(FString(TEXT("Требуется: ")) + ObolonText::Item(Item).ToString()); }
    inline void Say(const AActor* Who, const FText& Text) { if (AObolonPlayer* P = AObolonPlayer::Get(Who)) P->Say(Text); }
    inline UObolonInventory* BagOf(const AActor* Who) { AObolonPlayer* P = AObolonPlayer::Get(Who); return P ? P->Inventory.Get() : nullptr; }
    inline bool Has(const AActor* Who, FName Item) { const UObolonInventory* B = BagOf(Who); return !Item.IsNone() && B && B->Has(Item); }
    /** Положить в сумку: патроны идут к патронам, остальное занимает места. Возвращает, сколько поместилось. */
    inline int32 Give(UObolonInventory* Bag, FName Item, int32 Count) { return Item.ToString().StartsWith(TEXT("Ammo")) ? Bag->AddRounds(Item, Count, 999) : Bag->Add(Item, Count); }
    /** «вода ×2, бинт» */
    inline FText ListOf(const TMap<FName, int32>& Items)
    {
        FString Text;
        int32 N = 0;
        for (const auto& P : Items) if (N++ < 4) Text += (N > 1 ? TEXT(", ") : TEXT("")) + ObolonText::Item(P.Key, P.Value).ToString();
        if (N > 4) Text += FString::Printf(TEXT(" и ещё %d"), N - 4);
        return FText::FromString(Text);
    }
    /** Имя, ID и запас дальности — одинаково у всех объектов. */
    inline void Base(FObolonInteractionData& D, FName Id, const FText& Title, int32 Priority, float Distance)
    {
        D.ObjectID = Id;
        D.DisplayName = Title;
        D.Priority = Priority;
        D.MaxDistance = Distance;
    }
}
