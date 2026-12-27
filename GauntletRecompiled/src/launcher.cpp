// Launcher: the screen shown before the game starts (ROM selection, settings, language).
// Drawn with RmlUi through SDL_Renderer in the game's own window; the renderer is released before RT64 takes over.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <shellapi.h>

#include "SDL.h"
#include "RmlUi/Core.h"
#include "RmlUi_Platform_SDL.h"
#include "RmlUi_Renderer_SDL.h"
#include "nfd.h"

#include "librecomp/game.hpp"
#include "gauntlet_config.h"
#include "steam_shortcut.h"
#include "gauntlet.h"
#include "gauntlet_bindings.h"
#include "librecomp/mods.hpp"
#include "gauntlet_ui.h"

namespace fs = std::filesystem;

namespace {
    const char* project_version = gauntlet::program_version;
    const std::u8string game_id = u8"gauntlet.n64.us";

    // ---- Strings (pt = Português (Brasil), en = English) ----
    struct Text { const char* pt; const char* en; };
    const std::unordered_map<std::string, Text> strings = {
        { "play", { "JOGAR", "PLAY" } },
        { "graphics", { "GRÁFICOS", "GRAPHICS" } },
        { "sound", { "SOM", "SOUND" } },
        { "controls", { "CONTROLES", "CONTROLS" } },
        { "pak", { "CONTROLLER PAK", "CONTROLLER PAK" } },
        { "about", { "SOBRE", "ABOUT" } },
        { "exit", { "SAIR", "EXIT" } },
        { "on", { "Ligado", "On" } },
        { "off", { "Desligado", "Off" } },

        { "play_lead", { "Carregue sua ROM e comece a jogar.", "Load your ROM and start playing." } },
        { "rom_ready", { "ROM pronta", "ROM ready" } },
        { "rom_missing", { "Nenhuma ROM selecionada", "No ROM selected" } },
        { "rom_ready_text", { "Sua ROM de Gauntlet Legends (USA) está instalada.", "Your Gauntlet Legends (USA) ROM is installed." } },
        { "rom_missing_text", { "Selecione o arquivo da ROM de Gauntlet Legends (USA), em formato .z64, .n64 ou .v64.",
                                "Select your Gauntlet Legends (USA) ROM file, in .z64, .n64 or .v64 format." } },
        { "rom_note", { "A ROM fica no seu computador e nunca é distribuída com o jogo.", "The ROM stays on your computer and is never distributed with the game." } },
        { "select_rom", { "SELECIONAR ROM…", "SELECT ROM…" } },
        { "change_rom", { "TROCAR ROM…", "CHANGE ROM…" } },
        { "start", { "INICIAR GAUNTLET LEGENDS", "START GAUNTLET LEGENDS" } },
        { "skip_launcher", { "Pular o launcher", "Skip the launcher" } },
        { "skip_launcher_hint", { "Ligado, o jogo abre direto da próxima vez. Segure Shift ao abrir para ver o launcher de novo.",
                                  "When on, the game starts right away next time. Hold Shift while opening it to see the launcher again." } },
        { "during_game", { "Durante o jogo", "In game" } },
        { "key_fullscreen", { "Tela cheia", "Fullscreen" } },
        { "key_close_label", { "Fechar a janela", "Close the window" } },
        { "key_close", { "Sai do jogo (o Controller Pak é salvo a cada gravação)", "Quits the game (the Controller Pak is written on every save)" } },

        { "steam_add", { "ADICIONAR À STEAM", "ADD TO STEAM" } },
        { "steam_open", { "ABRIR NA STEAM", "OPEN IN STEAM" } },
        { "steam_text_add", { "Coloca o jogo na sua biblioteca da Steam, com capa e logo, para abrir pelo Big Picture ou pelo Steam Deck. A Steam Input fica desligada para ele, então o controle funciona como aqui.",
                              "Puts the game in your Steam library, with cover art and logo, so you can start it from Big Picture or a Steam Deck. Steam Input is turned off for it, so your controller works as it does here." } },
        { "steam_text_added", { "O jogo está na sua biblioteca da Steam.", "The game is in your Steam library." } },
        { "steam_running", { "Feche a Steam (inclusive o ícone perto do relógio) e clique de novo: ela regrava a biblioteca ao fechar.", "Close Steam (including its icon near the clock) and click again: it rewrites the library when it closes." } },
        { "steam_done", { "Pronto! Abra a Steam e o jogo estará na biblioteca.", "Done! Open Steam and the game will be in your library." } },
        { "steam_no_users", { "Nenhuma conta da Steam neste PC. Entre na Steam uma vez e tente de novo.", "No Steam account on this PC. Sign in to Steam once and try again." } },
        { "steam_failed", { "Não foi possível gravar na pasta da Steam.", "Could not write to the Steam folder." } },

        { "err_open", { "Não foi possível abrir o arquivo.", "The file could not be opened." } },
        { "err_not_rom", { "Este arquivo não é uma ROM de N64.", "This file is not an N64 ROM." } },
        { "err_wrong_game", { "Esta ROM não é Gauntlet Legends.", "This ROM is not Gauntlet Legends." } },
        { "err_wrong_version", { "Esta ROM é de Gauntlet Legends, mas não da versão USA (NTSC-U).", "This is Gauntlet Legends, but not the USA (NTSC-U) version." } },
        { "err_other", { "Ocorreu um erro desconhecido.", "An unknown error occurred." } },

        { "graphics_lead", { "Aplicadas ao iniciar o jogo.", "Applied when the game starts." } },
        { "resolution", { "Resolução", "Resolution" } },
        { "res_window", { "Pela janela", "Fit window" } },
        { "res_original", { "Original (N64)", "Original (N64)" } },
        { "aspect", { "Proporção", "Aspect ratio" } },
        { "aspect_original", { "Original (4:3)", "Original (4:3)" } },
        { "aspect_expand", { "Expandir", "Expand" } },
        { "msaa", { "Antisserrilhamento (MSAA)", "Anti-aliasing (MSAA)" } },
        { "refresh", { "Taxa de quadros", "Frame rate" } },
        { "refresh_original", { "Original", "Original" } },
        { "refresh_display", { "Do monitor (interpolada)", "Display (interpolated)" } },
        { "upscale_2d", { "Ampliação 2D", "2D upscaling" } },
        { "up_original", { "Original", "Original" } },
        { "up_scaled", { "Só o que já é ampliado", "Scaled only" } },
        { "up_all", { "Tudo", "All" } },
        { "three_point", { "Filtro de três pontos", "Three-point filtering" } },
        { "fullscreen", { "Tela cheia", "Fullscreen" } },
        { "graphics_api", { "API gráfica", "Graphics API" } },
        { "api_auto", { "Automática", "Automatic" } },
        { "graphics_note", { "\"Expandir\" usa a tela toda nas fases, com os painéis dos jogadores nas bordas; o título e os menus ficam em 4:3. A taxa do monitor interpola quadros para ficar mais suave.",
                             "\"Expand\" fills the screen in levels, with the player panels at the edges; the title and menus stay 4:3. Display frame rate interpolates frames for smoother motion." } },

        { "sound_lead", { "Volume geral do jogo.", "Overall game volume." } },
        { "volume", { "Volume", "Volume" } },

        { "controls_lead", { "Clique num botão e aperte o novo botão do controle ou a nova tecla.", "Click a binding, then press the new controller button or key." } },
        { "keyboard", { "Teclado", "Keyboard" } },
        { "gamepad", { "Controle", "Controller" } },
        { "controls_note", { "Esc cancela e Delete apaga. O mapeamento do controle vale para os jogadores 1 a 4; o teclado é do jogador 1. O analógico esquerdo sempre move.",
                             "Esc cancels and Delete clears. The controller mapping applies to players 1 to 4; the keyboard is player 1. The left stick always moves." } },
        { "reset_binds", { "RESTAURAR PADRÃO", "RESTORE DEFAULTS" } },
        { "press", { "Aperte…", "Press…" } },

        { "mods", { "MODS", "MODS" } },
        { "mods_lead", { "Mods mudam ou acrescentam coisas ao jogo. Coloque os arquivos .nrm na pasta de mods e ligue os que quiser.", "Mods change or add things to the game. Put .nrm files in the mods folder and turn on the ones you want." } },
        { "open_mods_folder", { "ABRIR PASTA DE MODS", "OPEN MODS FOLDER" } },
        { "rescan_mods", { "ATUALIZAR LISTA", "REFRESH LIST" } },
        { "mods_none", { "Nenhum mod instalado.", "No mods installed." } },
        { "mod_by", { "por", "by" } },
        { "mods_note", { "Os mods ligados são carregados ao iniciar o jogo. Para criar mods, veja a pasta mod-sdk do projeto.", "Enabled mods load when the game starts. To make mods, see the project's mod-sdk folder." } },
        { "pak_lead", { "O save do jogo fica num Controller Pak virtual no controle 1.", "Game saves go to a virtual Controller Pak in controller 1." } },
        { "pak_found", { "Controller Pak encontrado", "Controller Pak found" } },
        { "pak_new", { "Ainda não existe: será criado e formatado ao iniciar", "Not created yet: it will be created and formatted on start" } },
        { "open_folder", { "ABRIR PASTA", "OPEN FOLDER" } },
        { "pak_note", { "O arquivo usa o formato .mpk padrão (32 KB), o mesmo de emuladores como o Mupen64Plus. Faça uma cópia para guardar seus saves.",
                        "The file uses the standard .mpk format (32 KB), the same as emulators like Mupen64Plus. Copy it to back up your saves." } },

        { "about_lead", { "Uma recompilação estática de Gauntlet Legends (N64) para PC.", "A static recompilation of Gauntlet Legends (N64) for PC." } },
        { "about_rom", { "Nenhum conteúdo do jogo acompanha este programa: é preciso ter a sua própria ROM.", "No game content comes with this program: you need your own ROM." } },
        { "credits", { "Créditos", "Credits" } },
        { "c_n64recomp", { "Recompilador estático de código de N64", "Static recompiler for N64 code" } },
        { "c_runtime", { "Runtime que substitui o hardware e a libultra", "Runtime that stands in for the hardware and libultra" } },
        { "c_rt64", { "Renderizador de gráficos de N64", "N64 graphics renderer" } },
        { "c_decomp", { "Decompilação do jogo, usada para os símbolos", "Decompilation of the game, used for symbols" } },
        { "c_libs", { "Interface, janela e áudio, fontes", "Interface, window and audio, fonts" } },
        { "game", { "JOGO", "GAME" } },
        { "paused", { "Menu", "Menu" } },
        { "paused_lead", { "O jogo continua por trás, sem receber os botões. Para parar a ação, aperte Start no jogo antes de abrir o menu.", "The game keeps running behind it, without your input. To stop the action, press Start in the game before opening the menu." } },
        { "resume", { "CONTINUAR", "RESUME" } },
        { "quit_game", { "SAIR DO JOGO", "QUIT GAME" } },
        { "key_menu", { "Abre e fecha o menu de opções", "Opens and closes the options menu" } },
        { "graphics_lead_game", { "Aplicadas na hora. A API gráfica muda ao abrir o jogo de novo.", "Applied right away. The graphics API changes the next time the game starts." } },
        { "key_close_game", { "Sai do jogo (o Controller Pak é salvo a cada gravação; o progresso desde a última gravação se perde)", "Quits the game (the Controller Pak is written on every save; progress since the last save is lost)" } },
        { "about_trademark", { "Gauntlet é marca registrada de seus respectivos donos. Projeto sem fins lucrativos e sem vínculo com eles.",
                               "Gauntlet is a trademark of its respective owners. Non-profit project with no affiliation to them." } },
    };

    // ---- Model state ----
    struct Model {
        Rml::String section = "play";
        Rml::String lang = "en";
        Rml::String version = project_version;
        bool rom_ok = false;
        Rml::String rom_error = "";
        bool pak_exists = false;
        Rml::String pak_path;
        bool skip_launcher = false;
        int resolution = 0, aspect = 0, msaa = 0, refresh = 0, upscale_2d = 1, graphics_api = 0, volume = 100;
        bool three_point = true, fullscreen = false;
        int steam = 0;               // 0 = no Steam, 1 = not in the library, 2 = in the library
        Rml::String steam_msg = "";  // string key of the last Add to Steam outcome
        int mod_count = 0;
        bool in_game = false;        // the same pages, opened as the in-game menu (ingame_menu.cpp)
    } m;


    // ---- Controls: rows of the remap table, and the binding being captured ----
    struct BindRow {
        Rml::String id, label, pad, key;
        int cap = 0;   // 1 = capturing the gamepad cell, 2 = the keyboard cell
        bool operator==(const BindRow&) const = default;
    };
    std::vector<BindRow> binds;
    std::string capture_id;          // empty = not capturing
    bool capture_pad = false;
    Uint32 capture_started = 0;

    void refresh_binds(Rml::DataModelHandle handle) {
        namespace b = gauntlet::bindings;
        const bool pt = m.lang == "pt";
        std::vector<BindRow> rows;
        for (const b::Action& a : b::actions()) {
            BindRow r{ a.id, pt ? a.label_pt : a.label_en, b::display(b::get(a.id, true), true, pt), b::display(b::get(a.id, false), false, pt) };
            if (capture_id == a.id) {
                r.cap = capture_pad ? 1 : 2;
                (capture_pad ? r.pad : r.key) = strings.at("press").*(pt ? &Text::pt : &Text::en);
            }
            rows.push_back(std::move(r));
        }
        if (rows != binds) {
            binds = std::move(rows);
            handle.DirtyVariable("binds");
        }
    }

    void finish_capture(const std::string* tokens) {
        if (tokens) {
            gauntlet::bindings::set(capture_id, capture_pad, *tokens);
            gauntlet::save_config();
        }
        capture_id.clear();
    }

    // Handles an event while a binding is being captured. Returns true when the event was used.
    bool capture_event(const SDL_Event& ev) {
        if (capture_id.empty()) return false;
        namespace b = gauntlet::bindings;
        switch (ev.type) {
            case SDL_KEYDOWN: {
                if (ev.key.repeat) return true;
                SDL_Scancode code = ev.key.keysym.scancode;
                if (code == SDL_SCANCODE_ESCAPE) finish_capture(nullptr);
                else if (code == SDL_SCANCODE_DELETE || code == SDL_SCANCODE_BACKSPACE) { std::string none; finish_capture(&none); }
                else if (!capture_pad) { std::string t = b::key_token(code); finish_capture(&t); }
                return true;
            }
            case SDL_KEYUP: case SDL_TEXTINPUT:
                return true;
            case SDL_CONTROLLERBUTTONDOWN:
                if (capture_pad) { std::string t = b::pad_button_token((SDL_GameControllerButton)ev.cbutton.button); finish_capture(&t); }
                return true;
            case SDL_CONTROLLERBUTTONUP:
                return true;
            case SDL_CONTROLLERAXISMOTION: {
                const auto axis = (SDL_GameControllerAxis)ev.caxis.axis;
                const bool trigger = axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
                if (capture_pad && std::abs((int)ev.caxis.value) > 26000 && (!trigger || ev.caxis.value > 0)) {
                    std::string t = b::pad_axis_token(axis, ev.caxis.value < 0 ? -1 : 1);
                    finish_capture(&t);
                }
                return true;
            }
            case SDL_MOUSEBUTTONDOWN:
                finish_capture(nullptr);   // a click elsewhere cancels; the click itself still goes to the page
                return false;
        }
        return false;
    }

    // ---- Mods: the card list is written into #mod-list as markup (see launcher.rml) ----
    const char* mod_game_id = "gauntlet_legends";

    std::string escape_rml(const std::string& s) {
        std::string out;
        for (char ch : s) {
            switch (ch) {
                case '&': out += "&amp;"; break;
                case '<': out += "&lt;"; break;
                case '>': out += "&gt;"; break;
                case '"': out += "&quot;"; break;
                default: out += ch;
            }
        }
        return out;
    }

    const char* tr_now(const char* key) {
        const Text& t = strings.at(key);
        return m.lang == "pt" ? t.pt : t.en;
    }

    void fill_mod_list(Rml::ElementDocument* doc, Rml::DataModelHandle handle) {
        Rml::Element* list = doc ? doc->GetElementById("mod-list") : nullptr;
        if (!list) return;
        std::string rml;
        std::vector<recomp::mods::ModDetails> mods = recomp::mods::get_all_mod_details(mod_game_id);
        for (const recomp::mods::ModDetails& mod : mods) {
            const bool on = recomp::mods::is_mod_enabled(mod.mod_id);
            std::string authors;
            for (const std::string& a : mod.authors) authors += (authors.empty() ? "" : ", ") + a;
            const std::string& desc = mod.short_description.empty() ? mod.description : mod.short_description;
            rml += "<div class=\"mod\"><div class=\"mod-text\">";
            rml += "<div class=\"mod-name\">" + escape_rml(mod.display_name.empty() ? mod.mod_id : mod.display_name) + "</div>";
            rml += "<div class=\"mod-meta\">v" + escape_rml(mod.version.to_string());
            if (!authors.empty()) rml += " · " + std::string(tr_now("mod_by")) + " " + escape_rml(authors);
            rml += "</div>";
            if (!desc.empty()) rml += "<div class=\"mod-desc\">" + escape_rml(desc) + "</div>";
            rml += "</div><div class=\"opt" + std::string(on ? " selected" : "") + "\" mod-id=\"" + escape_rml(mod.mod_id) + "\">";
            rml += tr_now(on ? "on" : "off");
            rml += "</div></div>";
        }
        list->SetInnerRML(rml);
        if (m.mod_count != (int)mods.size()) {
            m.mod_count = (int)mods.size();
            handle.DirtyVariable("mod_count");
        }
    }

    // Clicks on a card's button (mouse, Enter or gamepad A) toggle that mod.
    class ModListListener : public Rml::EventListener {
    public:
        Rml::ElementDocument* doc = nullptr;
        Rml::DataModelHandle handle;
        void ProcessEvent(Rml::Event& event) override {
            for (Rml::Element* e = event.GetTargetElement(); e; e = e->GetParentNode()) {
                const Rml::String id = e->GetAttribute<Rml::String>("mod-id", "");
                if (id.empty()) continue;
                recomp::mods::enable_mod(id, !recomp::mods::is_mod_enabled(id));
                fill_mod_list(doc, handle);
                if (Rml::Element* again = doc->QuerySelector(("[mod-id=\"" + id + "\"]").c_str())) again->Focus(true);
                return;
            }
        }
    } mod_list_listener;
    using Request = gauntlet::ui::Request;
    Request request = Request::None;   // what the page asked the host for (start the game / resume, quit)
    SDL_Window* launcher_window = nullptr;

    std::string system_language() {
        wchar_t name[LOCALE_NAME_MAX_LENGTH]{};
        if (GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH) > 0 && wcsncmp(name, L"pt", 2) == 0) return "pt";
        return "en";
    }

    fs::path exe_dir() {
        wchar_t exe[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        return (n > 0 && n < MAX_PATH) ? fs::path(exe).parent_path() : fs::path(".");
    }

    Rml::DataModelHandle handle;

    // In the game the window's own fullscreen state is what gets saved (window_state.cpp). The menu only asks for a
    // change and otherwise shows that state: with both writing the setting, each kept undoing the other.
    int fullscreen_wanted = -1;         // -1 nothing, 0/1: taken by take_fullscreen()
    bool fullscreen_shown = false;
    Uint32 fullscreen_changed = 0;

    void load_model() {
        const gauntlet::Config& c = gauntlet::config();
        m.lang = c.language.empty() ? system_language() : c.language;
        m.skip_launcher = c.skip_launcher;
        m.resolution = c.resolution; m.aspect = c.aspect; m.msaa = c.msaa; m.refresh = c.refresh;
        m.upscale_2d = c.upscale_2d; m.three_point = c.three_point; m.fullscreen = fullscreen_shown = c.fullscreen;
        m.graphics_api = c.graphics_api; m.volume = c.volume;
        std::u8string id = game_id;
        m.rom_ok = recomp::is_rom_valid(id);
        m.pak_path = gauntlet::utf8(gauntlet::pak_file());
        m.pak_exists = fs::exists(gauntlet::pak_file());
        m.steam = (int)gauntlet::steam::status();
    }

    // Copies the model back into the config and saves it when anything changed.
    void sync_fullscreen(const gauntlet::Config& c) {
        if (m.fullscreen != fullscreen_shown) {
            fullscreen_shown = m.fullscreen;
            fullscreen_wanted = m.fullscreen ? 1 : 0;
            fullscreen_changed = SDL_GetTicks();
        }
        else if (m.fullscreen != c.fullscreen && SDL_GetTicks() - fullscreen_changed > 2000) {
            m.fullscreen = fullscreen_shown = c.fullscreen;
            handle.DirtyVariable("fullscreen");
        }
    }

    void store_model() {
        std::lock_guard lock{ gauntlet::config_mutex() };
        gauntlet::Config c = gauntlet::config();
        if (m.in_game) sync_fullscreen(c);
        c.language = m.lang;
        c.skip_launcher = m.skip_launcher;
        c.resolution = m.resolution; c.aspect = m.aspect; c.msaa = m.msaa; c.refresh = m.refresh;
        c.upscale_2d = m.upscale_2d; c.three_point = m.three_point;
        if (!m.in_game) c.fullscreen = m.fullscreen;
        c.graphics_api = m.graphics_api; c.volume = m.volume;
        const gauntlet::Config& old = gauntlet::config();
        bool changed = c.language != old.language || c.skip_launcher != old.skip_launcher || c.resolution != old.resolution ||
            c.aspect != old.aspect || c.msaa != old.msaa || c.refresh != old.refresh || c.upscale_2d != old.upscale_2d ||
            c.three_point != old.three_point || c.fullscreen != old.fullscreen || c.graphics_api != old.graphics_api ||
            c.volume != old.volume;
        if (changed) {
            gauntlet::config() = c;
            gauntlet::save_config();
        }
    }

    const char* rom_error_key(recomp::RomValidationError e) {
        switch (e) {
            case recomp::RomValidationError::Good: return "";
            case recomp::RomValidationError::FailedToOpen: return "err_open";
            case recomp::RomValidationError::NotARom: return "err_not_rom";
            case recomp::RomValidationError::IncorrectRom: return "err_wrong_game";
            case recomp::RomValidationError::IncorrectVersion: return "err_wrong_version";
            default: return "err_other";
        }
    }

    void select_rom(Rml::DataModelHandle handle) {
        nfdu8filteritem_t filters[] = { { "N64 ROM", "z64,n64,v64" } };
        nfdu8char_t* out = nullptr;
        nfdresult_t r = NFD_OpenDialogU8(&out, filters, 1, nullptr);
        if (r == NFD_OKAY && out) {
            fs::path path{ std::u8string{ reinterpret_cast<const char8_t*>(out) } };
            NFD_FreePathU8(out);
            std::u8string id = game_id;
            recomp::RomValidationError e = recomp::select_rom(path, id);
            m.rom_error = rom_error_key(e);
            if (e == recomp::RomValidationError::Good) m.rom_ok = true;
            handle.DirtyVariable("rom_error");
            handle.DirtyVariable("rom_ok");
        }
        SDL_RaiseWindow(launcher_window);
    }

    // First run convenience: a ROM next to the executable is installed without asking.
    void install_rom_next_to_exe() {
        std::u8string id = game_id;
        if (recomp::is_rom_valid(id)) return;
        for (const fs::path& dir : { fs::path("."), exe_dir() }) {
            for (const char* name : { "Gauntlet Legends (USA).z64", "baserom.z64" }) {
                std::error_code ec;
                if (fs::exists(dir / name, ec) && recomp::select_rom(dir / name, id) == recomp::RomValidationError::Good) return;
            }
        }
    }

    // Window input for RmlUi, plus gamepad navigation (d-pad / left stick move focus, A clicks, B goes back).
    void press(Rml::Context* ctx, Rml::Input::KeyIdentifier key) {
        ctx->ProcessKeyDown(key, 0);
        ctx->ProcessKeyUp(key, 0);
    }

    void click_focus(Rml::Context* ctx) {
        if (Rml::Element* e = ctx->GetFocusElement()) e->Click();
    }

    bool inside(Rml::Element* e, const char* cls) {
        for (; e; e = e->GetParentNode()) if (e->IsClassSet(cls)) return true;
        return false;
    }

    // Torches: steps through the flame frames (launcher.rcss: flame0..flame11) and lets the glow follow with a flicker.
    void animate_torches(Rml::ElementDocument* doc) {
        static int shown = -1;
        const Uint32 now = SDL_GetTicks();
        const int frame = (int)(now / 70) % 12;
        if (frame == shown) return;
        shown = frame;
        const float t = now / 1000.0f;
        int side = 0;
        for (const char* name : { "l", "r" }) {
            const float p = t + side * 4.7f;
            const float flicker = 0.84f + 0.07f * std::sin(p * 7.3f) + 0.05f * std::sin(p * 12.9f + 1.0f) + 0.04f * std::sin(p * 2.1f);
            if (Rml::Element* flame = doc->GetElementById(std::string("flame-") + name))
                flame->SetProperty("decorator", "image(flame" + std::to_string((frame + side * 5) % 12) + " fill)");
            if (Rml::Element* glow = doc->GetElementById(std::string("glow-") + name))
                glow->SetProperty("opacity", std::to_string(flicker));
            side++;
        }
    }

    // Moves focus into the open section: its first visible control (hidden sections keep their elements).
    void focus_content(Rml::ElementDocument* doc) {
        for (const char* sel : { "#start", ".content .opt", ".content input", ".content .btn" }) {
            Rml::ElementList found;
            doc->QuerySelectorAll(found, sel);
            for (Rml::Element* e : found) {
                if (e->IsVisible(true)) { e->Focus(true); return; }
            }
        }
    }

    // The page being shown, shared by the launcher and the in-game menu (one at a time).
    Rml::Context* ctx = nullptr;
    Rml::ElementDocument* doc = nullptr;
    Rml::String shown_section, shown_lang;
    int stick_dir_x = 0, stick_dir_y = 0;

    // Back (Esc / B): from the open section to its sidebar entry, and from the sidebar to the first page.
    // Returns false when there is nothing to go back to.
    bool go_back() {
        Rml::Element* f = ctx->GetFocusElement();
        if (inside(f, "content")) {
            if (Rml::Element* nav = doc->QuerySelector(".nav.selected")) nav->Focus(true);
            return true;
        }
        if (m.section != "play") {
            m.section = "play";
            handle.DirtyVariable("section");
            return true;
        }
        return false;
    }
}

Rml::ElementDocument* gauntlet::ui::create(Rml::Context* context, bool in_game) {
    ctx = context;
    m.in_game = in_game;
    request = Request::None;
    const fs::path assets = exe_dir() / "assets";

    Rml::DataModelConstructor ctor = ctx->CreateDataModel("launcher");
    ctor.Bind("section", &m.section);
    ctor.Bind("lang", &m.lang);
    ctor.Bind("version", &m.version);
    ctor.Bind("in_game", &m.in_game);
    ctor.Bind("rom_ok", &m.rom_ok);
    ctor.Bind("rom_error", &m.rom_error);
    ctor.Bind("pak_exists", &m.pak_exists);
    ctor.Bind("pak_path", &m.pak_path);
    ctor.Bind("skip_launcher", &m.skip_launcher);
    ctor.Bind("resolution", &m.resolution);
    ctor.Bind("aspect", &m.aspect);
    ctor.Bind("msaa", &m.msaa);
    ctor.Bind("refresh", &m.refresh);
    ctor.Bind("upscale_2d", &m.upscale_2d);
    ctor.Bind("three_point", &m.three_point);
    ctor.Bind("fullscreen", &m.fullscreen);
    ctor.Bind("graphics_api", &m.graphics_api);
    ctor.Bind("volume", &m.volume);
    ctor.Bind("steam", &m.steam);
    ctor.Bind("steam_msg", &m.steam_msg);
    ctor.RegisterTransformFunc("tr", [](const Rml::VariantList& args) -> Rml::Variant {
        if (args.size() < 2) return Rml::Variant{ Rml::String{} };
        const Rml::String lang = args[0].Get<Rml::String>();
        const Rml::String key = args[1].Get<Rml::String>();
        auto it = strings.find(key);
        if (it == strings.end()) return Rml::Variant{ key };
        return Rml::Variant{ Rml::String{ lang == "pt" ? it->second.pt : it->second.en } };
    });
    ctor.BindEventCallback("start", [](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
        if (m.in_game || m.rom_ok) request = Request::Start;
        else select_rom(handle);
    });
    ctor.BindEventCallback("select_rom", [](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) { select_rom(handle); });
    ctor.BindEventCallback("quit", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { request = Request::Quit; });
    ctor.BindEventCallback("open_pak_folder", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        fs::path folder = gauntlet::pak_file().parent_path();
        ShellExecuteW(nullptr, L"open", folder.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    });
    ctor.BindEventCallback("steam", [](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
        if (m.steam == (int)gauntlet::steam::Status::Added) {
            // The game is started by Steam from now on, so this launcher closes.
            gauntlet::steam::open_in_steam();
            request = Request::Quit;
            return;
        }
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        switch (gauntlet::steam::add(fs::path{ exe }, exe_dir() / "assets" / "steam")) {
            case gauntlet::steam::AddResult::Ok: m.steam_msg = "steam_done"; break;
            case gauntlet::steam::AddResult::SteamRunning: m.steam_msg = "steam_running"; break;
            case gauntlet::steam::AddResult::NoUsers: m.steam_msg = "steam_no_users"; break;
            default: m.steam_msg = "steam_failed"; break;
        }
        m.steam = (int)gauntlet::steam::status();
        handle.DirtyVariable("steam");
        handle.DirtyVariable("steam_msg");
    });
    if (auto row = ctor.RegisterStruct<BindRow>()) {
        row.RegisterMember("id", &BindRow::id);
        row.RegisterMember("label", &BindRow::label);
        row.RegisterMember("pad", &BindRow::pad);
        row.RegisterMember("key", &BindRow::key);
        row.RegisterMember("cap", &BindRow::cap);
    }
    ctor.RegisterArray<std::vector<BindRow>>();
    ctor.Bind("binds", &binds);
    ctor.BindEventCallback("bind", [](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList& args) {
        if (args.size() < 2) return;
        capture_id = args[0].Get<Rml::String>();
        capture_pad = args[1].Get<int>() != 0;
        capture_started = SDL_GetTicks();
        refresh_binds(handle);
    });
    ctor.BindEventCallback("reset_binds", [](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
        capture_id.clear();
        gauntlet::bindings::reset_all();
        gauntlet::save_config();
        refresh_binds(handle);
    });
    ctor.Bind("mod_count", &m.mod_count);
    ctor.BindEventCallback("open_mods_folder", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        ShellExecuteW(nullptr, L"open", recomp::mods::get_mods_directory().wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    });
    ctor.BindEventCallback("rescan_mods", [](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
        recomp::mods::scan_mods();
        fill_mod_list(mod_list_listener.doc, handle);
    });
    handle = ctor.GetModelHandle();
    refresh_binds(handle);   // fill the table before the page reads it

    doc = ctx->LoadDocument(gauntlet::utf8(assets / "launcher.rml"));
    if (!doc) {
        fprintf(stderr, "[launcher] could not load %s\n", gauntlet::utf8(assets / "launcher.rml").c_str());
        return nullptr;
    }
    doc->SetClass("ingame", in_game);
    if (!in_game) {
        // Mods: the runtime scans again when the game starts; this scan is only for the list.
        recomp::mods::initialize_mods();
        recomp::mods::scan_mods();
        mod_list_listener.doc = doc;
        mod_list_listener.handle = handle;
        if (Rml::Element* list = doc->GetElementById("mod-list")) list->AddEventListener(Rml::EventId::Click, &mod_list_listener);
        fill_mod_list(doc, handle);
    }
    shown_section = m.section;
    shown_lang = m.lang;
    return doc;
}

void gauntlet::ui::show() {
    // The in-game menu opens on its first page, with the settings as they are now.
    load_model();
    m.section = "play";
    shown_section = m.section;
    capture_id.clear();
    stick_dir_x = stick_dir_y = 0;
    handle.DirtyAllVariables();
    doc->Show();
    ctx->Update();
    if (Rml::Element* start = doc->GetElementById("start")) start->Focus(false);
}

void gauntlet::ui::resize(int width, int height) {
    // Lay out for a 1440x1080 canvas and scale it to the window.
    ctx->SetDimensions(Rml::Vector2i{ width, height });
    ctx->SetDensityIndependentPixelRatio(std::min(width / 1440.0f, height / 1080.0f));
}

void gauntlet::ui::process_event(const SDL_Event& event) {
    SDL_Event ev = event;   // RmlSDL takes a non-const event
    if (capture_event(ev)) return;
    switch (ev.type) {
        case SDL_CONTROLLERBUTTONDOWN:
            switch (ev.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_UP: press(ctx, Rml::Input::KI_UP); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: press(ctx, Rml::Input::KI_DOWN); break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: press(ctx, Rml::Input::KI_LEFT); break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: press(ctx, Rml::Input::KI_RIGHT); break;
                case SDL_CONTROLLER_BUTTON_A: click_focus(ctx); break;
                case SDL_CONTROLLER_BUTTON_B: if (!go_back() && m.in_game) request = Request::Start; break;
                case SDL_CONTROLLER_BUTTON_START: if (m.in_game || m.rom_ok) request = Request::Start; break;
                case SDL_CONTROLLER_BUTTON_BACK: if (m.in_game) request = Request::Start; break;
            }
            break;
        case SDL_CONTROLLERAXISMOTION: {
            const int dead = 20000;
            if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
                int dir = ev.caxis.value > dead ? 1 : ev.caxis.value < -dead ? -1 : 0;
                if (dir != stick_dir_x && dir != 0) press(ctx, dir > 0 ? Rml::Input::KI_RIGHT : Rml::Input::KI_LEFT);
                stick_dir_x = dir;
            }
            else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                int dir = ev.caxis.value > dead ? 1 : ev.caxis.value < -dead ? -1 : 0;
                if (dir != stick_dir_y && dir != 0) press(ctx, dir > 0 ? Rml::Input::KI_DOWN : Rml::Input::KI_UP);
                stick_dir_y = dir;
            }
            break;
        }
        case SDL_KEYDOWN:
            if (ev.key.keysym.sym == SDLK_RETURN || ev.key.keysym.sym == SDLK_KP_ENTER || ev.key.keysym.sym == SDLK_SPACE) {
                click_focus(ctx);
                break;
            }
            if (ev.key.keysym.sym == SDLK_ESCAPE) {
                // In the game, Esc closes the menu it opened; in the launcher it goes back.
                if (m.in_game) { if (!ev.key.repeat) request = Request::Start; }
                else go_back();
                break;
            }
            RmlSDL::InputEventHandler(ctx, ev);
            break;
        default:
            RmlSDL::InputEventHandler(ctx, ev);
            break;
    }
}

void gauntlet::ui::update() {
    if (!capture_id.empty() && SDL_GetTicks() - capture_started > 8000) capture_id.clear();   // nothing pressed: give up
    refresh_binds(handle);
    animate_torches(doc);
    if (m.lang != shown_lang) { shown_lang = m.lang; if (!m.in_game) fill_mod_list(doc, handle); }
    ctx->Update();
    if (m.section != shown_section) {
        // A section was picked from the sidebar: continue in its content (keyboard and gamepad users).
        shown_section = m.section;
        if (inside(ctx->GetFocusElement(), "sidebar")) focus_content(doc);
        ctx->Update();
    }
    store_model();
}

int gauntlet::ui::take_fullscreen() { return std::exchange(fullscreen_wanted, -1); }

gauntlet::ui::Request gauntlet::ui::take_request() {
    Request r = request;
    request = Request::None;
    return r;
}

bool gauntlet::ui::capturing() {
    return !capture_id.empty();
}

void gauntlet::ui::log_rml_message(Rml::Log::Type type, const Rml::String& message) {
    if (type <= Rml::Log::LT_WARNING) fprintf(stderr, "[%s] %s\n", m.in_game ? "menu" : "launcher", message.c_str());
}

namespace {
    // Opens files by their UTF-8 path, so the program works in a folder with any name.
    class UnicodeFileInterface : public Rml::FileInterface {
    public:
        Rml::FileHandle Open(const Rml::String& path) override {
            const fs::path p{ std::u8string{ path.begin(), path.end() } };
            return (Rml::FileHandle)_wfopen(p.c_str(), L"rb");
        }
        void Close(Rml::FileHandle f) override { fclose((FILE*)f); }
        size_t Read(void* buffer, size_t size, Rml::FileHandle f) override { return fread(buffer, 1, size, (FILE*)f); }
        bool Seek(Rml::FileHandle f, long offset, int origin) override { return fseek((FILE*)f, offset, origin) == 0; }
        size_t Tell(Rml::FileHandle f) override { return (size_t)ftell((FILE*)f); }
    };
}

void gauntlet::ui::use_unicode_files() {
    static UnicodeFileInterface files;
    Rml::SetFileInterface(&files);
}

void gauntlet::ui::load_fonts() {
    const fs::path assets = exe_dir() / "assets";
    Rml::LoadFontFace(gauntlet::utf8(assets / "fonts" / "LatoLatin-Regular.ttf"));
    Rml::LoadFontFace(gauntlet::utf8(assets / "fonts" / "LatoLatin-Bold.ttf"));
    Rml::LoadFontFace(gauntlet::utf8(assets / "fonts" / "Cinzel.ttf"));   // titles; a variable font, all its weights are loaded
}

namespace {
    // RmlUi messages (missing files, markup errors) go to stderr.
    class LauncherSystemInterface : public SystemInterface_SDL {
    public:
        bool LogMessage(Rml::Log::Type type, const Rml::String& message) override {
            gauntlet::ui::log_rml_message(type, message);
            return true;
        }
    };
}

bool gauntlet::run_launcher(SDL_Window* window, bool direct) {
    launcher_window = window;
    recomp::check_all_stored_roms();
    install_rom_next_to_exe();
    load_model();

    // Hold Shift while starting to bring the launcher back when it is set to be skipped.
    if ((direct || m.skip_launcher) && m.rom_ok && !(SDL_GetModState() & KMOD_SHIFT) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
        return true;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        fprintf(stderr, "[launcher] no SDL renderer (%s), starting the game directly\n", SDL_GetError());
        return m.rom_ok;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    NFD_Init();
    RenderInterface_SDL render_interface{ renderer };
    LauncherSystemInterface system_interface;
    system_interface.SetWindow(window);
    Rml::SetRenderInterface(&render_interface);
    Rml::SetSystemInterface(&system_interface);
    ui::use_unicode_files();
    Rml::Initialise();
    ui::load_fonts();

    int w = 0, h = 0;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    Rml::Context* context = Rml::CreateContext("launcher", Rml::Vector2i{ w, h });
    fprintf(stderr, "[launcher] %dx%d, rom %s\n", w, h, m.rom_ok ? "ready" : "missing");

    bool running = ui::create(context, false) != nullptr;
    if (running) ui::resize(w, h);
    Request outcome = running ? Request::None : (m.rom_ok ? Request::Start : Request::Quit);
    if (running) {
        doc->Show();
        ctx->Update();
        if (Rml::Element* start = doc->GetElementById("start")) start->Focus(false);
    }

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    request = Request::Quit;
                    break;
                case SDL_WINDOWEVENT:
                    if (ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                        SDL_GetRendererOutputSize(renderer, &w, &h);
                        ui::resize(w, h);
                    }
                    break;
                default:
                    ui::process_event(ev);
                    break;
            }
        }

        ui::update();
        outcome = ui::take_request();
        running = outcome == Request::None;
        SDL_SetRenderDrawColor(renderer, 20, 17, 13, 255);
        SDL_RenderClear(renderer);
        render_interface.BeginFrame();
        ctx->Render();
        render_interface.EndFrame();
        SDL_RenderPresent(renderer);
        gauntlet::track_window(window, false, !running);
    }
    store_model();

    Rml::Shutdown();
    ctx = nullptr;
    doc = nullptr;
    NFD_Quit();
    SDL_DestroyRenderer(renderer);
    return outcome == Request::Start;
}
