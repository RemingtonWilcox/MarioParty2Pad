#pragma once

#include <cstddef>
#include <cstdint>

// Complete same-thread continuation state required by the AArch64 ABI.
// The offsets are consumed directly by arm64_context.S.
struct alignas(16) MarioPartyArm64Context {
    uint64_t x19;
    uint64_t x20;
    uint64_t x21;
    uint64_t x22;
    uint64_t x23;
    uint64_t x24;
    uint64_t x25;
    uint64_t x26;
    uint64_t x27;
    uint64_t x28;
    uint64_t x29;
    uint64_t x30;
    uint64_t sp;
    uint64_t d8;
    uint64_t d9;
    uint64_t d10;
    uint64_t d11;
    uint64_t d12;
    uint64_t d13;
    uint64_t d14;
    uint64_t d15;
    uint64_t fpcr;
    uint64_t fpsr;
};

static_assert(sizeof(MarioPartyArm64Context) == 192);
static_assert(alignof(MarioPartyArm64Context) == 16);
static_assert(offsetof(MarioPartyArm64Context, x30) == 88);
static_assert(offsetof(MarioPartyArm64Context, sp) == 96);
static_assert(offsetof(MarioPartyArm64Context, d8) == 104);
static_assert(offsetof(MarioPartyArm64Context, fpcr) == 168);
static_assert(offsetof(MarioPartyArm64Context, fpsr) == 176);

extern "C" void mario_party_arm64_context_switch(
    MarioPartyArm64Context* outgoing,
    const MarioPartyArm64Context* incoming);
