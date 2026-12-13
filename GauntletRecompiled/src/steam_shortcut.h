// Adds the game to the Steam library as a non-Steam game (shortcuts.vdf), with library artwork and Steam Input off.
#pragma once
#include <filesystem>

namespace gauntlet::steam {
    enum class Status { NoSteam, NotAdded, Added };
    enum class AddResult { Ok, NoSteam, SteamRunning, NoUsers, WriteFailed };

    // Whether Steam is installed and the game is already in the library of any Steam user on this PC.
    Status status();
    // Adds (or refreshes) the shortcut for every Steam user. Steam must be closed: it rewrites these files on exit.
    // art_dir holds cover.png (600x900), header.png (920x430), hero.jpg (1920x620), logo.png and icon.png.
    AddResult add(const std::filesystem::path& exe, const std::filesystem::path& art_dir);
    // Starts the game through Steam (steam://rungameid/...).
    void open_in_steam();

    // For tests: use this folder as the Steam installation and treat Steam as closed.
    void set_test_root(const std::filesystem::path& root);
}
