#include "ObolonExposure.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include <atomic>

namespace
{
    std::atomic<float> GExposure{0};

    class FObolonExposureView final : public FSceneViewExtensionBase
    {
    public:
        FObolonExposureView(const FAutoRegister& Register) : FSceneViewExtensionBase(Register) {}
        virtual void SetupViewFamily(FSceneViewFamily&) override {}
        virtual void SetupView(FSceneViewFamily&, FSceneView&) override {}
        virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}
        virtual void PostRenderView_RenderThread(FRDGBuilder&, FSceneView& View) override
        {
            // Снимки предметов и миникарты своей адаптации не имеют: там ноль.
            if (const float E = View.bIsSceneCapture ? 0 : View.GetLastEyeAdaptationExposure(); E > 0) GExposure = E;
        }
    };
    TSharedPtr<FObolonExposureView, ESPMode::ThreadSafe> GView;
}

void FObolonExposure::Watch() { if (!GView) GView = FSceneViewExtensions::NewExtension<FObolonExposureView>(); }
float FObolonExposure::Get() { return FMath::Log2(FMath::Max(1e-6f, GExposure.load())); }
