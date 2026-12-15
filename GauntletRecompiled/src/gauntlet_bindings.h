#ifndef GAUNTLET_BINDINGS_H
#define GAUNTLET_BINDINGS_H

#include <cstdint>
#include <string>
#include <vector>

#include "SDL.h"

// Button mapping: which gamepad inputs and keyboard keys press each N64 input.
// Stored in config.ini as pad_<id>=<tokens> and key_<id>=<scancodes>, comma separated.
// Gamepad tokens are SDL button names ("a", "leftshoulder", "dpup") or a signed axis ("+righttrigger", "-righty").
// Keyboard tokens are SDL scancode numbers, which never contain the separator.
namespace gauntlet::bindings {
    struct Action {
        const char* id;
        uint16_t n64_button;      // 0 for the stick directions
        int stick_x, stick_y;     // -1/0/1: the stick direction this action pushes
        const char* pad_default;
        const char* key_default;
        const char* label_pt;
        const char* label_en;
    };

    const std::vector<Action>& actions();

    std::string get(const std::string& id, bool pad);   // current tokens (default when not set)
    void set(const std::string& id, bool pad, const std::string& tokens);
    void reset_all();
    uint32_t version();                                 // changes on every set/reset/load

    std::string display(const std::string& tokens, bool pad, bool pt);
    std::string pad_button_token(SDL_GameControllerButton button);
    std::string pad_axis_token(SDL_GameControllerAxis axis, int sign);
    std::string key_token(SDL_Scancode code);
}

#endif
