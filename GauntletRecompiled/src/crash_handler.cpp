// Prints the faulting function (via the PDB) and N64 address for crashes during bring-up.
#include <cstdio>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <DbgHelp.h>
#include "gauntlet.h"

#pragma comment(lib, "dbghelp.lib")
#include <array>
#include <atomic>
#include <csignal>
#include <mutex>
#include <thread>
#include <exception>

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
        // Released builds come without the PDB: module and offset are enough to find the function later.
        HMODULE module = nullptr;
        wchar_t path[MAX_PATH] = L"?";
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(addr), &module)) GetModuleFileNameW(module, path, MAX_PATH);
        const wchar_t* name = wcsrchr(path, L'\\');
        fprintf(stderr, "  %s %ls+0x%llX\n", label, name ? name + 1 : path, (unsigned long long)(addr - (DWORD64)module));
    }
}

static LONG WINAPI on_exception(EXCEPTION_POINTERS* ep) {
    DWORD code = ep->ExceptionRecord->ExceptionCode;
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

// ---- Threads that stop answering ----
namespace {
    struct Watched {
        std::atomic<const char*> name{ nullptr };
        std::atomic<ULONGLONG> last{ 0 };
        HANDLE thread = nullptr;
        bool reported = false;
    };
    std::array<Watched, 4> watched;

    // The thread is stopped only while its stack is read, with nothing here that could wait for a lock it holds.
    void report_stuck(Watched& w) {
        DWORD64 frames[32];
        int n = 0;
        if (SuspendThread(w.thread) == (DWORD)-1) return;
        CONTEXT ctx{};
        ctx.ContextFlags = CONTEXT_FULL;
        if (GetThreadContext(w.thread, &ctx)) {
            while (n < 32 && ctx.Rip) {
                frames[n++] = ctx.Rip;
                DWORD64 base = 0;
                if (PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(ctx.Rip, &base, nullptr)) {
                    void* handler_data = nullptr;
                    DWORD64 frame = 0;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, ctx.Rip, fn, &ctx, &handler_data, &frame, nullptr);
                }
                else {   // a leaf function: only the return address is on the stack
                    ctx.Rip = *reinterpret_cast<DWORD64*>(ctx.Rsp);
                    ctx.Rsp += 8;
                }
            }
        }
        ResumeThread(w.thread);
        fprintf(stderr, "\n[hang] the %s thread has not answered for 5 seconds\n", w.name.load());
        for (int i = 0; i < n; i++) print_symbol(i == 0 ? "at  " : "from", frames[i]);
        fflush(stderr);
    }

    void watch_loop() {
        for (;;) {
            Sleep(1000);
            for (Watched& w : watched) {
                const char* name = w.name;
                if (!name) continue;
                const bool stuck = GetTickCount64() - w.last > 5000;
                if (stuck && !w.reported) report_stuck(w);
                else if (!stuck && w.reported) fprintf(stderr, "[hang] the %s thread is answering again\n", name);
                w.reported = stuck;
            }
        }
    }
}

int gauntlet::watch_this_thread(const char* name) {
    static std::atomic<int> count{ 0 };
    static std::once_flag started;
    const int id = count++;
    if (id >= (int)watched.size()) return -1;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &watched[id].thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    wchar_t wide[32]{};
    for (int i = 0; name[i] && i < 31; i++) wide[i] = (wchar_t)name[i];
    SetThreadDescription(GetCurrentThread(), wide);
    watched[id].last = GetTickCount64();
    watched[id].name = name;
    std::call_once(started, [] { std::thread{ watch_loop }.detach(); });
    return id;
}

void gauntlet::still_alive(int id) { if (id >= 0) watched[id].last = GetTickCount64(); }
void gauntlet::stop_watching(int id) { if (id >= 0) watched[id].name = nullptr; }

void gauntlet::install_crash_handler() {
    signal(SIGABRT, on_abort);
    std::set_terminate(on_terminate);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    AddVectoredExceptionHandler(1, on_exception);
}
