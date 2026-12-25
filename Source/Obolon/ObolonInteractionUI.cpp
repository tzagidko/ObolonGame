#include "ObolonInteractionUI.h"
#include "ObolonExplore.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
    using FPoint = FVector2f;
    /** Рисование в координатах окна: заливка, линия, текст с обводкой. */
    struct FPen
    {
        FSlateWindowElementList& Out;
        const FGeometry G;
        int32 Layer;
        float Alpha;

        FLinearColor Of(FColor C, float A = 1) const { FLinearColor L(C); L.A = A * Alpha; return L; }
        void Fill(const TArray<FPoint>& P, FColor C, float A = 1)
        {
            if (P.Num() < 3) return;
            TArray<FSlateVertex> V;
            TArray<SlateIndex> I;
            const FSlateRenderTransform& T = G.GetAccumulatedRenderTransform();
            const FColor Paint = Of(C, A).ToFColor(true);
            for (const FPoint& Q : P) V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Q, FVector2f(.5f), Paint));
            for (int32 K = 2; K < P.Num(); ++K) { I.Add(0); I.Add(K - 1); I.Add(K); }
            FSlateDrawElement::MakeCustomVerts(Out, Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox")), V, I, nullptr, 0, 0);
        }
        void Line(TArray<FPoint> P, FColor C, float Width, bool bClosed = false, float A = 1)
        {
            if (bClosed && P.Num()) { const FPoint First = P[0]; P.Add(First); }
            FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), P, ESlateDrawEffect::None, Of(C, A), true, Width);
        }
        void Box(FPoint At, FPoint Size, FColor C, float A = 1) { Fill({At, At + FPoint(Size.X, 0), At + Size, At + FPoint(0, Size.Y)}, C, A); }
        void Ring(FPoint C, float R, FColor Col, float Width) { TArray<FPoint> P; for (int32 K = 0; K <= 14; ++K) P.Add(C + FPoint(FMath::Cos(K * UE_TWO_PI / 14), FMath::Sin(K * UE_TWO_PI / 14)) * R); Line(P, Col, Width); }
        FSlateFontInfo Font(const TCHAR* Face, float Size, FColor Edge, int32 EdgeSize) const
        {
            FFontOutlineSettings O(EdgeSize, FLinearColor(Edge));
            O.OutlineColor.A = Alpha;
            return FCoreStyle::GetDefaultFontStyle(Face, Size, O);
        }
        static FPoint Measure(const FString& S, const FSlateFontInfo& F) { return FPoint(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F)); }
        void Text(const FString& S, FPoint At, const FSlateFontInfo& F, FColor C)
        {
            FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Measure(S, F) + FPoint(4, 4), FSlateLayoutTransform(At)), S, F, ESlateDrawEffect::None, Of(C));
        }
    };

    /** Рамка, вырезанная ножом: углы срезаны по-разному, верх и низ чуть не параллельны. */
    TArray<FPoint> Shard(FPoint At, FPoint Size, float Cut)
    {
        return {At + FPoint(Cut, 2), At + FPoint(Size.X - Cut * .45f, 0), At + FPoint(Size.X, Cut * .7f), At + FPoint(Size.X - 3, Size.Y - Cut), At + FPoint(Size.X - Cut * 1.2f, Size.Y), At + FPoint(Cut * .5f, Size.Y - 3), At + FPoint(0, Size.Y - Cut * 1.1f), At + FPoint(3, Cut)};
    }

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

    template<class T> T* Create(APlayerController* Owner, const TCHAR* Asset, int32 Order)
    {
        if (!Owner || !Owner->IsLocalController() || IsRunningDedicatedServer() || !FSlateApplication::IsInitialized()) return nullptr;
        UClass* Class = LoadClass<T>(nullptr, Asset, nullptr, LOAD_NoWarn | LOAD_Quiet);
        T* W = CreateWidget<T>(Owner, Class ? Class : T::StaticClass());
        if (!W) return nullptr;
        W->SetVisibility(ESlateVisibility::HitTestInvisible);
        W->AddToViewport(Order);
        return W;
    }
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

// ---------------------------------------------------------------- Окно

UObolonPanelWidget* UObolonPanelWidget::Make(APlayerController* Owner) { return Create<UObolonPanelWidget>(Owner, TEXT("/Game/Obolon/Interaction/UI/WBP_InteractionPanel.WBP_InteractionPanel_C"), 8); }

void UObolonPanelWidget::Open(const FObolonPanelPage& InPage) { bShow = true; Column = Row = 0; SetPage(InPage); if (Page.Rows[0].IsEmpty() && Page.Rows[1].Num()) Column = 1; }

void UObolonPanelWidget::SetPage(const FObolonPanelPage& InPage)
{
    Page = InPage;
    for (const auto& Side : Page.Rows) for (const FObolonPanelRow& R : Side) if (R.Icon && !Brushes.Contains(R.Icon))
    {
        FSlateBrush& Brush = Brushes.Add(R.Icon);
        Brush.SetResourceObject(R.Icon);
        Brush.ImageSize = FVector2D(30, 30);
    }
    if (Page.Rows[Column].IsEmpty() && Page.Rows[1 - Column].Num()) Column = 1 - Column;
    Row = FMath::Clamp(Row, 0, FMath::Max(0, Page.Rows[Column].Num() - 1));
}

void UObolonPanelWidget::Move(int32 DX, int32 DY)
{
    if (DX && Page.Rows[FMath::Clamp(Column + DX, 0, 1)].Num()) Column = FMath::Clamp(Column + DX, 0, 1);
    const int32 N = Page.Rows[Column].Num();
    Row = N ? ((FMath::Min(Row, N - 1) + DY) % N + N) % N : 0;
}

bool UObolonPanelWidget::Point(const FVector2D& At)
{
    for (const FSpot& S : Spots) if (S.Box.IsInside(At)) { Column = S.Column; Row = S.Row; return true; }
    return false;
}

void UObolonPanelWidget::NativeTick(const FGeometry& G, float Dt) { Super::NativeTick(G, Dt); Fade = FMath::FInterpConstantTo(Fade, bShow ? 1.f : 0.f, Dt, 8); }

int32 UObolonPanelWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, G, Cull, Out, Layer, Style, bEnabled);
    Spots.Reset();
    if (Fade <= .01f) return Layer;
    const UObolonInteractionWidget* C = GetDefault<UObolonInteractionWidget>();
    const FPoint Size = FPoint(G.GetLocalSize());
    FPen P{Out, G, Layer + 1, Fade};
    const FSlateFontInfo Head = P.Font(TEXT("Black"), 24, C->Ink, 2), Line = P.Font(TEXT("Bold"), 15, C->Ink, 0), Small = P.Font(TEXT("Bold"), 12.5f, C->Ink, 0);
    const bool bTwo = !Page.Heads[1].IsEmpty();
    const int32 Shown = 11;
    TArray<FString> Lines;
    Page.Text.ToString().ParseIntoArrayLines(Lines, false);
    float TextWide = 0;
    for (const FString& S : Lines) TextWide = FMath::Max(TextWide, FPen::Measure(S, Line).X);
    const int32 Most = FMath::Min(Shown, FMath::Max(Page.Rows[0].Num(), Page.Rows[1].Num()));
    const bool bList = !Page.Heads[0].IsEmpty();
    const FPoint Full(FMath::Max(bTwo ? 820.f : 520.f, TextWide + 72), 104 + Lines.Num() * 25 + (bList ? 46 + FMath::Max(1, Most) * 36 : 0) + 34);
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
    if (bList) Y += 8;
    const float Wide = (Full.X - 64 - (bTwo ? 24 : 0)) / (bTwo ? 2 : 1);
    if (bList) for (int32 I = 0; I < (bTwo ? 2 : 1); ++I)
    {
        const float X = At.X + 32 + I * (Wide + 24);
        P.Text(Page.Heads[I].ToString(), FPoint(X + 4, Y), Small, C->Ready);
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
            float Left = 14;
            if (const FSlateBrush* Brush = Rows[R].Icon ? Brushes.Find(Rows[R].Icon) : nullptr)
            {
                FSlateDrawElement::MakeBox(Out, P.Layer, G.ToPaintGeometry(FPoint(30, 30), FSlateLayoutTransform(Q + FPoint(8, 1))), Brush, ESlateDrawEffect::None, FLinearColor(1, 1, 1, Fade));
                Left = 44;
            }
            P.Text(Rows[R].Name.ToString(), Q + FPoint(Left, 5), Line, Paint);
            const FString Side = Rows[R].Note.ToString();
            if (!Side.IsEmpty()) P.Text(Side, Q + FPoint(Wide - 14 - FPen::Measure(Side, Line).X, 5), Line, Paint);
            --P.Layer;
            Spots.Add({FBox2D(FVector2D(Q), FVector2D(Q + FPoint(Wide, 32))), I, R});
        }
    }
    // Клавиши, у геймпада — его кнопки.
    const auto& Set = UObolonInteractionSettings::Get();
    const bool bPad = IsPad(this);
    FString Keys;
    if (bList && !Page.Verb.IsEmpty()) Keys = FString::Printf(TEXT("[%s] %s     "), *UObolonInteractionSettings::KeyText(Set.InteractKeys, bPad).ToString(), *Page.Verb.ToString());
    if (bList && !Page.AllVerb.IsEmpty()) Keys += FString::Printf(TEXT("[%s] %s     "), *UObolonInteractionSettings::KeyText(Set.AlternateKeys, bPad).ToString(), *Page.AllVerb.ToString());
    Keys += FString::Printf(TEXT("[%s] Закрыть"), *UObolonInteractionSettings::KeyText(Set.CancelKeys, bPad).ToString());
    P.Text(Keys, FPoint(At.X + 34, At.Y + Full.Y - 42), Small, FColor(0xC9, 0xBF, 0xA9));
    const FString Foot = Page.Foot.ToString();
    if (!Foot.IsEmpty()) P.Text(Foot, FPoint(At.X + Full.X - 36 - FPen::Measure(Foot, Line).X, At.Y + 30), Line, C->Ready);
    return Layer + 5;
}
