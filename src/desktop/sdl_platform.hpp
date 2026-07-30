#pragma once

#include "ultramodern/input.hpp"
#include "ultramodern/ultramodern.hpp"

namespace marioparty::platform {
bool initialize();
void shutdown();
void pump_events();

void poll_input();
bool get_input(int controller, uint16_t* buttons, float* x, float* y);
void set_rumble(int controller, bool enabled);
ultramodern::input::connected_device_info_t get_connected_device_info(
    int controller);

void queue_samples(int16_t* samples, size_t sample_count);
size_t get_frames_remaining();
void set_frequency(uint32_t frequency);

ultramodern::audio_callbacks_t audio_callbacks();
ultramodern::input::callbacks_t input_callbacks();
}
