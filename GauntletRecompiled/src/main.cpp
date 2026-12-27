#include <algorithm>
#include <cstdlib>
// Gauntlet Legends: Recompiled - host (SDL window, launcher, RT64, N64ModernRuntime).
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include <filesystem>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <timeapi.h>
#include <shellapi.h>

#include "SDL.h"
#include "SDL_syswm.h"

#include "recomp.h"
#include "librecomp/game.hpp"
#include "librecomp/rsp.hpp"
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/error_handling.hpp"

#include "gauntlet.h"
#include "gauntlet_config.h"
#include "gauntlet_menu.h"

namespace fs = std::filesystem;

// The program has no console of its own. Its output (stdout and stderr) goes, in order of preference:
// to a file or pipe the parent redirected it to; to the terminal it was started from; else to log.txt in the app
// folder (%LOCALAPPDATA%\GauntletRecompiled), rewritten on each run.
static void setup_log() {
    // Under RecompLauncher the log is always a file in its data folder (it shows the newest .log after a crash).
    if (const fs::path data = gauntlet::recomp_launcher_data(); !data.empty()) {
        std::error_code ec;
        fs::create_directories(data / "logs", ec);
        const fs::path file = data / "logs" / "gauntlet.log";
        if (FILE* f = _wfopen(file.c_str(), L"w")) fclose(f);
        _wfreopen(file.c_str(), L"a", stdout);
        _wfreopen(file.c_str(), L"a", stderr);
        setvbuf(stderr, nullptr, _IONBF, 0);
        return;
    }
    auto redirected = [](DWORD which) {
        HANDLE h = GetStdHandle(which);
        if (h == nullptr || h == INVALID_HANDLE_VALUE) return false;
        const DWORD type = GetFileType(h);
        return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
    };
    const bool out_redirected = redirected(STD_OUTPUT_HANDLE), err_redirected = redirected(STD_ERROR_HANDLE);
    if (out_redirected && err_redirected) return;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        if (!out_redirected) freopen("CONOUT$", "w", stdout);
        if (!err_redirected) freopen("CONOUT$", "w", stderr);
        fputs("\n", stderr);  // the prompt was already printed: start on a fresh line
        return;
    }
    // Emptied once, then both streams append to it (each write lands at the end, so they don't overwrite each other).
    const fs::path log = gauntlet::app_folder() / "log.txt";
    if (FILE* f = _wfopen(log.c_str(), L"w")) fclose(f);
    if (!out_redirected) _wfreopen(log.c_str(), L"a", stdout);
    if (!err_redirected) _wfreopen(log.c_str(), L"a", stderr);
    setvbuf(stderr, nullptr, _IONBF, 0);
}

static SDL_Window* window = nullptr;

// SDL and the window are created in main(), before the launcher, and reused by the game.
static void init_sdl() {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    // The window uses the icon embedded in the executable (src/app.rc, resource 1).
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
    // The controller only counts while this window has the focus: it may be in use in another program.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    // The controllers have a thread of their own (gauntlet_input.cpp): events must not touch them here.
    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "Failed to initialize SDL2: %s\n", SDL_GetError());
        std::exit(EXIT_FAILURE);
    }
    window = gauntlet::create_main_window("Gauntlet Legends: Recompiled");
    if (window == nullptr) {
        fprintf(stderr, "Failed to create window: %s\n", SDL_GetError());
        std::exit(EXIT_FAILURE);
    }
    gauntlet::start_controllers();
}

static void set_fullscreen(bool on) {
    SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

static ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
    return {};
}

static ultramodern::renderer::WindowHandle create_window(ultramodern::gfx_callbacks_t::gfx_data_t) {
    gauntlet::prepare_game_window(window);
    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    SDL_GetWindowWMInfo(window, &wmInfo);
    return ultramodern::renderer::WindowHandle{ wmInfo.info.win.window, GetCurrentThreadId() };
}

static void update_gfx(void*) {
    static const int watch = gauntlet::watch_this_thread("window");
    gauntlet::still_alive(watch);
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            gauntlet::track_window(window, true, true);
            ultramodern::quit();
            continue;
        }
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            const bool alt_enter = e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT);
            if (e.key.keysym.sym == SDLK_F11 || alt_enter) {
                const bool now = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
                set_fullscreen(!now);
                continue;
            }
        }
        gauntlet::menu::handle_event(e);
    }
    gauntlet::menu::main_thread_tasks();
    gauntlet::track_window(window, true, false);
}

// ---- Audio: plain SDL queue, stereo int16 ----
static SDL_AudioDeviceID audio_device = 0;

static void set_frequency(uint32_t freq) {
    if (audio_device) SDL_CloseAudioDevice(audio_device);
    SDL_AudioSpec want{}, have{};
    want.freq = (int)freq;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    audio_device = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audio_device) SDL_PauseAudioDevice(audio_device, 0);
    printf("[audio] frequency %u Hz\n", freq);
}

static void queue_samples(int16_t* data, size_t sample_count) {
    if (!audio_device) return;
    static std::vector<int16_t> buf;
    buf.resize(sample_count);
    // Channels are swapped by the 32-bit word layout of rdram.
    const int volume = gauntlet::config().volume;   // 0..100
    for (size_t i = 0; i + 1 < sample_count; i += 2) {
        buf[i] = (int16_t)(data[i + 1] * volume / 100);
        buf[i + 1] = (int16_t)(data[i] * volume / 100);
    }
    SDL_QueueAudio(audio_device, buf.data(), (Uint32)(sample_count * sizeof(int16_t)));
}

static size_t get_frames_remaining() {
    if (!audio_device) return 0;
    return SDL_GetQueuedAudioSize(audio_device) / (2 * sizeof(int16_t));
}

// ---- RSP: the game's audio microcode, recompiled with RSPRecomp (recomp/aspMain.toml) ----
extern RspUcodeFunc aspMain;

static RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    if (task->t.type == M_AUDTASK) return aspMain;
    fprintf(stderr, "[rsp] no microcode for task type %u ucode 0x%08X\n", task->t.type, (uint32_t)task->t.ucode);
    return nullptr;
}

// Start the game once the runtime has initialized graphics (no launcher UI).
static void on_gfx_init() {
    static bool started = false;
    if (!started) {
        started = true;
        recomp::start_game(u8"gauntlet.n64.us");
    }
}

static void message_box(const char* msg) {
    fprintf(stderr, "%s\n", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Gauntlet Legends: Recompiled", msg, window);
}

int main(int, char**) {
    setup_log();
    setvbuf(stdout, nullptr, _IONBF, 0);
    timeBeginPeriod(1);
    gauntlet::install_crash_handler();

    const std::u8string game_id = u8"gauntlet.n64.us";
    gauntlet::load_config();
    recomp::register_config_path(gauntlet::app_folder());
    recomp::GameEntry game{
        .rom_hash = 0x88845DB2CBC34EE7ULL,
        .internal_name = "GAUNTLET LEGENDS",
        .game_id = game_id,
        .mod_game_id = "gauntlet_legends",   // mods declare this id in their manifest (mod-sdk)
        .save_type = recomp::SaveType::Eep4k,
        .is_enabled = true,
        .decompression_routine = gauntlet_flat_image,
        .has_compressed_code = true,
        .entrypoint_address = (gpr)(int32_t)0x80200000,
        .entrypoint = gauntlet_boot_entry,
    };
    recomp::register_game(game);
    gauntlet::register_overlays();
    gauntlet::register_mod_api();

    // A ROM path on the command line is installed first (the launcher then shows it as ready). Read as UTF-16: the
    // path may have characters outside the ANSI code page.
    bool rom_passed = false;
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        if (argc > 1) {
            std::u8string id = game_id;
            rom_passed = recomp::select_rom(fs::path{ argv[1] }, id) == recomp::RomValidationError::Good;
            if (!rom_passed) fprintf(stderr, "[rom] the file given is not Gauntlet Legends (USA) or could not be read\n");
        }
        LocalFree(argv);
    }
    // RecompLauncher has already asked for the ROM and has the settings: go straight to the game.
    const bool direct = rom_passed && !gauntlet::recomp_launcher_data().empty();

    init_sdl();
    if (!gauntlet::run_launcher(window, direct)) {
        const bool released = gauntlet::stop_controllers();
        SDL_DestroyWindow(window);
        if (released) SDL_Quit();
        timeEndPeriod(1);
        return EXIT_SUCCESS;
    }

    gauntlet::menu::install(window);
    recomp::rsp::callbacks_t rsp_callbacks{ .get_rsp_microcode = get_rsp_microcode };
    ultramodern::renderer::callbacks_t renderer_callbacks{ .create_render_context = gauntlet::create_render_context };
    ultramodern::gfx_callbacks_t gfx_callbacks{ .create_gfx = create_gfx, .create_window = create_window, .update_gfx = update_gfx };
    ultramodern::audio_callbacks_t audio_callbacks{ .queue_samples = queue_samples, .get_frames_remaining = get_frames_remaining, .set_frequency = set_frequency };
    ultramodern::input::callbacks_t input_callbacks{
        .poll_input = gauntlet::poll_input,
        .get_input = gauntlet::get_input,
        .set_rumble = gauntlet::set_rumble,
        .get_connected_device_info = gauntlet::get_connected_device_info,
    };
    ultramodern::events::callbacks_t events_callbacks{ .vi_callback = gauntlet::achievements::on_vi, .gfx_init_callback = on_gfx_init };
    ultramodern::error_handling::callbacks_t error_callbacks{ .message_box = message_box };
    ultramodern::threads::callbacks_t threads_callbacks{};

    recomp::start({ 0, 1, 0 }, {}, rsp_callbacks, renderer_callbacks, audio_callbacks, input_callbacks,
        gfx_callbacks, events_callbacks, error_callbacks, threads_callbacks);

    gauntlet::achievements::stop();
    gauntlet::stop_controllers();
    timeEndPeriod(1);
    return EXIT_SUCCESS;
}
