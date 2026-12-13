// Minimal SDL input: game controllers (up to 4 players) plus keyboard for player 1.
#include <mutex>
#include <array>
#include <cmath>
#include "SDL.h"
#include "gauntlet.h"

namespace {
    enum N64Button : uint16_t {
        BTN_CR = 0x0001, BTN_CL = 0x0002, BTN_CD = 0x0004, BTN_CU = 0x0008,
        BTN_R = 0x0010, BTN_L = 0x0020,
        BTN_DR = 0x0100, BTN_DL = 0x0200, BTN_DD = 0x0400, BTN_DU = 0x0800,
        BTN_START = 0x1000, BTN_Z = 0x2000, BTN_B = 0x4000, BTN_A = 0x8000,
    };

    struct PadState { uint16_t buttons = 0; float x = 0, y = 0; bool connected = false; };
    std::array<PadState, 4> pads{};
    std::array<SDL_GameController*, 4> controllers{};
    std::mutex input_mutex;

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
}

void gauntlet::poll_input() {
    std::lock_guard lock{ input_mutex };
    refresh_controllers();
    for (int p = 0; p < 4; p++) {
        PadState s{};
        SDL_GameController* c = controllers[p];
        if (c && SDL_GameControllerGetAttached(c)) {
            s.connected = true;
            auto b = [&](SDL_GameControllerButton btn, uint16_t n64) { if (SDL_GameControllerGetButton(c, btn)) s.buttons |= n64; };
            b(SDL_CONTROLLER_BUTTON_A, BTN_A);
            b(SDL_CONTROLLER_BUTTON_X, BTN_B);
            b(SDL_CONTROLLER_BUTTON_START, BTN_START);
            b(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, BTN_L);
            b(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, BTN_R);
            b(SDL_CONTROLLER_BUTTON_DPAD_UP, BTN_DU);
            b(SDL_CONTROLLER_BUTTON_DPAD_DOWN, BTN_DD);
            b(SDL_CONTROLLER_BUTTON_DPAD_LEFT, BTN_DL);
            b(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, BTN_DR);
            if (axis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 0.5f) s.buttons |= BTN_Z;
            if (axis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 0.5f) s.buttons |= BTN_R;
            float rx = axis(c, SDL_CONTROLLER_AXIS_RIGHTX), ry = axis(c, SDL_CONTROLLER_AXIS_RIGHTY);
            if (rx > 0.5f) s.buttons |= BTN_CR;
            if (rx < -0.5f) s.buttons |= BTN_CL;
            if (ry > 0.5f) s.buttons |= BTN_CD;
            if (ry < -0.5f) s.buttons |= BTN_CU;
            b(SDL_CONTROLLER_BUTTON_Y, BTN_CL);
            b(SDL_CONTROLLER_BUTTON_B, BTN_CD);
            s.x = axis(c, SDL_CONTROLLER_AXIS_LEFTX);
            s.y = -axis(c, SDL_CONTROLLER_AXIS_LEFTY);
        }
        if (p == 0) {
            // Keyboard: arrows = stick, X = A, C = B, Z = Z, Enter = Start, Q/W = L/R, IJKL = C buttons
            const Uint8* k = SDL_GetKeyboardState(nullptr);
            s.connected = true;
            if (k[SDL_SCANCODE_LEFT]) s.x = -1; if (k[SDL_SCANCODE_RIGHT]) s.x = 1;
            if (k[SDL_SCANCODE_UP]) s.y = 1; if (k[SDL_SCANCODE_DOWN]) s.y = -1;
            if (k[SDL_SCANCODE_X]) s.buttons |= BTN_A;
            if (k[SDL_SCANCODE_C]) s.buttons |= BTN_B;
            if (k[SDL_SCANCODE_Z]) s.buttons |= BTN_Z;
            if (k[SDL_SCANCODE_RETURN]) s.buttons |= BTN_START;
            if (k[SDL_SCANCODE_Q]) s.buttons |= BTN_L;
            if (k[SDL_SCANCODE_W]) s.buttons |= BTN_R;
            if (k[SDL_SCANCODE_I]) s.buttons |= BTN_CU;
            if (k[SDL_SCANCODE_K]) s.buttons |= BTN_CD;
            if (k[SDL_SCANCODE_J]) s.buttons |= BTN_CL;
            if (k[SDL_SCANCODE_L]) s.buttons |= BTN_CR;
        }
        pads[p] = s;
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
