// Replacement for Gauntlet Legends' boot loader plus a software TLB.
//
// The original boot (rom 0x1000, runs at 0x80200000):
//   1. maps 0xE0000000-0xE07FFFFF -> physical 0 (TLB entry 30, two 4MB pages)
//   2. inflates the "game" segment to 0xE0000400 and clears its BSS
//   3. copies its ROM file table (0x1E0 bytes) to 0xE01301C0
//   4. jumps to 0x80002850 (= game code at 0xE0002850)
// The game later inflates overlays (Transitions/Tower/Boss) into heap memory and maps them with
// osMapTLB; those calls land in osMapTLB_recomp below.

#include <cstdio>
#include <cstring>
#include <vector>
#include <span>
#include <mutex>
#include <atomic>

#include "recomp.h"
#include "librecomp/game.hpp"
#include "librecomp/overlays.hpp"
#include <map>
#include "miniz.h"

#include "gauntlet.h"

namespace RT64 { extern std::atomic<bool> gauntletClip3DTo43; } // RT64 patch: clip 3D to 4:3 on title/menu screens

namespace {
    // Raw ROM layout (Gauntlet Legends USA)
    constexpr uint32_t rom_game_start = 0x158D0;
    constexpr uint32_t rom_game_end = 0x636E0;
    constexpr uint32_t rom_boot_metadata = 0x12B0;   // boot .data: sBootMetadataCopyStart + sBootRomFileTable
    constexpr uint32_t boot_metadata_size = 0x1E0;
    constexpr uint32_t metadata_dest = 0xE01301C0;
    constexpr uint32_t game_entry_vram = 0xE0002850;
    constexpr uint32_t boot_stack = 0x802039A0;

    // Sections in the recompiler's flat image (recomp/gauntlet.syms.toml)
    struct OverlaySection {
        const char* name;
        uint32_t flat_rom;
        uint32_t vram;
        uint32_t size;
        bool loaded;
    };
    OverlaySection game_section{ "game", 0x110000, 0xE0000400, 0xACAF0, false };
    OverlaySection overlay_sections[] = {
        { "Transitions", 0x1BCAF0, 0xE0800000, 0x1CF50, false },
        { "Tower",       0x1D9A40, 0xE0860000, 0xAC50,  false },
        { "Boss",        0x1E4690, 0xE0880000, 0xE4F0,  false },
    };

    struct TlbEntry {
        bool valid = false;
        uint32_t vaddr = 0;
        uint32_t page_size = 0;
        int64_t even_paddr = -1;
        int64_t odd_paddr = -1;
    };
    TlbEntry tlb[32];
    std::mutex tlb_mutex;

    void write_rdram_bytes(uint8_t* rdram, uint32_t vaddr, const uint8_t* src, size_t size) {
        // rdram stores each 32-bit word in host order: byte n of a word lives at n ^ 3.
        for (size_t i = 0; i < size; i++) {
            MEM_B(i, (gpr)(int32_t)vaddr) = (int8_t)src[i];
        }
    }

    bool range_mapped(uint32_t vaddr, uint32_t size) {
        uint32_t cur = vaddr;
        const uint32_t end = vaddr + size;
        while (cur < end) {
            bool found = false;
            for (const TlbEntry& e : tlb) {
                if (!e.valid) continue;
                if (cur >= e.vaddr && cur < e.vaddr + e.page_size && e.even_paddr >= 0) {
                    cur = e.vaddr + e.page_size; found = true; break;
                }
                if (cur >= e.vaddr + e.page_size && cur < e.vaddr + 2 * e.page_size && e.odd_paddr >= 0) {
                    cur = e.vaddr + 2 * e.page_size; found = true; break;
                }
            }
            if (!found) return false;
        }
        return true;
    }

    void refresh_overlays() {
        for (OverlaySection& s : overlay_sections) {
            bool mapped = range_mapped(s.vram, s.size);
            if (mapped && !s.loaded) {
                printf("[tlb] overlay %s mapped, registering functions\n", s.name);
                load_overlays(s.flat_rom, (int32_t)s.vram, s.size);
                s.loaded = true;
            } else if (!mapped && s.loaded) {
                printf("[tlb] overlay %s unmapped\n", s.name);
                unload_overlays((int32_t)s.vram, s.size);
                s.loaded = false;
            }
            // The Transitions overlay runs the title screen and the menus, whose 2D art is 4:3: keep their 3D inside it.
            if (std::strcmp(s.name, "Transitions") == 0) {
                RT64::gauntletClip3DTo43.store(s.loaded, std::memory_order_relaxed);
            }
        }
    }

    // Host aliasing works in 64KB blocks (Windows allocation granularity). The desired block map is
    // rebuilt from the TLB after every change:
    //  - a block whose virtual and physical addresses agree modulo 64KB aliases physical memory;
    //  - an overlay block (0xE08xxxxx) that does not (overlays use 16KB pages at 16KB-aligned heap
    //    addresses) gets a private "shadow" block at physical 0xC00000+ instead. The game inflates
    //    overlays through their virtual address after mapping them, and osVirtualToPhysical returns
    //    the shadow address, so the RSP (RT64) sees the same data.
    constexpr uint32_t block_size = 0x10000;
    constexpr uint32_t overlay_vbase = 0xE0800000, overlay_vend = 0xE0C00000;
    constexpr uint32_t shadow_pbase = 0x00C00000;
    std::map<uint32_t, uint32_t> current_blocks;   // block vaddr -> block paddr

    std::map<uint32_t, uint32_t> desired_blocks() {
        std::map<uint32_t, uint32_t> want;
        for (const TlbEntry& e : tlb) {
            if (!e.valid) continue;
            for (int half = 0; half < 2; half++) {
                int64_t paddr = half ? e.odd_paddr : e.even_paddr;
                if (paddr < 0) continue;
                uint32_t pv = e.vaddr + half * e.page_size;
                for (uint32_t b = pv & ~(block_size - 1); b < pv + e.page_size; b += block_size) {
                    if (want.count(b)) continue;  // first (lowest index) entry wins
                    if (((pv - (uint32_t)paddr) & (block_size - 1)) == 0) {
                        want[b] = (uint32_t)paddr + (b - pv);
                    } else if (b >= overlay_vbase && b < overlay_vend) {
                        want[b] = shadow_pbase + (b - overlay_vbase);
                    }
                }
            }
        }
        return want;
    }

    void rebuild_aliases() {
        std::map<uint32_t, uint32_t> want = desired_blocks();
        for (auto it = current_blocks.begin(); it != current_blocks.end();) {
            auto w = want.find(it->first);
            if (w == want.end() || w->second != it->second) {
                gauntlet::unmap_alias(it->first, block_size);
                it = current_blocks.erase(it);
            } else {
                ++it;
            }
        }
        for (const auto& [b, p] : want) {
            if (current_blocks.count(b)) continue;
            if (gauntlet::map_alias(b, p, block_size)) current_blocks[b] = p;
        }
    }

    void map_tlb(int index, uint32_t page_mask, uint32_t vaddr, int64_t even, int64_t odd) {
        std::lock_guard lock{ tlb_mutex };
        if (index < 0 || index >= 32) return;
        TlbEntry& e = tlb[index];
        e.valid = true;
        e.page_size = ((page_mask | 0x1FFF) + 1) >> 1;
        e.vaddr = vaddr & ~(2 * e.page_size - 1);
        e.even_paddr = even;
        e.odd_paddr = odd;
        rebuild_aliases();
        refresh_overlays();
    }

    void unmap_tlb(int index) {
        std::lock_guard lock{ tlb_mutex };
        if (index < 0 || index >= 32 || !tlb[index].valid) return;
        tlb[index] = {};
        rebuild_aliases();
        refresh_overlays();
    }
}

// Translate a TLB-mapped address to physical (used by osVirtualToPhysical in ultramodern).
extern "C" uint32_t gauntlet_tlb_virtual_to_physical(uint32_t vaddr) {
    std::lock_guard lock{ tlb_mutex };
    auto it = current_blocks.find(vaddr & ~(block_size - 1));
    if (it != current_blocks.end()) {
        return it->second + (vaddr & (block_size - 1));
    }
    fprintf(stderr, "[tlb] unmapped virtual address 0x%08X\n", vaddr);
    return vaddr;
}

// void osMapTLB(s32 index, OSPageMask pm, void* vaddr, u32 evenpaddr, u32 oddpaddr, s32 asid)
extern "C" void osMapTLB_recomp(uint8_t* rdram, recomp_context* ctx) {
    int32_t odd = MEM_W(0x10, ctx->r29);
    int32_t even = (int32_t)ctx->r7;
    map_tlb((int32_t)ctx->r4, (uint32_t)ctx->r5, (uint32_t)ctx->r6,
        even == -1 ? -1 : (int64_t)(uint32_t)even,
        odd == -1 ? -1 : (int64_t)(uint32_t)odd);
}

extern "C" void osUnmapTLB_recomp(uint8_t* rdram, recomp_context* ctx) {
    unmap_tlb((int32_t)ctx->r4);
}

extern "C" void osMapTLBRdb_recomp(uint8_t* rdram, recomp_context* ctx) {
    // Debugger mapping (0xC0000000), unused on retail hardware.
}

// Emitted by the patched N64Recomp for functions it could not recompile.
extern "C" void recomp_unrecompiled_function(const char* name, uint32_t vram) {
    fprintf(stderr, "[recomp] called function that could not be recompiled: %s (0x%08X)\n", name, vram);
    fflush(stderr);
    ultramodern::error_handling::message_box(
        (std::string("Called a function that could not be recompiled:\n") + name).c_str());
    ULTRAMODERN_QUICK_EXIT();
}

void gauntlet_boot_entry(uint8_t* rdram, recomp_context* ctx) {
    std::span<const uint8_t> rom = recomp::get_rom();

    // 1. TLB entry 30: two 4MB pages, 0xE0000000-0xE07FFFFF -> physical 0-0x7FFFFF (8MB with Expansion Pak).
    map_tlb(30, 0x7FE000, 0xE0000000, 0, 0x400000);

    // 2. Inflate the game segment (raw deflate) to 0xE0000400.
    std::vector<uint8_t> game(0x200000);
    size_t out = tinfl_decompress_mem_to_mem(game.data(), game.size(),
        rom.data() + rom_game_start, rom_game_end - rom_game_start, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    if (out == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED || out != game_section.size) {
        fprintf(stderr, "[boot] game inflate failed (%zu bytes, expected 0x%X)\n", out, game_section.size);
        ultramodern::error_handling::message_box("Failed to decompress the game code from the ROM.");
        ULTRAMODERN_QUICK_EXIT();
    }
    write_rdram_bytes(rdram, game_section.vram, game.data(), out);
    printf("[boot] game inflated: 0x%zX bytes at 0x%08X\n", out, game_section.vram);
    // BSS: rdram starts zeroed.


    // 3. Boot ROM file table -> 0xE01301C0
    write_rdram_bytes(rdram, metadata_dest, rom.data() + rom_boot_metadata, boot_metadata_size);

    // Register the game's functions at their TLB addresses.
    load_overlays(game_section.flat_rom, (int32_t)game_section.vram, game_section.size);
    game_section.loaded = true;

    // 4. Jump to 0x80002850 with boot_arg = 0 (IPL3 leaves a0 undefined).
    ctx->r4 = 0;
    ctx->r5 = (gpr)(int32_t)(0x80200000 + rom_boot_metadata - 0x1000 + boot_metadata_size);
    ctx->r29 = (gpr)(int32_t)boot_stack;
    printf("[boot] jumping to game entry 0x%08X\n", game_entry_vram);
    fflush(stdout);
    LOOKUP_FUNC(game_entry_vram)(rdram, ctx);
}

// Rebuilds the recompiler's flat image (scripts/gen_syms.py) from the ROM: the runtime reads function code from it
// at the section ROM addresses when a mod hooks a function. Layout: a stub at 0x1000, then each segment inflated
// at its flat address, in the order of recomp/gauntlet.syms.toml.
std::vector<uint8_t> gauntlet_flat_image(std::span<const uint8_t> rom) {
    struct Packed { const OverlaySection* section; uint32_t rom_start, rom_end; };
    const Packed packed[] = {
        { &game_section,        rom_game_start, rom_game_end },
        { &overlay_sections[0], 0x06F80,        0x0F7E0 },   // Transitions
        { &overlay_sections[1], 0x02980,        0x06F80 },   // Tower
        { &overlay_sections[2], 0x0F7E0,        0x158C0 },   // Boss
    };
    const Packed& last = packed[3];
    std::vector<uint8_t> flat(last.section->flat_rom + last.section->size, 0);
    const uint8_t stub[8] = { 0x03, 0xE0, 0x00, 0x08, 0, 0, 0, 0 };   // jr ra; nop
    std::memcpy(flat.data() + 0x1000, stub, sizeof(stub));
    for (const Packed& p : packed) {
        if (p.rom_end > rom.size()) return {};
        size_t out = tinfl_decompress_mem_to_mem(flat.data() + p.section->flat_rom, p.section->size,
            rom.data() + p.rom_start, p.rom_end - p.rom_start, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        if (out != p.section->size) {
            fprintf(stderr, "[mods] could not rebuild the %s code for mods (%zu bytes)\n", p.section->name, out);
            return {};
        }
    }
    return flat;
}
