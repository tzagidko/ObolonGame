// Проверка панели на ПКМ, доверия лошади, ремонта самоката и фар машины. Описание: Docs/Interaction/ActionCard.md, Docs/Architecture/HorseTrust.md.
// Часть проверки города: Tools\MeasureJump.ps1 -City -Only Card, отчёт Saved/CityProbe_Card.txt.
#include "ObolonProbeStands.h"
#include "ObolonHorseMind.h"
#include "ObolonInteraction.h"
#include "ObolonInventory.h"
#include "ObolonRider.h"
#include "ObolonScabbard.h"
#include "ObolonStats.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "ActiveSound.h"
#include "AudioDevice.h"
#include "AudioThread.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Sound/SoundBase.h"

void ObolonCarryWear(AObolonCharacter* Man, const TArray<FName>& Gear, const TArray<FString>& Ids, const TArray<FName>& Mods);

namespace ObolonProbeCard
{
    /**
     * Суставы руки, градусы. Back — кисть отогнута назад, к ладони со знаком минус; Lean — вбок, к большому пальцу или мизинцу;
     * Twist — разворот предплечья от положения «большой палец к плечу»; Elbow — сгиб локтя; Rise — локоть выше плеча.
     */
    struct FArm
    {
        double Back = 0, Lean = 0, Twist = 0, Elbow = 0, Rise = -90;
        /** Запоминает самое большое отклонение каждого сустава. */
        void Add(const FArm& A)
        {
            auto Far = [](double& To, double V) { if (FMath::Abs(V) > FMath::Abs(To)) To = V; };
            Far(Back, A.Back); Far(Lean, A.Lean); Far(Twist, A.Twist);
            Elbow = FMath::Max(Elbow, A.Elbow);
            Rise = FMath::Max(Rise, A.Rise);
        }
        /** Так может согнуться живая рука. */
        bool IsHuman(double MostBack, double MostLean, double MostTwist) const { return FMath::Abs(Back) < MostBack && FMath::Abs(Lean) < MostLean && FMath::Abs(Twist) < MostTwist && Elbow < 135 && Rise < 0; }
        FString Tell() const { return FString::Printf(TEXT("кисть назад %.0f°, вбок %.0f°, предплечье %.0f°, локоть %.0f°, плечо %.0f°"), Back, Lean, Twist, Elbow, Rise); }
    };
    /** Что видно за одно поглаживание или кормление. */
    struct FSeen { FString Note; double Hand = 1e6, Deep = 0, Lips = 1e6, Nod = 0, Side = 0, Chew = 0, Jump = 0; FVector Was = FVector::ZeroVector; bool bTouched = false; FArm On[2], Way; bool bHand[2] = {}; int32 Loud = 0; double Since = 0; };
    static FArm ArmOf(const AObolonCharacter* Who, int32 S)
    {
        using R = FObolonRiderRig;
        const UObolonRiderFigure* F = Who->GetFigure();
        const int32 K = S * R::Side;
        const FVector Upper = (F->GetJoint(R::LowerArm + K) - F->GetJoint(R::UpperArm + K)).GetSafeNormal(), Fore = (F->GetJoint(R::Hand + K) - F->GetJoint(R::LowerArm + K)).GetSafeNormal();
        const FQuat Q = F->GetPalm(S).GetRotation();
        const FVector X = Q.GetForwardVector(), Thumb = Q.GetUpVector(), Inner = Q.GetRightVector() * (S ? -1 : 1);
        const FVector Ref = -(Upper - Fore * (Upper | Fore)), Side = Thumb - Fore * (Thumb | Fore);
        auto Deg = [](double A) { return FMath::RadiansToDegrees(A); };
        const double Twist = Deg(FMath::Atan2((Ref ^ Side) | Fore, Ref | Side)) * (S ? 1 : -1);
        FArm A;
        A.Back = Deg(FMath::Atan2(Fore | Inner, Fore | X));
        A.Lean = Deg(FMath::Asin(FMath::Clamp(Fore | Thumb, -1., 1.)));
        A.Twist = Twist;
        A.Elbow = Deg(FMath::Acos(FMath::Clamp(Upper | Fore, -1., 1.)));
        A.Rise = Deg(FMath::Asin(FMath::Clamp(Upper.Z, -1., 1.)));
        return A;
    }
    /** Сколько таких звуков движок играет сейчас. −1 — проверка идёт без звука: слышно только с ключом -Sound. */
    static int32 Playing(UWorld* World, FName Sound)
    {
        FAudioDevice* Device = World->GetAudioDeviceRaw();
        if (!Device) return -1;
        // Уши ставит окно, а его нет: без этого слушатель стоит в начале города, и петли рядом с героем для движка не слышны.
        if (const APawn* Hero = World->GetFirstPlayerController()->GetPawn()) Device->SetListener(World, 0, Hero->GetActorTransform(), 0);
        int32 N = 0;
        FAudioThread::RunCommandOnAudioThread([Device, Sound, &N] { for (const FActiveSound* A : Device->GetActiveSounds()) N += A->GetSound() && A->GetSound()->GetFName() == Sound; });
        FAudioCommandFence Fence;
        Fence.BeginFence();
        Fence.Wait();
        return N;
    }
    static int32 RowOf(const FObolonCard& C, FName Id) { return C.Actions.IndexOfByPredicate([Id](const FObolonCardAction& A) { return A.Id == Id; }); }
    static FString Rows(const FObolonCard& C)
    {
        FString S = C.Name.ToString() + TEXT(" | ") + C.About.ToString() + TEXT(" | ") + C.State.ToString() + TEXT(" |");
        for (const FObolonCardAction& A : C.Actions) S += TEXT(" ") + A.Text.ToString() + (A.Why.IsEmpty() ? FString() : TEXT(" (") + A.Why.ToString() + TEXT(")")) + TEXT(";");
        return S;
    }
    static bool IsCyrillic(const FString& S) { for (const TCHAR C : S) if (C >= 0x400 && C < 0x500) return true; return false; }
}

void AObolonProbe::AddCardChecks()
{
    using namespace ObolonProbeStand;
    using namespace ObolonProbeCard;
    static const FName Eats(TEXT("S_HorseEat")), Horse(TEXT("Test.CardHorse")), Scooter(TEXT("Test.CardScooter"));
    const FKey Aim = EKeys::RightMouseButton;
    const FRotator Course(0, -89, 0); // вдоль дорожки проверки, см. Track
    auto Now = [](float) { return true; };
    auto Mare = [this] { return Cast<AObolonHorseCharacter>(Reg(this)->GetCellObjectActor(Horse)); };
    auto Board = [this] { return Cast<AObolonScooterPawn>(Reg(this)->GetCellObjectActor(Scooter)); };
    auto Bag = [this] { return AObolonPlayer::Get(this)->Inventory.Get(); };
    auto Card = [this]() -> UObolonInteractionComponent& { return *Me()->Interaction; };
    auto Put = [this](double X, double Y, float Yaw) { Me()->SetActorLocation(Track(X, Y, 1), false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation(FRotator(0, Yaw - 89, 0)); };
    auto Side = [this, Mare] { if (const auto* H = Mare()) Me()->LookAt(H->GetActorLocation() + FVector(0, 0, 10)); }; // смотрит на бок лошади
    /** Держит ПКМ и ждёт, пока панель откроется. */
    auto Open = [this, Aim, Side](bool bHorse = true) { Then([this, Side, bHorse] { if (bHorse) Side(); }, [](float T) { return T > .25f; }); Then([this, Aim] { Key(Aim, true); }, [](float T) { return T > .3f; }); };
    auto Clear = [this] { ReleaseAll(); };
    auto Raze = [this] { if (Walls.Num() > 1) if (AStaticMeshActor* W = Walls.Pop()) W->Destroy(); }; // последнюю стену, пол остаётся

    Then([this, Put]
    {
        Me()->Mount->Abort();
        Brick(-40, 60, -30, 30, 0);
        ObolonCarryWear(Me(), {}, {}, {});
        Me()->Arsenal->EquipSpecial(nullptr);
        Put(0, -2.1, 0);
    }, [](float T) { return T > .8f; });

    for (const float Size : {.92f, 1.f, 1.08f})
    {
        const FString N = FString::Printf(TEXT("Рост %.2f: "), Size);
        const TSharedRef<FSeen> R = MakeShared<FSeen>();
        // Кадр ласки или кормления: где кисть, губы и голова.
        auto Look = [this, R, Mare](float)
        {
            const auto* H = Mare();
            if (!H) return;
            UObolonHorseMind* M = H->GetMind();
            R->bTouched |= M->IsTouching();
            if (!M->IsTouching()) return;
            const FObolonHorseHead Head = M->GetHead();
            R->Nod = FMath::Max(R->Nod, double(Head.Pitch));
            R->Side = FMath::Max(R->Side, double(FMath::Abs(Head.Yaw)));
            R->Chew = FMath::Max(R->Chew, double(Head.Jaw));
            if (M->GetCare() == EObolonHorseCare::Feed) R->Loud = FMath::Max(R->Loud, Playing(GetWorld(), Eats));
            if (const double Off = FVector::Dist(M->GetMuzzle(), M->GetPalm() + FVector(0, 0, 5)); Off < R->Lips)
            {
                R->Lips = Off;
                const FTransform At(FRotator(0, H->GetActorRotation().Yaw, 0), H->GetSeat()->GetGround());
                R->Note = FString::Printf(TEXT("губы %s, ладонь %s, герой %s, голова %.0f°/%.0f°"), *At.InverseTransformPosition(M->GetMuzzle()).ToCompactString(), *At.InverseTransformPosition(M->GetPalm()).ToCompactString(), *At.InverseTransformPosition(Me()->GetFeet()).ToCompactString(), Head.Yaw, Head.Pitch);
            }
            const FVector Hand = M->GetPalm();
            if (!R->Was.IsZero()) R->Jump = FMath::Max(R->Jump, FVector::Dist(Hand, R->Was));
            R->Was = Hand;
            const auto* F = Me()->GetFigure();
            const int32 S = FVector::Dist(F->GetPalm(0).GetLocation(), Hand) < FVector::Dist(F->GetPalm(1).GetLocation(), Hand) ? 0 : 1;
            if (FVector::Dist(F->GetPalm(S).GetLocation(), Hand) < 1) { R->On[S].Add(ArmOf(Me(), S)); R->bHand[S] = true; }
            else R->Way.Add(ArmOf(Me(), S));
            for (const int32 K : {int32(FObolonRiderRig::Hand), int32(FObolonRiderRig::HandR)}) R->Hand = FMath::Min(R->Hand, FVector::Dist(ObolonProbe::Bone(Me(), K), Hand));
        };
        auto Done = [this, Mare, Look](float T) { Look(T); const auto* H = Mare(); return !H || T > 16 || (T > .6f && H->GetMind()->GetCare() == EObolonHorseCare::None && !Me()->GetCaring()); };

        Then([this, Size, Put, Bag, Course]
        {
            Reg(this)->UnregisterCellObject(Horse);
            Reg(this)->RegisterCellObject(Record(Horse, AObolonHorseCharacter::StaticClass(), UObolonMountSubsystem::Category, FTransform(Course, Track(0, 0, 1)), {{TEXT("Size"), FString::SanitizeFloat(Size)}, {TEXT("Name"), TEXT("Искра")}, {TEXT("Breed"), TEXT("Гуцульская")}}));
            Put(0, -2.1, 90);
            for (const TCHAR* F : {TEXT("Apple"), TEXT("Carrot"), TEXT("Bread")}) { while (Bag()->Has(F) > 0) Bag()->Remove(F); }
        }, [](float T) { return T > 1.2f; });
        Open();
        Then([this, N, Card]
        {
            const FObolonCard& C = Card().GetCard();
            Check(N + TEXT("панель: кличка, порода, доверие и действия"), Card().IsCardOpen() && C.Name.ToString() == TEXT("Искра") && C.About.ToString().Contains(TEXT("Гуцульская")) && C.Pips == 0 && RowOf(C, TEXT("Pat")) == 0 && RowOf(C, TEXT("Feed")) == 1 && RowOf(C, TEXT("Mount")) == 2 && RowOf(C, TEXT("Case")) == 3 && RowOf(C, TEXT("Alternate")) < 0, Rows(C));
            const int32 F = RowOf(C, TEXT("Feed"));
            Check(N + TEXT("без корма накормить нельзя"), C.Actions.IsValidIndex(F) && !C.Actions[F].Why.IsEmpty() && !Card().PickCard(F) && Card().IsCardOpen() && Card().GetCardShake() > 0, C.Actions.IsValidIndex(F) ? C.Actions[F].Why.ToString() : FString());
            Key(EKeys::One, true);
        }, [this, Look, Done](float T) { if (T > .1f) { Key(EKeys::One, false); Key(EKeys::RightMouseButton, false); } return Done(T); });
        Then([this, N, R, Mare, Clear]
        {
            const auto* H = Mare();
            Check(N + TEXT("погладил: ладонь на шее, лошадь отвечает головой"), R->bTouched && R->Hand < 14 && R->Nod > 5 && R->Side > 10 && R->Jump < 12, FString::Printf(TEXT("кисть от точки на шее %.1f см, кивок %.0f°, поворот %.0f°, рывок ладони %.1f см"), R->Hand, R->Nod, R->Side, R->Jump));
            Check(N + TEXT("гладит левой: рука не вывернута"), R->bHand[0] && !R->bHand[1] && R->On[0].IsHuman(60, 30, 90) && R->Way.IsHuman(60, 60, 90), R->On[0].Tell() + TEXT("; по дороге ") + R->Way.Tell());
            Check(N + TEXT("доверие выросло до 1"), H && H->GetMind()->GetTrust() == 1, FString::FromInt(H ? H->GetMind()->GetTrust() : -1));
            Clear();
            *R = FSeen();
        }, Now);
        Then([Put] { Put(0, 2.1, -90); }, [](float T) { return T > .4f; }); // теперь с другого бока, другой рукой
        Open();
        Then([Card] { Card().PickCard(RowOf(Card().GetCard(), TEXT("Pat"))); }, Done);
        Then([this, N, R, Mare, Bag, Clear]
        {
            const auto* H = Mare();
            Check(N + TEXT("с другого бока гладит правой: рука не вывернута"), R->bHand[1] && !R->bHand[0] && R->On[1].IsHuman(60, 30, 90) && R->Way.IsHuman(60, 60, 90), R->On[1].Tell() + TEXT("; по дороге ") + R->Way.Tell());
            Check(N + TEXT("второй раз за сутки гладит, но доверие то же"), R->bTouched && H && H->GetMind()->GetTrust() == 1, FString::FromInt(H ? H->GetMind()->GetTrust() : -1));
            Clear();
            *R = FSeen();
        }, Now);
        // Пошёл, когда рука ещё поднималась: ладонь возвращается к телу без рывка.
        Open();
        Then([Card] { Card().PickCard(RowOf(Card().GetCard(), TEXT("Pat"))); }, [this, R, Mare](float T)
        {
            const auto* H = Mare();
            if (!H) return true;
            const FVector Hand = Me()->GetActorTransform().InverseTransformPosition(Me()->GetFigure()->GetPalm(1).GetLocation());
            if (R->bTouched) R->Jump = FMath::Max(R->Jump, FVector::Dist(Hand, R->Was));
            R->Was = Hand;
            if (H->GetMind()->IsTouching() && !R->bTouched) { R->bTouched = true; R->Nod = T; }
            if (R->bTouched && T > R->Nod + .25) Key(EKeys::W, true);
            return T > 16 || (R->bTouched && T > R->Nod + .4 && !Me()->GetCaring());
        });
        Then([this, N, R, Mare, Bag, Clear, Put]
        {
            const auto* H = Mare();
            Check(N + TEXT("пошёл посреди ласки: рука вернулась без рывка"), R->bTouched && R->Jump < 12 && H && !H->GetMind()->IsBusy(), FString::Printf(TEXT("рывок ладони %.1f см"), R->Jump));
            Clear();
            *R = FSeen();
            Put(0, 2.1, -90);
            Bag()->Add(TEXT("Apple"), 2);
        }, [](float T) { return T > .4f; });
        Open();
        Then([this, N, Card]
        {
            const FObolonCard& C = Card().GetCard();
            const int32 F = RowOf(C, TEXT("Feed"));
            Check(N + TEXT("с яблоком накормить можно"), C.Actions.IsValidIndex(F) && C.Actions[F].Why.IsEmpty(), Rows(C));
            Card().PickCard(F);
        }, Done);
        Then([this, N, R, Mare, Bag, Clear]
        {
            const auto* H = Mare();
            Check(N + TEXT("ест с ладони: губы у руки, жуёт, яблоко ушло"), R->bTouched && R->Lips < 10 && R->Chew > 4 && Bag()->Has(TEXT("Apple")) == 1, FString::Printf(TEXT("губы от ладони %.1f см, рот до %.1f°, яблок осталось %d, рывок ладони %.1f см; %s"), R->Lips, R->Chew, Bag()->Has(TEXT("Apple")), R->Jump, *R->Note));
            Check(N + TEXT("кормит: рука не вывернута"), R->bHand[1] && R->On[1].IsHuman(60, 35, 120), R->On[1].Tell());
            Check(N + TEXT("доверие 2"), H && H->GetMind()->GetTrust() == 2, FString::FromInt(H ? H->GetMind()->GetTrust() : -1));
            Clear();
            if (!H) return;
            FObolonCellObjectState Kept, Bare;
            H->SaveCellState(Kept);
            Mare()->LoadCellState(Bare);
            const int32 Empty = H->GetMind()->GetTrust();
            Mare()->LoadCellState(Kept);
            Check(N + TEXT("доверие хранится с лошадью, старая запись открывается"), Empty == 0 && H->GetMind()->GetTrust() == 2, FString::Printf(TEXT("старая запись %d, новая %d"), Empty, H->GetMind()->GetTrust()));
        }, [](float T) { return T > .4f; });
        // Жевание стихает: доела сама — и герой ушёл, пока она жевала. Звук идёт по настоящему времени, а не по времени проверки.
        for (const bool bLeft : {false, true})
        {
            if (bLeft)
            {
                Then([Put, R] { Put(0, 2.1, -90); *R = FSeen(); }, [](float T) { return T > .4f; });
                Open();
                Then([Card] { Card().PickCard(RowOf(Card().GetCard(), TEXT("Feed"))); }, [this, R, Look, Mare](float T)
                {
                    Look(T);
                    if (R->Chew > 6.5 && R->Nod <= 90) R->Nod = 100 + T; // уже жуёт
                    if (R->Nod > 90 && T > R->Nod - 100 + .5) Key(EKeys::W, true);
                    return T > 16 || (R->Nod > 90 && T > R->Nod - 100 + .8 && !Me()->GetCaring());
                });
            }
            Then([Clear, R] { Clear(); R->Since = FPlatformTime::Seconds(); }, [this, R](float) { return Playing(GetWorld(), Eats) <= 0 || FPlatformTime::Seconds() > R->Since + 3; });
            Then([this, N, R, bLeft]
            {
                const int32 Left = Playing(GetWorld(), Eats);
                Check(N + (bLeft ? TEXT("ушёл, пока лошадь жуёт: звук стих") : TEXT("доела: звук стих")), Left < 0 || (R->Loud == 1 && Left == 0), Left < 0 ? FString(TEXT("проверка без звука, нужен ключ -Sound")) : FString::Printf(TEXT("пока ела, играло %d, осталось %d, через %.1f с"), R->Loud, Left, FPlatformTime::Seconds() - R->Since));
            }, Now);
        }
        // Чехол справа, посадка из панели.
        Then([this, Put] { ObolonCarryWear(Me(), {}, {TEXT("AK47")}, {}); Me()->Arsenal->EquipSpecial(nullptr); Put(-.35, 1.25, -90); }, [](float T) { return T > .8f; });
        Open();
        Then([this, N, Card]
        {
            const FObolonCard& C = Card().GetCard();
            const int32 F = RowOf(C, TEXT("Case"));
            Check(N + TEXT("чехол в панели"), C.Actions.IsValidIndex(F) && C.Actions[F].Why.IsEmpty(), Rows(C));
            Card().PickCard(F);
        }, [this, Mare](float T) { return T > 5 || (T > .6f && Mare() && !Mare()->GetCase()->IsBusy()); });
        Then([this, N, Mare, Clear] { Check(N + TEXT("автомат лежит в чехле"), Mare() && !Mare()->GetCase()->IsEmpty(), TEXT("")); Clear(); }, Now);
        Open();
        Then([this, Card] { Card().PickCard(RowOf(Card().GetCard(), TEXT("Mount"))); }, [this](float T) { return T > 6 || (T > .5f && Me()->Mount->IsMounted()); });
        Then([this, N, Clear] { Check(N + TEXT("сел из панели"), Me()->Mount->IsMounted(), TEXT("")); Clear(); Me()->Mount->TryDismount(); }, [this](float T) { return (T > .5f && Me()->Mount->IsOnFoot()) || T > 6; });
    }

    // ---- Когда ПКМ остаётся прицелом: оружие в руках, только что ранен, стена между ними, далеко, рядом дерётся охрана.
    Then([this, Put] { Put(0, -2.1, 90); ObolonCarryWear(Me(), {}, {TEXT("AK47")}, {}); Me()->Arsenal->EquipInstance(FGuid(Me()->Arsenal->GetSlots()[0].Item.InstanceID)); }, [this](float T) { return T > .8f && Me()->Arsenal->GetEquipLeft() <= 0; });
    Open();
    Then([this, Card, Clear] { Check(TEXT("Оружие в руках: у лошади ПКМ — прицел, панели нет"), !Card().IsCardOpen() && Me()->Arsenal->IsAiming(), TEXT("")); Clear(); Me()->Arsenal->EquipSpecial(nullptr); }, [](float T) { return T > .8f; });
    Then([this] { Me()->Stats->Damage(5); }, [](float T) { return T > .2f; });
    Open();
    Then([this, Card, Clear] { Check(TEXT("Только что ранен: ПКМ — блок, панели нет"), !Card().IsCardOpen(), TEXT("")); Clear(); }, [](float T) { return T > 4.2f; });
    Then([this] { if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) All->Report(Me(), 100, EObolonAlert::Alarmed); }, Now);
    Open();
    Then([this, Card, Clear] { Check(TEXT("Рядом дерётся охрана: ПКМ — блок, панели нет"), !Card().IsCardOpen(), TEXT("")); Clear(); if (auto* All = GetWorld()->GetSubsystem<UObolonStealthSubsystem>()) All->Forget(Me()); }, Now);
    Then([this, Course] { Prop(TEXT("Cube"), Track(0, -1.35, 1.4) - FVector(0, 0, 5000), FVector(300, 10, 280), Course); }, [](float T) { return T > .2f; });
    Open();
    Then([this, Card, Clear, Raze] { Check(TEXT("За стеной панель не открывается"), !Card().IsCardOpen(), Card().TellCard()); Clear(); Raze(); }, [](float T) { return T > .2f; });
    Then([Put] { Put(0, -4.6, 90); }, [](float T) { return T > .3f; });
    Open();
    Then([this, Card, Clear] { Check(TEXT("Дальше трёх метров панель не открывается"), !Card().IsCardOpen(), TEXT("")); Clear(); }, Now);

    // ---- Панель открыта: мир идёт, герой шагает, отпустил кнопку, стена выросла или отошёл — закрылась.
    const TSharedRef<TArray<double>> V = MakeShared<TArray<double>>();
    V->SetNumZeroed(4);
    Then([Put] { Put(0, -2.1, 90); }, [](float T) { return T > .4f; });
    Open();
    Then([this, Card] { UE_LOG(LogTemp, Display, TEXT("Панель перед шагом: %s"), *Card().TellCard()); }, Now);
    Then([this, V] { (*V)[0] = GetWorld()->GetTimeSeconds(); (*V)[2] = FPlatformTime::Seconds(); Key(EKeys::D, true); Key(EKeys::LeftShift, true); }, [this, V](float T) { (*V)[1] = FMath::Max((*V)[1], Me()->GetVelocity().Size2D()); return T > .7f; });
    Then([this, V, Card]
    {
        Check(TEXT("С панелью герой идёт шагом, время не стоит"), Card().IsCardOpen() && (*V)[1] > 40 && (*V)[1] < 220 && GetWorld()->GetTimeSeconds() - (*V)[0] > .5, FString::Printf(TEXT("скорость %.0f см/с; %s"), (*V)[1], *Card().TellCard()));
        Key(EKeys::D, false); Key(EKeys::LeftShift, false); Key(EKeys::RightMouseButton, false);
    }, [](float T) { return T > .2f; });
    Then([this, Card] { Check(TEXT("Отпустил ПКМ — панель закрылась"), !Card().IsCardOpen(), TEXT("")); ReleaseAll(); }, Now);
    Then([Put] { Put(0, -2.1, 90); }, [](float T) { return T > .4f; });
    Open();
    Then([this, V, Card, Course] { (*V)[3] = Card().IsCardOpen(); Prop(TEXT("Cube"), Track(0, -1.35, 1.4) - FVector(0, 0, 5000), FVector(300, 10, 280), Course); }, [](float T) { return T > .3f; });
    Then([this, V, Card, Clear, Raze] { Check(TEXT("Стена выросла между ними — панель закрылась"), (*V)[3] && !Card().IsCardOpen(), FString::Printf(TEXT("была открыта %.0f; %s"), (*V)[3], *Card().TellCard())); Clear(); Raze(); }, [](float T) { return T > .2f; });

    // ---- Доверие: свист и испуг.
    Then([this, Mare, Put] { if (auto* H = Mare()) H->GetMind()->SetTrust(1); Put(-26, 0, 0); }, [](float T) { return T > .4f; });
    Then([this] { Key(EKeys::U, true); }, [](float T) { return T > 1.5f; });
    Then([this, Mare] { Check(TEXT("Доверие 1: на свист не идёт"), Mare() && Mare()->GetMind()->GetGoing() == UObolonHorseMind::EGoing::None, TEXT("")); ReleaseAll(); if (Mare()) Mare()->GetMind()->SetTrust(2); }, Now);
    Then([this] { Key(EKeys::U, true); }, [this, Mare](float T) { if (T > .2f) Key(EKeys::U, false); return T > 25 || (T > 1.5f && Mare() && !Mare()->GetMind()->IsBusy()); });
    Then([this, Mare]
    {
        const double Off = Mare() ? FVector::Dist2D(Mare()->GetSeat()->GetGround(), Me()->GetFeet()) / 100 : 1e3;
        Check(TEXT("Доверие 2: приходит на свист"), Off < 4.5, FString::Printf(TEXT("остановилась в %.1f м"), Off));
        ReleaseAll();
    }, Now);
    for (const int32 Trust : {1, 3})
    {
        Then([this, Mare, V, Trust]
        {
            auto* H = Mare();
            if (!H) return;
            H->GetMind()->SetTrust(Trust);
            H->GetMind()->bFree = true;
            (*V)[0] = H->GetSeat()->GetGround().X;
            (*V)[1] = H->GetSeat()->GetGround().Y;
            ObolonNoise::Make(Me(), H->GetActorLocation() + FVector(-600, 0, 0), 100, TEXT("Shot"));
        }, [](float T) { return T > 5; });
        Then([this, Mare, V, Trust]
        {
            const double Ran = Mare() ? FVector2D::Distance(FVector2D(Mare()->GetSeat()->GetGround()), FVector2D((*V)[0], (*V)[1])) / 100 : 0;
            Check(Trust < 3 ? TEXT("Доверие 1: от выстрела рядом отбегает") : TEXT("Доверие 3: выстрела рядом не боится"), Trust < 3 ? Ran > 6 : Ran < .5, FString::Printf(TEXT("отошла на %.1f м"), Ran));
            if (Mare()) { Mare()->GetMind()->Halt(); Mare()->GetMind()->bFree = false; }
        }, [](float T) { return T > 1; });
    }
    Then([this] { Reg(this)->UnregisterCellObject(Horse); }, Now);

    // ---- Самокат: ремонт из панели.
    Then([this, Put, Bag, Course]
    {
        Reg(this)->RegisterCellObject(Record(Scooter, AObolonScooterPawn::StaticClass(), UObolonMountSubsystem::Category, FTransform(Course, Track(0, 0, 1)), {}));
        Put(0, -1.5, 90);
        while (Bag()->Has(TEXT("Metal")) > 0) Bag()->Remove(TEXT("Metal"));
    }, [](float T) { return T > 1.2f; });
    auto See = [this, Board] { if (const auto* S = Board()) Me()->LookAt(S->GetActorLocation() + FVector(0, 0, 25)); };
    Then([See, Board] { if (Board()) Board()->SetWear(.8f); See(); }, [](float T) { return T > .3f; });
    Then([this, Aim] { Key(Aim, true); }, [](float T) { return T > .3f; });
    Then([this, Card, Bag]
    {
        const FObolonCard& C = Card().GetCard();
        const int32 F = RowOf(C, TEXT("Repair"));
        Check(TEXT("Самокат: износ в панели, без металла не починить"), Card().IsCardOpen() && C.Bar >= 0 && RowOf(C, TEXT("Main")) == 0 && C.Actions.IsValidIndex(F) && !C.Actions[F].Why.IsEmpty(), Card().TellCard() + TEXT(" | ") + Rows(C));
        Bag()->Add(TEXT("Metal"), 5);
    }, [](float T) { return T > .3f; });
    Then([this, Card] { Card().PickCard(RowOf(Card().GetCard(), TEXT("Repair"))); }, [this, Board](float T) { return T > 8 || (Board() && Board()->GetWear() <= 0); });
    Then([this, Board, Bag, Clear]
    {
        const int32 Left = Bag()->Has(TEXT("Metal"));
        Check(TEXT("Самокат: починен, износ ноль, металл ушёл"), Board() && Board()->GetWear() == 0 && Left == 5 - Board()->GetRepairCost(), FString::Printf(TEXT("износ %.2f, металла осталось %d из 5"), Board() ? Board()->GetWear() : -1.f, Left));
        Clear();
    }, Now);
    Then([See, Board] { if (Board()) Board()->SetWear(.8f); See(); }, [](float T) { return T > .3f; });
    Then([this, Aim] { Key(Aim, true); }, [](float T) { return T > .3f; });
    Then([this, Card] { Card().PickCard(RowOf(Card().GetCard(), TEXT("Repair"))); }, [](float T) { return T > 1; });
    Then([this] { Key(EKeys::RightMouseButton, false); }, [](float T) { return T > 4; });
    Then([this, Board, Clear] { Check(TEXT("Самокат: отпустил раньше — не починен"), Board() && Board()->GetWear() > .5f, FString::Printf(TEXT("износ %.2f"), Board() ? Board()->GetWear() : -1.f)); Clear(); Reg(this)->UnregisterCellObject(Scooter); }, Now);

    // ---- Машина: фары.
    Then([this, Put]
    {
        AObolonPawn* Car = City->GetCar();
        if (!Car) return;
        const FVector At = Car->GetActorLocation() - Car->GetActorRightVector() * 210;
        Me()->SetActorLocation(FVector(At.X, At.Y, Car->GetActorLocation().Z + 100), false, nullptr, ETeleportType::TeleportPhysics);
    }, [](float T) { return T > 1.2f; });
    Then([this] { if (City->GetCar()) Me()->LookAt(City->GetCar()->GetActorLocation() + FVector(0, 0, 40)); }, [](float T) { return T > .3f; });
    Then([this, Aim] { Key(Aim, true); }, [](float T) { return T > .3f; });
    Then([this, Card, V] { const FObolonCard& C = Card().GetCard(); (*V)[0] = RowOf(C, TEXT("Lamps")); Check(TEXT("Машина: сесть и фары в панели"), Card().IsCardOpen() && RowOf(C, TEXT("Main")) == 0 && (*V)[0] == 1, Rows(C)); Card().PickCard(int32((*V)[0])); }, [](float T) { return T > .3f; });
    Then([this, Card, Clear] { const FString S = Card().GetCard().State.ToString(); Check(TEXT("Машина: фары зажглись"), S == TEXT("Фары горят"), S); Card().PickCard(RowOf(Card().GetCard(), TEXT("Lamps"))); Clear(); }, Now);

    // ---- Двадцать лошадей города: у каждой своя кличка и порода кириллицей.
    Then([this]
    {
        TSet<FString> All;
        int32 N = 0, Good = 0;
        for (const FObolonMountSpot& S : UObolonMountSubsystem::Get(this)->Spots)
        {
            if (!S.Class.ToString().Contains(TEXT("Horse"))) continue;
            ++N;
            All.Add(S.Name);
            Good += IsCyrillic(S.Name) && IsCyrillic(S.Breed.IsEmpty() ? UObolonHorseMind::BreedFor(S.Size) : S.Breed);
        }
        Check(TEXT("Клички и породы 20 лошадей: свои, кириллицей"), N == 20 && Good == N && All.Num() == N, FString::Printf(TEXT("лошадей %d, с именем и породой %d, разных кличек %d: %s"), N, Good, All.Num(), *FString::Join(All.Array(), TEXT(", "))));
    }, Now);
}
