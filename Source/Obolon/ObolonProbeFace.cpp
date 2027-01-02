// Проверка мимики. Tools\MeasureJump.ps1 -City -Only Face — каналы и кости у всех моделей, таблица состояний, порядок важности,
// плавность, дальность. Снимки каждого состояния: Tools\ArmsShots.ps1 -Only Face. Описание: Docs/Art/Faces.md.
#include "ObolonProbeStands.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonFace.h"
#include "ObolonGuard.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonThrow.h"
#include "ObolonWeapon.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace ObolonProbeFace
{
    struct FMem { TWeakObjectPtr<ACameraActor> Cam; FObolonFaceNow Was; float Jump = 0, Lid = 0; EObolonMood Seen = EObolonMood::Count; TWeakObjectPtr<AObolonGuard> Man; int32 Row = 0; FString Bad; };
    static UObolonFaceComponent* Face(const AActor* A) { return A ? A->FindComponentByClass<UObolonFaceComponent>() : nullptr; }
    /** Камера напротив лица. Away — см, Turn — градусов вокруг головы. */
    static void Watch(FMem& M, APlayerController* PC, const AObolonCharacter* Who, float Away, float Turn = 0)
    {
        if (!M.Cam.IsValid()) { M.Cam = Who->GetWorld()->SpawnActor<ACameraActor>(); M.Cam->GetCameraComponent()->SetFieldOfView(80); M.Cam->GetCameraComponent()->bConstrainAspectRatio = false; }
        const FVector Head = Who->GetActorLocation() + FVector(0, 0, 72), Way = FRotator(0, Who->GetActorRotation().Yaw + Turn, 0).Vector();
        M.Cam->SetActorLocationAndRotation(Head + Way * Away, (-Way).Rotation());
        PC->SetViewTarget(M.Cam.Get());
    }
    /** Наибольшая перемена канала за кадр. */
    static float Step(FMem& M, const FObolonFaceNow& Now)
    {
        float Most = 0;
        for (int32 I = 0; I < ObolonFace::Count; ++I) Most = FMath::Max(Most, FMath::Abs(Now.Weight[I] - M.Was.Weight[I]));
        M.Was = Now;
        return Most;
    }
}
using namespace ObolonProbeFace;

void AObolonProbe::AddFaceChecks()
{
    const TSharedRef<FMem> M = MakeShared<FMem>();
    auto Ready = [this](float T) { return (!City->IsHolding() && T > 1) || Late(T); };
    auto After = [](float S) { return [S](float T) { return T > S; }; };
    auto Now = [](float) { return true; };
    auto Mood = [this] { return Face(Me())->GetMood(); };
    auto Said = [this] { return UObolonFaceComponent::NameOf(Face(Me())->GetMood()).ToString(); };

    Then([this]
    {
        FString Bad;
        for (const TCHAR* N : {TEXT("/Game/Obolon/Mounts/Rider/SK_Rider"), TEXT("/Game/Obolon/NPC/SK_Zhukov"), TEXT("/Game/Obolon/NPC/SK_Yemets"), TEXT("/Game/Obolon/NPC/SK_Karabanov"), TEXT("/Game/Obolon/NPC/SK_Stilko"), TEXT("/Game/Obolon/NPC/SK_Pinchuk"), TEXT("/Game/Obolon/NPC/SK_Boss")})
        {
            const USkeletalMesh* S = LoadObject<USkeletalMesh>(nullptr, N);
            if (!S) { Bad += FString::Printf(TEXT(" нет %s;"), N); continue; }
            int32 Lost = 0;
            const bool bHero = S->FindMorphTarget(ObolonFace::Mark) != nullptr; // у героя формы названы иначе, каналы складываются из них
            if (bHero) Lost += FMath::Abs(S->GetMorphTargets().Num() - 46);
            for (int32 I = 0; I < ObolonFace::Count; ++I)
                if (!bHero) Lost += !S->FindMorphTarget(ObolonFace::NameOf(I));
                else for (const ObolonFace::FShape& Shape : ObolonFace::ShapesOf(I)) Lost += !S->FindMorphTarget(Shape.Name);
            for (const TCHAR* B : {TEXT("jaw"), TEXT("eye_l"), TEXT("eye_r")}) Lost += S->GetRefSkeleton().FindBoneIndex(B) == INDEX_NONE;
            for (const FSkeletalMaterial& Slot : S->GetMaterials()) Lost += !Slot.MaterialInterface || !Slot.MaterialInterface->CheckMaterialUsage_Concurrent(MATUSAGE_MorphTargets);
            if (Lost) Bad += FString::Printf(TEXT(" %s: %d;"), *S->GetName(), Lost);
        }
        Check(TEXT("У всех людей 21 канал, у героя для каждого есть формы; челюсть, глаза и материал для мимики"), Bad.IsEmpty(), Bad.IsEmpty() ? TEXT("7 моделей") : Bad);
        const UDataTable* T = Face(Me())->Table.LoadSynchronous();
        int32 Rows = 0;
        for (int32 I = 0; T && I < int32(EObolonMood::Count); ++I) Rows += T->FindRow<FObolonFaceRow>(UObolonFaceComponent::NameOf(EObolonMood(I)), TEXT("Probe")) != nullptr;
        Check(TEXT("В таблице есть все состояния"), Rows == int32(EObolonMood::Count), FString::Printf(TEXT("%d из %d"), Rows, int32(EObolonMood::Count)));
    }, Now);
    Then([=, this] { City->SetHours(12); City->PlaceOnFoot(Me(), City->GetPlaces()[0], 0); }, Ready);
    Then([=, this] { Watch(*M, PC.Get(), Me(), 150); }, After(1.5f));
    Then([=, this] { Check(TEXT("Спокойный герой: лицо считается с полутора метров, состояние покоя"), Face(Me())->IsAwake() && Mood() == EObolonMood::Calm, Said()); }, Now);

    // Каждое состояние доходит до чисел таблицы без щелчка.
    for (int32 I = 0; I < int32(EObolonMood::Count); ++I)
        Then([=, this] { M->Jump = 0; M->Was = Face(Me())->GetFace(); Face(Me())->Force(EObolonMood(I)); }, [=, this](float T)
        {
            const FObolonFaceNow& F = Face(Me())->GetFace();
            M->Jump = FMath::Max(M->Jump, Step(*M, F));
            const auto* R = Face(Me())->Table.Get() ? Face(Me())->Table->FindRow<FObolonFaceRow>(UObolonFaceComponent::NameOf(EObolonMood(I)), TEXT("Probe")) : nullptr;
            if (!R || T < R->In * 2.5f + .1f) return !R;
            float Off = 0;
            for (int32 K = 0; K < ObolonFace::Count; ++K)
            {
                const FString Full = ObolonFace::NameOf(K).ToString();
                const float* W = R->Channels.Find(FName(*Full));
                if (!W && K < ObolonFace::Pucker) W = R->Channels.Find(FName(*Full.LeftChop(2)));
                const bool bBrow = K == ObolonFace::BrowUpL || K == ObolonFace::BrowUpR;
                Off = FMath::Max(Off, FMath::Abs(F.Weight[K] - (W ? *W : 0)) - (bBrow ? .35f * R->Idle : 0));
            }
            // За кадр канал проходит не больше того, что даёт время перехода: щелчок — это сразу всё.
            const float Allowed = 1.1f * (1 - FMath::Exp(-3 * FMath::Max(.017f, GetWorld()->GetDeltaSeconds()) / FMath::Max(.03f, R->In))) + .02f;
            const auto* Body = Me()->GetFigure()->GetBody();
            Check(FString::Printf(TEXT("Лицо «%s»: каналы у чисел таблицы, без щелчка, модель их получила"), *UObolonFaceComponent::NameOf(EObolonMood(I)).ToString()), Off < .06f && M->Jump <= Allowed && Body && Body->MorphTargetWeights.Num() >= ObolonFace::Count && (R->Channels.IsEmpty() || Body->ActiveMorphTargets.Num() > 0),
                FString::Printf(TEXT("промах %.3f, за кадр не больше %.2f из %.2f, каналов в деле %d"), Off, M->Jump, Allowed, Body ? Body->ActiveMorphTargets.Num() : 0));
            return true;
        });
    Then([=, this] { Face(Me())->Force(EObolonMood::Count); }, After(.6f));

    // Настоящие причины и кто кого важнее.
    Then([=, this] { Me()->Effects->Add(ObolonEffect::Bleeding, TEXT("Probe")); }, After(.3f));
    Then([=, this] { Check(TEXT("Кровотечение — боль"), Mood() == EObolonMood::Pain, Said()); Me()->Arsenal->Equip(0); }, After(1.2f));
    Then([=, this] { Key(EKeys::RightMouseButton, true); }, After(.5f));
    Then([=, this]
    {
        Check(TEXT("Прицеливание важнее боли"), Me()->Arsenal->IsAiming() ? Mood() == EObolonMood::Aim : false, FString::Printf(TEXT("%s, целится %d"), *Said(), Me()->Arsenal->IsAiming()));
        UObolonFaceComponent::Startle(GetWorld(), Me()->GetActorLocation() + FVector(900, 0, 0));
    }, After(.05f));
    Then([=, this] { Check(TEXT("Взрыв рядом важнее прицеливания"), Mood() == EObolonMood::Hit, Said()); }, After(.6f));
    Then([=, this] { Check(TEXT("Гримаса проходит за полсекунды"), Mood() == EObolonMood::Aim, Said()); Key(EKeys::RightMouseButton, false); Me()->Effects->Clear(); }, After(1));
    Then([=, this] { Me()->Stats->SpendStamina(Me()->Stats->MaxStamina * .95f); }, After(.1f));
    Then([=, this] { Check(TEXT("Силы на исходе — запыхался"), Mood() == EObolonMood::Winded, Said()); }, After(.1f));

    // Далеко и со спины — не считает.
    Then([=, this] { Watch(*M, PC.Get(), Me(), 1300); }, After(.3f));
    Then([=, this] { Check(TEXT("Дальше двенадцати метров лицо не считается"), !Face(Me())->IsAwake(), TEXT("13 м")); Watch(*M, PC.Get(), Me(), 150, 180); }, After(.3f));
    Then([=, this] { Check(TEXT("Со спины лицо не считается"), !Face(Me())->IsAwake(), TEXT("1,5 м сзади")); }, Now);

    // Человек аванпоста: тот же код, но без курения и одышки.
    Then([=, this]
    {
        FObolonCellObject O;
        O.ObjectId = TEXT("Probe.Face");
        O.Params = {{TEXT("Npc"), TEXT("Sentry")}, {TEXT("Look"), TEXT("0 0")}};
        O.Transform = FTransform(FRotator(0, 0, 0), Me()->GetActorLocation() + FVector(300, 0, 0));
        AObolonGuard* G = GetWorld()->SpawnActorDeferred<AObolonGuard>(AObolonGuard::StaticClass(), O.Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        G->AutoPossessAI = EAutoPossessAI::Disabled;
        G->Setup(O);
        G->FinishSpawning(O.Transform);
        G->Appear(true);
        M->Man = G;
        Watch(*M, PC.Get(), G, 150);
    }, After(1.5f));
    Then([=, this]
    {
        AObolonGuard* G = M->Man.Get();
        const auto* F = Face(G);
        const UObolonRiderFigure* Fig = G ? G->GetFigure() : nullptr;
        Check(TEXT("У часового лицо живое: 21 канал, покой"), F && F->IsAwake() && F->GetMood() == EObolonMood::Calm && Fig && Fig->CountChannels() == ObolonFace::Count, FString::Printf(TEXT("каналов %d, считается %d"), Fig ? Fig->CountChannels() : 0, F && F->IsAwake()));
        if (G) G->Stats->SpendStamina(G->Stats->MaxStamina * .95f);
    }, After(.2f));
    Then([=, this] { Check(TEXT("Одышки у охраны нет"), Face(M->Man.Get()) && Face(M->Man.Get())->GetMood() == EObolonMood::Calm, TEXT("силы на нуле")); if (M->Man.IsValid()) UGameplayStatics::ApplyDamage(M->Man.Get(), 1000, nullptr, Me(), nullptr); }, After(.6f));
    Then([=, this]
    {
        Check(TEXT("Убитый: лицо мёртвое"), Face(M->Man.Get()) && M->Man->Stats->IsDead() && Face(M->Man.Get())->GetMood() == EObolonMood::Dead, M->Man.IsValid() ? UObolonFaceComponent::NameOf(Face(M->Man.Get())->GetMood()).ToString() : TEXT("нет"));
        if (M->Man.IsValid()) M->Man->Destroy();
        PC->SetViewTarget(Me());
        if (M->Cam.IsValid()) M->Cam->Destroy();
    }, After(.2f));
}
