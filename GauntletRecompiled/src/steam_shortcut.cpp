// Non-Steam game shortcut: Steam keeps them per user in userdata\<id>\config\shortcuts.vdf (binary KeyValues),
// library artwork in config\grid\<appid>*.png and per-game Steam Input settings in config\localconfig.vdf (text
// KeyValues). Steam rewrites those files when it exits, so they are only written while it is closed. Every file is
// backed up once (*.gauntlet.bak, the version from before the first change).
#include "steam_shortcut.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>

#include <cstdint>
#include <cstdio>
#include <cctype>
#include <cwctype>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {
    const char* app_name = "Gauntlet Legends: Recompiled";
    fs::path test_root;

    // ---- Helpers ----
    std::optional<std::string> read_file(const fs::path& p) {
        std::ifstream in{ p, std::ios::binary };
        if (!in) return std::nullopt;
        std::ostringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    bool write_file(const fs::path& p, const std::string& data) {
        std::error_code ec;
        // The first backup is the file as it was before this program ever touched it, so later runs keep it.
        const fs::path bak = fs::path{ p }.concat(".gauntlet.bak");
        if (fs::exists(p, ec) && !fs::exists(bak, ec)) fs::copy_file(p, bak, ec);
        fs::path tmp = fs::path{ p }.concat(".tmp");
        {
            std::ofstream out{ tmp, std::ios::binary | std::ios::trunc };
            if (!out) return false;
            out.write(data.data(), (std::streamsize)data.size());
            if (!out) return false;
        }
        return MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }

    std::string to_utf8(const fs::path& p) {
        std::u8string s = p.u8string();
        return std::string{ s.begin(), s.end() };
    }

    bool iequals(const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); i++) if (std::towlower((unsigned char)a[i]) != std::towlower((unsigned char)b[i])) return false;
        return true;
    }

    std::string unquote(std::string s) {
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
        return s;
    }

    uint32_t crc32(const std::string& s) {
        uint32_t c = 0xFFFFFFFFu;
        for (unsigned char b : s) {
            c ^= b;
            for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
        return ~c;
    }

    // ---- Steam installation ----
    fs::path steam_root() {
        if (!test_root.empty()) return test_root;
        wchar_t buf[MAX_PATH]{};
        DWORD size = sizeof(buf);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS) {
            fs::path p{ buf };
            std::error_code ec;
            if (fs::is_directory(p / "userdata", ec)) return p.make_preferred();
        }
        return {};
    }

    bool steam_running() {
        if (!test_root.empty()) return false;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return false;
        PROCESSENTRY32W pe{ sizeof(pe) };
        bool found = false;
        for (BOOL ok = Process32FirstW(snap, &pe); ok && !found; ok = Process32NextW(snap, &pe)) {
            found = _wcsicmp(pe.szExeFile, L"steam.exe") == 0;
        }
        CloseHandle(snap);
        return found;
    }

    std::vector<fs::path> user_config_dirs(const fs::path& root) {
        std::vector<fs::path> dirs;
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(root / "userdata", ec)) {
            const std::string name = e.path().filename().string();
            if (!e.is_directory(ec) || name.empty() || name == "0" || name.find_first_not_of("0123456789") != std::string::npos) continue;
            dirs.push_back(e.path() / "config");
        }
        return dirs;
    }

    // ---- Binary KeyValues (shortcuts.vdf) ----
    struct BNode {
        uint8_t type = 0;      // 0 map, 1 string, 2 int32, others kept as raw bytes
        std::string key;
        std::string str;       // string value, or raw bytes
        uint32_t num = 0;
        std::vector<BNode> kids;
    };

    bool read_cstr(const std::string& d, size_t& pos, std::string& out) {
        size_t end = d.find('\0', pos);
        if (end == std::string::npos) return false;
        out = d.substr(pos, end - pos);
        pos = end + 1;
        return true;
    }

    bool parse_bmap(const std::string& d, size_t& pos, std::vector<BNode>& out) {
        while (pos < d.size()) {
            uint8_t t = (uint8_t)d[pos++];
            if (t == 0x08) return true;
            BNode n;
            n.type = t;
            if (!read_cstr(d, pos, n.key)) return false;
            switch (t) {
                case 0x00: if (!parse_bmap(d, pos, n.kids)) return false; break;
                case 0x01: if (!read_cstr(d, pos, n.str)) return false; break;
                case 0x02:
                    if (pos + 4 > d.size()) return false;
                    n.num = (uint8_t)d[pos] | ((uint8_t)d[pos + 1] << 8) | ((uint8_t)d[pos + 2] << 16) | ((uint32_t)(uint8_t)d[pos + 3] << 24);
                    pos += 4;
                    break;
                case 0x03: case 0x04: case 0x06:
                    if (pos + 4 > d.size()) return false;
                    n.str = d.substr(pos, 4); pos += 4; break;
                case 0x07:
                    if (pos + 8 > d.size()) return false;
                    n.str = d.substr(pos, 8); pos += 8; break;
                default: return false;
            }
            out.push_back(std::move(n));
        }
        return false;
    }

    void write_bmap(std::string& o, const std::vector<BNode>& kids) {
        for (const BNode& n : kids) {
            o.push_back((char)n.type);
            o += n.key; o.push_back('\0');
            switch (n.type) {
                case 0x00: write_bmap(o, n.kids); break;
                case 0x01: o += n.str; o.push_back('\0'); break;
                case 0x02: for (int i = 0; i < 4; i++) o.push_back((char)((n.num >> (8 * i)) & 0xFF)); break;
                default: o += n.str; break;
            }
        }
        o.push_back('\x08');
    }

    BNode* bfind(std::vector<BNode>& kids, const char* key) {
        for (BNode& n : kids) if (iequals(n.key, key)) return &n;
        return nullptr;
    }

    BNode bstr(const char* key, const std::string& v) { BNode n; n.type = 1; n.key = key; n.str = v; return n; }
    BNode bint(const char* key, uint32_t v) { BNode n; n.type = 2; n.key = key; n.num = v; return n; }

    // Loads shortcuts.vdf; a missing file is an empty list. Returns false if the file exists but can't be read.
    bool load_shortcuts(const fs::path& file, std::vector<BNode>& root) {
        root.clear();
        std::error_code ec;
        if (!fs::exists(file, ec)) {
            BNode s; s.type = 0; s.key = "shortcuts";
            root.push_back(s);
            return true;
        }
        auto data = read_file(file);
        if (!data) return false;
        size_t pos = 0;
        if (!parse_bmap(*data, pos, root)) return false;
        if (!bfind(root, "shortcuts")) { BNode s; s.type = 0; s.key = "shortcuts"; root.push_back(s); }
        return true;
    }

    // The shortcut entry for this game: same executable (or, failing that, same name).
    BNode* find_entry(std::vector<BNode>& entries, const std::string& exe_path) {
        for (BNode& e : entries) {
            if (e.type != 0) continue;
            if (BNode* x = bfind(e.kids, "exe"); x && iequals(unquote(x->str), exe_path)) return &e;
        }
        for (BNode& e : entries) {
            if (e.type != 0) continue;
            if (BNode* a = bfind(e.kids, "appname"); a && a->str == app_name) return &e;
        }
        return nullptr;
    }

    // ---- Text KeyValues (localconfig.vdf) ----
    struct TNode {
        std::string key, value;
        bool is_map = false;
        std::vector<TNode> kids;
    };

    struct TParser {
        const std::string& s;
        size_t p = 0;
        void skip() {
            while (p < s.size()) {
                if (std::isspace((unsigned char)s[p])) p++;
                else if (s.compare(p, 2, "//") == 0) { while (p < s.size() && s[p] != '\n') p++; }
                else break;
            }
        }
        bool str(std::string& out) {
            skip();
            if (p >= s.size() || s[p] != '"') return false;
            p++;
            out.clear();
            while (p < s.size() && s[p] != '"') {
                if (s[p] == '\\' && p + 1 < s.size()) {
                    char c = s[++p];
                    out.push_back(c == 'n' ? '\n' : c == 't' ? '\t' : c);
                    p++;
                }
                else out.push_back(s[p++]);
            }
            if (p >= s.size()) return false;
            p++;
            return true;
        }
        bool map(std::vector<TNode>& out, bool top) {
            while (true) {
                skip();
                if (p >= s.size()) return top;
                if (s[p] == '}') { p++; return !top; }
                TNode n;
                if (!str(n.key)) return false;
                skip();
                if (p < s.size() && s[p] == '{') {
                    p++;
                    n.is_map = true;
                    if (!map(n.kids, false)) return false;
                }
                else if (!str(n.value)) return false;
                out.push_back(std::move(n));
            }
        }
    };

    std::string tquote(const std::string& v) {
        std::string o = "\"";
        for (char c : v) {
            if (c == '"' || c == '\\') o.push_back('\\');
            o.push_back(c);
        }
        return o + "\"";
    }

    void write_tmap(std::string& o, const std::vector<TNode>& kids, int depth) {
        const std::string ind(depth, '\t');
        for (const TNode& n : kids) {
            if (n.is_map) {
                o += ind + tquote(n.key) + "\n" + ind + "{\n";
                write_tmap(o, n.kids, depth + 1);
                o += ind + "}\n";
            }
            else o += ind + tquote(n.key) + "\t\t" + tquote(n.value) + "\n";
        }
    }

    TNode& tchild(std::vector<TNode>& kids, const std::string& key, bool map) {
        for (TNode& n : kids) if (iequals(n.key, key)) return n;
        TNode n; n.key = key; n.is_map = map;
        kids.push_back(n);
        return kids.back();
    }

    // Turns Steam Input off for the shortcut. The file is only rewritten if it reads back byte for byte the way it
    // would be written, so an unexpected format is left untouched.
    bool disable_steam_input(const fs::path& file, uint32_t appid) {
        auto data = read_file(file);
        if (!data) return false;
        std::vector<TNode> root;
        TParser parser{ *data };
        if (!parser.map(root, true)) return false;
        std::string same;
        write_tmap(same, root, 0);
        if (same != *data) {
            fprintf(stderr, "[steam] localconfig.vdf has an unexpected layout, Steam Input left as is\n");
            return false;
        }
        TNode* store = nullptr;
        for (TNode& n : root) if (n.is_map && iequals(n.key, "UserLocalConfigStore")) store = &n;
        if (!store) return false;
        TNode& apps = tchild(store->kids, "apps", true);
        TNode& app = tchild(apps.kids, std::to_string(appid), true);
        TNode& use = tchild(app.kids, "UseSteamControllerConfig", false);
        if (use.value == "0") return true;
        use.value = "0";
        std::string out;
        write_tmap(out, root, 0);
        return write_file(file, out);
    }

    // ---- Artwork ----
    void copy_art(const fs::path& art_dir, const fs::path& grid, uint32_t appid) {
        std::error_code ec;
        fs::create_directories(grid, ec);
        const std::string id = std::to_string(appid);
        const std::pair<const char*, std::string> files[] = {
            { "cover.png", id + "p.png" },      // library capsule (600x900)
            { "header.png", id + ".png" },      // wide capsule (920x430)
            { "hero.jpg", id + "_hero.jpg" },   // library hero (1920x620)
            { "logo.png", id + "_logo.png" },   // logo over the hero
        };
        for (const auto& [src, dst] : files) {
            if (fs::exists(art_dir / src, ec)) fs::copy_file(art_dir / src, grid / dst, fs::copy_options::overwrite_existing, ec);
        }
    }

    std::optional<uint32_t> added_appid() {
        const fs::path root = steam_root();
        if (root.empty()) return std::nullopt;
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        const std::string exe_path = to_utf8(fs::path{ exe });
        for (const fs::path& cfg : user_config_dirs(root)) {
            std::vector<BNode> vdf;
            if (!load_shortcuts(cfg / "shortcuts.vdf", vdf)) continue;
            if (BNode* e = find_entry(bfind(vdf, "shortcuts")->kids, exe_path)) {
                if (BNode* id = bfind(e->kids, "appid")) return id->num;
            }
        }
        return std::nullopt;
    }
}

namespace gauntlet::steam {
    void set_test_root(const fs::path& root) { test_root = root; }

    Status status() {
        if (steam_root().empty()) return Status::NoSteam;
        return added_appid() ? Status::Added : Status::NotAdded;
    }

    AddResult add(const fs::path& exe, const fs::path& art_dir) {
        const fs::path root = steam_root();
        if (root.empty()) return AddResult::NoSteam;
        if (steam_running()) return AddResult::SteamRunning;
        const std::vector<fs::path> users = user_config_dirs(root);
        if (users.empty()) return AddResult::NoUsers;

        const std::string exe_path = to_utf8(exe);
        const std::string exe_quoted = "\"" + exe_path + "\"";
        const std::string start_dir = "\"" + to_utf8(exe.parent_path()) + "\"";
        const std::string icon = to_utf8(art_dir / "icon.png");
        bool ok = true;
        for (const fs::path& cfg : users) {
            std::vector<BNode> vdf;
            const fs::path file = cfg / "shortcuts.vdf";
            if (!load_shortcuts(file, vdf)) {
                fprintf(stderr, "[steam] could not read %s\n", file.string().c_str());
                ok = false;
                continue;
            }
            std::vector<BNode>& entries = bfind(vdf, "shortcuts")->kids;
            uint32_t appid;
            if (BNode* e = find_entry(entries, exe_path)) {
                // Already there: point it at this executable again and keep its id (and the user's play time).
                appid = bfind(e->kids, "appid") ? bfind(e->kids, "appid")->num : (crc32(exe_quoted + app_name) | 0x80000000u);
                for (auto [key, value] : { std::pair{ "Exe", exe_quoted }, std::pair{ "StartDir", start_dir }, std::pair{ "icon", icon } }) {
                    if (BNode* f = bfind(e->kids, key)) f->str = value;
                    else e->kids.push_back(bstr(key, value));
                }
            }
            else {
                appid = crc32(exe_quoted + app_name) | 0x80000000u;
                BNode n; n.type = 0; n.key = std::to_string(entries.size());
                n.kids = {
                    bint("appid", appid), bstr("AppName", app_name), bstr("Exe", exe_quoted), bstr("StartDir", start_dir),
                    bstr("icon", icon), bstr("ShortcutPath", ""), bstr("LaunchOptions", ""), bint("IsHidden", 0),
                    bint("AllowDesktopConfig", 1), bint("AllowOverlay", 1), bint("OpenVR", 0), bint("Devkit", 0),
                    bstr("DevkitGameID", ""), bint("DevkitOverrideAppID", 0), bint("LastPlayTime", 0), bstr("FlatpakAppID", ""),
                };
                BNode tags; tags.type = 0; tags.key = "tags";
                n.kids.push_back(tags);
                entries.push_back(std::move(n));
            }
            std::string out;
            write_bmap(out, vdf);
            if (!write_file(file, out)) {
                fprintf(stderr, "[steam] could not write %s\n", file.string().c_str());
                ok = false;
                continue;
            }
            copy_art(art_dir, cfg / "grid", appid);
            disable_steam_input(cfg / "localconfig.vdf", appid);
            fprintf(stderr, "[steam] added to %s (appid %u)\n", cfg.string().c_str(), appid);
        }
        return ok ? AddResult::Ok : AddResult::WriteFailed;
    }

    void open_in_steam() {
        if (auto id = added_appid()) {
            const uint64_t game_id = (uint64_t(*id) << 32) | 0x02000000u;
            const std::wstring url = L"steam://rungameid/" + std::to_wstring(game_id);
            ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
}
