#include <algorithm>
#include <cstdlib>
// Gauntlet Legends: Recompiled - minimal host (SDL window, RT64, N64ModernRuntime).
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

namespace fs = std::filesystem;

static SDL_Window* window = nullptr;

static ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "Failed to initialize SDL2: %s\n", SDL_GetError());
        std::exit(EXIT_FAILURE);
    }
    return {};
}

static ultramodern::renderer::WindowHandle create_window(ultramodern::gfx_callbacks_t::gfx_data_t) {
    window = SDL_CreateWindow("Gauntlet Legends: Recompiled", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1280, 960, SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN);
    if (window == nullptr) {
        fprintf(stderr, "Failed to create window: %s\n", SDL_GetError());
        std::exit(EXIT_FAILURE);
    }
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
    for (size_t i = 0; i + 1 < sample_count; i += 2) {
        buf[i] = data[i + 1];
        buf[i + 1] = data[i];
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

static fs::path find_rom(int argc, char** argv) {
    if (argc > 1) return fs::path{ argv[1] };
    const char* candidates[] = { "Gauntlet Legends (USA).z64", "baserom.z64" };
    for (const char* c : candidates) {
        if (fs::exists(c)) return c;
    }
    return {};
}

static fs::path app_folder() {
    char* appdata = std::getenv("LOCALAPPDATA");
    fs::path p = appdata ? fs::path{ appdata } / "GauntletRecompiled" : fs::path{ "." } / "config";
    fs::create_directories(p);
    return p;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    timeBeginPeriod(1);
    gauntlet::install_crash_handler();

    const std::u8string game_id = u8"gauntlet.n64.us";
    recomp::register_config_path(app_folder());
    recomp::GameEntry game{
        .rom_hash = 0x88845DB2CBC34EE7ULL,
        .internal_name = "GAUNTLET LEGENDS",
        .game_id = game_id,
        .mod_game_id = "",
        .save_type = recomp::SaveType::Eep4k,
        .is_enabled = true,
        .entrypoint_address = (gpr)(int32_t)0x80200000,
        .entrypoint = gauntlet_boot_entry,
    };
    recomp::register_game(game);
    gauntlet::register_overlays();

    fs::path rom_path = find_rom(argc, argv);
    if (rom_path.empty()) {
        message_box("ROM not found. Pass the path to 'Gauntlet Legends (USA).z64' as the first argument.");
        return EXIT_FAILURE;
    }
    std::u8string selected_id = game_id;
    recomp::RomValidationError rom_err = recomp::select_rom(rom_path, selected_id);
    if (rom_err != recomp::RomValidationError::Good) {
        message_box("The ROM is not Gauntlet Legends (USA) or could not be read.");
        return EXIT_FAILURE;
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
