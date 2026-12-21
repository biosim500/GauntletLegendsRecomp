#ifndef GAUNTLET_UI_H
#define GAUNTLET_UI_H

#include "SDL.h"
#include "RmlUi/Core.h"

// The launcher's pages (launcher.rml), used both by the launcher before the game and by the in-game menu.
// Only one of them exists at a time; all calls come from the thread that owns the RmlUi context.
namespace gauntlet::ui {
    enum class Request { None, Start, Quit };   // Start: start the game (launcher) or resume it (in-game menu)

    void use_unicode_files();   // before Rml::Initialise: RmlUi's own fopen fails in folders with accents
    void load_fonts();
    Rml::ElementDocument* create(Rml::Context* ctx, bool in_game);
    void show();                                 // in-game: reload the settings and open on the first page
    void resize(int width, int height);
    void process_event(const SDL_Event& ev);
    void update();                               // before rendering: animations, focus, saving changed settings
    Request take_request();
    int take_fullscreen();                       // in-game: -1 no change asked, 0 windowed, 1 fullscreen
    bool capturing();                            // a control is waiting for a key or button to remap
    void log_rml_message(Rml::Log::Type type, const Rml::String& message);
}

#endif
