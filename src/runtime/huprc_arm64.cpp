#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <unordered_map>

#include <sys/mman.h>
#include <unistd.h>

#include "arm64_context.hpp"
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
constexpr size_t process_stack_size = 1024U * 1024U;

class GuardedStack {
public:
    GuardedStack() {
        const long page_result = sysconf(_SC_PAGESIZE);
        if (page_result <= 0) {
            std::abort();
        }

        page_size = static_cast<size_t>(page_result);
        mapping_size = process_stack_size + (2U * page_size);
        mapping = mmap(
            nullptr,
            mapping_size,
            PROT_NONE,
            MAP_PRIVATE | MAP_ANON,
            -1,
            0);
        if (mapping == MAP_FAILED) {
            mapping = nullptr;
            std::perror("[huprc] mmap");
            std::abort();
        }

        auto* writable = static_cast<uint8_t*>(mapping) + page_size;
        if (mprotect(writable, process_stack_size, PROT_READ | PROT_WRITE) != 0) {
            std::perror("[huprc] mprotect");
            std::abort();
        }
    }

    ~GuardedStack() {
        if (mapping != nullptr) {
            munmap(mapping, mapping_size);
        }
    }

    GuardedStack(const GuardedStack&) = delete;
    GuardedStack& operator=(const GuardedStack&) = delete;

    uintptr_t top() const {
        const uintptr_t address =
            reinterpret_cast<uintptr_t>(mapping) +
            page_size +
            process_stack_size;
        return address & ~static_cast<uintptr_t>(0xFU);
    }

private:
    void* mapping = nullptr;
    size_t mapping_size = 0;
    size_t page_size = 0;
};

struct ProcessFiber {
    MarioPartyArm64Context host_context{};
    GuardedStack stack;
    gpr process = 0;
    uint8_t* rdram = nullptr;
    recomp_context* context = nullptr;
    int yield_value = 1;
    bool completed = false;
};

thread_local MarioPartyArm64Context scheduler_context{};
thread_local ProcessFiber* active_process = nullptr;
thread_local std::unordered_map<gpr, std::unique_ptr<ProcessFiber>>
    process_fibers;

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

[[noreturn]] void process_fiber_entry() {
    ProcessFiber* process = active_process;
    if (process == nullptr) {
        std::abort();
    }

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

    process->yield_value = 2;
    process->completed = true;
    mario_party_arm64_context_switch(
        &process->host_context,
        &scheduler_context);
    std::abort();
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
    fiber->host_context.sp = fiber->stack.top();
    fiber->host_context.x30 =
        reinterpret_cast<uintptr_t>(&process_fiber_entry);

    auto [inserted, _] = process_fibers.emplace(process, std::move(fiber));
    return *inserted->second;
}

int resume_process(uint8_t* rdram, recomp_context* ctx, gpr process) {
    ProcessFiber& fiber = get_or_create_process_fiber(rdram, ctx, process);

    const recomp_context saved_scheduler_context = *ctx;
    restore_jump_buffer(rdram, ctx, process + 0x2C);
    ctx->r2 = 1;

    fiber.yield_value = 1;
    active_process = &fiber;
    mario_party_arm64_context_switch(
        &scheduler_context,
        &fiber.host_context);
    active_process = nullptr;

    const int result = fiber.yield_value;
    *ctx = saved_scheduler_context;
    return result;
}

void discard_process_fiber(gpr process) {
    process_fibers.erase(process);
}
}

extern "C" void longjmp_recomp(uint8_t* rdram, recomp_context* ctx) {
    const gpr target = ctx->r4;
    const int value = static_cast<int>(ctx->r5 == 0 ? 1 : ctx->r5);

    if (target == scheduler_jump_buffer && active_process != nullptr) {
        active_process->yield_value = value;
        mario_party_arm64_context_switch(
            &active_process->host_context,
            &scheduler_context);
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
