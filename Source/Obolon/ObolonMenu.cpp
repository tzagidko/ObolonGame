#include "ObolonMenu.h"
#include "Obolon.h"
#include "ObolonExplore.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ---------------------------------------------------------------- Изображение

namespace
{
    template<int32 N> int32 After(const int32 (&List)[N], int32 Now)
    {
        for (int32 I = 0; I < N; ++I) if (List[I] == Now) return List[(I + 1) % N];
        return List[0];
    }
    const int32 GSmoothing[] = {4, 2, 1}, GScale[] = {100, 85, 75, 67, 120}, GPen[] = {100, 125, 150, 0, 75}, GAmbience[] = {100, 125, 150, 0, 25, 50, 75}, GSway[] = {100, 75, 50, 25, 0};
}

void UObolonVideo::Apply(const UObject* World) const
{
    auto Set = [](const TCHAR* Name, int32 Value)
    {
        if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(*FString::FromInt(Value), ECVF_SetByGameSetting);
    };
    Set(TEXT("r.AntiAliasingMethod"), Smoothing);
    Set(TEXT("r.ScreenPercentage"), Scale);
    if (AObolonCity* City = World ? AObolonCity::Get(World) : nullptr) City->SetInk(Pen / 100.f, bHatch);
}

void UObolonVideo::Next(FName Row)
{
    if (Row == TEXT("Smoothing")) Smoothing = After(GSmoothing, Smoothing);
    else if (Row == TEXT("Scale")) Scale = After(GScale, Scale);
    else if (Row == TEXT("Pen")) Pen = After(GPen, Pen);
    else if (Row == TEXT("Hatch")) bHatch = !bHatch;
    else if (Row == TEXT("Ambience")) Ambience = After(GAmbience, Ambience);
    else if (Row == TEXT("Sway")) Sway = After(GSway, Sway);
    SaveConfig();
}

FText UObolonVideo::Say(FName Row) const
{
    if (Row == TEXT("Smoothing")) return FText::FromString(Smoothing == 4 ? TEXT("TSR") : Smoothing == 2 ? TEXT("TAA") : Smoothing == 1 ? TEXT("FXAA") : TEXT("другое"));
    if (Row == TEXT("Scale")) return FText::FromString(FString::Printf(TEXT("%d %%"), Scale));
    if (Row == TEXT("Pen")) return FText::FromString(Pen ? FString::Printf(TEXT("%d %%"), Pen) : FString(TEXT("нет")));
    if (Row == TEXT("Sway")) return FText::FromString(Sway ? FString::Printf(TEXT("%d %%"), Sway) : FString(TEXT("нет")));
    if (Row == TEXT("Ambience")) return FText::FromString(Ambience ? FString::Printf(TEXT("%d %%"), Ambience) : FString(TEXT("нет")));
    return FText::FromString(bHatch ? TEXT("есть") : TEXT("нет"));
}

// ---------------------------------------------------------------- Меню

AObolonMenu* AObolonMenu::Get(UWorld* World)
{
    for (TActorIterator<AObolonMenu> It(World); It; ++It) return *It;
    return World->SpawnActor<AObolonMenu>();
}

const TArray<AObolonMenu::FCredit>& AObolonMenu::Credits()
{
    static TArray<FCredit> List;
    if (List.Num()) return List;
    FString Text;
    TSharedPtr<FJsonObject> Root;
    const FString File = FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/Credits.json");
    if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
    {
        UE_LOG(LogTemp, Error, TEXT("%s: credits are not read"), *File);
        return List;
    }
    for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("sections")))
    {
        FCredit& C = List.AddDefaulted_GetRef();
        C.Head = V->AsObject()->GetStringField(TEXT("head"));
        V->AsObject()->TryGetStringArrayField(TEXT("lines"), C.Lines);
    }
    return List;
}

void AObolonMenu::FillPage(FObolonPanelPage& Page) const
{
    auto Row = [&Page](int32 Column, const TCHAR* Id, const FString& Name, const FText& Note = FText()) { Page.Rows[Column].Add({FName(Id), FText::FromString(Name), Note}); };
    Page.Verb = FText::FromString(TEXT("Выбрать"));
    if (At == TEXT("Video"))
    {
        const UObolonVideo& V = UObolonVideo::Get();
        Page.Title = FText::FromString(TEXT("Изображение"));
        Page.Text = FText::FromString(TEXT("Меньше масштаб — выше частота кадров. TSR лучше всех держит тонкие линии вдали."));
        Page.Heads[0] = FText::FromString(TEXT("Настройка"));
        Page.Verb = FText::FromString(TEXT("Сменить"));
        Row(0, TEXT("Smoothing"), TEXT("Сглаживание"), V.Say(TEXT("Smoothing")));
        Row(0, TEXT("Scale"), TEXT("Масштаб рендера"), V.Say(TEXT("Scale")));
        Row(0, TEXT("Pen"), TEXT("Толщина туши"), V.Say(TEXT("Pen")));
        Row(0, TEXT("Hatch"), TEXT("Штриховка и тон"), V.Say(TEXT("Hatch")));
        Row(0, TEXT("Sway"), TEXT("Покачивание камеры"), V.Say(TEXT("Sway")));
        Row(0, TEXT("Main"), TEXT("Назад"));
        return;
    }
    if (At == TEXT("Sound"))
    {
        Page.Title = FText::FromString(TEXT("Звук"));
        Page.Text = FText::FromString(TEXT("Окружение — ветер, птицы, дождь и вода. Шаги, речь и выстрелы звучат как прежде."));
        Page.Heads[0] = FText::FromString(TEXT("Настройка"));
        Page.Verb = FText::FromString(TEXT("Сменить"));
        Row(0, TEXT("Ambience"), TEXT("Окружение"), UObolonVideo::Get().Say(TEXT("Ambience")));
        Row(0, TEXT("Main"), TEXT("Назад"));
        return;
    }
    if (At == TEXT("Credits"))
    {
        Page.Title = FText::FromString(TEXT("Титры"));
        const TArray<FCredit>& All = Credits();
        Page.Heads[0] = FText::FromString(TEXT("Раздел"));
        Page.Verb = FText::FromString(TEXT("Показать"));
        for (int32 I = 0; I < All.Num(); ++I) Row(0, *FString::Printf(TEXT("C%d"), I), All[I].Head, FText::FromString(I == Part ? TEXT("•") : TEXT("")));
        Row(0, TEXT("Main"), TEXT("Назад"));
        if (All.IsValidIndex(Part)) Page.Text = FText::FromString(FString::Join(All[Part].Lines, TEXT("\n")));
        return;
    }
    Page.Title = FText::FromString(TEXT("Оболонь"));
    Page.Heads[0] = FText::FromString(TEXT("Меню"));
    Row(0, TEXT("Resume"), TEXT("Продолжить"));
    Row(0, TEXT("Save"), TEXT("Сохранить"), FText::FromString(TEXT("F6")));
    Row(0, TEXT("Load"), TEXT("Загрузить"), FText::FromString(TEXT("F7")));
    Row(0, TEXT("Video"), TEXT("Изображение"));
    Row(0, TEXT("Sound"), TEXT("Звук"));
    Row(0, TEXT("Credits"), TEXT("Титры"));
    Row(0, TEXT("Quit"), TEXT("Выйти из игры"));
}

bool AObolonMenu::Pick(int32, FName Row, bool, AActor*)
{
    AObolonPlayer* P = AObolonPlayer::Get(this);
    if (Row == TEXT("Main") || Row == TEXT("Video") || Row == TEXT("Sound") || Row == TEXT("Credits")) { At = Row; Part = 0; return true; }
    if (At == TEXT("Video") || At == TEXT("Sound")) { UObolonVideo& V = UObolonVideo::Get(); V.Next(Row); V.Apply(this); return true; }
    if (At == TEXT("Credits")) { Part = FCString::Atoi(*Row.ToString().Mid(1)); return true; }
    if (!P || Row == TEXT("Resume")) return false;
    if (Row == TEXT("Save")) { P->Say(FText::FromString(P->SaveGame() ? TEXT("Игра сохранена") : TEXT("Сейчас сохранить нельзя"))); return false; }
    if (Row == TEXT("Load")) { if (!P->LoadGame()) P->Say(FText::FromString(TEXT("Сохранения нет"))); return false; }
    if (Row == TEXT("Quit")) UKismetSystemLibrary::QuitGame(this, P, EQuitPreference::Quit, false);
    return false;
}

void AObolonMenu::PanelClosed() { At = TEXT("Main"); Part = 0; }
