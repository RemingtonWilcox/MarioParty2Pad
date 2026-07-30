#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "ultramodern/input.hpp"
#include "ultramodern/ultramodern.hpp"

namespace marioparty::platform {
struct ControllerDiagnostics {
    bool connected = false;
    std::string name;
    uint16_t buttons = 0;
    float x = 0.0F;
    float y = 0.0F;
};

struct AudioDiagnostics {
    uint64_t buffers_queued = 0;
    uint64_t frames_queued = 0;
    uint64_t empty_queue_observations = 0;
    uint64_t maximum_queue_gap_ms = 0;
    uint32_t queued_frames = 0;
    uint32_t minimum_queued_frames = 0;
    uint32_t maximum_queued_frames = 0;
    uint32_t input_frequency = 0;
    uint32_t output_frequency = 0;
};

bool initialize();
void shutdown();
void pump_events();

void poll_input();
bool get_input(int controller, uint16_t* buttons, float* x, float* y);
void set_rumble(int controller, bool enabled);
ultramodern::input::connected_device_info_t get_connected_device_info(
    int controller);
std::array<ControllerDiagnostics, 4> controller_diagnostics();

void queue_samples(int16_t* samples, size_t sample_count);
size_t get_frames_remaining();
void set_frequency(uint32_t frequency);
AudioDiagnostics audio_diagnostics();

ultramodern::audio_callbacks_t audio_callbacks();
ultramodern::input::callbacks_t input_callbacks();
}
