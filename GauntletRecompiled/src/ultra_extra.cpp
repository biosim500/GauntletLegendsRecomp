// Internal libultra functions that the runtime does not provide. They are only called from libultra
// routines in the game that were not identified (and therefore recompiled as normal code).
#include <cstdio>
#include <chrono>
#include "recomp.h"

#define LOG_ONCE(name) do { static bool logged = false; if (!logged) { logged = true; \
    fprintf(stderr, "[ultra] stub called: %s\n", name); } } while (0)

#define STUB_RET(name, value) extern "C" void name##_recomp(uint8_t* rdram, recomp_context* ctx) { LOG_ONCE(#name); ctx->r2 = (value); }
#define STUB(name) extern "C" void name##_recomp(uint8_t* rdram, recomp_context* ctx) { LOG_ONCE(#name); }

// Hardware status: never busy.
STUB_RET(__osSiDeviceBusy, 0)
STUB_RET(__osAiDeviceBusy, 0)
STUB_RET(__osSpDeviceBusy, 0)
STUB_RET(__osGetSR, 0)

// Current scanline (0-524 for NTSC, two fields of 262.5 lines), derived from host time so that
// code waiting for a given line makes progress.
extern "C" void osViGetCurrentLine_recomp(uint8_t* rdram, recomp_context* ctx) {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    uint64_t us = duration_cast<microseconds>(steady_clock::now() - start).count();
    ctx->r2 = (uint32_t)((us % 16683) * 525 / 16683);
}

// Timer/VI internals are handled by ultramodern's own implementations.
STUB(__osSetCompare)
STUB(__osInsertTimer)
STUB(__osSetTimerIntr)
STUB(__osTimerServicesInit)
STUB(__osViInit)

// Controller pak / raw PI.
STUB(__osPfsGetOneChannelData)
STUB(__osPiRawWriteIo)

// Thread queue internals: should only be reached from unidentified libultra thread routines.
STUB(__osDequeueThread)
STUB(__osDispatchThread)

// DEBUG: called by the sp_check.py instrumentation when a function returns with a different sp.
#include <set>
#include <string>
#include <mutex>
extern "C" void sp_mismatch(const char* fn, uint32_t before, uint32_t after) {
    static std::mutex m; static std::set<std::string> seen;
    std::lock_guard lk{ m };
    if (seen.insert(fn).second && seen.size() < 30) {
        printf("[sp] %s returned with sp 0x%08X (was 0x%08X, diff %d)\n", fn, after, before, (int)(after - before));
    }
}
