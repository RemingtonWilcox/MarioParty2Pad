#include "sdl_platform.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <mutex>
#include <string>
#include <vector>

#include <SDL.h>

namespace {
constexpr uint16_t n64_a = 0x8000;
constexpr uint16_t n64_b = 0x4000;
constexpr uint16_t n64_z = 0x2000;
constexpr uint16_t n64_start = 0x1000;
constexpr uint16_t n64_d_up = 0x0800;
constexpr uint16_t n64_d_down = 0x0400;
constexpr uint16_t n64_d_left = 0x0200;
constexpr uint16_t n64_d_right = 0x0100;
constexpr uint16_t n64_l = 0x0020;
constexpr uint16_t n64_r = 0x0010;
constexpr uint16_t n64_c_up = 0x0008;
constexpr uint16_t n64_c_down = 0x0004;
constexpr uint16_t n64_c_left = 0x0002;
constexpr uint16_t n64_c_right = 0x0001;
constexpr int axis_deadzone = 7000;

struct ControllerSlot {
    SDL_GameController* controller = nullptr;
    std::string device_path;
};

std::array<ControllerSlot, 4> controllers{};
std::mutex controller_mutex;

SDL_AudioDeviceID audio_device = 0;
SDL_AudioStream* audio_stream = nullptr;
std::mutex audio_mutex;
uint32_t input_frequency = 48000;
uint32_t output_frequency = 48000;
constexpr uint32_t output_channels = 2;
uint64_t audio_buffers_queued = 0;
uint64_t audio_frames_queued = 0;
uint64_t audio_empty_queue_observations = 0;
uint64_t audio_maximum_queue_gap_ms = 0;
uint32_t audio_minimum_queued_frames = std::numeric_limits<uint32_t>::max();
uint32_t audio_maximum_queued_frames = 0;
std::chrono::steady_clock::time_point previous_audio_queue_time{};
std::chrono::steady_clock::time_point previous_audio_report_time{};

uint32_t queued_audio_frames() {
    if (audio_device == 0) {
        return 0;
    }
    return SDL_GetQueuedAudioSize(audio_device) /
        (output_channels * sizeof(float));
}

float normalize_axis(Sint16 value) {
    const int magnitude = std::abs(static_cast<int>(value));
    if (magnitude <= axis_deadzone) {
        return 0.0F;
    }

    const float normalized =
        static_cast<float>(magnitude - axis_deadzone) /
        static_cast<float>(32767 - axis_deadzone);
    return std::copysign(std::min(normalized, 1.0F), static_cast<float>(value));
}

void close_disconnected_controllers() {
    for (size_t index = 0; index < controllers.size(); ++index) {
        auto& slot = controllers[index];
        if (slot.controller != nullptr &&
            !SDL_GameControllerGetAttached(slot.controller)) {
            std::printf(
                "[input] Controller %zu disconnected: %s.\n",
                index + 1,
                SDL_GameControllerName(slot.controller));
            SDL_GameControllerClose(slot.controller);
            slot.controller = nullptr;
        }
    }
}

void open_available_controllers() {
    close_disconnected_controllers();
    for (int joystick = 0; joystick < SDL_NumJoysticks(); ++joystick) {
        if (!SDL_IsGameController(joystick)) {
            continue;
        }

        SDL_JoystickID instance = SDL_JoystickGetDeviceInstanceID(joystick);
        bool already_open = false;
        for (const auto& slot : controllers) {
            if (slot.controller != nullptr &&
                SDL_JoystickInstanceID(
                    SDL_GameControllerGetJoystick(slot.controller)) == instance) {
                already_open = true;
                break;
            }
        }
        if (already_open) {
            continue;
        }

        SDL_GameController* opened = SDL_GameControllerOpen(joystick);
        if (opened == nullptr) {
            std::fprintf(
                stderr,
                "[input] Could not open controller: %s\n",
                SDL_GetError());
            continue;
        }

        const char* path = SDL_GameControllerPath(opened);
        const std::string device_path = path != nullptr ? path : "";
        auto slot = controllers.end();
        if (!device_path.empty()) {
            slot = std::find_if(
                controllers.begin(),
                controllers.end(),
                [&device_path](const ControllerSlot& candidate) {
                    return candidate.controller == nullptr &&
                           candidate.device_path == device_path;
                });
        }
        if (slot == controllers.end()) {
            slot = std::find_if(
                controllers.begin(),
                controllers.end(),
                [](const ControllerSlot& candidate) {
                    return candidate.controller == nullptr &&
                           candidate.device_path.empty();
                });
        }
        if (slot == controllers.end()) {
            slot = std::find_if(
                controllers.begin(),
                controllers.end(),
                [](const ControllerSlot& candidate) {
                    return candidate.controller == nullptr;
                });
        }
        if (slot == controllers.end()) {
            SDL_GameControllerClose(opened);
            break;
        }

        slot->controller = opened;
        slot->device_path = device_path;
        std::printf(
            "[input] Controller %zu connected: %s.\n",
            static_cast<size_t>(slot - controllers.begin() + 1),
            SDL_GameControllerName(opened));
    }
}

void recreate_audio_stream() {
    if (audio_stream != nullptr) {
        SDL_FreeAudioStream(audio_stream);
    }
    audio_stream = SDL_NewAudioStream(
        AUDIO_S16SYS,
        2,
        static_cast<int>(input_frequency),
        AUDIO_F32SYS,
        static_cast<Uint8>(output_channels),
        static_cast<int>(output_frequency));
}

void map_gamepad(
    SDL_GameController* controller,
    uint16_t& buttons,
    float& x,
    float& y) {
    auto pressed = [controller](SDL_GameControllerButton button) {
        return SDL_GameControllerGetButton(controller, button) != 0;
    };

    if (pressed(SDL_CONTROLLER_BUTTON_A)) buttons |= n64_a;
    if (pressed(SDL_CONTROLLER_BUTTON_X)) buttons |= n64_b;
    if (pressed(SDL_CONTROLLER_BUTTON_START)) buttons |= n64_start;
    if (pressed(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) buttons |= n64_l;
    if (pressed(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) buttons |= n64_r;
    if (pressed(SDL_CONTROLLER_BUTTON_DPAD_UP)) buttons |= n64_d_up;
    if (pressed(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) buttons |= n64_d_down;
    if (pressed(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) buttons |= n64_d_left;
    if (pressed(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) buttons |= n64_d_right;
    if (pressed(SDL_CONTROLLER_BUTTON_Y)) buttons |= n64_c_up;
    if (pressed(SDL_CONTROLLER_BUTTON_B)) buttons |= n64_c_down;

    if (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) >
        8000) {
        buttons |= n64_z;
    }

    const Sint16 right_x =
        SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX);
    const Sint16 right_y =
        SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY);
    if (right_x < -16000) buttons |= n64_c_left;
    if (right_x > 16000) buttons |= n64_c_right;
    if (right_y < -16000) buttons |= n64_c_up;
    if (right_y > 16000) buttons |= n64_c_down;

    x = normalize_axis(
        SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX));
    y = -normalize_axis(
        SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY));
}

#if defined(_WIN32)
void map_keyboard(uint16_t& buttons, float& x, float& y) {
    if (GetAsyncKeyState('X') & 0x8000) buttons |= n64_a;
    if (GetAsyncKeyState('Z') & 0x8000) buttons |= n64_b;
    if (GetAsyncKeyState('C') & 0x8000) buttons |= n64_z;
    if (GetAsyncKeyState(VK_RETURN) & 0x8000) buttons |= n64_start;
    if (GetAsyncKeyState('Q') & 0x8000) buttons |= n64_l;
    if (GetAsyncKeyState('E') & 0x8000) buttons |= n64_r;
    if (GetAsyncKeyState('I') & 0x8000) buttons |= n64_c_up;
    if (GetAsyncKeyState('K') & 0x8000) buttons |= n64_c_down;
    if (GetAsyncKeyState('J') & 0x8000) buttons |= n64_c_left;
    if (GetAsyncKeyState('L') & 0x8000) buttons |= n64_c_right;

    if (GetAsyncKeyState(VK_LEFT) & 0x8000) x -= 1.0F;
    if (GetAsyncKeyState(VK_RIGHT) & 0x8000) x += 1.0F;
    if (GetAsyncKeyState(VK_UP) & 0x8000) y += 1.0F;
    if (GetAsyncKeyState(VK_DOWN) & 0x8000) y -= 1.0F;
}
#endif
}

bool marioparty::platform::initialize() {
#if defined(__APPLE__)
    SDL_SetMainReady();
#endif
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");

    if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        std::fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_AudioSpec desired{};
    desired.freq = static_cast<int>(output_frequency);
    desired.format = AUDIO_F32SYS;
    desired.channels = static_cast<Uint8>(output_channels);
    desired.samples = 0x200;
    audio_device = SDL_OpenAudioDevice(nullptr, 0, &desired, nullptr, 0);
    if (audio_device == 0) {
        std::fprintf(stderr, "SDL audio initialization failed: %s\n", SDL_GetError());
        return false;
    }

    recreate_audio_stream();
    if (audio_stream == nullptr) {
        std::fprintf(stderr, "SDL audio stream creation failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_PauseAudioDevice(audio_device, 0);
    {
        std::scoped_lock lock{controller_mutex};
        open_available_controllers();
    }
#if defined(_WIN32)
    std::puts(
        "[input] Player 1 keyboard fallback active; gamepads use slots 1-4.");
#else
    std::puts("[input] Bluetooth gamepads use player slots 1-4.");
#endif
    return true;
}

void marioparty::platform::shutdown() {
    {
        std::scoped_lock lock{controller_mutex};
        for (auto& slot : controllers) {
            if (slot.controller != nullptr) {
                SDL_GameControllerClose(slot.controller);
                slot.controller = nullptr;
            }
            slot.device_path.clear();
        }
    }
    {
        std::scoped_lock lock{audio_mutex};
        if (audio_stream != nullptr) {
            SDL_FreeAudioStream(audio_stream);
            audio_stream = nullptr;
        }
        if (audio_device != 0) {
            SDL_CloseAudioDevice(audio_device);
            audio_device = 0;
        }
    }
    SDL_Quit();
}

void marioparty::platform::pump_events() {
    SDL_PumpEvents();
    std::scoped_lock lock{controller_mutex};
    open_available_controllers();
}

void marioparty::platform::poll_input() {
    SDL_GameControllerUpdate();
    std::scoped_lock lock{controller_mutex};
    open_available_controllers();
    close_disconnected_controllers();
}

bool marioparty::platform::get_input(
    int controller,
    uint16_t* buttons,
    float* x,
    float* y) {
    if (controller < 0 || controller >= static_cast<int>(controllers.size())) {
        return false;
    }

    uint16_t mapped_buttons = 0;
    float mapped_x = 0.0F;
    float mapped_y = 0.0F;
    {
        std::scoped_lock lock{controller_mutex};
        if (controllers[controller].controller != nullptr) {
            map_gamepad(
                controllers[controller].controller,
                mapped_buttons,
                mapped_x,
                mapped_y);
        }
#if defined(_WIN32)
        else if (controller != 0) {
            return false;
        }
#else
        else {
            return false;
        }
#endif
    }

#if defined(_WIN32)
    if (controller == 0) {
        map_keyboard(mapped_buttons, mapped_x, mapped_y);
    }
#endif
    *buttons = mapped_buttons;
    *x = std::clamp(mapped_x, -1.0F, 1.0F);
    *y = std::clamp(mapped_y, -1.0F, 1.0F);
    return true;
}

void marioparty::platform::set_rumble(int controller, bool enabled) {
    if (controller < 0 || controller >= static_cast<int>(controllers.size())) {
        return;
    }
    std::scoped_lock lock{controller_mutex};
    if (controllers[controller].controller != nullptr) {
        SDL_GameControllerRumble(
            controllers[controller].controller,
            enabled ? 0xFFFF : 0,
            enabled ? 0xFFFF : 0,
            enabled ? 250 : 0);
    }
}

ultramodern::input::connected_device_info_t
marioparty::platform::get_connected_device_info(int controller) {
#if defined(_WIN32)
    const bool keyboard = controller == 0;
#else
    const bool keyboard = false;
#endif
    bool gamepad = false;
    if (controller >= 0 && controller < static_cast<int>(controllers.size())) {
        std::scoped_lock lock{controller_mutex};
        gamepad = controllers[controller].controller != nullptr;
    }
    return {
        .connected_device =
            keyboard || gamepad
                ? ultramodern::input::Device::Controller
                : ultramodern::input::Device::None,
        .connected_pak = gamepad
            ? ultramodern::input::Pak::RumblePak
            : ultramodern::input::Pak::None,
    };
}

std::array<marioparty::platform::ControllerDiagnostics, 4>
marioparty::platform::controller_diagnostics() {
    std::array<ControllerDiagnostics, 4> result{};
    std::scoped_lock lock{controller_mutex};
    for (size_t index = 0; index < controllers.size(); ++index) {
        auto* controller = controllers[index].controller;
        if (controller == nullptr ||
            !SDL_GameControllerGetAttached(controller)) {
            continue;
        }

        auto& diagnostic = result[index];
        diagnostic.connected = true;
        if (const char* name = SDL_GameControllerName(controller);
            name != nullptr) {
            diagnostic.name = name;
        }
        map_gamepad(
            controller,
            diagnostic.buttons,
            diagnostic.x,
            diagnostic.y);
    }
    return result;
}

void marioparty::platform::queue_samples(int16_t* samples, size_t sample_count) {
    std::scoped_lock lock{audio_mutex};
    constexpr size_t maximum_n64_audio_samples = 0x10000;
    if (audio_stream == nullptr || audio_device == 0 || sample_count < 2) {
        return;
    }
    if (sample_count > maximum_n64_audio_samples) {
        std::fprintf(
            stderr,
            "[audio] Dropped invalid native buffer size: %zu samples.\n",
            sample_count);
        return;
    }

    static bool logged_first_buffer = false;
    if (!logged_first_buffer) {
        logged_first_buffer = true;
        std::printf(
            "[audio] SDL received the first native buffer (%zu stereo samples).\n",
            sample_count / 2);
    }

    const auto now = std::chrono::steady_clock::now();
    const uint32_t queued_before = queued_audio_frames();
    if (queued_before == 0 && audio_buffers_queued != 0) {
        ++audio_empty_queue_observations;
    }
    if (previous_audio_queue_time.time_since_epoch().count() != 0) {
        const auto gap = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - previous_audio_queue_time);
        audio_maximum_queue_gap_ms = std::max<uint64_t>(
            audio_maximum_queue_gap_ms,
            static_cast<uint64_t>(std::max<int64_t>(gap.count(), 0)));
    }
    previous_audio_queue_time = now;

    static std::vector<int16_t> swapped;
    swapped.resize(sample_count);
    for (size_t index = 0; index + 1 < sample_count; index += 2) {
        swapped[index] = samples[index + 1];
        swapped[index + 1] = samples[index];
    }

    SDL_AudioStreamPut(
        audio_stream,
        swapped.data(),
        static_cast<int>(sample_count * sizeof(int16_t)));
    const int available = SDL_AudioStreamAvailable(audio_stream);
    if (available <= 0) {
        return;
    }

    static std::vector<uint8_t> converted;
    converted.resize(static_cast<size_t>(available));
    const int received =
        SDL_AudioStreamGet(audio_stream, converted.data(), available);
    if (received > 0) {
        SDL_QueueAudio(audio_device, converted.data(), received);
    }

    ++audio_buffers_queued;
    audio_frames_queued += sample_count / 2;
    const uint32_t queued_after = queued_audio_frames();
    audio_minimum_queued_frames =
        std::min(audio_minimum_queued_frames, queued_before);
    audio_maximum_queued_frames =
        std::max(audio_maximum_queued_frames, queued_after);

    if (previous_audio_report_time.time_since_epoch().count() == 0) {
        previous_audio_report_time = now;
    } else if (now - previous_audio_report_time >= std::chrono::seconds{5}) {
        std::printf(
            "[audio-diag] buffers=%llu frames=%llu queue=%u min=%u max=%u "
            "empty=%llu max-gap-ms=%llu input-hz=%u output-hz=%u\n",
            static_cast<unsigned long long>(audio_buffers_queued),
            static_cast<unsigned long long>(audio_frames_queued),
            queued_after,
            audio_minimum_queued_frames == std::numeric_limits<uint32_t>::max()
                ? 0
                : audio_minimum_queued_frames,
            audio_maximum_queued_frames,
            static_cast<unsigned long long>(audio_empty_queue_observations),
            static_cast<unsigned long long>(audio_maximum_queue_gap_ms),
            input_frequency,
            output_frequency);
        previous_audio_report_time = now;
    }
}

size_t marioparty::platform::get_frames_remaining() {
    std::scoped_lock lock{audio_mutex};
    if (audio_device == 0) {
        return 0;
    }
    const uint64_t output_frames =
        SDL_GetQueuedAudioSize(audio_device) /
        (output_channels * sizeof(float));
    const uint64_t input_frames =
        output_frames * input_frequency / output_frequency;

    // Mario Party subtracts this value from its next signed 16-bit frame
    // request. iOS can briefly report more queued SDL frames than the game's
    // own target, which wraps that request negative. Report at most one VI of
    // latency so the game keeps generating valid, low-latency buffers.
    const uint64_t one_vi = std::max<uint64_t>(input_frequency / 60, 1);
    return static_cast<size_t>(std::min(input_frames, one_vi));
}

void marioparty::platform::set_frequency(uint32_t frequency) {
    std::scoped_lock lock{audio_mutex};
    if (frequency == input_frequency && audio_stream != nullptr) {
        std::printf(
            "[audio-diag] Ignored unchanged %u Hz input frequency request.\n",
            frequency);
        return;
    }
    input_frequency = frequency;
    recreate_audio_stream();
    std::printf("[audio-diag] Input frequency changed to %u Hz.\n", frequency);
}

marioparty::platform::AudioDiagnostics
marioparty::platform::audio_diagnostics() {
    std::scoped_lock lock{audio_mutex};
    return {
        .buffers_queued = audio_buffers_queued,
        .frames_queued = audio_frames_queued,
        .empty_queue_observations = audio_empty_queue_observations,
        .maximum_queue_gap_ms = audio_maximum_queue_gap_ms,
        .queued_frames = queued_audio_frames(),
        .minimum_queued_frames =
            audio_minimum_queued_frames == std::numeric_limits<uint32_t>::max()
                ? 0
                : audio_minimum_queued_frames,
        .maximum_queued_frames = audio_maximum_queued_frames,
        .input_frequency = input_frequency,
        .output_frequency = output_frequency,
    };
}

ultramodern::audio_callbacks_t marioparty::platform::audio_callbacks() {
    return {
        .queue_samples = queue_samples,
        .get_frames_remaining = get_frames_remaining,
        .set_frequency = set_frequency,
    };
}

ultramodern::input::callbacks_t marioparty::platform::input_callbacks() {
    return {
        .poll_input = poll_input,
        .get_input = get_input,
        .set_rumble = set_rumble,
        .get_connected_device_info = get_connected_device_info,
    };
}
