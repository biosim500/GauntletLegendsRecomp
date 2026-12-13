// RT64 renderer context, trimmed from Zelda64Recomp (no texture packs, no UI hooks).
#include <memory>
#include <cstring>
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <string>

#define HLSL_CPU
#include "hle/rt64_application.h"

#include "ultramodern/ultramodern.hpp"
#include "ultramodern/config.hpp"
#include "ultramodern/renderer_context.hpp"

#include "gauntlet.h"
#include "gauntlet_config.h"

static uint8_t DMEM[0x1000];
static uint8_t IMEM[0x1000];

unsigned int MI_INTR_REG = 0;
unsigned int DPC_START_REG = 0;
unsigned int DPC_END_REG = 0;
unsigned int DPC_CURRENT_REG = 0;
unsigned int DPC_STATUS_REG = 0;
unsigned int DPC_CLOCK_REG = 0;
unsigned int DPC_BUFBUSY_REG = 0;
unsigned int DPC_PIPEBUSY_REG = 0;
unsigned int DPC_TMEM_REG = 0;

static void dummy_check_interrupts() {}


static ultramodern::renderer::SetupResult map_setup_result(RT64::Application::SetupResult r) {
    switch (r) {
        case RT64::Application::SetupResult::Success: return ultramodern::renderer::SetupResult::Success;
        case RT64::Application::SetupResult::DynamicLibrariesNotFound: return ultramodern::renderer::SetupResult::DynamicLibrariesNotFound;
        case RT64::Application::SetupResult::InvalidGraphicsAPI: return ultramodern::renderer::SetupResult::InvalidGraphicsAPI;
        case RT64::Application::SetupResult::GraphicsAPINotFound: return ultramodern::renderer::SetupResult::GraphicsAPINotFound;
        case RT64::Application::SetupResult::GraphicsDeviceNotFound: return ultramodern::renderer::SetupResult::GraphicsDeviceNotFound;
    }
    return ultramodern::renderer::SetupResult::GraphicsDeviceNotFound;
}

static ultramodern::renderer::GraphicsApi map_graphics_api(RT64::UserConfiguration::GraphicsAPI api) {
    switch (api) {
        case RT64::UserConfiguration::GraphicsAPI::D3D12: return ultramodern::renderer::GraphicsApi::D3D12;
        case RT64::UserConfiguration::GraphicsAPI::Vulkan: return ultramodern::renderer::GraphicsApi::Vulkan;
        case RT64::UserConfiguration::GraphicsAPI::Metal: return ultramodern::renderer::GraphicsApi::Metal;
        default: return ultramodern::renderer::GraphicsApi::Auto;
    }
}

namespace {
class GauntletRT64Context final : public ultramodern::renderer::RendererContext {
public:
    GauntletRT64Context(uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool debug) {
        static unsigned char dummy_rom_header[0x40];

        RT64::Application::Core appCore{};
        appCore.window = window_handle.window;
        appCore.checkInterrupts = dummy_check_interrupts;
        appCore.HEADER = dummy_rom_header;
        appCore.RDRAM = rdram;
        appCore.DMEM = DMEM;
        appCore.IMEM = IMEM;
        appCore.MI_INTR_REG = &MI_INTR_REG;
        appCore.DPC_START_REG = &DPC_START_REG;
        appCore.DPC_END_REG = &DPC_END_REG;
        appCore.DPC_CURRENT_REG = &DPC_CURRENT_REG;
        appCore.DPC_STATUS_REG = &DPC_STATUS_REG;
        appCore.DPC_CLOCK_REG = &DPC_CLOCK_REG;
        appCore.DPC_BUFBUSY_REG = &DPC_BUFBUSY_REG;
        appCore.DPC_PIPEBUSY_REG = &DPC_PIPEBUSY_REG;
        appCore.DPC_TMEM_REG = &DPC_TMEM_REG;

        ultramodern::renderer::ViRegs* vi = ultramodern::renderer::get_vi_regs();
        appCore.VI_STATUS_REG = &vi->VI_STATUS_REG;
        appCore.VI_ORIGIN_REG = &vi->VI_ORIGIN_REG;
        appCore.VI_WIDTH_REG = &vi->VI_WIDTH_REG;
        appCore.VI_INTR_REG = &vi->VI_INTR_REG;
        appCore.VI_V_CURRENT_LINE_REG = &vi->VI_V_CURRENT_LINE_REG;
        appCore.VI_TIMING_REG = &vi->VI_TIMING_REG;
        appCore.VI_V_SYNC_REG = &vi->VI_V_SYNC_REG;
        appCore.VI_H_SYNC_REG = &vi->VI_H_SYNC_REG;
        appCore.VI_LEAP_REG = &vi->VI_LEAP_REG;
        appCore.VI_H_START_REG = &vi->VI_H_START_REG;
        appCore.VI_V_START_REG = &vi->VI_V_START_REG;
        appCore.VI_V_BURST_REG = &vi->VI_V_BURST_REG;
        appCore.VI_X_SCALE_REG = &vi->VI_X_SCALE_REG;
        appCore.VI_Y_SCALE_REG = &vi->VI_Y_SCALE_REG;

        RT64::ApplicationConfiguration appConfig;
        appConfig.useConfigurationFile = false;
        app = std::make_unique<RT64::Application>(appCore, appConfig);

        using UC = RT64::UserConfiguration;
        const gauntlet::Config& cfg = gauntlet::config();
        if (cfg.resolution == 0) app->userConfig.resolution = UC::Resolution::WindowIntegerScale;
        else if (cfg.resolution == 1) app->userConfig.resolution = UC::Resolution::Original;
        else {
            app->userConfig.resolution = UC::Resolution::Manual;
            app->userConfig.resolutionMultiplier = cfg.resolution;
        }
        app->userConfig.downsampleMultiplier = 1;
        app->userConfig.aspectRatio = cfg.aspect == 1 ? UC::AspectRatio::Expand : UC::AspectRatio::Original;
        // Anchored 2D (the player panels, see the GAUNTLET_PATCH in rt64_rdp.cpp) follows the window edges.
        app->userConfig.extAspectRatio = UC::AspectRatio::Expand;
        const UC::Antialiasing msaa[] = { UC::Antialiasing::None, UC::Antialiasing::MSAA2X, UC::Antialiasing::MSAA4X, UC::Antialiasing::MSAA8X };
        app->userConfig.antialiasing = msaa[cfg.msaa];
        app->userConfig.refreshRate = cfg.refresh == 1 ? UC::RefreshRate::Display : UC::RefreshRate::Original;
        const UC::Upscale2D up[] = { UC::Upscale2D::Original, UC::Upscale2D::ScaledOnly, UC::Upscale2D::All };
        app->userConfig.upscale2D = up[cfg.upscale_2d];
        app->userConfig.threePointFiltering = cfg.three_point;
        app->userConfig.displayBuffering = UC::DisplayBuffering::Triple;
        const UC::GraphicsAPI apis[] = { UC::GraphicsAPI::Automatic, UC::GraphicsAPI::D3D12, UC::GraphicsAPI::Vulkan };
        app->userConfig.graphicsAPI = apis[cfg.graphics_api];
        app->userConfig.developerMode = debug;
        printf("[gfx] resolution %d, aspect %d, msaa %d, refresh %d, 2D upscale %d, three-point %d, api %d\n",
            cfg.resolution, cfg.aspect, cfg.msaa, cfg.refresh, cfg.upscale_2d, (int)cfg.three_point, cfg.graphics_api);

        setup_result = map_setup_result(app->setup(window_handle.thread_id));
        chosen_api = map_graphics_api(app->chosenGraphicsAPI);
        if (setup_result != ultramodern::renderer::SetupResult::Success) {
            app = nullptr;
        }
    }

    ~GauntletRT64Context() override = default;

    bool valid() override { return static_cast<bool>(app); }

    bool update_config(const ultramodern::renderer::GraphicsConfig&, const ultramodern::renderer::GraphicsConfig&) override {
        return false;
    }

    void enable_instant_present() override {
        app->enhancementConfig.presentation.mode = RT64::EnhancementConfiguration::Presentation::Mode::PresentEarly;
        app->updateEnhancementConfig();
    }

    void send_dl(const OSTask* task) override {
        // A graphics task whose microcode or display list lies outside RDRAM can't be rendered: skip it (the frame is
        // dropped) instead of letting the renderer read garbage. Seen now and then on screen transitions, e.g. saving.
        const uint32_t rdramSize = 0x800000;
        if (((task->t.ucode & 0x3FFFFFF) >= rdramSize) || ((task->t.ucode_data & 0x3FFFFFF) >= rdramSize) || ((task->t.data_ptr & 0x3FFFFFF) >= rdramSize)) {
            static int reports = 0;
            if (reports++ < 8) {
                fprintf(stderr, "[gfx] skipped a graphics task with addresses outside RDRAM: type %u flags 0x%X ucode 0x%08X data 0x%08X dl 0x%08X size 0x%X\n",
                    (unsigned)task->t.type, (unsigned)task->t.flags, (unsigned)task->t.ucode, (unsigned)task->t.ucode_data, (unsigned)task->t.data_ptr, (unsigned)task->t.data_size);
            }
            return;
        }
        app->state->rsp->reset();
        app->interpreter->loadUCodeGBI(task->t.ucode & 0x3FFFFFF, task->t.ucode_data & 0x3FFFFFF, true);
        app->processDisplayLists(app->core.RDRAM, task->t.data_ptr & 0x3FFFFFF, 0, true);
    }

    void update_screen() override { app->updateScreen(); }

    void shutdown() override {
        if (app != nullptr) app->end();
    }

    uint32_t get_display_framerate() const override {
        return app->presentQueue->ext.sharedResources->swapChainRate;
    }

    float get_resolution_scale() const override {
        if (app->sharedQueueResources->swapChainHeight > 0) {
            return (std::max)(float((app->sharedQueueResources->swapChainHeight + 239) / 240), 1.0f);
        }
        return 1.0f;
    }

private:
    std::unique_ptr<RT64::Application> app;
};
}

std::unique_ptr<ultramodern::renderer::RendererContext> gauntlet::create_render_context(uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool developer_mode) {
    return std::make_unique<GauntletRT64Context>(rdram, window_handle, developer_mode);
}
