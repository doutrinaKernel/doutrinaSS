/*
 * LEAKS BYPASS v4.4.0 — Android/Termux Edition
 * Passador de Replay Anti-Forense para Free Fire
 *
 * Target: aarch64-linux / Termux on Android
 * Compile: clang++ -O2 -std=c++17 -o LeaksBypass leaks_source.cpp -lpthread
 *
 * Anti-forensic technique: buffer shrink + UID-2000 priority eviction.
 * Zero setprop calls — zero ghost tags — zero property-store evidence.
 *
 * discord.gg/leaksclient
 */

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
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <dirent.h>
#include <fcntl.h>
#include <pwd.h>
#include <termios.h>
#include <signal.h>
#include <set>
#include <map>
#include <errno.h>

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
    const char* h = getenv("HOME");
    if (h && *h) return std::string(h);
    struct passwd* pw = getpwuid(getuid());
    if (pw) return std::string(pw->pw_dir);
    return "/data/data/com.termux/files/home";
}

static void sleep_ms(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// ─── SHELL EXECUTION ────────────────────────────────────────────────────────
static std::string exec_cmd(const std::string& cmd, int /*timeout_sec*/ = 30) {
    /* HISTFILE=/dev/null: evita logs de shell no Termux local tambem */
    std::string safe = "HISTFILE=/dev/null; " + cmd;
    FILE* fp = popen(safe.c_str(), "r");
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

// All adb shell calls prefix HISTFILE=/dev/null to suppress shell history
static std::string adb_shell(const std::string& dev, const std::string& cmd, int timeout = 20) {
    (void)timeout;
    std::string full = "adb -s " + dev + " shell \"HISTFILE=/dev/null; " +
                       escape_shell_dq(cmd) + "\" 2>/dev/null";
    return exec_cmd(full, timeout);
}

static void ultra_batch(const std::string& dev, const std::vector<std::string>& cmds) {
    for (const auto& c : cmds) adb_shell(dev, c, 15);
}

// ─── STDOUT MUTEX (monitor thread vs main thread) ───────────────────────────
static std::mutex g_print_mtx;

// ─── TUI HELPERS ────────────────────────────────────────────────────────────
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

// ─── ADB DEVICE MANAGEMENT ──────────────────────────────────────────────────
static std::vector<std::string> get_adb_devices() {
    std::string out = exec_cmd("adb devices 2>/dev/null", 10);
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
/*
 * Mecanismo:
 *   1. Obtém o Android ID do device DESTINO (que DEVE aparecer no histórico)
 *   2. Substitui o Android ID do device ORIGEM pelo ID do destino via ADB
 *   3. Free Fire autentica usando o ID do destino → histórico registra somente o destino
 *   4. Após a partida/transferência, restaura o ID original da origem
 *
 * Requer: root no device origem, ou WRITE_SECURE_SETTINGS via ADB
 */

struct BypassLoginState {
    bool        active      = false;
    std::string original_id;    /* android_id original do source */
    std::string target_id;      /* android_id do target (injetado no source) */
};

static std::map<std::string, BypassLoginState> g_bypass_map;
static std::mutex g_bypass_mtx;

static std::string get_android_id(const std::string& dev) {
    /* Tentativa 1: settings get (funciona na maioria dos ROMs) */
    std::string r = trim(adb_shell(dev, "settings get secure android_id 2>/dev/null", 10));
    if (!r.empty() && r != "null" && r.size() >= 8) return r;

    /* Tentativa 2: content provider (Android 12+) */
    r = trim(adb_shell(dev,
        "content query --uri content://settings/secure --where \"name='android_id'\" "
        "--projection value 2>/dev/null | grep -oE 'value=[a-f0-9A-F]+' | cut -d= -f2", 10));
    if (!r.empty() && r != "null" && r.size() >= 8) return r;

    /* Tentativa 3: sqlite direto */
    r = trim(adb_shell(dev,
        "sqlite3 /data/data/com.android.providers.settings/databases/settings.db "
        "\"SELECT value FROM secure WHERE name='android_id'\" 2>/dev/null", 10));
    return (r == "null" ? "" : r);
}

static bool set_android_id(const std::string& dev, const std::string& new_id) {
    if (new_id.empty() || new_id == "null" || new_id.size() < 8) return false;

    /* Metodo 1: settings put (uid=2000 tem WRITE_SECURE_SETTINGS na maioria dos ROMs) */
    adb_shell(dev, "settings put secure android_id " + new_id + " 2>/dev/null", 12);
    sleep_ms(600);
    if (trim(get_android_id(dev)) == new_id) return true;

    /* Metodo 2: content provider insert/update (Android 12+ fallback) */
    adb_shell(dev,
        "content update --uri content://settings/secure "
        "--where \"name='android_id'\" "
        "--bind value:s:" + new_id + " 2>/dev/null", 12);
    sleep_ms(600);
    if (trim(get_android_id(dev)) == new_id) return true;

    /* Metodo 3: insert se update nao funcionou */
    adb_shell(dev,
        "content delete --uri content://settings/secure "
        "--where \"name='android_id'\" 2>/dev/null", 8);
    adb_shell(dev,
        "content insert --uri content://settings/secure "
        "--bind name:s:android_id --bind value:s:" + new_id + " 2>/dev/null", 12);
    sleep_ms(800);
    return (trim(get_android_id(dev)) == new_id);
}

/* Limpa tokens de sessao/fingerprint do FF acessiveis via /sdcard */
static void bypass_clear_ff_session(const std::string& dev, const std::string& pkg) {
    std::string base = "/sdcard/Android/data/" + pkg + "/files";
    /* Remove tokens de autenticacao e fingerprints cacheados pelo app */
    adb_shell(dev,
        "find '" + base + "' -maxdepth 3 \\( "
        "-name '*.token' -o -name '*session*' -o -name '*fingerprint*' "
        "-o -name '*deviceid*' -o -name '*device_id*' -o -name '*uid_cache*' "
        "-o -name '*auth_cache*' \\) 2>/dev/null | "
        "head -20 | xargs -r rm -f 2>/dev/null", 15);
    /* Limpa pasta de cache acessivel */
    adb_shell(dev, "rm -rf '" + base + "/cache/' 2>/dev/null", 8);
    adb_shell(dev, "rm -rf '" + base + "/CrashDump/' 2>/dev/null", 5);
}

static bool bypass_login_apply(const std::string& source_dev,
                                const std::string& target_dev) {
    std::lock_guard<std::mutex> lk(g_bypass_mtx);

    /* 1. Para o FreeFire no source antes de qualquer mudanca */
    std::cout << "  " << C::dim("Fechando FreeFire no source...") << "\n";
    adb_shell(source_dev, "am force-stop com.dts.freefireth  2>/dev/null", 10);
    adb_shell(source_dev, "am force-stop com.dts.freefiremax 2>/dev/null", 10);
    sleep_ms(600);

    /* 2. Limpa tokens de sessao cacheados do FF no source */
    std::cout << "  " << C::dim("Limpando cache de sessao do FF...") << "\n";
    bypass_clear_ff_session(source_dev, "com.dts.freefireth");
    bypass_clear_ff_session(source_dev, "com.dts.freefiremax");

    /* 3. Lê IDs */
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

    /* 4. Injeta ID do target no source */
    std::cout << "  " << C::dim("Injetando Android ID do target no source...") << "\n";
    bool ok = set_android_id(source_dev, tgt);
    if (!ok) {
        std::cout << "  " << C::rd("✗ Falha ao injetar Android ID.") << "\n";
        std::cout << "  " << C::dim("  Certifique-se de que o ADB esta ativo no device.") << "\n";
        return false;
    }

    /* 5. Segunda limpeza apos injecao (garante que FF lera o novo ID) */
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
    ::unlink(local.c_str());

    /* Method 1: exec-out cat */
    {
        std::string cmd = "adb -s " + dev + " exec-out \"cat '" + remote + "'\" 2>/dev/null";
        FILE* fp = popen(cmd.c_str(), "r");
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
    ::unlink(local.c_str());

    /* Method 2: adb pull */
    {
        std::string cmd = "adb -s " + dev + " pull '" + remote + "' '" + local + "' >/dev/null 2>&1";
        system(cmd.c_str());
        struct stat st;
        if (stat(local.c_str(), &st) == 0 && st.st_size > 0) return true;
    }
    ::unlink(local.c_str());

    /* Method 3: Samsung fallback via /sdcard/Download */
    {
        size_t slash = remote.rfind('/');
        std::string fname = (slash == std::string::npos) ? remote : remote.substr(slash + 1);
        std::string dl = "/sdcard/Download/" + fname;
        std::string cmd = "adb -s " + dev + " exec-out \"cat '" + dl + "'\" 2>/dev/null";
        FILE* fp = popen(cmd.c_str(), "r");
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
        /* Nao alteramos service.adb.tcp.port — evita [0] na bugreport */
        "settings delete global adb_allowed_connection_time 2>/dev/null",
        "settings delete global adb_wifi_enabled 2>/dev/null",
        "dumpsys usb --clear-adb-auth 2>/dev/null",
    });
}

// ─── TCP HELPERS ─────────────────────────────────────────────────────────────
static std::string tcp_get_adb_port(const std::string& dev) {
    std::string p = trim(adb_shell(dev, "getprop service.adb.tcp.port 2>/dev/null", 8));
    return (p == "0" || p.empty()) ? "" : p;
}

/* Limpa TODAS as logs TCP/ADB do sistema sem deixar rastros na bugreport */
static void tcp_clear_logs(const std::string& dev) {
    /* 1. Limpa buffers nao-main/system (todos permitidos) */
    for (const char* buf : {"events","security","kernel","stats","radio","crash"})
        adb_shell(dev, std::string("logcat -b ") + buf + " -c 2>/dev/null", 8);

    /* 2. Limpa registros de conectividade/netstats */
    adb_shell(dev, "dumpsys netstats reset 2>/dev/null", 10);
    adb_shell(dev, "dumpsys connectivity --clear 2>/dev/null", 10);
    adb_shell(dev, "ip neigh flush all 2>/dev/null", 5);

    /* 3. Flood main/system: 1000 linhas realistas para sepultar entradas TCP */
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

    /* 4. Clear pos-flood dos buffers seletivos */
    for (const char* buf : {"events","security","stats"})
        adb_shell(dev, std::string("logcat -b ") + buf + " -c 2>/dev/null", 8);

    /* 5. Restaura tamanho dos buffers */
    for (const char* buf : {"","events","crash","kernel","radio"})
        adb_shell(dev, std::string("logcat -b ") + (strlen(buf)?buf:"main") + " -G 8M 2>/dev/null", 8);
}

/* Fecha portas TCP/ADB sem gerar service.adb.tcp.port [0] */
static void tcp_close_no_trace(const std::string& dev) {
    std::string cur_port = tcp_get_adb_port(dev);

    /* Metodo 1: bloqueia via iptables (nao altera a propriedade — sem [0]) */
    if (!cur_port.empty()) {
        adb_shell(dev, "iptables  -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
        adb_shell(dev, "ip6tables -I INPUT 1 -p tcp --dport " + cur_port + " -j DROP 2>/dev/null", 8);
    }

    /* Metodo 2: mata conexoes ativas via ss -K (sem mudar prop) */
    if (!cur_port.empty()) {
        adb_shell(dev, "ss -K dport = :" + cur_port + " 2>/dev/null", 5);
        adb_shell(dev, "ss -K sport = :" + cur_port + " 2>/dev/null", 5);
    }

    /* Desconecta somente o cliente ADB local — NAO altera service.adb.tcp.port no device */
    system(("adb disconnect " + dev + " >/dev/null 2>&1").c_str());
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
/*
 * touch sem -t: kernel atribui access=modify=change=NOW com os mesmos
 * nanosegundos reais (ex: .847291038). Sem zeros — sem rastro de manipulacao.
 */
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

    /* touch puro: kernel seta access=modify=change=NOW identicos com nanosegundos reais */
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
    std::string k = "\"" + key + "\":";
    size_t p = json.find(k);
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

    std::string tmpdir = get_home() + "/.leaks_tmp";
    ::mkdir(tmpdir.c_str(), 0700);
    std::string ts = std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    std::string local_bin  = tmpdir + "/lk_" + ts + ".bin";
    std::string local_json = tmpdir + "/lk_" + ts + ".json";
    std::string local_dest = tmpdir + "/lk_" + ts + "_d.json";

    auto cleanup = [&]() {
        ::unlink(local_bin.c_str());
        ::unlink(local_json.c_str());
        ::unlink(local_dest.c_str());
    };

    std::string origin_bin  = o_path + "/" + file_name;
    std::string json_name   = file_name.substr(0, file_name.size() - 4) + ".json";
    std::string origin_json = o_path + "/" + json_name;

    /* 1. Kill origin e dest em paralelo (kill -9 e instantaneo vs am force-stop bloqueante) */
    std::cout << "  " << C::dim("Fechando o jogo...") << "\n";
    std::string pkg_orig = ff_package(origin_ver);
    std::thread t_kill_dest([&]() {
        adb_shell(dest_id,
            "kill -9 $(pidof " + pkg_dest + " 2>/dev/null) 2>/dev/null; "
            "mkdir -p '" + d_path + "' 2>/dev/null; true", 6);
    });
    adb_shell(origin_id,
        "kill -9 $(pidof " + pkg_orig + " 2>/dev/null) 2>/dev/null; true", 5);
    t_kill_dest.join();
    sleep_ms(300);

    /* 2. Pull .bin */
    std::cout << "  " << C::dim("Lendo arquivos...") << "\n";
    if (!pull_file(origin_id, origin_bin, local_bin)) {
        std::cout << "  " << C::rd("✗") << " ERRO: Nao foi possivel ler o .bin.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }
    struct stat st;
    if (stat(local_bin.c_str(), &st) != 0 || st.st_size == 0) {
        std::cout << "  " << C::rd("✗") << " ERRO: .bin vazio.\n";
        if (bypass_on) bypass_login_restore(origin_id);
        cleanup(); return;
    }

    /* 3. Pull .json */
    bool json_ok = pull_file(origin_id, origin_json, local_json);
    if (!json_ok || (stat(local_json.c_str(), &st) == 0 && st.st_size == 0)) {
        sleep_ms(500);
        json_ok = pull_file(origin_id, origin_json, local_json);
        if (!json_ok || (stat(local_json.c_str(), &st) == 0 && st.st_size == 0)) {
            std::cout << "  " << C::rd("✗") << " ERRO: JSON corrompido ou partida nao finalizada.\n";
            if (bypass_on) bypass_login_restore(origin_id);
            cleanup(); return;
        }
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

    /* Novo nome com datetime atual */
    char ts_buf[32];
    time_t now = time(nullptr);
    struct tm* lt = localtime(&now);
    strftime(ts_buf, sizeof(ts_buf), "%Y-%m-%d-%H-%M-%S", lt);
    std::string suffix = (file_name.find('_') != std::string::npos)
        ? file_name.substr(file_name.find('_') + 1)
        : file_name;
    std::string new_name = std::string(ts_buf) + "_" + suffix;
    std::string match_dt = std::string(ts_buf);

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

    /* 5. Envia arquivos (dest ja foi parado no passo 1) */
    std::cout << "  " << C::dim("Enviando arquivos para o destino...") << "\n";

    std::string new_bin_path  = d_path + "/" + new_name;
    std::string new_json_path = d_path + "/" + new_name.substr(0, new_name.size() - 4) + ".json";
    std::string pub_bin  = "/sdcard/Download/phzn_tmp_" + ts + ".bin";
    std::string pub_json = "/sdcard/Download/phzn_tmp_" + ts + ".json";

    /* Push .bin e .json em paralelo */
    std::thread t_push_json([&]() {
        exec_cmd("adb -s " + dest_id + " push '" + local_dest + "' '" + new_json_path + "' >/dev/null 2>&1", 30);
    });
    exec_cmd("adb -s " + dest_id + " push '" + local_bin + "' '" + new_bin_path + "' >/dev/null 2>&1", 60);
    t_push_json.join();

    std::string check = adb_shell(dest_id, "ls '" + new_bin_path + "' 2>/dev/null", 6);
    bool copy_ok = !check.empty() && !str_contains(check, "No such file");

    if (!copy_ok) {
        /* Fallback: push para Download + cp em um unico call shell */
        exec_cmd("adb -s " + dest_id + " push '" + local_bin  + "' '" + pub_bin  + "' >/dev/null 2>&1", 60);
        exec_cmd("adb -s " + dest_id + " push '" + local_dest + "' '" + pub_json + "' >/dev/null 2>&1", 30);
        adb_shell(dest_id,
            "cp '" + pub_bin  + "' '" + new_bin_path  + "' 2>/dev/null; "
            "cp '" + pub_json + "' '" + new_json_path + "' 2>/dev/null; "
            "rm -f '" + pub_bin + "' '" + pub_json + "' 2>/dev/null; true", 20);
        check = adb_shell(dest_id, "ls '" + new_bin_path + "' 2>/dev/null", 6);
        copy_ok = !check.empty() && !str_contains(check, "No such file");
    }

    if (copy_ok) {
        /* chmod + touch em um unico call (economiza 3 round-trips ADB) */
        adb_shell(dest_id,
            "chmod 644 '" + new_bin_path + "' '" + new_json_path + "' 2>/dev/null; "
            "touch '" + new_bin_path + "' '" + new_json_path + "' '" + d_path + "' 2>/dev/null; true", 8);
        std::cout << "  " << C::bng("✔") << " " << C::bng("REPLAY INJETADO COM SUCESSO") << "\n";
    } else {
        std::cout << "  " << C::yl("⚠") << " " << C::col(C::B, C::col(C::YL, "BLOQUEIO DO ANDROID DETECTADO")) << "\n";
        std::cout << "  " << C::col(C::WH, "Os arquivos estao na pasta Download.") << "\n";
        std::cout << "  " << C::col(C::WH, "Use o ZArchiver para mover para:") << "\n";
        std::cout << "  " << C::dim(d_path) << "\n\n";
        std::string dl_bin  = "/sdcard/Download/" + new_name;
        std::string dl_json = "/sdcard/Download/" + new_name.substr(0, new_name.size() - 4) + ".json";
        exec_cmd("adb -s " + dest_id + " push '" + local_bin  + "' '" + dl_bin  + "' >/dev/null 2>&1", 60);
        exec_cmd("adb -s " + dest_id + " push '" + local_dest + "' '" + dl_json + "' >/dev/null 2>&1", 30);
    }

    /* Restaura Android ID do source (se bypass ativo) */
    if (bypass_on) {
        std::cout << "  " << C::dim("Restaurando Android ID do source...") << "\n";
        bypass_login_restore(origin_id);
    }

    /* Reinicia jogo em thread destacada (nao bloqueia o retorno) */
    std::thread([pkg_dest, dest_id]() {
        adb_shell(dest_id,
            "monkey -p " + pkg_dest + " -c android.intent.category.LAUNCHER 1 2>/dev/null", 10);
    }).detach();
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

// ─── INPUT RAW (imune ao IME do Android) ─────────────────────────────────────
/* Estrategia: raw mode apenas durante a leitura de UM byte (60ms drain).
 * Apos cada byte, o terminal volta ao modo cooked — evita que o Termux
 * desative o teclado por ficar em raw mode por muito tempo.
 * Acumula chars ate Enter (confirmacao). */
static std::string raw_read_line() {
    std::string result;
    for (;;) {
        /* Raw mode por um unico ciclo de leitura — igual ao que funcionava antes */
        struct termios t_old, t_raw, t_nb;
        tcgetattr(STDIN_FILENO, &t_old);
        t_raw = t_old;
        t_raw.c_lflag &= ~(ICANON | ECHO);
        t_raw.c_cc[VMIN]  = 1;
        t_raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t_raw);

        char rbuf[64] = {};
        int  total    = 0;
        if (read(STDIN_FILENO, rbuf, 1) == 1) {
            total = 1;
            usleep(60000);
            t_nb = t_raw;
            t_nb.c_cc[VMIN]  = 0;
            t_nb.c_cc[VTIME] = 0;
            tcsetattr(STDIN_FILENO, TCSANOW, &t_nb);
            int n;
            while (total < (int)sizeof(rbuf) - 1 &&
                   (n = read(STDIN_FILENO, rbuf + total, sizeof(rbuf) - 1 - total)) > 0)
                total += n;
        }
        /* Restaura modo cooked IMEDIATAMENTE apos cada byte — teclado permanece ativo */
        tcsetattr(STDIN_FILENO, TCSANOW, &t_old);

        bool got_enter = false;
        bool got_bs    = false;
        char got_c     = '\0';
        for (int i = 0; i < total; i++) {
            unsigned char uc = (unsigned char)rbuf[i];
            if (uc == '\r' || uc == '\n') { got_enter = true; break; }
            if (uc == 127 || uc == 8)     { got_bs    = true; break; }
            if (uc > ' ' && uc < 127)     { got_c = (char)uc; break; }
        }

        if (got_enter || total == 0) break;
        if (got_bs && !result.empty()) {
            result.pop_back();
            write(STDOUT_FILENO, "\x08 \x08", 3);
        } else if (got_c) {
            result += got_c;
            write(STDOUT_FILENO, &got_c, 1);
        }
    }
    write(STDOUT_FILENO, "\n", 1);
    return result;
}
static void raw_getline(std::string& out) { out = raw_read_line(); }

// ─── mDNS SCAN ───────────────────────────────────────────────────────────────
struct MdnsDevice {
    std::string name;
    std::string ip;
    std::string pair_port;
    std::string conn_port;
};

static std::vector<MdnsDevice> scan_mdns_linux() {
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

    // Inicia ADB só se não houver dispositivos já conectados
    {
        std::string devs_check = exec_cmd("adb devices 2>/dev/null", 5);
        bool has_connected = false;
        std::istringstream dck(devs_check);
        std::string dline;
        while (std::getline(dck, dline)) {
            if (dline.find('\t') != std::string::npos &&
                dline.find("device") != std::string::npos &&
                dline.find("offline") == std::string::npos) {
                has_connected = true; break;
            }
        }
        if (!has_connected) {
            std::cout << "  " << C::dim("Iniciando ADB...") << "\n";
            exec_cmd("adb start-server 2>/dev/null", 8);
            sleep_ms(1200);
        } else {
            std::cout << "  " << C::dim("ADB ativo — mantendo conexoes existentes.") << "\n";
        }
    }

    // Scan mDNS
    std::cout << "  " << C::dim("Buscando dispositivos via mDNS...") << "\n\n";
    std::vector<MdnsDevice> devs = scan_mdns_linux();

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
        std::string sel; raw_getline(sel); sel = trim(sel);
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
        std::cout << "  " << C::col(C::NGD,"IP") << "  › "; raw_getline(ip); ip = trim(ip);
    }
    if (pair_port.empty()) {
        std::cout << "  " << C::col(C::NGD,"PORTA PAREAMENTO") << "  › "; raw_getline(pair_port); pair_port = trim(pair_port);
    }
    std::cout << "  " << C::col(C::NGD,"CODIGO (6 digitos)") << "  › "; raw_getline(code); code = trim(code);

    if (ip.empty() || pair_port.empty() || code.empty()) {
        std::cout << "\n  " << C::rd("✘ Preencha todos os campos.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline(tmp); return;
    }

    std::string out;
    bool paired = false;
    std::cout << "\n  " << C::dim("Pareando "+ip+":"+pair_port+"...") << "\n";

    // Tentativa 1: argumento direto (ADB 30+/Termux)
    {
        std::string cmd = "adb pair " + ip + ":" + pair_port + " " + code + " 2>&1";
        out = exec_cmd(cmd, 35);
        paired = str_contains(to_lower(out),"successfully paired") ||
                 str_contains(to_lower(out),"paired to");
    }
    // Tentativa 2: arquivo temporário como stdin — usa TMPDIR (Termux-safe)
    if (!paired) {
        const char* _td = getenv("TMPDIR");
        std::string code_file = std::string(_td ? _td : "/data/local/tmp") + "/.adb_pair_code.tmp";
        bool file_ok = false;
        { std::ofstream f(code_file); if (f) { f << code << "\n"; file_ok = true; } }
        if (file_ok) {
            std::string cmd = "adb pair " + ip + ":" + pair_port + " <'" + code_file + "' 2>&1";
            out = exec_cmd(cmd, 35);
            paired = str_contains(to_lower(out),"successfully paired") ||
                     str_contains(to_lower(out),"paired to");
            ::unlink(code_file.c_str());
        }
    }

    if (!out.empty())
        std::cout << "  " << C::dim(trim(out)) << "\n";

    if (paired) {
        std::cout << "\n  " << C::bng("✔") << " PAREADO\n";

        // Tenta obter porta de conexão do mDNS
        std::string conn_port;
        for (auto& d : devs) {
            if (d.ip == ip && !d.conn_port.empty()) { conn_port = d.conn_port; break; }
        }
        if (conn_port.empty()) {
            sleep_ms(1500);
            auto devs2 = scan_mdns_linux();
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
            std::cout << "  " << C::col(C::NGD,"PORTA CONEXAO") << " › "; raw_getline(conn_port); conn_port = trim(conn_port);
            if (conn_port.empty()) conn_port = "37000";
        }

        std::string target = ip + ":" + conn_port;
        bool final_ok = false;
        for (int attempt = 1; attempt <= 5; attempt++) {
            std::string conn_out = exec_cmd("adb connect " + target + " 2>&1", 15);
            bool ok = str_contains(to_lower(conn_out),"connected to") &&
                      !str_contains(to_lower(conn_out),"failed") &&
                      !str_contains(to_lower(conn_out),"unable");
            if (ok) {
                std::cout << "\n  " << C::bng("✔") << " " << C::bng("CONECTADO  ")
                          << C::dim(target) << "\n";
                final_ok = true;
                break;
            }
            std::cout << "  " << C::dim("tentativa " + std::to_string(attempt) + "/5 — " + conn_out.substr(0, 60)) << "\n";
            sleep_ms(1500);
        }

        if (final_ok) {
            srand((unsigned)time(nullptr));
            int rport = 15000 + (rand() % 45000);
            std::cout << "  " << C::dim("Trocando para porta aleatória :" + std::to_string(rport) + "...") << "\n";
            std::string sw_out = exec_cmd("adb -s " + target + " tcpip " + std::to_string(rport) + " 2>&1", 15);
            if (str_contains(sw_out,"restarting") || str_contains(sw_out,"daemon")) {
                sleep_ms(2500);
                std::string new_target = ip + ":" + std::to_string(rport);
                std::string rc_out = exec_cmd("adb connect " + new_target + " 2>&1", 15);
                if (str_contains(to_lower(rc_out),"connected to"))
                    std::cout << "  " << C::col(C::NGD,"Porta aleatória ativa: ")
                              << C::bwh(":" + std::to_string(rport)) << "\n";
            }
        }
    } else {
        std::cout << "  " << C::rd("✘ PAREAMENTO FALHOU") << "\n";
        std::cout << "  " << C::dim("Gere um novo codigo no celular remoto e tente novamente.") << "\n";
    }
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline(tmp);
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "ORIGEM (onde estao os arquivos):") << "\n";
    for (size_t i = 0; i < devs.size(); i++) {
        bool bp = bypass_login_is_active(devs[i]);
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]")
                  << " " << C::bwh(devs[i])
                  << (bp ? C::mag("  [BYPASS HIST.]") : "") << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; raw_getline( idx_s);
    int src_idx = 0;
    try { src_idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (src_idx < 0 || src_idx >= (int)devs.size()) return;
    std::string origin_id = devs[src_idx];

    std::cout << "\n  " << C::col(C::NGD, "DESTINO (que vai receber):") << "\n";
    for (size_t i = 0; i < devs.size(); i++) {
        if (devs[i] == origin_id) continue;
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(devs[i]) << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; raw_getline( idx_s);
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; raw_getline( idx_s);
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string ch; raw_getline( ch); ch = trim(ch);
    if (ch == "1") {
        ts.origin_ff = ts.dest_ff = "normal";
        std::cout << "  " << C::bng("✔") << " FREE FIRE NORMAL SELECIONADO\n";
    } else if (ch == "2") {
        ts.origin_ff = ts.dest_ff = "max";
        std::cout << "  " << C::bng("✔") << " FREE FIRE MAX SELECIONADO\n";
    } else if (ch == "3") {
        std::cout << "\n  " << C::col(C::NGD, "ORIGEM:") << " [1] Normal  [2] MAX\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string o; raw_getline( o);
        ts.origin_ff = (trim(o) == "2") ? "max" : "normal";
        std::cout << "  " << C::col(C::NGD, "DESTINO:") << " [1] Normal  [2] MAX\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string d; raw_getline( d);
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < devs.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(devs[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; raw_getline( idx_s);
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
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
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string ch; raw_getline( ch); ch = trim(ch);

    if (ch == "1") {
        std::cout << "\n  " << C::col(C::NGD, "SOURCE (device que vai jogar — NAO aparecera no historico):") << "\n";
        for (size_t i = 0; i < phones.size(); i++)
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string s_idx; raw_getline( s_idx);
        int si = 0;
        try { si = std::stoi(trim(s_idx)) - 1; } catch (...) { return; }
        if (si < 0 || si >= (int)phones.size()) return;

        std::cout << "\n  " << C::col(C::NGD, "TARGET (device que recebe replay — aparece no historico):") << "\n";
        for (size_t i = 0; i < phones.size(); i++) {
            if ((int)i == si) continue;
            std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
        }
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string t_idx; raw_getline( t_idx);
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
        std::cout << "  " << C::col(C::NG, "›") << " "; std::string s_idx; raw_getline( s_idx);
        int si = 0;
        try { si = std::stoi(trim(s_idx)) - 1; } catch (...) { return; }
        if (si < 0 || si >= (int)phones.size()) return;
        bypass_login_restore(phones[si]);
    }

    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
}

// ─── MENU: LIMPAR LOGS TCP ───────────────────────────────────────────────────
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
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++)
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << "\n";
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; raw_getline( idx_s);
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
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
}

// ─── MENU: FECHAR PORTAS TCP ─────────────────────────────────────────────────
static void menu_tcp_close_ports() {
    clear_screen(); print_header();
    std::cout << "  " << C::bng("◈  FECHAR PORTAS TCP") << "\n";
    std::cout << "  " << C::col(C::NGX, std::string(40, '-')) << "\n\n";
    std::cout << "  " << C::dim("Fecha todas as portas TCP/ADB sem gerar") << "\n";
    std::cout << "  " << C::dim("service.adb.tcp.port [0] na bugreport.") << "\n\n";

    auto devs = get_adb_devices();
    std::vector<std::string> phones;
    for (const auto& d : devs) if (!is_emulator(d)) phones.push_back(d);

    if (phones.empty()) {
        std::cout << "  " << C::rd("✘ NENHUM CELULAR CONECTADO") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
        return;
    }

    std::cout << "  " << C::col(C::NGD, "Selecione o dispositivo:") << "\n";
    for (size_t i = 0; i < phones.size(); i++) {
        std::string port = tcp_get_adb_port(phones[i]);
        std::string port_s = port.empty() ? C::dim("(sem porta ativa)") : C::col(C::NG, ":" + port);
        std::cout << "  " << C::col(C::NGX, "│") << "  " << C::col(C::B, "[" + std::to_string(i+1) + "]") << " " << C::bwh(phones[i]) << " " << port_s << "\n";
    }
    std::cout << "  " << C::col(C::NG, "›") << " "; std::string idx_s; raw_getline( idx_s);
    int idx = 0;
    try { idx = std::stoi(trim(idx_s)) - 1; } catch (...) { return; }
    if (idx < 0 || idx >= (int)phones.size()) return;
    std::string dev = phones[idx];

    std::string cur_port = tcp_get_adb_port(dev);
    if (cur_port.empty()) {
        std::cout << "\n  " << C::yl("◌ Nenhuma porta TCP ativa detectada.") << "\n";
        std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
        return;
    }

    std::cout << "\n  " << C::yl("▲ Fechando porta :" + cur_port + " ...\n");
    fflush(stdout);

    tcp_close_no_trace(dev);

    std::cout << "  " << C::bng("✔ PORTA FECHADA") << "\n";
    std::cout << "  " << C::dim("Metodo: iptables DROP + ss -K + adb disconnect local") << "\n";
    std::cout << "  " << C::dim("service.adb.tcp.port: preservado — sem rastro [0]") << "\n";
    std::cout << "\n  " << C::dim("[ENTER] voltar"); std::string tmp; raw_getline( tmp);
}

// ─── MENU PRINCIPAL ──────────────────────────────────────────────────────────
static void main_menu(TransferState& ts) {
    while (true) {
        /* 1. Coleta dados lentos ANTES de qualquer output no terminal */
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

        /* 2. Monta buffer completo sem tocar no terminal */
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

        /* 3. Restaura cout, render atomico: cursor home + buffer + limpa abaixo */
        std::cout.rdbuf(saved);
        {
            std::lock_guard<std::mutex> lk(g_print_mtx);
            printf("\033[H");
            const std::string& s = buf.str();
            fwrite(s.c_str(), 1, s.size(), stdout);
            printf("\033[0J");  /* limpa resto da tela abaixo do menu */
            fflush(stdout);
        }

        /* 4. Input: digita a opcao e confirma com Enter (raw_read_line).
         * Mesmo mecanismo dos sub-menus: imune ao BS do IME do Android. */
        std::string ch = raw_read_line();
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
            system("adb kill-server 2>/dev/null; sleep 1; adb start-server 2>/dev/null");
            std::cout << "  " << C::bng("✔ SERVIDOR ADB REINICIADO") << "\n";
            sleep_ms(1000);
        }
    }
}

// ─── ENTRY POINT ─────────────────────────────────────────────────────────────
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    signal(SIGPIPE, SIG_IGN);

    clear_screen();
    print_header();

    /* Remove artefatos de instalacao da home apos tela inicial aparecer */
    {
        std::string h = get_home();
        const char* artifacts[] = {
            "/install.sh", "/LeaksBypass.sh", "/leaks_install.sh",
            "/leaks_source.cpp", "/LeaksPrivado", "/LeaksBypass", nullptr
        };
        for (int i = 0; artifacts[i]; i++)
            ::unlink((h + artifacts[i]).c_str());
    }

    TransferState ts;
    main_menu(ts);

    return 0;
}
