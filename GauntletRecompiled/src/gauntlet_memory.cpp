// rdram backing for Gauntlet Legends.
//
// The game runs at TLB-mapped addresses (0xE0000000+). Recompiled code and the runtime compute
// host addresses as rdram + (u32)(addr - 0x80000000), so 0xE0xxxxxx lands at rdram + 0x60xxxxxx and
// KUSEG 0x0xxxxxxx at rdram + 0x80000000 + addr (all inside the 4GB reservation).
// We back physical memory with a pagefile section and map extra views of it at those offsets,
// which makes each TLB mapping a real host-side alias: no per-access translation needed.

#include <cstdio>
#include <cstdint>
#include <mutex>
#include <map>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "gauntlet.h"

namespace {
    using VirtualAlloc2_t = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
    using MapViewOfFile3_t = PVOID(WINAPI*)(HANDLE, HANDLE, PVOID, ULONG64, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
    using UnmapViewOfFile2_t = BOOL(WINAPI*)(HANDLE, PVOID, ULONG);

    VirtualAlloc2_t pVirtualAlloc2 = nullptr;
    MapViewOfFile3_t pMapViewOfFile3 = nullptr;
    UnmapViewOfFile2_t pUnmapViewOfFile2 = nullptr;

    HANDLE section = nullptr;
    uint8_t* base = nullptr;
    size_t phys_size = 0;
    std::mutex alias_mutex;
    std::map<uint32_t, uint32_t> aliases; // vaddr -> size

    constexpr uint32_t granularity = 0x10000; // Windows allocation granularity

    bool load_functions() {
        HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
        if (!kb) return false;
        pVirtualAlloc2 = (VirtualAlloc2_t)GetProcAddress(kb, "VirtualAlloc2");
        pMapViewOfFile3 = (MapViewOfFile3_t)GetProcAddress(kb, "MapViewOfFile3");
        pUnmapViewOfFile2 = (UnmapViewOfFile2_t)GetProcAddress(kb, "UnmapViewOfFile2");
        return pVirtualAlloc2 && pMapViewOfFile3 && pUnmapViewOfFile2;
    }
}

uint8_t* gauntlet_alloc_rdram(size_t allocation_size, size_t mem_size) {
    if (!load_functions()) {
        fprintf(stderr, "[mem] Windows 10 1803+ memory APIs not available\n");
        return nullptr;
    }
    phys_size = mem_size;
    section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
        (DWORD)((uint64_t)mem_size >> 32), (DWORD)(mem_size & 0xFFFFFFFF), nullptr);
    if (!section) {
        fprintf(stderr, "[mem] CreateFileMapping failed (%lu)\n", GetLastError());
        return nullptr;
    }
    base = (uint8_t*)pVirtualAlloc2(nullptr, nullptr, allocation_size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0);
    if (!base) {
        fprintf(stderr, "[mem] VirtualAlloc2 placeholder failed (%lu)\n", GetLastError());
        return nullptr;
    }
    // Split off the physical range and map the section there.
    if (!VirtualFree(base, mem_size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER) ||
        !pMapViewOfFile3(section, nullptr, base, 0, mem_size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0)) {
        fprintf(stderr, "[mem] mapping physical rdram failed (%lu)\n", GetLastError());
        return nullptr;
    }
    return base;
}

bool gauntlet_free_rdram(uint8_t* rdram) {
    // The process is exiting; the OS reclaims the views and placeholders.
    return true;
}

uint8_t* gauntlet::rdram_base() {
    return base;
}

bool gauntlet::map_alias(uint32_t vaddr, uint32_t paddr, uint32_t size) {
    std::lock_guard lock{ alias_mutex };
    if ((vaddr | paddr | size) & (granularity - 1)) {
        fprintf(stderr, "[mem] alias 0x%08X -> 0x%08X (0x%X) is not 64KB aligned\n", vaddr, paddr, size);
        return false;
    }
    // KSEG0/KSEG1 (0x80000000-0xBFFFFFFF) are direct-mapped and already backed; anything else
    // (KUSEG 0x00000000-0x7FFFFFFF, KSEG2 0xC0000000+) can be TLB-mapped.
    bool kseg01 = vaddr >= 0x80000000u && vaddr < 0xC0000000u;
    if (kseg01 || (uint64_t)vaddr + size > 0x100000000ull || paddr + (uint64_t)size > phys_size) {
        fprintf(stderr, "[mem] alias 0x%08X -> 0x%08X (0x%X) out of range\n", vaddr, paddr, size);
        return false;
    }
    if (aliases.count(vaddr)) {
        return aliases[vaddr] == size;
    }
    uint8_t* host = base + (vaddr - 0x80000000u);
    // Split a placeholder of exactly this range off the reservation. After an unmap the range is
    // already its own placeholder, in which case the split fails harmlessly.
    VirtualFree(host, size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    if (!pMapViewOfFile3(section, nullptr, host, paddr, size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0)) {
        fprintf(stderr, "[mem] alias 0x%08X -> 0x%08X (0x%X) failed (%lu)\n", vaddr, paddr, size, GetLastError());
        return false;
    }
    aliases[vaddr] = size;
    // (per-block mapping; logged by the TLB layer)
    return true;
}

void gauntlet::unmap_alias(uint32_t vaddr, uint32_t size) {
    std::lock_guard lock{ alias_mutex };
    auto it = aliases.find(vaddr);
    if (it == aliases.end()) return;
    uint8_t* host = base + (vaddr - 0x80000000u);
    pUnmapViewOfFile2(GetCurrentProcess(), host, MEM_PRESERVE_PLACEHOLDER);
    aliases.erase(it);

}
