#include "ObolonMotion.h"
#include "ObolonMount.h"
#include "ObolonWalk.h"
#include "Animation/AnimSequence.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

namespace
{
/** Варианты бега и спринта: доли клипов бега, бега влево и вправо, спринта и разгона. */
struct FRunMix { float Run, Left, Right, Sprint, Start; };
constexpr FRunMix Runs[] = {
    {1, 0, 0, 0, 0},            // ровный
    {.5f, .5f, 0, 0, 0},        // корпус раскрыт влево: левая рука дальше назад и шире
    {.55f, 0, 0, .3f, .15f},    // напористый: руки работают резче
    {.5f, 0, .5f, 0, 0}};       // раскрыт вправо
constexpr FRunMix Sprints[] = {
    {0, 0, 0, 1, 0},
    {0, .2f, 0, .5f, .3f},      // локти выше и шире, как на разгоне
    {.2f, 0, .2f, .6f, 0},      // руки короче
    {0, 0, .1f, .5f, .4f}};
/** Порядок: соседние всегда разные, рядом нет двух одинаковых пар. */
constexpr int32 Order[] = {0, 1, 2, 0, 3, 1, 0, 2, 3, 2, 1, 3};
}

static TAutoConsoleVariable<int32> CVarObolonBodyClips(TEXT("Obolon.BodyClips"), 1, TEXT("Корпус и свободные руки пешего героя: 1 — из записанных клипов, 0 — только расчёт."));

void UObolonMotionComponent::Load()
{
    if (Clips.Num()) return;
    static const TCHAR* Names[] = {TEXT("Mantle_High"), TEXT("Mantle_Low_Left"), TEXT("Mantle_Low_Right"), TEXT("Roll"), TEXT("Idle"), TEXT("Crouch"), TEXT("Walk"), TEXT("Run"), TEXT("Sprint"),
        TEXT("Crouch_Walk"), TEXT("Jump_Run_Left"), TEXT("Jump_Run_Right"), TEXT("Jump_Walk_Left"), TEXT("Jump_Loop"),
        TEXT("Run_Left"), TEXT("Run_Right"), TEXT("Sprint_Start")};
    static_assert(UE_ARRAY_COUNT(Names) == int32(EObolonMotion::Count), "имя у каждого клипа");
    for (const TCHAR* Name : Names)
    {
        const FString Package = FString::Printf(TEXT("/Game/Obolon/Motion/A_%s"), Name);
        UAnimSequence* Clip = FPackageName::DoesPackageExist(Package) ? LoadObject<UAnimSequence>(nullptr, *(Package + TEXT(".A_") + Name)) : nullptr;
        if (!Clip) UE_LOG(LogTemp, Warning, TEXT("Нет клипа %s: движение останется расчётным"), *Package);
#if WITH_EDITOR
        if (Clip) Clip->WaitOnExistingCompression(); // новый клип редактор ещё сжимает, и до конца сжатия поза была бы исходной
#endif
        Clips.Add(Clip);
    }
}

void UObolonMotionComponent::Mix(const FObolonWalk& Walk, float Free, FObolonBodyMix& Out) const
{
    Out = FObolonBodyMix();
    const FObolonWalk::FCarriage& C = Walk.GetCarriage();
    Out.Part = Free * BodyPart * (1 - C.Shuffle) * (1 - C.Slide) * CVarObolonBodyClips.GetValueOnGameThread();
    if (Out.Part < .01f) return;
    Out.Facing = C.Facing;
    auto Add = [&](EObolonMotion What, float Weight, float Time, bool bLoop = true)
    {
        const UAnimSequence* Clip = Get(What);
        if (!Clip || Weight < .005f) return;
        const float Long = Clip->GetPlayLength();
        Out.Parts.Add({Clip, bLoop ? FMath::Fmod(FMath::Max(0.f, Time), Long) : FMath::Clamp(Time, 0.f, Long), Weight});
    };
    // Ноль фазы — касание левой ноги, и у расчётной походки, и в клипах.
    auto Cycle = [&](EObolonMotion What, float Weight, float Phase) { if (const UAnimSequence* Clip = Get(What)) Add(What, Weight, Phase * Clip->GetPlayLength()); };
    const float Ground = 1 - C.Air, Up = Ground * (1 - C.Low), Stands = 1 - C.Moving;
    Add(EObolonMotion::Idle, Up * Stands, C.Clock);
    Add(EObolonMotion::Crouch, Ground * C.Low * Stands, 0, false);
    Cycle(EObolonMotion::CrouchWalk, Ground * C.Low * C.Moving, C.Phase);
    Cycle(EObolonMotion::Walk, Up * C.Moving * C.Walk, C.Phase);
    Cycle(EObolonMotion::Walk, Up * C.Moving * C.Back, 1 - C.Phase); // назад — тот же шаг в обратную сторону
    // Вариант держится несколько шагов и сменяется следующим за один двойной шаг: фаза у всех общая, поэтому ноги и руки не сбиваются.
    const double At = C.Strides / FMath::Max(1.f, VariantLength), Turn = FMath::FloorToDouble(At);
    const int32 Now = int32(FMath::Fmod(Turn, double(UE_ARRAY_COUNT(Order)))), Next = (Now + 1) % UE_ARRAY_COUNT(Order);
    const float Change = FMath::SmoothStep(1 - 1 / FMath::Max(1.f, VariantLength), 1.f, float(At - Turn));
    auto Vary = [&](const FRunMix (&Kinds)[4], float Weight)
    {
        if (Weight < .005f) return;
        const FRunMix &A = Kinds[Order[Now]], &B = Kinds[Order[Next]];
        auto Part = [&](float FRunMix::* What) { return Weight * FMath::Lerp(A.*What, B.*What, Change); };
        Cycle(EObolonMotion::Run, Part(&FRunMix::Run), C.Phase);
        Cycle(EObolonMotion::RunLeft, Part(&FRunMix::Left), C.Phase);
        Cycle(EObolonMotion::RunRight, Part(&FRunMix::Right), C.Phase);
        Cycle(EObolonMotion::Sprint, Part(&FRunMix::Sprint), C.Phase);
        Cycle(EObolonMotion::SprintStart, Part(&FRunMix::Start), C.Phase);
    };
    Vary(Runs, Up * C.Moving * C.Run);
    Vary(Sprints, Up * C.Moving * C.Dash);
    const float Wide = Up * C.Moving * (RunOpen * C.Run + SprintOpen * C.Dash);
    for (int32 S = 0; S < 2; ++S)
    {
        Out.Open[S] = Wide + Ground * Liveliness * C.Open[S];
        Out.Swing[S] = Ground * Liveliness * C.Swing[S];
        Out.Bend[S] = Ground * Liveliness * C.Bend[S];
    }
    // Прыжок: в левом клипе вперёд идёт правое колено. Дольше полутора секунд — цикл падения.
    const float Falls = FMath::SmoothStep(1.35f, 1.6f, C.Aloft), Jump = C.Air * (1 - Falls);
    Add(C.Lead ? EObolonMotion::JumpRunLeft : EObolonMotion::JumpRunRight, Jump * C.Stretch, C.Aloft, false);
    Add(EObolonMotion::JumpWalk, Jump * (1 - C.Stretch), C.Aloft, false);
    Add(EObolonMotion::JumpLoop, C.Air * Falls, C.Aloft);
}
