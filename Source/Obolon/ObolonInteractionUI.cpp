#include "ObolonInteractionUI.h"
#include "ObolonExplore.h"
#include "ObolonPen.h"
#include "ObolonWeaponIcon.h"
#include "GameFramework/PlayerController.h"

using namespace ObolonPen;

namespace
{
    /** Часть контура от начала: ход удержания. */
    TArray<FPoint> Along(TArray<FPoint> P, float Share)
    {
        P.Add(FPoint(P[0]));
        float Length = 0;
        for (int32 K = 1; K < P.Num(); ++K) Length += FPoint::Distance(P[K - 1], P[K]);
        float Left = Length * FMath::Clamp(Share, 0.f, 1.f);
        TArray<FPoint> Out = {P[0]};
        for (int32 K = 1; K < P.Num() && Left > 0; ++K)
        {
            const float D = FPoint::Distance(P[K - 1], P[K]);
            Out.Add(D <= Left ? P[K] : FMath::Lerp(P[K - 1], P[K], Left / FMath::Max(D, .01f)));
            Left -= D;
        }
        return Out;
    }

    /** Пиктограмма вида действия в квадрате 24×24 с серединой в C. */
    void Pictogram(FPen& P, EObolonInteractionType Type, FPoint C, FColor Col)
    {
        using K = EObolonInteractionType;
        const float W = 2.4f;
        auto L = [&](std::initializer_list<FPoint> Q, bool bClosed = false) { TArray<FPoint> A; for (const FPoint& O : Q) A.Add(C + O); P.Line(A, Col, W, bClosed); };
        auto F = [&](std::initializer_list<FPoint> Q) { TArray<FPoint> A; for (const FPoint& O : Q) A.Add(C + O); P.Fill(A, Col); };
        switch (Type)
        {
        case K::Open: case K::Close: L({{-8, 11}, {-8, -11}, {8, -11}, {8, 11}}); F({{-4, -8}, {5, -5}, {5, 11}, {-4, 11}}); break;
        case K::Enter: L({{-1, -11}, {9, -11}, {9, 11}, {-1, 11}}); L({{-11, 0}, {4, 0}}); L({{-2, -5}, {4, 0}, {-2, 5}}); break;
        case K::Exit: L({{1, -11}, {-9, -11}, {-9, 11}, {1, 11}}); L({{-4, 0}, {11, 0}}); L({{6, -5}, {11, 0}, {6, 5}}); break;
        case K::Pickup: L({{-9, 2}, {-9, 10}, {9, 10}, {9, 2}}); L({{0, -11}, {0, 4}}); L({{-5, -1}, {0, 5}, {5, -1}}); break;
        case K::Search: case K::Inspect: P.Ring(C + FPoint(-2, -2), 7, Col, W); L({{3, 3}, {10, 10}}); break;
        case K::Unlock: case K::Lock: F({{-8, -1}, {8, -1}, {8, 11}, {-8, 11}}); if (Type == K::Lock) L({{-5, -1}, {-5, -7}, {0, -11}, {5, -7}, {5, -1}}); else L({{-5, -1}, {-5, -7}, {0, -11}, {5, -8}}); break;
        case K::SwitchOn: case K::SwitchOff: case K::Activate: case K::Deactivate: F({{3, -12}, {-7, 2}, {-1, 2}}); F({{-1, 2}, {-3, 12}, {7, -2}}); F({{3, -12}, {-1, 2}, {7, -2}, {1, -2}}); break;
        case K::Trade: P.Ring(C + FPoint(-3, 2), 7, Col, W); P.Ring(C + FPoint(4, -4), 6, Col, W); break;
        case K::Storage: L({{-10, -4}, {10, -4}, {10, 10}, {-10, 10}}, true); L({{-10, -4}, {-7, -10}, {7, -10}, {10, -4}}); L({{-3, 2}, {3, 2}}); break;
        case K::Rest: L({{-11, 9}, {-11, -7}}); L({{-11, 4}, {11, 4}, {11, 9}}); F({{-8, -2}, {-2, -2}, {-2, 3}, {-8, 3}}); F({{0, -1}, {10, 0}, {10, 3}, {0, 3}}); break;
        case K::Drive: case K::Mount: case K::Dismount: P.Ring(C, 10, Col, W); P.Ring(C, 3, Col, W); L({{0, 3}, {0, 10}}); L({{-3, -1}, {-10, -3}}); L({{3, -1}, {10, -3}}); break;
        case K::Repair: L({{-9, 10}, {3, -2}}); L({{3, -2}, {1, -8}, {6, -11}}); L({{3, -2}, {9, -1}, {11, -6}}); break;
        case K::Read: L({{0, -7}, {0, 10}}); L({{0, -7}, {-10, -10}, {-10, 7}, {0, 10}, {10, 7}, {10, -10}, {0, -7}}); break;
        case K::Climb: L({{-6, -11}, {-6, 11}}); L({{6, -11}, {6, 11}}); for (const float Y : {-7.f, 0.f, 7.f}) L({{-6, Y}, {6, Y}}); break;
        default: F({{0, -10}, {10, 0}, {0, 10}, {-10, 0}}); break;
        }
    }

    bool IsPad(const UUserWidget* W) { const AObolonPlayer* P = Cast<AObolonPlayer>(W->GetOwningPlayer()); return P && P->UsesGamepad(); }
}

// ---------------------------------------------------------------- Подсказка

UObolonInteractionWidget* UObolonInteractionWidget::Make(APlayerController* Owner) { return Create<UObolonInteractionWidget>(Owner, TEXT("/Game/Obolon/Interaction/UI/WBP_InteractionPrompt.WBP_InteractionPrompt_C"), 5); }

void UObolonInteractionWidget::Watch(UObolonInteractionComponent* To)
{
    if (Source.Get() == To && (To || Source.IsExplicitlyNull())) return;
    if (UObolonInteractionComponent* C = Source.Get())
    {
        C->OnInteractionTargetChanged.RemoveAll(this);
        C->OnInteractionStarted.RemoveAll(this);
        C->OnInteractionProgress.RemoveAll(this);
        C->OnInteractionCompleted.RemoveAll(this);
        C->OnInteractionCancelled.RemoveAll(this);
        C->OnInteractionFailed.RemoveAll(this);
    }
    Source = To;
    bShow = bHolding = false;
    if (!To) return;
    To->OnInteractionTargetChanged.AddDynamic(this, &UObolonInteractionWidget::Changed);
    To->OnInteractionStarted.AddDynamic(this, &UObolonInteractionWidget::Started);
    To->OnInteractionProgress.AddDynamic(this, &UObolonInteractionWidget::Progressed);
    To->OnInteractionCompleted.AddDynamic(this, &UObolonInteractionWidget::Completed);
    To->OnInteractionCancelled.AddDynamic(this, &UObolonInteractionWidget::Cancelled);
    To->OnInteractionFailed.AddDynamic(this, &UObolonInteractionWidget::Failed);
    if (To->GetFocusedObject()) Changed(To->GetFocusedObject(), To->GetCurrentInteractionData());
}

void UObolonInteractionWidget::NativeDestruct() { Watch(nullptr); Super::NativeDestruct(); }

void UObolonInteractionWidget::Set(const FObolonInteractionData& New, bool bOn)
{
    bShow = bOn;
    if (!bOn) { bHolding = false; return; } // гаснет с прежним текстом
    if (New.ObjectID != Data.ObjectID || New.InteractionID != Data.InteractionID) Progress = 0;
    Data = New;
}

void UObolonInteractionWidget::ShowNote(const FObolonInteractionData& New)
{
    const bool bOn = New.InteractionType != EObolonInteractionType::None;
    if (!bOn && !bNote) return;
    bNote = bOn;
    Set(New, bOn);
}

void UObolonInteractionWidget::Changed(AActor* Target, const FObolonInteractionData& New) { bNote = false; Set(New, Target != nullptr); }
void UObolonInteractionWidget::Started(AActor*, float) { bHolding = true; Progress = 0; }
void UObolonInteractionWidget::Progressed(AActor*, float Value) { Progress = Value; }
void UObolonInteractionWidget::Completed(AActor*, FName) { bHolding = false; Progress = 0; Flash = 1; }
void UObolonInteractionWidget::Cancelled(AActor*, EObolonInteractionCancel) { bHolding = false; Progress = 0; }
void UObolonInteractionWidget::Failed(AActor*, const FText&) { Shake = 1; }

void UObolonInteractionWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt);
    Fade = FMath::FInterpConstantTo(Fade, bShow ? 1.f : 0.f, Dt, 1 / FMath::Max(.02f, FadeTime));
    Grow = FMath::FInterpTo(Grow, bHolding ? 1.f : 0.f, Dt, 14);
    Flash = FMath::Max(0.f, Flash - Dt / .32f);
    Shake = FMath::Max(0.f, Shake - Dt / .3f);
}

int32 UObolonInteractionWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, G, Cull, Out, Layer, Style, bEnabled);
    if (Fade <= .01f || Data.InteractionType == EObolonInteractionType::None) return Layer;
    const FPoint Size = FPoint(G.GetLocalSize());
    const bool bCan = Data.bEnabled;
    const bool bLocked = !bCan && (!Data.RequiredItemID.IsNone() || Data.InteractionType == EObolonInteractionType::Unlock || Data.InteractionType == EObolonInteractionType::SwitchOn);
    const FColor Accent = Flash > 0 ? Done : bHolding ? Active : bCan ? Ready : bLocked ? Shut : Quiet;
    const auto& Set = UObolonInteractionSettings::Get();
    const bool bPad = IsPad(this);

    // Строки: имя объекта, действие, подробность, вторая клавиша.
    FPen Pen{Out, G, Layer + 1, Fade};
    const FSlateFontInfo Small = Pen.Font(TEXT("Bold"), 13, Ink, 0), Big = Pen.Font(TEXT("Black"), 20, Ink, 2), KeyFont = Pen.Font(TEXT("Black"), 19, Ink, 0), Note = Pen.Font(TEXT("Bold"), 12.5f, Ink, 0);
    FString Name = Data.DisplayName.ToString().ToUpper();
    if (bShowDistance && Source.IsValid() && Source->GetFocusedObject() && Source->GetOwner()) Name += FString::Printf(TEXT("  %.1f м"), FVector::Dist(Source->GetFocusedObject()->GetActorLocation(), Source->GetOwner()->GetActorLocation()) / 100);
    FString Action = bCan ? Data.ActionText.ToString() : Data.FailureText.ToString();
    if (bCan && Data.bRequiresHold && !bHolding) Action = FString(TEXT("Удерживать: ")) + Action;
    FString Extra = bCan ? Data.Details.ToString() : FString();
    if (bCan && !Data.RequiredItemID.IsNone()) Extra = FString(TEXT("Есть: ")) + ObolonText::Item(Data.RequiredItemID).ToString();
    const FString Key = UObolonInteractionSettings::KeyText(Set.InteractKeys, bPad).ToString().ToUpper();
    const FString Other = bCan && !Data.AlternateText.IsEmpty() ? FString::Printf(TEXT("[%s] %s"), *UObolonInteractionSettings::KeyText(Set.AlternateKeys, bPad).ToString(), *Data.AlternateText.ToString()) : FString();
    if (!Other.IsEmpty()) Extra += (Extra.IsEmpty() ? TEXT("") : TEXT("    ")) + Other;

    const FPoint NameSize = FPen::Measure(Name, Small), ActionSize = FPen::Measure(Action, Big), ExtraSize = Extra.IsEmpty() ? FPoint(0) : FPen::Measure(Extra, Note);
    const float Badge = FMath::Max(46.f, FPen::Measure(Key, KeyFont).X + 24), Pad = 16;
    const float Wide = FMath::Max3(NameSize.X + 32, ActionSize.X, ExtraSize.X), High = Extra.IsEmpty() ? 74 : 98;
    const FPoint Full(Badge + Wide + Pad * 3, High);
    const float Scale = 1 + .06f * Grow + .07f * FMath::Sin(Flash * UE_PI) * (Flash > 0) + .05f * (Fade - 1);
    const float Shift = Shake > 0 ? FMath::Sin(Shake * 26) * 7 * Shake : 0;
    const FPoint Corner(FMath::RoundToFloat((Size.X - Full.X) / 2 + Shift), FMath::RoundToFloat(Size.Y / 2 + Below + (1 - Fade) * 8));
    const FGeometry Local = G.MakeChild(FVector2f(Full), FSlateLayoutTransform(Corner), FSlateRenderTransform(Scale), FVector2f(.5f, 0));
    FPen P{Out, Local, Layer + 1, Fade};

    const TArray<FPoint> Frame = Shard(FPoint(0), Full, 13);
    P.Fill(Shard(FPoint(4, 6), Full, 13), Ink, .45f); // тень от чернил
    P.Fill(Frame, Ink, .9f);
    P.Layer = Layer + 2;
    P.Line(Frame, Ink, 6, true);
    P.Line(Shard(FPoint(3, 3), Full - FPoint(6, 6), 11), Accent, 2.2f, true);
    if (Flash > 0) P.Fill(Frame, Done, .35f * Flash);

    // Клавиша. Когда действовать нельзя, вместо неё крест.
    const FPoint At(Pad, 15);
    const FPoint BadgeSize(Badge, 44);
    const TArray<FPoint> Plate = Shard(At, BadgeSize, 8);
    P.Fill(Plate, bCan ? Accent : Ink, bCan ? 1.f : .6f);
    P.Layer = Layer + 3;
    P.Line(Plate, bCan ? Ink : Accent, 2.5f, true);
    if (bCan)
    {
        const FPoint K = FPen::Measure(Key, KeyFont);
        P.Text(Key, At + (BadgeSize - K) / 2, KeyFont, Ink);
    }
    else
    {
        const FPoint C = At + BadgeSize / 2;
        P.Line({C + FPoint(-9, -9), C + FPoint(9, 9)}, Accent, 4);
        P.Line({C + FPoint(9, -9), C + FPoint(-9, 9)}, Accent, 4);
    }
    // Ход удержания: контур клавиши и полоса внизу.
    if (Progress > 0)
    {
        P.Line(Along(Shard(At - FPoint(4, 4), BadgeSize + FPoint(8, 8), 9), Progress), Text, 4);
        const float X = Badge + Pad * 2, W = Full.X - X - Pad;
        P.Box(FPoint(X, High - 13), FPoint(W, 5), Quiet, .5f);
        P.Box(FPoint(X, High - 13), FPoint(W * Progress, 5), Active);
    }
    const float X = Badge + Pad * 2;
    Pictogram(P, bLocked && Data.InteractionType != EObolonInteractionType::SwitchOn ? EObolonInteractionType::Lock : Data.InteractionType, FPoint(X + 11, 20), Accent);
    P.Text(Name, FPoint(X + 30, 11), Small, Quiet == Accent ? Text : FColor(0xC9, 0xBF, 0xA9));
    P.Text(Action, FPoint(X, 31), Big, bCan ? Text : Accent == Quiet ? FColor(0xB8, 0xB6, 0xA8) : FColor(0xF0, 0x8E, 0x6E));
    if (!Extra.IsEmpty()) P.Text(Extra, FPoint(X, 63), Note, FColor(0xD9, 0xCF, 0xB8));
    return Layer + 4;
}

// ---------------------------------------------------------------- Панель на ПКМ

UObolonCardWidget* UObolonCardWidget::Make(APlayerController* Owner) { return Create<UObolonCardWidget>(Owner, TEXT("/Game/Obolon/Interaction/UI/WBP_InteractionCard.WBP_InteractionCard_C"), 6); }

void UObolonCardWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt);
    const UObolonInteractionComponent* C = Source.Get();
    const bool bOpen = C && C->IsCardOpen();
    if (bOpen) { Card = C->GetCard(); Row = C->GetCardRow(); if (Fade <= 0) Mark = float(Row); }
    Fade = FMath::FInterpConstantTo(Fade, bOpen ? 1.f : 0.f, Dt, 1 / FMath::Max(.02f, FadeTime));
    Mark = FMath::FInterpTo(Mark, float(Row), Dt, 22);
}

int32 UObolonCardWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, G, Cull, Out, Layer, Style, bEnabled);
    if (Fade <= .01f || !Card.Actions.Num()) return Layer;
    const UObolonInteractionWidget* C = GetDefault<UObolonInteractionWidget>();
    const FPoint Size = FPoint(G.GetLocalSize());
    const bool bPad = IsPad(this);
    const FPen Ruler{Out, G, Layer + 1, Fade};
    const FSlateFontInfo Head = Ruler.Font(TEXT("Black"), 20, C->Ink, 2), Small = Ruler.Font(TEXT("Bold"), 12.5f, C->Ink, 0), Line = Ruler.Font(TEXT("Bold"), 15, C->Ink, 0), KeyFont = Ruler.Font(TEXT("Black"), 15, C->Ink, 0), Tiny = Ruler.Font(TEXT("Bold"), 11.5f, C->Ink, 0);
    const FString Name = Card.Name.ToString().ToUpper(), About = Card.About.ToString(), State = Card.State.ToString();
    const FString Foot = FString::Printf(TEXT("%s    [%s] Выбрать"), bPad ? TEXT("[↕]") : TEXT("[Колесо]"), *(bPad ? UObolonInteractionSettings::KeyText(UObolonInteractionSettings::Get().InteractKeys, true).ToString() : FString(TEXT("ЛКМ"))));

    // Ширина — по самой длинной строке, высота — по числу действий.
    constexpr float Pad = 18, RowHigh = 40, RowWhy = 56, Lead = 84;
    float Wide = FMath::Max3(FPen::Measure(Name, Head).X, FPen::Measure(About, Small).X, FPen::Measure(State, Line).X + (Card.Pips >= 0 ? 26 + 20 * Card.PipsMax : 0));
    Wide = FMath::Max(Wide, FPen::Measure(Foot, Tiny).X);
    TArray<float> Tops;
    float Y = 18 + 32 + (About.IsEmpty() ? 0 : 22) + (State.IsEmpty() ? 0 : 28) + (Card.Bar >= 0 ? 14 : 0) + 8;
    const float Top = Y;
    for (const FObolonCardAction& A : Card.Actions)
    {
        Tops.Add(Y);
        Y += A.Why.IsEmpty() ? RowHigh : RowWhy;
        Wide = FMath::Max3(Wide, Lead + FPen::Measure((A.Hold > 0 ? FString(TEXT("Удерживать: ")) : FString()) + A.Text.ToString(), Line).X, Lead + FPen::Measure(A.Why.ToString(), Tiny).X);
    }
    const FPoint Full(FMath::Max(300.f, Wide + Pad * 2 + 6), Y + 34);
    const FPoint Corner(FMath::RoundToFloat(FMath::Min(Size.X / 2 + Aside + (1 - Fade) * 14, Size.X - Full.X - 24)), FMath::RoundToFloat(FMath::Clamp((Size.Y - Full.Y) / 2 - 30, 24.f, FMath::Max(24.f, Size.Y - Full.Y - 24))));
    Place = FBox2f(Corner, Corner + Full);
    const FGeometry Local = G.MakeChild(FVector2f(Full), FSlateLayoutTransform(Corner));
    FPen P{Out, Local, Layer + 1, Fade};
    const TArray<FPoint> Frame = Shard(FPoint(0), Full, 16);
    P.Fill(Shard(FPoint(5, 7), Full, 16), C->Ink, .45f);
    P.Fill(Frame, C->Ink, .92f);
    P.Layer = Layer + 2;
    P.Line(Frame, C->Ink, 6, true);
    P.Line(Shard(FPoint(3, 3), Full - FPoint(6, 6), 14), C->Ready, 2.2f, true);

    // Кто это и в каком состоянии.
    float At = 16;
    P.Text(Name, FPoint(Pad, At), Head, C->Text);
    At += 32;
    if (!About.IsEmpty()) { P.Text(About, FPoint(Pad, At), Small, FColor(0xC9, 0xBF, 0xA9)); At += 22; }
    if (!State.IsEmpty())
    {
        P.Text(State, FPoint(Pad, At), Line, C->Active);
        for (int32 I = 0; I < Card.PipsMax && Card.Pips >= 0; ++I)
        {
            const FPoint Q(Full.X - Pad - 8 - 20 * (Card.PipsMax - 1 - I), At + 11);
            const TArray<FPoint> Pip = {Q + FPoint(0, -7), Q + FPoint(6, 0), Q + FPoint(0, 7), Q + FPoint(-6, 0)};
            if (I < Card.Pips) P.Fill(Pip, C->Ready);
            P.Line(Pip, I < Card.Pips ? C->Ready : C->Quiet, 2, true);
        }
        At += 28;
    }
    if (Card.Bar >= 0)
    {
        const float W = Full.X - Pad * 2, V = FMath::Clamp(Card.Bar, 0.f, 1.f);
        P.Box(FPoint(Pad, At), FPoint(W, 6), C->Quiet, .45f);
        if (V > 0) P.Box(FPoint(Pad, At), FPoint(W * V, 6), V > .6f ? C->Done : V > .3f ? C->Ready : C->Shut);
    }
    P.Line({FPoint(Pad, Top - 5), FPoint(Full.X - Pad, Top - 6)}, C->Quiet, 1.6f, false, .6f);

    // Действия. Выбранное — на светлой плашке, она переезжает между строками.
    const int32 Low = FMath::Clamp(FMath::FloorToInt32(Mark), 0, Card.Actions.Num() - 1), Next = FMath::Min(Low + 1, Card.Actions.Num() - 1);
    const float Part = FMath::Clamp(Mark - Low, 0.f, 1.f);
    auto High = [&](int32 I) { return Card.Actions[I].Why.IsEmpty() ? RowHigh : RowWhy; };
    const int32 Now = FMath::Clamp(Row, 0, Card.Actions.Num() - 1);
    const FObolonCardAction& Chosen = Card.Actions[Now];
    const UObolonInteractionComponent* From = Source.Get();
    const float Shake = From ? From->GetCardShake() : 0, Shift = Shake > 0 ? FMath::Sin(Shake * 26) * 6 * Shake : 0;
    const FPoint Plate(Pad - 8 + Shift, FMath::Lerp(Tops[Low], Tops[Next], Part) + 2), PlateSize(Full.X - Pad * 2 + 16, FMath::Lerp(High(Low), High(Next), Part) - 5);
    P.Fill(Shard(Plate, PlateSize, 7), Chosen.Why.IsEmpty() ? C->Ready : C->Quiet, Chosen.Why.IsEmpty() ? 1.f : .55f);
    if (const float Done = From && From->IsCardOpen() ? From->GetCardProgress() : 0; Done > 0) P.Box(FPoint(Plate.X + 6, Plate.Y + PlateSize.Y - 7), FPoint((PlateSize.X - 14) * Done, 5), C->Active);
    P.Layer = Layer + 3;
    for (int32 I = 0; I < Card.Actions.Num(); ++I)
    {
        const FObolonCardAction& A = Card.Actions[I];
        const bool bCan = A.Why.IsEmpty(), bOn = I == Now;
        const FColor Paint = bOn && bCan ? C->Ink : bCan ? C->Text : bOn ? C->Text : FColor(0x9A, 0x98, 0x8C);
        const float X = Pad + (bOn ? Shift : 0), Row0 = Tops[I] + 2;
        // Номер на клавиатуре; у геймпада выбирают крестовиной.
        if (!bPad)
        {
            const FString Key = FString::FromInt(I + 1);
            const TArray<FPoint> Cap = Shard(FPoint(X, Row0 + 5), FPoint(26, 25), 5);
            P.Line(Cap, Paint, 2, true, bCan ? 1 : .6f);
            P.Text(Key, FPoint(X + 13, Row0 + 17) - FPen::Measure(Key, KeyFont) / 2, KeyFont, Paint);
        }
        Pictogram(P, A.Type, FPoint(X + (bPad ? 16 : 50), Row0 + 17), Paint);
        const FString Word = (bCan && A.Hold > 0 ? FString(TEXT("Удерживать: ")) : FString()) + A.Text.ToString();
        P.Text(Word, FPoint(X + (bPad ? 38 : 72), Row0 + 6), Line, Paint);
        if (!bCan) P.Text(A.Why.ToString(), FPoint(X + (bPad ? 38 : 72), Row0 + 29), Tiny, bOn ? FColor(0xF0, 0xC8, 0xB0) : FColor(0xD0, 0x86, 0x6A));
    }
    P.Text(Foot, FPoint(Pad, Full.Y - 29), Tiny, FColor(0xB0, 0xA8, 0x95));
    return Layer + 4;
}

// ---------------------------------------------------------------- Окно

UObolonPanelWidget* UObolonPanelWidget::Make(APlayerController* Owner) { return Create<UObolonPanelWidget>(Owner, TEXT("/Game/Obolon/Interaction/UI/WBP_InteractionPanel.WBP_InteractionPanel_C"), 8); }

void UObolonPanelWidget::Open(const FObolonPanelPage& InPage) { bShow = true; Column = Row = 0; SetPage(InPage); if (Page.Rows[0].IsEmpty() && Page.Rows[1].Num()) Column = 1; }

void UObolonPanelWidget::SetPage(const FObolonPanelPage& InPage)
{
    Page = InPage;
    if (Page.Rows[Column].IsEmpty() && Page.Rows[1 - Column].Num()) Column = 1 - Column;
    Row = FMath::Clamp(Row, 0, FMath::Max(0, Page.Rows[Column].Num() - 1));
}

void UObolonPanelWidget::Move(int32 DX, int32 DY) { Step(Column, Row, DX, DY); }

bool UObolonPanelWidget::FindWay(int32 ToColumn, FName Id, FIntPoint& Key, int32& Lost) const
{
    const FIntPoint Start(Column, Row);
    TMap<FIntPoint, FIntPoint> First; // ячейка → с какой клавиши начинается путь к ней
    TArray<FIntPoint> Queue = {Start};
    First.Add(Start, FIntPoint::ZeroValue);
    for (int32 I = 0; I < Queue.Num(); ++I)
    {
        const FIntPoint From = Queue[I], Began = First[From];
        for (const FIntPoint& K : {FIntPoint(0, 1), FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, -1)})
        {
            FIntPoint At = From;
            Step(At.X, At.Y, K.X, K.Y);
            if (First.Contains(At)) continue;
            First.Add(At, I ? Began : K);
            Queue.Add(At);
        }
    }
    Lost = FMath::Max(0, Page.Rows[0].Num() + Page.Rows[1].Num() - Queue.Num());
    const FIntPoint* Found = Queue.FindByPredicate([&](const FIntPoint& At) { return At.X == ToColumn && Page.Rows[At.X].IsValidIndex(At.Y) && Page.Rows[At.X][At.Y].Id == Id; });
    if (Found) Key = First[*Found];
    return Found != nullptr;
}

void UObolonPanelWidget::Step(int32& InColumn, int32& InRow, int32 DX, int32 DY) const
{
    // Сетка: выбирается ближайшая ячейка в нужную сторону, в том числе в соседнем столбце.
    const FSpot* Now = (DX || DY) && (Page.Groups[0].Num() || Page.Groups[1].Num()) ? Spots.FindByPredicate([&](const FSpot& S) { return S.Column == InColumn && S.Row == InRow; }) : nullptr;
    if (Now && (DX || Page.Groups[InColumn].Num()))
    {
        const FVector2D From = Now->Box.GetCenter();
        const FSpot* Best = nullptr;
        double Least = MAX_dbl;
        for (const FSpot& S : Spots)
        {
            const FVector2D D = S.Box.GetCenter() - From;
            const double Along = DX ? D.X * DX : D.Y * DY, Aside = FMath::Abs(DX ? D.Y : D.X);
            if (&S == Now || Along < 6 || (S.Column == InColumn && S.Row == InRow) || (DY && S.Column != InColumn)) continue;
            const double Far = Along + Aside * 2.5;
            if (Far < Least) { Least = Far; Best = &S; }
        }
        if (Best) { InRow = Best->Row; InColumn = Best->Column; }
        return;
    }
    if (DX && Page.Rows[FMath::Clamp(InColumn + DX, 0, 1)].Num()) InColumn = FMath::Clamp(InColumn + DX, 0, 1);
    const int32 N = Page.Rows[InColumn].Num();
    InRow = N ? ((FMath::Min(InRow, N - 1) + DY) % N + N) % N : 0;
}

int32 UObolonPanelWidget::PointTab(const FVector2D& At) const { return TabSpots.IndexOfByPredicate([&](const FBox2D& B) { return B.IsInside(At / Shrink); }); }

bool UObolonPanelWidget::Point(const FVector2D& At)
{
    for (const FSpot& S : Spots) if (S.Box.IsInside(At / Shrink)) { Column = S.Column; Row = S.Row; return true; }
    return false;
}

void UObolonPanelWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt);
    Fade = FMath::FInterpConstantTo(Fade, bShow ? 1.f : 0.f, Dt, 8);
    if (!bShow) return;
    // По снимку за кадр: окно открывается сразу, картинки появляются следом.
    const auto* Icons = UObolonWeaponIcons::Get(this);
    const int32 Was = Icons ? Icons->GetShots() : 0;
    for (int32 I = 0; I < 2 && Icons; ++I)
        if (Page.Groups[I].Num()) for (const FObolonPanelRow& R : Page.Rows[I]) if (Page.Groups[I][R.Group].Cells >= 0 && !FindIcon(R, false)) { FindIcon(R, true); if (Icons->GetShots() != Was || Icons->IsWaiting()) return; }
}

const FSlateBrush* UObolonPanelWidget::FindIcon(const FObolonPanelRow& R, bool bMake) const
{
    auto* Icons = UObolonWeaponIcons::Get(this);
    if (!Icons) return nullptr;
    if (R.Look.IsValid()) return bMake || Icons->Has(R.Look) ? Icons->Find(R.Look) : nullptr;
    return R.Mesh.IsNull() ? nullptr : Icons->FindModel(R.Mesh, R.Cells > 1, bMake);
}

struct FObolonPanelPen { FPen& P; const FSlateFontInfo &Line, &Small, &Tiny; const UObolonInteractionWidget* C; };

float UObolonPanelWidget::PaintGroups(FObolonPanelPen* Pen, int32 Side, FPoint At, float Wide) const
{
    constexpr float Cell = 58, Gap = 5, Step = Cell + Gap;
    const int32 Across = FMath::Max(1, FMath::FloorToInt32((Wide + Gap) / Step));
    float Y = At.Y;
    for (int32 G = 0; G < Page.Groups[Side].Num(); ++G)
    {
        const FObolonPanelGroup& Group = Page.Groups[Side][G];
        TArray<int32> Mine;
        for (int32 R = 0; R < Page.Rows[Side].Num(); ++R) if (Page.Rows[Side][R].Group == G) Mine.Add(R);
        if (Pen)
        {
            Pen->P.Text(Group.Title.ToString(), FPoint(At.X + 4, Y), Pen->Small, Pen->C->Ready);
            const FString Note = Group.Note.ToString();
            if (!Note.IsEmpty()) Pen->P.Text(Note, FPoint(At.X + Wide - 4 - FPen::Measure(Note, Pen->Small).X, Y), Pen->Small, Pen->C->Quiet);
        }
        Y += 24;
        if (Group.Cells < 0)
        {
            for (const int32 R : Mine)
            {
                const FObolonPanelRow& Item = Page.Rows[Side][R];
                const FPoint Q(At.X, Y), Size(Wide, 30);
                Y += 33;
                if (!Pen) continue;
                const bool bSel = Side == Column && R == Row;
                if (bSel) Pen->P.Fill(Shard(Q, Size, 6), Item.bEnabled ? Pen->C->Ready : Pen->C->Quiet);
                else Pen->P.Box(Q, Size, Pen->C->Quiet, .15f);
                const FColor Paint = bSel ? Pen->C->Ink : Item.bEnabled ? Pen->C->Text : Pen->C->Quiet;
                ++Pen->P.Layer;
                const FString Name = Item.Name.ToString(), Note = Item.Note.ToString();
                Pen->P.Text(Name, Q + FPoint(12, 5), Pen->Line, Paint);
                Pen->P.Text(Note, Q + FPoint(Wide - 12 - FPen::Measure(Note, Pen->Small).X, 7), Pen->Small, Paint);
                --Pen->P.Layer;
                Spots.Add({FBox2D(FVector2D(Q), FVector2D(Q + Size)), Side, R});
            }
            Y += 10;
            continue;
        }
        // Сетка. Вещь на несколько ячеек занимает соседние; если подряд столько нет — продолжается в следующем ряду.
        const bool bFree = Group.Cells == 0;
        int32 Need = 0;
        for (const int32 R : Mine) Need += FMath::Max(1, Page.Rows[Side][R].Cells);
        const int32 Total = FMath::Max3(1, Group.Cells, Need);
        TArray<int32> Owner;
        Owner.Init(INDEX_NONE, Total);
        Mine.StableSort([&](int32 A, int32 B) { return Page.Rows[Side][A].Cells > Page.Rows[Side][B].Cells; });
        for (const int32 R : Mine)
        {
            const int32 N = FMath::Max(1, Page.Rows[Side][R].Cells);
            int32 Put = INDEX_NONE;
            for (int32 I = 0; I + N <= Total && Put == INDEX_NONE; ++I)
            {
                bool bOk = N > Across ? I % Across == 0 : I / Across == (I + N - 1) / Across;
                for (int32 K = 0; K < N && bOk; ++K) bOk = Owner[I + K] == INDEX_NONE;
                if (bOk) Put = I;
            }
            int32 Left = N;
            for (int32 I = FMath::Max(0, Put); I < Total && Left > 0; ++I) if (Owner[I] == INDEX_NONE) { Owner[I] = R; --Left; }
        }
        const float Top = Y;
        Y += ((Total + Across - 1) / Across) * Step + 10;
        if (!Pen) continue;
        auto Place = [&](int32 I) { return FPoint(At.X + (I % Across) * Step, Top + (I / Across) * Step); };
        for (int32 I = 0; I < Total; ++I)
        {
            if (Owner[I] != INDEX_NONE) continue;
            if (bFree) { if (Mine.IsEmpty()) Pen->P.Text(TEXT("Пусто"), FPoint(At.X + 8, Top + 16), Pen->Line, Pen->C->Quiet); continue; }
            const FPoint Q = Place(I);
            Pen->P.Box(Q, FPoint(Cell, Cell), Pen->C->Quiet, .10f);
            Pen->P.Line({Q, Q + FPoint(Cell, 0), Q + FPoint(Cell, Cell), Q + FPoint(0, Cell)}, Pen->C->Quiet, 1.5f, true, .45f);
        }
        TSet<int32> Named;
        for (int32 I = 0; I < Total; ++I)
        {
            const int32 R = Owner[I];
            if (R == INDEX_NONE || (I % Across && Owner[I - 1] == R)) continue;
            int32 N = 1;
            while ((I + N) % Across && I + N < Total && Owner[I + N] == R) ++N;
            const FObolonPanelRow& Item = Page.Rows[Side][R];
            const FPoint Q = Place(I), Size(N * Step - Gap, Cell);
            const bool bSel = Side == Column && R == Row, bOver = !bFree && I + N > Group.Cells;
            const FColor Edge = bSel ? Pen->C->Ready : Pen->C->Text;
            Pen->P.Fill(Shard(Q, Size, 5), bSel ? Pen->C->Ready : bOver ? FColor(0x8A, 0x3A, 0x2A) : FColor(0x6E, 0x66, 0x58), bSel ? .5f : .42f);
            Pen->P.Line(Shard(Q, Size, 5), Edge, bSel ? 3.4f : 1.6f, true, bSel ? 1 : .55f);
            Spots.Add({FBox2D(FVector2D(Q), FVector2D(Q + Size)), Side, R});
            bool bAgain = false;
            Named.Add(R, &bAgain);
            if (bAgain) continue;
            ++Pen->P.Layer;
            if (const FSlateBrush* Icon = FindIcon(Item, false))
            {
                const float Ratio = float(Icon->ImageSize.X / FMath::Max(1., Icon->ImageSize.Y)), H = FMath::Min(Cell - 6, (Size.X - 6) / Ratio);
                const FPoint Box(H * Ratio, H);
                FSlateDrawElement::MakeBox(Pen->P.Out, Pen->P.Layer, Pen->P.G.ToPaintGeometry(Box, FSlateLayoutTransform(Q + (Size - Box) / 2)), Icon, ESlateDrawEffect::None, FLinearColor(1, 1, 1, Pen->P.Alpha * (Item.bEnabled ? 1 : .55f)));
            }
            else
            {
                // Картинки ещё нет: первые буквы названия.
                const FString Short = Item.Name.ToString().Left(N > 1 ? 12 : 5);
                Pen->P.Text(Short, Q + (Size - FPen::Measure(Short, Pen->Tiny)) / 2, Pen->Tiny, Pen->C->Text);
            }
            if (!Item.Tag.IsEmpty())
            {
                const FString Price = Item.Tag.ToString();
                const FPoint Wide2 = FPen::Measure(Price, Pen->Small) + FPoint(8, 0);
                Pen->P.Layer += 2;
                Pen->P.Box(Q + FPoint(2, 2), Wide2, Pen->C->Ink, .8f);
                ++Pen->P.Layer;
                Pen->P.Text(Price, Q + FPoint(6, 2), Pen->Small, Item.bEnabled ? Pen->C->Ready : Pen->C->Quiet);
                Pen->P.Layer -= 3;
            }
            if (Item.Count > 1)
            {
                const FString Many = FString::FromInt(Item.Count);
                ++Pen->P.Layer;
                Pen->P.Text(Many, Q + Size - FPen::Measure(Many, Pen->Small) - FPoint(5, 2), Pen->Small, Pen->C->Text);
                --Pen->P.Layer;
            }
            --Pen->P.Layer;
        }
    }
    return Y - At.Y;
}

int32 UObolonPanelWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, G, Cull, Out, Layer, Style, bEnabled);
    Spots.Reset();
    TabSpots.Reset();
    if (Fade <= .01f) return Layer;
    const UObolonInteractionWidget* C = GetDefault<UObolonInteractionWidget>();
    FPoint Size = FPoint(G.GetLocalSize());
    const FPen Ruler{Out, G, Layer + 1, Fade};
    const FSlateFontInfo Head = Ruler.Font(TEXT("Black"), 24, C->Ink, 2), Line = Ruler.Font(TEXT("Bold"), 15, C->Ink, 0), Small = Ruler.Font(TEXT("Bold"), 12.5f, C->Ink, 0);
    const bool bTwo = !Page.Heads[1].IsEmpty();
    const int32 Shown = 11;
    TArray<FString> Lines;
    Page.Text.ToString().ParseIntoArrayLines(Lines, false);
    float TextWide = 0;
    for (const FString& S : Lines) TextWide = FMath::Max(TextWide, FPen::Measure(S, Line).X);
    const int32 Most = FMath::Min(Shown, FMath::Max(Page.Rows[0].Num(), Page.Rows[1].Num()));
    const bool bList = !Page.Heads[0].IsEmpty(), bCells = Page.Groups[0].Num() || Page.Groups[1].Num();
    float Tall = bList ? 46 + FMath::Max(1, Most) * 36 : 0;
    if (bCells)
    {
        Tall = 0;
        for (int32 I = 0; I < 2; ++I) Tall = FMath::Max(Tall, Page.Groups[I].Num() ? PaintGroups(nullptr, I, FPoint(0), 436) + 40 : 46.f + FMath::Clamp(Page.Rows[I].Num(), 1, Shown) * 36);
        Tall = FMath::Max(Tall, 330.f) + 30;
    }
    const float TabsTall = Page.Tabs.Num() ? 40.f : 0.f;
    const FPoint Full(bCells ? 960.f : FMath::Max(bTwo ? 820.f : 520.f, TextWide + 72), 104 + Lines.Num() * 25 + TabsTall + Tall + 34);
    // Окно выше экрана уменьшается целиком: полный рюкзак и разгрузка на невысоком экране.
    Shrink = FMath::Clamp(FMath::Min((Size.Y - 36) / Full.Y, (Size.X - 24) / Full.X), .45f, 1.f);
    Size /= Shrink;
    FPen P{Out, Shrink < 1 ? G.MakeChild(FVector2f(Size), FSlateLayoutTransform(Shrink)) : G, Layer + 1, Fade};
    const FPoint At((Size.X - Full.X) / 2, FMath::Max(24.f, (Size.Y - Full.Y) / 2 + (1 - Fade) * 14));
    P.Box(FPoint(0), Size, C->Ink, .38f);
    P.Layer = Layer + 2;
    P.Fill(Shard(At + FPoint(7, 9), Full, 22), C->Ink, .55f);
    P.Fill(Shard(At, Full, 22), C->Ink, .95f);
    P.Layer = Layer + 3;
    P.Line(Shard(At, Full, 22), C->Ink, 8, true);
    P.Line(Shard(At + FPoint(4, 4), Full - FPoint(8, 8), 19), C->Ready, 2.6f, true);
    P.Text(Page.Title.ToString().ToUpper(), At + FPoint(34, 22), Head, C->Text);
    float Y = At.Y + 68;
    for (const FString& S : Lines) { P.Text(S, FPoint(At.X + 36, Y), Line, FColor(0xD9, 0xCF, 0xB8)); Y += 25; }
    if (Page.Tabs.Num())
    {
        // Разделы — ярлычки в ряд, ширина по словам.
        float Sum = 0;
        for (const FText& T : Page.Tabs) Sum += FPen::Measure(T.ToString(), Small).X;
        const float Pad = FMath::Max(3.f, (Full.X - 64 - Sum - (Page.Tabs.Num() - 1) * 4) / (2 * Page.Tabs.Num()));
        float TX = At.X + 32;
        for (int32 I = 0; I < Page.Tabs.Num(); ++I)
        {
            const FString Word = Page.Tabs[I].ToString();
            const FPoint Q(TX, Y + 4), One(FPen::Measure(Word, Small).X + Pad * 2, 28);
            const bool bOn = I == Page.Tab;
            P.Fill(Shard(Q, One, 5), bOn ? C->Ready : FColor(0x6E, 0x66, 0x58), bOn ? 1.f : .4f);
            ++P.Layer;
            P.Text(Word, Q + FPoint(Pad, 5), Small, bOn ? C->Ink : C->Text);
            --P.Layer;
            TabSpots.Add(FBox2D(FVector2D(Q), FVector2D(Q + One)));
            TX += One.X + 4;
        }
        Y += TabsTall;
    }
    if (bList) Y += 8;
    const float Wide = (Full.X - 64 - (bTwo ? 24 : 0)) / (bTwo ? 2 : 1);
    if (bList) for (int32 I = 0; I < (bTwo ? 2 : 1); ++I)
    {
        const float X = At.X + 32 + I * (Wide + 24);
        P.Text(Page.Heads[I].ToString(), FPoint(X + 4, Y), Small, C->Ready);
        if (Page.Groups[I].Num())
        {
            const FSlateFontInfo Tiny = P.Font(TEXT("Bold"), 10, C->Ink, 1);
            FObolonPanelPen Pen{P, Line, Small, Tiny, C};
            PaintGroups(&Pen, I, FPoint(X, Y + 30), Wide);
            continue;
        }
        const auto& Rows = Page.Rows[I];
        if (Rows.IsEmpty()) P.Text(TEXT("Пусто"), FPoint(X + 14, Y + 34), Line, C->Quiet);
        // Длинный список едет вместе с выбранной строкой.
        const int32 From = I == Column ? FMath::Clamp(Row - Shown + 2, 0, FMath::Max(0, Rows.Num() - Shown)) : 0;
        for (int32 R = From; R < FMath::Min(Rows.Num(), From + Shown); ++R)
        {
            const FPoint Q(X, Y + 28 + (R - From) * 36);
            const bool bSel = I == Column && R == Row;
            if (bSel) P.Fill(Shard(Q, FPoint(Wide, 32), 6), Rows[R].bEnabled ? C->Ready : C->Quiet);
            else P.Box(Q, FPoint(Wide, 32), C->Quiet, R % 2 ? .10f : .18f);
            const FColor Paint = bSel ? C->Ink : Rows[R].bEnabled ? C->Text : C->Quiet;
            ++P.Layer;
            P.Text(Rows[R].Name.ToString(), Q + FPoint(14, 5), Line, Paint);
            const FString Side = Rows[R].Note.ToString();
            if (!Side.IsEmpty()) P.Text(Side, Q + FPoint(Wide - 14 - FPen::Measure(Side, Line).X, 5), Line, Paint);
            --P.Layer;
            Spots.Add({FBox2D(FVector2D(Q), FVector2D(Q + FPoint(Wide, 32))), I, R});
        }
    }
    // Что выбрано: в ячейке помещается только картинка.
    if (bCells && Page.Rows[Column].IsValidIndex(Row))
    {
        const FObolonPanelRow& R = Page.Rows[Column][Row];
        FString Info = R.Info.IsEmpty() ? R.Name.ToString() : R.Info.ToString();
        while (Info.Len() > 8 && FPen::Measure(Info, Line).X > Full.X - 80) Info = Info.LeftChop(5).TrimEnd() + TEXT("…");
        P.Text(Info, FPoint(At.X + 36, At.Y + Full.Y - 74), Line, C->Text);
    }
    // Клавиши, у геймпада — его кнопки.
    const auto& Set = UObolonInteractionSettings::Get();
    const bool bPad = IsPad(this);
    FString Keys;
    const bool bOther = Column == 1 && !Page.OtherVerb.IsEmpty();
    const FText &Verb = bOther ? Page.OtherVerb : Page.Verb, &AllVerb = bOther ? Page.OtherAllVerb : Page.AllVerb;
    if (bList && !Verb.IsEmpty()) Keys = FString::Printf(TEXT("[%s] %s     "), *UObolonInteractionSettings::KeyText(Set.InteractKeys, bPad).ToString(), *Verb.ToString());
    if (bList && !AllVerb.IsEmpty()) Keys += FString::Printf(TEXT("[%s] %s     "), *UObolonInteractionSettings::KeyText(Set.AlternateKeys, bPad).ToString(), *AllVerb.ToString());
    if (bList && !Page.MoveVerb.IsEmpty()) Keys += FString::Printf(TEXT("[%s] %s     "), bPad ? TEXT("RB") : TEXT("F"), *Page.MoveVerb.ToString());
    Keys += FString::Printf(TEXT("[%s] Закрыть"), *UObolonInteractionSettings::KeyText(Set.CancelKeys, bPad).ToString());
    P.Text(Keys, FPoint(At.X + 34, At.Y + Full.Y - 42), Small, FColor(0xC9, 0xBF, 0xA9));
    const FString Foot = Page.Foot.ToString();
    if (!Foot.IsEmpty()) P.Text(Foot, FPoint(At.X + Full.X - 36 - FPen::Measure(Foot, Line).X, At.Y + 30), Line, C->Ready);
    return Layer + 5;
}
