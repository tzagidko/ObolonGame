#pragma once
// Рисование окон кодом: одинаковое у подсказки, панелей и кругового меню. Только для .cpp этого модуля.
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace ObolonPen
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
    inline TArray<FPoint> Shard(FPoint At, FPoint Size, float Cut)
    {
        return {At + FPoint(Cut, 2), At + FPoint(Size.X - Cut * .45f, 0), At + FPoint(Size.X, Cut * .7f), At + FPoint(Size.X - 3, Size.Y - Cut), At + FPoint(Size.X - Cut * 1.2f, Size.Y), At + FPoint(Cut * .5f, Size.Y - 3), At + FPoint(0, Size.Y - Cut * 1.1f), At + FPoint(3, Cut)};
    }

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
