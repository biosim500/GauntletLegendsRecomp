#ifndef GAUNTLET_CONFIG_H
#define GAUNTLET_CONFIG_H

#include <filesystem>
#include <map>
#include <mutex>
#include <string>

struct SDL_Window;

namespace gauntlet {
    // User settings, saved as key=value lines in config.ini in the app data folder.
    struct Config {
        std::string language;          // "pt" or "en"; empty = pick from the system language
        bool skip_launcher = false;

        // Graphics
        int resolution = 0;            // 0 = fit the window, 1 = original (N64), 2..4 = fixed multiplier
        int aspect = 0;                // 0 = original 4:3, 1 = expand to the window
        int msaa = 0;                  // 0 = off, 1 = 2x, 2 = 4x, 3 = 8x
        int refresh = 0;               // 0 = original, 1 = monitor refresh rate (interpolated)
        int upscale_2d = 1;            // 0 = original, 1 = scaled only, 2 = all
        bool three_point = true;       // N64 three-point texture filter
        bool fullscreen = false;
        int graphics_api = 0;          // 0 = automatic, 1 = D3D12, 2 = Vulkan

        // Window, as it was left (window_state.cpp). The size is 0 until the first save.
        int window_x = 0, window_y = 0, window_w = 0, window_h = 0;
        bool window_maximized = false;
        int window_aspect = -1;        // aspect setting the window was last shaped for

        // Sound
        int volume = 100;              // 0..100

        // Controls: pad_<id> / key_<id> entries that differ from the defaults (gauntlet_bindings.cpp)
        std::map<std::string, std::string> bindings;
    };

    Config& config();
    std::recursive_mutex& config_mutex();      // in the game, the window, the menu and the input use the settings from their own threads
    std::filesystem::path app_folder();
    std::filesystem::path recomp_launcher_data();     // RecompLauncher's data folder; empty without it
    std::string utf8(const std::filesystem::path& p);  // for RmlUi and logs; path::string() throws outside the ANSI code page
    void load_config();
    void save_config();

    std::filesystem::path pak_file();                 // gauntlet_pak.cpp
    // launcher.cpp: true = start the game, false = quit. direct = no launcher window when the ROM is ready.
    bool run_launcher(SDL_Window* window, bool direct);

    // window_state.cpp
    SDL_Window* create_main_window(const char* title);
    void prepare_game_window(SDL_Window* window);
    void track_window(SDL_Window* window, bool in_game, bool closing);
}

#endif
