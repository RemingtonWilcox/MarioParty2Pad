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
#include "../desktop/sdl_platform.hpp"
#include "rt64_renderer.hpp"

extern RspUcodeFunc aspMain;

namespace {
#ifdef PARTYPAD_MARIO_PARTY_2
constexpr uint64_t mario_party_us_xxh3 = 0xD2DBFB3B4D7A5E81ULL;
constexpr std::u8string_view game_id = u8"marioparty2.us";
constexpr std::string_view internal_name = "MarioParty2         ";
constexpr std::string_view mod_game_id = "marioparty2";
#else
constexpr uint64_t mario_party_us_xxh3 = 0x19F905A0CBC9FE8FULL;
constexpr std::u8string_view game_id = u8"marioparty.us";
constexpr std::string_view internal_name = "MarioParty          ";
constexpr std::string_view mod_game_id = "marioparty";
#endif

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
    report_status("PartyPad boot entrypoint reached on iPad.");
    recomp_entrypoint(rdram, context);
    report_status("PartyPad entrypoint returned.");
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
            report_status("The first native game audio task arrived.");
        }
        marioparty::restore_audio_command_snapshot(task);
        return aspMain;
    }
    return run_null_rsp;
}

void on_renderer_ready() {
    renderer_ready_time = std::chrono::steady_clock::now();
    renderer_ready.store(true, std::memory_order_release);
    report_status("Native Metal renderer initialized.");
}

void update_runtime(void*) {
    if (renderer_ready.load(std::memory_order_acquire) &&
        std::chrono::steady_clock::now() - renderer_ready_time >=
            std::chrono::milliseconds{100} &&
        !game_started.exchange(true, std::memory_order_acq_rel)) {
        report_status("Starting the real recompiled PartyPad runtime.");
        recomp::start_game(std::u8string{game_id});
    }
}

const char* rom_error_message(recomp::RomValidationError error) {
    switch (error) {
    case recomp::RomValidationError::Good:
        return "ROM validated.";
    case recomp::RomValidationError::FailedToOpen:
        return "Could not open the required ROM in the app Documents folder.";
    case recomp::RomValidationError::NotARom:
        return "The selected file is not an N64 ROM.";
    case recomp::RomValidationError::IncorrectRom:
        return "The selected ROM is not the required Mario Party game.";
    case recomp::RomValidationError::IncorrectVersion:
        return "The game must be the supported USA revision.";
    case recomp::RomValidationError::NotYet:
        return "This Mario Party revision is recognized but not enabled.";
    case recomp::RomValidationError::OtherError:
        return "An unexpected ROM validation error occurred.";
    }
    return "Unknown ROM validation error.";
}

void run_runtime(
    std::filesystem::path rom,
    std::filesystem::path data,
    void* render_view,
    void* metal_layer) {
    std::filesystem::create_directories(data);
    recomp::register_config_path(data);

    const recomp::GameEntry mario_party{
        .rom_hash = mario_party_us_xxh3,
        .internal_name = internal_name.data(),
        .game_id = std::u8string{game_id},
        .mod_game_id = mod_game_id.data(),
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

    report_status("USA ROM validated on iPad.");
    if (!marioparty::platform::initialize()) {
        report_status("Could not initialize iPad audio and controllers.");
        return;
    }
    report_status("iPad audio and Bluetooth controller support initialized.");

    const recomp::Configuration configuration{
        .project_version = {
            .major = 0,
            .minor = 1,
            .patch = 0,
            .suffix = "-ios-dev",
        },
        .window_handle = {
            .window = render_view,
            .view = metal_layer,
        },
        .rsp_callbacks = {
            .get_rsp_microcode = get_rsp_microcode,
        },
        .audio_callbacks = marioparty::platform::audio_callbacks(),
        .input_callbacks = marioparty::platform::input_callbacks(),
        .renderer_callbacks = {
            .create_render_context =
                marioparty::renderer::create_rt64_context,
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
    void* render_view,
    void* metal_layer,
    MarioPartyStatusCallback callback) {
    if (rom_path == nullptr || data_path == nullptr ||
        render_view == nullptr || metal_layer == nullptr ||
        runtime_started.exchange(true, std::memory_order_acq_rel)) {
        return false;
    }

    status_callback.store(callback, std::memory_order_release);
    std::thread(
        run_runtime,
        std::filesystem::path{rom_path},
        std::filesystem::path{data_path},
        render_view,
        metal_layer)
        .detach();
    return true;
}
