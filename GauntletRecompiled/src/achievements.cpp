// Recomp Achievements (third_party/RecompAchievements): reports achievements to RecompLauncher.
//
// The list and its rules on the console's memory are hosted by RecompLauncher, not here. Started any other way the
// library does nothing, except with RL_ACH_TEST=<list.json>, which checks a list and writes what it finds to
// rl_achievements_test.log.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>

#include "gauntlet.h"
#include "librecomp/mods.hpp"
#include "rl_achievements.h"

namespace {
    constexpr uint32_t rdram_size = 8 * 1024 * 1024;   // with the Expansion Pak
    std::atomic<bool> save_read = false;
    std::atomic<int64_t> pak_used = 0;                  // when the save's data was last read or written, in ms

    int64_t now_ms() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    // Addresses are RDRAM offsets, as in emulators. N64Recomp keeps each word byte-swapped.
    uint32_t read_rdram(uint32_t address, uint8_t* buffer, uint32_t num_bytes, void*) {
        const uint8_t* rdram = gauntlet::rdram_base();
        address &= 0x1FFFFFFF;
        if (!rdram || address >= rdram_size) return 0;
        num_bytes = (std::min)(num_bytes, rdram_size - address);
        for (uint32_t i = 0; i < num_bytes; i++) buffer[i] = rdram[(address + i) ^ 3];
        return num_bytes;
    }

    void start() {
        rl_ach_set_info("gauntletlegendsrecomp", gauntlet::program_version);
        if (rl_ach_init("n64", read_rdram, nullptr)) printf("[achievements] connected to RecompLauncher\n");
        // Mods can change the rules of the game: what is unlocked with them doesn't go on the leaderboards.
        for (const auto& mod : recomp::mods::get_all_mod_details("gauntlet_legends")) {
            if (recomp::mods::is_mod_enabled(mod.mod_id)) { rl_ach_casual("mods"); break; }
        }
    }
}

// Once per VI, always on the same thread. The library starts here because the console's memory exists by now.
void gauntlet::achievements::on_vi() {
    static bool started = false;
    if (!started) { started = true; start(); }
    if (save_read.exchange(false)) rl_ach_save_loaded();
    rl_ach_frame();
}

// The game reads a save in many small blocks, and checks what it wrote by reading it back: one load is a run of
// reads that doesn't follow a write.
void gauntlet::achievements::on_save_access(bool write) {
    const int64_t now = now_ms();
    const int64_t last = pak_used.exchange(now);
    if (!write && now - last > 2000) save_read = true;
}

void gauntlet::achievements::stop() { rl_ach_shutdown(); }
