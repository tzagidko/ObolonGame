#include "ObolonWays.h"
#include "HAL/PlatformTime.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "Serialization/MemoryReader.h"

FString FObolonWays::DefaultFile() { return FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/Ways.bin"); }

TSharedPtr<const FObolonWays> FObolonWays::Load(const FString& File)
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *File, FILEREAD_Silent)) return nullptr;
    FMemoryReader R(Bytes);
    uint32 Magic = 0, Version = 0, N = 0, M = 0;
    R << Magic << Version << N << M;
    if (Magic != 0x5957424F || Version != 2 || int64(N) * 8 + int64(M) * 12 + 8 > R.TotalSize() - R.Tell()) { UE_LOG(LogTemp, Error, TEXT("%s: damaged file"), *File); return nullptr; }
    TSharedPtr<FObolonWays> W = MakeShared<FObolonWays>();
    W->Points.SetNumUninitialized(N);
    R.Serialize(W->Points.GetData(), int64(N) * 8);
    W->Edges.SetNum(M);
    W->First.SetNumZeroed(N + 1);
    for (FEdge& E : W->Edges)
    {
        uint32 A = 0, B = 0;
        uint16 Pad = 0;
        R << A << B << E.Kind << E.Who << Pad;
        if (A >= N || B >= N || E.Kind >= Kinds) { UE_LOG(LogTemp, Error, TEXT("%s: damaged edge"), *File); return nullptr; }
        E.A = int32(A);
        E.B = int32(B);
        E.Length = FVector2f::Distance(W->Points[A], W->Points[B]);
        ++W->First[A + 1];
        ++W->First[B + 1];
    }
    for (uint32 K = 0; K < N; ++K) W->First[K + 1] += W->First[K];
    W->Links.SetNumUninitialized(int32(M) * 2);
    TArray<int32> Next(W->First.GetData(), int32(N));
    for (int32 K = 0; K < W->Edges.Num(); ++K)
    {
        const FEdge& E = W->Edges[K];
        W->Links[Next[E.A]++] = K;
        W->Links[Next[E.B]++] = K;
        // Квадраты, которые задевает ребро: по его точкам через половину квадрата.
        const FVector2D A(W->Points[E.A]), B(W->Points[E.B]);
        const int32 Steps_ = FMath::CeilToInt32(E.Length / (Hash / 2)) + 1;
        for (int32 S = 0; S <= Steps_; ++S)
        {
            const FVector2D P = FMath::Lerp(A, B, double(S) / Steps_);
            W->Buckets.FindOrAdd(FIntPoint(FMath::FloorToInt32(P.X / Hash), FMath::FloorToInt32(P.Y / Hash))).AddUnique(K);
        }
    }
    uint32 Side = 0, Packed = 0;
    R << Side << Packed;
    double GridPitch = 0;
    int32 GridSide = 0;
    AObolonCity::GetGrid(W->Corner, GridPitch, GridSide);
    if (R.IsError() || Side > 8192 || int64(Packed) > R.TotalSize() - R.Tell() || int32(Side) != GridSide || GridPitch != Pitch) { UE_LOG(LogTemp, Error, TEXT("%s: damaged ground"), *File); return nullptr; }
    W->Side = int32(Side);
    W->Bits.SetNumUninitialized((Side * Side + 7) / 8);
    if (!FCompression::UncompressMemory(NAME_Zlib, W->Bits.GetData(), W->Bits.Num(), Bytes.GetData() + R.Tell(), Packed)) { UE_LOG(LogTemp, Error, TEXT("%s: damaged ground"), *File); return nullptr; }
    return W;
}

// Пешком охотнее по дорожкам, верхом и на машине — по дорогам.
float FObolonWays::Factor(EObolonWayMode Mode, uint8 Kind)
{
    static const float Table[3][Kinds] = {{1, 1.1f, 1, 1.15f, 1.45f}, {1.15f, 9, 1.1f, 1, 1}, {9, 9, 9, 1.25f, 1}};
    return Table[int32(Mode)][Kind];
}

bool FObolonWays::Clear(const FVector2D& A, const FVector2D& B) const
{
    const int32 N = FMath::CeilToInt32(FVector2D::Distance(A, B) / .12) + 1; // чаще, чем задетый угол клетки
    for (int32 K = 0; K <= N; ++K) if (Solid(Cell(FMath::Lerp(A, B, double(K) / N)))) return false;
    return true;
}

void FObolonWays::Near(const FVector2D& P, double Radius, TArray<int32>& Out) const
{
    TSet<int32> Seen;
    for (int32 J = FMath::FloorToInt32((P.Y - Radius) / Hash); J <= FMath::FloorToInt32((P.Y + Radius) / Hash); ++J)
        for (int32 I = FMath::FloorToInt32((P.X - Radius) / Hash); I <= FMath::FloorToInt32((P.X + Radius) / Hash); ++I)
            if (const TArray<int32>* B = Buckets.Find(FIntPoint(I, J)))
                for (const int32 K : *B)
                {
                    bool bWas = false;
                    Seen.Add(K, &bWas);
                    if (!bWas) Out.Add(K);
                }
}

double FObolonWays::Off(const FVector2D& P, EObolonWayMode Mode) const
{
    double Best = 1e9;
    for (double Radius = 30; Radius < 500 && Best > Radius; Radius *= 2)
    {
        TArray<int32> Edges_;
        Near(P, Radius, Edges_);
        for (const int32 K : Edges_)
            if (Allows(Mode, Edges[K].Who)) Best = FMath::Min(Best, FMath::Sqrt(FMath::PointDistToSegmentSquared(FVector(P, 0), FVector(FVector2D(Points[Edges[K].A]), 0), FVector(FVector2D(Points[Edges[K].B]), 0))));
    }
    return Best;
}

void FObolonWays::Doors(const FVector2D& P, EObolonWayMode Mode, TArray<FDoor>& Out) const
{
    // Волна по клеткам от точки. Игрок бывает вплотную к стене или внутри дома: тогда начинаем с ближайшей свободной клетки.
    constexpr int32 Reach = 72, Wide = 2 * Reach + 1; // 54 м в каждую сторону
    const FIntPoint Mid = Cell(P);
    FIntPoint Start = Mid;
    if (Solid(Mid))
    {
        double Best = 1e9;
        for (int32 J = -48; J <= 48; ++J) for (int32 I = -48; I <= 48; ++I)
        {
            const double D = I * I + J * J;
            if (D < Best && !Solid(Mid + FIntPoint(I, J))) { Best = D; Start = Mid + FIntPoint(I, J); }
        }
        if (Best > 1e8) Start = FIntPoint(-1, -1);
    }
    if (Start.X >= 0)
    {
        TArray<float> Cost;
        TArray<uint8> From;
        Cost.Init(MAX_flt, Wide * Wide);
        From.Init(8, Wide * Wide);
        auto At = [&](const FIntPoint& C) { const FIntPoint D = C - Start; return FMath::Abs(D.X) <= Reach && FMath::Abs(D.Y) <= Reach ? (D.Y + Reach) * Wide + D.X + Reach : INDEX_NONE; };
        static const FIntPoint Dir[8] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
        using FNode = TPair<float, int32>;
        TArray<FNode> Heap;
        const auto Less = [](const FNode& A, const FNode& B) { return A.Key < B.Key; };
        const int32 Zero = At(Start);
        Cost[Zero] = 0;
        Heap.HeapPush(FNode(0, Zero), Less);
        while (Heap.Num())
        {
            FNode Top;
            Heap.HeapPop(Top, Less, EAllowShrinking::No);
            if (Top.Key > Cost[Top.Value]) continue;
            const FIntPoint C(Top.Value % Wide - Reach + Start.X, Top.Value / Wide - Reach + Start.Y);
            for (int32 D = 0; D < 8; ++D)
            {
                const FIntPoint To = C + Dir[D];
                const int32 K = At(To);
                // Наискосок — только если свободны обе соседние клетки: угол дома не срезается.
                if (K == INDEX_NONE || Solid(To) || (D > 3 && (Solid(FIntPoint(To.X, C.Y)) || Solid(FIntPoint(C.X, To.Y))))) continue;
                const float G = Top.Key + float(Pitch) * (D > 3 ? UE_SQRT_2 : 1);
                if (G < Cost[K] - 1e-4f) { Cost[K] = G; From[K] = uint8(D); Heap.HeapPush(FNode(G, K), Less); }
            }
        }
        TArray<int32> List;
        Near(P, Reach * Pitch, List);
        for (const int32 K : List)
        {
            const FEdge& E = Edges[K];
            if (!Allows(Mode, E.Who)) continue;
            const FVector2D A(Points[E.A]), B(Points[E.B]);
            const int32 N = FMath::Max(1, FMath::CeilToInt32(E.Length / 1.5f));
            FDoor D;
            D.Cost = MAX_flt;
            for (int32 S = 0; S <= N; ++S)
            {
                const FVector2D Q = FMath::Lerp(A, B, double(S) / N);
                const int32 C = At(Cell(Q));
                if (C != INDEX_NONE && Cost[C] < D.Cost) { D.Cost = Cost[C]; D.Share = float(S) / N; D.At = Q; D.Edge = K; }
            }
            if (D.Cost < MAX_flt) Out.Add(MoveTemp(D));
        }
        Out.Sort([](const FDoor& A, const FDoor& B) { return A.Cost < B.Cost; });
        if (Out.Num() > 10) Out.SetNum(10);
        for (FDoor& D : Out)
        {
            TArray<FVector2D> Path;
            for (int32 K = At(Cell(D.At)); K != INDEX_NONE;)
            {
                const FIntPoint C(K % Wide - Reach + Start.X, K / Wide - Reach + Start.Y);
                Path.Add(Centre(C));
                K = From[K] < 8 ? At(C - Dir[From[K]]) : INDEX_NONE;
            }
            Algo::Reverse(Path);
            if (Start == Mid) Path[0] = P;
            // Лесенка клеток выпрямляется: из каждой точки — к самой дальней видимой.
            D.Way.Add(Path[0]);
            for (int32 I = 0; I < Path.Num() - 1;)
            {
                int32 Far = I + 1;
                for (int32 J = FMath::Min(Path.Num() - 1, I + 60); J > I + 1; --J) if (Clear(Path[I], Path[J])) { Far = J; break; }
                D.Way.Add(Path[Far]);
                I = Far;
            }
            D.Cost *= Mode == EObolonWayMode::Foot ? 1.1f : 1.6f; // по дорожке охотнее, чем напрямик по траве
        }
    }
    if (Out.Num()) return;
    // Проходом не добраться (остров, глухой двор, для машины — парк): ближайшая линия сети, а до неё прямая.
    for (double Radius = 60; Radius < 1000 && Out.IsEmpty(); Radius *= 2)
    {
        TArray<int32> List;
        Near(P, Radius, List);
        for (const int32 K : List)
        {
            const FEdge& E = Edges[K];
            if (!Allows(Mode, E.Who)) continue;
            const FVector2D A(Points[E.A]), B(Points[E.B]), L = B - A;
            const double Share = L.IsNearlyZero() ? 0 : FMath::Clamp(FVector2D::DotProduct(P - A, L) / L.SizeSquared(), 0., 1.);
            FDoor D;
            D.Edge = K;
            D.Share = float(Share);
            D.At = A + L * Share;
            D.Cost = float(FVector2D::Distance(P, D.At)) * 2;
            D.bAcross = true;
            if (D.Cost <= Radius * 2) Out.Add(MoveTemp(D));
        }
    }
    Out.Sort([](const FDoor& A, const FDoor& B) { return A.Cost < B.Cost; });
    if (Out.Num() > 4) Out.SetNum(4);
    for (FDoor& D : Out) D.Way = {P};
}

FObolonRoute FObolonWays::Find(const FVector2D& From, const FVector2D& To, EObolonWayMode Mode) const
{
    FObolonRoute Out;
    const double Began = FPlatformTime::Seconds();
    auto Finish = [&]
    {
        for (int32 K = Out.Head + 1; K < (Out.Rest == INDEX_NONE ? Out.Line.Num() : Out.Rest + 1); ++K) Out.Length += FVector2D::Distance(Out.Line[K - 1], Out.Line[K]);
        Out.Millis = (FPlatformTime::Seconds() - Began) * 1000;
    };
    // Рукой подать и ничего не мешает.
    if (Mode != EObolonWayMode::Car && FVector2D::Distance(From, To) < 40 && Clear(From, To)) { Out.Line = {From, To}; Out.bOk = true; Finish(); return Out; }
    TArray<FDoor> In, Outs;
    Doors(From, Mode, In);
    Doors(To, Mode, Outs);
    if (In.IsEmpty() || Outs.IsEmpty()) { Finish(); return Out; }

    auto May = [&](const FEdge& E, bool bForth) { return Mode != EObolonWayMode::Car || (E.Who & (bForth ? Forth : Back)); };
    auto Price = [&](const FEdge& E) { return E.Length * Factor(Mode, E.Kind); };
    struct FEnd { float Cost; int32 Door; };
    TMultiMap<int32, FEnd> Ends;
    for (int32 K = 0; K < Outs.Num(); ++K)
    {
        const FEdge& E = Edges[Outs[K].Edge];
        if (May(E, true)) Ends.Add(E.A, {Outs[K].Cost + Price(E) * Outs[K].Share, K});
        if (May(E, false)) Ends.Add(E.B, {Outs[K].Cost + Price(E) * (1 - Outs[K].Share), K});
    }
    TArray<float> G;
    TArray<int32> Came; // ребро, по которому пришли; меньше нуля — вход номер −1−K
    TBitArray<> Done(false, Points.Num());
    G.Init(MAX_flt, Points.Num());
    Came.Init(MIN_int32, Points.Num());
    using FNode = TPair<float, int32>;
    TArray<FNode> Heap;
    const auto Less = [](const FNode& A, const FNode& B) { return A.Key < B.Key; };
    auto Guess = [&](int32 N) { return float(FVector2D::Distance(FVector2D(Points[N]), To)) * .98f; };
    float Best = MAX_flt;
    int32 Last = INDEX_NONE, Door = INDEX_NONE, Straight = INDEX_NONE;
    for (int32 K = 0; K < In.Num(); ++K)
    {
        const FEdge& E = Edges[In[K].Edge];
        auto Push = [&](int32 N, float Cost) { if (Cost < G[N]) { G[N] = Cost; Came[N] = -1 - K; Heap.HeapPush(FNode(Cost + Guess(N), N), Less); } };
        if (May(E, true)) Push(E.B, In[K].Cost + Price(E) * (1 - In[K].Share));
        if (May(E, false)) Push(E.A, In[K].Cost + Price(E) * In[K].Share);
        // Вход и выход на одном ребре.
        for (int32 J = 0; J < Outs.Num(); ++J)
            if (Outs[J].Edge == In[K].Edge && May(E, Outs[J].Share >= In[K].Share))
                if (const float C = In[K].Cost + Outs[J].Cost + Price(E) * FMath::Abs(Outs[J].Share - In[K].Share); C < Best) { Best = C; Straight = K; Door = J; Last = INDEX_NONE; }
    }
    while (Heap.Num())
    {
        FNode Top;
        Heap.HeapPop(Top, Less, EAllowShrinking::No);
        const int32 N = Top.Value;
        if (Top.Key >= Best) break;
        if (Done[N]) continue;
        Done[N] = true;
        for (auto It = Ends.CreateConstKeyIterator(N); It; ++It)
            if (const float C = G[N] + It.Value().Cost; C < Best) { Best = C; Last = N; Door = It.Value().Door; Straight = INDEX_NONE; }
        for (int32 L = First[N]; L < First[N + 1]; ++L)
        {
            const FEdge& E = Edges[Links[L]];
            const int32 Next = E.A == N ? E.B : E.A;
            if (Done[Next] || !Allows(Mode, E.Who) || !May(E, E.A == N)) continue;
            const float C = G[N] + Price(E);
            if (C < G[Next]) { G[Next] = C; Came[Next] = Links[L]; Heap.HeapPush(FNode(C + Guess(Next), Next), Less); }
        }
    }
    if (Door == INDEX_NONE) { Finish(); return Out; }
    TArray<FVector2D> Net;
    int32 Entry = Straight;
    for (int32 N = Last; N != INDEX_NONE;)
    {
        Net.Add(FVector2D(Points[N]));
        if (Came[N] < 0) { Entry = -1 - Came[N]; break; }
        const FEdge& E = Edges[Came[N]];
        N = E.A == N ? E.B : E.A;
    }
    Algo::Reverse(Net);
    auto Put = [&](const FVector2D& P) { if (Out.Line.IsEmpty() || FVector2D::Distance(Out.Line.Last(), P) > .05) Out.Line.Add(P); };
    Put(From);
    for (const FVector2D& P : In[Entry].Way) { Put(P); if (!In[Entry].bAcross && &P == In[Entry].Way.GetData() && FVector2D::Distance(From, P) > .8) Out.Head = Out.Line.Num() - 1; }
    Put(In[Entry].At);
    if (In[Entry].bAcross) Out.Head = Out.Line.Num() - 1;
    for (const FVector2D& P : Net) Put(P);
    Put(Outs[Door].At);
    if (Outs[Door].bAcross) Out.Rest = Out.Line.Num() - 1;
    else for (int32 K = Outs[Door].Way.Num() - 1; K >= 0; --K) Put(Outs[Door].Way[K]);
    // Цель внутри дома или в стене: последний кусок не дорога.
    if (Out.Rest == INDEX_NONE && FVector2D::Distance(Out.Line.Last(), To) > .8) Out.Rest = Out.Line.Num() - 1;
    Put(To);
    if (Out.Rest >= Out.Line.Num() - 1) Out.Rest = INDEX_NONE;
    Out.bOk = Out.Line.Num() > 1;
    Finish();
    return Out;
}
