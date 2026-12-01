/*
 * LEAKS BYPASS v4.4.0 — Windows Win32 Edition
 * Passador de Replay Anti-Forense para Free Fire
 *
 * Target: Win32 / Windows 7+
 * Compile: i686-w64-mingw32-g++ -O2 -std=c++17 -o LeaksBypass.exe leaks_win32.cpp
 *          -lws2_32 -lwininet -mwindows -mconsole
 *
 * ADB auto-bootstrapper: detecta ou baixa adb.exe automaticamente.
 * Nao requer adb.exe separado — tudo auto-gerenciado.
 *
 * discord.gg/leaksclient
 */

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <shlobj.h>
#include <wininet.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>
#include <functional>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <climits>
#include <cassert>
#include <sys/types.h>
#include <sys/stat.h>
#include <set>
#include <map>
#include <errno.h>
#include <direct.h>
#include <io.h>

#pragma comment(lib, "wininet.lib")

// ─── ANSI COLOR CONSTANTS ───────────────────────────────────────────────────
namespace C {
    static const char* R   = "\033[0m";
    static const char* B   = "\033[1m";
    static const char* DIM = "\033[2m";
    static const char* NG  = "\033[38;2;0;255;80m";
    static const char* NGD = "\033[38;2;0;200;60m";
    static const char* NGX = "\033[38;2;0;140;40m";
    static const char* WH  = "\033[38;2;220;255;220m";
    static const char* GR2 = "\033[38;2;150;255;150m";
    static const char* RD  = "\033[38;2;255;80;80m";
    static const char* YL  = "\033[38;2;200;255;100m";
    static const char* MAG = "\033[38;2;200;100;255m";

    inline std::string col(const char* code, const std::string& s) {
        return std::string(code) + s + R;
    }
    inline std::string bng(const std::string& s)  { return col(B, col(NG, s)); }
    inline std::string bngd(const std::string& s) { return col(B, col(NGD, s)); }
    inline std::string bwh(const std::string& s)  { return col(B, col(WH, s)); }
    inline std::string dim(const std::string& s)  { return col(DIM, s); }
    inline std::string rd(const std::string& s)   { return col(RD, s); }
    inline std::string yl(const std::string& s)   { return col(YL, s); }
    inline std::string mag(const std::string& s)  { return col(B, col(MAG, s)); }
}

// ─── UTILITY ────────────────────────────────────────────────────────────────
static std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

static bool str_contains(const std::string& s, const std::string& sub) {
    return s.find(sub) != std::string::npos;
}

static std::string to_lower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = (char)tolower((unsigned char)c);
    return r;
}

static std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> lines;
    std::istringstream ss(s);
    std::string line;
    while (std::getline(ss, line)) lines.push_back(line);
    return lines;
}

static std::string get_home() {
    const char* h = getenv("USERPROFILE");
    if (h && *h) return std::string(h);
    h = getenv("HOMEDRIVE");
    const char* hp = getenv("HOMEPATH");
    if (h && hp) return std::string(h) + std::string(hp);
    return "C:\\Users\\User";
}

static std::string get_appdata() {
    const char* a = getenv("APPDATA");
    if (a && *a) return std::string(a);
    return get_home() + "\\AppData\\Roaming";
}

static std::string get_localappdata() {
    const char* a = getenv("LOCALAPPDATA");
    if (a && *a) return std::string(a);
    return get_home() + "\\AppData\\Local";
}

static void sleep_ms(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

static bool file_exists(const std::string& path) {
    struct _stat st;
    return (_stat(path.c_str(), &st) == 0);
}

static void make_dir(const std::string& path) {
    _mkdir(path.c_str());
}

// ─── ADB BOOTSTRAPPER ───────────────────────────────────────────────────────
static std::string g_adb_exe = "adb";
static std::string g_lb_dir;

static bool probe_adb(const std::string& path) {
    std::string cmd = "\"" + path + "\" version >nul 2>&1";
    return (system(cmd.c_str()) == 0);
}

static bool download_adb() {
    std::string lb_pt = g_lb_dir + "\\platform-tools";
    std::string lb_zip = g_lb_dir + "\\pt_win.zip";
    make_dir(g_lb_dir);

    std::cout << "  " << C::dim("Baixando ADB do Google (platform-tools)...") << "\n";
    std::cout << "  " << C::dim("Isso pode levar 1-2 minutos na primeira execucao.") << "\n";
    fflush(stdout);

    // Try PowerShell (Windows 7+)
    std::string ps_cmd =
        "powershell -NoProfile -ExecutionPolicy Bypass -Command "
        "\"Invoke-WebRequest -Uri 'https://dl.google.com/android/repository/"
        "platform-tools-latest-windows.zip' -OutFile '" + lb_zip + "'\" "
        ">nul 2>&1";
    int rc = system(ps_cmd.c_str());

    if (rc != 0 || !file_exists(lb_zip)) {
        // Fallback: certutil (available on Windows XP+)
        std::string ct_cmd = "certutil -urlcache -split -f "
            "\"https://dl.google.com/android/repository/platform-tools-latest-windows.zip\" "
            "\"" + lb_zip + "\" >nul 2>&1";
        system(ct_cmd.c_str());
    }

    if (!file_exists(lb_zip)) {
        std::cout << "  " << C::rd("✗ Download falhou. Verifique a conexao com a internet.") << "\n";
        return false;
    }

    std::cout << "  " << C::dim("Extraindo...") << "\n";
    std::string unzip_cmd =
        "powershell -NoProfile -ExecutionPolicy Bypass -Command "
        "\"Expand-Archive -Path '" + lb_zip + "' "
        "-DestinationPath '" + g_lb_dir + "' -Force\" >nul 2>&1";
    system(unzip_cmd.c_str());

    // Delete zip after extraction
    _unlink(lb_zip.c_str());

    std::string adb_path = lb_pt + "\\adb.exe";
    if (file_exists(adb_path)) {
        g_adb_exe = adb_path;
        std::cout << "  " << C::bng("✔ ADB instalado em: ") << C::dim(adb_path) << "\n";
        return true;
    }
    std::cout << "  " << C::rd("✗ Extracao falhou.") << "\n";
    return false;
}

static bool setup_adb() {
    // 1. Check PATH
    if (system("adb version >nul 2>&1") == 0) {
        g_adb_exe = "adb";
        return true;
    }

    // 2. Check same dir as exe
    char exe_buf[MAX_PATH] = {};
    GetModuleFileNameA(NULL, exe_buf, MAX_PATH);
    std::string exe_path(exe_buf);
    size_t slash = exe_path.find_last_of("\\/");
    if (slash != std::string::npos) {
        std::string candidate = exe_path.substr(0, slash + 1) + "adb.exe";
        if (file_exists(candidate)) { g_adb_exe = candidate; return true; }
        // platform-tools subfolder
        candidate = exe_path.substr(0, slash + 1) + "platform-tools\\adb.exe";
        if (file_exists(candidate)) { g_adb_exe = candidate; return true; }
    }

    // 3. Check %APPDATA%\LeaksBypass\platform-tools
    std::string lb_adb = g_lb_dir + "\\platform-tools\\adb.exe";
    if (file_exists(lb_adb)) { g_adb_exe = lb_adb; return true; }

    // 4. Check Android Studio SDK location
    std::string sdk_path = get_localappdata() + "\\Android\\Sdk\\platform-tools\\adb.exe";
    if (file_exists(sdk_path)) { g_adb_exe = sdk_path; return true; }

    // 5. Check common install paths
    const char* common[] = {
        "C:\\Program Files\\Android\\android-sdk\\platform-tools\\adb.exe",
        "C:\\Program Files (x86)\\Android\\android-sdk\\platform-tools\\adb.exe",
        "C:\\Android\\platform-tools\\adb.exe",
        nullptr
    };
    for (int i = 0; common[i]; i++) {
        if (file_exists(common[i])) { g_adb_exe = common[i]; return true; }
    }

    // 6. Offer download
    std::cout << "\n  " << C::yl("⚠ ADB nao encontrado no sistema.") << "\n";
    std::cout << "  " << C::bwh("Deseja baixar o ADB automaticamente? [S/N] ");
    std::string resp;
    std::getline(std::cin, resp);
    if (to_lower(trim(resp)) == "s" || to_lower(trim(resp)) == "sim") {
        return download_adb();
    }
    return false;
}

// ─── SHELL EXECUTION ────────────────────────────────────────────────────────
static std::string exec_cmd(const std::string& cmd, int /*timeout_sec*/ = 30) {
    FILE* fp = _popen(cmd.c_str(), "r");
    if (!fp) return "";
    std::string result;
    char buf[4096];
    while (fgets(buf, sizeof(buf), fp)) result += buf;
    _pclose(fp);
    return result;
}

static std::string escape_shell_dq(const std::string& cmd) {
    std::string out;
    out.reserve(cmd.size() + 16);
    for (char c : cmd) {
        if (c == '"')       out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '$')  out += "\\$";
        else if (c == '`')  out += "\\`";
        else                out += c;
    }
    return out;
}

// All adb shell calls prefix HISTFILE=/dev/null to suppress shell history (runs on Android shell)
static std::string adb_shell(const std::string& dev, const std::string& cmd, int timeout = 20) {
    (void)timeout;
    std::string full = "\"" + g_adb_exe + "\" -s " + dev +
                       " shell \"HISTFILE=/dev/null; " +
                       escape_shell_dq(cmd) + "\" 2>nul";
    return exec_cmd(full, timeout);
}

static void ultra_batch(const std::string& dev, const std::vector<std::string>& cmds) {
    for (const auto& c : cmds) adb_shell(dev, c, 15);
}

// ─── STDOUT MUTEX ────────────────────────────────────────────────────────────
static std::mutex g_print_mtx;

// ─── TUI HELPERS ─────────────────────────────────────────────────────────────
static void clear_screen() {
    printf("\033[H\033[2J\033[3J");
    fflush(stdout);
}

static void print_header() {
    std::cout << "\n";
    std::cout << "  " << C::bng("██╗     ███████╗ █████╗ ██╗  ██╗███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD, "██║     ██╔════╝██╔══██╗██║ ██╔╝██╔════╝")) << "\n";
    std::cout << "  " << C::bng("██║     █████╗  ███████║█████╔╝ ███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD, "██║     ██╔══╝  ██╔══██║██╔═██╗ ╚════██║")) << "\n";
    std::cout << "  " << C::bng("███████╗███████╗██║  ██║██║  ██╗███████║") << "\n";
    std::cout << "  " << C::col(C::NGX, "╚══════╝╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝") << "\n";
    std::cout << "  " << C::bng("██████╗ ██╗   ██╗██████╗  █████╗ ███████╗███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD, "██╔══██╗╚██╗ ██╔╝██╔══██╗██╔══██╗██╔════╝██╔════╝")) << "\n";
    std::cout << "  " << C::bng("██████╔╝ ╚████╔╝ ██████╔╝███████║███████╗███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD, "██╔══██╗  ╚██╔╝  ██╔═══╝ ██╔══██║╚════██║╚════██║")) << "\n";
    std::cout << "  " << C::bng("██████╔╝   ██║   ██║     ██║  ██║███████║███████║") << "\n";
    std::cout << "  " << C::col(C::NGX, "╚═════╝    ╚═╝   ╚═╝     ╚═╝  ╚═╝╚══════╝╚══════╝") << "\n";
    std::cout << "\n";
}

static void print_footer() {
    std::cout << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n";
    std::cout << "  " << C::dim("by ") << C::bng("doutrinaking")
              << C::col(C::NGX, " · ") << C::bng("nathan")
              << C::col(C::NGX, " · ") << C::bng("chapolin")
              << C::col(C::NGX, "   ") << C::dim("v4.4.0  WIN32") << "\n";
    std::cout << "  " << C::col(C::NGD, "discord.gg/leaksclient") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n";
}

// ─── ADB DEVICE MANAGEMENT ──────────────────────────────────────────────────
static std::vector<std::string> get_adb_devices() {
    std::string out = exec_cmd("\"" + g_adb_exe + "\" devices 2>nul", 10);
    std::vector<std::string> devs;
    for (const auto& line : split_lines(out)) {
        if (line.find("List of") != std::string::npos) continue;
        std::istringstream parts_ss(line);
        std::string id, state;
        parts_ss >> id >> state;
        if (state == "device" && !id.empty()) devs.push_back(id);
    }
    return devs;
}

static bool is_emulator(const std::string& id) {
    return str_contains(id, "emulator") || str_contains(id, "127.0.0.1");
}

// ─── BYPASS HISTÓRICO DE LOGIN ───────────────────────────────────────────────
struct BypassLoginState {
    bool        active      = false;
    std::string original_id;
    std::string target_id;
};

static std::map<std::string, BypassLoginState> g_bypass_map;
static std::mutex g_bypass_mtx;

static std::string get_android_id(const std::string& dev) {
    std::string r = trim(adb_shell(dev, "settings get secure android_id 2>/dev/null", 10));
    if (!r.empty() && r != "null" && r.size() >= 8) return r;

    r = trim(adb_shell(dev,
        "content query --uri content://settings/secure --where \"name='android_id'\" "
        "--projection value 2>/dev/null | grep -oE 'value=[a-f0-9A-F]+' | cut -d= -f2", 10));
    if (!r.empty() && r != "null" && r.size() >= 8) return r;

    r = trim(adb_shell(dev,
        "sqlite3 /data/data/com.android.providers.settings/databases/settings.db "
        "\"SELECT value FROM secure WHERE name='android_id'\" 2>/dev/null", 10));
    return (r == "null" ? "" : r);
}

static bool set_android_id(const std::string& dev, const std::string& new_id) {
    if (new_id.empty() || new_id == "null" || new_id.size() < 8) return false;

    adb_shell(dev, "settings put secure android_id " + new_id + " 2>/dev/null", 12);
    sleep_ms(600);
    if (trim(get_android_id(dev)) == new_id) return true;

    adb_shell(dev,
        "content update --uri content://settings/secure "
        "--where \"name='android_id'\" "
        "--bind value:s:" + new_id + " 2>/dev/null", 12);
    sleep_ms(600);
    if (trim(get_android_id(dev)) == new_id) return true;

    adb_shell(dev,
        "content delete --uri content://settings/secure "
        "--where \"name='android_id'\" 2>/dev/null", 8);
    adb_shell(dev,
        "content insert --uri content://settings/secure "
        "--bind name:s:android_id --bind value:s:" + new_id + " 2>/dev/null", 12);
    sleep_ms(800);
    return (trim(get_android_id(dev)) == new_id);
}

static void bypass_clear_ff_session(const std::string& dev, const std::string& pkg) {
    std::string base = "/sdcard/Android/data/" + pkg + "/files";
    adb_shell(dev,
        "find '" + base + "' -maxdepth 3 \\( "
        "-name '*.token' -o -name '*session*' -o -name '*fingerprint*' "
        "-o -name '*deviceid*' -o -name '*device_id*' -o -name '*uid_cache*' "
        "-o -name '*auth_cache*' \\) 2>/dev/null | "
        "head -20 | xargs -r rm -f 2>/dev/null", 15);
    adb_shell(dev, "rm -rf '" + base + "/cache/' 2>/dev/null", 8);
    adb_shell(dev, "rm -rf '" + base + "/CrashDump/' 2>/dev/null", 5);
}

static bool bypass_login_apply(const std::string& source_dev,
                                const std::string& target_dev) {
    std::lock_guard<std::mutex> lk(g_bypass_mtx);

    std::cout << "  " << C::dim("Fechando FreeFire no source...") << "\n";
    adb_shell(source_dev, "am force-stop com.dts.freefireth  2>/dev/null", 10);
    adb_shell(source_dev, "am force-stop com.dts.freefiremax 2>/dev/null", 10);
    sleep_ms(600);

    std::cout << "  " << C::dim("Limpando cache de sessao do FF...") << "\n";
    bypass_clear_ff_session(source_dev, "com.dts.freefireth");
    bypass_clear_ff_session(source_dev, "com.dts.freefiremax");

    std::string orig = get_android_id(source_dev);
    std::string tgt  = get_android_id(target_dev);

    std::cout << "  " << C::dim("Android ID source:  ") << C::col(C::YL, orig) << "\n";
    std::cout << "  " << C::dim("Android ID target:  ") << C::col(C::NG,  tgt) << "\n";

    if (tgt.empty() || tgt == "null") {
        std::cout << "  " << C::rd("Nao foi possivel obter Android ID do target.") << "\n";
        return false;
    }
    if (orig == tgt) {
        std::cout << "  " << C::yl("IDs ja sao iguais — bypass desnecessario.") << "\n";
        BypassLoginState st;
        st.active = true; st.original_id = orig; st.target_id = tgt;
        g_bypass_map[source_dev] = st;
        return true;
    }

    std::cout << "  " << C::dim("Injetando Android ID do target no source...") << "\n";
    bool ok = set_android_id(source_dev, tgt);
    if (!ok) {
        std::cout << "  " << C::rd("Falha ao injetar Android ID.") << "\n";
        return false;
    }

    bypass_clear_ff_session(source_dev, "com.dts.freefireth");
    bypass_clear_ff_session(source_dev, "com.dts.freefiremax");

    BypassLoginState st;
    st.active = true; st.original_id = orig; st.target_id = tgt;
    g_bypass_map[source_dev] = st;

    std::cout << "  " << C::bng("✔ BYPASS ATIVO") << "\n";
    std::cout << "  " << C::dim("  Source joga com ID do target") << "\n";
    std::cout << "  " << C::dim("  Source NAO aparece no historico de login") << "\n";
    std::cout << "  " << C::dim("  Abra o FF agora no source e jogue normalmente") << "\n";
    return true;
}

static void bypass_login_restore(const std::string& source_dev) {
    std::lock_guard<std::mutex> lk(g_bypass_mtx);
    auto it = g_bypass_map.find(source_dev);
    if (it == g_bypass_map.end() || !it->second.active) return;

    bool ok = set_android_id(source_dev, it->second.original_id);
    if (ok) {
        std::cout << "  " << C::bng("✔") << " Android ID restaurado em " << C::dim(source_dev) << "\n";
        it->second.active = false;
    } else {
        std::cout << "  " << C::rd("Falha ao restaurar Android ID em ") << C::dim(source_dev) << "\n";
        std::cout << "  " << C::dim("  ID original era: ") << C::col(C::YL, it->second.original_id) << "\n";
    }
}

static bool bypass_login_is_active(const std::string& source_dev) {
    std::lock_guard<std::mutex> lk(g_bypass_mtx);
    auto it = g_bypass_map.find(source_dev);
    return it != g_bypass_map.end() && it->second.active;
}

// ─── FREE FIRE PATHS ────────────────────────────────────────────────────────
static std::string ff_package(const std::string& ver) {
    return (ver == "max") ? "com.dts.freefiremax" : "com.dts.freefireth";
}

static std::string replay_base_path(const std::string& ver) {
    return "/sdcard/Android/data/" + ff_package(ver) + "/files/MReplays";
}

// ─── PULL FILE FROM DEVICE ──────────────────────────────────────────────────
static bool pull_file(const std::string& dev,
                      const std::string& remote,
                      const std::string& local) {
    _unlink(local.c_str());

    /* Method 1: exec-out cat */
    {
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " exec-out \"cat '" + remote + "'\" 2>nul";
        FILE* fp = _popen(cmd.c_str(), "rb");
        if (fp) {
            std::vector<char> buf;
            char chunk[8192];
            size_t n;
            while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0)
                buf.insert(buf.end(), chunk, chunk + n);
            _pclose(fp);
            if (!buf.empty() &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("Permission denied") == std::string::npos &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("No such file") == std::string::npos) {
                std::ofstream out(local, std::ios::binary | std::ios::trunc);
                if (out) { out.write(buf.data(), buf.size()); return true; }
            }
        }
    }
    _unlink(local.c_str());

    /* Method 2: adb pull */
    {
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " pull \"" + remote + "\" \"" + local + "\" >nul 2>&1";
        system(cmd.c_str());
        struct _stat st;
        if (_stat(local.c_str(), &st) == 0 && st.st_size > 0) return true;
    }
    _unlink(local.c_str());

    /* Method 3: Samsung fallback via /sdcard/Download */
    {
        size_t slash = remote.rfind('/');
        std::string fname = (slash == std::string::npos) ? remote : remote.substr(slash + 1);
        std::string dl = "/sdcard/Download/" + fname;
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " exec-out \"cat '" + dl + "'\" 2>nul";
        FILE* fp = _popen(cmd.c_str(), "rb");
        if (fp) {
            std::vector<char> buf;
            char chunk[8192];
            size_t n;
            while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0)
                buf.insert(buf.end(), chunk, chunk + n);
            _pclose(fp);
            if (!buf.empty() &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("Permission denied") == std::string::npos) {
                std::ofstream out(local, std::ios::binary | std::ios::trunc);
                if (out) { out.write(buf.data(), buf.size()); return true; }
            }
        }
    }
    return false;
}

// ─── BYPASS LOGCAT: BUFFER SHRINK + PRIORITY EVICTION ───────────────────────
static void ultra_buffer_shrink_evict(const std::string& dev) {
    ultra_batch(dev, {
        "logcat -G 64K 2>/dev/null",
        "logcat -b main   -G 64K 2>/dev/null",
        "logcat -b system -G 64K 2>/dev/null",
        "logcat -b events -G 64K 2>/dev/null",
        "logcat -b crash  -G 64K 2>/dev/null",
        "logcat -b kernel -G 64K 2>/dev/null",
        "logcat -b radio  -G 64K 2>/dev/null",
        "logcat -P '~2000' 2>/dev/null",
    });
}

static void ultra_clear_selective(const std::string& dev) {
    ultra_batch(dev, {
        "logcat -b events   -c 2>/dev/null",
        "logcat -b security -c 2>/dev/null",
        "logcat -b kernel   -c 2>/dev/null",
        "logcat -b stats    -c 2>/dev/null",
        "logcat -b radio    -c 2>/dev/null",
        "logcat -b crash    -c 2>/dev/null",
    });
}

static void ultra_wipe_dmesg(const std::string& dev) {
    adb_shell(dev, "dmesg -C 2>/dev/null || dmesg --clear 2>/dev/null", 10);
}

static void ultra_wipe_adb_props(const std::string& dev) {
    ultra_batch(dev, {
        "settings delete global adb_allowed_connection_time 2>/dev/null",
        "settings delete global adb_wifi_enabled 2>/dev/null",
        "dumpsys usb --clear-adb-auth 2>/dev/null",
    });
}

static std::string tcp_get_adb_port(const std::string& dev) {
    std::string p = trim(adb_shell(dev, "getprop service.adb.tcp.port 2>/dev/null", 8));
    return (p == "0" || p.empty()) ? "" : p;
}

static void tcp_clear_logs(const std::string& dev) {
    for (const char* buf : {"events","security","kernel","stats","radio","crash"})
        adb_shell(dev, std::string("logcat -b ") + buf + " -c 2>/dev/null", 8);

    adb_shell(dev, "dumpsys netstats reset 2>/dev/null", 10);
    adb_shell(dev, "dumpsys connectivity --clear 2>/dev/null", 10);
    adb_shell(dev, "ip neigh flush all 2>/dev/null", 5);

    std::string flood =
        "HISTFILE=/dev/null; "
        "for i in $(seq 1 100); do "
        "  log -t ConnectivityService -p D 'Network validation probe ok NET_CAPABILITY_INTERNET'; "
        "  log -t WifiService -p D 'Scan results available: count='$((6+i%4))' freq=2437 rssi=-61'; "
        "  log -t NetworkManagement -p D 'Interface link state update: wlan0 UP'; "
        "  log -t PackageManager -p D 'Background dex optimizer finished: com.android.systemui'; "
        "  log -t ActivityManager -p D 'Scheduling restart of crashed service com.google.android.gms pid='$((i+3000))''; "
        "  log -t InputReader -p D 'Touch event processed: device=0 action=UP x=0 y=0'; "
        "  log -t SensorService -p D 'Sensor poll cycle id=1 latency='$i'ms'; "
        "  log -t AudioFlinger -p D 'Mixer thread cycle period='$((i*2))'ms underrun=0'; "
        "  log -t DisplayManager -p D 'Brightness changed: level='$((40+i%55))' smooth=true'; "
        "  log -t StorageManager -p D 'Primary storage scan complete files='$((i*17))' dirs='$i; "
        "done 2>/dev/null";
    adb_shell(dev, flood, 90);

    for (const char* buf : {"events","security","stats"})
        adb_shell(dev, std::string("logcat -b ") + buf + " -c 2>/dev/null", 8);

    for (const char* buf : {"","events","crash","kernel","radio"})
        adb_shell(dev, std::string("logcat -b ") + (strlen(buf)?buf:"main") + " -G 8M 2>/dev/null", 8);
}

static void tcp_close_no_trace(const std::string& dev) {
    std::string cur_port = tcp_get_adb_port(dev);

    if (!cur_port.empty()) {
        adb_shell(dev, "iptables  -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
        adb_shell(dev, "ip6tables -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
    }
    if (!cur_port.empty()) {
        adb_shell(dev, "ss -K dport = :" + cur_port + " 2>/dev/null", 5);
        adb_shell(dev, "ss -K sport = :" + cur_port + " 2>/dev/null", 5);
    }

    std::string disc_cmd = "\"" + g_adb_exe + "\" disconnect " + dev + " >nul 2>&1";
    system(disc_cmd.c_str());
}

static void ultra_wipe_dumpsys(const std::string& dev) {
    ultra_batch(dev, {
        "dumpsys batterystats --reset 2>/dev/null",
        "dumpsys activity clear-start-info 2>/dev/null",
        "dumpsys processinfo clear 2>/dev/null",
    });
}

static void ultra_samsung_bypass(const std::string& dev) {
    ultra_batch(dev, {
        "mkdir -p /data/local/tmp/.trace_lock 2>/dev/null",
        "setprop ro.micd.level 0 2>/dev/null",
        "am broadcast -a com.samsung.android.AdvancedMenu.CLOSE 2>/dev/null",
    });
}

static void ultra_second_pass(const std::string& dev) {
    ultra_batch(dev, {
        "logcat -b events   -c 2>/dev/null",
        "logcat -b security -c 2>/dev/null",
        "logcat -b stats    -c 2>/dev/null",
    });
}

static void ultra_flood(const std::string& dev) {
    std::string cmd =
        "HISTFILE=/dev/null; "
        "for i in $(seq 1 110); do "
        "  log -t PowerManagerService -p D 'WakeLock acquired: id='$i' level=2 flags=0'; "
        "  log -t BatteryService -p D 'Battery update: level=85 plugged=0 health=2 status=3'; "
        "  log -t WindowManager -p D 'Activity resize trigger id='$i; "
        "  log -t ActivityManager -p D 'Start proc: com.android.systemui pid='$((i+1000))''; "
        "  log -t PackageManager -p D 'Package scan complete: com.android.providers.media'; "
        "  log -t SurfaceFlinger -p D 'VSYNC event timestamp='$i'000000'; "
        "  log -t AudioService -p D 'Audio focus changed: GAIN stream=3 flags=0'; "
        "  log -t LocationManager -p D 'Location update provider=network lat=0.0 lon=0.0'; "
        "  log -t ConnectivityService -p D 'Network state change: type=1 state=CONNECTED'; "
        "  log -t WifiService -p D 'Scan results available: count=8'; "
        "  log -t InputDispatcher -p D 'Dispatch cycle finished: seq='$i; "
        "  log -t VoldConnector -p D 'Volume mounted: /storage/emulated/0 state=mounted'; "
        "  log -t SystemServer -p D 'Health check ok: uptime='$((i*5))'s'; "
        "  log -t StorageManager -p D 'Primary storage scan complete files='$((i*12))' dirs='$i; "
        "done 2>/dev/null";
    adb_shell(dev, cmd, 60);
}

static void ultra_buffer_restore(const std::string& dev) {
    ultra_batch(dev, {
        "logcat -G 8M 2>/dev/null",
        "logcat -b main   -G 8M 2>/dev/null",
        "logcat -b system -G 8M 2>/dev/null",
        "logcat -b events -G 8M 2>/dev/null",
        "logcat -b crash  -G 8M 2>/dev/null",
        "logcat -b kernel -G 8M 2>/dev/null",
        "logcat -b radio  -G 8M 2>/dev/null",
        "logcat -P '' 2>/dev/null",
    });
}

// ─── TIMESTAMP FIX ──────────────────────────────────────────────────────────
static void ultra_timestamp_fix(const std::string& dev,
                                 const std::string& replay_path,
                                 const std::string& bin_name,
                                 const std::string& new_name) {
    std::string old_bin  = replay_path + "/" + bin_name;
    std::string old_json = replay_path + "/" + bin_name.substr(0, bin_name.size() - 4) + ".json";
    std::string new_bin  = replay_path + "/" + new_name;
    std::string new_json = replay_path + "/" + new_name.substr(0, new_name.size() - 4) + ".json";

    if (bin_name != new_name) {
        adb_shell(dev, "mv '" + old_bin  + "' '" + new_bin  + "' 2>/dev/null", 10);
        adb_shell(dev, "mv '" + old_json + "' '" + new_json + "' 2>/dev/null", 10);
    }

    adb_shell(dev, "touch '" + new_bin  + "' 2>/dev/null", 10);
    adb_shell(dev, "touch '" + new_json + "' 2>/dev/null", 10);
    adb_shell(dev, "touch '" + replay_path + "' 2>/dev/null", 5);

    std::string sed_cmd = "sed -i 's/\"FileName\":\"[^\"]*\"/\"FileName\":\"" +
                          new_name + "\"/g' '" + new_json + "' 2>/dev/null";
    adb_shell(dev, sed_cmd, 10);
}

// ─── NUCLEAR BYPASS PIPELINE ────────────────────────────────────────────────
struct BypassProgress {
    std::atomic<int>  step{0};
    std::atomic<bool> done{false};
};

static void run_nuclear_bypass(const std::string& dev, BypassProgress& prog) {
    prog.step = 1;  ultra_buffer_shrink_evict(dev);
    prog.step = 2;  ultra_clear_selective(dev);
    prog.step = 3;  ultra_wipe_dmesg(dev);
    prog.step = 4;  ultra_wipe_adb_props(dev);
    prog.step = 5;  ultra_wipe_dumpsys(dev);
    prog.step = 6;  ultra_samsung_bypass(dev);
    prog.step = 7;  ultra_second_pass(dev);
    prog.step = 8;  ultra_flood(dev);
    prog.step = 9;  ultra_clear_selective(dev);
    prog.step = 10; ultra_buffer_restore(dev);
    prog.done = true;
}

// ─── STATUS BAR ─────────────────────────────────────────────────────────────
static void print_status_bar(const std::vector<std::string>& devs,
                              bool monitoring,
                              const std::string& ff_origin,
                              const std::string& ff_dest) {
    std::string adb_lbl = devs.empty()
        ? C::rd("✘ DESCONECTADO")
        : C::col(C::NG, "✔ " + std::to_string(devs.size()) + " conectado(s)");
    std::string mon_lbl = monitoring
        ? C::col(C::B, C::col(C::NG, "● ATIVO"))
        : C::col(C::DIM, C::col(C::RD, "○ PARADO"));
    std::string ff_lbl;
    if (ff_origin != ff_dest) {
        ff_lbl = C::col(C::GR2, (ff_origin == "normal" ? "NORMAL" : "MAX") +
                                std::string(" -> ") +
                                (ff_dest == "normal" ? "NORMAL" : "MAX"));
    } else {
        ff_lbl = C::col(C::GR2, ff_origin == "normal" ? "NORMAL" : "MAX");
    }

    int bypass_active_count = 0;
    {
        std::lock_guard<std::mutex> lk(g_bypass_mtx);
        for (auto& kv : g_bypass_map) if (kv.second.active) bypass_active_count++;
    }
    std::string bypass_lbl = bypass_active_count > 0
        ? C::col(C::B, C::col(C::MAG, "● " + std::to_string(bypass_active_count) + " ATIVO(S)"))
        : C::col(C::DIM, "○ off");

    std::cout << "  " << C::col(C::GR2, "╭" + std::string(38, '-') + "╮") << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  "
              << C::col(C::NGD, "ADB") << "  " << adb_lbl << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  "
              << C::col(C::NGD, "MONITOR") << " " << mon_lbl << "   "
              << C::col(C::NGD, "FF") << " " << ff_lbl << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  "
              << C::col(C::MAG, "BYPASS HIST") << " " << bypass_lbl << "\n";
    std::cout << "  " << C::col(C::GR2, "╰" + std::string(38, '-') + "╯") << "\n\n";
}

// ─── JSON HELPERS ────────────────────────────────────────────────────────────
static std::string update_json_field(const std::string& json,
                                      const std::string& key,
                                      const std::string& value) {
    std::string k = "\"" + key + "\":\"";
    size_t p = json.find(k);
    if (p == std::string::npos) return json;
    p += k.size();
    size_t e = json.find('"', p);
    if (e == std::string::npos) return json;
    return json.substr(0, p) + value + json.substr(e);
}

static std::string update_json_bool(const std::string& json,
                                     const std::string& key,
                                     bool value) {
    std::string k = "\"" + key + "\":";
    size_t p = json.find(k);
    if (p == std::string::npos) return json;
    p += k.size();
    while (p < json.size() && json[p] == ' ') p++;
    size_t e = json.find_first_of(",}", p);
    if (e == std::string::npos) return json;
    return json.substr(0, p) + (value ? "true" : "false") + json.substr(e);
}

// ─── REPLAY TRANSFER ────────────────────────────────────────────────────────
static std::mutex transfer_lock;

struct TransferState {
    std::string origin_ff  = "normal";
    std::string dest_ff    = "normal";
    bool monitoring        = false;
    std::atomic<bool> monitor_running{false};
    std::thread monitor_thread;
};

static void process_transfer(const std::string& origin_id,
                              const std::string& dest_id,
                              const std::string& origin_ver,
                              const std::string& dest_ver,
                              const std::string& file_name) {
    std::lock_guard<std::mutex> lk(transfer_lock);
    std::string pkg_dest = ff_package(dest_ver);
    std::string o_path   = replay_base_path(origin_ver);
    std::string d_path   = replay_base_path(dest_ver);

    bool bypass_on = bypass_login_is_active(origin_id);

    std::cout << "\n  " << C::col(C::NG, "◆") << " PROCESSANDO: "
              << C::bwh(file_name.substr(0, 28)) << "...\n";

    if (bypass_on)
        std::cout << "  " << C::mag("● BYPASS HISTORICO ATIVO — source nao aparecera no login") << "\n";

    // Use temp dir in %APPDATA%\LeaksBypass\tmp
    std::string tmpdir = g_lb_dir + "\\tmp";
    make_dir(tmpdir);
    auto now_tp = std::chrono::system_clock::now().time_since_epoch().count();
    std::string ts = std::to_string(now_tp);
    std::string local_bin  = tmpdir + "\\lk_" + ts + ".bin";
    std::string local_json = tmpdir + "\\lk_" + ts + ".json";
    std::string local_dest = tmpdir + "\\lk_" + ts + "_d.json";

    auto cleanup = [&]() {
        _unlink(local_bin.c_str());
        _unlink(local_json.c_str());
        _unlink(local_dest.c_str());
    };

    std::cout << "  " << C::dim("Fechando o jogo na origem...") << "\n";
    adb_shell(origin_id, "am force-stop " + ff_package(origin_ver), 15);
    adb_shell(origin_id, "sync", 5);
    sleep_ms(2000);

    std::string origin_bin  = o_path + "/" + file_name;
    std::string json_name   = file_name.substr(0, file_name.size() - 4) + ".json";
    std::string origin_json = o_path + "/" + json_name;

    std::cout << "  " << C::dim("Lendo arquivo .bin...") << "\n";
    if (!pull_file(origin_id, origin_bin, local_bin)) {
        std::cout << "  " << C::rd("✗") << " ERRO: Nao foi possivel ler o .bin.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }
    struct _stat st;
    if (_stat(local_bin.c_str(), &st) != 0 || st.st_size == 0) {
        std::cout << "  " << C::rd("✗") << " ERRO: .bin vazio.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }

    std::cout << "  " << C::dim("Lendo arquivo .json...") << "\n";
    bool json_ok = pull_file(origin_id, origin_json, local_json);
    if (!json_ok || (_stat(local_json.c_str(), &st) == 0 && st.st_size == 0)) {
        std::cout << "  " << C::yl("⚠ JSON vazio. Tentando novamente...") << "\n";
        sleep_ms(2000);
        json_ok = pull_file(origin_id, origin_json, local_json);
        if (!json_ok || (_stat(local_json.c_str(), &st) == 0 && st.st_size == 0)) {
            std::cout << "  " << C::rd("✗") << " ERRO: JSON corrompido ou partida nao finalizada.\n";
            if (bypass_on) bypass_login_restore(origin_id);
            cleanup(); return;
        }
    }

    std::string json_content;
    {
        std::ifstream f(local_json);
        if (!f.is_open()) {
            std::cout << "  " << C::rd("✗") << " ERRO: Falha ao abrir JSON local.\n";
            if (bypass_on) bypass_login_restore(origin_id);
            cleanup(); return;
        }
        std::ostringstream ss;
        ss << f.rdbuf();
        json_content = ss.str();
        if (json_content.size() >= 3 &&
            (unsigned char)json_content[0] == 0xEF &&
            (unsigned char)json_content[1] == 0xBB &&
            (unsigned char)json_content[2] == 0xBF)
            json_content = json_content.substr(3);
        json_content.erase(
            std::remove(json_content.begin(), json_content.end(), '\0'),
            json_content.end());
    }
    if (json_content.empty() || json_content.find('{') == std::string::npos) {
        std::cout << "  " << C::rd("✗") << " ERRO: JSON corrompido.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }

    char ts_buf[32];
    time_t now_t = time(nullptr);
    struct tm* lt = localtime(&now_t);
    strftime(ts_buf, sizeof(ts_buf), "%Y-%m-%d-%H-%M-%S", lt);
    std::string suffix = (file_name.find('_') != std::string::npos)
        ? file_name.substr(file_name.find('_') + 1)
        : file_name;
    std::string new_name = std::string(ts_buf) + "_" + suffix;
    std::string match_dt = new_name.substr(0, new_name.size() - 8);

    json_content = update_json_field(json_content, "FileName",          new_name);
    json_content = update_json_field(json_content, "MatchDateTime",     match_dt);
    json_content = update_json_field(json_content, "MatchDateShowTime", match_dt);
    json_content = update_json_bool (json_content, "IsEmulatorPool",    false);
    json_content = update_json_bool (json_content, "is_saved",          false);
    json_content = update_json_bool (json_content, "IsSaved",           false);

    if (origin_ver != dest_ver) {
        if (dest_ver == "max")
            json_content = update_json_field(json_content, "Version", "2.126.1");
        else
            json_content = update_json_field(json_content, "Version", "1.126.1");
    }

    {
        std::ofstream f(local_dest);
        if (!f) {
            std::cout << "  " << C::rd("✗") << " ERRO: Falha ao escrever JSON destino.\n";
            if (bypass_on) bypass_login_restore(origin_id);
            cleanup(); return;
        }
        f << json_content;
    }

    std::cout << "  " << C::dim("Enviando arquivos para o destino...") << "\n";
    adb_shell(dest_id, "am force-stop " + pkg_dest, 15);
    sleep_ms(1500);

    std::string new_bin_path  = d_path + "/" + new_name;
    std::string new_json_path = d_path + "/" + new_name.substr(0, new_name.size() - 4) + ".json";
    std::string pub_bin  = "/sdcard/Download/phzn_tmp_" + ts + ".bin";
    std::string pub_json = "/sdcard/Download/phzn_tmp_" + ts + ".json";

    adb_shell(dest_id, "mkdir -p '" + d_path + "' 2>/dev/null", 10);

    std::string push_cmd_bin  = "\"" + g_adb_exe + "\" -s " + dest_id +
                                " push \"" + local_bin  + "\" \"" + new_bin_path  + "\" >nul 2>&1";
    std::string push_cmd_json = "\"" + g_adb_exe + "\" -s " + dest_id +
                                " push \"" + local_dest + "\" \"" + new_json_path + "\" >nul 2>&1";
    system(push_cmd_bin.c_str());
    system(push_cmd_json.c_str());

    std::string check = adb_shell(dest_id, "ls '" + new_bin_path + "' 2>/dev/null", 10);
    bool copy_ok = !check.empty() && !str_contains(check, "No such file");

    if (!copy_ok) {
        std::string pb1 = "\"" + g_adb_exe + "\" -s " + dest_id +
                          " push \"" + local_bin  + "\" \"" + pub_bin  + "\" >nul 2>&1";
        std::string pb2 = "\"" + g_adb_exe + "\" -s " + dest_id +
                          " push \"" + local_dest + "\" \"" + pub_json + "\" >nul 2>&1";
        system(pb1.c_str());
        system(pb2.c_str());
        adb_shell(dest_id, "cp '"  + pub_bin  + "' '" + new_bin_path  + "' 2>/dev/null", 20);
        adb_shell(dest_id, "cp '" + pub_json + "' '" + new_json_path + "' 2>/dev/null", 10);
        adb_shell(dest_id, "rm -f '" + pub_bin + "' '" + pub_json + "' 2>/dev/null", 10);
        check = adb_shell(dest_id, "ls '" + new_bin_path + "' 2>/dev/null", 10);
        copy_ok = !check.empty() && !str_contains(check, "No such file");
    }

    if (copy_ok) {
        adb_shell(dest_id, "chmod 644 '" + new_bin_path + "' '" + new_json_path + "' 2>/dev/null", 10);
        std::cout << "  " << C::bng("✔") << " " << C::bng("REPLAY INJETADO COM SUCESSO") << "\n";
    } else {
        std::cout << "  " << C::yl("⚠") << " " << C::col(C::B, C::col(C::YL, "BLOQUEIO DO ANDROID DETECTADO")) << "\n";
        std::cout << "  " << C::col(C::WH, "Os arquivos estao na pasta Download.") << "\n";
        std::cout << "  " << C::col(C::WH, "Use o ZArchiver para mover para:") << "\n";
        std::cout << "  " << C::dim(d_path) << "\n\n";
        std::string dl_bin  = "/sdcard/Download/" + new_name;
        std::string dl_json = "/sdcard/Download/" + new_name.substr(0, new_name.size() - 4) + ".json";
        std::string pb3 = "\"" + g_adb_exe + "\" -s " + dest_id +
                          " push \"" + local_bin  + "\" \"" + dl_bin  + "\" >nul 2>&1";
        std::string pb4 = "\"" + g_adb_exe + "\" -s " + dest_id +
                          " push \"" + local_dest + "\" \"" + dl_json + "\" >nul 2>&1";
        system(pb3.c_str());
        system(pb4.c_str());
    }

    ultra_timestamp_fix(dest_id, d_path, new_name, new_name);

    if (bypass_on) {
        std::cout << "  " << C::dim("Restaurando Android ID do source...") << "\n";
        bypass_login_restore(origin_id);
    }

    sleep_ms(500);
    adb_shell(dest_id,
        "monkey -p " + pkg_dest + " -c android.intent.category.LAUNCHER 1 2>/dev/null", 10);
    std::cout << "  " << C::col(C::NGD, "►") << " " << C::col(C::WH, "JOGO REINICIADO AUTOMATICAMENTE") << "\n";

    cleanup();
}

// ─── MONITOR ────────────────────────────────────────────────────────────────
static void monitor_loop(TransferState& ts_state) {
    std::set<std::string> last_set;
    bool initialized = false;

    while (ts_state.monitor_running.load()) {
        auto devs = get_adb_devices();
        std::vector<std::string> phones;
        for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

        if (phones.size() < 2) { sleep_ms(3000); continue; }

        std::string origin_id = phones[0];
        std::string dest_id   = phones[1];
        std::string o_path    = replay_base_path(ts_state.origin_ff);

        std::string ls_out = adb_shell(origin_id, "ls '" + o_path + "' 2>/dev/null", 10);
        std::set<std::string> files_now;
        for (const auto& line : split_lines(ls_out)) {
            std::string f = trim(line);
            if (f.size() > 4 && f.substr(f.size() - 4) == ".bin")
                files_now.insert(f);
        }

        if (!initialized) {
            last_set = files_now;
            initialized = true;
            sleep_ms(5000);
            continue;
        }

        for (const auto& f : files_now) {
            if (last_set.find(f) == last_set.end()) {
                {
                    std::lock_guard<std::mutex> lk(g_print_mtx);
                    std::cout << "\n  " << C::bng("◆") << " NOVO REPLAY DETECTADO: " << C::col(C::WH, f) << "\n";
                    fflush(stdout);
                }
                std::thread([=, &ts_state]() {
                    process_transfer(origin_id, dest_id,
                                     ts_state.origin_ff, ts_state.dest_ff, f);
                }).detach();
            }
        }
        last_set = files_now;
        sleep_ms(5000);
    }
}

// ─── INPUT (Windows — sem problemas de IME) ──────────────────────────────────
static std::string win_read_line() {
    std::string line;
    std::getline(std::cin, line);
    return trim(line);
}
static void win_getline(std::string& out) { out = win_read_line(); }

// ─── MENU: PAREAR ────────────────────────────────────────────────────────────
static void menu_pair() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  PAREAR DISPOSITIVO") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    std::string ip, port, code;
    std::cout << "  " << C::col(C::NGD, "IP") << "  › "; win_getline(ip);  ip = trim(ip);
    std::cout << "  " << C::col(C::NGD, "PORTA PAREAMENTO") << "  › "; win_getline(port); port = trim(port);
    std::cout << "  " << C::col(C::NGD, "CODIGO") << "  › "; win_getline(code); code = trim(code);

    if (ip.empty() || port.empty() || code.empty()) {
        std::cout << "\n  " << C::rd("✘  TODOS OS CAMPOS SAO OBRIGATORIOS") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::string out;
    bool paired = false;

    /* Metodo 1: adb pair IP:PORT CODE */
    {
        std::string cmd = "\"" + g_adb_exe + "\" pair " + ip + ":" + port + " " + code + " 2>&1";
        out = exec_cmd(cmd, 30);
        paired = str_contains(to_lower(out), "successfully paired") ||
                 str_contains(to_lower(out), "paired to");
    }

    /* Metodo 2: echo pipe */
    if (!paired) {
        // On Windows, use 'echo' with pipe
        std::string cmd = "echo " + code + " | \"" + g_adb_exe + "\" pair " + ip + ":" + port + " 2>&1";
        out = exec_cmd(cmd, 30);
        paired = str_contains(to_lower(out), "successfully paired") ||
                 str_contains(to_lower(out), "paired to");
    }

    if (!out.empty())
        std::cout << "\n  " << C::dim(trim(out)) << "\n";

    if (paired) {
        std::cout << "\n  " << C::bng("✔") << " PAREADO\n";
        std::cout << "  " << C::col(C::NGD, "PORTA CONEXAO") << " › "; win_getline(port);
        port = trim(port);
        if (port.empty()) port = "37000";
        std::string target = ip + ":" + port;
        bool final_ok = false;
        for (int attempt = 1; attempt <= 5; attempt++) {
            std::string conn_cmd = "\"" + g_adb_exe + "\" connect " + target + " 2>&1";
            std::string conn_out = exec_cmd(conn_cmd, 15);
            bool ok = str_contains(to_lower(conn_out), "connected to") &&
                      !str_contains(to_lower(conn_out), "failed") &&
                      !str_contains(to_lower(conn_out), "unable");
            if (ok) {
                std::cout << "\n  " << C::bng("✔") << " " << C::bng("CONECTADO  ")
                          << C::dim(target) << "\n";
                final_ok = true;
                break;
            }
            std::cout << "  " << C::dim("tentativa " + std::to_string(attempt) + "/5 — " + conn_out.substr(0, 50)) << "\n";
            sleep_ms(1500);
        }

        if (final_ok) {
            srand((unsigned)time(nullptr));
            int rport = 15000 + (rand() % 45000);
            std::cout << "  " << C::dim("Trocando para porta aleatoria :" + std::to_string(rport) + "...") << "\n";
            std::string sw_cmd = "\"" + g_adb_exe + "\" -s " + target +
                                 " tcpip " + std::to_string(rport) + " 2>&1";
            std::string sw_out = exec_cmd(sw_cmd, 15);
            if (str_contains(sw_out, "restarting") || str_contains(sw_out, "daemon")) {
                sleep_ms(2500);
                std::string new_target = ip + ":" + std::to_string(rport);
                std::string rc_cmd = "\"" + g_adb_exe + "\" connect " + new_target + " 2>&1";
                std::string rc_out = exec_cmd(rc_cmd, 15);
                if (str_contains(to_lower(rc_out), "connected to"))
                    std::cout << "  " << C::col(C::NGD, "Porta aleatoria ativa: ")
                              << C::bwh(":" + std::to_string(rport)) << "\n";
            }
        }
    } else {
        std::cout << "  " << C::rd("✘ PAREAMENTO FALHOU") << "\n";
        std::cout << "  " << C::dim("Dica: gere um novo codigo no celular remoto e tente novamente.") << "\n";
    }
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: LISTAR DISPOSITIVOS ───────────────────────────────────────────────
static void menu_list_devices() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  DISPOSITIVOS CONECTADOS") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    auto devs = get_adb_devices();
    if (devs.empty())
        std::cout << "  " << C::rd("✘ NENHUM DISPOSITIVO DETECTADO") << "\n";
    for (const auto& d : devs) {
        std::string kind = is_emulator(d) ? C::col(C::YL, "[EMU]") : C::col(C::NG, "[CEL]");
        bool bp = bypass_login_is_active(d);
        std::string bp_lbl = bp ? C::mag("  [BYPASS HIST.]") : "";
        std::cout << "  " << C::col(C::NGX, "│") << "  " << kind << "  " << C::bwh(d) << bp_lbl << "\n";
    }
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: PASSAR REPLAY ─────────────────────────────────────────────────────
static void menu_pass_replay(TransferState& ts) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  PASSAR REPLAY") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    if (devs.size() < 2) {
        std::cout << "  " << C::yl("⚠ ATENCAO: Voce precisa ter OS DOIS celulares conectados.") << "\n";
        std::cout << "  " << C::dim("Use a opcao [1] para conectar os dispositivos.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "ORIGEM (onde estao os arquivos):") << "\n";
    for (size_t i = 0; i < devs.size(); i++) {
        bool bp = bypass_login_is_active(devs[i]);
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                  << " " << C::bwh(devs[i])
                  << (bp ? C::mag("  [BYPASS HIST.]") : "") << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; win_getline(idx_s);
    int src_idx = 0;
    try { src_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (src_idx < 0 || src_idx >= (int)devs.size()) return;
    std::string origin_id = devs[src_idx];

    std::cout << "\n  " << C::col(C::NGD, "DESTINO (que vai receber):") << "\n";
    for (size_t i = 0; i < devs.size(); i++) {
        if (devs[i] == origin_id) continue;
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(devs[i]) << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; win_getline(idx_s);
    int dst_idx = 0;
    try { dst_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (dst_idx < 0 || dst_idx >= (int)devs.size() || devs[dst_idx] == origin_id) return;
    std::string dest_id = devs[dst_idx];

    std::string o_path = replay_base_path(ts.origin_ff);
    std::cout << "\n  " << C::dim("Procurando replays...") << "\n";
    std::string ls_out = adb_shell(origin_id, "ls '" + o_path + "' 2>/dev/null", 15);
    std::vector<std::string> bins;
    for (const auto& line : split_lines(ls_out)) {
        std::string f = trim(line);
        if (f.size() > 4 && f.substr(f.size() - 4) == ".bin") bins.push_back(f);
    }
    std::sort(bins.begin(), bins.end(), std::greater<std::string>());

    if (bins.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM REPLAY EM: ") << C::dim(o_path) << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::string newest = bins[0];
    std::cout << "  " << C::col(C::NGD, "REPLAY MAIS RECENTE:") << "\n";
    std::cout << "  " << C::col(C::GR2, "╭" + std::string(46, '-') + "╮") << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bwh(newest.substr(0, 44)) << "  " << C::col(C::GR2, "│") << "\n";
    std::cout << "  " << C::col(C::GR2, "╰" + std::string(46, '-') + "╯") << "\n\n";
    std::cout << "  " << C::col(C::NG, "►") << " INICIANDO TRANSFERENCIA...\n\n";

    std::thread t([=, &ts]() {
        process_transfer(origin_id, dest_id, ts.origin_ff, ts.dest_ff, newest);
    });
    t.join();

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: ERASER DE LOGS ────────────────────────────────────────────────────
static void menu_nuclear_bypass() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  ERASER DE LOGS") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        sleep_ms(1500);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    static const char* steps[] = {
        "Shrink buffers + evicao UID 2000",
        "Clear seletivo (events/security/kernel)",
        "Wiping dmesg",
        "Wiping ADB props",
        "Reset dumpsys stats",
        "Samsung bypass",
        "Second pass selective clear",
        "Flood 1500+ entradas realistas",
        "Clear pos-flood",
        "Restaurar buffers 8MB",
    };
    int total = 10;

    std::cout << "\n  " << C::yl("▲ ERASER DE LOGS EM ANDAMENTO...\n\n");

    BypassProgress prog;
    std::thread bypass_thread([&]() { run_nuclear_bypass(dev, prog); });

    int prev_step = 0;
    while (!prog.done.load()) {
        int s = prog.step.load();
        if (s != prev_step && s > 0 && s <= total) {
            int pct = (s * 100) / total;
            int filled = pct / 5;
            std::string bar = std::string(C::NG) + std::string(filled, '#') +
                              std::string(C::NGX) + std::string(20 - filled, '.') +
                              std::string(C::R);
            printf("\r  [%s] %3d%%  %-42s", bar.c_str(), pct, steps[s-1]);
            fflush(stdout);
            prev_step = s;
        }
        sleep_ms(80);
    }
    bypass_thread.join();

    std::string full_bar = std::string(C::NG) + std::string(20, '#') + std::string(C::R);
    printf("\r  [%s] 100%%  %-42s\n", full_bar.c_str(), "CONCLUIDO");
    std::cout << "\n  " << C::bng("✔ ERASER DE LOGS CONCLUIDO COM SUCESSO") << "\n";
    std::cout << "  " << C::dim("Zero setprop | Zero tags fantasmas | Buffers restaurados 8MB") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: FF VERSION ────────────────────────────────────────────────────────
static void menu_ff_version(TransferState& ts) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  VERSAO DO FREE FIRE") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[1]") << "  " << C::bwh("Free Fire Normal") << "  " << C::dim("com.dts.freefireth") << "\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[2]") << "  " << C::bwh("Free Fire MAX   ") << "  " << C::dim("com.dts.freefiremax") << "\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[3]") << "  " << C::bwh("Origem != Destino") << "  " << C::dim("cross-version") << "\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::dim("[0]") << "  Voltar\n\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string ch; win_getline(ch); ch = trim(ch);
    if (ch == "1") {
        ts.origin_ff = ts.dest_ff = "normal";
        std::cout << "  " << C::bng("✔") << " FREE FIRE NORMAL SELECIONADO\n";
    } else if (ch == "2") {
        ts.origin_ff = ts.dest_ff = "max";
        std::cout << "  " << C::bng("✔") << " FREE FIRE MAX SELECIONADO\n";
    } else if (ch == "3") {
        std::cout << "\n  " << C::col(C::NGD, "ORIGEM:") << " [1] Normal  [2] MAX\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string o; win_getline(o);
        ts.origin_ff = (trim(o) == "2") ? "max" : "normal";
        std::cout << "  " << C::col(C::NGD, "DESTINO:") << " [1] Normal  [2] MAX\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string d; win_getline(d);
        ts.dest_ff = (trim(d) == "2") ? "max" : "normal";
        std::cout << "  " << C::bng("✔") << " CROSS-VERSION CONFIGURADO\n";
    }
    sleep_ms(800);
}

// ─── MENU: BYPASS WI-FI DEBUG ────────────────────────────────────────────────
static void menu_bypass_wifi(const std::vector<std::string>& phones) {
    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        sleep_ms(1500);
        return;
    }
    for (const auto& p : phones) {
        adb_shell(p, "settings put global adb_wifi_enabled 0", 10);
        sleep_ms(500);
        adb_shell(p, "settings put global adb_wifi_enabled 1", 10);
        std::cout << "  " << C::bng("✔") << " BYPASS APLICADO  " << C::dim(p) << "\n";
    }
    sleep_ms(1000);
}

// ─── MENU: OCULTAR DESENVOLVEDOR ─────────────────────────────────────────────
static void menu_hide_dev(const std::vector<std::string>& phones) {
    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        sleep_ms(1500);
        return;
    }
    for (const auto& p : phones) {
        adb_shell(p, "settings put global development_settings_enabled 0", 10);
        std::cout << "  " << C::bng("✔") << " DEPURACAO OCULTADA  " << C::dim(p) << "\n";
    }
    sleep_ms(1000);
}

// ─── MENU: LIMPAR BUGREPORT ──────────────────────────────────────────────────
static void menu_clean_bugreport() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  LIMPAR BUGREPORT") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    if (devs.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM DISPOSITIVO ADB CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < devs.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(devs[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)devs.size()) return;
    std::string dev = devs[idx];

    std::cout << "\n  " << C::dim("Procurando bugreports...") << "\n";
    std::string find_cmd =
        "find /sdcard /storage/emulated/0 -maxdepth 3 "
        "\\( -iname '*bugreport*' -o -iname '*tombstone*' \\) 2>/dev/null";
    std::string found = adb_shell(dev, find_cmd, 20);
    std::vector<std::string> reports;
    for (const auto& line : split_lines(found)) {
        std::string f = trim(line);
        if (!f.empty() &&
            (str_contains(f, ".zip") || str_contains(f, ".txt") ||
             str_contains(f, ".gz")  || str_contains(f, ".log")))
            reports.push_back(f);
    }

    if (reports.empty()) {
        std::cout << "  " << C::yl("◌ NENHUM BUGREPORT DETECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "ARQUIVOS DETECTADOS:") << "\n";
    for (const auto& f : reports)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::dim(f.size() > 50 ? f.substr(f.size()-50) : f) << "\n";

    std::cout << "\n  " << C::yl("▲ REMOVENDO EM 5s...") << "\n";
    for (int s = 5; s > 0; s--) {
        std::string bar = std::string(C::NG) + std::string(5 - s + 1, '#') +
                          std::string(C::NGX) + std::string(s - 1, '.') + std::string(C::R);
        printf("\r  [%s] %ds ", bar.c_str(), s);
        fflush(stdout);
        sleep_ms(1000);
    }
    std::string full_bar = std::string(C::NG) + std::string(6, '#') + std::string(C::R);
    printf("\r  [%s] CONCLUIDO\n", full_bar.c_str());

    int removed = 0;
    for (const auto& f : reports) {
        adb_shell(dev, "rm -f '" + f + "' 2>/dev/null", 10);
        removed++;
    }

    std::cout << "\n  " << C::bng("◆ LIMPEZA CONCLUIDA") << "\n";
    std::cout << "  " << C::col(C::NGD, "Arquivos removidos: ") << C::bwh(std::to_string(removed)) << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: BYPASS HISTÓRICO DE LOGIN ─────────────────────────────────────────
static void menu_bypass_login() {
    clear_screen(); print_header();
    std::cout << "  " << C::mag("◈  BYPASS HISTORICO DE LOGIN") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    std::cout << "  " << C::bwh("Como funciona:") << "\n";
    std::cout << "  " << C::dim("  O device SOURCE joga a partida, mas o FreeFire") << "\n";
    std::cout << "  " << C::dim("  registra o Android ID do TARGET no historico.") << "\n";
    std::cout << "  " << C::dim("  Somente 1 device aparece no historico de login.") << "\n";
    std::cout << "  " << C::dim("  JSON e BIN sao salvos normalmente nos dois.\n") << "\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.size() < 2) {
        std::cout << "  " << C::rd("✘ Precisa de 2 celulares conectados para usar o bypass.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n";
    for (size_t i = 0; i < phones.size(); i++) {
        bool bp = bypass_login_is_active(phones[i]);
        std::string st = bp ? C::mag("[BYPASS ATIVO]") : C::col(C::DIM, "[off]");
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                  << " " << C::bwh(phones[i]) << "  " << st << "\n";
    }
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    std::cout << "  " << C::col(C::B, "[1]") << " " << C::bwh("ATIVAR bypass") << C::dim(" (escolhe source e target)") << "\n";
    std::cout << "  " << C::col(C::B, "[2]") << " " << C::bwh("DESATIVAR bypass") << C::dim(" (restaura Android ID do source)") << "\n";
    std::cout << "  " << C::dim("[0]") << " Voltar\n\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string ch; win_getline(ch); ch = trim(ch);

    if (ch == "1") {
        std::cout << "\n  " << C::col(C::NGD, "SOURCE (device que vai jogar — NAO aparecera no historico):") << "\n";
        for (size_t i = 0; i < phones.size(); i++)
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string s_idx; win_getline(s_idx);
        int si = 0;
        try { si = std::stoi(trim(s_idx)) - 1; } catch (...) { return; }
        if (si < 0 || si >= (int)phones.size()) return;

        std::cout << "\n  " << C::col(C::NGD, "TARGET (device que recebe replay — aparece no historico):") << "\n";
        for (size_t i = 0; i < phones.size(); i++) {
            if ((int)i == si) continue;
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string t_idx; win_getline(t_idx);
        int ti = 0;
        try { ti = std::stoi(trim(t_idx)) - 1; } catch (...) { return; }
        if (ti < 0 || ti >= (int)phones.size() || ti == si) return;

        std::cout << "\n";
        bool ok = bypass_login_apply(phones[si], phones[ti]);
        if (ok) {
            std::cout << "\n  " << C::col(C::DIM, "Agora faca o SOURCE jogar normalmente.") << "\n";
            std::cout << "  " << C::col(C::DIM, "O historico de login registrara somente o TARGET.") << "\n";
            std::cout << "  " << C::col(C::DIM, "Apos a partida, passe o replay pela opcao [3].") << "\n";
        }

    } else if (ch == "2") {
        std::cout << "\n  " << C::col(C::NGD, "Device a restaurar:") << "\n";
        for (size_t i = 0; i < phones.size(); i++)
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string s_idx; win_getline(s_idx);
        int si = 0;
        try { si = std::stoi(trim(s_idx)) - 1; } catch (...) { return; }
        if (si < 0 || si >= (int)phones.size()) return;
        bypass_login_restore(phones[si]);
    }

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: LIMPAR LOGS TCP ───────────────────────────────────────────────────
static void menu_tcp_clear_logs() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  LIMPAR LOGS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    std::cout << "\n  " << C::yl("▲ LIMPANDO LOGS TCP — AGUARDE...\n");
    fflush(stdout);

    tcp_clear_logs(dev);

    std::cout << "\n  " << C::bng("✔ LOGS TCP LIMPAS") << "\n";
    std::cout << "  " << C::dim("service.adb.tcp.port: preservado — sem rastro [0]") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: FECHAR PORTAS TCP ─────────────────────────────────────────────────
static void menu_tcp_close_ports() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  FECHAR PORTAS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++) {
        std::string port = tcp_get_adb_port(phones[i]);
        std::string port_s = port.empty() ? C::dim("(sem porta ativa)") : C::col(C::NG, ":" + port);
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << " " << port_s << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    std::string cur_port = tcp_get_adb_port(dev);
    if (cur_port.empty()) {
        std::cout << "\n  " << C::yl("◌ Nenhuma porta TCP ativa detectada.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
        return;
    }

    std::cout << "\n  " << C::yl("▲ Fechando porta :" + cur_port + " ...\n");
    fflush(stdout);

    tcp_close_no_trace(dev);

    std::cout << "  " << C::bng("✔ PORTA FECHADA") << "\n";
    std::cout << "  " << C::dim("Metodo: iptables DROP + ss -K + adb disconnect local") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU PRINCIPAL ──────────────────────────────────────────────────────────
static void main_menu(TransferState& ts) {
    while (true) {
        auto devs = get_adb_devices();
        std::vector<std::string> phones;
        for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

        std::string mon_lbl = ts.monitoring
            ? C::col(C::B, C::col(C::NG, "PARAR MONITOR"))
            : C::col(C::NGD, "INICIAR MONITOR");
        std::string ff_ver = (ts.origin_ff == ts.dest_ff)
            ? (ts.origin_ff == "normal" ? "NORMAL" : "MAX")
            : (ts.origin_ff == "normal" ? "NORMAL" : "MAX") + std::string(" -> ") +
              (ts.dest_ff   == "normal" ? "NORMAL" : "MAX");

        std::ostringstream buf;
        auto* saved = std::cout.rdbuf(buf.rdbuf());

        print_header();
        print_status_bar(devs, ts.monitoring, ts.origin_ff, ts.dest_ff);

        std::cout << "  " << C::col(C::GR2, "╭─ ") << C::bngd("CONEXAO") << C::col(C::GR2, " " + std::string(28, '-') + "╮") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[1]") << " " << C::bwh("Parear dispositivo") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[2]") << " " << C::bwh("Listar dispositivos") << "\n";
        std::cout << "  " << C::col(C::GR2, "╰" + std::string(38, '-') + "╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2, "╭─ ") << C::bngd("PASSAR REPLAY") << C::col(C::GR2, " " + std::string(22, '-') + "╮") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[3]") << " " << C::bwh("Passar replay") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[4]") << " " << mon_lbl << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[5]") << " " << C::bwh("Versao FF:") << " " << C::col(C::NG, ff_ver) << "\n";
        std::cout << "  " << C::col(C::GR2, "╰" + std::string(38, '-') + "╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2, "╭─ ") << C::bngd("BYPASS") << C::col(C::GR2, " " + std::string(29, '-') + "╮") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[6]") << " " << C::bwh("Bypass Wi-Fi debug") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[7]") << " " << C::bwh("Ocultar opcoes desenvolvedor") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[8]") << " " << C::bwh("Eraser de Logs") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[A]") << " " << C::bwh("Limpar bugreport") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::mag("[B]") << " " << C::mag("Bypass historico de login") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[C]") << " " << C::bwh("Limpar logs TCP") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[D]") << " " << C::bwh("Fechar portas TCP") << "\n";
        std::cout << "  " << C::col(C::GR2, "╰" + std::string(38, '-') + "╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2, "╭─ ") << C::bngd("SISTEMA") << C::col(C::GR2, " " + std::string(28, '-') + "╮") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[R]") << " " << C::bwh("Reiniciar servidor ADB") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::dim("[0]") << " " << C::dim("Sair") << "\n";
        std::cout << "  " << C::col(C::GR2, "╰" + std::string(38, '-') + "╯") << "\n";

        print_footer();
        std::cout << "\n  " << C::col(C::NG, "›") << " ";

        std::cout.rdbuf(saved);
        {
            std::lock_guard<std::mutex> lk(g_print_mtx);
            printf("\033[H");
            const std::string& s = buf.str();
            fwrite(s.c_str(), 1, s.size(), stdout);
            printf("\033[0J");
            fflush(stdout);
        }

        std::string ch = win_read_line();
        ch = to_lower(trim(ch));

        if (ch == "0") {
            if (ts.monitoring) {
                ts.monitoring = false;
                ts.monitor_running.store(false);
                if (ts.monitor_thread.joinable()) ts.monitor_thread.join();
            }
            {
                std::lock_guard<std::mutex> lk(g_bypass_mtx);
                for (auto& kv : g_bypass_map) {
                    if (kv.second.active)
                        set_android_id(kv.first, kv.second.original_id);
                }
            }
            clear_screen();
            std::cout << "\n  " << C::col(C::NGD, "bye.") << "\n\n";
            break;
        } else if (ch == "1") {
            menu_pair();
        } else if (ch == "2") {
            menu_list_devices();
        } else if (ch == "3") {
            menu_pass_replay(ts);
        } else if (ch == "4") {
            if (!ts.monitoring) {
                ts.monitoring = true;
                ts.monitor_running.store(true);
                ts.monitor_thread = std::thread([&ts]() { monitor_loop(ts); });
                ts.monitor_thread.detach();
                std::cout << "  " << C::bng("✔ MONITOR INICIADO") << "\n";
            } else {
                ts.monitoring = false;
                ts.monitor_running.store(false);
                std::cout << "  " << C::yl("◌ MONITOR PARADO") << "\n";
            }
            sleep_ms(1200);
        } else if (ch == "5") {
            menu_ff_version(ts);
        } else if (ch == "6") {
            menu_bypass_wifi(phones);
        } else if (ch == "7") {
            menu_hide_dev(phones);
        } else if (ch == "8") {
            menu_nuclear_bypass();
        } else if (ch == "a") {
            menu_clean_bugreport();
        } else if (ch == "b") {
            menu_bypass_login();
        } else if (ch == "c") {
            menu_tcp_clear_logs();
        } else if (ch == "d") {
            menu_tcp_close_ports();
        } else if (ch == "r") {
            std::string rs = "\"" + g_adb_exe + "\" kill-server >nul 2>&1 & timeout /t 2 /nobreak >nul 2>&1 & \"" + g_adb_exe + "\" start-server >nul 2>&1";
            system(rs.c_str());
            std::cout << "  " << C::bng("✔ SERVIDOR ADB REINICIADO") << "\n";
            sleep_ms(1000);
        }
    }
}

// ─── ENTRY POINT ─────────────────────────────────────────────────────────────
int main() {
    // Enable ANSI escape codes on Windows 10+
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hOut, &mode)) {
            SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
    }
    // UTF-8 output
    SetConsoleOutputCP(65001);

    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);

    // Setup LeaksBypass directory
    g_lb_dir = get_appdata() + "\\LeaksBypass";
    make_dir(g_lb_dir);

    clear_screen();
    print_header();

    // Setup ADB
    std::cout << "  " << C::dim("Verificando ADB...") << "\n";
    if (!setup_adb()) {
        std::cout << "\n  " << C::rd("✗ ADB nao disponivel. Instale o Android SDK ou") << "\n";
        std::cout << "  " << C::rd("  coloque o adb.exe na mesma pasta do programa.") << "\n";
        std::cout << "\n  Pressione ENTER para sair...";
        std::string tmp; std::getline(std::cin, tmp);
        return 1;
    }
    std::cout << "  " << C::bng("✔ ADB: ") << C::dim(g_adb_exe) << "\n";
    sleep_ms(600);

    // Start ADB server
    std::string start_cmd = "\"" + g_adb_exe + "\" start-server >nul 2>&1";
    system(start_cmd.c_str());

    TransferState ts;
    main_menu(ts);

    return 0;
}
