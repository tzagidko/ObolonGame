#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObolonGuard.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonVoice.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Один голос: записи по именам реплик, «Who_1», «Spotted_3». Лежит в /Game/Obolon/NPC/Voices/DA_Voice_*, делает Tools/NPC/voices.py. */
UCLASS(BlueprintType)
class OBOLON_API UObolonVoice : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice") TMap<FName, TObjectPtr<USoundBase>> Takes;
    /** Чуть выше или ниже: один голос на двоих людей не звучит одинаково. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice") float Pitch = 1;
};

namespace ObolonVoice
{
    /** Набор реплик на один случай. Строка I звучит записью «Имя_I», счёт с единицы. */
    struct FSet { EObolonCall Call; const TCHAR* Name; TArray<const TCHAR*> Lines; };
    OBOLON_API const TArray<FSet>& Sets();
    OBOLON_API const FSet* Find(const TCHAR* Name);
    /** Слышно издалека: крик, а не ворчание. */
    OBOLON_API bool IsLoud(EObolonCall Call);
    /** Громкость голоса для слуха людей; по ней же считается, докуда он слышен игроку. */
    constexpr float Shout = 80, Mutter = 62;
}

/**
 * Кто сейчас говорит. В одной группе — один человек; важное перебивает неважное; одна реплика не звучит дважды подряд.
 * Записи нет — остаётся субтитр, очередь та же.
 */
UCLASS()
class OBOLON_API UObolonVoices : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static UObolonVoices* Get(const UObject* Context);
    /** Голос Who по случаю Set. Возвращает номер строки или INDEX_NONE, если в группе уже говорят о более важном. */
    int32 Speak(AActor* Who, const UObolonVoice* Voice, const TCHAR* Set, FName Group);
    /** Замолчал на полуслове: убит. */
    void Hush(const AActor* Who);
    /** Сколько сказано и сколько промолчали, потому что говорил другой. Для проверок. */
    int32 GetSpoken() const { return Spoken; }
    int32 GetHeldBack() const { return HeldBack; }
    /** Сколько прозвучало записью, а не только субтитром. */
    int32 GetVoiced() const { return Voiced; }
    const TArray<FString>& GetLog() const { return Log; }

private:
    struct FTalk { TWeakObjectPtr<UAudioComponent> Sound; TWeakObjectPtr<const AActor> Who; double Until = 0; int32 Rank = 0; };
    TMap<FName, FTalk> Groups;
    TMap<FName, int32> Last;
    TArray<FString> Log;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Near;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Far;
    int32 Spoken = 0, HeldBack = 0, Voiced = 0;
};
