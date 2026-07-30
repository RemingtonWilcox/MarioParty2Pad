#include <cstdint>
#include <cstdio>
#include <memory>
#include <unordered_map>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include "funcs.h"
#include "recomp.h"

namespace {
constexpr gpr n64_address(uint32_t address) {
    return static_cast<gpr>(static_cast<int64_t>(static_cast<int32_t>(address)));
}

#ifndef PARTYPAD_PROCESS_LIST_ADDRESS
#define PARTYPAD_PROCESS_LIST_ADDRESS 0x800E23CCU
#define PARTYPAD_CURRENT_PROCESS_ADDRESS 0x800E23D0U
#define PARTYPAD_SCHEDULER_JUMP_BUFFER 0x800E2370U
#define PARTYPAD_PROCESS_END_ADDRESS 0x80063514U
#endif
#ifndef PARTYPAD_PROCESS_HEAP_FREE
#define PARTYPAD_PROCESS_HEAP_FREE HuMemDirectFree
#endif

constexpr gpr process_list_address =
    n64_address(PARTYPAD_PROCESS_LIST_ADDRESS);
constexpr gpr current_process_address =
    n64_address(PARTYPAD_CURRENT_PROCESS_ADDRESS);
constexpr gpr scheduler_jump_buffer =
    n64_address(PARTYPAD_SCHEDULER_JUMP_BUFFER);
constexpr gpr process_end_address =
    n64_address(PARTYPAD_PROCESS_END_ADDRESS);

struct ProcessFiber {
    LPVOID handle = nullptr;
    gpr process = 0;
    uint8_t* rdram = nullptr;
    recomp_context* context = nullptr;
    int yield_value = 1;
    bool completed = false;
};

thread_local LPVOID scheduler_fiber = nullptr;
thread_local ProcessFiber* active_process = nullptr;
thread_local std::unordered_map<gpr, std::unique_ptr<ProcessFiber>> process_fibers;

void restore_jump_buffer(uint8_t* rdram, recomp_context* ctx, gpr buffer) {
    ctx->r29 = MEM_W(buffer, 0x00);
    ctx->r31 = MEM_W(buffer, 0x04);
    ctx->r16 = MEM_W(buffer, 0x08);
    ctx->r17 = MEM_W(buffer, 0x0C);
    ctx->r18 = MEM_W(buffer, 0x10);
    ctx->r19 = MEM_W(buffer, 0x14);
    ctx->r20 = MEM_W(buffer, 0x18);
    ctx->r21 = MEM_W(buffer, 0x1C);
    ctx->r22 = MEM_W(buffer, 0x20);
    ctx->r23 = MEM_W(buffer, 0x24);
    ctx->r30 = MEM_W(buffer, 0x28);
    ctx->f20.u32l = MEM_W(buffer, 0x2C);
    ctx->f_odd[(21 - 1) * 2] = MEM_W(buffer, 0x30);
    ctx->f22.u32l = MEM_W(buffer, 0x34);
    ctx->f_odd[(23 - 1) * 2] = MEM_W(buffer, 0x38);
    ctx->f24.u32l = MEM_W(buffer, 0x3C);
    ctx->f_odd[(25 - 1) * 2] = MEM_W(buffer, 0x40);
    ctx->f26.u32l = MEM_W(buffer, 0x44);
    ctx->f_odd[(27 - 1) * 2] = MEM_W(buffer, 0x48);
    ctx->f28.u32l = MEM_W(buffer, 0x4C);
    ctx->f_odd[(29 - 1) * 2] = MEM_W(buffer, 0x50);
    ctx->f30.u32l = MEM_W(buffer, 0x54);
    ctx->f_odd[(31 - 1) * 2] = MEM_W(buffer, 0x58);
}

[[noreturn]] void return_completed_process(ProcessFiber* process) {
    process->yield_value = 2;
    process->completed = true;
    SwitchToFiber(scheduler_fiber);
    std::abort();
}

VOID CALLBACK process_fiber_entry(void* argument) {
    auto* process = static_cast<ProcessFiber*>(argument);
    active_process = process;

    try {
        uint8_t* rdram = process->rdram;
        const gpr entrypoint = MEM_W(process->process, 0x30);
        LOOKUP_FUNC(entrypoint)(rdram, process->context);
    } catch (...) {
        std::fprintf(
            stderr,
            "[huprc] Process 0x%08X threw an exception; terminating it.\n",
            static_cast<uint32_t>(process->process));
    }

    return_completed_process(process);
}

LPVOID get_scheduler_fiber() {
    if (scheduler_fiber != nullptr) {
        return scheduler_fiber;
    }

    scheduler_fiber = ConvertThreadToFiber(nullptr);
    if (scheduler_fiber == nullptr && GetLastError() == ERROR_ALREADY_FIBER) {
        scheduler_fiber = GetCurrentFiber();
    }
    if (scheduler_fiber == nullptr) {
        std::fprintf(stderr, "[huprc] Failed to convert the game thread to a fiber.\n");
        std::abort();
    }
    return scheduler_fiber;
}

ProcessFiber& get_or_create_process_fiber(
    uint8_t* rdram,
    recomp_context* ctx,
    gpr process) {
    auto existing = process_fibers.find(process);
    if (existing != process_fibers.end()) {
        return *existing->second;
    }

    auto fiber = std::make_unique<ProcessFiber>();
    fiber->process = process;
    fiber->rdram = rdram;
    fiber->context = ctx;
    fiber->handle = CreateFiberEx(
        0,
        0,
        FIBER_FLAG_FLOAT_SWITCH,
        process_fiber_entry,
        fiber.get());
    if (fiber->handle == nullptr) {
        std::fprintf(
            stderr,
            "[huprc] Failed to create fiber for process 0x%08X.\n",
            static_cast<uint32_t>(process));
        std::abort();
    }

    auto [inserted, _] = process_fibers.emplace(process, std::move(fiber));
    return *inserted->second;
}

int resume_process(uint8_t* rdram, recomp_context* ctx, gpr process) {
    get_scheduler_fiber();
    ProcessFiber& fiber = get_or_create_process_fiber(rdram, ctx, process);

    const recomp_context scheduler_context = *ctx;
    restore_jump_buffer(rdram, ctx, process + 0x2C);
    ctx->r2 = 1;

    fiber.yield_value = 1;
    active_process = &fiber;
    SwitchToFiber(fiber.handle);
    active_process = nullptr;

    const int result = fiber.yield_value;
    *ctx = scheduler_context;
    return result;
}

void discard_process_fiber(gpr process) {
    auto found = process_fibers.find(process);
    if (found == process_fibers.end()) {
        return;
    }
    DeleteFiber(found->second->handle);
    process_fibers.erase(found);
}
}

extern "C" void longjmp_recomp(uint8_t* rdram, recomp_context* ctx) {
    const gpr target = ctx->r4;
    const int value = static_cast<int>(ctx->r5 == 0 ? 1 : ctx->r5);

    if (target == scheduler_jump_buffer && active_process != nullptr) {
        active_process->yield_value = value;
        SwitchToFiber(get_scheduler_fiber());
        return;
    }

    restore_jump_buffer(rdram, ctx, target);
    ctx->r2 = value;
    std::fprintf(
        stderr,
        "[huprc] Unsupported longjmp target 0x%08X restored without a host jump.\n",
        static_cast<uint32_t>(target));
}

extern "C" void HuPrcCall(uint8_t* rdram, recomp_context* ctx) {
    const gpr saved_sp = ctx->r29;
    const gpr saved_ra = ctx->r31;
    const gpr saved_s0 = ctx->r16;
    const gpr saved_s1 = ctx->r17;
    const gpr saved_s2 = ctx->r18;
    const gpr saved_s3 = ctx->r19;
    const int32_t elapsed_frames = static_cast<int32_t>(ctx->r4);

    ctx->r29 = ADD32(ctx->r29, -0x30);

    gpr current = MEM_W(process_list_address, 0);
    static bool logged_first_call = false;
    if (!logged_first_call) {
        std::fprintf(
            stderr,
            "[huprc] First scheduler call: head=0x%08X time=%d.\n",
            static_cast<uint32_t>(current),
            elapsed_frames);
        logged_first_call = true;
    }
    MEM_W(current_process_address, 0) = current;
    int result = 0;

    while (current != 0) {
        if ((static_cast<uint32_t>(current) & 0xFF800000U) != 0x80000000U) {
            std::fprintf(
                stderr,
                "[huprc] Invalid process pointer 0x%08X (result=%d).\n",
                static_cast<uint32_t>(current),
                result);
            std::abort();
        }
        if (result == 2) {
            const gpr next = MEM_W(current, 0x00);
            const gpr heap = MEM_W(current, 0x18);
            discard_process_fiber(current);
            ctx->r4 = heap;
            PARTYPAD_PROCESS_HEAP_FREE(rdram, ctx);
            current = next;
            MEM_W(current_process_address, 0) = current;
            result = 0;
            continue;
        }

        if (result == 1) {
            current = MEM_W(current, 0x00);
            MEM_W(current_process_address, 0) = current;
            result = 0;
            continue;
        }

        const uint16_t flags = static_cast<uint16_t>(MEM_HU(current, 0x1E));
        uint16_t state = static_cast<uint16_t>(MEM_HU(current, 0x1C));

        if ((flags & 1U) != 0 && state != 3) {
            result = 1;
            continue;
        }

        switch (state) {
        case 0:
            result = resume_process(rdram, ctx, current);
            break;

        case 1: {
            const int32_t remaining =
                static_cast<int32_t>(MEM_W(current, 0x24));
            if (remaining <= 0) {
                result = 1;
                break;
            }

            const int32_t updated = remaining - elapsed_frames;
            if (updated > 0) {
                MEM_W(current, 0x24) = updated;
            } else {
                MEM_W(current, 0x24) = 0;
                MEM_H(current, 0x1C) = 0;
            }
            result = 1;
            break;
        }

        case 2:
            if (MEM_W(current, 0x08) == 0) {
                MEM_H(current, 0x1C) = 0;
                result = 0;
            } else {
                result = 1;
            }
            break;

        case 3:
            MEM_W(current, 0x30) = process_end_address;
            discard_process_fiber(current);
            result = resume_process(rdram, ctx, current);
            break;

        default:
            result = 1;
            break;
        }
    }

    ctx->r29 = saved_sp;
    ctx->r31 = saved_ra;
    ctx->r16 = saved_s0;
    ctx->r17 = saved_s1;
    ctx->r18 = saved_s2;
    ctx->r19 = saved_s3;
}
