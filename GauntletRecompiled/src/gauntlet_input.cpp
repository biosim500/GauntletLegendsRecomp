// SDL input: game controllers (up to 4 players, same mapping) plus keyboard for player 1.
// The mapping comes from gauntlet_bindings and can be changed in the launcher.
#include <algorithm>
#include <mutex>
#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>
#include "SDL.h"
#include "gauntlet.h"
#include "gauntlet_bindings.h"
#include "gauntlet_menu.h"

namespace {
    struct PadState { uint16_t buttons = 0; float x = 0, y = 0; bool connected = false; };
    std::array<PadState, 4> pads{};
    std::array<SDL_GameController*, 4> controllers{};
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

    float axis(SDL_GameController* c, SDL_GameControllerAxis a) {
        float v = SDL_GameControllerGetAxis(c, a) / 32767.0f;
        return std::fabs(v) < 0.15f ? 0.0f : std::clamp(v, -1.0f, 1.0f);
    }

    void refresh_controllers() {
        for (int i = 0, slot = 0; i < SDL_NumJoysticks() && slot < 4; i++) {
            if (!SDL_IsGameController(i)) continue;
            if (!controllers[slot]) controllers[slot] = SDL_GameControllerOpen(i);
            slot++;
        }
    }

    void apply(PadState& s, const CompiledAction& a, bool& pushed_x, bool& pushed_y) {
        s.buttons |= a.n64_button;
        if (a.stick_x != 0) { s.x = (float)a.stick_x; pushed_x = true; }
        if (a.stick_y != 0) { s.y = (float)a.stick_y; pushed_y = true; }
    }
}

void gauntlet::poll_input() {
    std::lock_guard lock{ input_mutex };
    if (compiled_version != bindings::version()) compile_bindings();
    refresh_controllers();
    for (int p = 0; p < 4; p++) {
        PadState s{};
        bool pushed_x = false, pushed_y = false;
        SDL_GameController* c = controllers[p];
        if (c && SDL_GameControllerGetAttached(c)) {
            s.connected = true;
            // The left stick always moves; mapped inputs for the stick directions push it fully.
            s.x = axis(c, SDL_CONTROLLER_AXIS_LEFTX);
            s.y = -axis(c, SDL_CONTROLLER_AXIS_LEFTY);
            for (const CompiledAction& a : compiled) {
                bool on = false;
                for (SDL_GameControllerButton btn : a.buttons) on |= SDL_GameControllerGetButton(c, btn) != 0;
                for (auto [ax, sign] : a.axes) on |= axis(c, ax) * sign > 0.5f;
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
    if (controller_num < 0 || controller_num >= 4 || !controllers[controller_num]) return;
    SDL_GameControllerRumble(controllers[controller_num], rumble ? 0xC000 : 0, rumble ? 0xC000 : 0, 200);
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
