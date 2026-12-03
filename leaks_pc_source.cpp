/*
 * LEAKS BYPASS v4.4.0 — PC/Windows Edition
 * Compile: x86_64-w64-mingw32-g++ -O2 -std=c++17 -static -o LeaksBypassPc.exe leaks_pc_source.cpp -lpthread
 */

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <conio.h>
#  include <direct.h>
#  define MKDIR(p)  _mkdir(p)
#  define UNLINK(p) _unlink(p)
#  define DEV_NULL  "nul"
#  define REDIR_ERR "2>nul"
#  define REDIR_OUT ">nul 2>&1"
#else
#  include <unistd.h>
#  include <sys/stat.h>
#  define MKDIR(p)  ::mkdir((p), 0700)
#  define UNLINK(p) ::unlink(p)
#  define DEV_NULL  "/dev/null"
#  define REDIR_ERR "2>/dev/null"
#  define REDIR_OUT ">/dev/null 2>&1"
#endif

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <sys/stat.h>

// ─── COLOR NAMESPACE ─────────────────────────────────────────────────────────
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
    inline std::string col(const char* code, const std::string& s) { return std::string(code) + s + R; }
    inline std::string bng(const std::string& s)  { return col(B, col(NG, s)); }
    inline std::string bngd(const std::string& s) { return col(B, col(NGD, s)); }
    inline std::string bwh(const std::string& s)  { return col(B, col(WH, s)); }
    inline std::string dim(const std::string& s)  { return col(DIM, s); }
    inline std::string rd(const std::string& s)   { return col(RD, s); }
    inline std::string yl(const std::string& s)   { return col(YL, s); }
    inline std::string mag(const std::string& s)  { return col(B, col(MAG, s)); }
}

// ─── UTILITIES ───────────────────────────────────────────────────────────────
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}
static bool str_contains(const std::string& s, const std::string& sub) {
    return s.find(sub) != std::string::npos;
}
static std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}
static std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> v;
    std::istringstream ss(s);
    std::string line;
    while (std::getline(ss, line)) v.push_back(line);
    return v;
}
static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}
static std::string get_home() {
#ifdef _WIN32
    const char* h = getenv("USERPROFILE");
    if (h) return std::string(h);
    const char* d = getenv("HOMEDRIVE");
    const char* p = getenv("HOMEPATH");
    if (d && p) return std::string(d) + std::string(p);
    return "C:\\Users\\User";
#else
    const char* h = getenv("HOME");
    return h ? h : "/tmp";
#endif
}
static std::string get_tmpdir() {
#ifdef _WIN32
    const char* t = getenv("TEMP");
    if (!t) t = getenv("TMP");
    return std::string(t ? t : "C:\\Temp") + "\\leaks_tmp";
#else
    const char* t = getenv("TMPDIR");
    return std::string(t ? t : "/tmp") + "/leaks_tmp";
#endif
}

// ─── SHELL EXECUTION ─────────────────────────────────────────────────────────
static std::string exec_cmd(const std::string& cmd, int /*timeout_sec*/ = 30) {
    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) return "";
    std::string result;
    char buf[4096];
    while (fgets(buf, sizeof(buf), fp)) result += buf;
    pclose(fp);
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

// All adb shell calls prefix HISTFILE=/dev/null to suppress shell history on the phone
static std::string adb_shell(const std::string& dev, const std::string& cmd, int timeout = 20) {
    (void)timeout;
    std::string full = "adb -s " + dev + " shell \"HISTFILE=/dev/null; " +
                       escape_shell_dq(cmd) + "\" " + REDIR_ERR;
    return exec_cmd(full, timeout);
}

static void ultra_batch(const std::string& dev, const std::vector<std::string>& cmds) {
    for (const auto& c : cmds) adb_shell(dev, c, 15);
}

// ─── STDOUT MUTEX ────────────────────────────────────────────────────────────
static std::mutex g_print_mtx;

// ─── TUI HELPERS ─────────────────────────────────────────────────────────────
static void clear_screen() {
    fflush(stdout);
    fflush(stderr);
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
              << C::col(C::NGX, "   ") << C::dim("v4.4.0") << "\n";
    std::cout << "  " << C::col(C::NGD, "discord.gg/leaksclient") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n";
}

// ─── PC IP DETECTION ─────────────────────────────────────────────────────────
static std::string get_pc_ip() {
#ifdef _WIN32
    std::string out = exec_cmd("ipconfig 2>nul", 5);
#else
    std::string out = exec_cmd("hostname -I 2>/dev/null || ip addr show 2>/dev/null", 5);
    if (!out.empty()) {
        std::istringstream ss(out);
        std::string ip;
        while (ss >> ip) {
            if (ip != "127.0.0.1" && ip.find('.') != std::string::npos &&
                ip.find(':') == std::string::npos)
                return ip;
        }
    }
    out = exec_cmd("ipconfig 2>/dev/null", 5);
#endif
    for (const auto& line : split_lines(out)) {
        std::string lower = to_lower(line);
        if (lower.find("ipv4") != std::string::npos) {
            size_t colon = line.rfind(':');
            if (colon != std::string::npos) {
                std::string ip = trim(line.substr(colon + 1));
                // Strip any trailing parenthetical like "(Preferred)"
                size_t paren = ip.find('(');
                if (paren != std::string::npos) ip = trim(ip.substr(0, paren));
                if (!ip.empty() && ip != "127.0.0.1" &&
                    ip.find('.') != std::string::npos &&
                    ip.find(':') == std::string::npos)
                    return ip;
            }
        }
    }
    return "?.?.?.?";
}

/* Ultimo celular conectado via wireless — usado para auto-reconexao */
static std::string g_last_phone_target;

// ─── ADB DEVICE MANAGEMENT ───────────────────────────────────────────────────
static std::vector<std::string> scan_adb_once() {
    std::string out = exec_cmd("adb devices " + std::string(REDIR_ERR), 10);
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

static std::vector<std::string> get_adb_devices() {
    auto devs = scan_adb_once();
    /* Auto-reconexao: se nenhum celular listado mas temos alvo salvo, tenta reconectar */
    bool has_phone = false;
    for (const auto& d : devs)
        if (!str_contains(d,"emulator") && !str_contains(d,"127.0.0.1")) { has_phone = true; break; }
    if (!has_phone && !g_last_phone_target.empty()) {
        exec_cmd("adb connect " + g_last_phone_target + " " + REDIR_OUT, 8);
        devs = scan_adb_once();
    }
    return devs;
}

static bool is_emulator(const std::string& id) {
    return str_contains(id, "emulator") || str_contains(id, "127.0.0.1");
}

// ─── BYPASS HISTÓRICO DE LOGIN ────────────────────────────────────────────────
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
        std::cout << "  " << C::rd("✗ Nao foi possivel obter Android ID do target.") << "\n";
        return false;
    }
    if (orig == tgt) {
        std::cout << "  " << C::yl("⚠ IDs ja sao iguais — bypass desnecessario.") << "\n";
        BypassLoginState st;
        st.active = true; st.original_id = orig; st.target_id = tgt;
        g_bypass_map[source_dev] = st;
        return true;
    }

    std::cout << "  " << C::dim("Injetando Android ID do target no source...") << "\n";
    bool ok = set_android_id(source_dev, tgt);
    if (!ok) {
        std::cout << "  " << C::rd("✗ Falha ao injetar Android ID.") << "\n";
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
        std::cout << "  " << C::rd("⚠ Falha ao restaurar Android ID em ") << C::dim(source_dev) << "\n";
        std::cout << "  " << C::dim("  ID original era: ") << C::col(C::YL, it->second.original_id) << "\n";
    }
}

static bool bypass_login_is_active(const std::string& source_dev) {
    std::lock_guard<std::mutex> lk(g_bypass_mtx);
    auto it = g_bypass_map.find(source_dev);
    return it != g_bypass_map.end() && it->second.active;
}

// ─── FREE FIRE PATHS ─────────────────────────────────────────────────────────
static std::string ff_package(const std::string& ver) {
    return (ver == "max") ? "com.dts.freefiremax" : "com.dts.freefireth";
}
static std::string replay_base_path(const std::string& ver) {
    return "/sdcard/Android/data/" + ff_package(ver) + "/files/MReplays";
}

// ─── PULL FILE FROM DEVICE ───────────────────────────────────────────────────
static bool pull_file(const std::string& dev,
                      const std::string& remote,
                      const std::string& local) {
    UNLINK(local.c_str());

    /* Method 1: exec-out cat */
    {
        std::string cmd = "adb -s " + dev + " exec-out \"cat '" + remote + "'\" " + REDIR_ERR;
        FILE* fp = popen(cmd.c_str(), "rb");
        if (fp) {
            std::vector<char> buf;
            char chunk[8192];
            size_t n;
            while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0)
                buf.insert(buf.end(), chunk, chunk + n);
            pclose(fp);
            if (!buf.empty() &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("Permission denied") == std::string::npos &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("No such file") == std::string::npos) {
                std::ofstream out(local, std::ios::binary | std::ios::trunc);
                if (out) { out.write(buf.data(), buf.size()); return true; }
            }
        }
    }
    UNLINK(local.c_str());

    /* Method 2: adb pull */
    {
        std::string cmd = "adb -s " + dev + " pull \"" + remote + "\" \"" + local + "\" " + REDIR_OUT;
        system(cmd.c_str());
        struct stat st;
        if (stat(local.c_str(), &st) == 0 && st.st_size > 0) return true;
    }
    UNLINK(local.c_str());

    /* Method 3: Samsung fallback via /sdcard/Download */
    {
        size_t slash = remote.rfind('/');
        std::string fname = (slash == std::string::npos) ? remote : remote.substr(slash + 1);
        std::string dl = "/sdcard/Download/" + fname;
        std::string cmd = "adb -s " + dev + " exec-out \"cat '" + dl + "'\" " + REDIR_ERR;
        FILE* fp = popen(cmd.c_str(), "rb");
        if (fp) {
            std::vector<char> buf;
            char chunk[8192];
            size_t n;
            while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0)
                buf.insert(buf.end(), chunk, chunk + n);
            pclose(fp);
            if (!buf.empty() &&
                std::string(buf.data(), std::min((size_t)30, buf.size())).find("Permission denied") == std::string::npos) {
                std::ofstream out(local, std::ios::binary | std::ios::trunc);
                if (out) { out.write(buf.data(), buf.size()); return true; }
            }
        }
    }
    return false;
}

// ─── BYPASS LOGCAT ───────────────────────────────────────────────────────────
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

/* Apaga rastros TCP apos passar replay — baseado em _tcp_wipe_evidence do passer Android */
static void tcp_wipe_after_pass(const std::string& dev) {
    adb_shell(dev,
        "settings delete global adb_port 2>/dev/null; "
        "settings put global adb_over_network 0 2>/dev/null; "
        "logcat -b all -c 2>/dev/null; "
        "logcat -b events -c 2>/dev/null; "
        "logcat -b system -c 2>/dev/null; "
        "logcat -b main -c 2>/dev/null; "
        "logcat -b crash -c 2>/dev/null; "
        "logcat -b radio -c 2>/dev/null; "
        "logcat -b kernel -c 2>/dev/null; true", 10);
}

/* Habilita ADB via TCP em dispositivo USB sem root */
static bool tcp_enable_on_usb(const std::string& dev, int port) {
    std::string out = exec_cmd("adb -s " + dev + " tcpip " + std::to_string(port) + " 2>&1", 15);
    return str_contains(to_lower(out), "restarting");
}

static void tcp_close_no_trace(const std::string& dev) {
    std::string cur_port = tcp_get_adb_port(dev);

    /* 1. Desabilita wireless debugging no device — remove entrada da depuracao Wi-Fi */
    adb_shell(dev,
        "settings put global adb_wifi_enabled 0 2>/dev/null; "
        "setprop persist.adb.tls_server.enable 0 2>/dev/null; "
        "true", 5);
    sleep_ms(300);

    /* 2. Bloqueia porta TCP no iptables (sem gerar prop [0]) */
    if (!cur_port.empty()) {
        adb_shell(dev, "iptables  -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
        adb_shell(dev, "ip6tables -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
    }

    /* 3. Encerra sessoes TCP ativas */
    if (!cur_port.empty()) {
        adb_shell(dev, "ss -K dport = :" + cur_port + " 2>/dev/null", 5);
        adb_shell(dev, "ss -K sport = :" + cur_port + " 2>/dev/null", 5);
    }

    /* 4. Desconecta localmente */
    system(("adb disconnect " + dev + " " + REDIR_OUT).c_str());
}

// ─── NUCLEAR BYPASS PIPELINE ─────────────────────────────────────────────────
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

// ─── STATUS BAR ──────────────────────────────────────────────────────────────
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

// ─── JSON HELPERS ─────────────────────────────────────────────────────────────
static std::string update_json_field(const std::string& json,
                                      const std::string& key,
                                      const std::string& value) {
    /* Tenta "key": e "key" : (com espaco antes dos dois pontos) */
    std::string k = "\"" + key + "\":";
    size_t p = json.find(k);
    if (p == std::string::npos) {
        k = "\"" + key + "\" :";
        p = json.find(k);
    }
    if (p == std::string::npos) return json;
    p += k.size();
    while (p < json.size() && json[p] == ' ') p++;
    if (p >= json.size() || json[p] != '"') return json;
    p++;
    size_t e = json.find('"', p);
    if (e == std::string::npos) return json;
    return json.substr(0, p) + value + json.substr(e);
}

static std::string update_json_bool(const std::string& json,
                                     const std::string& key,
                                     bool value) {
    /* Tenta "key": e "key" : (com espaco antes dos dois pontos) */
    std::string k = "\"" + key + "\":";
    size_t p = json.find(k);
    if (p == std::string::npos) {
        k = "\"" + key + "\" :";
        p = json.find(k);
    }
    if (p == std::string::npos) return json;
    p += k.size();
    while (p < json.size() && json[p] == ' ') p++;
    size_t e = json.find_first_of(",}", p);
    if (e == std::string::npos) return json;
    return json.substr(0, p) + (value ? "true" : "false") + json.substr(e);
}

/* Igual update_json_bool mas INSERE o campo no final do JSON se nao existir */
static std::string ensure_json_bool(const std::string& json,
                                     const std::string& key,
                                     bool value) {
    std::string result = update_json_bool(json, key, value);
    if (result != json) return result;  /* campo existia e foi atualizado */
    /* Campo nao existia — insere antes do ultimo } */
    size_t last = json.rfind('}');
    if (last == std::string::npos) return json;
    std::string before = json.substr(0, last);
    size_t trim_p = before.size();
    while (trim_p > 0 && (before[trim_p-1]==' '||before[trim_p-1]=='\t'||
                           before[trim_p-1]=='\r'||before[trim_p-1]=='\n'))
        trim_p--;
    bool need_comma = (trim_p > 0 && before[trim_p-1] != '{' && before[trim_p-1] != ',');
    std::string ins = std::string(need_comma ? "," : "") + "\"" + key + "\":" + (value ? "true" : "false");
    return before.substr(0, trim_p) + ins + json.substr(last);
}

// ─── REPLAY TRANSFER ─────────────────────────────────────────────────────────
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
    std::string pkg_orig = ff_package(origin_ver);
    std::string o_path   = replay_base_path(origin_ver);
    std::string d_path   = replay_base_path(dest_ver);

    bool bypass_on = bypass_login_is_active(origin_id);

    std::cout << "\n  " << C::col(C::NG, "◆") << " PROCESSANDO: "
              << C::bwh(file_name.substr(0, 28)) << "...\n";

    if (bypass_on)
        std::cout << "  " << C::mag("● BYPASS HISTORICO ATIVO — source nao aparecera no login") << "\n";

    std::string tmpdir = get_tmpdir();
    MKDIR(tmpdir.c_str());
    std::string ts_str = std::to_string(
        std::chrono::system_clock::now().time_since_epoch().count());

#ifdef _WIN32
    std::string sep = "\\";
#else
    std::string sep = "/";
#endif
    std::string local_bin  = tmpdir + sep + "lk_" + ts_str + ".bin";
    std::string local_json = tmpdir + sep + "lk_" + ts_str + ".json";
    std::string local_dest = tmpdir + sep + "lk_" + ts_str + "_d.json";

    auto cleanup = [&]() {
        UNLINK(local_bin.c_str());
        UNLINK(local_json.c_str());
        UNLINK(local_dest.c_str());
    };

    std::string origin_bin  = o_path + "/" + file_name;
    std::string json_name   = file_name.substr(0, file_name.size() - 4) + ".json";
    std::string origin_json = o_path + "/" + json_name;

    /* 1. Kill game to free file locks */
    std::cout << "  " << C::dim("Fechando o jogo no celular...") << "\n";
    if (origin_id != dest_id) {
        /* 2 devices: kill em paralelo */
        std::thread t_kill_dest([&]() {
            adb_shell(dest_id,
                "kill -9 $(pidof " + pkg_dest + " 2>/dev/null) 2>/dev/null; "
                "mkdir -p '" + d_path + "' 2>/dev/null; true", 6);
        });
        adb_shell(origin_id,
            "kill -9 $(pidof " + pkg_orig + " 2>/dev/null) 2>/dev/null; true", 5);
        t_kill_dest.join();
    } else {
        /* 1 device (modo PC): kill unico + mkdir */
        adb_shell(origin_id,
            "kill -9 $(pidof " + pkg_orig + " 2>/dev/null) 2>/dev/null; "
            "mkdir -p '" + d_path + "' 2>/dev/null; true", 6);
    }

    /* 2+3. Pull .bin e .json em paralelo */
    std::cout << "  " << C::dim("Lendo arquivos...") << "\n";

    /* Android 11+: concede MANAGE_EXTERNAL_STORAGE ao shell na origem */
    adb_shell(origin_id,
        "cmd appops set --uid 2000 MANAGE_EXTERNAL_STORAGE allow 2>/dev/null; "
        "appops set shell MANAGE_EXTERNAL_STORAGE allow 2>/dev/null; true", 5);
    sleep_ms(300);

    bool bin_ok  = false;
    bool json_ok = false;
    std::thread t_pull_json([&]() {
        json_ok = pull_file(origin_id, origin_json, local_json);
        struct stat stj;
        if (!json_ok || (stat(local_json.c_str(), &stj) == 0 && stj.st_size == 0)) {
            sleep_ms(400);
            json_ok = pull_file(origin_id, origin_json, local_json);
        }
    });
    bin_ok = pull_file(origin_id, origin_bin, local_bin);
    t_pull_json.join();

    /* Concede MANAGE_EXTERNAL_STORAGE ao dest antes do donor lookup (Android 11+: ls retornaria vazio sem isso) */
    adb_shell(dest_id,
        "cmd appops set --uid 2000 MANAGE_EXTERNAL_STORAGE allow 2>/dev/null; "
        "appops set shell MANAGE_EXTERNAL_STORAGE allow 2>/dev/null; true", 5);
    sleep_ms(300);

    /* Pre-calcula nome do replay (necessario para donor via mv quando MReplays esta vazio) */
    char pre_ts_buf[32];
    {
        time_t pre_now = time(nullptr);
        struct tm* pre_lt = localtime(&pre_now);
        strftime(pre_ts_buf, sizeof(pre_ts_buf), "%Y-%m-%d-%H-%M-%S", pre_lt);
    }
    std::string pre_suffix = (file_name.find('_') != std::string::npos)
        ? file_name.substr(file_name.find('_') + 1)
        : file_name;
    std::string pre_new_name = std::string(pre_ts_buf) + "_" + pre_suffix;

    /* Busca donor no destino: arquivo existente do jogo para sobrescrever sem criar uid shell */
    std::string donor_bin_name, donor_json_name;
    {
        /* 1. Busca .bin existente em MReplays */
        std::string ls_d = adb_shell(dest_id, "ls '" + d_path + "' 2>/dev/null", 10);
        std::vector<std::string> dbins;
        for (const auto& ln : split_lines(ls_d)) {
            std::string ff = trim(ln);
            if (ff.size() > 4 && ff.substr(ff.size()-4) == ".bin") dbins.push_back(ff);
        }
        if (!dbins.empty()) {
            std::sort(dbins.begin(), dbins.end()); /* mais antigo primeiro */
            if (origin_id == dest_id) {
                donor_bin_name = file_name;
            } else {
                donor_bin_name = dbins[0];
            }
            donor_json_name = donor_bin_name.substr(0, donor_bin_name.size()-4) + ".json";
        } else {
            /* 2. MReplays vazio: busca qualquer arquivo pequeno do jogo em outro subdir para mv */
            /* mv = rename() = preserva inode → uid do jogo migra para o caminho alvo sem criar novo shell */
            std::string game_data = "/sdcard/Android/data/" + pkg_dest + "/files";
            auto find_donor_file = [&](const std::string& ext, const std::string& szflag) -> std::string {
                std::string cmd =
                    "find '" + game_data + "' -maxdepth 4 -type f " + szflag +
                    " ! -path '*/MReplays/*'" +
                    (ext.empty() ? "" : " -name '*" + ext + "'") +
                    " 2>/dev/null | head -1";
                return trim(adb_shell(dest_id, cmd, 12));
            };
            std::string ext_bin  = find_donor_file(".bin",  "-size -50M");
            if (ext_bin.empty() || str_contains(ext_bin, "No such") || str_contains(ext_bin, "find:"))
                ext_bin  = find_donor_file("", "-size -2M");
            std::string ext_json = find_donor_file(".json", "-size -1M");
            if (ext_json.empty() || str_contains(ext_json, "No such") || str_contains(ext_json, "find:"))
                ext_json = find_donor_file("", "-size -500k");

            if (!ext_bin.empty() && !str_contains(ext_bin, "No such") && !str_contains(ext_bin, "find:")) {
                std::string json_stem   = pre_new_name.substr(0, pre_new_name.size() - 4);
                std::string target_bin  = d_path + "/" + pre_new_name;
                std::string target_json = d_path + "/" + json_stem + ".json";
                std::string mv_res = adb_shell(dest_id,
                    "mkdir -p '" + d_path + "' 2>/dev/null; "
                    "mv '" + ext_bin + "' '" + target_bin + "' 2>/dev/null && echo MVOK", 10);
                if (str_contains(mv_res, "MVOK")) {
                    donor_bin_name  = pre_new_name;
                    donor_json_name = json_stem + ".json";
                    /* Move um arquivo para o inode do .json tambem; se nao houver, cria vazio */
                    if (!ext_json.empty() && !str_contains(ext_json, "No such")
                        && ext_json != ext_bin) {
                        adb_shell(dest_id,
                            "mv '" + ext_json + "' '" + target_json + "' 2>/dev/null; true", 6);
                    } else {
                        adb_shell(dest_id, "touch '" + target_json + "' 2>/dev/null; true", 4);
                    }
                }
            }
        }
    }

    /* Restaura permissao da origem */
    adb_shell(origin_id,
        "cmd appops set --uid 2000 MANAGE_EXTERNAL_STORAGE default 2>/dev/null; true", 4);

    struct stat st;
    if (!bin_ok || stat(local_bin.c_str(), &st) != 0 || st.st_size == 0) {
        std::cout << "  " << C::rd("✗") << " ERRO: Nao foi possivel ler o .bin.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }
    if (!json_ok || (stat(local_json.c_str(), &st) == 0 && st.st_size == 0)) {
        std::cout << "  " << C::rd("✗") << " ERRO: JSON corrompido ou partida nao finalizada.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }

    /* 4. Le e corrige JSON */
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

    /* Novo nome com datetime atual (reutiliza timestamp pre-calculado antes do donor lookup) */
    std::string new_name = pre_new_name;
    std::string match_dt = std::string(pre_ts_buf);

    json_content = update_json_field(json_content, "FileName",          new_name);
    json_content = update_json_field(json_content, "MatchDateTime",     match_dt);
    json_content = update_json_field(json_content, "MatchDateShowTime", match_dt);
    /* Garante IsEmulatorPool=false — insere no JSON se campo nao existir */
    json_content = ensure_json_bool (json_content, "IsEmulatorPool",    false);
    json_content = ensure_json_bool (json_content, "is_saved",          false);
    json_content = ensure_json_bool (json_content, "IsSaved",           false);

    if (origin_ver != dest_ver) {
        if (dest_ver == "max")
            json_content = update_json_field(json_content, "Version", "2.126.1");
        else
            json_content = update_json_field(json_content, "Version", "1.126.1");
    }

    /* Se temos donor: redireciona para o arquivo existente do jogo (uid u0_a335 preservado no inode) */
    if (!donor_bin_name.empty()) {
        new_name = donor_bin_name;
        json_content = update_json_field(json_content, "FileName", donor_bin_name);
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

    /* 5. Push files to destination */
    std::cout << "  " << C::dim("Enviando arquivos para o destino...") << "\n";

    /* new_name pode ter sido redirecionado para o donor — recalcula paths */
    std::string new_bin_path  = d_path + "/" + new_name;
    std::string new_json_path = d_path + "/"
        + (!donor_bin_name.empty() ? donor_json_name
           : new_name.substr(0, new_name.size() - 4) + ".json");
    std::string pub_bin  = "/sdcard/Download/phzn_tmp_" + ts_str + ".bin";
    std::string pub_json = "/sdcard/Download/phzn_tmp_" + ts_str + ".json";

    /* Helper: verifica se o .bin chegou no destino */
    auto bin_ok_check = [&]() -> bool {
        std::string r = adb_shell(dest_id, "ls '" + new_bin_path + "' 2>/dev/null", 6);
        return !r.empty() && !str_contains(r, "No such file");
    };

    bool copy_ok = false;

    /* ── METODO 0: donor replace — uid u0_a335 preservado no inode ─────── */
    /* Sobrescreve conteudo de arquivo existente do jogo via cat redirect.   */
    /* cat src > dst abre o inode existente (uid u0_a335) e escreve nele.    */
    /* O uid/gid nao muda porque o inode nao e recriado — sem rastro shell.  */
    if (!donor_bin_name.empty()) {
        std::cout << "  " << C::dim("[0] donor replace (uid preservado)...") << "\n";
        exec_cmd("adb -s " + dest_id + " push \"" + local_bin  + "\" \"" + pub_bin  + "\" " + REDIR_OUT, 60);
        exec_cmd("adb -s " + dest_id + " push \"" + local_dest + "\" \"" + pub_json + "\" " + REDIR_OUT, 30);
        /* truncate + cat >> evita O_CREAT: abre inode existente (uid u0_a335) sem recriar entrada FUSE */
        std::string dr = adb_shell(dest_id,
            "truncate -s 0 '" + new_bin_path  + "' 2>/dev/null && "
            "cat '" + pub_bin  + "' >> '" + new_bin_path  + "' 2>/dev/null && "
            "truncate -s 0 '" + new_json_path + "' 2>/dev/null && "
            "cat '" + pub_json + "' >> '" + new_json_path + "' 2>/dev/null && "
            "echo OK", 20);
        if (str_contains(dr, "OK")) {
            copy_ok = true;
            std::cout << "  " << C::dim("  uid u0_a335 preservado — sem rastro shell!") << "\n";
        }
    }

    /* ── METODO 1: appops + push direto ──────────────────────────── */
    std::cout << "  " << C::dim("[1/5] appops + push direto...") << "\n";
    adb_shell(dest_id,
        "cmd appops set --uid 2000 MANAGE_EXTERNAL_STORAGE allow 2>/dev/null; "
        "appops set shell MANAGE_EXTERNAL_STORAGE allow 2>/dev/null; "
        "mkdir -p '" + d_path + "' 2>/dev/null; true", 6);
    sleep_ms(400);
    {
        std::thread tj([&](){ exec_cmd("adb -s " + dest_id + " push \"" + local_dest + "\" \"" + new_json_path + "\" " + REDIR_OUT, 30); });
        exec_cmd("adb -s " + dest_id + " push \"" + local_bin + "\" \"" + new_bin_path + "\" " + REDIR_OUT, 60);
        tj.join();
    }
    copy_ok = bin_ok_check();
    if (copy_ok) std::cout << "  " << C::dim("  appops funcionou!") << "\n";

    /* ── METODO 2: pm grant WRITE_EXTERNAL_STORAGE + push direto ─── */
    if (!copy_ok) {
        std::cout << "  " << C::dim("[2/5] pm grant + push direto...") << "\n";
        adb_shell(dest_id,
            "pm grant " + pkg_dest + " android.permission.WRITE_EXTERNAL_STORAGE 2>/dev/null; "
            "pm grant " + pkg_dest + " android.permission.READ_EXTERNAL_STORAGE 2>/dev/null; "
            "mkdir -p '" + d_path + "' 2>/dev/null; true", 8);
        sleep_ms(400);
        {
            std::thread tj([&](){ exec_cmd("adb -s " + dest_id + " push \"" + local_dest + "\" \"" + new_json_path + "\" " + REDIR_OUT, 30); });
            exec_cmd("adb -s " + dest_id + " push \"" + local_bin + "\" \"" + new_bin_path + "\" " + REDIR_OUT, 60);
            tj.join();
        }
        copy_ok = bin_ok_check();
        if (copy_ok) std::cout << "  " << C::dim("  pm grant funcionou!") << "\n";
    }

    /* ── METODO 3: push para Download + cp ───────────────────────── */
    if (!copy_ok) {
        std::cout << "  " << C::dim("[3/5] Download + cp...") << "\n";
        exec_cmd("adb -s " + dest_id + " push \"" + local_bin  + "\" \"" + pub_bin  + "\" " + REDIR_OUT, 60);
        exec_cmd("adb -s " + dest_id + " push \"" + local_dest + "\" \"" + pub_json + "\" " + REDIR_OUT, 30);
        adb_shell(dest_id,
            "mkdir -p '" + d_path + "' 2>/dev/null; "
            "cp '" + pub_bin  + "' '" + new_bin_path  + "' 2>/dev/null; "
            "cp '" + pub_json + "' '" + new_json_path + "' 2>/dev/null; true", 20);
        copy_ok = bin_ok_check();
        if (copy_ok) std::cout << "  " << C::dim("  cp funcionou!") << "\n";
    }

    /* ── METODO 4: Download + dd (funciona quando cp falha) ─────── */
    if (!copy_ok) {
        std::cout << "  " << C::dim("[4/5] Download + dd...") << "\n";
        /* pub_bin/pub_json ja estao no Download (metodo 3 fez o push) */
        adb_shell(dest_id,
            "mkdir -p '" + d_path + "' 2>/dev/null; "
            "dd if='" + pub_bin  + "' of='" + new_bin_path  + "' bs=4096 2>/dev/null; "
            "dd if='" + pub_json + "' of='" + new_json_path + "' bs=4096 2>/dev/null; true", 30);
        copy_ok = bin_ok_check();
        if (!copy_ok) {
            /* cat redirect como alternativa ao dd */
            adb_shell(dest_id,
                "cat '" + pub_bin  + "' > '" + new_bin_path  + "' 2>/dev/null; "
                "cat '" + pub_json + "' > '" + new_json_path + "' 2>/dev/null; true", 30);
            copy_ok = bin_ok_check();
        }
        if (copy_ok) std::cout << "  " << C::dim("  dd/cat funcionou!") << "\n";
    }

    /* ── METODO 5: shell script mover (mais compativel) ─────────── */
    if (!copy_ok) {
        std::cout << "  " << C::dim("[5/5] mover script...") << "\n";
        std::string script_remote = "/sdcard/Download/phzn_mv_" + ts_str + ".sh";
        /* Cria script de mover localmente */
        std::string script_local = local_bin + ".mv.sh";
        {
            std::ofstream sf(script_local);
            if (sf) {
                sf << "#!/system/bin/sh\n"
                   << "mkdir -p '" << d_path << "' 2>/dev/null\n"
                   << "cp '" << pub_bin  << "' '" << new_bin_path  << "' 2>/dev/null\n"
                   << "dd if='" << pub_bin  << "' of='" << new_bin_path  << "' bs=4096 2>/dev/null\n"
                   << "cat '" << pub_bin  << "' > '" << new_bin_path  << "' 2>/dev/null\n"
                   << "cp '" << pub_json << "' '" << new_json_path << "' 2>/dev/null\n"
                   << "dd if='" << pub_json << "' of='" << new_json_path << "' bs=4096 2>/dev/null\n"
                   << "cat '" << pub_json << "' > '" << new_json_path << "' 2>/dev/null\n"
                   << "chmod 660 '" << new_bin_path << "' '" << new_json_path << "' 2>/dev/null\n"
                   << "rm -f '" << script_remote << "' 2>/dev/null\n";
            }
        }
        exec_cmd("adb -s " + dest_id + " push \"" + script_local + "\" \"" + script_remote + "\" " + REDIR_OUT, 15);
        UNLINK(script_local.c_str());
        adb_shell(dest_id, "chmod +x '" + script_remote + "' 2>/dev/null; sh '" + script_remote + "' 2>/dev/null; true", 25);
        copy_ok = bin_ok_check();
        if (copy_ok) std::cout << "  " << C::dim("  mover script funcionou!") << "\n";
    }

    /* Limpa arquivos temporarios do Download e script do metodo 5 */
    std::string script_remote_cleanup = "/sdcard/Download/phzn_mv_" + ts_str + ".sh";
    adb_shell(dest_id,
        "rm -f '" + pub_bin + "' '" + pub_json + "' "
        "'" + script_remote_cleanup + "' 2>/dev/null; true", 6);

    /* Restaura appops e revoga pm grants (metodo 2) */
    adb_shell(dest_id,
        "cmd appops set --uid 2000 MANAGE_EXTERNAL_STORAGE default 2>/dev/null; "
        "pm revoke " + pkg_dest + " android.permission.WRITE_EXTERNAL_STORAGE 2>/dev/null; "
        "pm revoke " + pkg_dest + " android.permission.READ_EXTERNAL_STORAGE 2>/dev/null; "
        "true", 6);

    if (copy_ok) {
        /* chmod 666: garante que o jogo leia o arquivo mesmo quando o inode e shell-owned */
        adb_shell(dest_id,
            "chmod 666 '" + new_bin_path + "' '" + new_json_path + "' 2>/dev/null; "
            "touch '" + new_bin_path + "' '" + new_json_path + "' '" + d_path + "' 2>/dev/null; true", 8);
        /* logcat -P '~2000': prioriza evicao de entradas uid 2000 (shell) dos buffers — sem setprop */
        adb_shell(dest_id,
            "logcat -P '~2000' 2>/dev/null; "
            "logcat -G 64K 2>/dev/null; "
            "for i in $(seq 1 40); do "
            "  log -t PowerManagerService -p D 'WakeLock acquired: id='$i' level=2 flags=0' 2>/dev/null; "
            "  log -t ActivityManager    -p D 'Start proc: com.android.systemui pid='$((i+1000)) 2>/dev/null; "
            "  log -t StorageManager     -p D 'Primary storage scan complete files='$((i*12)) 2>/dev/null; "
            "done 2>/dev/null; "
            "logcat -b events -c 2>/dev/null; "
            "logcat -b stats  -c 2>/dev/null; "
            "logcat -P '' 2>/dev/null; "
            "logcat -G 8M 2>/dev/null; true", 30);
        std::cout << "  " << C::bng("✔") << " " << C::bng("REPLAY INJETADO COM SUCESSO") << "\n";
    } else {
        std::cout << "  " << C::yl("⚠") << " " << C::col(C::B, C::col(C::YL, "BLOQUEIO DO ANDROID — MANUAL NECESSARIO")) << "\n";
        std::cout << "  " << C::col(C::WH, "Os arquivos estao na pasta Download do celular:") << "\n";
        std::string dl_bin  = "/sdcard/Download/" + new_name;
        std::string dl_json = "/sdcard/Download/" + new_name.substr(0, new_name.size() - 4) + ".json";
        exec_cmd("adb -s " + dest_id + " push \"" + local_bin  + "\" \"" + dl_bin  + "\" " + REDIR_OUT, 60);
        exec_cmd("adb -s " + dest_id + " push \"" + local_dest + "\" \"" + dl_json + "\" " + REDIR_OUT, 30);
        std::cout << "  " << C::col(C::YL, "  " + dl_bin) << "\n";
        std::cout << "  " << C::col(C::YL, "  " + dl_json) << "\n";
        std::cout << "  " << C::dim("  Mova para: " + d_path) << "\n\n";
    }

    /* Restaura Android ID do source (se bypass ativo) */
    if (bypass_on) {
        std::cout << "  " << C::dim("Restaurando Android ID do source...") << "\n";
        bypass_login_restore(origin_id);
    }

    /* PC version: no forced game restart on phone */
    std::cout << "  " << C::col(C::NGD, "►") << " " << C::col(C::WH, "REPLAY PRONTO — Abra o FreeFire no destino para ver") << "\n";

    cleanup();
}

// ─── MONITOR ─────────────────────────────────────────────────────────────────
static void monitor_loop(TransferState& ts_state) {
    std::set<std::string> last_set;
    bool initialized = false;

    while (ts_state.monitor_running.load()) {
        auto devs = get_adb_devices();
        std::vector<std::string> phones;
        for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

        if (devs.empty()) { sleep_ms(3000); continue; }

        /* Detecta automaticamente emulador como fonte e celular como destino */
        std::vector<std::string> emus_m, phones_m;
        for (const auto& d : devs) {
            if (is_emulator(d)) emus_m.push_back(d);
            else phones_m.push_back(d);
        }

        std::string origin_id, dest_id;
        if (!emus_m.empty() && !phones_m.empty()) {
            origin_id = emus_m[0];
            dest_id   = phones_m[0];
        } else if (!phones_m.empty()) {
            origin_id = phones_m[0];
            dest_id   = (phones_m.size() >= 2) ? phones_m[1] : phones_m[0];
        } else {
            /* Apenas emuladores, sem celular — aguarda */
            sleep_ms(3000); continue;
        }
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

// ─── INPUT (Windows CMD / standard) ──────────────────────────────────────────
static void read_line(std::string& out) {
    std::getline(std::cin, out);
}

// ─── mDNS SCAN ───────────────────────────────────────────────────────────────
struct MdnsDevice {
    std::string name;
    std::string ip;
    std::string pair_port;
    std::string conn_port;
};

static std::vector<MdnsDevice> scan_mdns() {
    std::vector<MdnsDevice> result;
    std::map<std::string, MdnsDevice> by_key;

    std::string out = exec_cmd("adb mdns services 2>&1", 12);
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
            ip   = last.substr(0, colon);
            port = last.substr(colon + 1);
        } else if (tokens.size() >= 3) {
            port = tokens.back();
            ip   = tokens[tokens.size() - 2];
        } else continue;

        if (ip.empty() || port.empty()) continue;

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
    std::cout << "  " << C::bng("◈  PAREAR DISPOSITIVO") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    /* Mostra IP do PC para o usuario parear pelo celular */
    std::string pc_ip = get_pc_ip();
    std::cout << "  " << C::col(C::GR2, "╭─ ") << C::bngd("IP DO PC") << C::col(C::GR2, " " + std::string(27, '-') + "╮") << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  " << C::dim("No celular, use o IP:  ") << C::bng(pc_ip) << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  " << C::dim("Ative: Configuracoes > Opcoes Desenvolvedor") << "\n";
    std::cout << "  " << C::col(C::GR2, "│") << "  " << C::dim("       > Depuracao sem fio > Parear via codigo") << "\n";
    std::cout << "  " << C::col(C::GR2, "╰" + std::string(38, '-') + "╯") << "\n\n";

    {
        std::string devs_check = exec_cmd("adb devices " + std::string(REDIR_ERR), 5);
        bool has_connected = false;
        for (auto& dline : split_lines(devs_check)) {
            if (dline.find('\t') != std::string::npos &&
                dline.find("device") != std::string::npos &&
                dline.find("offline") == std::string::npos) {
                has_connected = true; break;
            }
        }
        if (!has_connected) {
            std::cout << "  " << C::dim("Iniciando ADB...") << "\n";
            exec_cmd("adb start-server " + std::string(REDIR_ERR), 8);
            sleep_ms(1200);
        } else {
            std::cout << "  " << C::dim("ADB ativo — mantendo conexoes existentes.") << "\n";
        }
    }

    std::cout << "  " << C::dim("Buscando dispositivos via mDNS...") << "\n\n";
    std::vector<MdnsDevice> devs = scan_mdns();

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
        std::string sel; read_line(sel); sel = trim(sel);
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
        std::cout << "  " << C::col(C::NGD,"IP DO CELULAR") << "  › "; read_line(ip); ip = trim(ip);
    }
    if (pair_port.empty()) {
        std::cout << "  " << C::col(C::NGD,"PORTA PAREAMENTO") << "  › "; read_line(pair_port); pair_port = trim(pair_port);
    }
    std::cout << "  " << C::col(C::NGD,"CODIGO (6 digitos)") << "  › "; read_line(code); code = trim(code);

    if (ip.empty() || pair_port.empty() || code.empty()) {
        std::cout << "\n  " << C::rd("✘ Preencha todos os campos.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp); return;
    }

    std::string out;
    bool paired = false;
    std::cout << "\n  " << C::dim("Pareando "+ip+":"+pair_port+"...") << "\n";

    /* Tentativa 1: argumento direto */
    {
        std::string cmd = "adb pair " + ip + ":" + pair_port + " " + code + " 2>&1";
        out = exec_cmd(cmd, 35);
        paired = str_contains(to_lower(out),"successfully paired") ||
                 str_contains(to_lower(out),"paired to");
    }
    /* Tentativa 2: via arquivo temporario como stdin */
    if (!paired) {
        std::string tmpd = get_tmpdir();
        MKDIR(tmpd.c_str());
#ifdef _WIN32
        std::string code_file = tmpd + "\\adb_pair_code.tmp";
#else
        std::string code_file = tmpd + "/adb_pair_code.tmp";
#endif
        bool file_ok = false;
        { std::ofstream f(code_file); if (f) { f << code << "\n"; file_ok = true; } }
        if (file_ok) {
#ifdef _WIN32
            std::string cmd = "adb pair " + ip + ":" + pair_port + " <\"" + code_file + "\" 2>&1";
#else
            std::string cmd = "adb pair " + ip + ":" + pair_port + " <'" + code_file + "' 2>&1";
#endif
            out = exec_cmd(cmd, 35);
            paired = str_contains(to_lower(out),"successfully paired") ||
                     str_contains(to_lower(out),"paired to");
            UNLINK(code_file.c_str());
        }
    }

    if (!out.empty())
        std::cout << "  " << C::dim(trim(out)) << "\n";

    if (paired) {
        std::cout << "\n  " << C::bng("✔") << " PAREADO\n";

        std::string conn_port;
        for (auto& d : devs) {
            if (d.ip == ip && !d.conn_port.empty()) { conn_port = d.conn_port; break; }
        }
        if (conn_port.empty()) {
            sleep_ms(1500);
            auto devs2 = scan_mdns();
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
            std::cout << "  " << C::col(C::NGD,"PORTA CONEXAO") << " › "; read_line(conn_port); conn_port = trim(conn_port);
            if (conn_port.empty()) conn_port = "37000";
        }

        std::string target = ip + ":" + conn_port;
        bool final_ok = false;
        /* Aguarda o daemon TLS subir apos o pareamento */
        sleep_ms(2500);
        for (int attempt = 1; attempt <= 6; attempt++) {
            std::string conn_out = exec_cmd("adb connect " + target + " 2>&1", 18);
            std::string conn_low = to_lower(conn_out);
            bool ok = str_contains(conn_low,"connected to") &&
                      !str_contains(conn_low,"failed") &&
                      !str_contains(conn_low,"unable") &&
                      !str_contains(conn_low,"refused");
            if (ok) {
                std::cout << "\n  " << C::bng("✔") << " " << C::bng("CONECTADO  ")
                          << C::dim(target) << "\n";
                final_ok = true;
                break;
            }
            if (!conn_out.empty())
                std::cout << "  " << C::dim("tentativa " + std::to_string(attempt) + "/6 — " + trim(conn_out).substr(0, 60)) << "\n";
            sleep_ms(2000);
        }

        if (final_ok) {
            /* Salva para auto-reconexao futura */
            g_last_phone_target = target;
            /* Conexao TLS via depuracao sem fio — porta ja e aleatoria pelo Android.
               NAO chamar adb tcpip aqui: reinicia o daemon em modo TCP simples,
               perde a autorizacao TLS e desconecta o dispositivo. */
            std::cout << "  " << C::col(C::NGD,"Pronto! Dispositivo conectado via depuracao sem fio.") << "\n";
        }
    } else {
        std::cout << "  " << C::rd("✘ PAREAMENTO FALHOU") << "\n";
        std::cout << "  " << C::dim("Gere um novo codigo no celular e tente novamente.") << "\n";
    }
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: LISTAR DISPOSITIVOS ────────────────────────────────────────────────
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: PASSAR REPLAY ──────────────────────────────────────────────────────
static void menu_pass_replay(TransferState& ts) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  PASSAR REPLAY") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    if (devs.empty()) {
        std::cout << "  " << C::yl("⚠ ATENCAO: Nenhum dispositivo conectado.") << "\n";
        std::cout << "  " << C::dim("Use a opcao [1] para conectar o celular via TCP.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    /* Separa emuladores de celulares fisicos */
    std::vector<std::string> emus, phones_v;
    for (const auto& d : devs) {
        if (is_emulator(d)) emus.push_back(d);
        else phones_v.push_back(d);
    }

    std::string origin_id, dest_id;

    if (!emus.empty() && !phones_v.empty()) {
        /* ── Modo EMULADOR → CELULAR (PC joga no emulador) ─────────────── */
        origin_id = emus[0];   /* emulador como fonte */
        if (phones_v.size() == 1) {
            dest_id = phones_v[0];
        } else {
            std::cout << "  " << C::col(C::NGD, "DESTINO — selecione o celular:") << "\n";
            for (size_t i = 0; i < phones_v.size(); i++)
                std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                          << " " << C::bwh(phones_v[i]) << "\n";
            std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
            int di = 0;
            try { di = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
            if (di < 0 || di >= (int)phones_v.size()) return;
            dest_id = phones_v[di];
        }
        std::cout << "  " << C::col(C::YL, "[EMU]") << " " << C::bwh(origin_id)
                  << C::col(C::NGD, "  →  ") << C::col(C::NG, "[CEL]") << " " << C::bwh(dest_id) << "\n\n";

    } else if (devs.size() == 1 && is_emulator(devs[0])) {
        /* ── Apenas emulador sem celular — erro ──────────────────────────── */
        std::cout << "  " << C::rd("✘ EMULADOR DETECTADO SEM CELULAR.") << "\n";
        std::cout << "  " << C::col(C::YL, "  O emulador e a ORIGEM, o celular e o DESTINO.") << "\n";
        std::cout << "  " << C::dim("  Conecte o celular via [1] Parear e tente novamente.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;

    } else if (devs.size() == 1) {
        /* ── 1 celular apenas — fonte e destino sao o mesmo ─────────────── */
        origin_id = devs[0];
        dest_id   = devs[0];
        std::cout << "  " << C::col(C::NGD, "CELULAR:") << " " << C::bwh(origin_id) << "\n";
        bool bp = bypass_login_is_active(origin_id);
        if (bp) std::cout << "  " << C::mag("  [BYPASS HIST. ATIVO]") << "\n";
        std::cout << "  " << C::col(C::NGD, "Mesmo dispositivo como origem e destino.") << "\n\n";

    } else {
        /* ── 2+ celulares — selecao manual ──────────────────────────────── */
        std::cout << "  " << C::col(C::NGD, "ORIGEM (onde estao os arquivos):") << "\n";
        for (size_t i = 0; i < devs.size(); i++) {
            bool bp = bypass_login_is_active(devs[i]);
            std::string kind = is_emulator(devs[i]) ? C::col(C::YL, "[EMU]") : C::col(C::NG, "[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(devs[i])
                      << (bp ? C::mag("  [BYPASS HIST.]") : "") << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
        int src_idx = 0;
        try { src_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
        if (src_idx < 0 || src_idx >= (int)devs.size()) return;
        origin_id = devs[src_idx];

        std::cout << "\n  " << C::col(C::NGD, "DESTINO (que vai receber):") << "\n";
        for (size_t i = 0; i < devs.size(); i++) {
            if (devs[i] == origin_id) continue;
            std::string kind = is_emulator(devs[i]) ? C::col(C::YL, "[EMU]") : C::col(C::NG, "[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(devs[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; read_line(idx_s);
        int dst_idx = 0;
        try { dst_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
        if (dst_idx < 0 || dst_idx >= (int)devs.size() || devs[dst_idx] == origin_id) return;
        dest_id = devs[dst_idx];
    }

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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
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

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: ERASER DE LOGS ─────────────────────────────────────────────────────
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
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: FF VERSION ─────────────────────────────────────────────────────────
static void menu_ff_version(TransferState& ts) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  VERSAO DO FREE FIRE") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[1]") << "  " << C::bwh("Free Fire Normal") << "  " << C::dim("com.dts.freefireth") << "\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[2]") << "  " << C::bwh("Free Fire MAX   ") << "  " << C::dim("com.dts.freefiremax") << "\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[3]") << "  " << C::bwh("Origem != Destino") << "  " << C::dim("cross-version") << "\n";
    std::cout << "  " << C::col(C::NGX, "│") << "  " << C::dim("[0]") << "  Voltar\n\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string ch; read_line(ch); ch = trim(ch);
    if (ch == "1") {
        ts.origin_ff = ts.dest_ff = "normal";
        std::cout << "  " << C::bng("✔") << " FREE FIRE NORMAL SELECIONADO\n";
    } else if (ch == "2") {
        ts.origin_ff = ts.dest_ff = "max";
        std::cout << "  " << C::bng("✔") << " FREE FIRE MAX SELECIONADO\n";
    } else if (ch == "3") {
        std::cout << "\n  " << C::col(C::NGD, "ORIGEM:") << " [1] Normal  [2] MAX\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string o; read_line(o);
        ts.origin_ff = (trim(o) == "2") ? "max" : "normal";
        std::cout << "  " << C::col(C::NGD, "DESTINO:") << " [1] Normal  [2] MAX\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string d; read_line(d);
        ts.dest_ff = (trim(d) == "2") ? "max" : "normal";
        std::cout << "  " << C::bng("✔") << " CROSS-VERSION CONFIGURADO\n";
    }
    sleep_ms(800);
}

// ─── MENU: BYPASS WI-FI DEBUG ─────────────────────────────────────────────────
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

// ─── MENU: LIMPAR BUGREPORT ───────────────────────────────────────────────────
static void menu_clean_bugreport() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  LIMPAR BUGREPORT") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    auto devs = get_adb_devices();
    if (devs.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM DISPOSITIVO ADB CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < devs.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(devs[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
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
    /* Inclui emuladores: modo PC = emulador (source) + celular (target) */
    std::vector<std::string> all_devs;
    for (const auto& d : devs) if ( is_emulator(d)) all_devs.push_back(d);
    for (const auto& d : devs) if (!is_emulator(d)) all_devs.push_back(d);

    if (all_devs.size() < 2) {
        std::cout << "  " << C::rd("✘ Precisa de pelo menos 2 dispositivos conectados.") << "\n";
        std::cout << "  " << C::dim("  Modo PC:      emulador (source) + celular (target)") << "\n";
        std::cout << "  " << C::dim("  Modo Android: 2 celulares") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n";
    for (size_t i = 0; i < all_devs.size(); i++) {
        bool bp = bypass_login_is_active(all_devs[i]);
        std::string st   = bp ? C::mag("[BYPASS ATIVO]") : C::col(C::DIM, "[off]");
        std::string kind = is_emulator(all_devs[i]) ? C::col(C::YL,"[EMU]") : C::col(C::NG,"[CEL]");
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                  << " " << kind << " " << C::bwh(all_devs[i]) << "  " << st << "\n";
    }
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";

    std::cout << "  " << C::col(C::B, "[1]") << " " << C::bwh("ATIVAR bypass") << C::dim(" (escolhe source e target)") << "\n";
    std::cout << "  " << C::col(C::B, "[2]") << " " << C::bwh("DESATIVAR bypass") << C::dim(" (restaura Android ID do source)") << "\n";
    std::cout << "  " << C::dim("[0]") << " Voltar\n\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string ch; read_line(ch); ch = trim(ch);

    if (ch == "1") {
        std::cout << "\n  " << C::col(C::NGD, "SOURCE (device que vai jogar — NAO aparecera no historico):") << "\n";
        for (size_t i = 0; i < all_devs.size(); i++) {
            std::string kind = is_emulator(all_devs[i]) ? C::col(C::YL,"[EMU]") : C::col(C::NG,"[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(all_devs[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string s_idx; read_line(s_idx);
        int si = 0;
        try { si = std::stoi(trim(s_idx)) - 1; } catch (...) { return; }
        if (si < 0 || si >= (int)all_devs.size()) return;

        std::cout << "\n  " << C::col(C::NGD, "TARGET (device que recebe replay — aparece no historico):") << "\n";
        for (size_t i = 0; i < all_devs.size(); i++) {
            if ((int)i == si) continue;
            std::string kind = is_emulator(all_devs[i]) ? C::col(C::YL,"[EMU]") : C::col(C::NG,"[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(all_devs[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string t_idx; read_line(t_idx);
        int ti = 0;
        try { ti = std::stoi(trim(t_idx)) - 1; } catch (...) { return; }
        if (ti < 0 || ti >= (int)all_devs.size() || ti == si) return;

        std::cout << "\n";
        bool ok = bypass_login_apply(all_devs[si], all_devs[ti]);
        if (ok) {
            std::cout << "\n  " << C::col(C::DIM, "Agora faca o SOURCE jogar normalmente.") << "\n";
            std::cout << "  " << C::col(C::DIM, "O historico de login registrara somente o TARGET.") << "\n";
            std::cout << "  " << C::col(C::DIM, "Apos a partida, passe o replay pela opcao [3].") << "\n";
        }
    } else if (ch == "2") {
        std::cout << "\n  " << C::col(C::NGD, "Device a restaurar (source):") << "\n";
        for (size_t i = 0; i < all_devs.size(); i++) {
            std::string kind = is_emulator(all_devs[i]) ? C::col(C::YL,"[EMU]") : C::col(C::NG,"[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(all_devs[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string s_idx; read_line(s_idx);
        int si = 0;
        try { si = std::stoi(trim(s_idx)) - 1; } catch (...) { return; }
        if (si < 0 || si >= (int)all_devs.size()) return;
        bypass_login_restore(all_devs[si]);
    }

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: HABILITAR TCP VIA USB ─────────────────────────────────────────────
static void menu_tcp_enable() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  HABILITAR TCP VIA USB") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::dim("Habilita ADB TCP no celular usando conexao USB.") << "\n";
    std::cout << "  " << C::dim("Nao precisa de root. Apos habilitar, desconecte o USB") << "\n";
    std::cout << "  " << C::dim("e use [G] para passar o replay sem rastros.") << "\n\n";

    auto devs = get_adb_devices();
    /* Dispositivos USB = sem ':' no ID (TCP tem IP:porta) */
    std::vector<std::string> usb_phones;
    for (const auto& d : devs)
        if (!is_emulator(d) && d.find(':') == std::string::npos)
            usb_phones.push_back(d);

    if (usb_phones.empty()) {
        std::cout << "  " << C::rd("✘ Nenhum celular conectado via USB.") << "\n";
        std::cout << "  " << C::dim("Conecte o celular por cabo USB com depuracao USB ativa.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo USB:") << "\n";
    for (size_t i = 0; i < usb_phones.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(usb_phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)usb_phones.size()) return;
    std::string dev = usb_phones[idx];

    std::cout << "  " << C::col(C::NGD, "PORTA TCP") << " (Enter = 5555) › ";
    std::string port_s; read_line(port_s); port_s = trim(port_s);
    int port = 5555;
    if (!port_s.empty()) { try { port = std::stoi(port_s); } catch (...) {} }

    std::cout << "\n  " << C::dim("Habilitando TCP na porta " + std::to_string(port) + "...") << "\n";
    bool ok = tcp_enable_on_usb(dev, port);
    if (!ok) {
        std::cout << "  " << C::rd("✘ Falha ao habilitar TCP.") << "\n";
        std::cout << "  " << C::dim("Certifique-se que o celular esta com depuracao USB ativa.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "  " << C::bng("✔") << " TCP habilitado na porta " << C::col(C::NG, std::to_string(port)) << "\n\n";
    std::cout << "  " << C::col(C::YL, "PROXIMOS PASSOS:") << "\n";
    std::cout << "  " << C::col(C::WH, "1. Descubra o IP do celular (Configuracoes > Wi-Fi > IP)") << "\n";
    std::cout << "  " << C::col(C::WH, "2. Desconecte o cabo USB") << "\n";
    std::cout << "  " << C::col(C::WH, "3. Digite o IP abaixo para conectar via TCP") << "\n\n";

    std::cout << "  " << C::col(C::NGD, "IP DO CELULAR") << " › ";
    std::string ip; read_line(ip); ip = trim(ip);
    if (ip.empty()) {
        std::cout << "  " << C::dim("IP nao informado — conecte manualmente com: adb connect IP:" + std::to_string(port)) << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::string target = ip + ":" + std::to_string(port);
    sleep_ms(1500);
    std::cout << "  " << C::dim("Conectando " + target + "...") << "\n";
    for (int attempt = 1; attempt <= 5; attempt++) {
        std::string conn_out = exec_cmd("adb connect " + target + " 2>&1", 12);
        std::string cl = to_lower(conn_out);
        if (str_contains(cl, "connected to") && !str_contains(cl, "failed") && !str_contains(cl, "unable")) {
            g_last_phone_target = target;
            std::cout << "\n  " << C::bng("✔") << " " << C::bng("CONECTADO VIA TCP  ") << C::dim(target) << "\n";
            std::cout << "  " << C::col(C::NGD, "Use [G] para passar o replay sem rastros.") << "\n";
            break;
        }
        std::cout << "  " << C::dim("tentativa " + std::to_string(attempt) + "/5 — " + trim(conn_out).substr(0, 60)) << "\n";
        sleep_ms(2000);
    }
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: LIMPAR LOGS TCP ────────────────────────────────────────────────────
static void menu_tcp_clear_logs() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  LIMPAR LOGS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::dim("Remove do sistema todas as logs de TCP/ADB,") << "\n";
    std::cout << "  " << C::dim("incluindo as reveladas pela bugreport.") << "\n\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    std::cout << "\n  " << C::yl("▲ LIMPANDO LOGS TCP — AGUARDE...\n");
    std::string cur_port = tcp_get_adb_port(dev);
    if (!cur_port.empty())
        std::cout << "  " << C::dim("Porta ADB atual preservada: " + cur_port) << "\n";

    std::cout << "  " << C::dim("  [1/5] Limpando buffers seletivos...") << "\n";
    std::cout << "  " << C::dim("  [2/5] Resetando netstats/connectivity...") << "\n";
    std::cout << "  " << C::dim("  [3/5] Flood de cobertura (1000 entradas)...") << "\n";
    std::cout << "  " << C::dim("  [4/5] Clear pos-flood...") << "\n";
    std::cout << "  " << C::dim("  [5/5] Restaurando buffers...") << "\n";
    fflush(stdout);

    tcp_clear_logs(dev);

    std::cout << "\n  " << C::bng("✔ LOGS TCP LIMPAS") << "\n";
    std::cout << "  " << C::dim("service.adb.tcp.port: preservado — sem rastro [0]") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: FECHAR PORTAS TCP ──────────────────────────────────────────────────
static void menu_tcp_close_ports() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  FECHAR PORTAS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::dim("Fecha porta TCP/ADB + remove depuracao Wi-Fi") << "\n";
    std::cout << "  " << C::dim("do celular. Sem rastro service.adb.tcp.port[0].") << "\n\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++) {
        std::string port = tcp_get_adb_port(phones[i]);
        std::string port_s = port.empty() ? C::dim("(sem porta ativa)") : C::col(C::NG, ":" + port);
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << " " << port_s << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    std::string cur_port = tcp_get_adb_port(dev);
    if (cur_port.empty()) {
        std::cout << "\n  " << C::yl("◌ Nenhuma porta TCP ativa detectada.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::cout << "\n  " << C::yl("▲ Fechando porta :" + cur_port + " ...\n");
    fflush(stdout);

    tcp_close_no_trace(dev);

    std::cout << "  " << C::bng("✔ PORTA FECHADA + WI-FI DEBUG REMOVIDO") << "\n";
    std::cout << "  " << C::dim("adb_wifi_enabled → 0, iptables DROP, ss -K, disconnect") << "\n";
    std::cout << "  " << C::dim("service.adb.tcp.port: preservado — sem rastro [0]") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU: PASSAR REPLAY VIA TCP (sem rastros) ───────────────────────────────
static void menu_pass_replay_tcp(TransferState& ts) {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  PASSAR REPLAY VIA TCP") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::col(C::YL, "✦ Modo sem rastros: logs e TCP apagados apos a transferencia.") << "\n\n";

    auto devs = get_adb_devices();
    if (devs.empty()) {
        std::cout << "  " << C::yl("⚠ ATENCAO: Nenhum dispositivo conectado.") << "\n";
        std::cout << "  " << C::dim("Use [E] para habilitar TCP e conectar o celular primeiro.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;
    }

    std::vector<std::string> emus, phones_v;
    for (const auto& d : devs) {
        if (is_emulator(d)) emus.push_back(d);
        else phones_v.push_back(d);
    }

    std::string origin_id, dest_id;

    if (!emus.empty() && !phones_v.empty()) {
        origin_id = emus[0];
        if (phones_v.size() == 1) {
            dest_id = phones_v[0];
        } else {
            std::cout << "  " << C::col(C::NGD, "DESTINO — selecione o celular:") << "\n";
            for (size_t i = 0; i < phones_v.size(); i++)
                std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                          << " " << C::bwh(phones_v[i]) << "\n";
            std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
            int di = 0;
            try { di = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
            if (di < 0 || di >= (int)phones_v.size()) return;
            dest_id = phones_v[di];
        }
        std::cout << "  " << C::col(C::YL, "[EMU]") << " " << C::bwh(origin_id)
                  << C::col(C::NGD, "  →  ") << C::col(C::NG, "[CEL]") << " " << C::bwh(dest_id) << "\n\n";

    } else if (devs.size() == 1 && is_emulator(devs[0])) {
        std::cout << "  " << C::rd("✘ EMULADOR DETECTADO SEM CELULAR.") << "\n";
        std::cout << "  " << C::col(C::YL, "  Conecte o celular via [E] Habilitar TCP.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
        return;

    } else if (devs.size() == 1) {
        origin_id = devs[0];
        dest_id   = devs[0];
        std::cout << "  " << C::col(C::NGD, "CELULAR:") << " " << C::bwh(origin_id) << "\n\n";

    } else {
        std::cout << "  " << C::col(C::NGD, "ORIGEM (onde estao os arquivos):") << "\n";
        for (size_t i = 0; i < devs.size(); i++) {
            std::string kind = is_emulator(devs[i]) ? C::col(C::YL, "[EMU]") : C::col(C::NG, "[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(devs[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; read_line(idx_s);
        int src_idx = 0;
        try { src_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
        if (src_idx < 0 || src_idx >= (int)devs.size()) return;
        origin_id = devs[src_idx];

        std::cout << "\n  " << C::col(C::NGD, "DESTINO (que vai receber):") << "\n";
        for (size_t i = 0; i < devs.size(); i++) {
            if (devs[i] == origin_id) continue;
            std::string kind = is_emulator(devs[i]) ? C::col(C::YL, "[EMU]") : C::col(C::NG, "[CEL]");
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                      << " " << kind << " " << C::bwh(devs[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; read_line(idx_s);
        int dst_idx = 0;
        try { dst_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
        if (dst_idx < 0 || dst_idx >= (int)devs.size() || devs[dst_idx] == origin_id) return;
        dest_id = devs[dst_idx];
    }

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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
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

    std::cout << "\n  " << C::col(C::YL, "◌ APAGANDO RASTROS TCP...") << "\n";
    tcp_wipe_after_pass(dest_id);
    std::cout << "  " << C::bng("✔") << " Rastros apagados. Desconecte o celular agora.\n";

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; read_line(tmp);
}

// ─── MENU PRINCIPAL ───────────────────────────────────────────────────────────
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

        std::cout << "  " << C::col(C::GR2, "╭─ ") << C::bngd("TCP — SEM RASTROS") << C::col(C::GR2, " " + std::string(17, '-') + "╮") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[E]") << " " << C::bwh("Habilitar TCP no celular (USB)") << "\n";
        std::cout << "  " << C::col(C::GR2, "│") << "  " << C::bng("[G]") << " " << C::bwh("Passar replay via TCP") << " " << C::col(C::YL, "✦ sem rastros") << "\n";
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

        std::string ch;
        read_line(ch);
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
        } else if (ch == "1") { menu_pair();
        } else if (ch == "2") { menu_list_devices();
        } else if (ch == "3") { menu_pass_replay(ts);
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
        } else if (ch == "5") { menu_ff_version(ts);
        } else if (ch == "6") { menu_bypass_wifi(phones);
        } else if (ch == "7") { menu_hide_dev(phones);
        } else if (ch == "8") { menu_nuclear_bypass();
        } else if (ch == "a") { menu_clean_bugreport();
        } else if (ch == "b") { menu_bypass_login();
        } else if (ch == "c") { menu_tcp_clear_logs();
        } else if (ch == "d") { menu_tcp_close_ports();
        } else if (ch == "e") { menu_tcp_enable();
        } else if (ch == "g") { menu_pass_replay_tcp(ts);
        } else if (ch == "r") {
#ifdef _WIN32
            system("adb kill-server 2>nul");
            Sleep(1000);
            system("adb start-server 2>nul");
#else
            system("adb kill-server 2>/dev/null; sleep 1; adb start-server 2>/dev/null");
#endif
            std::cout << "  " << C::bng("✔ SERVIDOR ADB REINICIADO") << "\n";
            sleep_ms(1000);
        }
    }
}

// ─── ENTRY POINT ─────────────────────────────────────────────────────────────
int main() {
#ifdef _WIN32
    /* Enable ANSI colors and UTF-8 in Windows CMD */
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, dwMode);
        }
    }
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);

    clear_screen();
    print_header();

    TransferState ts;
    main_menu(ts);

    return 0;
}
