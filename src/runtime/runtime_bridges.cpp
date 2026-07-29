#include <cstdio>

#include "recomp.h"
#include "librecomp/game.hpp"
#include "librecomp/overlays.hpp"
#include "ultramodern/ultramodern.hpp"

extern "C" void osEPiWriteIo_recomp(uint8_t*, recomp_context* ctx) {
    // Mario Party uses this for writes to cartridge/PI device registers.
    // There is no corresponding host device in the runtime probe.
    ctx->r2 = 0;
}

extern "C" void osLeoDiskInit_recomp(uint8_t*, recomp_context* ctx) {
    // The retail USA cartridge does not require the 64DD.
    ctx->r2 = 0;
}

extern "C" void func_800827C0(uint8_t*, recomp_context* ctx) {
    // Mario Party's low-level PI probe returns 1 only when a 64DD is attached.
    ctx->r2 = 0;
}

extern "C" void osPfsIsPlug_recomp(uint8_t* rdram, recomp_context* ctx) {
    // Controller Pak support is not implemented yet. Report no inserted Paks.
    if (ctx->r5 != 0) {
        MEM_B(0, ctx->r5) = 0;
    }
    ctx->r2 = 0;
}

extern "C" void __osPopThread_recomp(uint8_t* rdram, recomp_context* ctx) {
    ctx->r2 = ultramodern::thread_queue_pop(
        rdram,
        static_cast<int32_t>(ctx->r4));
}

extern "C" void __osEnqueueThread_recomp(uint8_t* rdram, recomp_context* ctx) {
    ultramodern::thread_queue_insert(
        rdram,
        static_cast<int32_t>(ctx->r4),
        static_cast<int32_t>(ctx->r5));
}

extern "C" void setjmp_recomp(uint8_t* rdram, recomp_context* ctx) {
    const gpr buffer = ctx->r4;

    MEM_W(0x00, buffer) = ctx->r29;
    MEM_W(0x04, buffer) = ctx->r31;
    MEM_W(0x08, buffer) = ctx->r16;
    MEM_W(0x0C, buffer) = ctx->r17;
    MEM_W(0x10, buffer) = ctx->r18;
    MEM_W(0x14, buffer) = ctx->r19;
    MEM_W(0x18, buffer) = ctx->r20;
    MEM_W(0x1C, buffer) = ctx->r21;
    MEM_W(0x20, buffer) = ctx->r22;
    MEM_W(0x24, buffer) = ctx->r23;
    MEM_W(0x28, buffer) = ctx->r30;
    MEM_W(0x2C, buffer) = ctx->f20.u32l;
    MEM_W(0x30, buffer) = ctx->f_odd[(21 - 1) * 2];
    MEM_W(0x34, buffer) = ctx->f22.u32l;
    MEM_W(0x38, buffer) = ctx->f_odd[(23 - 1) * 2];
    MEM_W(0x3C, buffer) = ctx->f24.u32l;
    MEM_W(0x40, buffer) = ctx->f_odd[(25 - 1) * 2];
    MEM_W(0x44, buffer) = ctx->f26.u32l;
    MEM_W(0x48, buffer) = ctx->f_odd[(27 - 1) * 2];
    MEM_W(0x4C, buffer) = ctx->f28.u32l;
    MEM_W(0x50, buffer) = ctx->f_odd[(29 - 1) * 2];
    MEM_W(0x54, buffer) = ctx->f30.u32l;
    MEM_W(0x58, buffer) = ctx->f_odd[(31 - 1) * 2];
    ctx->r2 = 0;
}

extern "C" void HuRomDmaCodeRead(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t rom_address = static_cast<uint32_t>(ctx->r4);
    const int32_t ram_address = static_cast<int32_t>(ctx->r5);
    const uint32_t size = static_cast<uint32_t>(ctx->r6);

    recomp::do_rom_read(
        rdram,
        ctx->r5,
        0x10000000U | rom_address,
        size);
    load_overlays(rom_address, ram_address, size);
    ctx->r2 = 0;
}
