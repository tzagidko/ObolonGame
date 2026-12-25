#include "ObolonMap.h"
#include "Async/ParallelFor.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GlobalRenderResources.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonHorse.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonMountSubsystem.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"

/** Мир (метры) → экран. Направление Yaw смотрит вверх экрана. В районе X — север, в городе X — восток, Y — юг. */
struct FObolonMapView
{
    FVector2D Centre, Screen, F, R;
    float Scale = 1;

    FObolonMapView(const FVector2D& InCentre, const FVector2D& InScreen, float InScale, float Yaw)
        : Centre(InCentre), Screen(InScreen), Scale(InScale)
    {
        const float A = FMath::DegreesToRadians(Yaw);
        F = FVector2D(FMath::Cos(A), FMath::Sin(A));
        R = FVector2D(-F.Y, F.X);
    }
    FVector2D operator()(const FVector2D& W) const
    {
        const FVector2D D = W - Centre;
        return Screen + Scale * FVector2D(FVector2D::DotProduct(D, R), -FVector2D::DotProduct(D, F));
    }
    /** Обратно: точка экрана → мир. */
    FVector2D ToWorld(const FVector2D& P) const
    {
        const FVector2D D = (P - Screen) / Scale;
        return Centre + R * D.X - F * D.Y;
    }
};

namespace ObolonMapDraw
{
    using FTris = TArray<FCanvasUVTri>;

    float Cross(const FVector2D& A, const FVector2D& B) { return A.X * B.Y - A.Y * B.X; }

    TArray<FVector2D> Circle(const FVector2D& C, float R, int32 N)
    {
        TArray<FVector2D> P;
        for (int32 I = 0; I < N; ++I)
        {
            const float A = 2 * PI * I / N;
            P.Add(C + R * FVector2D(FMath::Cos(A), FMath::Sin(A)));
        }
        return P;
    }

    /** Выпуклый многоугольник веером треугольников. */
    void Fan(FTris& Out, const TArray<FVector2D>& P, const FLinearColor& C)
    {
        for (int32 I = 1; I + 1 < P.Num(); ++I)
        {
            FCanvasUVTri& T = Out.AddDefaulted_GetRef();
            T.V0_Pos = P[0];
            T.V1_Pos = P[I];
            T.V2_Pos = P[I + 1];
            T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
            T.V0_Color = T.V1_Color = T.V2_Color = C;
        }
    }

    void Ring(FTris& Out, const FVector2D& C, float R0, float R1, const FLinearColor& Colour, int32 N = 72)
    {
        for (int32 I = 0; I < N; ++I)
        {
            const float A0 = 2 * PI * I / N, A1 = 2 * PI * (I + 1) / N;
            const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
            Fan(Out, {C + D0 * R0, C + D0 * R1, C + D1 * R1, C + D1 * R0}, Colour);
        }
    }

    /** Стрелка игрока: остриё по Dir. */
    void Arrow(FTris& Out, const FVector2D& C, const FVector2D& Dir, float Size, const FLinearColor& Colour)
    {
        const FVector2D Side(-Dir.Y, Dir.X);
        const FVector2D Tip = C + Dir * Size, Notch = C - Dir * 0.35f * Size;
        const FVector2D Left = C - Dir * 0.75f * Size + Side * 0.7f * Size, Right = C - Dir * 0.75f * Size - Side * 0.7f * Size;
        Fan(Out, {Tip, Left, Notch}, Colour);
        Fan(Out, {Tip, Notch, Right}, Colour);
    }

    void Diamond(FTris& Out, const FVector2D& C, float Size, const FLinearColor& Colour)
    {
        Fan(Out, {C + FVector2D(0, -Size), C + FVector2D(Size, 0), C + FVector2D(0, Size), C + FVector2D(-Size, 0)}, Colour);
    }

    void Peak(FTris& Out, const FVector2D& C, float Size, const FLinearColor& Colour)
    {
        Fan(Out, {C + FVector2D(0, -Size), C + FVector2D(0.87f * Size, 0.5f * Size), C + FVector2D(-0.87f * Size, 0.5f * Size)}, Colour);
    }

    /** Машина: прямоугольник вдоль её курса, нос скошен. Size — половина длины. */
    void CarIcon(FTris& Out, const FVector2D& C, const FVector2D& Dir, float Size, const FLinearColor& Colour)
    {
        const FVector2D L = Dir * Size, W = FVector2D(-Dir.Y, Dir.X) * 0.52f * Size;
        Fan(Out, {C + L * 0.72f + W, C + L, C + L * 0.72f - W, C - L - W, C - L + W}, Colour);
    }

    /** Самокат: два колеса, платформа и руль, вид сбоку. */
    void ScooterIcon(FTris& Out, const FVector2D& C, float Size, const FLinearColor& Colour, float Grow = 0)
    {
        auto Line = [&](FVector2D A, FVector2D B, float Width)
        {
            const FVector2D D = (B - A).GetSafeNormal(), W = FVector2D(-D.Y, D.X) * (Width * Size + Grow), E = D * Grow;
            A = C + A * Size - E;
            B = C + B * Size + E;
            Fan(Out, {A + W, B + W, B - W, A - W}, Colour);
        };
        Fan(Out, Circle(C + FVector2D(-.75f, .6f) * Size, .3f * Size + Grow, 14), Colour);
        Fan(Out, Circle(C + FVector2D(.8f, .6f) * Size, .3f * Size + Grow, 14), Colour);
        Line({-.75f, .45f}, {.6f, .45f}, .11f);
        Line({.75f, .5f}, {.45f, -.8f}, .1f);
        Line({.15f, -.8f}, {.65f, -.8f}, .1f);
    }
    /** Лошадь: подкова концами вниз. */
    void HorseIcon(FTris& Out, const FVector2D& C, float Size, const FLinearColor& Colour, float Grow = 0)
    {
        const float In = .5f * Size - Grow, Far = .95f * Size + Grow;
        auto At = [&](int32 K, float R) { const float A = FMath::DegreesToRadians(130.f + K * 28.f); return C + FVector2D(FMath::Cos(A) * R * .9f, FMath::Sin(A) * R); };
        for (int32 K = 0; K < 10; ++K) Fan(Out, {At(K, In), At(K, Far), At(K + 1, Far), At(K + 1, In)}, Colour);
    }
    /** Подпись по центру с тёмным контуром, как остальной текст интерфейса. */
    void Label(AHUD* HUD, const FString& Text, const FVector2D& At, const FLinearColor& Colour, float Scale, float S, bool bCentre = true)
    {
        UFont* Font = GEngine->GetLargeFont();
        float W = 0, H = 0;
        HUD->GetTextSize(Text, W, H, Font, Scale * S);
        const float X = bCentre ? At.X - W / 2 : At.X, Y = At.Y - H / 2, E = FMath::Max(1.f, 1.3f * S);
        for (const FVector2D& O : {FVector2D(-E, -E), FVector2D(E, -E), FVector2D(-E, E), FVector2D(E, E)})
            HUD->DrawText(Text, FLinearColor(0, 0, 0, 0.75f * Colour.A), X + O.X, Y + O.Y, Font, Scale * S);
        HUD->DrawText(Text, Colour, X, Y, Font, Scale * S);
    }

    void Flush(UCanvas* Canvas, const FTris& Tris, const FTexture* Texture = nullptr)
    {
        if (Tris.Num() == 0) return;
        FCanvasTriangleItem Item(Tris, Texture ? Texture : GWhiteTexture);
        Item.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }

    const FLinearColor SiteRed(0.85f, 0.04f, 0.03f, 0.95f);
    const FLinearColor Orange(1.0f, 0.55f, 0.02f);
    const FLinearColor Dark(0.01f, 0.01f, 0.012f, 0.9f);
    const FLinearColor RouteYellow(1.0f, 0.78f, 0.04f);
    const FLinearColor CarBlue(0.1f, 0.4f, 1.0f);
    const FLinearColor EdgeRed(0.95f, 0.1f, 0.05f, 0.9f);
    const FLinearColor ScooterGreen(0.2f, 0.9f, 0.45f);
    const FLinearColor HorseSand(0.95f, 0.62f, 0.3f);

    void MountIcon(FTris& Out, const FVector2D& C, float Size, bool bHorse, float S)
    {
        const FLinearColor Tone = bHorse ? HorseSand : ScooterGreen;
        if (bHorse) { HorseIcon(Out, C, Size, Dark, 2.2f * S); HorseIcon(Out, C, Size, Tone); }
        else { ScooterIcon(Out, C, Size, Dark, 2.f * S); ScooterIcon(Out, C, Size, Tone); }
    }

    /** Вид транспорта по записи реестра: актора может не быть. */
    bool IsHorse(const UObolonWorldRegistrySubsystem& Registry, FName Id)
    {
        const FObolonCellObject* Record = Registry.FindObject(Id);
        UClass* Class = Record ? Record->ActorClass.Get() : nullptr;
        const IObolonMountable* M = Class ? Cast<IObolonMountable>(Class->GetDefaultObject()) : nullptr;
        return M && M->GetKind() == EObolonMountKind::Horse;
    }
}
using namespace ObolonMapDraw;

/** Выпуклое окно на экране: круг (многоугольником) или прямоугольник. */
struct FObolonMapClip
{
    TArray<FVector2D> P;
    FVector2D Mid;
    float Inner = 0, Outer = 0;

    static FObolonMapClip Round(const FVector2D& C, float Radius)
    {
        FObolonMapClip Clip;
        const int32 N = 72;
        Clip.P = Circle(C, Radius, N);
        Clip.Mid = C;
        Clip.Inner = Radius * FMath::Cos(PI / N);
        Clip.Outer = Radius;
        return Clip;
    }
    static FObolonMapClip Rect(const FVector2D& Min, const FVector2D& Max)
    {
        FObolonMapClip Clip;
        Clip.P = {Min, FVector2D(Max.X, Min.Y), Max, FVector2D(Min.X, Max.Y)};
        Clip.Mid = (Min + Max) / 2;
        Clip.Inner = FMath::Min(Max.X - Min.X, Max.Y - Min.Y) / 2;
        Clip.Outer = (Max - Min).Size() / 2;
        return Clip;
    }
    /** Обрезает выпуклый многоугольник по окну (Сазерленд — Ходжмен). false — ничего не осталось. */
    bool Cut(TArray<FVector2D>& Poly) const
    {
        if (Poly.Num() < 3) return false;
        FVector2D C = FVector2D::ZeroVector;
        for (const FVector2D& Q : Poly) C += Q;
        C /= Poly.Num();
        float Radius = 0;
        for (const FVector2D& Q : Poly) Radius = FMath::Max(Radius, FVector2D::Distance(Q, C));
        const float D = FVector2D::Distance(C, Mid);
        if (D - Radius > Outer) return false;
        if (D + Radius <= Inner) return true;
        TArray<FVector2D> Out;
        for (int32 I = 0; I < P.Num() && Poly.Num() >= 3; ++I)
        {
            const FVector2D A = P[I], E = P[(I + 1) % P.Num()] - A;
            const float Side = Cross(E, Mid - A) >= 0 ? 1.f : -1.f;
            Out.Reset();
            for (int32 J = 0; J < Poly.Num(); ++J)
            {
                const FVector2D& Prev = Poly[(J + Poly.Num() - 1) % Poly.Num()];
                const FVector2D& Cur = Poly[J];
                const float DP = Side * Cross(E, Prev - A), DC = Side * Cross(E, Cur - A);
                if ((DP >= 0) != (DC >= 0)) Out.Add(Prev + (Cur - Prev) * (DP / (DP - DC)));
                if (DC >= 0) Out.Add(Cur);
            }
            Swap(Poly, Out);
        }
        return Poly.Num() >= 3;
    }
    void Fill(FTris& Out, TArray<FVector2D> Poly, const FLinearColor& C) const
    {
        if (Cut(Poly)) Fan(Out, Poly, C);
    }
    bool Inside(const FVector2D& Q, float Margin) const { return FVector2D::Distance(Q, Mid) < Inner - Margin; }
    /** Точка за краем круга прижимается к краю в свою сторону. */
    FVector2D Pin(const FVector2D& Q, float Margin) const
    {
        return Inside(Q, Margin) ? Q : Mid + (Q - Mid).GetSafeNormal() * (Inner - Margin);
    }
};

namespace ObolonMapDraw
{
    /** Пунктирная окружность места боя. */
    void Dashes(FTris& Out, const FObolonMapView& View, const FObolonMapClip& Clip, const FVector2D& Centre, float Radius, float Width, const FLinearColor& Colour)
    {
        const FVector2D C = View(Centre);
        const float R = Radius * View.Scale;
        const int32 N = 48;
        for (int32 I = 0; I < N; I += 2)
        {
            const float A0 = 2 * PI * I / N, A1 = 2 * PI * (I + 1) / N;
            const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
            Clip.Fill(Out, {C + D0 * (R - Width), C + D0 * (R + Width), C + D1 * (R + Width), C + D1 * (R - Width)}, Colour);
        }
    }

    /** Отрезок шириной 2·Width пикселей, обрезанный окном. */
    void Segment(FTris& Out, const FObolonMapClip& Clip, const FVector2D& A, const FVector2D& B, float Width, const FLinearColor& Colour)
    {
        const FVector2D N = FVector2D(A.Y - B.Y, B.X - A.X).GetSafeNormal() * Width;
        if (!N.IsZero()) Clip.Fill(Out, {A + N, B + N, B - N, A - N}, Colour);
    }

    void Outline(const FObolonMap::FShape& Sh, float Grow, const FObolonMapView& View, TArray<FVector2D>& Out)
    {
        Out.Reset();
        if (Sh.Kind == 0)
        {
            const float A = FMath::DegreesToRadians(Sh.Yaw);
            const FVector2D U(FMath::Cos(A), FMath::Sin(A)), V(-U.Y, U.X);
            const float HX = Sh.Size.X / 2 + Grow, HY = Sh.Size.Y / 2 + Grow;
            for (const FVector2D& K : {FVector2D(-1, -1), FVector2D(1, -1), FVector2D(1, 1), FVector2D(-1, 1)})
                Out.Add(View(Sh.C + U * (K.X * HX) + V * (K.Y * HY)));
            return;
        }
        const float R = Sh.Size.X / 2 + Grow;
        const int32 N = R * View.Scale > 12 ? 24 : 10;
        for (int32 I = 0; I < N; ++I)
        {
            const float A = 2 * PI * I / N;
            Out.Add(View(Sh.C + R * FVector2D(FMath::Cos(A), FMath::Sin(A))));
        }
    }
}

FObolonMap::~FObolonMap() = default;

TSharedPtr<FObolonMap> FObolonMap::Load(const UWorld* World)
{
    if (!World) return nullptr;
    if (World->GetMapName().Contains(TEXT("Obolon_District"))) return LoadDistrict(World);
    const AObolonCity* City = AObolonCity::Get(World);
    return City && City->IsLoaded() ? LoadCity(City) : nullptr;
}

TSharedPtr<FObolonMap> FObolonMap::LoadDistrict(const UWorld* World)
{
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("District/District.json")))) return nullptr;
    TSharedPtr<FJsonObject> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()) return nullptr;
    const TSharedPtr<FJsonObject>* Map = nullptr;
    if (!Root->TryGetObjectField(TEXT("map"), Map)) return nullptr;

    auto Num = [](const TArray<TSharedPtr<FJsonValue>>& A, int32 I) { return A.IsValidIndex(I) ? float(A[I]->AsNumber()) : 0.f; };
    auto Colour = [&Num](const TArray<TSharedPtr<FJsonValue>>& A) { return FLinearColor(Num(A, 0), Num(A, 1), Num(A, 2)); };
    TSharedPtr<FObolonMap> M = MakeShared<FObolonMap>();
    M->Title = TEXT("Оболонь — район");
    for (const TSharedPtr<FJsonValue>& V : (*Map)->GetArrayField(TEXT("shapes")))
    {
        const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
        if (A.Num() < 10) continue;
        FShape& S = M->Shapes.AddDefaulted_GetRef();
        S.Kind = uint8(Num(A, 0));
        S.C = FVector2D(Num(A, 1), Num(A, 2));
        S.Size = FVector2D(Num(A, 3), Num(A, 4));
        S.Yaw = Num(A, 5);
        S.Top = Num(A, 6);
        S.Colour = FLinearColor(Num(A, 7), Num(A, 8), Num(A, 9));
    }
    const TArray<TSharedPtr<FJsonValue>>* Ground = nullptr;
    if ((*Map)->TryGetArrayField(TEXT("ground"), Ground)) M->Ground = Colour(*Ground);

    const TSharedPtr<FJsonObject>* Zones = nullptr;
    if (Root->TryGetObjectField(TEXT("zones"), Zones))
        for (const auto& Pair : (*Zones)->Values)
        {
            const TSharedPtr<FJsonObject> Z = Pair.Value->AsObject();
            const TArray<TSharedPtr<FJsonValue>>& R = Z->GetArrayField(TEXT("rect"));
            // Подпись зоны на поле за кольцевой дорогой, как на бумажном плане.
            M->Zones.Add({Z->GetStringField(TEXT("name")), FVector2D(Num(R, 0) + Num(R, 1) > 0 ? 257.f : -262.f, (Num(R, 2) + Num(R, 3)) / 2), 0,
                          Colour(Z->GetArrayField(TEXT("color")))});
        }
    const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
    if (Root->TryGetArrayField(TEXT("sites"), List))
        for (const TSharedPtr<FJsonValue>& V : *List)
        {
            const TSharedPtr<FJsonObject> O = V->AsObject();
            if (O->GetArrayField(TEXT("approaches")).Num() == 0) continue;   // площадь у башни — не место боя
            const TArray<TSharedPtr<FJsonValue>>& C = O->GetArrayField(TEXT("c"));
            M->Sites.Add({O->GetStringField(TEXT("name")), FVector2D(Num(C, 0), Num(C, 1)), float(O->GetNumberField(TEXT("r"))), SiteRed});
        }
    if (Root->TryGetArrayField(TEXT("landmarks"), List))
        for (const TSharedPtr<FJsonValue>& V : *List)
        {
            const TSharedPtr<FJsonObject> O = V->AsObject();
            const TArray<TSharedPtr<FJsonValue>>& P = O->GetArrayField(TEXT("p"));
            const FString Name = O->GetStringField(TEXT("name"));
            if (Name == TEXT("Башня")) { M->Tower = FVector2D(Num(P, 0), Num(P, 1)); M->bTower = true; }
            else M->Landmarks.Add({Name, FVector2D(Num(P, 0), Num(P, 1)), 0, FLinearColor::White});
        }
    return M->Shapes.Num() > 0 ? M : nullptr;
}

TSharedPtr<FObolonMap> FObolonMap::LoadCity(const AObolonCity* City)
{
    const TArray<FVector2D>& Edge = City->GetBoundary();
    if (Edge.Num() < 3) return nullptr;
    FBox2D Box(ForceInit);
    for (const FVector2D& P : Edge) Box += P;
    FVector2D Corner;
    double Pitch = 1;
    int32 Side = 0;
    AObolonCity::GetGrid(Corner, Pitch, Side);

    // Окно сетки: граница и 30 м вокруг. Стороны кратны 32, чтобы уменьшенные копии ложались ровно.
    auto Span = [&](double Lo, double Hi, double Origin, int32& First, int32& Count)
    {
        First = FMath::Max(0, int32(FMath::FloorToInt((Lo - 30 - Origin) / Pitch)));
        const int32 Last = int32(FMath::CeilToInt((Hi + 30 - Origin) / Pitch));
        Count = FMath::Min(Side, FMath::DivideAndRoundUp(Last - First, 32) * 32);
        First = FMath::Clamp(First, 0, Side - Count);
    };
    int32 I0 = 0, J0 = 0, W = 0, H = 0;
    Span(Box.Min.X, Box.Max.X, Corner.X, I0, W);
    Span(Box.Min.Y, Box.Max.Y, Corner.Y, J0, H);
    if (W < 64 || H < 64) return nullptr;

    TArray<uint16> Cell;
    Cell.SetNumUninitialized(W * H);
    ParallelFor(H, [&](int32 J)
    {
        for (int32 I = 0; I < W; ++I)
            Cell[J * W + I] = City->ReadGrid(Corner + FVector2D((I0 + I + 0.5) * Pitch, (J0 + J + 0.5) * Pitch));
    });

    // Флаги ячейки — как в Tools/height.py: дорога, стена дома, вода, за границей. Младшие 12 бит — высота в сантиметрах.
    enum : uint16 { Road = 0x1000, Wall = 0x2000, Wet = 0x4000, Out = 0x8000 };
    auto At = [&](int32 I, int32 J) { return Cell[FMath::Clamp(J, 0, H - 1) * W + FMath::Clamp(I, 0, W - 1)]; };
    const FVector3f Paper(178, 172, 136), Asphalt(230, 226, 214), Curb(184, 180, 170), House(112, 104, 97), HouseEdge(40, 37, 34),
                    Water(96, 142, 176), Shore(58, 94, 126);
    TArray<FColor> Px;
    Px.SetNumUninitialized(W * H);
    ParallelFor(H, [&](int32 J)
    {
        for (int32 I = 0; I < W; ++I)
        {
            const uint16 V = At(I, J);
            const uint16 Near[4] = {At(I - 1, J), At(I + 1, J), At(I, J - 1), At(I, J + 1)};
            uint16 All = 0xFFFF;
            for (uint16 N : Near) All &= N;
            FVector3f C;
            if (V & Wall) C = (All & Wall) ? House : HouseEdge;
            else if (V & Wet) C = (All & Wet) ? Water : Shore;
            else
            {
                C = (V & Road) ? ((All & Road) ? Asphalt : Curb) : Paper;
                // Рельеф: склоны к северо-западу светлее, к юго-востоку темнее. Видны набережные, насыпи и мосты.
                const float GX = float(int32(Near[1] & 4095) - int32(Near[0] & 4095)) / float(200 * Pitch);
                const float GY = float(int32(Near[3] & 4095) - int32(Near[2] & 4095)) / float(200 * Pitch);
                C *= FMath::Clamp(1 + 0.9f * (GX + GY), 0.7f, 1.25f);
            }
            if (V & Out)
            {
                const float L = 0.3f * C.X + 0.59f * C.Y + 0.11f * C.Z;
                C = FMath::Lerp(C, FVector3f(L, L, L), 0.6f) * 0.5f;
            }
            Px[J * W + I] = FColor(uint8(FMath::Clamp(C.X, 0.f, 255.f)), uint8(FMath::Clamp(C.Y, 0.f, 255.f)), uint8(FMath::Clamp(C.Z, 0.f, 255.f)), 255);
        }
    });
    int64 Inside = 0, Roads = 0, Houses = 0, Wets = 0;
    for (const uint16 V : Cell)
    {
        if (V & Out) continue;
        ++Inside;
        Roads += (V & Road) ? 1 : 0;
        Houses += (V & Wall) ? 1 : 0;
        Wets += (V & Wet) ? 1 : 0;
    }

    UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
    if (!T) return nullptr;
    T->Filter = TF_Trilinear;
    T->AddressX = T->AddressY = TA_Clamp;
    T->SRGB = true;
    T->NeverStream = true;
    FTexturePlatformData* Data = T->GetPlatformData();
    auto Store = [](FTexture2DMipMap& Mip, const TArray<FColor>& From)
    {
        const int64 Bytes = int64(From.Num()) * sizeof(FColor);
        Mip.BulkData.Lock(LOCK_READ_WRITE);
        FMemory::Memcpy(Mip.BulkData.Realloc(Bytes), From.GetData(), Bytes);
        Mip.BulkData.Unlock();
    };
    Store(Data->Mips[0], Px);
    // Уменьшенные копии: верхом и на большой карте дороги не рвутся и не рябят.
    int32 MW = W, MH = H;
    while (Data->Mips.Num() < 6 && MW % 2 == 0 && MH % 2 == 0)
    {
        const int32 NW = MW / 2, NH = MH / 2;
        TArray<FColor> Next;
        Next.SetNumUninitialized(NW * NH);
        ParallelFor(NH, [&](int32 J)
        {
            for (int32 I = 0; I < NW; ++I)
            {
                const FColor& A = Px[(2 * J) * MW + 2 * I];
                const FColor& B = Px[(2 * J) * MW + 2 * I + 1];
                const FColor& C = Px[(2 * J + 1) * MW + 2 * I];
                const FColor& D = Px[(2 * J + 1) * MW + 2 * I + 1];
                Next[J * NW + I] = FColor(uint8((A.R + B.R + C.R + D.R + 2) / 4), uint8((A.G + B.G + C.G + D.G + 2) / 4), uint8((A.B + B.B + C.B + D.B + 2) / 4), 255);
            }
        });
        FTexture2DMipMap* Mip = new FTexture2DMipMap(NW, NH, 1);
        Data->Mips.Add(Mip);
        Store(*Mip, Next);
        Px = MoveTemp(Next);
        MW = NW;
        MH = NH;
    }
    T->UpdateResource();

    TSharedPtr<FObolonMap> M = MakeShared<FObolonMap>();
    M->Picture.Reset(T);
    M->PicMin = Corner + FVector2D(I0, J0) * Pitch;
    M->PicSize = FVector2D(W, H) * Pitch;
    M->PicPixels = FIntPoint(W, H);
    M->PicPitch = Pitch;
    M->PicLevels = Data->Mips.Num();
    M->Shares = Inside > 0 ? FVector(double(Roads), double(Houses), double(Wets)) / double(Inside) : FVector::ZeroVector;
    M->Ground = FLinearColor(FColor(52, 50, 44));
    M->Title = TEXT("Оболонь — город");
    M->North = FVector2D(0, -1);
    M->BigYaw = -90;
    M->BigCentre = Box.GetCenter();
    M->BigSpan = FMath::Max(Box.GetSize().X, Box.GetSize().Y) + 60;
    M->ScaleBar = 200;
    M->MiniReach = 90;
    return M;
}

int32 FObolonMap::Num() const
{
    return Picture ? PicPixels.X * PicPixels.Y : Shapes.Num();
}

FString FObolonMap::Describe() const
{
    if (!Picture) return FString::Printf(TEXT("контуров %d"), Shapes.Num());
    return FString::Printf(TEXT("картинка %d×%d по %.2f м, уровней %d, дороги %.0f%%, дома %.0f%%, вода %.0f%%"),
        PicPixels.X, PicPixels.Y, PicPitch, PicLevels, Shares.X * 100, Shares.Y * 100, Shares.Z * 100);
}

void FObolonMap::Fill(TArray<FCanvasUVTri>& Out, const FObolonMapView& View, const FObolonMapClip& Clip, float S) const
{
    TArray<FVector2D> P;
    const float Reach = Clip.Outer / View.Scale, Grow = 1.2f * S / View.Scale;
    for (const FShape& Sh : Shapes)
    {
        if (FVector2D::Distance(Sh.C, View.Centre) - Sh.Size.Size() / 2 > Reach) continue;
        FLinearColor C = Sh.Colour;
        // Здания и всё высокое — с тёмной обводкой, чтобы крыши не сливались с двором.
        if (Sh.Kind == 0 && Sh.Top > 2.5f && FMath::Min(Sh.Size.X, Sh.Size.Y) > 2.f)
        {
            Outline(Sh, Grow, View, P);
            if (Clip.Cut(P)) Fan(Out, P, Dark);
            C *= 0.6f;
        }
        C.A = Sh.Kind == 2 ? 0.6f : 1.f;
        Outline(Sh, 0, View, P);
        if (Clip.Cut(P)) Fan(Out, P, C);
    }
}

void FObolonMap::Paint(TArray<FCanvasUVTri>& Out, const FObolonMapView& View, const FObolonMapClip& Clip) const
{
    auto Uv = [&](const FVector2D& Q) { return (View.ToWorld(Q) - PicMin) / PicSize; };
    const TArray<FVector2D>& P = Clip.P;
    for (int32 I = 1; I + 1 < P.Num(); ++I)
    {
        FCanvasUVTri& T = Out.AddDefaulted_GetRef();
        T.V0_Pos = P[0];
        T.V1_Pos = P[I];
        T.V2_Pos = P[I + 1];
        T.V0_UV = Uv(P[0]);
        T.V1_UV = Uv(P[I]);
        T.V2_UV = Uv(P[I + 1]);
        T.V0_Color = T.V1_Color = T.V2_Color = FLinearColor::White;
    }
}

void FObolonMap::CityMarks(const AHUD* HUD, TArray<FCanvasUVTri>& Lines, TArray<FCanvasUVTri>& Top, const FObolonMapView& View, const FObolonMapClip& Clip, float S, bool bBig) const
{
    const AObolonCity* City = AObolonCity::Get(HUD);
    if (!City) return;
    // Граница: дальше город не пускает.
    const TArray<FVector2D>& Edge = City->GetBoundary();
    for (int32 I = 0, J = Edge.Num() - 1; I < Edge.Num(); J = I++)
        Segment(Lines, Clip, View(Edge[J]), View(Edge[I]), (bBig ? 1.4f : 1.2f) * S, EdgeRed);

    if (bBig)
    {
        // Места 1–9 (цифры на цифровой клавиатуре): белые кольца.
        const TArray<FVector2D>& Places = City->GetPlaces();
        for (int32 I = 0; I < FMath::Min(Places.Num(), 9); ++I)
        {
            Ring(Top, View(Places[I]), 6 * S, 10 * S, Dark, 24);
            Ring(Top, View(Places[I]), 7 * S, 9 * S, FLinearColor::White, 24);
        }
    }
    // Точки маршрута: пройденные серые, следующая крупнее. На миникарте только следующая, за краем — прижата к краю.
    const TArray<FVector2D>& Stops = City->GetStops();
    const int32 Next = City->GetNextStop();
    for (int32 K = 1; K < Stops.Num(); ++K)
    {
        if (!bBig && K != Next) continue;
        const float Size = (K == Next ? 7.5f : 5.5f) * S;
        // Прижатый значок держится внутри круга, чтобы его не закрывала буква севера на ободе.
        const FVector2D Q = bBig ? View(Stops[K]) : Clip.Pin(View(Stops[K]), Size + 14 * S);
        Fan(Top, Circle(Q, Size + 2.5f * S, 20), Dark);
        Fan(Top, Circle(Q, Size, 20), K < Next ? FLinearColor(0.5f, 0.5f, 0.5f) : RouteYellow);
    }
    // Машина, пока игрок не в ней.
    const AObolonPawn* Car = City->GetCar();
    if (Car && Car != HUD->GetOwningPawn())
    {
        const float A = FMath::DegreesToRadians(Car->GetYaw());
        const FVector2D From = View(Car->GetXY());
        const FVector2D Dir = (View(Car->GetXY() + FVector2D(FMath::Cos(A), FMath::Sin(A))) - From).GetSafeNormal();
        const FVector2D Q = bBig ? From : Clip.Pin(From, 22 * S);
        CarIcon(Top, Q, Dir, 10.5f * S, Dark);
        CarIcon(Top, Q, Dir, 8 * S, CarBlue);
    }
    // Самокаты и лошади: и те, что рядом, и оставленные в выгруженной ячейке — место помнит реестр. На миникарте только близкие.
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(HUD);
    const AObolonCharacter* Who = Cast<AObolonCharacter>(HUD->GetOwningPawn());
    const AActor* Mine = Who ? Who->Mount->GetMount() : nullptr;
    if (Registry) for (const FName Id : Registry->GetObjects(UObolonMountSubsystem::Category))
    {
        FTransform At;
        if (!Registry->GetObjectPlace(Id, At) || (Mine && Registry->GetCellObjectActor(Id) == Mine)) continue;
        const FVector2D Q = View(FVector2D(At.GetLocation()) / 100);
        if (bBig || Clip.Inside(Q, 12 * S)) MountIcon(Top, Q, 10 * S, IsHorse(*Registry, Id), S);
    }
}

void FObolonMap::CityLabels(AHUD* HUD, const FObolonMapView& View, const FVector2D& Min, const FVector2D& Max, float S) const
{
    const AObolonCity* City = AObolonCity::Get(HUD);
    if (!City) return;
    // Места слева от кольца, номера точек маршрута справа от кружка: они часто стоят рядом.
    // Названия в порядке Content/Obolon/Runtime/Places.txt, как в README (строка «Телепорт»).
    static const TCHAR* Names[] = {TEXT("Оболонь"), TEXT("Мінська"), TEXT("Героїв Дніпра"), TEXT("DREAM yellow"), TEXT("berry"),
                                   TEXT("набережная"), TEXT("парк"), TEXT("Богатырская"), TEXT("Бандеры")};
    const TArray<FVector2D>& Places = City->GetPlaces();
    for (int32 I = 0; I < FMath::Min(Places.Num(), 9); ++I)
    {
        const FString Text = FString::Printf(TEXT("%d %s"), I + 1, Names[I]);
        float TW = 0, TH = 0;
        HUD->GetTextSize(Text, TW, TH, GEngine->GetLargeFont(), 0.85f * S);
        Label(HUD, Text, View(Places[I]) + FVector2D(-14 * S - TW, 0), FLinearColor::White, 0.85f, S, false);
    }
    const TArray<FVector2D>& Stops = City->GetStops();
    for (int32 K = 1; K < Stops.Num(); ++K)
        Label(HUD, FString::FromInt(K), View(Stops[K]) + FVector2D(13 * S, 0), K < City->GetNextStop() ? FLinearColor(0.75f, 0.75f, 0.75f) : RouteYellow, 0.85f, S, false);
    const AObolonPawn* Car = City->GetCar();
    if (Car && Car != HUD->GetOwningPawn()) Label(HUD, TEXT("машина"), View(Car->GetXY()) + FVector2D(0, 20 * S), FLinearColor(0.6f, 0.8f, 1.f), 0.8f, S);
}

void FObolonMap::DrawMini(AHUD* HUD, UCanvas* Canvas, const FVector& Where, float Yaw, float Facing, float S, float Reach) const
{
    const float R = 125 * S;
    const FVector2D Mid(Canvas->SizeX - 48 * S - R, 40 * S + R);
    const FObolonMapView View(FVector2D(Where) / 100, Mid, R / FMath::Max(Reach, 10.f), Yaw);
    const FObolonMapClip Clip = FObolonMapClip::Round(Mid, R);

    FTris Back, Pic, Lines, Top;
    Fan(Back, Circle(Mid, R + 6 * S, 72), FLinearColor(0, 0, 0, 0.45f));
    Fan(Back, Clip.P, Ground);
    if (Picture) Paint(Pic, View, Clip);
    else Fill(Lines, View, Clip, S);
    for (const FMark& Site : Sites) Dashes(Lines, View, Clip, Site.P, Site.R, 1.4f * S, Site.Colour);
    if (Picture) CityMarks(HUD, Lines, Top, View, Clip, S, false);

    // Оружие на земле: то, что ещё лежит.
    for (TActorIterator<AObolonPickup> It(HUD->GetWorld()); It; ++It)
    {
        if (It->IsHidden()) continue;
        const FVector2D Q = View(FVector2D(It->GetActorLocation()) / 100);
        if (Clip.Inside(Q, 6 * S)) { Diamond(Top, Q, 6 * S, Dark); Diamond(Top, Q, 4.2f * S, Orange); }
    }
    for (const FMark& L : Landmarks)
    {
        const FVector2D Q = View(L.P);
        if (Clip.Inside(Q, 6 * S)) { Peak(Top, Q, 7.5f * S, L.Colour); Peak(Top, Q, 4.8f * S, Dark); }
    }
    // Башня видна всегда: если она дальше края, значок прижат к краю в её сторону.
    if (bTower)
    {
        const FVector2D T = Clip.Pin(View(Tower), 10 * S);
        Peak(Top, T, 10 * S, Dark);
        Peak(Top, T, 7 * S, FLinearColor(0.12f, 0.72f, 0.42f));
    }
    const float A = FMath::DegreesToRadians(Facing);
    const FVector2D Ahead = (View(View.Centre + FVector2D(FMath::Cos(A), FMath::Sin(A))) - Mid).GetSafeNormal();
    Arrow(Top, Mid, Ahead, 11 * S, Dark);
    Arrow(Top, Mid, Ahead, 8 * S, FLinearColor::White);
    Ring(Top, Mid, R, R + 3 * S, FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
    // Север на ободе.
    const FVector2D NorthDir = (View(View.Centre + North) - Mid).GetSafeNormal();
    const FVector2D NP = Mid + NorthDir * (R + 1.5f * S);
    Fan(Top, Circle(NP, 12 * S, 20), FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
    Flush(Canvas, Back);
    Flush(Canvas, Pic, Picture ? Picture->GetResource() : nullptr);
    Flush(Canvas, Lines);
    Flush(Canvas, Top);
    Label(HUD, TEXT("С"), NP, FLinearColor::White, 0.9f, S);
    Label(HUD, TEXT("M — карта"), Mid + FVector2D(0, R + 26 * S), FLinearColor(1, 1, 1, 0.85f), 0.95f, S);
}

void FObolonMap::DrawBig(AHUD* HUD, UCanvas* Canvas, const FVector& Where, float Yaw, float S) const
{
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    HUD->DrawRect(FLinearColor(0, 0, 0, 0.6f), 0, 0, W, H);
    const float Side = FMath::Min(H * 0.86f, W * 0.9f);
    const FVector2D Mid(W / 2, H / 2 + 12 * S), Min = Mid - Side / 2, Max = Mid + Side / 2;
    const FObolonMapView View(BigCentre, Mid, Side / BigSpan, BigYaw);
    const FObolonMapClip Clip = FObolonMapClip::Rect(Min, Max);

    FTris Back, Pic, Lines, Top;
    Fan(Back, {Min - 5 * S, FVector2D(Max.X + 5 * S, Min.Y - 5 * S), Max + 5 * S, FVector2D(Min.X - 5 * S, Max.Y + 5 * S)}, FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
    Fan(Back, Clip.P, Ground);
    if (Picture) Paint(Pic, View, Clip);
    else Fill(Lines, View, Clip, S);
    for (const FMark& Site : Sites) Dashes(Lines, View, Clip, Site.P, Site.R, 1.6f * S, Site.Colour);
    if (Picture) CityMarks(HUD, Lines, Top, View, Clip, S, true);
    // В городе дробовики лежат у мест 1–9: на большой карте их значки только закрывали бы номера.
    for (TActorIterator<AObolonPickup> It(HUD->GetWorld()); It && !Picture; ++It)
    {
        if (It->IsHidden()) continue;
        const FVector2D Q = View(FVector2D(It->GetActorLocation()) / 100);
        Diamond(Top, Q, 7 * S, Dark);
        Diamond(Top, Q, 5 * S, Orange);
    }
    for (const FMark& L : Landmarks) { Peak(Top, View(L.P), 9 * S, L.Colour); Peak(Top, View(L.P), 6 * S, Dark); }
    if (bTower)
    {
        Peak(Top, View(Tower), 12 * S, Dark);
        Peak(Top, View(Tower), 8.5f * S, FLinearColor(0.12f, 0.72f, 0.42f));
    }
    // Игрок: стрелка смотрит туда же, куда он.
    const FVector2D Me = View(FVector2D(Where) / 100);
    const float A = FMath::DegreesToRadians(Yaw);
    const FVector2D Dir = (View(FVector2D(Where) / 100 + FVector2D(FMath::Cos(A), FMath::Sin(A))) - Me).GetSafeNormal();
    Fan(Top, Circle(Me, 15 * S, 24), FLinearColor(1, 1, 1, 0.25f));
    Arrow(Top, Me, Dir, 13 * S, Dark);
    Arrow(Top, Me, Dir, 10 * S, FLinearColor::White);
    // Масштаб в левом нижнем углу.
    const float Bar = ScaleBar * View.Scale;
    const FVector2D B0 = FVector2D(Min.X + 20 * S, Max.Y - 22 * S);
    Fan(Top, {B0 - FVector2D(2, 2) * S, B0 + FVector2D(Bar + 2 * S, -2 * S), B0 + FVector2D(Bar + 2 * S, 7 * S), B0 + FVector2D(-2 * S, 7 * S)}, Dark);
    Fan(Top, {B0, B0 + FVector2D(Bar, 0), B0 + FVector2D(Bar, 5 * S), B0 + FVector2D(0, 5 * S)}, FLinearColor::White);

    // Легенда города в правом нижнем углу.
    const float Row = 25 * S;
    const FVector2D Key0(Max.X - 230 * S, Max.Y - 6 * Row - 14 * S);
    if (Picture)
    {
        Fan(Lines, {Key0 - FVector2D(14, 14) * S, FVector2D(Max.X - 8 * S, Key0.Y - 14 * S), Max - 8 * S, FVector2D(Key0.X - 14 * S, Max.Y - 8 * S)}, FLinearColor(0.02f, 0.02f, 0.02f, 0.8f));
        const FVector2D C0 = Key0 + FVector2D(4 * S, 0);
        Fan(Top, Circle(C0, 9 * S, 20), Dark);
        Fan(Top, Circle(C0, 6.5f * S, 20), RouteYellow);
        Ring(Top, C0 + FVector2D(0, Row), 7 * S, 9 * S, FLinearColor::White, 24);
        CarIcon(Top, C0 + FVector2D(0, 2 * Row), FVector2D(1, 0), 8 * S, CarBlue);
        MountIcon(Top, C0 + FVector2D(0, 3 * Row), 8 * S, false, S);
        MountIcon(Top, C0 + FVector2D(0, 4 * Row), 8 * S, true, S);
        const FVector2D L0 = C0 + FVector2D(0, 5 * Row);
        Fan(Top, {L0 + FVector2D(-9, -1.5f) * S, L0 + FVector2D(9, -1.5f) * S, L0 + FVector2D(9, 1.5f) * S, L0 + FVector2D(-9, 1.5f) * S}, EdgeRed);
    }
    Flush(Canvas, Back);
    Flush(Canvas, Pic, Picture ? Picture->GetResource() : nullptr);
    Flush(Canvas, Lines);
    Flush(Canvas, Top);

    for (const FMark& Z : Zones) Label(HUD, Z.Name, View(Z.P), Z.Colour, 1.5f, S);
    for (const FMark& Site : Sites) Label(HUD, Site.Name, View(Site.P + FVector2D(Site.R + 8, 0)), FLinearColor(1, 0.25f, 0.2f), 1.05f, S);
    for (const FMark& L : Landmarks) Label(HUD, L.Name, View(L.P) + FVector2D(0, 19 * S), FLinearColor(1, 1, 1, 0.95f), 0.85f, S);
    if (bTower) Label(HUD, TEXT("Башня"), View(Tower) + FVector2D(0, 24 * S), FLinearColor(0.5f, 1, 0.7f), 1.0f, S);
    if (Picture)
    {
        CityLabels(HUD, View, Min, Max, S);
        const TCHAR* Keys[] = {TEXT("точка маршрута"), TEXT("место Num 1–9, дробовик"), TEXT("машина"), TEXT("самокат"), TEXT("лошадь"), TEXT("граница")};
        for (int32 I = 0; I < 6; ++I) Label(HUD, Keys[I], Key0 + FVector2D(22 * S, I * Row), FLinearColor(1, 1, 1, 0.9f), 0.8f, S, false);
    }
    Label(HUD, FString::Printf(TEXT("%.0f м"), ScaleBar), B0 + FVector2D(Bar + 12 * S, 2 * S), FLinearColor::White, 0.85f, S, false);
    Label(HUD, Title, FVector2D(Min.X, Min.Y - 26 * S), FLinearColor::White, 1.4f, S, false);
    float TW = 0, TH = 0;
    HUD->GetTextSize(TEXT("M — закрыть"), TW, TH, GEngine->GetLargeFont(), 1.05f * S);
    Label(HUD, TEXT("M — закрыть"), FVector2D(Max.X - TW, Min.Y - 26 * S), FLinearColor(1, 1, 1, 0.9f), 1.05f, S, false);
    // Север вверху: стрелка с буквой в правом верхнем углу.
    FTris NorthMark;
    Peak(NorthMark, FVector2D(Max.X - 26 * S, Min.Y + 16 * S), 9 * S, Dark);
    Peak(NorthMark, FVector2D(Max.X - 26 * S, Min.Y + 16 * S), 6.5f * S, FLinearColor::White);
    Flush(Canvas, NorthMark);
    Label(HUD, TEXT("С"), FVector2D(Max.X - 26 * S, Min.Y + 40 * S), FLinearColor::White, 1.1f, S);
}
