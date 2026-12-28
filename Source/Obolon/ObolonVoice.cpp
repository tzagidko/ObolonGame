#include "ObolonVoice.h"
#include "ObolonStealth.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace ObolonVoice
{
    // Список для записи берёт отсюда же Tools/NPC/voices.py: одна строка — один набор.
    const TArray<FSet>& Sets()
    {
        static const TArray<FSet> S = {
            {EObolonCall::Notice, TEXT("Who"), {TEXT("Кто здесь?"), TEXT("Кто там?"), TEXT("Эй, есть кто?"), TEXT("Хм. Там кто-то ходит."), TEXT("Стой. Слышал?"), TEXT("Кого там носит?")}},
            {EObolonCall::Notice, TEXT("Check"), {TEXT("Что там? Проверяю!"), TEXT("Шум какой-то. Пойду гляну."), TEXT("Так, это ещё что?"), TEXT("Схожу посмотрю.")}},
            {EObolonCall::Demand, TEXT("Closed"), {TEXT("Стой! Здесь закрытая территория. Уходи."), TEXT("Эй! Сюда нельзя. Разворачивайся."), TEXT("Проход закрыт. Иди отсюда.")}},
            {EObolonCall::Demand, TEXT("Land"), {TEXT("Стоять! Это земля Рейджленда. Разворачивайся."), TEXT("Дальше не ходи. Тут Рейджленд."), TEXT("Стой, где стоишь! Чужим хода нет.")}},
            {EObolonCall::Demand, TEXT("Found"), {TEXT("Вот ты где. Уходи отсюда!"), TEXT("Нашёлся. А ну пошёл отсюда!")}},
            {EObolonCall::Demand, TEXT("Last"), {TEXT("Последний раз говорю: уходи!"), TEXT("Последний раз говорю: пошёл отсюда!"), TEXT("Считаю до трёх. Раз…"), TEXT("Ты глухой? Уходи, пока цел!")}},
            {EObolonCall::Spotted, TEXT("Enemy"), {TEXT("Чужой! К бою!"), TEXT("Вижу его! Огонь!"), TEXT("Вот он! Стреляй!"), TEXT("Чужой внутри! Тревога!")}},
            {EObolonCall::Spotted, TEXT("Warned"), {TEXT("Я предупреждал! Огонь!"), TEXT("Сам напросился!"), TEXT("Ну всё, хватит разговоров!")}},
            {EObolonCall::Spotted, TEXT("Aims"), {TEXT("Он целится! Огонь!"), TEXT("Ствол! У него ствол!")}},
            {EObolonCall::CallAll, TEXT("Body"), {TEXT("Наш лежит! Все сюда!"), TEXT("Здесь убитый! Ко мне!"), TEXT("Наших бьют! Сюда, живо!")}},
            {EObolonCall::Lost, TEXT("Gone"), {TEXT("Ушёл! Ищите!"), TEXT("Потерял его! Смотрите в оба!"), TEXT("Где он? Обыщите тут всё!")}},
            {EObolonCall::Calm, TEXT("Nobody"), {TEXT("Показалось."), TEXT("Никого. Показалось."), TEXT("Пусто. Кошка, наверное."), TEXT("Ладно, возвращаюсь.")}},
            {EObolonCall::Calm, TEXT("Leave"), {TEXT("Вот и иди."), TEXT("Иди своей дорогой."), TEXT("И не возвращайся.")}},
            {EObolonCall::Hurt, TEXT("Hit"), {TEXT("Ранен! Стреляют!"), TEXT("А! Зацепило!"), TEXT("Меня задело!")}},
            {EObolonCall::Hurt, TEXT("Cover"), {TEXT("Меня зацепило! Прикройте!"), TEXT("Прикройте, перевязываюсь!")}},
            {EObolonCall::Death, TEXT("Death"), {TEXT(""), TEXT(""), TEXT("")}},
            {EObolonCall::Grenade, TEXT("Throw"), {TEXT("Граната! Выкуривай его!"), TEXT("Лови подарок!")}},
            {EObolonCall::Grenade, TEXT("Danger"), {TEXT("Граната!"), TEXT("Граната! Ложись!")}},
            {EObolonCall::Reload, TEXT("Reload"), {TEXT("Перезаряжаюсь!"), TEXT("Пустой! Заряжаю!")}},
            {EObolonCall::Flank, TEXT("Flank"), {TEXT("Обхожу сбоку! Прижмите его!"), TEXT("Захожу с фланга!")}},
            {EObolonCall::Order, TEXT("Posts"), {TEXT("Хватит! Назад на посты!"), TEXT("Всё, расходимся по местам!")}},
        };
        return S;
    }

    const FSet* Find(const TCHAR* Name) { return Sets().FindByPredicate([Name](const FSet& S) { return FCString::Strcmp(S.Name, Name) == 0; }); }
    bool IsLoud(EObolonCall Call) { return Call >= EObolonCall::Spotted && Call != EObolonCall::Lost && Call != EObolonCall::Calm; }

    /** Что важнее: большее перебивает меньшее. */
    static int32 RankOf(EObolonCall Call)
    {
        switch (Call)
        {
        case EObolonCall::Death: return 6;
        case EObolonCall::Grenade: return 5;
        case EObolonCall::Spotted: case EObolonCall::CallAll: return 4;
        case EObolonCall::Hurt: return 3;
        case EObolonCall::Demand: case EObolonCall::Lost: case EObolonCall::Order: return 2;
        default: return 1;
        }
    }
}

UObolonVoices* UObolonVoices::Get(const UObject* Context)
{
    const UWorld* W = Context ? Context->GetWorld() : nullptr;
    return W ? W->GetSubsystem<UObolonVoices>() : nullptr;
}

int32 UObolonVoices::Speak(AActor* Who, const UObolonVoice* Voice, const TCHAR* Name, FName Group)
{
    using namespace ObolonVoice;
    const FSet* Set = Find(Name);
    if (!Set || !Who || !ensureMsgf(Set->Lines.Num(), TEXT("Voice: no lines in %s"), Name)) return INDEX_NONE;
    const double Now = GetWorld()->GetTimeSeconds();
    const int32 Rank = RankOf(Set->Call);
    FTalk& Talk = Groups.FindOrAdd(Group);
    if (Talk.Until > Now && Talk.Who.IsValid())
    {
        if (Talk.Rank >= Rank && Talk.Who != Who) { ++HeldBack; return INDEX_NONE; }
        if (UAudioComponent* Was = Talk.Sound.Get()) Was->FadeOut(.08f, 0);
    }
    // Любая строка, кроме той, что звучала в прошлый раз. Записаны не все — берётся из записанных.
    auto TakeOf = [&](int32 I) { const TObjectPtr<USoundBase>* T = Voice ? Voice->Takes.Find(FName(*FString::Printf(TEXT("%s_%d"), Name, I + 1))) : nullptr; return T && *T ? T : nullptr; };
    TArray<int32, TInlineAllocator<8>> May;
    for (const bool bAny : {false, true}) if (May.IsEmpty()) for (int32 I = 0; I < Set->Lines.Num(); ++I) if (bAny || TakeOf(I)) May.Add(I);
    int32& Was = Last.FindOrAdd(FName(Name), INDEX_NONE);
    if (May.Num() > 1) May.Remove(Was);
    const int32 I = May[FMath::RandRange(0, May.Num() - 1)];
    Was = I;
    const TObjectPtr<USoundBase>* Take = TakeOf(I);
    float Lasts = .6f + .055f * FCString::Strlen(Set->Lines[I]); // без записи — сколько её говорили бы
    Talk.Sound = nullptr;
    if (Take)
    {
        ++Voiced;
        const bool bLoud = IsLoud(Set->Call);
        TObjectPtr<USoundAttenuation>& Fall = bLoud ? Far : Near;
        if (!Fall)
        {
            // Игрок слышит голос ровно оттуда же, откуда его слышат люди. За стеной глуше и тише.
            Fall = NewObject<USoundAttenuation>(this);
            FSoundAttenuationSettings& A = Fall->Attenuation;
            const float Reach = ObolonNoise::RangeOf(bLoud ? Shout : Mutter), Full = bLoud ? 350 : 160;
            A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
            A.dBAttenuationAtMax = -38;
            A.AttenuationShapeExtents = FVector(Full, 0, 0);
            A.FalloffDistance = Reach - Full;
            A.bAttenuateWithLPF = true;
            A.LPFRadiusMin = Reach * .3f;
            A.LPFRadiusMax = Reach;
            A.LPFFrequencyAtMin = 18000;
            A.LPFFrequencyAtMax = 3200;
            A.bEnableOcclusion = true;
            A.OcclusionTraceChannel = ECC_Visibility;
            A.OcclusionLowPassFilterFrequency = 1100;
            A.OcclusionVolumeAttenuation = .6f;
            A.OcclusionInterpolationTime = .2f;
        }
        // Ростом люди чуть отличаются — и голосом тоже; у одного человека он всегда один.
        const float Own = 1 + (float(GetTypeHash(Who->GetName()) % 100) / 100 - .5f) * .05f;
        if (UAudioComponent* C = UGameplayStatics::SpawnSoundAttached(*Take, Who->GetRootComponent(), NAME_None, FVector(8, 0, 66), EAttachLocation::KeepRelativeOffset, true, 1, Voice->Pitch * Own, 0, Fall)) Talk.Sound = C;
        Lasts = (*Take)->GetDuration() / (Voice->Pitch * Own);
    }
    Talk.Who = Who;
    Talk.Until = Now + Lasts;
    Talk.Rank = Rank;
    ++Spoken;
    if (Log.Num() < 400) Log.Add(FString::Printf(TEXT("%s_%d"), Name, I + 1));
    return I;
}

void UObolonVoices::Hush(const AActor* Who)
{
    for (auto& G : Groups)
    {
        if (G.Value.Who.Get() != Who) continue;
        if (UAudioComponent* C = G.Value.Sound.Get()) C->FadeOut(.05f, 0);
        G.Value.Until = 0;
    }
}
