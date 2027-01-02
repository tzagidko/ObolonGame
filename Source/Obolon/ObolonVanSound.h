#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ObolonVanSound.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/**
 * Голос «Буханки»: петли мотора по оборотам, шины, дворники, стартер и разовые звуки. Записи — Content/Obolon/Mounts/Van/Sound, в репозитории их нет:
 * без файлов машина молчит, а всё остальное работает. Описание: Docs/Mounts/Van.md.
 */
UCLASS()
class OBOLON_API UObolonVanSound : public USceneComponent
{
    GENERATED_BODY()
public:
    enum ELoop { Idle, Low, Mid, High, Coast, Crank, Asphalt, Gravel, Wipers, Pour, Rattle, Loops };

    /** Что с машиной в этом кадре. */
    struct FNow
    {
        float Rpm = 0, Gas = 0, Kmh = 0;
        bool bMotor = false;    // работает
        bool bCough = false;    // провал: чихает или меняет передачу
        bool bCrank = false;    // стартер крутит
        bool bRoad = true, bWipe = false, bPour = false;
        float Loose = 0;        // дребезг разбитого кузова, 0–1
    };

    void Load();
    void Sing(const FNow& Now, float Dt);
    /** Разовый звук у машины; Count больше одного — случайный из Name1…NameN. */
    UAudioComponent* Play(const TCHAR* Name, float Volume = 1, int32 Count = 1, float Pitch = 1, const TCHAR* From = nullptr);
    /** Запуск: первые секунды холостые слышны из самой записи. */
    void Start();
    /** Мотор замолчал. */
    void Stop(bool bStalled);
    void Rev();
    /** Визг шин, пока держат тормоз. */
    void Skid(bool bOn, bool bRoad);
    /** Ничего не играет и не должно. */
    bool IsQuiet() const;
    void Hush();

    // Для проверок: они идут без звука, поэтому сверяется, что и как громко должно играть.
    float GetLoud(ELoop I) const { return Loud[I]; }
    float GetPitch(ELoop I) const { return Tone[I]; }
    static const TCHAR* NameOf(int32 I);
    /** Сколько петель слышно сейчас. */
    int32 CountLoops() const;
    /** Сколько петель нашлось на диске. */
    int32 CountFiles() const;
    /** Разовые с начала игры, по порядку. */
    const TArray<FString>& GetPlayed() const { return Played; }

    /** Доли петель мотора при этих оборотах и газе: соседние сменяются на 1200, 2250 и 3100 об/мин, сумма квадратов — единица. */
    static void Blend(float Rpm, float Gas, float (&Out)[5]);

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    USoundBase* Find(const FString& Name, const TCHAR* From);
    UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Voices;
    UPROPERTY(Transient) TMap<FString, TObjectPtr<USoundBase>> Known;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Falloff;
    TWeakObjectPtr<UAudioComponent> Starter, Tyres;
    float Loud[Loops] = {}, Tone[Loops] = {}, Effort = 0, Since = 99, Ducked = 0;
    bool bSkids = false;
    TArray<FString> Played;
};
