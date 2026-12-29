// Проверка парковок самокатов (этап 4): поставить, зарядка и питание, занятые и сломанные места, стойка и самокат в разных ячейках,
// уход из района, сохранение, забрать. Здесь же обход всех стоек города, общий с коновязями.
// Часть проверки города: Tools\MeasureJump.ps1 -City -Only Parking, отчёт Saved/CityProbe_Parking.txt.
#include "ObolonProbeStands.h"
#include "ObolonInteract.h"

void AObolonProbe::AddStandTrip(EObolonMountKind Kind, FName Id)
{
    using namespace ObolonProbeStand;
    const bool bHorse = Kind == EObolonMountKind::Horse;
    const FName Mount(bHorse ? TEXT("Test.TripHorse") : TEXT("Test.TripScooter"));
    const FString N = FString(bHorse ? TEXT("Коновязь") : TEXT("Парковка")) + TEXT(" в городе: ");
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto InPlace = [this, Id, Mount, bHorse](FString& Say)
    {
        const AObolonMountStand* S = Stand(this, Id);
        const UObolonMountSeat* M = Seat(this, Mount);
        const FVector2D D = Off(S, M, Tries);
        const int32 C = Copies(GetWorld(), Mount);
        bool bRope = true;
        if (const auto* P = Cast<AObolonHitchingPost>(S)) bRope = P->GetRope(Tries) && P->GetRope(Tries)->IsLaid();
        Say = FString::Printf(TEXT("от места %.1f см, %.1f°, акторов %d%s"), D.X, D.Y, C, !bHorse ? TEXT("") : bRope ? TEXT(", верёвка есть") : TEXT(", верёвки нет"));
        return S && M && M->IsTied() && M->GetStand() == Id && S->GetOccupant(Tries) == Mount && D.X < (bHorse ? 45 : 6) && D.Y < (bHorse ? 15 : 3) && C == 1 && bRope;
    };
    auto Beside = [this, Id](double Back)
    {
        FTransform At;
        Reg(this)->GetObjectPlace(Id, At);
        const FVector P = At.TransformPosition(FVector(Back, 0, 0)) / 100;
        City->PlaceOnFoot(Me(), FVector2D(P), At.Rotator().Yaw);
    };
    const double Front = bHorse ? 560 : -300, Side = bHorse ? 640 : -330;

    Then([Beside, Side] { Beside(Side); }, [this](float T) { return (!City->IsHolding() && T > 2) || Late(T); });
    Then([this, Id, Mount, Front, bHorse]
    {
        FTransform At;
        Reg(this)->GetObjectPlace(Id, At);
        const AObolonMountStand* S = Stand(this, Id);
        Tries = S ? FMath::Max(0, S->FindFree(0)) : 0;
        const FVector Way = S ? S->GetTransform().InverseTransformPosition(S->GetPlace(Tries).GetLocation()) : FVector::ZeroVector;
        const FVector P = At.TransformPosition(FVector(Front, Way.Y, 0)) / 100;
        UObolonMountSubsystem::Get(this)->Put(Mount, bHorse ? AObolonHorseCharacter::StaticClass() : AObolonScooterPawn::StaticClass(), FVector2D(P), At.Rotator().Yaw + (bHorse ? 180 : 0), NAME_None, 0, Tall(bHorse));
        const FVector Aside = At.TransformPosition(FVector(Front * .55, Way.Y + (bHorse ? 190 : 130), 0)) / 100;
        City->PlaceOnFoot(Me(), FVector2D(Aside), 0);
    }, After(2));
    Then([this, Id, Mount] { AObolonMountStand* S = Stand(this, Id); bAir = S && S->Put(Reg(this)->GetCellObjectActor(Mount), Tries, Me()); }, [this, Mount](float T) { const auto* M = Seat(this, Mount); return (T > 2 && M && !M->IsLed(true)) || T > 16; });
    Then([this, InPlace, N]
    {
        FString Say;
        const bool bOk = InPlace(Say);
        Check(N + TEXT("поставлен на место"), bAir && bOk, Say);
    }, Now);
    Then([this, Id]
    {
        FTransform At;
        Reg(this)->GetObjectPlace(Id, At);
        TestCell = UObolonWorldRegistrySubsystem::CellAt(At.GetLocation());
        int32 Far = 0;
        for (int32 I = 0; I < FMath::Min(9, City->GetPlaces().Num()); ++I)
            if (FVector2D::Distance(City->GetPlaces()[I] * 100, FVector2D(At.GetLocation())) > FVector2D::Distance(City->GetPlaces()[Far] * 100, FVector2D(At.GetLocation()))) Far = I;
        City->PlaceOnFoot(Me(), City->GetPlaces()[Far], 1);
    }, [this](float T) { return (!City->IsHolding() && !Reg(this)->IsCellLoaded(TestCell) && T > .5f) || Late(T); });
    Then([this, Id, Mount, N, Beside, Side]
    {
        const FName Who = UObolonMountSubsystem::Get(this)->FindAt(Id, Tries);
        Check(N + TEXT("район выгружен, место помнит, кто на нём"), !Reg(this)->GetCellObjectActor(Mount) && !Reg(this)->GetCellObjectActor(Id) && Who == Mount, Who.ToString());
        Beside(Side);
    }, [this](float T) { return (!City->IsHolding() && Reg(this)->IsCellLoaded(TestCell) && T > 3) || Late(T); });
    // Ячейка уже загружена, но транспорт и верёвка появляются за следующие кадры, на занятой машине — позже. Ждём недолго: что не появилось совсем, то ошибка.
    auto Settle = [this, InPlace] { Then([] {}, [this, InPlace](float T) { FString Say; Low = T; return InPlace(Say) || T > 15; }); };
    Settle();
    Then([this, InPlace, N] { FString Say; const bool bOk = InPlace(Say); Check(N + TEXT("вернулся: стоит как оставлен, один"), bOk, Say + FString::Printf(TEXT(", ждали %.1f с"), Low)); }, Now);

    FString Slot;
    if (FParse::Value(FCommandLine::Get(), TEXT("ObolonSlot="), Slot)) // сохранение игрока не трогаем
    {
        Then([this, Mount]
        {
            AObolonPlayer* Player = Cast<AObolonPlayer>(PC);
            bAir = Player && Player->SaveGame();
            if (UObolonMountSeat* M = Seat(this, Mount)) { M->Untie(false); M->MoveTo(City->GetPlaces()[1], 0); } // увели в другой конец района
            bAir = bAir && Player->LoadGame();
        }, [this](float T) { return (!City->IsHolding() && T > 3) || Late(T); });
        Settle();
        Then([this, InPlace, N] { FString Say; const bool bOk = InPlace(Say); Check(N + TEXT("сохранение и загрузка: снова на месте, без двойника"), bAir && bOk, Say + FString::Printf(TEXT(", ждали %.1f с"), Low)); }, Now);
    }
    Then([this, Mount] { bAir = Me()->Mount->Restore(Reg(this)->GetCellObjectActor(Mount)); }, After(.6f));
    Then([this, Mount]
    {
        const UObolonMountSeat* M = Seat(this, Mount);
        bAir = bAir && Me()->Mount->IsMounted() && M && !M->IsTied();
        Mark = M ? FVector2D(M->GetGround()) : FVector2D::ZeroVector;
        Key(EKeys::S, true);
    }, After(2.2f));
    Then([this, Mount, Id, N]
    {
        ReleaseAll();
        const UObolonMountSeat* M = Seat(this, Mount);
        const double D = M ? FVector2D::Distance(Mark, FVector2D(M->GetGround())) : 0;
        Check(N + TEXT("забрал и отъехал"), bAir && D > 30 && UObolonMountSubsystem::Get(this)->FindAt(Id, Tries).IsNone(), FString::Printf(TEXT("в седле: %s, отъехал на %.0f см"), YesNo(bAir), D));
    }, After(1.2f));
    Then([this, Mount] { Me()->Mount->Abort(); Reg(this)->UnregisterCellObject(Mount); }, After(.3f));
}

void AObolonProbe::AddStandTour(EObolonMountKind Kind)
{
    using namespace ObolonProbeStand;
    const bool bHorse = Kind == EObolonMountKind::Horse;
    static const FName Mount(TEXT("Test.Tour"));
    // Перелёты короче, если идти по порядку ячеек, а не по названиям мест.
    Then([this, bHorse]
    {
        Tour.Reset();
        for (const FName Id : Reg(this)->GetObjects(UObolonMountSubsystem::StandCategory)) if (Id.ToString().StartsWith(bHorse ? TEXT("HITCH.") : TEXT("DOCK.")) && !Id.ToString().EndsWith(TEXT(".Panel"))) Tour.Add(Id);
        Tour.Sort([this](const FName& A, const FName& B)
        {
            FTransform P, Q;
            Reg(this)->GetObjectPlace(A, P);
            Reg(this)->GetObjectPlace(B, Q);
            const int32 I = FMath::FloorToInt(P.GetLocation().Y / 60000), J = FMath::FloorToInt(Q.GetLocation().Y / 60000);
            return I != J ? I < J : P.GetLocation().X < Q.GetLocation().X;
        });
        Count = Bad = 0;
        High = 0;
        StepTime = 0;
        Mark = FVector2D(-1, 0); // номер стойки и время шага
    }, [](float) { return true; });
    Then([] {}, [this, bHorse](float T)
    {
        // Каждая стойка: приехать, поставить транспорт перед первым целым местом, подвести его, отвязать.
        const int32 I = int32(Mark.X);
        if (I >= 0)
        {
            // Пока город грузится, время этой стойки не идёт: иначе лошади не остаётся времени дойти.
            if (City->IsHolding() && (HeldReal <= 0 || FPlatformTime::Seconds() - HeldReal < 60)) { Mark.Y = T; return false; }
            const float Since = T - float(Mark.Y);
            const FName Id = Tour[I];
            AObolonMountStand* S = Stand(this, Id);
            if (Since < 1.6f) return false;
            if (!S) { ++Bad; Report.Add(FString::Printf(TEXT("      %s: не появилась"), *Id.ToString())); }
            else if (Tries == 0)
            {
                // Земля под каждым местом.
                double Worst = 0;
                FCollisionQueryParams Q(TEXT("StandTour"), false, S);
                for (TActorIterator<APawn> It(GetWorld()); It; ++It) if (Cast<IObolonMountable>(*It)) Q.AddIgnoredActor(*It); // то, что уже стоит на месте
                for (int32 K = 0; K < S->GetSlotCount(); ++K)
                {
                    if (S->GetSlot(K)->bBroken) continue; // здесь бывает сломанный самокат
                    const FVector P = S->GetPlace(K).GetLocation();
                    FHitResult Hit;
                    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 120), P - FVector(0, 0, 120), ECC_Visibility, Q);
                    Worst = FMath::Max(Worst, bHit ? FMath::Abs(Hit.ImpactPoint.Z - P.Z) : 999.);
                }
                High = FMath::Max(High, float(Worst));
                bAir = Worst < 16;
                const FName Panel(*(Id.ToString() + TEXT(".Panel")));
                FTransform Box;
                if (Reg(this)->GetObjectPlace(Panel, Box) && !Reg(this)->GetCellObjectActor(Panel)) { bAir = false; Report.Add(FString::Printf(TEXT("      %s: щит не появился"), *Id.ToString())); }
                const int32 Free = S->bDamaged ? INDEX_NONE : S->FindFree(0);
                Tries = 1;
                if (Free != INDEX_NONE)
                {
                    const FTransform At = S->GetPlace(Free);
                    const FVector P = At.TransformPosition(FVector(bHorse ? -300 : -190, 0, 0)) / 100;
                    UObolonMountSubsystem::Get(this)->Put(Mount, bHorse ? AObolonHorseCharacter::StaticClass() : AObolonScooterPawn::StaticClass(), FVector2D(P), At.Rotator().Yaw, NAME_None, 0, Tall(bHorse));
                    Me()->SetActorLocation(At.TransformPosition(FVector(bHorse ? -300 : -190, bHorse ? 150 : 110, 130)), false, nullptr, ETeleportType::TeleportPhysics);
                }
                else Tries = 3;
                if (!bAir) Report.Add(FString::Printf(TEXT("      %s: земля под местом в %.0f см от стойки"), *Id.ToString(), Worst));
                return false;
            }
            else if (Tries == 1)
            {
                if (Since < 3.2f) return false;
                const bool bPut = S->Put(Reg(this)->GetCellObjectActor(Mount), FMath::Max(0, S->FindFree(0)), Me());
                if (!bPut) { bAir = false; Report.Add(FString::Printf(TEXT("      %s: к месту не подвести"), *Id.ToString())); }
                Tries = bPut ? 2 : 3;
                return false;
            }
            else if (Tries == 2)
            {
                const UObolonMountSeat* M = Seat(this, Mount);
                if (M && M->IsLed() && Since < 16) return false;
                const FVector2D D = Off(S, M, M ? M->GetStandSlot() : 0);
                if (!M || !M->IsTied() || D.X > 8) { bAir = false; Report.Add(FString::Printf(TEXT("      %s: не дошёл до места %.0f см, привязан: %s, ведут: %s, через %.1f с"), *Id.ToString(), D.X, YesNo(M && M->IsTied()), YesNo(M && M->IsLed()), Since)); }
                Tries = 3;
                return false;
            }
            else { ++Count; Bad += !bAir; Reg(this)->UnregisterCellObject(Mount); }
        }
        if (I + 1 >= Tour.Num()) return true;
        Mark = FVector2D(I + 1, T);
        Tries = 0;
        FTransform At;
        Reg(this)->GetObjectPlace(Tour[I + 1], At);
        City->PlaceOnFoot(Me(), FVector2D(At.TransformPosition(FVector(bHorse ? 620 : -330, 0, 0))) / 100, At.Rotator().Yaw);
        return false;
    });
    Then([this, bHorse]
    {
        Check(bHorse ? TEXT("Все коновязи города: на земле, к целым местам лошадь подходит") : TEXT("Все парковки города: на земле, в целые места самокат встаёт"), Tour.Num() == (bHorse ? 36 : 31) && Count == Tour.Num() && !Bad,
            FString::Printf(TEXT("%d из %d, проблем %d, земля не дальше %.0f см от стойки"), Count, Tour.Num(), Bad, High));
    }, [](float) { return true; });
}

void AObolonProbe::AddParkingChecks()
{
    using namespace ObolonProbeStand;
    static const FName Dock(TEXT("Test.Dock")), Panel(TEXT("Test.DockPanel")), One(TEXT("Test.Park1")), Two(TEXT("Test.Park2")), Three(TEXT("Test.Park3"));
    auto Now = [](float) { return true; };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Still = [this](FName Id) { return [this, Id](float T) { const auto* M = Seat(this, Id); return (T > .3f && M && !M->IsLed()) || T > 14; }; };
    auto Free = [this](FName Id, double X, double Y)
    {
        Reg(this)->UnregisterCellObject(Id);
        Reg(this)->RegisterCellObject(Record(Id, AObolonScooterPawn::StaticClass(), UObolonMountSubsystem::Category, FTransform(FRotator(0, -89, 0), Track(X, Y, .3)), {}));
    };
    auto Scooter = [this](FName Id) { return Cast<AObolonScooterPawn>(Reg(this)->GetCellObjectActor(Id)); };
    auto Look = [this](const FVector& At) { Me()->LookAt(At); };

    // Станция стоит сразу за границей ячейки, а самокаты в ней — уже в соседней.
    Then([this, Free]
    {
        Me()->Mount->Abort();
        const FIntPoint C = UObolonWorldRegistrySubsystem::CellAt(Track(0, 0));
        double X = 2;
        while (X < 170 && UObolonWorldRegistrySubsystem::CellAt(Track(X, 0)) == C) X += .02;
        Battery = X + .1; // где вдоль трассы стоит станция
        Brick(X - 14, X + 14, -9, 9, 0);
        Me()->SetActorLocation(Track(X - 2.2, -2.6, 1), false, nullptr, ETeleportType::TeleportPhysics);
        TMap<FName, FString> S = {{TEXT("Mesh"), TEXT("/Game/Obolon/Props/ScooterParking/SM_ScooterDock_Cabinet")}, {TEXT("Type"), TEXT("Panel")}, {TEXT("Name"), TEXT("Щит")}, {TEXT("On"), TEXT("0")}};
        Reg(this)->RegisterCellObject(Record(Panel, AObolonSwitch::StaticClass(), TEXT("Interactable"), FTransform(FRotator(0, -89, 0), Track(X + .3, 5)), S));
        const TMap<FName, FString> P = {{TEXT("Mesh"), TEXT("/Game/Obolon/Props/ScooterParking/SM_ScooterDock_A3")}, {TEXT("Name"), TEXT("Парковка")}, {TEXT("Slots"), TEXT("-55 62 0; -55 0 0; -55 -62 0")}, {TEXT("Ties"), TEXT("24 62 90; 24 0 90; 24 -62 90")},
            {TEXT("Bad"), TEXT("2")}, {TEXT("Charge"), TEXT("1")}, {TEXT("Rate"), TEXT("60")}, {TEXT("Power"), Panel.ToString()}, {TEXT("Lamps"), TEXT("24.4 62 84.5; 24.4 0 84.5; 24.4 -62 84.5")}};
        Reg(this)->RegisterCellObject(Record(Dock, AObolonScooterParking::StaticClass(), UObolonMountSubsystem::StandCategory, FTransform(FRotator(0, -89, 0), Track(Battery, 0)), P));
        Free(One, X - 5, .5);
    }, After(1.6f));
    Then([this, Look, Scooter]
    {
        const auto* S = Cast<AObolonScooterParking>(Stand(this, Dock));
        Check(TEXT("Парковка: три места, одно сломано, питания нет"), S && S->GetSlotCount() == 3 && S->GetSlot(2)->bBroken && !S->GetOccupiedSlots().Num() && S->bChargingSupported && !S->IsPowerAvailable() && S->GetLamp(0) == 2, GetNameSafe(S));
        if (!S || !Scooter(One)) return;
        Me()->SetActorLocation(Track(Battery - 1.3, -1.35, 1), false, nullptr, ETeleportType::TeleportPhysics);
    }, After(.5f));
    Then([this, Look] { if (const auto* S = Stand(this, Dock)) Look(S->GetTie(1)); }, After(.6f));
    Then([this]
    {
        const auto* S = Stand(this, Dock);
        bool bGood = false;
        const FString Text = Said(S, Me(), bGood);
        Check(TEXT("Парковка: «Припарковать самокат»"), bGood && Text == TEXT("Припарковать самокат") && Me()->FindUsable() == S, FString::Printf(TEXT("«%s», под прицелом %s"), *Text, *GetNameSafe(Me()->FindUsable())));
        Key(EKeys::E, true);
    }, After(.3f));
    Then([this] { ReleaseAll(); }, Still(One));
    Then([] {}, After(.6f));
    Then([this, Scooter]
    {
        const auto* S = Cast<AObolonScooterParking>(Stand(this, Dock));
        const UObolonMountSeat* M = Seat(this, One);
        Count = M ? M->GetStandSlot() : 0;
        const FVector2D D = Off(S, M, Count);
        const AObolonScooterPawn* A = Scooter(One);
        Check(TEXT("Самокат в фиксаторе, стоит прямо"), M && M->IsTied() && A && !A->IsToppled() && D.X < 4 && D.Y < 2 && FMath::Abs(A->GetActorRotation().Roll) < 8, FString::Printf(TEXT("место %d, от него %.1f см, %.1f°, крен %.1f°"), Count, D.X, D.Y, A ? A->GetActorRotation().Roll : 0));
        const FIntPoint Cs = S ? UObolonWorldRegistrySubsystem::CellAt(S->GetActorLocation()) : FIntPoint(-1, -1), Cm = M ? UObolonWorldRegistrySubsystem::CellAt(M->GetGround()) : FIntPoint(-1, -1);
        Check(TEXT("Стойка и самокат в разных ячейках, место занято"), Cs != Cm && S && S->GetOccupant(Count) == One, FString::Printf(TEXT("ячейки %d_%d и %d_%d"), Cs.X, Cs.Y, Cm.X, Cm.Y));
        Low = A ? A->GetCharge() : 0;
        Check(TEXT("Без питания не заряжается"), A && !A->IsCharging(), A ? FString::Printf(TEXT("заряд %.0f %%"), A->GetCharge()) : FString());
        if (AActor* P = Reg(this)->GetCellObjectActor(Panel)) IObolonUsable::Execute_OnUsed(P, Me());
    }, After(6));
    Then([this, Scooter]
    {
        const auto* S = Cast<AObolonScooterParking>(Stand(this, Dock));
        const AObolonScooterPawn* A = Scooter(One);
        Check(TEXT("Щит включён: заряжается, лампы горят"), S && S->IsPowerAvailable() && A && A->IsCharging() && A->GetCharge() > Low + 2 && S->GetLamp(Count) == 0 && S->GetLamp(1 - Count) == 1 && S->GetLamp(2) == 2, FString::Printf(TEXT("было %.1f %%, стало %.1f %%"), Low, A ? A->GetCharge() : 0));
        if (AActor* P = Reg(this)->GetCellObjectActor(Panel)) IObolonUsable::Execute_OnUsed(P, Me());
    }, After(2));
    Then([this, Scooter] { Low = Scooter(One) ? Scooter(One)->GetCharge() : 0; }, After(2));
    Then([this, Scooter, Free]
    {
        const AObolonScooterPawn* A = Scooter(One);
        Check(TEXT("Щит выключен: зарядка остановилась"), A && !A->IsCharging() && FMath::Abs(A->GetCharge() - Low) < .01, FString::Printf(TEXT("%.1f %%"), A ? A->GetCharge() : 0));
        Free(Two, Battery - 6, -.6);
        Free(Three, Battery - 6, 2.2);
    }, After(1.2f));
    Then([this]
    {
        AObolonMountStand* S = Stand(this, Dock);
        AActor* A = Reg(this)->GetCellObjectActor(Two);
        Tries = S && !S->Put(A, Count, Me()) && !S->Put(A, 2, Me()); // занятое и сломанное
        bAir = S && S->Put(A, 1 - Count, Me());
    }, Still(Two));
    Then([this]
    {
        AObolonMountStand* S = Stand(this, Dock);
        Check(TEXT("В занятое и сломанное место не ставится, в свободное ставится"), Tries && bAir && S && S->GetOccupiedSlots().Num() == 2, FString::Printf(TEXT("занято %d"), S ? S->GetOccupiedSlots().Num() : -1));
        bool bGood = true;
        if (S) Me()->LookAt(S->GetTie(Count));
        const FString Text = Said(S, Me(), bGood);
        const UObolonMountSeat* Third = Seat(this, Three);
        Check(TEXT("Парковка полна"), !bGood && Text == TEXT("Место занято"), Text + (Third ? FString::Printf(TEXT(", третий в %.0f см, привязан %d, ведут %d"), Off(S, Third, Count).X, Third->IsTied(), Third->IsLed()) : FString(TEXT(", третьего нет"))));
        Reg(this)->UnregisterCellObject(Three);
        Me()->SetActorLocation(Track(Battery - 1.4, 2.6, 1), false, nullptr, ETeleportType::TeleportPhysics);
    }, After(.5f));

    // Ушёл, обе ячейки выгрузились, вернулся: самокаты на своих местах.
    Then([this]
    {
        TestCell = UObolonWorldRegistrySubsystem::CellAt(Track(Battery, 0));
        City->PlaceOnFoot(Me(), City->GetPlaces()[8], 1);
    }, [this](float T) { return (!City->IsHolding() && !Reg(this)->IsCellLoaded(TestCell) && !Reg(this)->GetCellObjectActor(One) && T > .5f) || Late(T); });
    Then([this]
    {
        const auto* Mounts = UObolonMountSubsystem::Get(this);
        Check(TEXT("Ячейки выгружены: места помнят свои самокаты"), Mounts->FindAt(Dock, Count) == One && Mounts->FindAt(Dock, 1 - Count) == Two && !Reg(this)->GetCellObjectActor(One), FString::Printf(TEXT("%s, %s"), *Mounts->FindAt(Dock, Count).ToString(), *Mounts->FindAt(Dock, 1 - Count).ToString()));
        City->PlaceOnFoot(Me(), City->GetPlaces()[0] - FVector2D(3.5, 0), -89);
    }, [this](float T) { return (!City->IsHolding() && Reg(this)->IsCellLoaded(TestCell) && T > 3) || Late(T); });
    Then([this, Scooter]
    {
        const auto* S = Stand(this, Dock);
        const FVector2D A = Off(S, Seat(this, One), Count), B = Off(S, Seat(this, Two), 1 - Count);
        Check(TEXT("Вернулся: оба самоката в фиксаторах, по одному"), A.X < 4 && B.X < 4 && Copies(GetWorld(), One) == 1 && Copies(GetWorld(), Two) == 1 && Seat(this, One)->IsTied() && Seat(this, Two)->IsTied(), FString::Printf(TEXT("от мест %.1f и %.1f см"), A.X, B.X));
        if (S) Me()->SetActorLocation(S->GetPlace(Count).TransformPosition(FVector(-170, 0, 100)), false, nullptr, ETeleportType::TeleportPhysics); // подошёл сзади
        bool bGood = false;
        FString Other;
        const FString Text = Said(Scooter(One), Me(), bGood, &Other);
        Check(TEXT("Припаркованный самокат: «Снять с парковки и ехать», «Выкатить самокат»"), bGood && Text == TEXT("Снять с парковки и ехать") && Other == TEXT("Выкатить самокат"), FString::Printf(TEXT("«%s», «%s»"), *Text, *Other));
        if (AObolonScooterPawn* A2 = Scooter(One)) A2->InteractAlternate(Me());
    }, Still(One));
    Then([this]
    {
        const UObolonMountSeat* M = Seat(this, One);
        const FVector2D D = Off(Stand(this, Dock), M, Count);
        Check(TEXT("Выкатил из фиксатора назад"), M && !M->IsTied() && !M->GetRider() && D.X > 40, FString::Printf(TEXT("отъехал на %.0f см"), D.X));
        bAir = Me()->Mount->Restore(Reg(this)->GetCellObjectActor(Two));
    }, After(1.2f));
    Then([this]
    {
        const UObolonMountSeat* M = Seat(this, Two);
        const auto* S = Stand(this, Dock);
        Check(TEXT("Сел на припаркованный: место свободно, самокат не числится на парковке"), bAir && Me()->Mount->IsMounted() && M && !M->IsTied() && S && !S->GetOccupiedSlots().Num(), FString::Printf(TEXT("занято %d"), S ? S->GetOccupiedSlots().Num() : -1));
        Me()->Mount->Abort();
        for (AStaticMeshActor* A : Walls) if (A) A->Destroy();
        Walls.Reset();
        for (const FName Id : {Dock, Panel, One, Two, Three}) Reg(this)->UnregisterCellObject(Id);
    }, After(.4f));

    AddStandTrip(EObolonMountKind::Scooter, TEXT("DOCK.MIN.2"));
    AddStandTour(EObolonMountKind::Scooter);
}
