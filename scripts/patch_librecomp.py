# Route librecomp's rdram allocation through the game project (needed for TLB aliasing).
import sys
p=sys.argv[1]
s=open(p,encoding='utf-8').read()
if 'GAUNTLET_ALLOC' in s: print('already'); sys.exit()
a='''#ifdef _WIN32
    rdram = reinterpret_cast<uint8_t*>(VirtualAlloc(nullptr, allocation_size, MEM_COMMIT | MEM_RESERVE, PAGE_NOACCESS));'''
assert s.count(a)==1
s=s.replace(a,'''#if defined(GAUNTLET_ALLOC)
    // GAUNTLET_ALLOC: the game project maps rdram so that TLB virtual ranges can alias physical memory.
    rdram = gauntlet_alloc_rdram(allocation_size, mem_size);
    alloc_failed = (rdram == nullptr);
#elif defined(_WIN32)
    rdram = reinterpret_cast<uint8_t*>(VirtualAlloc(nullptr, allocation_size, MEM_COMMIT | MEM_RESERVE, PAGE_NOACCESS));''')
b='''#ifdef _WIN32
    // VirtualFree returns zero on failure.
    free_failed = (VirtualFree(rdram, 0, MEM_RELEASE) == 0);'''
assert s.count(b)==1
s=s.replace(b,'''#if defined(GAUNTLET_ALLOC)
    free_failed = !gauntlet_free_rdram(rdram);
#elif defined(_WIN32)
    // VirtualFree returns zero on failure.
    free_failed = (VirtualFree(rdram, 0, MEM_RELEASE) == 0);''')
s=s.replace('bool wait_for_game_started(','''#if defined(GAUNTLET_ALLOC)
uint8_t* gauntlet_alloc_rdram(size_t allocation_size, size_t mem_size);
bool gauntlet_free_rdram(uint8_t* rdram);
#endif

bool wait_for_game_started(''',1)
open(p,'w',encoding='utf-8',newline='\n').write(s); print('patched')
