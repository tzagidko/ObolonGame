#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonAmbience.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Петля фона. Числа и списки — Config/DefaultGame.ini, [/Script/Obolon.ObolonAmbience]; Docs/World/Ambience.md. */
USTRUCT()
struct OBOLON_API FObolonAmbientBed
{
    GENERATED_BODY()
    /** Yard, Avenue, Embankment, Park, Works, Roof, Underpass, Room, Stairwell, Cab — салон машины; Street — все места под открытым небом. */
    UPROPERTY() TArray<FName> Places;
    /** Играет одна из них. Какая — решается, когда слой просыпается. Файла нет — берётся другая. */
    UPROPERTY() TArray<FString> Loops;
    UPROPERTY() float Volume = .5f;
    /** Day, Night; пусто — всегда. Сумерки смешивают оба. */
    UPROPERTY() FName Hour;
    /** Dry, Rain; пусто — в любую погоду. */
    UPROPERTY() FName Weather;
    /** Насколько громкость зависит от ветра погоды: 0 — нет, 1 — в штиль тихо. */
    UPROPERTY() float Wind = 0;
    /** Метры: дальше от воды не слышно. 0 — вода ни при чём. */
    UPROPERTY() float Water = 0;
};

/** Редкие звуки места: по одному, со случайной стороны. */
USTRUCT()
struct OBOLON_API FObolonAmbientCall
{
    GENERATED_BODY()
    UPROPERTY() TArray<FName> Places;
    UPROPERTY() TArray<FString> Sounds;
    /** Как часто выпадает среди других списков этого места. */
    UPROPERTY() float Chance = 1;
    UPROPERTY() float Volume = 1;
    UPROPERTY() FName Hour;
    UPROPERTY() FName Weather;
    /** Метры от героя, от и до. */
    UPROPERTY() FVector2D Far = FVector2D(18, 55);
};

/** Звук города: тихая петля места, редкие звуки вокруг и вода у берега. Место — Content/Obolon/Runtime/Zones.bin (Tools/Sound/zones.py), час и погода — AObolonCity. */
UCLASS(Config=Game)
class OBOLON_API UObolonAmbience : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static UObolonAmbience* Get(const UObject* Context);
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UObolonAmbience, STATGROUP_Tickables); }
    virtual void Tick(float Dt) override;
    virtual void Deinitialize() override;

    /** Где сейчас уши. */
    FName GetPlace() const { return Place; }
    /** Место на карте, метры; без помещений и крыш. */
    FName PlaceAt(FVector2D Metres) const;
    /** Метры до открытой воды, 255 — далеко. */
    float WaterAt(FVector2D Metres) const;
    /** Что играет и как громко сейчас, 0–1: для проверок и журнала. */
    TMap<FString, float> GetVoices() const;
    /** Редкие звуки с начала игры, по порядку. */
    const TArray<FString>& GetCalls() const { return Calls; }
    /** Следующий редкий звук — сейчас. */
    void CallNow() { Wait = 0; }

    UPROPERTY(Config) TArray<FObolonAmbientBed> Beds;
    UPROPERTY(Config) TArray<FObolonAmbientCall> Rare;
    /** Секунды плавной смены места, часа и погоды. */
    UPROPERTY(Config) float Fade = 4;
    /** Секунды между редкими звуками, от и до. */
    UPROPERTY(Config) FVector2D Pause = FVector2D(10, 60);
    /** Как улица слышна в помещении: доля громкости и срез верхних частот, Гц. */
    UPROPERTY(Config) float Muffle = .3f;
    UPROPERTY(Config) float MuffleCut = 700;
    /** Метры над землёй: выше под открытым небом — крыша. */
    UPROPERTY(Config) float RoofHeight = 9;
    UPROPERTY(Config) TArray<FString> Folders;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

private:
    struct FVoice { float Now = 0, Want = 0, Goal = 0, Rate = 0; bool bMuffled = false; };
    void Hear(const FVector& Eye);
    void Call(const FVector& Eye);
    USoundBase* Find(const FString& Name);
    bool Load();
    bool Is(const TArray<FName>& Places, FName Where) const;
    float Share(FName Hour, FName Weather) const;
    UPROPERTY(Transient) TMap<FString, TObjectPtr<UAudioComponent>> Players;
    UPROPERTY(Transient) TMap<FString, TObjectPtr<USoundBase>> Known;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Falloff;
    TMap<FString, FVoice> Voices;
    /** Выбранная петля каждого слоя, INDEX_NONE — слой спит. */
    TArray<int32> Picked;
    TArray<uint8> Zones, Water;
    FVector2D Corner = FVector2D::ZeroVector;
    float Step = 8, Look = 0, Wait = 15, Night = 0, Rain = 0, Wind = 1;
    int32 Wide = 0, Tall = 0;
    bool bRead = false;
    FName Place, Outside;
    FString Last;
    TArray<FString> Calls;
};
