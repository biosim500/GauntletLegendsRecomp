// Remembers the window between runs: size, position, maximized and fullscreen (window_* and fullscreen in config.ini).
#include <algorithm>

#include "SDL.h"
#include "gauntlet_config.h"

namespace {
    constexpr int default_w = 1280, default_h = 960;
    constexpr int min_w = 320, min_h = 240;

    // Enough of the window's top edge must be on a screen for it to be seen and dragged (a monitor may be gone).
    bool reachable(int x, int y, int w) {
        for (int i = 0; i < SDL_GetNumVideoDisplays(); i++) {
            SDL_Rect area{};
            if (SDL_GetDisplayUsableBounds(i, &area) != 0) continue;
            const int visible = std::min(x + w, area.x + area.w) - std::max(x, area.x);
            if (visible >= 100 && y >= area.y && y < area.y + area.h - 50) return true;
        }
        return false;
    }

    void center(SDL_Window* window) {
        const int display = SDL_GetWindowDisplayIndex(window);
        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    }

    struct State {
        int x, y, w, h;
        bool maximized, fullscreen;
        bool operator==(const State&) const = default;
    };

    // RecompLauncher's Big Picture mode starts fullscreen, without changing the player's own setting.
    bool big_picture() {
        const char* mode = SDL_getenv("RECOMPLAUNCHER_MODE");
        return mode && SDL_strcmp(mode, "bigpicture") == 0;
    }

    State saved_state() {
        const gauntlet::Config& c = gauntlet::config();
        return { c.window_x, c.window_y, c.window_w, c.window_h, c.window_maximized, c.fullscreen };
    }
}

SDL_Window* gauntlet::create_main_window(const char* title) {
    const Config& c = config();
    int x = SDL_WINDOWPOS_CENTERED, y = SDL_WINDOWPOS_CENTERED, w = default_w, h = default_h;
    if (c.window_w >= min_w && c.window_h >= min_h) {
        w = c.window_w;
        h = c.window_h;
        if (reachable(c.window_x, c.window_y, w)) { x = c.window_x; y = c.window_y; }
    }
    SDL_Window* window = SDL_CreateWindow(title, x, y, w, h,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN | SDL_WINDOW_ALLOW_HIGHDPI);
    if (window && c.window_maximized) SDL_MaximizeWindow(window);
    return window;
}

// With "Expand" the picture fills the window's shape, so a 4:3 window would look just like the original. The window
// takes the shape of the aspect setting (same height, fitted to the screen) when that setting is new to it; after
// that, the size the player leaves it at is kept.
void gauntlet::prepare_game_window(SDL_Window* window) {
    Config& c = config();
    const bool shaped = c.window_aspect == c.aspect;
    c.window_aspect = c.aspect;
    if (!shaped && !(SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)) {
        const int rw = c.aspect == 1 ? 16 : 4, rh = c.aspect == 1 ? 9 : 3;
        int w = 0, h = 0;
        SDL_GetWindowSize(window, &w, &h);
        int new_w = h * rw / rh, new_h = h;
        SDL_Rect usable{};
        SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(window), &usable);
        if (usable.w > 0 && new_w > usable.w - 40) { new_w = usable.w - 40; new_h = new_w * rh / rw; }
        if (usable.h > 0 && new_h > usable.h - 80) { new_h = usable.h - 80; new_w = new_h * rw / rh; }
        if (new_w != w || new_h != h) {
            SDL_SetWindowSize(window, new_w, new_h);
            center(window);
        }
    }
    SDL_SetWindowFullscreen(window, c.fullscreen || big_picture() ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

// Called often from the window's thread: saves the window's state once it has settled, or right away when closing.
// The size and position kept are those of the normal window, to go back to from maximized or fullscreen.
void gauntlet::track_window(SDL_Window* window, bool in_game, bool closing) {
    std::lock_guard lock{ config_mutex() };
    static State pending = saved_state();
    static Uint32 changed_at = 0;

    State now = saved_state();
    const Uint32 flags = SDL_GetWindowFlags(window);
    const bool fullscreen = (flags & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (in_game && !big_picture()) now.fullscreen = fullscreen;   // the launcher is always windowed; there it is just a setting
    if (!fullscreen && !(flags & SDL_WINDOW_MINIMIZED)) {
        now.maximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
        if (!now.maximized) {
            SDL_GetWindowPosition(window, &now.x, &now.y);
            SDL_GetWindowSize(window, &now.w, &now.h);
        }
    }

    if (now != pending) {
        pending = now;
        changed_at = SDL_GetTicks();
    }
    if (now == saved_state() || (!closing && SDL_GetTicks() - changed_at < 700)) return;
    Config& c = config();
    c.window_x = now.x; c.window_y = now.y; c.window_w = now.w; c.window_h = now.h;
    c.window_maximized = now.maximized;
    c.fullscreen = now.fullscreen;
    save_config();
}
