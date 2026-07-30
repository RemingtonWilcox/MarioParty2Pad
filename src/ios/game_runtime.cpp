#include "game_runtime.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

#include "funcs.h"
#include "librecomp/game.hpp"
#include "ultramodern/renderer_context.hpp"
#include "ultramodern/ultramodern.hpp"

#include "../runtime/audio_task_bridge.hpp"
#include "../runtime/register_overlays.hpp"

extern RspUcodeFunc aspMain;

namespace {
constexpr uint64_t mario_party_us_xxh3 = 0x19F905A0CBC9FE8FULL;
constexpr std::u8string_view game_id = u8"marioparty.us";

std::atomic<MarioPartyStatusCallback> status_callback = nullptr;
std::atomic_bool runtime_started = false;
std::atomic_bool renderer_ready = false;
std::atomic_bool game_started = false;
std::chrono::steady_clock::time_point renderer_ready_time;

void report_status(const char* status) {
    std::puts(status);
    if (const auto callback =
            status_callback.load(std::memory_order_acquire);
        callback != nullptr) {
        callback(status);
    }
}

void game_entrypoint(uint8_t* rdram, recomp_context* context) {
    report_status("Mario Party boot entrypoint reached on iPad.");
    recomp_entrypoint(rdram, context);
    report_status("Mario Party entrypoint returned.");
}

void on_game_thread_create(uint8_t*, recomp_context*) {
    static std::atomic_bool reported = false;
    if (!reported.exchange(true, std::memory_order_relaxed)) {
        report_status("The first native N64 game thread is running.");
    }
}

RspExitReason run_null_rsp(uint8_t*, uint32_t) {
    return RspExitReason::Broke;
}

RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    if (task->t.type == M_AUDTASK) {
        static std::atomic_bool reported_audio = false;
        if (!reported_audio.exchange(true, std::memory_order_relaxed)) {
            report_status("The first native Mario Party audio task arrived.");
        }
        marioparty::restore_audio_command_snapshot(task);
        return aspMain;
    }
    return run_null_rsp;
}

class HeadlessRenderer final
    : public ultramodern::renderer::RendererContext {
public:
    HeadlessRenderer() {
        setup_result = ultramodern::renderer::SetupResult::Success;
        chosen_api = ultramodern::renderer::GraphicsApi::Metal;
    }

    bool valid() override {
        return true;
    }

    bool update_config(
        const ultramodern::renderer::GraphicsConfig&,
        const ultramodern::renderer::GraphicsConfig&) override {
        return true;
    }

    void enable_instant_present() override {}

    void send_dl(const OSTask*) override {
        static std::atomic_bool reported = false;
        if (!reported.exchange(true, std::memory_order_relaxed)) {
            report_status(
                "First Mario Party display list reached the iPad renderer.");
        }
    }

    void update_screen() override {}
    void shutdown() override {}

    uint32_t get_display_framerate() const override {
        return 60;
    }

    float get_resolution_scale() const override {
        return 1.0F;
    }
};

std::unique_ptr<ultramodern::renderer::RendererContext>
create_headless_renderer(
    uint8_t*,
    ultramodern::renderer::WindowHandle,
    bool) {
    return std::make_unique<HeadlessRenderer>();
}

void on_renderer_ready() {
    renderer_ready_time = std::chrono::steady_clock::now();
    renderer_ready.store(true, std::memory_order_release);
    report_status("Headless runtime renderer initialized.");
}

void update_runtime(void*) {
    if (renderer_ready.load(std::memory_order_acquire) &&
        std::chrono::steady_clock::now() - renderer_ready_time >=
            std::chrono::milliseconds{100} &&
        !game_started.exchange(true, std::memory_order_acq_rel)) {
        report_status("Starting the real recompiled Mario Party runtime.");
        recomp::start_game(std::u8string{game_id});
    }
}

const char* rom_error_message(recomp::RomValidationError error) {
    switch (error) {
    case recomp::RomValidationError::Good:
        return "ROM validated.";
    case recomp::RomValidationError::FailedToOpen:
        return "Could not open marioparty.us.z64 in the app Documents folder.";
    case recomp::RomValidationError::NotARom:
        return "The selected file is not an N64 ROM.";
    case recomp::RomValidationError::IncorrectRom:
        return "The selected ROM is not Mario Party.";
    case recomp::RomValidationError::IncorrectVersion:
        return "Mario Party must be the supported USA revision.";
    case recomp::RomValidationError::NotYet:
        return "This Mario Party revision is recognized but not enabled.";
    case recomp::RomValidationError::OtherError:
        return "An unexpected ROM validation error occurred.";
    }
    return "Unknown ROM validation error.";
}

void run_runtime(std::filesystem::path rom, std::filesystem::path data) {
    std::filesystem::create_directories(data);
    recomp::register_config_path(data);

    const recomp::GameEntry mario_party{
        .rom_hash = mario_party_us_xxh3,
        .internal_name = "MarioParty          ",
        .game_id = std::u8string{game_id},
        .mod_game_id = "marioparty",
        .save_type = recomp::SaveType::Eep4k,
        .is_enabled = true,
        .entrypoint_address =
            static_cast<gpr>(static_cast<int32_t>(0x80000400U)),
        .entrypoint = game_entrypoint,
        .thread_create_callback = on_game_thread_create,
    };

    recomp::register_game(mario_party);
    marioparty::register_overlays();

    std::u8string selected_game_id{game_id};
    const auto result = recomp::select_rom(rom, selected_game_id);
    report_status(rom_error_message(result));
    if (result != recomp::RomValidationError::Good) {
        return;
    }

    report_status("Mario Party USA ROM validated on iPad.");

    static int window_token;
    const recomp::Configuration configuration{
        .project_version = {
            .major = 0,
            .minor = 1,
            .patch = 0,
            .suffix = "-ios-dev",
        },
        .window_handle = {
            .window = &window_token,
            .view = &window_token,
        },
        .rsp_callbacks = {
            .get_rsp_microcode = get_rsp_microcode,
        },
        .renderer_callbacks = {
            .create_render_context = create_headless_renderer,
        },
        .gfx_callbacks = {
            .update_gfx = update_runtime,
        },
        .events_callbacks = {
            .gfx_init_callback = on_renderer_ready,
        },
    };

    recomp::start(configuration);
}
}

extern "C" bool mario_party_ios_start(
    const char* rom_path,
    const char* data_path,
    MarioPartyStatusCallback callback) {
    if (rom_path == nullptr || data_path == nullptr ||
        runtime_started.exchange(true, std::memory_order_acq_rel)) {
        return false;
    }

    status_callback.store(callback, std::memory_order_release);
    std::thread(
        run_runtime,
        std::filesystem::path{rom_path},
        std::filesystem::path{data_path})
        .detach();
    return true;
}
