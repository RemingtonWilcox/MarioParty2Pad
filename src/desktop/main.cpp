#include <atomic>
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

namespace {
constexpr uint64_t mario_party_us_xxh3 = 0x19F905A0CBC9FE8FULL;
constexpr std::u8string_view game_id = u8"marioparty.us";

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
std::atomic_uint64_t display_list_count = 0;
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

class ProbeRenderer final : public ultramodern::renderer::RendererContext {
public:
    ProbeRenderer() {
        setup_result = ultramodern::renderer::SetupResult::Success;
        chosen_api = ultramodern::renderer::GraphicsApi::Auto;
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
        const auto count = ++display_list_count;
        if (count == 1) {
            std::puts("[probe] Reached the first N64 graphics display list.");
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

std::unique_ptr<ultramodern::renderer::RendererContext> create_probe_renderer(
    uint8_t*,
    ultramodern::renderer::WindowHandle,
    bool) {
    return std::make_unique<ProbeRenderer>();
}

RspExitReason run_probe_rsp(uint8_t*, uint32_t) {
    const auto count = ++rsp_task_count;
    if (count == 1) {
        std::puts("[probe] Reached the first non-graphics RSP task.");
    }
    return RspExitReason::Broke;
}

RspUcodeFunc* get_probe_rsp_microcode(const OSTask*) {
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
        L"MarioPartyPad - runtime probe",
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
                static_cast<unsigned long long>(display_list_count.load()),
                static_cast<unsigned long long>(rsp_task_count.load()));
            ultramodern::quit();
        }
    }
}

void print_usage() {
    std::puts(
        "Usage: MarioPartyPad.exe --rom <Mario Party (USA).z64> [--probe-seconds <seconds>]\n"
        "\n"
        "The ROM is validated and copied to the ignored runtime-data directory.\n"
        "The current renderer is diagnostic only; it proves runtime execution but does not draw the game.");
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
        std::fputs("A legally acquired Mario Party USA ROM is required via --rom.\n", stderr);
        return std::nullopt;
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

    const std::filesystem::path runtime_path =
        std::filesystem::current_path() / "runtime-data";
    std::filesystem::create_directories(runtime_path);
    recomp::register_config_path(runtime_path);
    std::puts("[probe] Runtime data path registered.");

    const recomp::GameEntry mario_party{
        .rom_hash = mario_party_us_xxh3,
        .internal_name = "MarioParty          ",
        .game_id = std::u8string{game_id},
        .mod_game_id = "marioparty",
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
        .renderer_callbacks = {.create_render_context = create_probe_renderer},
        .gfx_callbacks = {
            .create_gfx = create_gfx,
            .create_window = create_window,
            .update_gfx = update_gfx,
        },
        .events_callbacks = {.gfx_init_callback = on_renderer_ready},
    };

    recomp::start(configuration);
    return EXIT_SUCCESS;
}
