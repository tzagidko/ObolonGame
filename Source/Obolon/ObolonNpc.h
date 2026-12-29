#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObolonGuard.h"
#include "ObolonNpc.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UObolonVoice;

/**
 * Кто этот человек: внешность, одежда, оружие, броня, роль, голос и что при нём. Лежит в /Game/Obolon/NPC/DA_NPC_*.
 * Голову, комплект и ствол из списков каждый получает свои — по имени и месту в группе, поэтому двоих одинаковых рядом нет.
 * Модели: Tools/NPC/npc_build.py, описания: Tools/NPC/UE_NPC.py. Описание: Docs/AI/People.md.
 */
UCLASS(BlueprintType)
class OBOLON_API UObolonNpc : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Npc") FText Title;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Npc") EObolonGuardRole Role = EObolonGuardRole::Sentry;
    /** Модели на скелете SK_Rider. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<TObjectPtr<USkeletalMesh>> Heads;
    /** Шапка, маска и капюшон на каждой голове из Heads: сдвиг вперёд и масштаб. Tools/NPC/heads.json. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<FTransform> HeadFits;
    /** Голоса, по одному на лицо из Heads; меньше — по кругу, пусто — только субтитры. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<TObjectPtr<UObolonVoice>> Voices;
    /** Материал формы: слой Uniform и погоны. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<TObjectPtr<UMaterialInterface>> Wears;
    /** Погоны и накладки — у охраны склада, нашивка на рукаве — у враждебных: стороны видно издалека. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bPads = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") bool bPatch = true;
    /** Насколько тело тоньше пальто героя: глубина и ширина вещей на туловище. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float GearDepth = .74f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") float GearWidth = .88f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") TArray<FName> Weapons;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") TArray<FName> Gear;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") int32 Grenades = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") int32 Heals = 1;
    /** Что в карманах: таблица LT_*. Патроны к своему оружию есть у каждого. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") FName Loot = TEXT("Guard");
    /** Манера: доля обычной скорости и сутулость, градусы вперёд. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Manner") float Pace = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Manner") float Stoop = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Manner") float Health = 100;

    static UObolonNpc* Find(FName Id);
    /** Сколько треугольников в уровне детализации: для импорта. */
    UFUNCTION(BlueprintCallable, Category="Npc") static int32 CountTriangles(const USkeletalMesh* Mesh, int32 Lod);
};
