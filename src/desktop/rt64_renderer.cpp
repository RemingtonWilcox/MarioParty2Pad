#include "rt64_renderer.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include <ObjIdl.h>
#include <OleAuto.h>

#define HLSL_CPU
#include "hle/rt64_application.h"

#include "ultramodern/config.hpp"
#include "ultramodern/ultramodern.hpp"

namespace {
std::atomic_uint64_t submitted_display_lists = 0;
std::atomic_uint64_t presented_frames = 0;

uint8_t dmem[0x1000]{};
uint8_t imem[0x1000]{};
uint8_t rom_header[0x40]{};

unsigned int mi_intr_reg = 0;
unsigned int dpc_start_reg = 0;
unsigned int dpc_end_reg = 0;
unsigned int dpc_current_reg = 0;
unsigned int dpc_status_reg = 0;
unsigned int dpc_clock_reg = 0;
unsigned int dpc_bufbusy_reg = 0;
unsigned int dpc_pipebusy_reg = 0;
unsigned int dpc_tmem_reg = 0;

void check_interrupts() {}

ultramodern::renderer::SetupResult map_setup_result(
    RT64::Application::SetupResult result) {
    using RuntimeResult = ultramodern::renderer::SetupResult;
    switch (result) {
    case RT64::Application::SetupResult::Success:
        return RuntimeResult::Success;
    case RT64::Application::SetupResult::DynamicLibrariesNotFound:
        return RuntimeResult::DynamicLibrariesNotFound;
    case RT64::Application::SetupResult::InvalidGraphicsAPI:
        return RuntimeResult::InvalidGraphicsAPI;
    case RT64::Application::SetupResult::GraphicsAPINotFound:
        return RuntimeResult::GraphicsAPINotFound;
    case RT64::Application::SetupResult::GraphicsDeviceNotFound:
        return RuntimeResult::GraphicsDeviceNotFound;
    }
    std::abort();
}

ultramodern::renderer::GraphicsApi map_graphics_api(
    RT64::UserConfiguration::GraphicsAPI api) {
    using RuntimeApi = ultramodern::renderer::GraphicsApi;
    switch (api) {
    case RT64::UserConfiguration::GraphicsAPI::D3D12:
        return RuntimeApi::D3D12;
    case RT64::UserConfiguration::GraphicsAPI::Vulkan:
        return RuntimeApi::Vulkan;
    case RT64::UserConfiguration::GraphicsAPI::Metal:
        return RuntimeApi::Metal;
    case RT64::UserConfiguration::GraphicsAPI::Automatic:
        return RuntimeApi::Auto;
    }
    std::abort();
}

class RT64Renderer final : public ultramodern::renderer::RendererContext {
public:
    RT64Renderer(
        uint8_t* rdram,
        ultramodern::renderer::WindowHandle window_handle,
        bool developer_mode) {
        RT64::Application::Core core{};
        core.window = window_handle.window;
        core.checkInterrupts = check_interrupts;
        core.HEADER = rom_header;
        core.RDRAM = rdram;
        core.DMEM = dmem;
        core.IMEM = imem;
        core.MI_INTR_REG = &mi_intr_reg;
        core.DPC_START_REG = &dpc_start_reg;
        core.DPC_END_REG = &dpc_end_reg;
        core.DPC_CURRENT_REG = &dpc_current_reg;
        core.DPC_STATUS_REG = &dpc_status_reg;
        core.DPC_CLOCK_REG = &dpc_clock_reg;
        core.DPC_BUFBUSY_REG = &dpc_bufbusy_reg;
        core.DPC_PIPEBUSY_REG = &dpc_pipebusy_reg;
        core.DPC_TMEM_REG = &dpc_tmem_reg;

        auto* vi = ultramodern::renderer::get_vi_regs();
        core.VI_STATUS_REG = &vi->VI_STATUS_REG;
        core.VI_ORIGIN_REG = &vi->VI_ORIGIN_REG;
        core.VI_WIDTH_REG = &vi->VI_WIDTH_REG;
        core.VI_INTR_REG = &vi->VI_INTR_REG;
        core.VI_V_CURRENT_LINE_REG = &vi->VI_V_CURRENT_LINE_REG;
        core.VI_TIMING_REG = &vi->VI_TIMING_REG;
        core.VI_V_SYNC_REG = &vi->VI_V_SYNC_REG;
        core.VI_H_SYNC_REG = &vi->VI_H_SYNC_REG;
        core.VI_LEAP_REG = &vi->VI_LEAP_REG;
        core.VI_H_START_REG = &vi->VI_H_START_REG;
        core.VI_V_START_REG = &vi->VI_V_START_REG;
        core.VI_V_BURST_REG = &vi->VI_V_BURST_REG;
        core.VI_X_SCALE_REG = &vi->VI_X_SCALE_REG;
        core.VI_Y_SCALE_REG = &vi->VI_Y_SCALE_REG;

        RT64::ApplicationConfiguration configuration{};
        configuration.useConfigurationFile = false;
        application = std::make_unique<RT64::Application>(core, configuration);

        application->userConfig.developerMode = developer_mode;
        application->userConfig.graphicsAPI =
            RT64::UserConfiguration::GraphicsAPI::Automatic;
        application->userConfig.resolution =
            RT64::UserConfiguration::Resolution::WindowIntegerScale;
        application->userConfig.aspectRatio =
            RT64::UserConfiguration::AspectRatio::Original;
        application->userConfig.extAspectRatio =
            RT64::UserConfiguration::AspectRatio::Original;
        application->userConfig.displayBuffering =
            RT64::UserConfiguration::DisplayBuffering::Triple;

        setup_result = map_setup_result(application->setup(window_handle.thread_id));
        chosen_api = map_graphics_api(application->chosenGraphicsAPI);
        if (setup_result != ultramodern::renderer::SetupResult::Success) {
            application.reset();
        }
    }

    bool valid() override {
        return application != nullptr;
    }

    bool update_config(
        const ultramodern::renderer::GraphicsConfig&,
        const ultramodern::renderer::GraphicsConfig&) override {
        return false;
    }

    void enable_instant_present() override {}

    void send_dl(const OSTask* task) override {
        const auto count = ++submitted_display_lists;
        if (count == 1) {
            std::puts("[renderer] RT64 received the first Mario Party display list.");
        }
        last_task_data = task->t.data_ptr & 0x3FFFFFF;
        last_task_size = task->t.data_size;
        last_ucode = task->t.ucode & 0x3FFFFFF;

        application->state->rsp->reset();
        application->interpreter->loadUCodeGBI(
            task->t.ucode & 0x3FFFFFF,
            task->t.ucode_data & 0x3FFFFFF,
            true);
        application->processDisplayLists(
            application->core.RDRAM,
            task->t.data_ptr & 0x3FFFFFF,
            0,
            true);
    }

    void update_screen() override {
        const uint64_t frame = ++presented_frames;
        const auto* vi = ultramodern::renderer::get_vi_regs();
        const uint32_t origin = vi->VI_ORIGIN_REG;
        const uint32_t width = vi->VI_WIDTH_REG;
        const uint32_t status = vi->VI_STATUS_REG;
        if (frame > 1 &&
            (origin != previous_vi_origin ||
             width != previous_vi_width ||
             status != previous_vi_status)) {
            ++vi_transition_count;
        }
        previous_vi_origin = origin;
        previous_vi_width = width;
        previous_vi_status = status;

        if (frame == 1 || frame % 300 == 0) {
            std::printf(
                "[renderer-diag] frame=%llu dl=%llu vi-origin=%08X "
                "vi-width=%u vi-status=%08X transitions=%llu "
                "task-data=%06X task-size=%u ucode=%06X\n",
                static_cast<unsigned long long>(frame),
                static_cast<unsigned long long>(
                    submitted_display_lists.load()),
                origin,
                width,
                status,
                static_cast<unsigned long long>(vi_transition_count),
                last_task_data,
                last_task_size,
                last_ucode);
        }
        application->updateScreen();
    }

    void shutdown() override {
        if (application != nullptr) {
            application->end();
        }
    }

    uint32_t get_display_framerate() const override {
        return 60;
    }

    float get_resolution_scale() const override {
        return 1.0F;
    }

private:
    std::unique_ptr<RT64::Application> application;
    uint32_t previous_vi_origin = 0;
    uint32_t previous_vi_width = 0;
    uint32_t previous_vi_status = 0;
    uint32_t last_task_data = 0;
    uint32_t last_task_size = 0;
    uint32_t last_ucode = 0;
    uint64_t vi_transition_count = 0;
};
}

std::unique_ptr<ultramodern::renderer::RendererContext>
marioparty::renderer::create_rt64_context(
    uint8_t* rdram,
    ultramodern::renderer::WindowHandle window_handle,
    bool developer_mode) {
    return std::make_unique<RT64Renderer>(
        rdram,
        window_handle,
        developer_mode);
}

uint64_t marioparty::renderer::display_list_count() {
    return submitted_display_lists.load();
}
