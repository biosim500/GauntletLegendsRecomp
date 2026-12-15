#ifndef MODDING_H
#define MODDING_H

// Section attributes read by RecompModTool (N64Recomp). See README.md.

// Replaces a game function with this one (same name and signature as the game's).
#define RECOMP_PATCH __attribute__((section(".recomp_patch")))
// Like RECOMP_PATCH, but wins even if another mod also patches the function.
#define RECOMP_FORCE_PATCH __attribute__((section(".recomp_force_patch")))
// Runs before the named game function, with the same arguments.
#define RECOMP_HOOK(func) __attribute__((section(".recomp_hook." func)))
// Runs right after the named game function returns.
#define RECOMP_HOOK_RETURN(func) __attribute__((section(".recomp_hook_return." func)))
// Makes this function callable from other mods.
#define RECOMP_EXPORT __attribute__((section(".recomp_export")))
// Declares a function from another mod ("*" = the game runtime, e.g. recomp_alloc). The empty body is a
// placeholder in an import section; RecompModTool turns calls to it into calls to the real function.
#define RECOMP_IMPORT(mod, func) \
    _Pragma("GCC diagnostic push") \
    _Pragma("GCC diagnostic ignored \"-Wunused-parameter\"") \
    _Pragma("GCC diagnostic ignored \"-Wreturn-type\"") \
    __attribute__((noinline, weak, used, section(".recomp_import." mod))) func {} \
    _Pragma("GCC diagnostic pop")
// Declares an event other mods can listen to; calling it runs their callbacks.
#define RECOMP_DECLARE_EVENT(func) \
    _Pragma("GCC diagnostic push") \
    _Pragma("GCC diagnostic ignored \"-Wunused-parameter\"") \
    __attribute__((noinline, weak, used, section(".recomp_event"))) void func {} \
    _Pragma("GCC diagnostic pop")
// Runs when the named event of another mod is called.
#define RECOMP_CALLBACK(mod, event) __attribute__((section(".recomp_callback." mod ":" #event)))

#endif
