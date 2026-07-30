#include <cstdint>
#include <array>
#include <cstring>
#include <mutex>

#include "recomp.h"
#include "audio_task_bridge.hpp"

namespace {
constexpr gpr n64_address(uint32_t address) {
    return static_cast<gpr>(static_cast<int64_t>(static_cast<int32_t>(address)));
}

constexpr gpr audio_state_base = n64_address(0x800D0000U);
constexpr gpr command_buffer_table = audio_state_base + 0x0B18U;
constexpr gpr command_buffer_index = audio_state_base + 0x0DB8U;
constexpr uint32_t scheduler_queue = 0x800D0D18U;

// N64ModernRuntime reserves its recomp heap above 0x81000000. These two pages
// live in the otherwise-unused gap above the console's 8 MiB of RDRAM.
constexpr uint32_t command_snapshots[2] = {0x80F00000U, 0x80F01000U};
constexpr uint32_t snapshot_size = 0x1000U;
std::array<std::array<uint8_t, snapshot_size>, 2> host_snapshots{};
std::array<uint32_t, 2> host_snapshot_sizes{};
uint8_t* game_rdram = nullptr;
std::mutex snapshot_mutex;

uint8_t* host_address(uint8_t* rdram, uint32_t n64_address) {
    return rdram + (n64_address & 0x1FFFFFFFU);
}
}

extern "C" void func_800136C4(uint8_t* rdram, recomp_context* ctx) {
    const gpr task = ctx->r4;
    const uint32_t completion_message = static_cast<uint32_t>(ctx->r5);
    const uint32_t command_end = static_cast<uint32_t>(ctx->r6);
    const uint32_t buffer_index = MEM_W(0, command_buffer_index) & 1U;
    const uint32_t command_start =
        MEM_W(buffer_index * sizeof(uint32_t), command_buffer_table);
    const uint32_t command_size = (command_end - command_start) & ~7U;
    const uint32_t snapshot = command_snapshots[buffer_index];
    uint32_t task_data = command_start;

    if (command_size <= snapshot_size) {
        std::scoped_lock lock{snapshot_mutex};
        game_rdram = rdram;
        host_snapshot_sizes[buffer_index] = command_size;
        std::memcpy(
            host_snapshots[buffer_index].data(),
            host_address(rdram, command_start),
            command_size);
        std::memcpy(
            host_address(rdram, snapshot),
            host_snapshots[buffer_index].data(),
            command_size);
        task_data = snapshot;
    }

    MEM_W(0x40, task) = scheduler_queue;
    MEM_W(0x44, task) = completion_message;
    MEM_W(0x30, task) = task_data;
    MEM_W(0x34, task) = command_size;
    MEM_W(0x00, task) = 2;
    MEM_W(0x04, task) = 0;
    MEM_W(0x08, task) = 0x800B1760U;
    MEM_W(0x0C, task) = 0xD0;
    MEM_W(0x10, task) = 0x800B7B30U;
    MEM_W(0x14, task) = 0;
    MEM_W(0x18, task) = 0x800C9BB0U;
    MEM_W(0x1C, task) = 0x800;
    MEM_W(0x20, task) = 0;
    MEM_W(0x24, task) = 0;
    MEM_W(0x28, task) = 0;
    MEM_W(0x2C, task) = 0;
    MEM_W(0x38, task) = 0;
    MEM_W(0x3C, task) = 0;
}

void marioparty::restore_audio_command_snapshot(const OSTask* task) {
    std::scoped_lock lock{snapshot_mutex};
    if (game_rdram == nullptr) {
        return;
    }

    const uint32_t data_pointer = static_cast<uint32_t>(task->t.data_ptr);
    for (uint32_t slot = 0; slot < 2; ++slot) {
        if (data_pointer == command_snapshots[slot] &&
            host_snapshot_sizes[slot] != 0) {
            std::memcpy(
                host_address(game_rdram, command_snapshots[slot]),
                host_snapshots[slot].data(),
                host_snapshot_sizes[slot]);
            return;
        }
    }
}
