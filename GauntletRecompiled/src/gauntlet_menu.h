#ifndef GAUNTLET_MENU_H
#define GAUNTLET_MENU_H

#include "SDL.h"

// In-game menu (ingame_menu.cpp): Esc or the gamepad's Back / Create button opens it; the game keeps running
// behind it without input.
namespace gauntlet::menu {
    void install(SDL_Window* window);          // before the renderer starts: sets RT64's render hooks
    bool handle_event(const SDL_Event& ev);    // main thread; true when the menu took the event
    void main_thread_tasks();                  // main thread, every frame: window changes and quitting
    bool is_open();
}

#endif
