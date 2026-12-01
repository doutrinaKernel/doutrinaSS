/*
 * LEAKS BYPASS v5.0.0 — Windows Win32 Edition  (PC → Android)
 * Passador de Replay Anti-Forense para Free Fire
 *
 * Fluxo: PC (emulador ou pasta local) ──► 1 celular Android via ADB Wi-Fi
 *
 * Compile:
 *   i686-w64-mingw32-g++ -O2 -std=c++17 -o LeaksBypass.exe leaks_win32.cpp
 *   -lws2_32 -lwininet -mwindows -mconsole -static-libgcc -static-libstdc++ -static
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

// ─── ANSI COLORS ────────────────────────────────────────────────────────────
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
    static const char* CYN = "\033[38;2;100;220;255m";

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
    inline std::string cyn(const std::string& s)  { return col(B, col(CYN, s)); }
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
    const char* hd = getenv("HOMEDRIVE");
    const char* hp = getenv("HOMEPATH");
    if (hd && hp) return std::string(hd) + std::string(hp);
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
static std::string get_programdata() {
    const char* a = getenv("PROGRAMDATA");
    if (a && *a) return std::string(a);
    return "C:\\ProgramData";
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
static bool dir_exists(const std::string& path) {
    struct _stat st;
    if (_stat(path.c_str(), &st) != 0) return false;
    return (st.st_mode & _S_IFDIR) != 0;
}

// ─── GLOBAL STATE ────────────────────────────────────────────────────────────
static std::string g_adb_exe  = "adb";
static std::string g_lb_dir;

// Source mode: "folder" = pasta local no PC, "emulator" = emulador via ADB
static std::string g_source_mode   = "folder";
static std::string g_source_folder = "";   // pasta local configurada pelo usuario
static std::string g_ff_ver        = "normal";

// ─── ADB BOOTSTRAPPER ───────────────────────────────────────────────────────
static bool download_adb() {
    std::string lb_pt  = g_lb_dir + "\\platform-tools";
    std::string lb_zip = g_lb_dir + "\\pt_win.zip";
    make_dir(g_lb_dir);

    std::cout << "  " << C::dim("Baixando ADB do Google (platform-tools)...") << "\n";
    std::cout << "  " << C::dim("Aguarde 1-2 minutos na primeira execucao.") << "\n";
    fflush(stdout);

    std::string ps_cmd =
        "powershell -NoProfile -ExecutionPolicy Bypass -Command "
        "\"Invoke-WebRequest -Uri 'https://dl.google.com/android/repository/"
        "platform-tools-latest-windows.zip' -OutFile '" + lb_zip + "'\" >nul 2>&1";
    if (system(ps_cmd.c_str()) != 0 || !file_exists(lb_zip)) {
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
        "\"Expand-Archive -Path '" + lb_zip + "' -DestinationPath '" +
        g_lb_dir + "' -Force\" >nul 2>&1";
    system(unzip_cmd.c_str());
    _unlink(lb_zip.c_str());

    std::string adb_path = lb_pt + "\\adb.exe";
    if (file_exists(adb_path)) {
        g_adb_exe = adb_path;
        std::cout << "  " << C::bng("✔ ADB em: ") << C::dim(adb_path) << "\n";
        return true;
    }
    std::cout << "  " << C::rd("✗ Extracao falhou.") << "\n";
    return false;
}

static bool setup_adb() {
    if (system("adb version >nul 2>&1") == 0) { g_adb_exe = "adb"; return true; }

    char exe_buf[MAX_PATH] = {};
    GetModuleFileNameA(NULL, exe_buf, MAX_PATH);
    std::string exe_path(exe_buf);
    size_t sl = exe_path.find_last_of("\\/");
    if (sl != std::string::npos) {
        std::string c1 = exe_path.substr(0, sl+1) + "adb.exe";
        if (file_exists(c1)) { g_adb_exe = c1; return true; }
        std::string c2 = exe_path.substr(0, sl+1) + "platform-tools\\adb.exe";
        if (file_exists(c2)) { g_adb_exe = c2; return true; }
    }
    std::string lb_adb = g_lb_dir + "\\platform-tools\\adb.exe";
    if (file_exists(lb_adb)) { g_adb_exe = lb_adb; return true; }
    std::string sdk_adb = get_localappdata() + "\\Android\\Sdk\\platform-tools\\adb.exe";
    if (file_exists(sdk_adb)) { g_adb_exe = sdk_adb; return true; }
    const char* common[] = {
        "C:\\Program Files\\Android\\android-sdk\\platform-tools\\adb.exe",
        "C:\\Program Files (x86)\\Android\\android-sdk\\platform-tools\\adb.exe",
        "C:\\Android\\platform-tools\\adb.exe",
        nullptr
    };
    for (int i = 0; common[i]; i++)
        if (file_exists(common[i])) { g_adb_exe = common[i]; return true; }

    std::cout << "\n  " << C::yl("ADB nao encontrado. Baixar automaticamente? [S/N] ");
    std::string resp; std::getline(std::cin, resp);
    if (to_lower(trim(resp)) == "s" || to_lower(trim(resp)) == "sim")
        return download_adb();
    return false;
}

// ─── SHELL / ADB ────────────────────────────────────────────────────────────
static std::string exec_cmd(const std::string& cmd, int /*timeout*/ = 30) {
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
    for (char c : cmd) {
        if (c == '"')       out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '$')  out += "\\$";
        else if (c == '`')  out += "\\`";
        else                out += c;
    }
    return out;
}
// HISTFILE=/dev/null rodou no shell do Android, nao no Windows
static std::string adb_shell(const std::string& dev, const std::string& cmd, int timeout = 20) {
    (void)timeout;
    std::string full = "\"" + g_adb_exe + "\" -s " + dev +
                       " shell \"HISTFILE=/dev/null; " +
                       escape_shell_dq(cmd) + "\" 2>nul";
    return exec_cmd(full);
}
static void ultra_batch(const std::string& dev, const std::vector<std::string>& cmds) {
    for (const auto& c : cmds) adb_shell(dev, c, 15);
}

// ─── STDOUT MUTEX ────────────────────────────────────────────────────────────
static std::mutex g_print_mtx;

// ─── DISPLAY ────────────────────────────────────────────────────────────────
static void clear_screen() { printf("\033[H\033[2J\033[3J"); fflush(stdout); }

static void print_header() {
    std::cout << "\n";
    std::cout << "  " << C::bng("██╗     ███████╗ █████╗ ██╗  ██╗███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD,"██║     ██╔════╝██╔══██╗██║ ██╔╝██╔════╝")) << "\n";
    std::cout << "  " << C::bng("██║     █████╗  ███████║█████╔╝ ███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD,"██║     ██╔══╝  ██╔══██║██╔═██╗ ╚════██║")) << "\n";
    std::cout << "  " << C::bng("███████╗███████╗██║  ██║██║  ██╗███████║") << "\n";
    std::cout << "  " << C::col(C::NGX,"╚══════╝╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝") << "\n";
    std::cout << "  " << C::bng("██████╗ ██╗   ██╗██████╗  █████╗ ███████╗███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD,"██╔══██╗╚██╗ ██╔╝██╔══██╗██╔══██╗██╔════╝██╔════╝")) << "\n";
    std::cout << "  " << C::bng("██████╔╝ ╚████╔╝ ██████╔╝███████║███████╗███████╗") << "\n";
    std::cout << "  " << C::col(C::B, C::col(C::NGD,"██╔══██╗  ╚██╔╝  ██╔═══╝ ██╔══██║╚════██║╚════██║")) << "\n";
    std::cout << "  " << C::bng("██████╔╝   ██║   ██║     ██║  ██║███████║███████║") << "\n";
    std::cout << "  " << C::col(C::NGX,"╚═════╝    ╚═╝   ╚═╝     ╚═╝  ╚═╝╚══════╝╚══════╝") << "\n\n";
}
static void print_footer() {
    std::cout << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(44,'-')) << "\n";
    std::cout << "  " << C::dim("by ") << C::bng("doutrinaking")
              << C::col(C::NGX," · ") << C::bng("nathan")
              << C::col(C::NGX," · ") << C::bng("chapolin")
              << C::col(C::NGX,"  ") << C::dim("v5.0.0  WIN32  PC→ANDROID") << "\n";
    std::cout << "  " << C::col(C::NGD,"discord.gg/leaksclient") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(44,'-')) << "\n";
}

// ─── ADB DEVICES ────────────────────────────────────────────────────────────
static std::vector<std::string> get_adb_devices() {
    std::string out = exec_cmd("\"" + g_adb_exe + "\" devices 2>nul", 10);
    std::vector<std::string> devs;
    for (const auto& line : split_lines(out)) {
        if (str_contains(line, "List of")) continue;
        std::istringstream ss(line);
        std::string id, state;
        ss >> id >> state;
        if (state == "device" && !id.empty()) devs.push_back(id);
    }
    return devs;
}
static bool is_emulator(const std::string& id) {
    return str_contains(id, "emulator") ||
           str_contains(id, "127.0.0.1") ||
           str_contains(id, "localhost");
}
// Returns only real phones (non-emulator)
static std::vector<std::string> get_phones() {
    std::vector<std::string> phones;
    for (const auto& d : get_adb_devices())
        if (!is_emulator(d)) phones.push_back(d);
    return phones;
}
// Returns only emulators (ADB source mode)
static std::vector<std::string> get_emulators() {
    std::vector<std::string> emus;
    for (const auto& d : get_adb_devices())
        if (is_emulator(d)) emus.push_back(d);
    return emus;
}

// ─── FREE FIRE PATHS ────────────────────────────────────────────────────────
static std::string ff_package(const std::string& ver) {
    return (ver == "max") ? "com.dts.freefiremax" : "com.dts.freefireth";
}
static std::string replay_base_path(const std::string& ver) {
    return "/sdcard/Android/data/" + ff_package(ver) + "/files/MReplays";
}

// ─── LOCAL FILE SCANNER ──────────────────────────────────────────────────────
struct LocalReplay {
    std::string bin_path;
    std::string json_path;
    std::string name;      // filename without extension
    std::string bin_name;  // filename with .bin
};

static std::vector<LocalReplay> scan_local_replays(const std::string& folder) {
    std::vector<LocalReplay> results;
    if (folder.empty() || !dir_exists(folder)) return results;

    WIN32_FIND_DATAA ffd;
    std::string pattern = folder + "\\*.bin";
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &ffd);
    if (hFind == INVALID_HANDLE_VALUE) return results;
    do {
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string fname(ffd.cFileName);
        if (fname.size() < 5) continue;
        std::string base = fname.substr(0, fname.size() - 4);
        std::string bin_full  = folder + "\\" + fname;
        std::string json_full = folder + "\\" + base + ".json";
        if (!file_exists(json_full)) continue; // skip if no json
        LocalReplay lr;
        lr.bin_path  = bin_full;
        lr.json_path = json_full;
        lr.name      = base;
        lr.bin_name  = fname;
        results.push_back(lr);
    } while (FindNextFileA(hFind, &ffd));
    FindClose(hFind);

    // Sort by modification time (newest first)
    std::sort(results.begin(), results.end(),
        [](const LocalReplay& a, const LocalReplay& b) {
            struct _stat sa, sb;
            _stat(a.bin_path.c_str(), &sa);
            _stat(b.bin_path.c_str(), &sb);
            return sa.st_mtime > sb.st_mtime;
        });
    return results;
}

// Common emulator MReplays paths
static std::vector<std::string> guess_emulator_paths() {
    std::vector<std::string> paths;
    // BlueStacks 5
    std::string bs5 = get_programdata() + "\\BlueStacks_nxt\\Engine\\UserData\\SharedFolder";
    if (!dir_exists(bs5)) bs5 = "C:\\ProgramData\\BlueStacks_nxt\\Engine\\UserData\\SharedFolder";
    if (dir_exists(bs5)) paths.push_back(bs5);
    // LDPlayer 9
    std::string ld9 = get_localappdata() + "\\LDPlayer\\LDPlayer9\\vms\\config\\leidian0\\sdcard\\Android\\data\\com.dts.freefireth\\files\\MReplays";
    if (dir_exists(ld9)) paths.push_back(ld9);
    // LDPlayer 4
    std::string ld4 = "C:\\LDPlayer\\LDPlayer4.0\\vms\\config\\leidian0\\sdcard\\Android\\data\\com.dts.freefireth\\files\\MReplays";
    if (dir_exists(ld4)) paths.push_back(ld4);
    // NoxPlayer
    std::string nox = get_home() + "\\Nox_share\\Image\\sdcard\\Android\\data\\com.dts.freefireth\\files\\MReplays";
    if (dir_exists(nox)) paths.push_back(nox);
    return paths;
}


// ─── LOGCAT BYPASS PIPELINE ─────────────────────────────────────────────────
static void ultra_buffer_shrink_evict(const std::string& dev) {
    ultra_batch(dev, {
        "logcat -G 64K 2>/dev/null",
        "logcat -b main -G 64K 2>/dev/null",
        "logcat -b system -G 64K 2>/dev/null",
        "logcat -b events -G 64K 2>/dev/null",
        "logcat -b crash -G 64K 2>/dev/null",
        "logcat -b kernel -G 64K 2>/dev/null",
        "logcat -b radio -G 64K 2>/dev/null",
        "logcat -P '~2000' 2>/dev/null",
    });
}
static void ultra_clear_selective(const std::string& dev) {
    ultra_batch(dev, {
        "logcat -b events -c 2>/dev/null",
        "logcat -b security -c 2>/dev/null",
        "logcat -b kernel -c 2>/dev/null",
        "logcat -b stats -c 2>/dev/null",
        "logcat -b radio -c 2>/dev/null",
        "logcat -b crash -c 2>/dev/null",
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
        "logcat -b main -G 8M 2>/dev/null",
        "logcat -b system -G 8M 2>/dev/null",
        "logcat -b events -G 8M 2>/dev/null",
        "logcat -b crash -G 8M 2>/dev/null",
        "logcat -b kernel -G 8M 2>/dev/null",
        "logcat -b radio -G 8M 2>/dev/null",
        "logcat -P '' 2>/dev/null",
    });
}

struct BypassProgress { std::atomic<int> step{0}; std::atomic<bool> done{false}; };

static void run_nuclear_bypass(const std::string& dev, BypassProgress& prog) {
    prog.step = 1;  ultra_buffer_shrink_evict(dev);
    prog.step = 2;  ultra_clear_selective(dev);
    prog.step = 3;  ultra_wipe_dmesg(dev);
    prog.step = 4;  ultra_wipe_adb_props(dev);
    prog.step = 5;  ultra_wipe_dumpsys(dev);
    prog.step = 6;  ultra_samsung_bypass(dev);
    prog.step = 7;  ultra_clear_selective(dev);
    prog.step = 8;  ultra_flood(dev);
    prog.step = 9;  ultra_clear_selective(dev);
    prog.step = 10; ultra_buffer_restore(dev);
    prog.done = true;
}

// ─── TCP HELPERS ─────────────────────────────────────────────────────────────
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
        "done 2>/dev/null";
    adb_shell(dev, flood, 90);
    for (const char* buf : {"events","security","stats"})
        adb_shell(dev, std::string("logcat -b ") + buf + " -c 2>/dev/null", 8);
}
static void tcp_close_no_trace(const std::string& dev) {
    std::string cur_port = tcp_get_adb_port(dev);
    if (!cur_port.empty()) {
        adb_shell(dev, "iptables  -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
        adb_shell(dev, "ip6tables -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
        adb_shell(dev, "ss -K dport = :" + cur_port + " 2>/dev/null", 5);
    }
    std::string disc = "\"" + g_adb_exe + "\" disconnect " + dev + " >nul 2>&1";
    system(disc.c_str());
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
                                     const std::string& key, bool value) {
    std::string k = "\"" + key + "\":";
    size_t p = json.find(k);
    if (p == std::string::npos) return json;
    p += k.size();
    while (p < json.size() && json[p] == ' ') p++;
    size_t e = json.find_first_of(",}", p);
    if (e == std::string::npos) return json;
    return json.substr(0, p) + (value ? "true" : "false") + json.substr(e);
}

// ─── PUSH FILE TO DEVICE ─────────────────────────────────────────────────────
static bool push_file(const std::string& dev,
                      const std::string& local_path,
                      const std::string& remote_path) {
    // Method 1: direct push
    {
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " push \"" + local_path + "\" \"" + remote_path + "\" >nul 2>&1";
        system(cmd.c_str());
        std::string chk = adb_shell(dev, "ls '" + remote_path + "' 2>/dev/null", 10);
        if (!chk.empty() && !str_contains(chk, "No such file")) return true;
    }
    // Method 2: push to /sdcard/Download then cp
    {
        size_t sl = local_path.find_last_of("\\/");
        std::string fname = (sl != std::string::npos) ? local_path.substr(sl+1) : local_path;
        std::string tmp_remote = "/sdcard/Download/phzn_tmp_" + fname;
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " push \"" + local_path + "\" \"" + tmp_remote + "\" >nul 2>&1";
        system(cmd.c_str());
        adb_shell(dev, "cp '" + tmp_remote + "' '" + remote_path + "' 2>/dev/null", 20);
        adb_shell(dev, "rm -f '" + tmp_remote + "' 2>/dev/null", 5);
        std::string chk = adb_shell(dev, "ls '" + remote_path + "' 2>/dev/null", 10);
        if (!chk.empty() && !str_contains(chk, "No such file")) return true;
    }
    return false;
}

// ─── PULL FILE FROM EMULATOR ─────────────────────────────────────────────────
static bool pull_file(const std::string& dev,
                      const std::string& remote,
                      const std::string& local) {
    _unlink(local.c_str());
    // exec-out cat
    {
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " exec-out \"cat '" + remote + "'\" 2>nul";
        FILE* fp = _popen(cmd.c_str(), "rb");
        if (fp) {
            std::vector<char> buf;
            char chunk[8192]; size_t n;
            while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0)
                buf.insert(buf.end(), chunk, chunk+n);
            _pclose(fp);
            if (!buf.empty() &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("Permission denied") == std::string::npos &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("No such file") == std::string::npos) {
                std::ofstream out(local, std::ios::binary|std::ios::trunc);
                if (out) { out.write(buf.data(), buf.size()); return true; }
            }
        }
    }
    _unlink(local.c_str());
    // adb pull
    {
        std::string cmd = "\"" + g_adb_exe + "\" -s " + dev +
                          " pull \"" + remote + "\" \"" + local + "\" >nul 2>&1";
        system(cmd.c_str());
        struct _stat st;
        if (_stat(local.c_str(), &st) == 0 && st.st_size > 0) return true;
    }
    return false;
}

// ─── CORE: PROCESS TRANSFER (PC → Android) ──────────────────────────────────
static std::mutex transfer_lock;

struct TransferJob {
    // If from_local: read bin and json from these local PC paths
    bool          from_local = true;
    std::string   local_bin;
    std::string   local_json;
    // If from_emulator: pull from this ADB emulator device
    std::string   emu_device;
    std::string   emu_bin_path;
    std::string   emu_json_path;
    std::string   bin_name;      // original filename.bin
    // Destination: real Android phone
    std::string   phone_device;
    std::string   dest_ff_ver;
};

static void process_transfer(const TransferJob& job) {
    std::lock_guard<std::mutex> lk(transfer_lock);

    std::string d_path  = replay_base_path(job.dest_ff_ver);
    std::string pkg     = ff_package(job.dest_ff_ver);

    std::cout << "\n  " << C::col(C::NG, "◆") << " PROCESSANDO: "
              << C::bwh(job.bin_name.size() > 28 ? job.bin_name.substr(0,28) : job.bin_name)
              << "\n";

    // Prepare temp dir
    std::string tmpdir = g_lb_dir + "\\tmp";
    make_dir(tmpdir);
    auto ts_id = std::chrono::system_clock::now().time_since_epoch().count();
    std::string ts_str = std::to_string(ts_id);
    std::string work_bin  = tmpdir + "\\lk_" + ts_str + ".bin";
    std::string work_json = tmpdir + "\\lk_" + ts_str + ".json";
    std::string work_out  = tmpdir + "\\lk_" + ts_str + "_out.json";

    auto cleanup = [&]() {
        _unlink(work_bin.c_str());
        _unlink(work_json.c_str());
        _unlink(work_out.c_str());
    };

    // ── Acquire .bin ──
    if (job.from_local) {
        // Copy from local folder to work dir
        std::ifstream src(job.local_bin, std::ios::binary);
        std::ofstream dst(work_bin, std::ios::binary);
        if (!src || !dst) {
            std::cout << "  " << C::rd("✗ Nao foi possivel abrir o .bin local.") << "\n";
            cleanup(); return;
        }
        dst << src.rdbuf();
        src.close(); dst.close();
    } else {
        std::cout << "  " << C::dim("Lendo .bin do emulador...") << "\n";
        if (!pull_file(job.emu_device, job.emu_bin_path, work_bin)) {
            std::cout << "  " << C::rd("✗ Falha ao ler .bin do emulador.") << "\n";
            cleanup(); return;
        }
    }
    struct _stat stb;
    if (_stat(work_bin.c_str(), &stb) != 0 || stb.st_size == 0) {
        std::cout << "  " << C::rd("✗ .bin vazio.") << "\n";
        cleanup(); return;
    }

    // ── Acquire .json ──
    if (job.from_local) {
        std::ifstream src(job.local_json, std::ios::binary);
        std::ofstream dst(work_json, std::ios::binary);
        if (!src || !dst) {
            std::cout << "  " << C::rd("✗ Nao foi possivel abrir o .json local.") << "\n";
            cleanup(); return;
        }
        dst << src.rdbuf();
        src.close(); dst.close();
    } else {
        std::cout << "  " << C::dim("Lendo .json do emulador...") << "\n";
        for (int attempt = 1; attempt <= 2; attempt++) {
            if (pull_file(job.emu_device, job.emu_json_path, work_json)) break;
            if (attempt < 2) { std::cout << "  " << C::dim("tentando novamente...") << "\n"; sleep_ms(2000); }
        }
        struct _stat stj;
        if (_stat(work_json.c_str(), &stj) != 0 || stj.st_size == 0) {
            std::cout << "  " << C::rd("✗ JSON corrompido ou partida nao finalizada.") << "\n";
            cleanup(); return;
        }
    }

    // ── Read and patch JSON ──
    std::string json_content;
    {
        std::ifstream f(work_json);
        if (!f) { std::cout << "  " << C::rd("✗ Falha ao abrir JSON.") << "\n"; cleanup(); return; }
        std::ostringstream ss; ss << f.rdbuf();
        json_content = ss.str();
        if (json_content.size() >= 3 &&
            (unsigned char)json_content[0] == 0xEF &&
            (unsigned char)json_content[1] == 0xBB &&
            (unsigned char)json_content[2] == 0xBF)
            json_content = json_content.substr(3);
        json_content.erase(std::remove(json_content.begin(), json_content.end(), '\0'), json_content.end());
    }
    if (json_content.empty() || json_content.find('{') == std::string::npos) {
        std::cout << "  " << C::rd("✗ JSON invalido.") << "\n";
        cleanup(); return;
    }

    // Build new filename with current timestamp
    char ts_buf[32];
    time_t now_t = time(nullptr);
    struct tm* lt = localtime(&now_t);
    strftime(ts_buf, sizeof(ts_buf), "%Y-%m-%d-%H-%M-%S", lt);
    std::string old_base = job.bin_name;
    if (old_base.size() > 4 && to_lower(old_base.substr(old_base.size()-4)) == ".bin")
        old_base = old_base.substr(0, old_base.size()-4);
    std::string suffix = (old_base.find('_') != std::string::npos)
        ? old_base.substr(old_base.find('_')+1) : old_base;
    std::string new_name     = std::string(ts_buf) + "_" + suffix + ".bin";
    std::string new_name_base = std::string(ts_buf) + "_" + suffix;
    std::string match_dt = new_name_base.substr(0, 19);

    json_content = update_json_field(json_content, "FileName",          new_name);
    json_content = update_json_field(json_content, "MatchDateTime",     match_dt);
    json_content = update_json_field(json_content, "MatchDateShowTime", match_dt);
    json_content = update_json_bool (json_content, "IsEmulatorPool",    false);
    json_content = update_json_bool (json_content, "is_saved",          false);
    json_content = update_json_bool (json_content, "IsSaved",           false);
    if (job.dest_ff_ver == "max")
        json_content = update_json_field(json_content, "Version", "2.126.1");
    else
        json_content = update_json_field(json_content, "Version", "1.126.1");

    {
        std::ofstream f(work_out);
        if (!f) { std::cout << "  " << C::rd("✗ Falha ao escrever JSON de saida.") << "\n"; cleanup(); return; }
        f << json_content;
    }

    // ── Push to phone ──
    std::cout << "  " << C::dim("Fechando o jogo no celular destino...") << "\n";
    adb_shell(job.phone_device, "am force-stop " + pkg, 15);
    sleep_ms(1500);

    std::string dest_bin  = d_path + "/" + new_name;
    std::string dest_json = d_path + "/" + new_name_base + ".json";

    adb_shell(job.phone_device, "mkdir -p '" + d_path + "' 2>/dev/null", 10);

    std::cout << "  " << C::dim("Enviando para o celular...") << "\n";
    bool ok_bin  = push_file(job.phone_device, work_bin,  dest_bin);
    bool ok_json = push_file(job.phone_device, work_out,  dest_json);

    if (ok_bin && ok_json) {
        adb_shell(job.phone_device, "chmod 644 '" + dest_bin + "' '" + dest_json + "' 2>/dev/null", 10);
        // touch to fix timestamps
        adb_shell(job.phone_device, "touch '" + dest_bin  + "' 2>/dev/null", 5);
        adb_shell(job.phone_device, "touch '" + dest_json + "' 2>/dev/null", 5);
        std::cout << "  " << C::bng("✔") << " " << C::bng("REPLAY INJETADO COM SUCESSO") << "\n";
    } else {
        // Fallback: deixar na pasta Download para o usuario mover
        std::string dl_bin  = "/sdcard/Download/" + new_name;
        std::string dl_json = "/sdcard/Download/" + new_name_base + ".json";
        push_file(job.phone_device, work_bin, dl_bin);
        push_file(job.phone_device, work_out, dl_json);
        std::cout << "  " << C::yl("⚠") << " " << C::col(C::B, C::col(C::YL, "BLOQUEIO DO ANDROID DETECTADO")) << "\n";
        std::cout << "  " << C::col(C::WH, "Arquivos enviados para a pasta Download.") << "\n";
        std::cout << "  " << C::col(C::WH, "Use o ZArchiver para mover para:") << "\n";
        std::cout << "  " << C::dim(d_path) << "\n\n";
    }

    // Open FF on phone
    sleep_ms(500);
    adb_shell(job.phone_device,
        "monkey -p " + pkg + " -c android.intent.category.LAUNCHER 1 2>/dev/null", 10);
    std::cout << "  " << C::col(C::NGD,"►") << " " << C::col(C::WH,"JOGO REINICIADO AUTOMATICAMENTE") << "\n";
    cleanup();
}

// ─── STATUS BAR ──────────────────────────────────────────────────────────────
static void print_status_bar(const std::vector<std::string>& phones, bool monitoring) {
    std::string phone_lbl = phones.empty()
        ? C::rd("✘ DESCONECTADO")
        : C::col(C::NG, "✔ " + std::to_string(phones.size()) + " celular(es)");

    std::string src_lbl;
    if (g_source_mode == "emulator") {
        auto emus = get_emulators();
        src_lbl = emus.empty()
            ? C::col(C::YL, "EMU: nenhum")
            : C::col(C::CYN, "EMU: " + emus[0]);
    } else {
        src_lbl = g_source_folder.empty()
            ? C::col(C::YL, "PASTA: nao configurada")
            : C::col(C::CYN, "PASTA: ..."+
                (g_source_folder.size()>24 ? g_source_folder.substr(g_source_folder.size()-24) : g_source_folder));
    }

    std::string mon_lbl = monitoring
        ? C::col(C::B, C::col(C::NG, "● ATIVO"))
        : C::col(C::DIM, C::col(C::RD, "○ PARADO"));

    std::string ff_lbl = C::col(C::GR2, g_ff_ver == "normal" ? "NORMAL" : "MAX");

    std::cout << "  " << C::col(C::GR2,"╭"+std::string(44,'-')+"╮") << "\n";
    std::cout << "  " << C::col(C::GR2,"│") << "  "
              << C::col(C::NGD,"PC ORIGEM")  << " " << src_lbl << "\n";
    std::cout << "  " << C::col(C::GR2,"│") << "  "
              << C::col(C::NGD,"CELULAR") << "  " << phone_lbl << "  "
              << C::col(C::NGD,"FF") << " " << ff_lbl << "\n";
    std::cout << "  " << C::col(C::GR2,"│") << "  "
              << C::col(C::NGD,"MONITOR")  << "  " << mon_lbl << "\n";
    std::cout << "  " << C::col(C::GR2,"╰"+std::string(44,'-')+"╯") << "\n\n";
}

// ─── INPUT ───────────────────────────────────────────────────────────────────
static std::string win_read_line() {
    std::string line;
    std::getline(std::cin, line);
    return trim(line);
}
static void win_getline(std::string& out) { out = win_read_line(); }

// ─── mDNS SCAN ───────────────────────────────────────────────────────────────
struct MdnsDevice {
    std::string name;
    std::string ip;
    std::string pair_port;
    std::string conn_port;
};

static std::vector<MdnsDevice> scan_mdns_win32() {
    std::vector<MdnsDevice> result;
    std::map<std::string, MdnsDevice> by_key;

    std::string out = exec_cmd("\"" + g_adb_exe + "\" mdns services 2>&1", 12);
    if (out.empty()) return result;

    std::istringstream ss(out);
    std::string line;
    while (std::getline(ss, line)) {
        bool is_pair = str_contains(line, "_adb-tls-pairing._tcp");
        bool is_conn = str_contains(line, "_adb-tls-connect._tcp");
        if (!is_pair && !is_conn) continue;

        std::vector<std::string> tokens;
        std::istringstream ls(line);
        std::string tok;
        while (ls >> tok) tokens.push_back(tok);
        if (tokens.size() < 2) continue;

        std::string ip, port;
        std::string last = tokens.back();
        auto colon = last.rfind(':');
        if (colon != std::string::npos && colon > 0) {
            // last token is IP:PORT
            ip   = last.substr(0, colon);
            port = last.substr(colon + 1);
        } else if (tokens.size() >= 3) {
            port = tokens.back();
            ip   = tokens[tokens.size() - 2];
        } else continue;

        if (ip.empty() || port.empty()) continue;

        // Build device key from service name token
        std::string svc = tokens[0];
        std::string key = svc;
        size_t dot = key.find('.');
        if (dot != std::string::npos) key = key.substr(0, dot);
        std::string display = (key.size() > 4 && key.substr(0,4) == "adb-") ? key.substr(4) : key;

        auto& dev = by_key[key];
        dev.name = display;
        dev.ip   = ip;
        if (is_pair) dev.pair_port = port;
        if (is_conn) dev.conn_port = port;
    }

    for (auto& kv : by_key)
        if (!kv.second.ip.empty()) result.push_back(kv.second);
    return result;
}

// ─── MENU: PAREAR ────────────────────────────────────────────────────────────
static void menu_pair() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  PAREAR CELULAR") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";

    // Reinicia servidor ADB para estado limpo
    std::cout << "  " << C::dim("Reiniciando ADB...") << "\n";
    exec_cmd("\"" + g_adb_exe + "\" kill-server >nul 2>&1", 6);
    sleep_ms(900);
    exec_cmd("\"" + g_adb_exe + "\" start-server >nul 2>&1", 8);
    sleep_ms(1200);

    // Scan mDNS
    std::cout << "  " << C::dim("Buscando dispositivos via mDNS...") << "\n\n";
    std::vector<MdnsDevice> devs = scan_mdns_win32();

    std::string ip, pair_port, code;

    if (!devs.empty()) {
        std::cout << "  " << C::col(C::NG,"Dispositivos encontrados:") << "\n";
        for (int i = 0; i < (int)devs.size(); i++) {
            std::cout << "  " << C::col(C::B,"["+std::to_string(i+1)+"]")
                      << " " << C::bwh(devs[i].name)
                      << C::dim("  "+devs[i].ip);
            if (!devs[i].pair_port.empty())
                std::cout << C::dim("  par:"+devs[i].pair_port);
            std::cout << "\n";
        }
        std::cout << "  " << C::col(C::B,"[0]") << " " << C::dim("Digitar manualmente") << "\n\n";
        std::cout << "  " << C::col(C::NGD,"Selecione") << "  › ";
        std::string sel; win_getline(sel); sel = trim(sel);
        int idx = -1;
        try { idx = std::stoi(sel) - 1; } catch(...) {}
        if (idx >= 0 && idx < (int)devs.size()) {
            ip        = devs[idx].ip;
            pair_port = devs[idx].pair_port;
        }
    } else {
        std::cout << "  " << C::dim("Nenhum dispositivo mDNS encontrado. Digite manualmente.") << "\n\n";
    }

    if (ip.empty()) {
        std::cout << "  " << C::col(C::NGD,"IP DO CELULAR") << "  › "; win_getline(ip); ip = trim(ip);
    }
    if (pair_port.empty()) {
        std::cout << "  " << C::col(C::NGD,"PORTA PAREAMENTO") << "  › "; win_getline(pair_port); pair_port = trim(pair_port);
    }
    std::cout << "  " << C::col(C::NGD,"CODIGO (6 digitos)") << "  › "; win_getline(code); code = trim(code);

    if (ip.empty() || pair_port.empty() || code.empty()) {
        std::cout << "\n  " << C::rd("✘ Preencha todos os campos.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
    }

    std::string out;
    bool paired = false;
    std::cout << "\n  " << C::dim("Pareando "+ip+":"+pair_port+"...") << "\n";

    // Tentativa 1: argumento direto (ADB 30+)
    {
        std::string cmd = "\"" + g_adb_exe + "\" pair " + ip + ":" + pair_port + " " + code + " 2>&1";
        out = exec_cmd(cmd, 35);
        paired = str_contains(to_lower(out),"successfully paired") || str_contains(to_lower(out),"paired to");
    }
    // Tentativa 2: stdin via arquivo temporário (evita corrupção do handshake TLS)
    if (!paired) {
        char tmp_path[MAX_PATH] = {};
        GetTempPathA(MAX_PATH, tmp_path);
        std::string code_file = std::string(tmp_path) + "adb_pair_code.tmp";
        { std::ofstream f(code_file); if (f) f << code << "\n"; }
        std::string cmd = "\"" + g_adb_exe + "\" pair " + ip + ":" + pair_port + " <\"" + code_file + "\" 2>&1";
        out = exec_cmd(cmd, 35);
        paired = str_contains(to_lower(out),"successfully paired") || str_contains(to_lower(out),"paired to");
        DeleteFileA(code_file.c_str());
    }

    if (!out.empty()) std::cout << "  " << C::dim(trim(out)) << "\n";

    if (paired) {
        std::cout << "\n  " << C::bng("✔") << " PAREADO\n";

        // Tenta obter porta de conexão do mDNS
        std::string conn_port;
        for (auto& d : devs) {
            if (d.ip == ip && !d.conn_port.empty()) { conn_port = d.conn_port; break; }
        }
        if (conn_port.empty()) {
            sleep_ms(1500);
            auto devs2 = scan_mdns_win32();
            for (auto& d : devs2) {
                if (d.ip == ip && !d.conn_port.empty()) {
                    conn_port = d.conn_port;
                    std::cout << "  " << C::dim("Porta conexao detectada: "+conn_port) << "\n";
                    break;
                }
            }
        } else {
            std::cout << "  " << C::dim("Porta conexao detectada: "+conn_port) << "\n";
        }
        if (conn_port.empty()) {
            std::cout << "  " << C::col(C::NGD,"PORTA CONEXAO") << " › "; win_getline(conn_port); conn_port = trim(conn_port);
            if (conn_port.empty()) conn_port = "37000";
        }

        std::string target = ip + ":" + conn_port;
        bool final_ok = false;
        for (int attempt = 1; attempt <= 5; attempt++) {
            std::string conn_cmd = "\"" + g_adb_exe + "\" connect " + target + " 2>&1";
            std::string conn_out = exec_cmd(conn_cmd, 15);
            bool ok = str_contains(to_lower(conn_out),"connected to") &&
                      !str_contains(to_lower(conn_out),"failed") &&
                      !str_contains(to_lower(conn_out),"unable");
            if (ok) {
                std::cout << "\n  " << C::bng("✔") << " " << C::bng("CONECTADO  ")
                          << C::dim(target) << "\n";
                final_ok = true; break;
            }
            std::cout << "  " << C::dim("tentativa "+std::to_string(attempt)+"/5 — "+conn_out.substr(0,60)) << "\n";
            sleep_ms(1500);
        }
        if (final_ok) {
            srand((unsigned)time(nullptr));
            int rport = 15000 + (rand() % 45000);
            std::cout << "  " << C::dim("Trocando para porta aleatoria :"+std::to_string(rport)+"...") << "\n";
            std::string sw_cmd = "\"" + g_adb_exe + "\" -s " + target +
                                 " tcpip " + std::to_string(rport) + " 2>&1";
            std::string sw_out = exec_cmd(sw_cmd, 15);
            if (str_contains(sw_out,"restarting") || str_contains(sw_out,"daemon")) {
                sleep_ms(2500);
                std::string nt = ip + ":" + std::to_string(rport);
                std::string rc_out = exec_cmd("\"" + g_adb_exe + "\" connect " + nt + " 2>&1", 15);
                if (str_contains(to_lower(rc_out),"connected to"))
                    std::cout << "  " << C::col(C::NGD,"Porta ativa: ")
                              << C::bwh(":"+std::to_string(rport)) << "\n";
            }
        }
    } else {
        std::cout << "  " << C::rd("✘ PAREAMENTO FALHOU") << "\n";
        std::cout << "  " << C::dim("Gere um novo codigo no celular e tente novamente.") << "\n";
    }
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: CONFIGURAR ORIGEM ──────────────────────────────────────────────────
static void menu_config_source() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  CONFIGURAR ORIGEM DOS REPLAYS") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";
    std::cout << "  " << C::col(C::B,"[1]") << " " << C::bwh("Pasta local do PC")
              << C::dim("  (BlueStacks, LDPlayer, pasta manual)") << "\n";
    std::cout << "  " << C::col(C::B,"[2]") << " " << C::bwh("Emulador via ADB")
              << C::dim("  (emulador conectado ao ADB)") << "\n";
    std::cout << "  " << C::dim("[0]") << " Voltar\n\n";
    std::cout << "  " << C::col(C::NG,"›") << " "; std::string ch; win_getline(ch); ch = trim(ch);

    if (ch == "1") {
        g_source_mode = "folder";

        // Sugerir caminhos de emuladores conhecidos
        auto guessed = guess_emulator_paths();
        if (!guessed.empty()) {
            std::cout << "\n  " << C::col(C::NGD,"Pastas detectadas automaticamente:") << "\n";
            for (size_t i = 0; i < guessed.size(); i++)
                std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]") << " " << C::dim(guessed[i]) << "\n";
            std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"[0]") << " Digitar manualmente\n\n";
            std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s); idx_s = trim(idx_s);
            int idx = -1;
            try { idx = std::stoi(idx_s) - 1; } catch (...) {}
            if (idx >= 0 && idx < (int)guessed.size()) {
                g_source_folder = guessed[idx];
                std::cout << "  " << C::bng("✔") << " Pasta configurada.\n";
                sleep_ms(800);
                return;
            }
        }

        std::cout << "\n  " << C::col(C::NGD,"Digite o caminho completo da pasta de replays:") << "\n";
        std::cout << "  " << C::dim("Exemplo: C:\\Users\\Voce\\Desktop\\MReplays") << "\n";
        std::cout << "  " << C::col(C::NG,"›") << " "; std::string path; win_getline(path); path = trim(path);
        if (!path.empty()) {
            if (dir_exists(path)) {
                g_source_folder = path;
                std::cout << "  " << C::bng("✔") << " Pasta configurada: " << C::dim(path) << "\n";
            } else {
                std::cout << "  " << C::rd("✘ Pasta nao encontrada: ") << C::dim(path) << "\n";
            }
        }
    } else if (ch == "2") {
        g_source_mode = "emulator";
        auto emus = get_emulators();
        if (emus.empty()) {
            std::cout << "\n  " << C::yl("⚠ Nenhum emulador ADB detectado no momento.") << "\n";
            std::cout << "  " << C::dim("Certifique-se que o emulador esta aberto e o ADB esta ativado nele.") << "\n";
        } else {
            std::cout << "\n  " << C::col(C::NGD,"Emuladores detectados:") << "\n";
            for (const auto& e : emus)
                std::cout << "  " << C::col(C::NGX,"│") << "  " << C::cyn(e) << "\n";
            std::cout << "\n  " << C::bng("✔") << " Modo emulador ADB ativado.\n";
        }
    }
    sleep_ms(800);
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: PASSAR REPLAY ─────────────────────────────────────────────────────
static void menu_pass_replay(bool& monitoring) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  PASSAR REPLAY  PC → CELULAR") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";

    auto phones = get_phones();
    if (phones.empty()) {
        std::cout << "  " << C::yl("⚠ Nenhum celular conectado. Use a opcao [1] para conectar.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
    }

    // Select destination phone
    std::string phone_id;
    if (phones.size() == 1) {
        phone_id = phones[0];
        std::cout << "  " << C::col(C::NGD,"Destino:") << " " << C::bwh(phone_id) << "\n\n";
    } else {
        std::cout << "  " << C::col(C::NGD,"Selecione o celular destino:") << "\n";
        for (size_t i = 0; i < phones.size(); i++)
            std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]") << " " << C::bwh(phones[i]) << "\n";
        std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s);
        int idx = 0;
        try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
        if (idx < 0 || idx >= (int)phones.size()) return;
        phone_id = phones[idx];
    }

    // Build the transfer job based on source mode
    TransferJob job;
    job.phone_device = phone_id;
    job.dest_ff_ver  = g_ff_ver;

    if (g_source_mode == "emulator") {
        auto emus = get_emulators();
        if (emus.empty()) {
            std::cout << "  " << C::rd("✘ Nenhum emulador ADB detectado.") << "\n";
            std::cout << "  " << C::dim("Configure a origem em [2] > Modo emulador.") << "\n";
            std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
        }
        job.from_local   = false;
        job.emu_device   = emus[0];
        std::string o_path = replay_base_path(g_ff_ver);
        std::cout << "  " << C::dim("Procurando replays no emulador...") << "\n";
        std::string ls_out = adb_shell(emus[0], "ls '" + o_path + "' 2>/dev/null", 15);
        std::vector<std::string> bins;
        for (const auto& line : split_lines(ls_out)) {
            std::string f = trim(line);
            if (f.size() > 4 && to_lower(f.substr(f.size()-4)) == ".bin") bins.push_back(f);
        }
        std::sort(bins.begin(), bins.end(), std::greater<std::string>());
        if (bins.empty()) {
            std::cout << "  " << C::rd("✘ Nenhum replay no emulador em:") << "\n";
            std::cout << "  " << C::dim(o_path) << "\n";
            std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
        }
        std::string newest = bins[0];
        job.bin_name       = newest;
        job.emu_bin_path   = o_path + "/" + newest;
        job.emu_json_path  = o_path + "/" + newest.substr(0, newest.size()-4) + ".json";
        std::cout << "  " << C::col(C::NGD,"REPLAY:") << " " << C::bwh(newest.size()>44?newest.substr(newest.size()-44):newest) << "\n\n";
        std::cout << "  " << C::col(C::NG,"►") << " INICIANDO TRANSFERENCIA...\n\n";
    } else {
        // Local folder mode
        if (g_source_folder.empty()) {
            std::cout << "  " << C::rd("✘ Nenhuma pasta configurada.") << "\n";
            std::cout << "  " << C::dim("Configure a origem em [2].") << "\n";
            std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
        }
        std::cout << "  " << C::dim("Procurando replays em:") << " " << C::dim(g_source_folder.size()>40?g_source_folder.substr(g_source_folder.size()-40):g_source_folder) << "\n";
        auto replays = scan_local_replays(g_source_folder);
        if (replays.empty()) {
            std::cout << "  " << C::rd("✘ Nenhum replay encontrado. Jogue uma partida no emulador primeiro.") << "\n";
            std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
        }
        // Show up to 5 newest
        std::cout << "\n  " << C::col(C::NGD,"Replays disponíveis:") << "\n";
        int show = (int)std::min(replays.size(), (size_t)5);
        for (int i = 0; i < show; i++)
            std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]")
                      << " " << C::dim(replays[i].bin_name.size()>44?replays[i].bin_name.substr(0,44):replays[i].bin_name) << "\n";
        std::cout << "\n  " << C::dim("  [ENTER] = mais recente  ou  numero:") << "\n";
        std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s); idx_s = trim(idx_s);
        int idx = 0;
        if (!idx_s.empty()) {
            try { idx = std::stoi(idx_s) - 1; } catch (...) {}
            if (idx < 0 || idx >= (int)replays.size()) idx = 0;
        }
        job.from_local  = true;
        job.local_bin   = replays[idx].bin_path;
        job.local_json  = replays[idx].json_path;
        job.bin_name    = replays[idx].bin_name;
        std::cout << "\n  " << C::col(C::NG,"►") << " INICIANDO TRANSFERENCIA...\n\n";
    }

    std::thread t([job]() { process_transfer(job); });
    t.join();
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MONITOR ────────────────────────────────────────────────────────────────
struct MonitorState {
    std::atomic<bool> running{false};
    std::thread       thread;
};

static void monitor_loop_local(MonitorState& ms) {
    std::set<std::string> last_set;
    bool initialized = false;

    while (ms.running.load()) {
        auto phones = get_phones();
        if (phones.empty()) { sleep_ms(5000); continue; }
        if (g_source_folder.empty() || !dir_exists(g_source_folder)) { sleep_ms(5000); continue; }

        auto replays = scan_local_replays(g_source_folder);
        std::set<std::string> files_now;
        for (const auto& r : replays) files_now.insert(r.bin_path + "|" + std::to_string(r.bin_path.size()));

        if (!initialized) {
            for (const auto& r : replays) last_set.insert(r.bin_path);
            initialized = true;
            sleep_ms(5000);
            continue;
        }

        for (const auto& r : replays) {
            if (last_set.find(r.bin_path) == last_set.end()) {
                {
                    std::lock_guard<std::mutex> lk(g_print_mtx);
                    std::cout << "\n  " << C::bng("◆") << " NOVO REPLAY DETECTADO: "
                              << C::col(C::WH, r.bin_name) << "\n";
                    fflush(stdout);
                }
                TransferJob job;
                job.from_local   = true;
                job.local_bin    = r.bin_path;
                job.local_json   = r.json_path;
                job.bin_name     = r.bin_name;
                job.phone_device = phones[0];
                job.dest_ff_ver  = g_ff_ver;
                std::thread([job]() { process_transfer(job); }).detach();
            }
        }
        for (const auto& r : replays) last_set.insert(r.bin_path);
        sleep_ms(5000);
    }
}

static void monitor_loop_emulator(MonitorState& ms) {
    std::set<std::string> last_set;
    bool initialized = false;

    while (ms.running.load()) {
        auto phones = get_phones();
        auto emus   = get_emulators();
        if (phones.empty() || emus.empty()) { sleep_ms(5000); continue; }

        std::string emu_id = emus[0];
        std::string o_path = replay_base_path(g_ff_ver);
        std::string ls_out = adb_shell(emu_id, "ls '" + o_path + "' 2>/dev/null", 10);
        std::set<std::string> files_now;
        for (const auto& line : split_lines(ls_out)) {
            std::string f = trim(line);
            if (f.size() > 4 && to_lower(f.substr(f.size()-4)) == ".bin") files_now.insert(f);
        }
        if (!initialized) { last_set = files_now; initialized = true; sleep_ms(5000); continue; }

        for (const auto& f : files_now) {
            if (last_set.find(f) == last_set.end()) {
                {
                    std::lock_guard<std::mutex> lk(g_print_mtx);
                    std::cout << "\n  " << C::bng("◆") << " NOVO REPLAY (emulador): "
                              << C::col(C::WH,f) << "\n";
                    fflush(stdout);
                }
                TransferJob job;
                job.from_local   = false;
                job.emu_device   = emu_id;
                job.emu_bin_path = o_path + "/" + f;
                job.emu_json_path = o_path + "/" + f.substr(0,f.size()-4) + ".json";
                job.bin_name     = f;
                job.phone_device = phones[0];
                job.dest_ff_ver  = g_ff_ver;
                std::thread([job]() { process_transfer(job); }).detach();
            }
        }
        last_set = files_now;
        sleep_ms(5000);
    }
}

// ─── MENU: ERASER DE LOGS ────────────────────────────────────────────────────
static void menu_nuclear_bypass(const std::vector<std::string>& phones) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  ERASER DE LOGS") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";
    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        sleep_ms(1500); return;
    }
    std::cout << "  " << C::col(C::NGD,"Selecione o celular:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s);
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

    std::cout << "\n  " << C::yl("▲ ERASER DE LOGS EM ANDAMENTO...\n\n");
    BypassProgress prog;
    std::thread bypass_thread([&]() { run_nuclear_bypass(dev, prog); });
    int prev_step = 0;
    while (!prog.done.load()) {
        int s = prog.step.load();
        if (s != prev_step && s > 0 && s <= 10) {
            int pct = (s * 100) / 10;
            int filled = pct / 5;
            std::string bar = std::string(C::NG) + std::string(filled,'#') +
                              std::string(C::NGX) + std::string(20-filled,'.') + std::string(C::R);
            printf("\r  [%s] %3d%%  %-42s", bar.c_str(), pct, steps[s-1]);
            fflush(stdout);
            prev_step = s;
        }
        sleep_ms(80);
    }
    bypass_thread.join();
    std::string full_bar = std::string(C::NG) + std::string(20,'#') + std::string(C::R);
    printf("\r  [%s] 100%%  %-42s\n", full_bar.c_str(), "CONCLUIDO");
    std::cout << "\n  " << C::bng("✔ ERASER DE LOGS CONCLUIDO") << "\n";
    std::cout << "  " << C::dim("Zero setprop | Zero tags fantasmas | Buffers restaurados 8MB") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: LIMPAR BUGREPORT ──────────────────────────────────────────────────
static void menu_clean_bugreport(const std::vector<std::string>& phones) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  LIMPAR BUGREPORT") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";
    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
    }
    std::cout << "  " << C::col(C::NGD,"Selecione o celular:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    std::cout << "\n  " << C::dim("Procurando bugreports...") << "\n";
    std::string find_cmd =
        "find /sdcard /storage/emulated/0 -maxdepth 3 "
        "\\( -iname '*bugreport*' -o -iname '*tombstone*' \\) 2>/dev/null";
    std::string found = adb_shell(dev, find_cmd, 20);
    std::vector<std::string> reports;
    for (const auto& line : split_lines(found)) {
        std::string f = trim(line);
        if (!f.empty() && (str_contains(f,".zip")||str_contains(f,".txt")||
                           str_contains(f,".gz")||str_contains(f,".log")))
            reports.push_back(f);
    }
    if (reports.empty()) {
        std::cout << "  " << C::yl("◌ NENHUM BUGREPORT DETECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp); return;
    }
    std::cout << "  " << C::col(C::NGD,"ARQUIVOS:") << "\n";
    for (const auto& f : reports)
        std::cout << "  " << C::col(C::NGX,"│") << "  " << C::dim(f.size()>50?f.substr(f.size()-50):f) << "\n";
    std::cout << "\n  " << C::yl("▲ REMOVENDO EM 5s...\n");
    for (int s = 5; s > 0; s--) {
        std::string bar = std::string(C::NG)+std::string(5-s+1,'#')+std::string(C::NGX)+std::string(s-1,'.')+std::string(C::R);
        printf("\r  [%s] %ds ", bar.c_str(), s);
        fflush(stdout); sleep_ms(1000);
    }
    std::string full_bar = std::string(C::NG)+std::string(6,'#')+std::string(C::R);
    printf("\r  [%s] CONCLUIDO\n", full_bar.c_str());
    int removed = 0;
    for (const auto& f : reports) { adb_shell(dev, "rm -f '"+f+"' 2>/dev/null", 10); removed++; }
    std::cout << "\n  " << C::bng("◆ LIMPEZA CONCLUIDA — ") << C::bwh(std::to_string(removed)) << " arquivo(s) removido(s)\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU: TCP ───────────────────────────────────────────────────────────────
static void menu_tcp_clear_logs(const std::vector<std::string>& phones) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  LIMPAR LOGS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";
    if (phones.empty()) { std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n"; sleep_ms(1500); return; }
    std::cout << "  " << C::col(C::NGD,"Celular:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::cout << "\n  " << C::yl("▲ LIMPANDO LOGS TCP...") << "\n"; fflush(stdout);
    tcp_clear_logs(phones[idx]);
    std::cout << "\n  " << C::bng("✔ LOGS TCP LIMPAS") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

static void menu_tcp_close_ports(const std::vector<std::string>& phones) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  FECHAR PORTAS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX,std::string(44,'-')) << "\n\n";
    if (phones.empty()) { std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n"; sleep_ms(1500); return; }
    for (size_t i = 0; i < phones.size(); i++) {
        std::string port = tcp_get_adb_port(phones[i]);
        std::cout << "  " << C::col(C::NGX,"│") << "  " << C::col(C::B,"["+std::to_string(i+1)+"]") << " " << C::bwh(phones[i])
                  << " " << (port.empty() ? C::dim("(sem porta ativa)") : C::col(C::NG,":"+port)) << "\n";
    }
    std::cout << "  " << C::col(C::NG,"›") << " "; std::string idx_s; win_getline(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];
    std::string cur = tcp_get_adb_port(dev);
    if (cur.empty()) { std::cout << "\n  " << C::yl("◌ Nenhuma porta TCP ativa.") << "\n"; sleep_ms(1000); return; }
    std::cout << "\n  " << C::yl("▲ Fechando porta :"+cur+" ...") << "\n";
    tcp_close_no_trace(dev);
    std::cout << "  " << C::bng("✔ PORTA FECHADA") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; win_getline(tmp);
}

// ─── MENU PRINCIPAL ──────────────────────────────────────────────────────────
static void main_menu() {
    MonitorState ms;
    bool monitoring = false;

    while (true) {
        auto phones = get_phones();

        std::string mon_lbl = monitoring
            ? C::col(C::B, C::col(C::NG, "PARAR MONITOR"))
            : C::col(C::NGD, "INICIAR MONITOR");
        std::string ff_ver_lbl = g_ff_ver == "normal" ? "NORMAL" : "MAX";

        std::ostringstream buf;
        auto* saved = std::cout.rdbuf(buf.rdbuf());

        print_header();
        print_status_bar(phones, monitoring);

        std::cout << "  " << C::col(C::GR2,"╭─ ") << C::bngd("CONEXAO") << C::col(C::GR2," "+std::string(32,'-')+"╮") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[1]") << " " << C::bwh("Parear celular") << "\n";
        std::cout << "  " << C::col(C::GR2,"╰"+std::string(42,'-')+"╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2,"╭─ ") << C::bngd("ORIGEM DOS REPLAYS") << C::col(C::GR2," "+std::string(20,'-')+"╮") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[2]") << " " << C::bwh("Configurar origem") << C::dim("  (pasta ou emulador ADB)") << "\n";
        std::cout << "  " << C::col(C::GR2,"╰"+std::string(42,'-')+"╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2,"╭─ ") << C::bngd("PASSAR REPLAY") << C::col(C::GR2," "+std::string(26,'-')+"╮") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[3]") << " " << C::bwh("Passar replay") << C::dim("  PC → celular") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[4]") << " " << mon_lbl << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[5]") << " " << C::bwh("Versao FF:") << " " << C::col(C::NG,ff_ver_lbl) << "\n";
        std::cout << "  " << C::col(C::GR2,"╰"+std::string(42,'-')+"╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2,"╭─ ") << C::bngd("BYPASS") << C::col(C::GR2," "+std::string(32,'-')+"╮") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[6]") << " " << C::bwh("Ocultar opcoes desenvolvedor") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[7]") << " " << C::bwh("Eraser de Logs") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[8]") << " " << C::bwh("Limpar bugreport") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[A]") << " " << C::bwh("Limpar logs TCP") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[B]") << " " << C::bwh("Fechar portas TCP") << "\n";
        std::cout << "  " << C::col(C::GR2,"╰"+std::string(42,'-')+"╯") << "\n\n";

        std::cout << "  " << C::col(C::GR2,"╭─ ") << C::bngd("SISTEMA") << C::col(C::GR2," "+std::string(31,'-')+"╮") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::bng("[R]") << " " << C::bwh("Reiniciar servidor ADB") << "\n";
        std::cout << "  " << C::col(C::GR2,"│") << "  " << C::dim("[0]") << " " << C::dim("Sair") << "\n";
        std::cout << "  " << C::col(C::GR2,"╰"+std::string(42,'-')+"╯") << "\n";

        print_footer();
        std::cout << "\n  " << C::col(C::NG,"›") << " ";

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
            if (monitoring) {
                monitoring = false;
                ms.running.store(false);
                if (ms.thread.joinable()) ms.thread.join();
            }
            clear_screen();
            std::cout << "\n  " << C::col(C::NGD,"bye.") << "\n\n";
            break;
        } else if (ch == "1") {
            menu_pair();
        } else if (ch == "2") {
            menu_config_source();
        } else if (ch == "3") {
            menu_pass_replay(monitoring);
        } else if (ch == "4") {
            if (!monitoring) {
                monitoring = true;
                ms.running.store(true);
                if (g_source_mode == "emulator") {
                    ms.thread = std::thread([&ms]() { monitor_loop_emulator(ms); });
                } else {
                    ms.thread = std::thread([&ms]() { monitor_loop_local(ms); });
                }
                ms.thread.detach();
                std::cout << "  " << C::bng("✔ MONITOR INICIADO") << "\n";
            } else {
                monitoring = false;
                ms.running.store(false);
                std::cout << "  " << C::yl("◌ MONITOR PARADO") << "\n";
            }
            sleep_ms(1200);
        } else if (ch == "5") {
            g_ff_ver = (g_ff_ver == "normal") ? "max" : "normal";
            std::cout << "  " << C::bng("✔ Versao: ") << C::col(C::NG, g_ff_ver == "normal" ? "NORMAL" : "MAX") << "\n";
            sleep_ms(800);
        } else if (ch == "6") {
            for (const auto& p : phones) {
                adb_shell(p, "settings put global development_settings_enabled 0", 10);
                std::cout << "  " << C::bng("✔") << " " << C::dim(p) << "\n";
            }
            sleep_ms(1000);
        } else if (ch == "7") {
            menu_nuclear_bypass(phones);
        } else if (ch == "8") {
            menu_clean_bugreport(phones);
        } else if (ch == "a") {
            menu_tcp_clear_logs(phones);
        } else if (ch == "b") {
            menu_tcp_close_ports(phones);
        } else if (ch == "r") {
            std::string rs = "\""+g_adb_exe+"\" kill-server >nul 2>&1 & timeout /t 2 /nobreak >nul 2>&1 & \""+g_adb_exe+"\" start-server >nul 2>&1";
            system(rs.c_str());
            std::cout << "  " << C::bng("✔ SERVIDOR ADB REINICIADO") << "\n";
            sleep_ms(1000);
        }
    }
}

// ─── ENTRY POINT ─────────────────────────────────────────────────────────────
int main() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hOut, &mode))
            SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    SetConsoleOutputCP(65001);
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);

    g_lb_dir = get_appdata() + "\\LeaksBypass";
    make_dir(g_lb_dir);

    clear_screen();
    print_header();
    std::cout << "  " << C::dim("Verificando ADB...") << "\n";
    if (!setup_adb()) {
        std::cout << "\n  " << C::rd("✗ ADB nao disponivel.") << "\n";
        std::cout << "  " << C::rd("  Coloque adb.exe na mesma pasta do programa.") << "\n";
        std::cout << "\n  Pressione ENTER para sair...";
        std::string tmp; std::getline(std::cin, tmp);
        return 1;
    }
    std::cout << "  " << C::bng("✔ ADB: ") << C::dim(g_adb_exe) << "\n";

    // Auto-detect source folder from known emulators
    auto guessed = guess_emulator_paths();
    if (!guessed.empty()) {
        g_source_folder = guessed[0];
        std::cout << "  " << C::col(C::CYN,"✔ Pasta emulador detectada: ") << C::dim(guessed[0].size()>50?guessed[0].substr(guessed[0].size()-50):guessed[0]) << "\n";
    }

    std::string start_cmd = "\"" + g_adb_exe + "\" start-server >nul 2>&1";
    system(start_cmd.c_str());
    sleep_ms(400);

    main_menu();
    return 0;
}
