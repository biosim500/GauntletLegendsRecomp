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

#include "SDL.h"
#include "SDL_syswm.h"

#include "recomp.h"
#include "librecomp/game.hpp"
#include "librecomp/rsp.hpp"
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/error_handling.hpp"

#include "gauntlet.h"
#include "gauntlet_config.h"

namespace fs = std::filesystem;

// The program has no console of its own. Its output (stdout and stderr) goes, in order of preference:
// to a file or pipe the parent redirected it to; to the terminal it was started from; else to log.txt in the app
// folder (%LOCALAPPDATA%\GauntletRecompiled), rewritten on each run.
static void setup_log() {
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
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "Failed to initialize SDL2: %s\n", SDL_GetError());
        std::exit(EXIT_FAILURE);
    }
    window = SDL_CreateWindow("Gauntlet Legends: Recompiled", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1280, 960, SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN | SDL_WINDOW_ALLOW_HIGHDPI);
    if (window == nullptr) {
        fprintf(stderr, "Failed to create window: %s\n", SDL_GetError());
        std::exit(EXIT_FAILURE);
    }
}

static void set_fullscreen(bool on) {
    SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

static ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
    return {};
}

// With "Expand" the picture fills the window's shape, so a 4:3 window would look just like the original:
// open a widescreen window instead (16:9 with the same height, fitted to the screen).
static void fit_window_to_aspect() {
    if (gauntlet::config().aspect != 1 || gauntlet::config().fullscreen) return;
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (h <= 0 || w * 9 >= h * 16 - 16) return;
    SDL_Rect usable{};
    SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(window), &usable);
    int new_h = h, new_w = h * 16 / 9;
    if (usable.w > 0 && new_w > usable.w - 40) { new_w = usable.w - 40; new_h = new_w * 9 / 16; }
    if (usable.h > 0 && new_h > usable.h - 80) { new_h = usable.h - 80; new_w = new_h * 16 / 9; }
    SDL_SetWindowSize(window, new_w, new_h);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetWindowDisplayIndex(window)), SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetWindowDisplayIndex(window)));
}

static ultramodern::renderer::WindowHandle create_window(ultramodern::gfx_callbacks_t::gfx_data_t) {
    fit_window_to_aspect();
    set_fullscreen(gauntlet::config().fullscreen);
    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    SDL_GetWindowWMInfo(window, &wmInfo);
    return ultramodern::renderer::WindowHandle{ wmInfo.info.win.window, GetCurrentThreadId() };
}

static void update_gfx(void*) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            ultramodern::quit();
        }
        else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            const bool alt_enter = e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT);
            if (e.key.keysym.sym == SDLK_F11 || alt_enter) {
                const bool now = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
                set_fullscreen(!now);
            }
        }
    }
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

int main(int argc, char** argv) {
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

    // A ROM path on the command line is installed first (the launcher then shows it as ready).
    if (argc > 1) {
        std::u8string id = game_id;
        if (recomp::select_rom(fs::path{ argv[1] }, id) != recomp::RomValidationError::Good) {
            fprintf(stderr, "[rom] %s is not Gauntlet Legends (USA) or could not be read\n", argv[1]);
        }
    }

    init_sdl();
    if (!gauntlet::run_launcher(window)) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        timeEndPeriod(1);
        return EXIT_SUCCESS;
    }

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
    ultramodern::events::callbacks_t events_callbacks{ .gfx_init_callback = on_gfx_init };
    ultramodern::error_handling::callbacks_t error_callbacks{ .message_box = message_box };
    ultramodern::threads::callbacks_t threads_callbacks{};

    recomp::start({ 0, 1, 0 }, {}, rsp_callbacks, renderer_callbacks, audio_callbacks, input_callbacks,
        gfx_callbacks, events_callbacks, error_callbacks, threads_callbacks);

    timeEndPeriod(1);
    return EXIT_SUCCESS;
}
