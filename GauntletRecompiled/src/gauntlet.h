#ifndef GAUNTLET_H
#define GAUNTLET_H

#include <cstdint>
#include <memory>
#include <span>
#include <vector>
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/renderer_context.hpp"

namespace gauntlet {
    inline constexpr const char* program_version = "0.1.1";   // package.ps1 reads it from here

    // Recomp Achievements (achievements.cpp)
    namespace achievements {
        void on_vi();
        void on_save_access(bool write);   // the game read or wrote the contents of a save
        void stop();
    }

    void register_overlays();
    void register_mod_api();   // gauntlet_mod_api.cpp: functions mods can import
    void install_crash_handler();
    // A watched thread that stops calling still_alive for 5 seconds has its stack written to the log.
    int watch_this_thread(const char* name);
    void still_alive(int id);
    void stop_watching(int id);

    // rdram aliasing for the N64 TLB (gauntlet_memory.cpp)
    uint8_t* rdram_base();
    bool map_alias(uint32_t vaddr, uint32_t paddr, uint32_t size);
    void unmap_alias(uint32_t vaddr, uint32_t size);

    // Input (gauntlet_input.cpp)
    void start_controllers();   // after SDL_Init
    bool stop_controllers();    // false: a device is not answering, so SDL_Quit would hang
    void poll_input();
    bool get_input(int controller_num, uint16_t* buttons, float* x, float* y);
    void set_rumble(int controller_num, bool rumble);
    ultramodern::input::connected_device_info_t get_connected_device_info(int controller_num);

    // Renderer (gauntlet_render.cpp)
    std::unique_ptr<ultramodern::renderer::RendererContext> create_render_context(uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool developer_mode);
}

// Boot entrypoint used instead of the original boot loader (gauntlet_boot.cpp)
#include "recomp.h"
void gauntlet_boot_entry(uint8_t* rdram, recomp_context* ctx);
std::vector<uint8_t> gauntlet_flat_image(std::span<const uint8_t> rom);   // for mod hooks

#endif
