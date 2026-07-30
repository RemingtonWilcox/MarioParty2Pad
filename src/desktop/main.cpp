#include <atomic>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "ultramodern/renderer_context.hpp"
#include "ultramodern/ultramodern.hpp"
#include "librecomp/game.hpp"
#include "funcs.h"

#include <DbgHelp.h>

#include "../runtime/register_overlays.hpp"
#include "../runtime/audio_task_bridge.hpp"
#include "rt64_renderer.hpp"
#include "sdl_platform.hpp"

extern RspUcodeFunc aspMain;

namespace {
#ifdef PARTYPAD_MARIO_PARTY_2
constexpr uint64_t mario_party_us_xxh3 = 0xD2DBFB3B4D7A5E81ULL;
constexpr std::u8string_view game_id = u8"marioparty2.us";
constexpr std::string_view rom_filename = "marioparty2.us.z64";
constexpr std::string_view save_filename = "marioparty2.us.bin";
constexpr std::string_view game_title = "Mario Party 2";
constexpr std::string_view internal_name = "MarioParty2         ";
constexpr std::string_view mod_game_id = "marioparty2";
#else
constexpr uint64_t mario_party_us_xxh3 = 0x19F905A0CBC9FE8FULL;
constexpr std::u8string_view game_id = u8"marioparty.us";
constexpr std::string_view rom_filename = "marioparty.us.z64";
constexpr std::string_view save_filename = "marioparty.us.bin";
constexpr std::string_view game_title = "Mario Party";
constexpr std::string_view internal_name = "MarioParty          ";
constexpr std::string_view mod_game_id = "marioparty";
#endif

struct LaunchOptions {
    std::optional<std::filesystem::path> rom_path;
    std::optional<unsigned int> probe_seconds;
};

struct AppState {
    HWND window = nullptr;
    bool game_started = false;
    bool renderer_ready_observed = false;
    std::optional<unsigned int> probe_seconds;
    std::chrono::steady_clock::time_point renderer_ready_time;
    std::chrono::steady_clock::time_point game_start_time;
};

AppState app_state;
std::atomic_bool renderer_ready = false;
std::atomic_uint64_t rsp_task_count = 0;
std::atomic_uint64_t game_thread_count = 0;

LONG WINAPI report_unhandled_exception(EXCEPTION_POINTERS* exception) {
    const HANDLE process = GetCurrentProcess();
    const auto module_base =
        reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto instruction =
        static_cast<uintptr_t>(exception->ContextRecord->Rip);
    std::fprintf(
        stderr,
        "[probe] Unhandled Windows exception 0x%08lX at executable RVA 0x%llX.\n",
        exception->ExceptionRecord->ExceptionCode,
        static_cast<unsigned long long>(instruction - module_base));

    alignas(SYMBOL_INFO) char symbol_buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME]{};
    auto* symbol = reinterpret_cast<SYMBOL_INFO*>(symbol_buffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = MAX_SYM_NAME;
    DWORD64 displacement = 0;
    if (SymFromAddr(process, instruction, &displacement, symbol)) {
        std::fprintf(
            stderr,
            "[probe] Faulting symbol: %s+0x%llX.\n",
            symbol->Name,
            static_cast<unsigned long long>(displacement));
    }

    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof(line);
    DWORD line_displacement = 0;
    if (SymGetLineFromAddr64(process, instruction, &line_displacement, &line)) {
        std::fprintf(
            stderr,
            "[probe] Source: %s:%lu.\n",
            line.FileName,
            line.LineNumber);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void probe_entrypoint(uint8_t* rdram, recomp_context* context) {
    std::puts("[probe] Entering recompiled Mario Party code.");
    recomp_entrypoint(rdram, context);
    std::puts("[probe] Recompiled Mario Party entrypoint returned.");
}

void on_game_thread_create(uint8_t*, recomp_context* context) {
    const auto count = ++game_thread_count;
    std::printf(
        "[probe] Game thread %llu entered native execution (SP=0x%08X, argument=0x%08X).\n",
        static_cast<unsigned long long>(count),
        static_cast<uint32_t>(context->r29),
        static_cast<uint32_t>(context->r4));
}

RspExitReason run_probe_rsp(uint8_t*, uint32_t) {
    const auto count = ++rsp_task_count;
    if (count == 1) {
        std::puts("[probe] Reached the first non-graphics RSP task.");
    }
    return RspExitReason::Broke;
}

RspUcodeFunc* get_probe_rsp_microcode(const OSTask* task) {
    static std::atomic_bool logged_audio_task = false;
    if (task->t.type == M_AUDTASK &&
        !logged_audio_task.exchange(true, std::memory_order_relaxed)) {
        std::printf(
            "[rsp] First audio task: ucode=0x%08X size=0x%X data=0x%08X data_size=0x%X.\n",
            task->t.ucode,
            task->t.ucode_size,
            task->t.ucode_data,
            task->t.ucode_data_size);
    }
    if (task->t.type == M_AUDTASK) {
        ++rsp_task_count;
        marioparty::restore_audio_command_snapshot(task);
        return aspMain;
    }
    return run_probe_rsp;
}

void on_renderer_ready() {
    renderer_ready.store(true, std::memory_order_release);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CLOSE:
        ultramodern::quit();
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam);
    }
}

ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
    return &app_state;
}

ultramodern::renderer::WindowHandle create_window(
    ultramodern::gfx_callbacks_t::gfx_data_t data) {
    auto* state = static_cast<AppState*>(data);
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    constexpr wchar_t class_name[] = L"MarioPartyPadProbeWindow";

    WNDCLASSW window_class{};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = class_name;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));

    if (RegisterClassW(&window_class) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        std::fprintf(stderr, "Failed to register the probe window class (error %lu).\n", GetLastError());
        return {};
    }

    state->window = CreateWindowExW(
        0,
        class_name,
        L"MarioPartyPad",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        960,
        720,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (state->window == nullptr) {
        std::fprintf(stderr, "Failed to create the probe window (error %lu).\n", GetLastError());
        return {};
    }

    ShowWindow(state->window, SW_SHOW);
    return {.window = state->window, .thread_id = GetCurrentThreadId()};
}

void update_gfx(ultramodern::gfx_callbacks_t::gfx_data_t data) {
    auto* state = static_cast<AppState*>(data);
    marioparty::platform::pump_events();
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            ultramodern::quit();
            return;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (!state->renderer_ready_observed &&
        renderer_ready.load(std::memory_order_acquire)) {
        state->renderer_ready_observed = true;
        state->renderer_ready_time = std::chrono::steady_clock::now();
    }

    if (!state->game_started &&
        state->renderer_ready_observed &&
        std::chrono::steady_clock::now() - state->renderer_ready_time >=
            std::chrono::milliseconds{100}) {
        state->game_started = true;
        state->game_start_time = std::chrono::steady_clock::now();
        std::puts("[probe] Runtime initialized; starting Mario Party.");
        recomp::start_game(std::u8string{game_id});
    }

    if (state->game_started && state->probe_seconds.has_value()) {
        const auto elapsed = std::chrono::steady_clock::now() - state->game_start_time;
        if (elapsed >= std::chrono::seconds{*state->probe_seconds}) {
            std::printf(
                "[probe] Completed %u-second probe: %llu display lists, %llu other RSP tasks.\n",
                *state->probe_seconds,
                static_cast<unsigned long long>(
                    marioparty::renderer::display_list_count()),
                static_cast<unsigned long long>(rsp_task_count.load()));
            ultramodern::quit();
        }
    }
}

void print_usage() {
    std::printf(
        "Usage: PartyPad.exe [--rom <%s (USA).z64>] [--probe-seconds <seconds>]\n"
        "\n"
        "Without --rom, the app uses runtime-data/%s when present.\n",
        game_title.data(),
        rom_filename.data());
}

std::optional<std::filesystem::path> find_private_rom() {
    std::array<std::filesystem::path, 3> candidates{
        std::filesystem::current_path() / "runtime-data" / rom_filename,
        std::filesystem::path{},
        std::filesystem::path{},
    };

    std::array<wchar_t, MAX_PATH> executable_path{};
    const DWORD executable_length = GetModuleFileNameW(
        nullptr,
        executable_path.data(),
        static_cast<DWORD>(executable_path.size()));
    if (executable_length != 0 && executable_length < executable_path.size()) {
        const auto executable_directory =
            std::filesystem::path{
                std::wstring_view{executable_path.data(), executable_length}}
                .parent_path();
        candidates[1] =
            executable_directory / "runtime-data" / rom_filename;
        candidates[2] =
            executable_directory / ".." / ".." / "runtime-data" /
            rom_filename;
    }

    for (const auto& candidate : candidates) {
        if (!candidate.empty() &&
            std::filesystem::is_regular_file(candidate)) {
            return std::filesystem::weakly_canonical(candidate);
        }
    }
    return std::nullopt;
}

std::optional<LaunchOptions> parse_arguments(int argc, char** argv) {
    LaunchOptions options;

    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (argument == "--rom" && index + 1 < argc) {
            options.rom_path = std::filesystem::path{argv[++index]};
        } else if (argument == "--probe-seconds" && index + 1 < argc) {
            const int seconds = std::atoi(argv[++index]);
            if (seconds <= 0) {
                std::fputs("--probe-seconds must be a positive integer.\n", stderr);
                return std::nullopt;
            }
            options.probe_seconds = static_cast<unsigned int>(seconds);
        } else if (argument == "--help" || argument == "-h") {
            print_usage();
            std::exit(EXIT_SUCCESS);
        } else {
            std::fprintf(stderr, "Unknown or incomplete argument: %s\n", argv[index]);
            return std::nullopt;
        }
    }

    if (!options.rom_path.has_value()) {
        options.rom_path = find_private_rom();
        if (!options.rom_path.has_value()) {
            std::fputs(
                "A legally acquired supported USA ROM is required via --rom "
                "or the matching runtime-data file.\n",
                stderr);
            return std::nullopt;
        }
    }

    return options;
}

const char* rom_error_message(recomp::RomValidationError error) {
    switch (error) {
    case recomp::RomValidationError::Good:
        return "valid";
    case recomp::RomValidationError::FailedToOpen:
        return "could not open the ROM";
    case recomp::RomValidationError::NotARom:
        return "the selected file is not an N64 ROM";
    case recomp::RomValidationError::IncorrectRom:
        return "the selected ROM is not Mario Party";
    case recomp::RomValidationError::IncorrectVersion:
        return "the ROM is Mario Party, but not the supported USA revision";
    case recomp::RomValidationError::NotYet:
        return "this Mario Party revision is recognized but not enabled";
    case recomp::RomValidationError::OtherError:
        return "an unexpected validation error occurred";
    }
    return "an unknown validation error occurred";
}
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    SetUnhandledExceptionFilter(report_unhandled_exception);
    std::puts("[probe] MarioPartyPad process entered main.");

    const auto options = parse_arguments(argc, argv);
    if (!options.has_value()) {
        print_usage();
        return EXIT_FAILURE;
    }

    if (!marioparty::platform::initialize()) {
        return EXIT_FAILURE;
    }

    std::filesystem::path runtime_path =
        std::filesystem::current_path() / "runtime-data";
    if (options->rom_path->filename() == rom_filename &&
        options->rom_path->parent_path().filename() == "runtime-data") {
        runtime_path = options->rom_path->parent_path();
    }
    std::filesystem::create_directories(runtime_path);
    recomp::register_config_path(runtime_path);
    std::printf(
        "[runtime] ROM: %s\n",
        options->rom_path->string().c_str());
    std::printf(
        "[runtime] Data: %s\n",
        runtime_path.string().c_str());
    std::printf(
        "[save] EEPROM: %s\n",
        (runtime_path / "saves" / save_filename).string().c_str());

    const recomp::GameEntry mario_party{
        .rom_hash = mario_party_us_xxh3,
        .internal_name = internal_name.data(),
        .game_id = std::u8string{game_id},
        .mod_game_id = mod_game_id.data(),
        .save_type = recomp::SaveType::Eep4k,
        .is_enabled = true,
        .entrypoint_address = static_cast<gpr>(static_cast<int32_t>(0x80000400U)),
        .entrypoint = probe_entrypoint,
        .thread_create_callback = on_game_thread_create,
    };

    recomp::register_game(mario_party);
    std::puts("[probe] Mario Party game metadata registered.");
    marioparty::register_overlays();
    std::puts("[probe] Recompiled section and overlay tables registered.");

    std::u8string selected_game_id{game_id};
    const auto rom_result = recomp::select_rom(*options->rom_path, selected_game_id);
    if (rom_result != recomp::RomValidationError::Good) {
        std::fprintf(stderr, "ROM validation failed: %s.\n", rom_error_message(rom_result));
        return EXIT_FAILURE;
    }

    std::puts("[probe] Mario Party USA ROM validated successfully.");
    app_state.probe_seconds = options->probe_seconds;

    const recomp::Configuration configuration{
        .project_version = {.major = 0, .minor = 1, .patch = 0, .suffix = "-dev"},
        .rsp_callbacks = {.get_rsp_microcode = get_probe_rsp_microcode},
        .renderer_callbacks = {
            .create_render_context = marioparty::renderer::create_rt64_context,
        },
        .audio_callbacks = marioparty::platform::audio_callbacks(),
        .input_callbacks = marioparty::platform::input_callbacks(),
        .gfx_callbacks = {
            .create_gfx = create_gfx,
            .create_window = create_window,
            .update_gfx = update_gfx,
        },
        .events_callbacks = {.gfx_init_callback = on_renderer_ready},
    };

    recomp::start(configuration);
    marioparty::platform::shutdown();
    return EXIT_SUCCESS;
}
