// Prints the faulting function (via the PDB) and N64 address for crashes during bring-up.
#include <cstdio>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <DbgHelp.h>
#include "gauntlet.h"

#pragma comment(lib, "dbghelp.lib")
#include <csignal>
#include <exception>
#include <thread>
#include <TlHelp32.h>

static void print_symbol(const char* label, DWORD64 addr) {
    alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256];
    SYMBOL_INFO* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;
    DWORD64 disp = 0;
    if (SymFromAddr(GetCurrentProcess(), addr, &disp, sym)) {
        IMAGEHLP_LINE64 line{}; line.SizeOfStruct = sizeof(line); DWORD ldisp = 0;
        if (SymGetLineFromAddr64(GetCurrentProcess(), addr, &ldisp, &line)) {
            fprintf(stderr, "  %s %s+0x%llX (%s:%lu)\n", label, sym->Name, (unsigned long long)disp, line.FileName, line.LineNumber);
        } else {
            fprintf(stderr, "  %s %s+0x%llX\n", label, sym->Name, (unsigned long long)disp);
        }
    } else {
        fprintf(stderr, "  %s 0x%llX\n", label, (unsigned long long)addr);
    }
}

static int watch_hits = 0;

static LONG WINAPI on_exception(EXCEPTION_POINTERS* ep) {
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_SINGLE_STEP && (ep->ContextRecord->Dr6 & 1)) {
        ep->ContextRecord->Dr6 = 0;
        if (watch_hits++ < 6) {
            uint32_t v = *(uint32_t*)ep->ContextRecord->Dr0;
            fprintf(stderr, "\n[watch] write #%d, value now 0x%08X, thread %lu\n", watch_hits, v, GetCurrentThreadId());
            CONTEXT ctx = *ep->ContextRecord;
            STACKFRAME64 frame{};
            frame.AddrPC.Offset = ctx.Rip; frame.AddrPC.Mode = AddrModeFlat;
            frame.AddrFrame.Offset = ctx.Rbp; frame.AddrFrame.Mode = AddrModeFlat;
            frame.AddrStack.Offset = ctx.Rsp; frame.AddrStack.Mode = AddrModeFlat;
            for (int i = 0; i < 8; i++) {
                if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, GetCurrentProcess(), GetCurrentThread(), &frame, &ctx,
                        nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) || frame.AddrPC.Offset == 0) break;
                print_symbol(i == 0 ? "at  " : "from", frame.AddrPC.Offset);
            }
            fflush(stderr);
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_STACK_OVERFLOW) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    fprintf(stderr, "\n[crash] exception 0x%08lX at host 0x%p\n", code, ep->ExceptionRecord->ExceptionAddress);
    if (code == EXCEPTION_ACCESS_VIOLATION && ep->ExceptionRecord->NumberParameters >= 2) {
        uintptr_t addr = ep->ExceptionRecord->ExceptionInformation[1];
        uintptr_t base = (uintptr_t)gauntlet::rdram_base();
        fprintf(stderr, "  %s host 0x%llX", ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read",
            (unsigned long long)addr);
        if (base && addr >= base && addr < base + 0x100000000ull) {
            fprintf(stderr, " = N64 0x%08llX", (unsigned long long)(addr - base + 0x80000000ull));
        }
        fprintf(stderr, "\n");
    }
    print_symbol("fault", (DWORD64)ep->ExceptionRecord->ExceptionAddress);
    // Walk the stack.
    CONTEXT ctx = *ep->ContextRecord;
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = ctx.Rip; frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = ctx.Rbp; frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = ctx.Rsp; frame.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 16; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, GetCurrentProcess(), GetCurrentThread(), &frame, &ctx,
                nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) || frame.AddrPC.Offset == 0) break;
        print_symbol(i == 0 ? "at  " : "from", frame.AddrPC.Offset);
    }
    fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void print_backtrace(const char* why) {
    void* frames[48];
    USHORT n = CaptureStackBackTrace(1, 48, frames, nullptr);
    fprintf(stderr, "\n[crash] %s, thread %lu\n", why, GetCurrentThreadId());
    uintptr_t exe = (uintptr_t)GetModuleHandleW(nullptr);
    (void)exe;
    for (USHORT i = 0; i < n && i < 16; i++) print_symbol("from", (DWORD64)frames[i]);
    fflush(stderr);
}

static void on_abort(int) { print_backtrace("abort()"); }
static void on_terminate() {
    const char* what = "std::terminate";
    try { if (auto e = std::current_exception()) std::rethrow_exception(e); }
    catch (const std::exception& ex) { fprintf(stderr, "\n[crash] uncaught exception: %s\n", ex.what()); }
    catch (...) { fprintf(stderr, "\n[crash] uncaught non-std exception\n"); }
    print_backtrace(what);
    std::abort();
}

void gauntlet::install_crash_handler() {
    signal(SIGABRT, on_abort);
    std::set_terminate(on_terminate);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    AddVectoredExceptionHandler(1, on_exception);
}

// Debug: hardware write watchpoint (DR0) on an N64 address, applied to every thread of the process.
extern "C" void gauntlet_watch(uint32_t n64_addr) {
    uintptr_t host = (uintptr_t)gauntlet::rdram_base() + (uint32_t)(n64_addr - 0x80000000u);
    std::thread([host]() {
        DWORD self = GetCurrentThreadId();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        THREADENTRY32 te{ sizeof(te) };
        for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
            if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == self) continue;
            HANDLE h = OpenThread(THREAD_ALL_ACCESS, FALSE, te.th32ThreadID);
            if (!h) continue;
            SuspendThread(h);
            CONTEXT c{}; c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            GetThreadContext(h, &c);
            c.Dr0 = host;
            c.Dr7 = (c.Dr7 & ~0xF0003ull) | 1 | (1ull << 16) | (3ull << 18); // L0, write, 4 bytes
            SetThreadContext(h, &c);
            ResumeThread(h);
            CloseHandle(h);
        }
        CloseHandle(snap);
        fprintf(stderr, "[watch] armed on host 0x%llX\n", (unsigned long long)host);
    }).join();
}

// Debug: print the current call stack (symbolized) with a label.
extern "C" void gauntlet_backtrace(const char* why) {
    void* frames[24];
    USHORT n = CaptureStackBackTrace(1, 24, frames, nullptr);
    fprintf(stderr, "[bt] %s\n", why);
    for (USHORT i = 0; i < n && i < 12; i++) print_symbol("from", (DWORD64)frames[i]);
    fflush(stderr);
}
