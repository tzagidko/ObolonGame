// Проверка коновязей (этап 4): привязать, верёвка, занятые и сломанные места, уход из района, сохранение, отвязать и оседлать.
// Часть проверки города: Tools\MeasureJump.ps1 -City -Only Hitching, отчёт Saved/CityProbe_Hitching.txt.
#include "ObolonProbeStands.h"

void AObolonProbe::AddHitchChecks()
{
    using namespace ObolonProbeStand;
    static const FName Post(TEXT("Test.Post")), Broken(TEXT("Test.PostBroken")), Horse(TEXT("Test.Hitch1")), Second(TEXT("Test.Hitch2")), Third(TEXT("Test.Hitch3"));
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Still = [this](FName Id) { return [this, Id](float T) { const auto* M = Seat(this, Id); return (T > .3f && M && !M->IsLed()) || T > 14; }; };
    auto Free = [this](FName Id, double X, double Y)
    {
        Reg(this)->UnregisterCellObject(Id);
        Reg(this)->RegisterCellObject(Record(Id, AObolonHorseCharacter::StaticClass(), UObolonMountSubsystem::Category, FTransform(FRotator(0, -89, 0), Track(X, Y, 1)), Tall()));
    };
    auto Look = [this](const FVector& At) { Me()->LookAt(At); };

    // ---- Стойка на два места на площадке в небе: земля ровная, кругом пусто.
    Then([this, Free]
    {
        Me()->Mount->Abort();
        Brick(-12, 40, -9, 9, 0);
        const TMap<FName, FString> P = {{TEXT("Mesh"), TEXT("/Game/Obolon/Props/Hitching/SM_HitchRack_Double")}, {TEXT("Name"), TEXT("Коновязь")}, {TEXT("Slots"), TEXT("235 155 180; 235 -155 180")}, {TEXT("Ties"), TEXT("3.6 155 111.5; 3.6 -155 111.5")}, {TEXT("Rope"), TEXT("175")}};
        Me()->SetActorLocation(Track(11.2, -1.55, 1), false, nullptr, ETeleportType::TeleportPhysics);
        Reg(this)->RegisterCellObject(Record(Post, AObolonHitchingPost::StaticClass(), UObolonMountSubsystem::StandCategory, FTransform(FRotator(0, 91, 0), Track(10, 0)), P));
        TMap<FName, FString> B = P;
        B.Add(TEXT("Damaged"), TEXT("1"));
        Reg(this)->RegisterCellObject(Record(Broken, AObolonHitchingPost::StaticClass(), UObolonMountSubsystem::StandCategory, FTransform(FRotator(0, 91, 0), Track(28, 0)), B));
    }, After(.6f));
    Then([this, Look]
    {
        const auto* S = Cast<AObolonHitchingPost>(Stand(this, Post));
        Check(TEXT("Коновязь: стоит, два места, свободна"), S && S->GetSlotCount() == 2 && !S->GetOccupiedSlots().Num() && S->bUsable && !S->bDamaged, GetNameSafe(S));
        if (!S) return;
        Look(S->GetTie(0));
        bool bGood = true;
        const FString Text = Said(S, Me(), bGood);
        Check(TEXT("Коновязь: «Рядом нет лошади»"), !bGood && Text == TEXT("Рядом нет лошади"), Text);
        const FString Bad2 = Said(Stand(this, Broken), Me(), bGood);
        Check(TEXT("Сломанная коновязь: «Коновязь повреждена», привязать нельзя"), !bGood && Bad2 == TEXT("Коновязь повреждена"), Bad2);
    }, Now);
    Then([Free] { Free(Horse, 3.5, 0); }, After(1.2f));
    Then([this, Look]
    {
        AObolonMountStand* S = Stand(this, Post);
        if (!S) return;
        Count = FVector::Dist2D(S->GetTie(0), Me()->GetActorLocation()) < FVector::Dist2D(S->GetTie(1), Me()->GetActorLocation()) ? 0 : 1; // место перед игроком
        Look(S->GetTie(Count));
        bool bGood = false;
        const FString Text = Said(S, Me(), bGood);
        Check(TEXT("Коновязь: «Привязать лошадь»"), bGood && Text == TEXT("Привязать лошадь") && Me()->FindUsable() == S, FString::Printf(TEXT("«%s», под прицелом %s"), *Text, *GetNameSafe(Me()->FindUsable())));
        Key(EKeys::E, true);
    }, After(1.1f));
    Then([this] { ReleaseAll(); }, Still(Horse));
    Then([] {}, After(1));
    Then([this]
    {
        const AObolonMountStand* S = Stand(this, Post);
        const UObolonMountSeat* M = Seat(this, Horse);
        const FVector2D D = Off(S, M, Count);
        Check(TEXT("Лошадь привязана: подошла и стоит на своём месте"), M && M->IsTied() && M->GetStand() == Post && M->GetStandSlot() == Count && S->GetOccupant(Count) == Horse && D.X < 6 && D.Y < 4, FString::Printf(TEXT("от места %.1f см, %.1f°"), D.X, D.Y));
        const auto* H = Cast<AObolonHorseCharacter>(Reg(this)->GetCellObjectActor(Horse));
        const auto* R = Cast<AObolonHitchingPost>(S) ? Cast<AObolonHitchingPost>(S)->GetRope(Count) : nullptr;
        if (!H || !R || !R->IsLaid()) { Check(TEXT("Верёвка от стойки до недоуздка"), false, FString::Printf(TEXT("верёвка: %s"), YesNo(R != nullptr))); return; }
        const TArray<FVector>& L = R->GetLine();
        const double A = FVector::Dist(L[0], S->GetTie(Count)), B = FVector::Dist(L.Last(), H->GetHalterRing());
        double Lowest = MAX_dbl, Long = 0;
        int32 Inside = 0;
        const FTransform Body = M->GetGroundTransform();
        for (int32 I = 0; I < L.Num(); ++I)
        {
            Lowest = FMath::Min(Lowest, L[I].Z - M->GetGround().Z);
            if (I) Long += FVector::Dist(L[I], L[I - 1]);
            const FVector P = Body.InverseTransformPosition(L[I]) / H->GetSize(); // грудь и туловище лошади
            Inside += P.X < 62 && P.X > -95 && FMath::Abs(P.Y) < 24 && P.Z > 72 && P.Z < 150;
        }
        Check(TEXT("Верёвка от стойки до недоуздка"), A < 12 && B < 9, FString::Printf(TEXT("от кольца стойки %.1f см, от кольца недоуздка %.1f см"), A, B));
        Check(TEXT("Верёвка провисает, не касается земли и не проходит сквозь лошадь"), R->GetSag() > 3 && Lowest > 0 && !Inside && Long > 60 && Long < 215, FString::Printf(TEXT("провис %.0f см, длина %.0f см, над землёй %.0f см, точек внутри лошади %d"), R->GetSag(), Long, Lowest, Inside));
        bool bGood = false;
        FString Other;
        const FVector Was = Me()->GetActorLocation(), Side = FVector(S->GetPlace(Count).GetLocation() - S->GetPlace(1 - Count).GetLocation()).GetSafeNormal2D();
        Me()->SetActorLocation(M->GetGround() + Side * 120 + FVector(0, 0, 100), false, nullptr, ETeleportType::TeleportPhysics); // подошёл сбоку
        const FString Text = Said(Cast<AActor>(H), Me(), bGood, &Other);
        Me()->SetActorLocation(Was, false, nullptr, ETeleportType::TeleportPhysics);
        H->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // без окна кости иначе стоят
        Check(TEXT("Привязанная лошадь: «Отвязать и оседлать», второе действие «Отвязать лошадь»"), bGood && Text == TEXT("Отвязать и оседлать") && Other == TEXT("Отвязать лошадь"), FString::Printf(TEXT("«%s», «%s»"), *Text, *Other));
        Low = High = 0;
        PeakZ = 1e4f;
        StartZ = -1e4f;
        Mark = FVector2D(M->GetGround());
    }, Now);
    // Живёт на привязи: голова и верёвка двигаются, с места не уходит.
    Then([] {}, [this](float T)
    {
        const AObolonMountStand* S = Stand(this, Post);
        const auto* H = Cast<AObolonHorseCharacter>(Reg(this)->GetCellObjectActor(Horse));
        const auto* R = Cast<AObolonHitchingPost>(S) ? Cast<AObolonHitchingPost>(S)->GetRope(Count) : nullptr;
        if (!H || !R) return T > 1;
        Low = FMath::Max(Low, float(Off(S, H->GetSeat(), Count).X));
        High = FMath::Max(High, float(FVector::Dist(R->GetLine().Last(), H->GetHalterRing())));
        PeakZ = FMath::Min(PeakZ, R->GetSag());
        StartZ = FMath::Max(StartZ, R->GetSag());
        return T > 40;
    });
    Then([this]
    {
        Check(TEXT("Сорок секунд на привязи: с места не уходит, верёвка идёт за головой"), Low < 45 && High < 12 && StartZ - PeakZ > 1.5f, FString::Printf(TEXT("отошла не дальше %.0f см, конец верёвки от недоуздка не дальше %.1f см, провис %.0f…%.0f см"), Low, High, PeakZ, StartZ));
        const auto* H = Cast<AObolonHorseCharacter>(Reg(this)->GetCellObjectActor(Horse));
        Tries = H && H->GetSeat()->Fidget(FVector2D(14, 9), 6, 1.4f);
    }, After(3));
    Then([this] { const FVector2D D = Off(Stand(this, Post), Seat(this, Horse), Count); Check(TEXT("Переступает рядом со своим местом"), Tries && D.X > 6 && D.X < 30, FString::Printf(TEXT("сдвиг %.0f см, %.0f°"), D.X, D.Y)); }, Now);

    // ---- Вторая лошадь, занятые места.
    Then([Free] { Free(Second, 2.5, -3); }, After(1));
    Then([this]
    {
        AObolonMountStand* S = Stand(this, Post);
        AActor* H = Reg(this)->GetCellObjectActor(Second);
        Tries = S && !S->Put(H, Count, Me()); // место первой лошади
        bAir = S && S->Put(H, 1 - Count, Me());
    }, Still(Second));
    Then([Free] { Free(Third, 0, 0); }, After(1));
    Then([this]
    {
        AObolonMountStand* S = Stand(this, Post);
        bool bGood = true;
        const FString Text = Said(S, Me(), bGood);
        const FVector2D D = Off(S, Seat(this, Second), 1 - Count);
        Check(TEXT("Вторая лошадь на втором месте, на занятое не ставится"), Tries && bAir && D.X < 6 && S->GetOccupiedSlots().Num() == 2, FString::Printf(TEXT("от места %.1f см"), D.X));
        Check(TEXT("Все места заняты: «Место занято»"), !bGood && Text == TEXT("Место занято"), Text);
        Reg(this)->UnregisterCellObject(Third);
        bAir = Me()->Mount->Restore(Reg(this)->GetCellObjectActor(Horse)); // в седло без анимации посадки
    }, After(.6f));
    Then([this]
    {
        const UObolonMountSeat* M = Seat(this, Horse);
        const auto* S = Cast<AObolonHitchingPost>(Stand(this, Post));
        Check(TEXT("Сел: лошадь отвязана, верёвки нет, место свободно"), bAir && Me()->Mount->IsMounted() && M && !M->IsTied() && S->GetOccupant(Count).IsNone() && !(S->GetRope(Count) && S->GetRope(Count)->IsLaid()), FString::Printf(TEXT("в седле: %s, привязана: %s"), YesNo(bAir), YesNo(M && M->IsTied())));
        Me()->Mount->TryDismount();
    }, After(1.4f));
    Then([this]
    {
        AObolonMountStand* S = Stand(this, Post);
        AActor* H = Reg(this)->GetCellObjectActor(Second);
        bool bGood = false;
        FString Other;
        Said(H, Me(), bGood, &Other);
        if (AObolonHorseCharacter* Own = Cast<AObolonHorseCharacter>(H)) Own->InteractAlternate(Me());
        const UObolonMountSeat* M = Seat(this, Second);
        Check(TEXT("«Отвязать лошадь» без посадки"), M && !M->IsTied() && !M->GetRider() && S && S->GetOccupiedSlots().Num() == 0 && OnFeet(), FString::Printf(TEXT("мест занято %d"), S ? S->GetOccupiedSlots().Num() : -1));
    }, After(.5f));

    // ---- Препятствие на пути: сквозь стену не ведут.
    Then([this, Free] { Reg(this)->UnregisterCellObject(Second); Free(Horse, 1, 0); Brick(4.2, 4.5, -8, 8, 2.4); Walls.Last()->SetActorScale3D(FVector(.3, 16, 2.6)); }, After(1));
    Then([this]
    {
        AObolonMountStand* S = Stand(this, Post);
        const bool bPut = S && S->Put(Reg(this)->GetCellObjectActor(Horse), 0, Me());
        bool bGood = true;
        const FString Text = Said(S, Me(), bGood);
        const UObolonMountSeat* M = Seat(this, Horse);
        Check(TEXT("Между лошадью и коновязью стена: не привязывается"), S && !bPut && !bGood && M && !M->IsTied(), Text);
        for (AStaticMeshActor* A : Walls) if (A) A->Destroy();
        Walls.Reset();
        for (const FName Id : {Post, Broken, Horse}) Reg(this)->UnregisterCellObject(Id);
    }, Now);

    // ---- Лошади города: сколько их, все привязанные на своих местах, у одной коновязи нет одинаковых.
    Then([this]
    {
        const auto* Mounts = UObolonMountSubsystem::Get(this);
        int32 All = 0, Tied = 0;
        TSet<FName> Coats;
        TSet<float> Sizes;
        TMap<FName, TArray<FString>> Posts;
        FString Twins, Lost;
        for (const FObolonMountSpot& H : Mounts->Spots)
        {
            if (!H.Id.ToString().StartsWith(TEXT("Mount.Horse."))) continue;
            ++All;
            Coats.Add(H.Coat);
            Sizes.Add(H.Size);
            if (!Mounts->Coats.ContainsByPredicate([&H](const FObolonHorseCoat& C) { return C.Name == H.Coat; })) Lost += TEXT(" ") + H.Id.ToString() + TEXT(" без масти");
            if (H.Stand.IsNone()) continue;
            if (Mounts->FindAt(H.Stand, H.Slot) == H.Id) ++Tied; else Lost += TEXT(" ") + H.Id.ToString();
            const FString Look = FString::Printf(TEXT("%s %.2f %s"), *H.Coat.ToString(), H.Size, *H.Marks.ToString());
            if (Posts.FindOrAdd(H.Stand).Contains(Look)) Twins += TEXT(" ") + H.Id.ToString();
            Posts[H.Stand].Add(Look);
        }
        Check(TEXT("Лошадей в городе 18–20, у коновязей не меньше двенадцати"), All >= 18 && All <= 20 && Tied >= 12 && Lost.IsEmpty(), FString::Printf(TEXT("всего %d, привязано %d%s"), All, Tied, *Lost));
        Check(TEXT("Шесть мастей, три роста, у одной коновязи нет одинаковых"), Coats.Num() == 6 && Sizes.Num() == 3 && Twins.IsEmpty(), FString::Printf(TEXT("мастей %d, ростов %d%s"), Coats.Num(), Sizes.Num(), *Twins));
    }, Now);

    AddStandTrip(EObolonMountKind::Horse, TEXT("HITCH.MIN.1"));
    AddStandTour(EObolonMountKind::Horse);
}
