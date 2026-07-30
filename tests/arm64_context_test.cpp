#include <array>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>

#include "arm64_context.hpp"

namespace {
MarioPartyArm64Context scheduler_context{};
MarioPartyArm64Context process_context{};
alignas(16) std::array<uint8_t, 256U * 1024U> process_stack{};
int stage = 0;

[[noreturn]] void process_entry() {
    stage = 1;
    mario_party_arm64_context_switch(&process_context, &scheduler_context);

    stage = 2;
    mario_party_arm64_context_switch(&process_context, &scheduler_context);
    std::abort();
}
}

int main() {
    const uintptr_t stack_top =
        (reinterpret_cast<uintptr_t>(process_stack.data()) +
         process_stack.size()) &
        ~static_cast<uintptr_t>(0xFU);

    process_context.sp = stack_top;
    process_context.x30 = reinterpret_cast<uintptr_t>(&process_entry);

    mario_party_arm64_context_switch(&scheduler_context, &process_context);
    assert(stage == 1);

    mario_party_arm64_context_switch(&scheduler_context, &process_context);
    assert(stage == 2);

    std::puts("ARM64 same-thread context switch passed.");
    return 0;
}
