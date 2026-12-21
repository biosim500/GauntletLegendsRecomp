// SDL input: game controllers (up to 4 players, same mapping) plus keyboard for player 1.
// The mapping comes from gauntlet_bindings and can be changed in the launcher.
#include <algorithm>
#include <mutex>
#include <array>
#include <atomic>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <vector>
#include "SDL.h"
#include "gauntlet.h"
#include "gauntlet_bindings.h"
#include "gauntlet_menu.h"

namespace {
    struct PadState { uint16_t buttons = 0; float x = 0, y = 0; bool connected = false; };
    std::array<PadState, 4> pads{};
    std::mutex input_mutex;
    bool hold_until_release = false;   // while and after the in-game menu: the game gets no input

    // The mapping turned into SDL values, rebuilt when it changes.
    struct CompiledAction {
        uint16_t n64_button;
        int stick_x, stick_y;
        std::vector<SDL_GameControllerButton> buttons;
        std::vector<std::pair<SDL_GameControllerAxis, int>> axes;
        std::vector<SDL_Scancode> keys;
    };
    std::vector<CompiledAction> compiled;
    uint32_t compiled_version = 0;

    std::vector<std::string> split(const std::string& s) {
        std::vector<std::string> out;
        size_t start = 0;
        while (start <= s.size()) {
            size_t comma = s.find(',', start);
            if (comma == std::string::npos) comma = s.size();
            if (comma > start) out.push_back(s.substr(start, comma - start));
            start = comma + 1;
        }
        return out;
    }

    void compile_bindings() {
        namespace b = gauntlet::bindings;
        compiled.clear();
        for (const b::Action& a : b::actions()) {
            CompiledAction c{ a.n64_button, a.stick_x, a.stick_y };
            for (const std::string& t : split(b::get(a.id, true))) {
                if (t[0] == '+' || t[0] == '-') {
                    SDL_GameControllerAxis axis = SDL_GameControllerGetAxisFromString(t.c_str() + 1);
                    if (axis != SDL_CONTROLLER_AXIS_INVALID) c.axes.push_back({ axis, t[0] == '-' ? -1 : 1 });
                }
                else {
                    SDL_GameControllerButton button = SDL_GameControllerGetButtonFromString(t.c_str());
                    if (button != SDL_CONTROLLER_BUTTON_INVALID) c.buttons.push_back(button);
                }
            }
            for (const std::string& t : split(b::get(a.id, false))) {
                int code = std::atoi(t.c_str());
                if (code > 0 && code < SDL_NUM_SCANCODES) c.keys.push_back((SDL_Scancode)code);
            }
            compiled.push_back(std::move(c));
        }
        compiled_version = b::version();
    }

    // The game controllers belong to one thread of their own, the only one that calls SDL's joystick functions.
    // Whenever any USB device is plugged in, SDL asks every input device for its details while holding its joystick
    // lock, and some keyboards take very long to answer or never do. On the window's thread that froze the game.
    struct RawPad {
        bool connected = false;
        std::array<bool, SDL_CONTROLLER_BUTTON_MAX> buttons{};
        std::array<float, SDL_CONTROLLER_AXIS_MAX> axes{};
    };
    std::array<RawPad, 4> raw_pads{};               // what the thread read last
    Uint32 raw_time = 0;
    std::mutex raw_mutex;                           // never held while calling SDL
    std::array<std::atomic<int>, 4> rumble_asked{ -1, -1, -1, -1 };   // -1 nothing, 0 stop, 1 rumble
    std::atomic<bool> pads_stop = false, pads_done = true;

    float axis(SDL_GameController* c, SDL_GameControllerAxis a) {
        float v = SDL_GameControllerGetAxis(c, a) / 32767.0f;
        return std::fabs(v) < 0.15f ? 0.0f : std::clamp(v, -1.0f, 1.0f);
    }

    // A controller keeps its player slot until it is unplugged; a new one takes the first free slot.
    void refresh_controllers(std::array<SDL_GameController*, 4>& open) {
        for (SDL_GameController*& c : open) {
            if (c && !SDL_GameControllerGetAttached(c)) { printf("[input] controller %d disconnected\n", (int)(&c - open.data()) + 1); SDL_GameControllerClose(c); c = nullptr; }
        }
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (!SDL_IsGameController(i)) continue;
            const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
            const auto is_open = [id](SDL_GameController* c) {
                return c && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)) == id;
            };
            if (std::any_of(open.begin(), open.end(), is_open)) continue;
            const auto free_slot = std::find(open.begin(), open.end(), nullptr);
            if (free_slot == open.end()) break;
            *free_slot = SDL_GameControllerOpen(i);
            if (*free_slot) printf("[input] controller %d: %s\n", (int)(free_slot - open.begin()) + 1, SDL_GameControllerName(*free_slot));
        }
    }

    void pads_thread() {
        // Started here, not in main(): SDL looks for new devices from the thread that started the joysticks.
        if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
            fprintf(stderr, "[input] no game controllers: %s\n", SDL_GetError());
            pads_done = true;
            return;
        }
        const int watch = gauntlet::watch_this_thread("controllers");
        std::array<SDL_GameController*, 4> open{};
        while (!pads_stop) {
            gauntlet::still_alive(watch);
            SDL_GameControllerUpdate();
            refresh_controllers(open);
            std::array<RawPad, 4> now{};
            for (int p = 0; p < 4; p++) {
                if (!open[p]) continue;
                now[p].connected = true;
                for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
                    now[p].buttons[b] = SDL_GameControllerGetButton(open[p], (SDL_GameControllerButton)b) != 0;
                for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++) now[p].axes[a] = axis(open[p], (SDL_GameControllerAxis)a);
                const int rumble = rumble_asked[p].exchange(-1);
                if (rumble >= 0) SDL_GameControllerRumble(open[p], rumble ? 0xC000 : 0, rumble ? 0xC000 : 0, 200);
            }
            {
                std::lock_guard lock{ raw_mutex };
                raw_pads = now;
                raw_time = SDL_GetTicks();
            }
            SDL_Delay(2);
        }
        for (SDL_GameController* c : open) if (c) SDL_GameControllerClose(c);
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
        gauntlet::stop_watching(watch);
        pads_done = true;
    }

    void apply(PadState& s, const CompiledAction& a, bool& pushed_x, bool& pushed_y) {
        s.buttons |= a.n64_button;
        if (a.stick_x != 0) { s.x = (float)a.stick_x; pushed_x = true; }
        if (a.stick_y != 0) { s.y = (float)a.stick_y; pushed_y = true; }
    }
}

void gauntlet::start_controllers() {
    pads_stop = false;
    pads_done = false;
    std::thread{ pads_thread }.detach();   // may be stuck inside a driver when the program ends
}

bool gauntlet::stop_controllers() {
    pads_stop = true;
    for (int i = 0; i < 100 && !pads_done; i++) SDL_Delay(10);
    return pads_done;
}

void gauntlet::poll_input() {
    std::lock_guard lock{ input_mutex };
    if (compiled_version != bindings::version()) compile_bindings();
    std::array<RawPad, 4> raw;
    {
        std::lock_guard raw_lock{ raw_mutex };
        raw = raw_pads;
        // The controllers' thread is stuck on a device: let go of everything instead of holding the last buttons.
        if (SDL_GetTicks() - raw_time > 500) for (RawPad& r : raw) { r.buttons.fill(false); r.axes.fill(0.0f); }
    }
    for (int p = 0; p < 4; p++) {
        PadState s{};
        bool pushed_x = false, pushed_y = false;
        const RawPad& c = raw[p];
        if (c.connected) {
            s.connected = true;
            // The left stick always moves; mapped inputs for the stick directions push it fully.
            s.x = c.axes[SDL_CONTROLLER_AXIS_LEFTX];
            s.y = -c.axes[SDL_CONTROLLER_AXIS_LEFTY];
            for (const CompiledAction& a : compiled) {
                bool on = false;
                for (SDL_GameControllerButton btn : a.buttons) on |= c.buttons[btn];
                for (auto [ax, sign] : a.axes) on |= c.axes[ax] * sign > 0.5f;
                if (on) apply(s, a, pushed_x, pushed_y);
            }
        }
        if (p == 0) {
            const Uint8* k = SDL_GetKeyboardState(nullptr);
            s.connected = true;
            for (const CompiledAction& a : compiled) {
                bool on = false;
                for (SDL_Scancode code : a.keys) on |= k[code] != 0;
                if (on) apply(s, a, pushed_x, pushed_y);
            }
        }
        pads[p] = s;
    }
    // The in-game menu takes the input while it is open (the game keeps running); after it closes, what is still
    // held from closing it is ignored until released.
    if (menu::is_open()) hold_until_release = true;
    if (hold_until_release) {
        bool held = false;
        for (const PadState& s : pads) held |= s.buttons != 0 || s.x != 0 || s.y != 0;
        if (held) for (PadState& s : pads) { s.buttons = 0; s.x = s.y = 0; }
        else hold_until_release = false;
    }
}

bool gauntlet::get_input(int controller_num, uint16_t* buttons, float* x, float* y) {
    std::lock_guard lock{ input_mutex };
    if (controller_num < 0 || controller_num >= 4 || !pads[controller_num].connected) return false;
    *buttons = pads[controller_num].buttons;
    *x = pads[controller_num].x;
    *y = pads[controller_num].y;
    return true;
}

void gauntlet::set_rumble(int controller_num, bool rumble) {
    if (controller_num < 0 || controller_num >= 4) return;
    rumble_asked[controller_num] = rumble ? 1 : 0;   // sent by the controllers' thread
}

ultramodern::input::connected_device_info_t gauntlet::get_connected_device_info(int controller_num) {
    std::lock_guard lock{ input_mutex };
    if (controller_num < 0 || controller_num >= 4) {
        return { ultramodern::input::Device::None, ultramodern::input::Pak::None };
    }
    bool pad = pads[controller_num].connected;
    // Player 1 is always present: the keyboard drives it when no gamepad is connected.
    bool connected = pad || controller_num == 0;
    // The runtime only reports "something in the accessory slot". Player 1 always has the emulated Controller
    // Pak (gauntlet_pak.cpp), keyboard or not; other players have a slot filled only when a gamepad is there.
    bool has_pak = controller_num == 0 || pad;
    return { connected ? ultramodern::input::Device::Controller : ultramodern::input::Device::None,
             has_pak ? ultramodern::input::Pak::RumblePak : ultramodern::input::Pak::None };
}
