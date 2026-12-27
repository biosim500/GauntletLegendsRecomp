// Controller Pak emulation.
//
// The game's own libultra Controller Pak code (osPfsInitPak, osPfsAllocateFile, ...) is recompiled
// and runs unchanged; only the three functions that talk to the hardware through the PIF are
// replaced here (named in libultra_names.txt):
//   __osPfsGetStatus  - is a pak plugged into this port?
//   __osContRamRead   - read one 32-byte block of pak memory
//   __osContRamWrite  - write one 32-byte block
// The pak is a plain 32KB image in the standard .mpk layout (the same raw format Mupen64Plus uses),
// stored next to the executable as "gauntlet_legends.mpk" (or in RecompLauncher's data folder). Only port 1 has a pak.

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include "gauntlet.h"
#include "gauntlet_config.h"
#include <string>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "recomp.h"

namespace {
    constexpr size_t pak_size = 0x8000;       // 32KB, one bank
    constexpr uint32_t block_size = 32;
    constexpr uint32_t block_count = pak_size / block_size;  // addresses 0x000-0x3FF
    constexpr uint32_t first_data_block = 5 * 8;             // pages 0-4 hold the label, the tables and the note names
    constexpr int32_t PFS_ERR_NOPACK = 1;

    std::array<uint8_t, pak_size> pak{};
    bool pak_loaded = false;
    std::mutex pak_mutex;

    std::filesystem::path pak_path() {
        if (const auto data = gauntlet::recomp_launcher_data(); !data.empty()) return data / "gauntlet_legends.mpk";
        wchar_t exe[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::filesystem::path p = (n > 0 && n < MAX_PATH) ? std::filesystem::path(exe).parent_path() : std::filesystem::path(".");
        return p / "gauntlet_legends.mpk";
    }

    void put16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
    void put32(uint8_t* p, uint32_t v) { put16(p, (uint16_t)(v >> 16)); put16(p + 2, (uint16_t)v); }

    // A freshly formatted pak: label, four copies of the ID block, two inode pages with every data
    // page free, and an empty note directory.
    void format_pak() {
        pak.fill(0);
        for (int i = 0; i < 32; i++) pak[i] = (uint8_t)(i == 0 ? 0x81 : i);  // label block

        uint8_t id[32]{};
        put32(id + 0x00, 0xFFFFFFFF);   // repaired
        put32(id + 0x04, 0x051A5F13);   // random
        put32(id + 0x10, 0xFFFFFFFF);   // serial (low)
        put16(id + 0x18, 0x0001);       // device id (bit 0: valid)
        id[0x1A] = 1;                   // banks
        id[0x1B] = 0;                   // version
        uint16_t sum = 0;
        for (int i = 0; i < 0x1C; i += 2) sum += (uint16_t)((id[i] << 8) | id[i + 1]);
        put16(id + 0x1C, sum);
        put16(id + 0x1E, (uint16_t)(0xFFF2 - sum));
        for (uint32_t off : { 0x20u, 0x60u, 0x80u, 0xC0u }) memcpy(&pak[off], id, sizeof(id));

        // Inode table (page 1) and its backup (page 2): entries 1-127 = 0x0003 (page unused),
        // entry 0 holds the checksum of entries 5-127 (the system pages 0-4 are not counted).
        for (uint32_t page : { 1u, 2u }) {
            uint8_t* inode = &pak[page * 0x100];
            for (int e = 1; e < 128; e++) put16(inode + e * 2, 0x0003);
            uint32_t s = 0;
            for (int i = 5 * 2; i < 0x100; i++) s += inode[i];
            put16(inode, (uint16_t)(s & 0xFF));
        }
    }

    void save_pak() {
        std::filesystem::path p = pak_path();
        std::filesystem::path tmp = p; tmp += ".tmp";
        {
            std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
            if (!f) { fprintf(stderr, "[pak] cannot write %s\n", gauntlet::utf8(tmp).c_str()); return; }
            f.write((const char*)pak.data(), pak.size());
        }
        std::error_code ec;
        std::filesystem::rename(tmp, p, ec);
        if (ec) fprintf(stderr, "[pak] cannot replace %s: %s\n", gauntlet::utf8(p).c_str(), ec.message().c_str());
    }

    void load_pak() {
        if (pak_loaded) return;
        pak_loaded = true;
        std::filesystem::path p = pak_path();
        std::ifstream f(p, std::ios::binary);
        if (f && f.read((char*)pak.data(), pak.size()) && f.gcount() == (std::streamsize)pak.size()) {
            printf("[pak] loaded %s\n", gauntlet::utf8(p).c_str());
            return;
        }
        printf("[pak] no pak image, creating a formatted one at %s\n", gauntlet::utf8(p).c_str());
        format_pak();
        save_pak();
    }
}

// s32 __osPfsGetStatus(OSMesgQueue* queue, int channel)
extern "C" void __osPfsGetStatus_recomp(uint8_t* rdram, recomp_context* ctx) {
    int channel = (int)ctx->r5;
    ctx->r2 = (channel == 0) ? 0 : PFS_ERR_NOPACK;
}

// s32 __osContRamRead(OSMesgQueue* mq, int channel, u16 address, u8* buffer)
extern "C" void __osContRamRead_recomp(uint8_t* rdram, recomp_context* ctx) {
    int channel = (int)ctx->r5;
    uint32_t address = (uint32_t)ctx->r6 & 0xFFFF;
    gpr buffer = ctx->r7;
    if (channel != 0) { ctx->r2 = PFS_ERR_NOPACK; return; }
    std::lock_guard lock{ pak_mutex };
    load_pak();
    for (uint32_t i = 0; i < block_size; i++) {
        // Above the memory (0x8000+: bank select / accessory id) a Controller Pak reads as zero.
        uint8_t v = address < block_count ? pak[address * block_size + i] : 0;
        MEM_B(i, buffer) = (int8_t)v;
    }
    if (address >= first_data_block && address < block_count) gauntlet::achievements::on_save_access(false);
    ctx->r2 = 0;
}

// s32 __osContRamWrite(OSMesgQueue* mq, int channel, u16 address, u8* buffer, int force)
extern "C" void __osContRamWrite_recomp(uint8_t* rdram, recomp_context* ctx) {
    int channel = (int)ctx->r5;
    uint32_t address = (uint32_t)ctx->r6 & 0xFFFF;
    gpr buffer = ctx->r7;
    int32_t force = MEM_W(0x10, ctx->r29);
    if (channel != 0) { ctx->r2 = PFS_ERR_NOPACK; return; }
    // Same guard as libultra: the label/ID area is only written when forced.
    if (force != 1 && address < 7 && address != 0) { ctx->r2 = 0; return; }
    if (address >= block_count) { ctx->r2 = 0; return; }   // bank select etc.: single bank, ignore
    std::lock_guard lock{ pak_mutex };
    load_pak();
    for (uint32_t i = 0; i < block_size; i++) {
        pak[address * block_size + i] = (uint8_t)MEM_B(i, buffer);
    }
    if (address >= first_data_block) gauntlet::achievements::on_save_access(true);
    save_pak();
    ctx->r2 = 0;
}

// Where the Controller Pak image lives (shown by the launcher).
std::filesystem::path gauntlet::pak_file() { return pak_path(); }
