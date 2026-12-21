// Button mapping table, defaults and display names (see gauntlet_bindings.h).
#include <atomic>
#include <cstdlib>
#include <cstring>

#include "gauntlet_bindings.h"
#include "gauntlet_config.h"

namespace {
    using gauntlet::bindings::Action;

    enum : uint16_t {
        BTN_CR = 0x0001, BTN_CL = 0x0002, BTN_CD = 0x0004, BTN_CU = 0x0008,
        BTN_R = 0x0010, BTN_L = 0x0020,
        BTN_DR = 0x0100, BTN_DL = 0x0200, BTN_DD = 0x0400, BTN_DU = 0x0800,
        BTN_START = 0x1000, BTN_Z = 0x2000, BTN_B = 0x4000, BTN_A = 0x8000,
    };

    // Keyboard defaults are scancode numbers: Up 82, Down 81, Left 80, Right 79, X 27, C 6, Z 29, Return 40,
    // Q 20, W 26, I 12, K 14, J 13, L 15.
    const std::vector<Action> table = {
        { "a",     BTN_A,     0, 0, "a",                           "27", "A (atacar)",          "A (attack)" },
        { "b",     BTN_B,     0, 0, "x",                           "6",  "B (magia)",           "B (magic)" },
        { "z",     BTN_Z,     0, 0, "+lefttrigger",                "29", "Z",                   "Z" },
        { "start", BTN_START, 0, 0, "start",                       "40", "Start",               "Start" },
        { "l",     BTN_L,     0, 0, "leftshoulder",                "20", "L",                   "L" },
        { "r",     BTN_R,     0, 0, "rightshoulder,+righttrigger", "26", "R",                   "R" },
        { "cu",    BTN_CU,    0, 0, "-righty",                     "12", "C cima",              "C up" },
        { "cd",    BTN_CD,    0, 0, "+righty,b",                   "14", "C baixo",             "C down" },
        { "cl",    BTN_CL,    0, 0, "-rightx,y",                   "13", "C esquerda",          "C left" },
        { "cr",    BTN_CR,    0, 0, "+rightx",                     "15", "C direita",           "C right" },
        { "du",    BTN_DU,    0, 0, "dpup",                        "",   "D-pad cima",          "D-pad up" },
        { "dd",    BTN_DD,    0, 0, "dpdown",                      "",   "D-pad baixo",         "D-pad down" },
        { "dl",    BTN_DL,    0, 0, "dpleft",                      "",   "D-pad esquerda",      "D-pad left" },
        { "dr",    BTN_DR,    0, 0, "dpright",                     "",   "D-pad direita",       "D-pad right" },
        { "up",    0,         0, 1, "",                            "82", "Analógico cima",      "Stick up" },
        { "down",  0,         0, -1, "",                           "81", "Analógico baixo",     "Stick down" },
        { "left",  0,         -1, 0, "",                           "80", "Analógico esquerda",  "Stick left" },
        { "right", 0,         1, 0, "",                            "79", "Analógico direita",   "Stick right" },
    };

    std::atomic<uint32_t> counter = 1;

    std::string config_key(const std::string& id, bool pad) { return (pad ? "pad_" : "key_") + id; }

    const Action* find(const std::string& id) {
        for (const Action& a : table) if (id == a.id) return &a;
        return nullptr;
    }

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

    std::string pad_name(const std::string& t, bool pt) {
        struct Name { const char* token; const char* pt; const char* en; };
        static const Name names[] = {
            { "a", "A / Cross", "A / Cross" }, { "b", "B / Círculo", "B / Circle" },
            { "x", "X / Quadrado", "X / Square" }, { "y", "Y / Triângulo", "Y / Triangle" },
            { "back", "Back / Share", "Back / Share" }, { "guide", "Guide / PS", "Guide / PS" },
            { "start", "Start / Options", "Start / Options" },
            { "leftstick", "L3", "L3" }, { "rightstick", "R3", "R3" },
            { "leftshoulder", "LB / L1", "LB / L1" }, { "rightshoulder", "RB / R1", "RB / R1" },
            { "dpup", "D-pad cima", "D-pad up" }, { "dpdown", "D-pad baixo", "D-pad down" },
            { "dpleft", "D-pad esquerda", "D-pad left" }, { "dpright", "D-pad direita", "D-pad right" },
            { "touchpad", "Touchpad", "Touchpad" }, { "misc1", "Mic / Captura", "Mic / Capture" },
            { "+lefttrigger", "LT / L2", "LT / L2" }, { "+righttrigger", "RT / R2", "RT / R2" },
            { "-leftx", "Analógico esq. esquerda", "Left stick left" }, { "+leftx", "Analógico esq. direita", "Left stick right" },
            { "-lefty", "Analógico esq. cima", "Left stick up" }, { "+lefty", "Analógico esq. baixo", "Left stick down" },
            { "-rightx", "Analógico dir. esquerda", "Right stick left" }, { "+rightx", "Analógico dir. direita", "Right stick right" },
            { "-righty", "Analógico dir. cima", "Right stick up" }, { "+righty", "Analógico dir. baixo", "Right stick down" },
        };
        for (const Name& n : names) if (t == n.token) return pt ? n.pt : n.en;
        return t;
    }
}

const std::vector<Action>& gauntlet::bindings::actions() { return table; }

std::string gauntlet::bindings::get(const std::string& id, bool pad) {
    std::lock_guard lock{ gauntlet::config_mutex() };
    const auto& stored = gauntlet::config().bindings;
    auto it = stored.find(config_key(id, pad));
    if (it != stored.end()) return it->second;
    const Action* a = find(id);
    return a ? (pad ? a->pad_default : a->key_default) : "";
}

void gauntlet::bindings::set(const std::string& id, bool pad, const std::string& tokens) {
    std::lock_guard lock{ gauntlet::config_mutex() };
    gauntlet::config().bindings[config_key(id, pad)] = tokens;
    counter++;
}

void gauntlet::bindings::reset_all() {
    std::lock_guard lock{ gauntlet::config_mutex() };
    gauntlet::config().bindings.clear();
    counter++;
}

uint32_t gauntlet::bindings::version() { return counter; }

std::string gauntlet::bindings::display(const std::string& tokens, bool pad, bool pt) {
    std::string out;
    for (const std::string& t : split(tokens)) {
        std::string name;
        if (pad) name = pad_name(t, pt);
        else {
            const char* n = SDL_GetScancodeName((SDL_Scancode)std::atoi(t.c_str()));
            name = (n && *n) ? n : "?";
        }
        if (!out.empty()) out += "  ·  ";
        out += name;
    }
    return out.empty() ? "—" : out;
}

std::string gauntlet::bindings::pad_button_token(SDL_GameControllerButton button) {
    const char* n = SDL_GameControllerGetStringForButton(button);
    return n ? n : "";
}

std::string gauntlet::bindings::pad_axis_token(SDL_GameControllerAxis axis, int sign) {
    const char* n = SDL_GameControllerGetStringForAxis(axis);
    return n ? std::string(sign < 0 ? "-" : "+") + n : "";
}

std::string gauntlet::bindings::key_token(SDL_Scancode code) { return std::to_string((int)code); }
