#ifndef GAUNTLET_CONFIG_H
#define GAUNTLET_CONFIG_H

#include <filesystem>
#include <map>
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

        // Sound
        int volume = 100;              // 0..100

        // Controls: pad_<id> / key_<id> entries that differ from the defaults (gauntlet_bindings.cpp)
        std::map<std::string, std::string> bindings;
    };

    Config& config();
    std::filesystem::path app_folder();
    void load_config();
    void save_config();

    std::filesystem::path pak_file();                 // gauntlet_pak.cpp
    bool run_launcher(SDL_Window* window);     // launcher.cpp: true = start the game, false = quit
}

#endif
