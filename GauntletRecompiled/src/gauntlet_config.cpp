// User settings file (config.ini in %LOCALAPPDATA%\GauntletRecompiled).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "gauntlet_config.h"

namespace fs = std::filesystem;

namespace {
    gauntlet::Config current;

    fs::path config_file() { return gauntlet::app_folder() / "config.ini"; }

    int to_int(const std::string& s, int lo, int hi, int fallback) {
        char* end = nullptr;
        long v = std::strtol(s.c_str(), &end, 10);
        if (end == s.c_str()) return fallback;
        return (int)std::clamp<long>(v, lo, hi);
    }
}

gauntlet::Config& gauntlet::config() { return current; }

std::recursive_mutex& gauntlet::config_mutex() {
    static std::recursive_mutex mutex;
    return mutex;
}

// RecompLauncher (recomplauncher.json) gives the game one folder for everything it writes, and passes it here.
fs::path gauntlet::recomp_launcher_data() {
    wchar_t buf[32768];
    const DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", buf, (DWORD)std::size(buf));
    return (n > 0 && n < std::size(buf)) ? fs::path{ buf } : fs::path{};
}

std::string gauntlet::utf8(const fs::path& p) {
    const std::u8string s = p.u8string();
    return { s.begin(), s.end() };
}

fs::path gauntlet::app_folder() {
    fs::path p = recomp_launcher_data();
    if (p.empty()) {
        const char* appdata = std::getenv("LOCALAPPDATA");
        p = appdata ? fs::path{ appdata } / "GauntletRecompiled" : fs::path{ "." } / "config";
    }
    std::error_code ec;
    fs::create_directories(p, ec);
    return p;
}

void gauntlet::load_config() {
    Config c{};
    std::ifstream in{ config_file() };
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos || line[0] == '#') continue;
        std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        while (!value.empty() && (value.back() == '\r' || value.back() == ' ')) value.pop_back();
        if (key == "language") c.language = (value == "pt" || value == "en") ? value : "";
        else if (key == "skip_launcher") c.skip_launcher = value == "1";
        else if (key == "resolution") c.resolution = to_int(value, 0, 4, c.resolution);
        else if (key == "aspect") c.aspect = to_int(value, 0, 1, c.aspect);
        else if (key == "msaa") c.msaa = to_int(value, 0, 3, c.msaa);
        else if (key == "refresh") c.refresh = to_int(value, 0, 1, c.refresh);
        else if (key == "upscale_2d") c.upscale_2d = to_int(value, 0, 2, c.upscale_2d);
        else if (key == "three_point") c.three_point = value != "0";
        else if (key == "fullscreen") c.fullscreen = value == "1";
        else if (key == "graphics_api") c.graphics_api = to_int(value, 0, 2, c.graphics_api);
        else if (key == "volume") c.volume = to_int(value, 0, 100, c.volume);
        else if (key == "window_x") c.window_x = to_int(value, -100000, 100000, 0);
        else if (key == "window_y") c.window_y = to_int(value, -100000, 100000, 0);
        else if (key == "window_w") c.window_w = to_int(value, 0, 16384, 0);
        else if (key == "window_h") c.window_h = to_int(value, 0, 16384, 0);
        else if (key == "window_maximized") c.window_maximized = value == "1";
        else if (key == "window_aspect") c.window_aspect = to_int(value, -1, 1, -1);
        else if (key.rfind("pad_", 0) == 0 || key.rfind("key_", 0) == 0) c.bindings[key] = value;
    }
    current = c;
}

void gauntlet::save_config() {
    std::lock_guard lock{ config_mutex() };
    const Config& c = current;
    fs::path tmp = config_file();
    tmp += ".tmp";
    {
        std::ofstream out{ tmp, std::ios::trunc };
        out << "# Gauntlet Legends: Recompiled settings\n"
            << "language=" << c.language << "\n"
            << "skip_launcher=" << (c.skip_launcher ? 1 : 0) << "\n"
            << "resolution=" << c.resolution << "\n"
            << "aspect=" << c.aspect << "\n"
            << "msaa=" << c.msaa << "\n"
            << "refresh=" << c.refresh << "\n"
            << "upscale_2d=" << c.upscale_2d << "\n"
            << "three_point=" << (c.three_point ? 1 : 0) << "\n"
            << "fullscreen=" << (c.fullscreen ? 1 : 0) << "\n"
            << "graphics_api=" << c.graphics_api << "\n"
            << "volume=" << c.volume << "\n"
            << "window_x=" << c.window_x << "\n"
            << "window_y=" << c.window_y << "\n"
            << "window_w=" << c.window_w << "\n"
            << "window_h=" << c.window_h << "\n"
            << "window_maximized=" << (c.window_maximized ? 1 : 0) << "\n"
            << "window_aspect=" << c.window_aspect << "\n";
        for (const auto& [key, value] : c.bindings) out << key << "=" << value << "\n";
    }
    // Replace the old file in one step; if that fails, write it directly (never lose the user's choice).
    if (!MoveFileExW(tmp.c_str(), config_file().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        fprintf(stderr, "[config] could not replace %s (error %lu), writing it directly\n", utf8(config_file()).c_str(), GetLastError());
        std::error_code ec;
        fs::copy_file(tmp, config_file(), fs::copy_options::overwrite_existing, ec);
        fs::remove(tmp, ec);
    }
    printf("[config] saved: aspect %d, refresh %d\n", c.aspect, c.refresh);
}
