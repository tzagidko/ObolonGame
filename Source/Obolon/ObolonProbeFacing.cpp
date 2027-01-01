// Герой стоит спиной или боком к предмету и нажимает E: сначала поворачивается лицом, потом делает. Описание: Docs/Interaction/InteractionComponent.md.
// Часть проверки города: Tools\MeasureJump.ps1 -City -Only Facing, отчёт Saved/CityProbe_Facing.txt.
#include "ObolonProbeStands.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonRider.h"
#include "ObolonScabbard.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "GameFramework/CharacterMovementComponent.h"

void ObolonCarryWear(AObolonCharacter* Man, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods);

namespace ObolonProbeFacing
{
    struct FTurnSeen
    {
        FVector Point = FVector::ZeroVector; // на что смотрит и к чему тянется
        float View = 0;       // куда смотрела камера до нажатия
        float First = 0;      // на сколько градусов тело стояло от предмета
        float Mid = 180;      // то же, когда рука ближе всего к предмету, с начала действия
        float Last = 180;     // и в конце
        float Drift = 0;      // на сколько камера ушла сама
        double Near = 1e6;    // ближе всего ладонь к предмету, см
        double Arm = 1e6;     // ближе всего предплечье к позвоночнику, см: меньше восьми — прошло сквозь тело
        double Gun = 1e6;     // то же для ствола, пока он идёт в чехол или из него
        double Spin = 0;      // самый быстрый поворот тела, градусов в секунду
        double Slow = 1e6, Pace = 0; // на ходу: самая малая скорость и скорость при нажатии
        float Was = 0, When = -1; // курс тела в прошлом кадре; когда действие выполнилось
        int32 Before = 0;
        bool bWas = false;
        FString Note;
    };
    static float Aside(const AObolonCharacter* Who, const FVector& P) { return float(FMath::Abs(FMath::FindDeltaAngleDegrees(Who->GetActorRotation().Yaw, (P - Who->GetActorLocation()).Rotation().Yaw))); }
    static double Apart(const FVector& A0, const FVector& A1, const FVector& B0, const FVector& B1)
    {
        FVector P, Q;
        FMath::SegmentDistToSegmentSafe(A0, A1, B0, B1, P, Q);
        return FVector::Dist(P, Q);
    }
}

void AObolonProbe::AddFacingChecks()
{
    using namespace ObolonProbeStand;
    using namespace ObolonProbeFacing;
    using R = FObolonRiderRig;
    static const FName Horse(TEXT("Test.FaceHorse")), Scooter(TEXT("Test.FaceScooter")), Panel(TEXT("Test.FacePanel")), Box(TEXT("Test.FaceBox")), Door(TEXT("Test.FaceDoor"));
    const FRotator Course(0, -89, 0); // вдоль дорожки проверки, см. Track
    auto Now = [](float) { return true; };
    auto Mare = [this] { return Cast<AObolonHorseCharacter>(Reg(this)->GetCellObjectActor(Horse)); };
    auto Put = [this](double X, double Y) { Me()->SetActorLocation(Track(X, Y, 1), false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation(FRotator(0, -89, 0)); Me()->ResetView(); };
    // Смотрит на точку, а тело повёрнуто от неё на Off градусов.
    auto Stand = [this](const TSharedRef<FTurnSeen>& S, const FVector& At, float Off)
    {
        *S = FTurnSeen();
        S->Point = At;
        Me()->LookAt(At);
        const float To = float((At - Me()->GetActorLocation()).Rotation().Yaw);
        Me()->TurnBody(float(FMath::FindDeltaAngleDegrees(Me()->GetActorRotation().Yaw, To + Off)));
        S->View = float(Me()->GetViewRotation().Yaw);
        S->First = Aside(Me(), At);
        S->Before = Me()->Interaction->GetCompleted();
    };
    // Кадр движения. bHand — рука идёт к точке, а не к чехлу.
    auto Look = [this, Mare](const TSharedRef<FTurnSeen>& S, float T)
    {
        const AObolonCharacter* H = Me();
        const auto* F = H->GetFigure();
        if (S->When < 0 && H->Interaction->GetCompleted() > S->Before) S->When = T;
        const float Yaw = float(H->GetActorRotation().Yaw);
        if (S->bWas) S->Spin = FMath::Max(S->Spin, double(FMath::Abs(FMath::FindDeltaAngleDegrees(S->Was, Yaw)) / FMath::Max(.001f, GetWorld()->GetDeltaSeconds())));
        S->Was = Yaw;
        S->bWas = true;
        if (!H->Mount->IsOnFoot()) return;
        S->Last = Aside(H, S->Point);
        if (S->When == T) { S->Mid = S->Last; S->Near = 1e6; } // до этого рука ни к чему не тянулась
        S->Slow = FMath::Min(S->Slow, H->GetVelocity().Size2D());
        S->Drift = FMath::Max(S->Drift, float(FMath::Abs(FMath::FindDeltaAngleDegrees(float(H->GetViewRotation().Yaw), S->View))));
        if (!F || !F->IsShown()) return;
        const FVector Low = F->GetJoint(R::Pelvis), High = F->GetJoint(R::Neck);
        for (int32 I = 0; I < 2; ++I)
        {
            const FVector Palm = F->GetPalm(I).GetLocation(), Elbow = F->GetJoint(R::LowerArm + I * R::Side), Wrist = F->GetJoint(R::Hand + I * R::Side);
            if (const double D = FVector::Dist(Palm, S->Point); D < S->Near) { S->Near = D; S->Mid = Aside(H, S->Point); }
            if (const double D = Apart(Elbow, Wrist, Low, High); D < S->Arm) { S->Arm = D; S->Note = FString::Printf(TEXT("%s рука на %.2f с"), I ? TEXT("правая") : TEXT("левая"), T); }
        }
        const auto* M = Mare();
        if (M && M->GetCase() && M->GetCase()->IsBusy() && H->IsGunShown() && !H->GetGun()->IsEmpty())
        {
            const FTransform G = H->GetGrip();
            S->Gun = FMath::Min(S->Gun, Apart(G.GetLocation() - G.GetUnitAxis(EAxis::X) * 20, H->GetMuzzle(), ObolonProbe::Bone(H, R::Pelvis), ObolonProbe::Bone(H, R::Neck)));
        }
    };
    auto Tell = [](const FTurnSeen& S) { return FString::Printf(TEXT("стоял на %.0f°, у предмета %.0f°, в конце %.0f°; ладонь до него %.0f см, предплечье от позвоночника %.1f см (%s), ствол %.1f см; сделал через %.2f с, поворот до %.0f°/с, камера ушла на %.1f°"), S.First, S.Mid, S.Last, S.Near, S.Arm, *S.Note, S.Gun > 1e5 ? 0 : S.Gun, S.When, S.Spin, S.Drift); };
    auto Clean = [](const FTurnSeen& S) { return S.Arm > 9 && S.Drift < 1 && S.Spin < 620; };

    Then([this, Put]
    {
        Me()->Mount->Abort();
        Brick(-40, 60, -30, 30, 0);
        ObolonCarryWear(Me(), {}, {}, {});
        Me()->Arsenal->EquipSpecial(nullptr);
        Put(-8, 0);
    }, [](float T) { return T > .8f; });

    // ---- Предметы: подобрать, повернуть рубильник, обыскать, открыть дверь. Спиной, боком и лицом.
    struct FThing { const TCHAR* Name; double X, Y; float Hold; TFunction<FVector()> At; TFunction<void()> Make; };
    const TSharedRef<TWeakObjectPtr<AObolonPickup>> Item = MakeShared<TWeakObjectPtr<AObolonPickup>>();
    auto ActorAt = [this](FName Id, double Z) { const AActor* A = Reg(this)->GetCellObjectActor(Id); return A ? FVector(A->GetComponentsBoundingBox(true).GetCenter().X, A->GetComponentsBoundingBox(true).GetCenter().Y, A->GetActorLocation().Z + Z) : FVector::ZeroVector; };
    auto Build = [this, Course](FName Id, UClass* Class, double X, double Y, const TMap<FName, FString>& P) { Reg(this)->UnregisterCellObject(Id); Reg(this)->RegisterCellObject(Record(Id, Class, TEXT("Interactable"), FTransform(Course, Track(X, Y)), P)); };
    const TArray<FThing> Things = {
        {TEXT("Предмет на земле"), 0, 0, 0, [Item] { return Item->IsValid() ? (*Item)->GetInteractionPoint((*Item)->GetActorLocation()) : FVector::ZeroVector; }, [this, Item] { if (Item->IsValid()) (*Item)->Destroy(); *Item = AObolonPickup::DropItem(Me(), TEXT("Bandage"), 1); if (Item->IsValid()) (*Item)->SetActorLocation(Track(0, 0, .05)); }},
        {TEXT("Предмет на высоте груди"), 0, 0, 0, [Item] { return Item->IsValid() ? (*Item)->GetInteractionPoint((*Item)->GetActorLocation()) : FVector::ZeroVector; }, [this, Item] { if (Item->IsValid()) (*Item)->Destroy(); *Item = AObolonPickup::DropItem(Me(), TEXT("Bandage"), 1); if (Item->IsValid()) (*Item)->SetActorLocation(Track(0, 0, 1.15)); }},
        {TEXT("Щит"), 10, 0, .3f, [ActorAt] { return ActorAt(Panel, 110); }, [Build] { Build(Panel, AObolonSwitch::StaticClass(), 10, 0, {{TEXT("Mesh"), TEXT("/Game/Obolon/Props/ScooterParking/SM_ScooterDock_Cabinet")}, {TEXT("Type"), TEXT("Switch")}, {TEXT("Name"), TEXT("Щит")}, {TEXT("On"), TEXT("0")}}); }},
        {TEXT("Ящик"), 16, 0, 1, [ActorAt] { return ActorAt(Box, 30); }, [Build] { Build(Box, AObolonLootContainer::StaticClass(), 16, 0, {{TEXT("Mesh"), TEXT("/Game/Obolon/Interiors/Furniture/Industrial/SM_Ind_Crate")}, {TEXT("Items"), TEXT("Bandage:1")}, {TEXT("Name"), TEXT("Ящик")}}); }},
        {TEXT("Дверь"), 22, 0, 0, [ActorAt] { return ActorAt(Door, 105); }, [Build] { Build(Door, AObolonDoor::StaticClass(), 22, 0, {{TEXT("Mesh"), TEXT("/Game/Obolon/Interiors/Architecture/Doors/SM_Door_Veneer")}, {TEXT("Name"), TEXT("Дверь")}}); }},
    };
    for (const FThing& G : Things) for (const float Off : {180.f, 115.f, -115.f, 0.f})
    {
        const FString N = FString::Printf(TEXT("%s, %s: "), G.Name, Off == 0 ? TEXT("лицом") : Off == 180 ? TEXT("спиной") : Off > 0 ? TEXT("предмет слева сзади") : TEXT("предмет справа сзади"));
        const TSharedRef<FTurnSeen> S = MakeShared<FTurnSeen>();
        Then([this, G, Put] { Put(G.X - 1.05, G.Y); G.Make(); }, [](float T) { return T > .45f; });
        Then([Stand, S, G, Off] { Stand(S, G.At(), Off); }, [](float T) { return T > .25f; });
        Then([this, S] { S->View = float(Me()->GetViewRotation().Yaw); Key(EKeys::E, true); }, [this, S, Look](float T) { Look(S, T); return (S->When >= 0 && T > S->When + .8f) || T > 4; });
        Then([this, S, N, G, Off, Tell, Clean]
        {
            ReleaseAll();
            AObolonPlayer::Get(this)->ClosePanel();
            const int32 Did = Me()->Interaction->GetCompleted() - S->Before;
            Check(N + TEXT("лицом к предмету, рука не сквозь тело"), Did == 1 && Clean(*S) && S->Mid < 52 && S->Last < 52 && (Off != 0 || S->When < .05f + G.Hold + .8f * (G.Hold > 0)) && (G.Hold > 0 || S->When < .5f), FString::Printf(TEXT("выполнено %d; %s"), Did, *Tell(*S)));
        }, [](float T) { return T > .2f; });
    }

    // ---- На ходу: бежит мимо предмета. Действие сразу, скорость та же, рука не уходит за спину.
    for (const TCHAR Way : {TEXT('W'), TEXT('S'), TEXT('D')})
    {
        const TSharedRef<FTurnSeen> S = MakeShared<FTurnSeen>();
        const FThing G = Things[1];
        const FKey K = Way == 'W' ? EKeys::W : Way == 'S' ? EKeys::S : EKeys::D;
        Then([this, G, Put, Way] { Put(Way == 'W' ? -4.2 : Way == 'S' ? -.4 : -1, Way == 'S' ? 0 : .5); G.Make(); }, [](float T) { return T > .45f; });
        // Камера держит предмет, герой бежит: вперёд, спиной от него и боком.
        Then([this, S, G, K, Stand] { Stand(S, G.At(), 0); Key(K, true); }, [this, S, G, K, Look](float T)
        {
            const FVector At = S->Point;
            const bool bClose = FVector::Dist2D(Me()->GetActorLocation(), At) < 130;
            if (S->When < 0) { const FRotator To = (At - Me()->CameraArm->GetPivot(Me()->GetViewRotation())).Rotation(); Me()->ViewFrom(float(To.Yaw)); FRotator C = PC->GetControlRotation(); C.Pitch = To.Pitch; PC->SetControlRotation(C); }
            S->View = float(Me()->GetViewRotation().Yaw);
            if ((bClose || K == EKeys::S) && T > .2f && !Held.Contains(EKeys::E)) { S->Before = Me()->Interaction->GetCompleted(); S->Slow = 1e6; S->Arm = 1e6; S->Pace = Me()->GetVelocity().Size2D(); S->First = T; Key(EKeys::E, true); }
            if (Held.Contains(EKeys::E)) Look(S, T); 
            return (S->When >= 0 && T > S->When + .7f) || T > 4;
        });
        Then([this, S, Way, Tell]
        {
            ReleaseAll();
            const int32 Did = Me()->Interaction->GetCompleted() - S->Before;
            const float Late = S->When - S->First;
            S->First = 0;
            Check(FString::Printf(TEXT("На бегу, клавиша %c: взял сразу, скорость та же, рука не сквозь тело"), Way), Did == 1 && Late < .05f && S->Arm > 9 && S->Slow > S->Pace - 40, FString::Printf(TEXT("выполнено %d через %.2f с, скорость %.0f и не ниже %.0f; %s"), Did, Late, S->Pace, S->Slow, *Tell(*S)));
        }, [](float T) { return T > .6f; });
    }

    // ---- Чехол у седла: убрать и достать, E и из панели. Потом посадка спиной к лошади и к самокату.
    for (const float Size : {.92f, 1.f, 1.08f})
    {
        const FString N = FString::Printf(TEXT("Рост %.2f: "), Size);
        const TSharedRef<FTurnSeen> S = MakeShared<FTurnSeen>();
        auto Mouth = [Mare] { return Mare()->GetCase()->GetComponentTransform().TransformPosition(FVector(-32, 44, -30)); };
        auto Busy = [this, S, Look, Mare](float T) { Look(S, T); return T > 7 || (T > .5f && Mare() && !Mare()->GetCase()->IsBusy()); };
        Then([this, Size, Put, Course]
        {
            Reg(this)->UnregisterCellObject(Horse);
            Reg(this)->RegisterCellObject(Record(Horse, AObolonHorseCharacter::StaticClass(), UObolonMountSubsystem::Category, FTransform(Course, Track(-20, 0, 1)), {{TEXT("Size"), FString::SanitizeFloat(Size)}}));
            ObolonCarryWear(Me(), {}, {TEXT("AK47")}, {});
            Me()->Arsenal->EquipInstance(FGuid(Me()->Arsenal->GetSlots()[0].Item.InstanceID));
            Put(-20.35, 1.25);
        }, [](float T) { return T > 1.2f; });
        for (const float Off : {180.f, 110.f, -110.f, 0.f}) for (const bool bPut : {true, false})
        {
            const FString What = FString(bPut ? TEXT("убирает в чехол, ") : TEXT("достаёт из чехла, ")) + (Off == 0 ? TEXT("стоял лицом") : Off == 180 ? TEXT("стоял спиной") : Off > 0 ? TEXT("чехол слева сзади") : TEXT("чехол справа сзади"));
            Then([S, Stand, Mouth, Off, Mare, Put] { Put(-20.35, 1.25); if (Mare()) Stand(S, Mouth(), Off); }, [](float T) { return T > .3f; });
            Then([this, S] { S->View = float(Me()->GetViewRotation().Yaw); Key(EKeys::E, true); }, Busy);
            Then([this, N, What, S, bPut, Mare, Tell, Clean]
            {
                ReleaseAll();
                const bool bIn = Mare() && !Mare()->GetCase()->IsEmpty(), bHand = Me()->Arsenal->GetHandWeapon() && Me()->HoldsThing();
                Check(N + What, bIn == bPut && bHand != bPut && Clean(*S) && S->Gun > 9 && S->Last < 32 && !PC->IsMoveInputIgnored(), FString::Printf(TEXT("в чехле %s, в руках %s; %s"), YesNo(bIn), YesNo(bHand), *Tell(*S)));
            }, [](float T) { return T > .25f; });
        }
        // Автомат за спиной: снимает и убирает, строка панели.
        Then([this, S, Stand, Mouth, Put] { Me()->Arsenal->EquipSpecial(nullptr); Put(-20.35, 1.25); }, [](float T) { return T > 1; });
        Then([S, Stand, Mouth] { Stand(S, Mouth(), 180); }, [](float T) { return T > .3f; });
        Then([this] { Key(EKeys::RightMouseButton, true); }, [](float T) { return T > .3f; });
        Then([this, S]
        {
            const TArray<FObolonCardAction>& A = Me()->Interaction->GetCard().Actions;
            S->View = float(Me()->GetViewRotation().Yaw);
            Me()->Interaction->PickCard(A.IndexOfByPredicate([](const FObolonCardAction& X) { return X.Id == TEXT("Case"); }));
        }, Busy);
        Then([this, N, S, Mare, Tell, Clean]
        {
            ReleaseAll();
            Check(N + TEXT("со спины в чехол из панели, стоял спиной"), Mare() && !Mare()->GetCase()->IsEmpty() && Clean(*S) && S->Gun > 9 && S->Last < 32, Tell(*S));
        }, [](float T) { return T > .25f; });
        // Садится: к началу посадки уже лицом к лошади. Без оружия, чтобы E не досталось чехлу.
        Then([this, Mare] { if (Mare()) Mare()->GetCase()->SetItem(FObolonWeaponInstance()); ObolonCarryWear(Me(), {}, {}, {}); }, [](float T) { return T > .3f; });
        for (const double Side : {-1.3, 1.3})
        {
            Then([this, S, Stand, Mare, Put, Side] { Put(-20, Side); if (Mare()) Stand(S, Mare()->GetActorLocation() + FVector(0, 0, 10), 180); }, [](float T) { return T > .35f; });
            Then([this, S] { S->View = float(Me()->GetViewRotation().Yaw); Key(EKeys::E, true); }, [this, S, Look](float T) { Look(S, T); return T > 5 || Me()->Mount->IsMounted(); });
            Then([this, N, S, Side, Tell] { Check(N + (Side < 0 ? TEXT("садится слева") : TEXT("садится справа")) + TEXT(", стоял спиной"), Me()->Mount->IsMounted() && S->Last < 25 && S->Spin < 620, Tell(*S)); ReleaseAll(); Me()->Mount->TryDismount(); }, [this](float T) { return (T > .5f && Me()->Mount->IsOnFoot()) || T > 6; });
        }
    }
    const TSharedRef<FTurnSeen> S = MakeShared<FTurnSeen>();
    Then([this, Course, Put]
    {
        Reg(this)->UnregisterCellObject(Horse);
        Reg(this)->RegisterCellObject(Record(Scooter, AObolonScooterPawn::StaticClass(), UObolonMountSubsystem::Category, FTransform(Course, Track(-30, 0, .3)), {}));
        Put(-30, -1.1);
    }, [](float T) { return T > 1.2f; });
    Then([this, S, Stand] { if (const AActor* A = Reg(this)->GetCellObjectActor(Scooter)) Stand(S, A->GetActorLocation() + FVector(0, 0, 25), 180); }, [](float T) { return T > .3f; });
    Then([this, S] { S->View = float(Me()->GetViewRotation().Yaw); Key(EKeys::E, true); }, [this, S, Look](float T) { Look(S, T); return T > 5 || Me()->Mount->IsMounted(); });
    Then([this, S, Tell] { Check(TEXT("Самокат: садится, стоял спиной"), Me()->Mount->IsMounted() && S->Last < 25 && S->Spin < 620, Tell(*S)); ReleaseAll(); Me()->Mount->TryDismount(); }, [this](float T) { return (T > .5f && Me()->Mount->IsOnFoot()) || T > 6; });
    Then([this] { for (const FName Id : {Scooter, Panel, Box, Door}) Reg(this)->UnregisterCellObject(Id); }, Now);
}
