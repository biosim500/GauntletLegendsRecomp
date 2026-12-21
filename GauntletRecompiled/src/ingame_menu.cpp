// In-game menu: the launcher's pages (gauntlet_ui.h) drawn over the game by RT64, opened with Esc or the
// gamepad's Back / Create button. The game keeps running behind it but gets no input (gauntlet_input.cpp).
//
// Threads: SDL events arrive on the main thread (update_gfx in main.cpp), which decides when the menu opens
// and passes the events on; the page itself lives on RT64's present thread, in the render hooks below.
#include <atomic>
#include <mutex>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include "SDL.h"
#include "RmlUi/Core.h"
#include "RmlUi_Platform_SDL.h"
#include "rt64_render_hooks.h"
#include "rhi/rt64_render_interface.h"

#include "ultramodern/ultramodern.hpp"
#include "ui/ui_renderer_rt64.h"
#include "gauntlet_config.h"
#include "gauntlet_menu.h"
#include "gauntlet_ui.h"

namespace {
    std::atomic<bool> open{ false };          // set by the main thread, cleared by either side
    std::atomic<bool> shown{ false };         // the page has been prepared for this opening (present thread)
    std::atomic<bool> quit_asked{ false };    // "Quit game" was picked: the main thread quits
    std::atomic<int> fullscreen_asked{ -1 };  // -1 nothing, 0/1: the main thread changes the window
    std::mutex events_mutex;
    std::vector<SDL_Event> events;            // main thread -> present thread, while open
    SDL_Window* window = nullptr;

    // Present thread state.
    std::unique_ptr<recompui::RmlRenderInterface_RT64> renderer;
    Rml::Context* context = nullptr;
    bool ready = false;
    gauntlet::Config applied;                 // graphics settings the renderer is using

    class MenuSystemInterface : public SystemInterface_SDL {
    public:
        bool LogMessage(Rml::Log::Type type, const Rml::String& message) override {
            gauntlet::ui::log_rml_message(type, message);
            return true;
        }
    } system_interface;

    void init_hook(RT64::RenderInterface* rhi, RT64::RenderDevice* device) {
        renderer = std::make_unique<recompui::RmlRenderInterface_RT64>();
        renderer->init(rhi, device);
        system_interface.SetWindow(window);
        Rml::SetRenderInterface(renderer->get_rml_interface());
        Rml::SetSystemInterface(&system_interface);
        gauntlet::ui::use_unicode_files();
        Rml::Initialise();
        gauntlet::ui::load_fonts();
        context = Rml::CreateContext("menu", Rml::Vector2i{ 1280, 960 });
        ready = context && gauntlet::ui::create(context, true) != nullptr;
        applied = gauntlet::config();
        fprintf(stderr, "[menu] %s\n", ready ? "ready" : "could not load the page");
    }

    // A changed graphics setting goes to the renderer (most apply at once) or to the window (fullscreen).
    void apply_settings() {
        std::lock_guard lock{ gauntlet::config_mutex() };
        const gauntlet::Config& c = gauntlet::config();
        if (c.resolution != applied.resolution || c.aspect != applied.aspect || c.msaa != applied.msaa ||
            c.refresh != applied.refresh || c.upscale_2d != applied.upscale_2d || c.three_point != applied.three_point) {
            ultramodern::trigger_config_action();   // gauntlet_render.cpp: update_config
        }
        if (const int fs = gauntlet::ui::take_fullscreen(); fs >= 0) fullscreen_asked = fs;
        applied = c;
    }

    void close_menu() {
        open = false;
        shown = false;
    }

    void draw_hook(RT64::RenderCommandList* list, RT64::RenderFramebuffer* framebuffer) {
        if (!ready) { if (open) close_menu(); return; }
        if (!open) return;
        if (!shown) {
            gauntlet::ui::show();
            shown = true;
        }
        std::vector<SDL_Event> pending;
        {
            std::lock_guard lock{ events_mutex };
            pending.swap(events);
        }
        for (const SDL_Event& ev : pending) gauntlet::ui::process_event(ev);

        const int width = (int)framebuffer->getWidth();
        const int height = (int)framebuffer->getHeight();
        static int last_width = 0, last_height = 0;
        if (width != last_width || height != last_height) {
            gauntlet::ui::resize(width, height);
            last_width = width;
            last_height = height;
        }
        gauntlet::ui::update();
        apply_settings();
        switch (gauntlet::ui::take_request()) {
            case gauntlet::ui::Request::Start: close_menu(); return;
            case gauntlet::ui::Request::Quit: quit_asked = true; close_menu(); return;
            default: break;
        }
        renderer->start(list, width, height);
        context->Render();
        renderer->end(list, framebuffer);
    }

    void deinit_hook() {
        ready = false;
        context = nullptr;
        Rml::Shutdown();
        renderer.reset();
    }
}

void gauntlet::menu::install(SDL_Window* main_window) {
    window = main_window;
    RT64::SetRenderHooks(init_hook, draw_hook, deinit_hook);
}

bool gauntlet::menu::handle_event(const SDL_Event& ev) {
    if (!open) {
        const bool esc = ev.type == SDL_KEYDOWN && ev.key.keysym.scancode == SDL_SCANCODE_ESCAPE && !ev.key.repeat;
        const bool back = ev.type == SDL_CONTROLLERBUTTONDOWN && ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK;
        if ((esc || back) && ultramodern::is_game_started()) {
            {
                std::lock_guard lock{ events_mutex };
                events.clear();
            }
            open = true;
            return true;
        }
        return false;
    }
    if (ev.type == SDL_QUIT) return false;
    std::lock_guard lock{ events_mutex };
    events.push_back(ev);
    return true;
}

void gauntlet::menu::main_thread_tasks() {
    const int fs = fullscreen_asked.exchange(-1);
    if (fs >= 0) SDL_SetWindowFullscreen(window, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if (quit_asked.exchange(false)) {
        SDL_Event quit{};
        quit.type = SDL_QUIT;
        SDL_PushEvent(&quit);
    }
}

bool gauntlet::menu::is_open() {
    return open;
}

