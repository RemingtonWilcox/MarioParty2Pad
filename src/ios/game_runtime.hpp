#pragma once

using MarioPartyStatusCallback = void (*)(const char* status);

// Starts the one-shot native runtime on a detached worker. Status callbacks can
// arrive from any runtime thread and must be marshalled to the UI thread.
extern "C" bool mario_party_ios_start(
    const char* rom_path,
    const char* data_path,
    void* render_view,
    void* metal_layer,
    MarioPartyStatusCallback status_callback);
