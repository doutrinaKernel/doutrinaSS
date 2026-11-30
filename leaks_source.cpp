/*
 * LEAKS BYPASS — Free Fire Replay Passer
 * v2.0.0  |  doutrinaKernel  |  Termux ARM64
 *
 * Compile (Termux):
 *   clang++ -O2 -std=c++17 -o LeaksBypass leaks_source.cpp -lpthread
 *
 * Uso normal : LeaksBypass
 * Módulo priv: LeaksBypass --private   (mostra banner 5s, auto-deleta)
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <functional>

/* POSIX / Linux */
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <dirent.h>
#include <termios.h>

namespace fs = std::filesystem;

/* ================================================================
 * CONSTANTES
 * ================================================================ */
#define VERSION         "2.0.0"
#define PROXY_PORT      8765        /* porta do proxy HTTP local     */
#define FILE_PORT       8766        /* porta de transferência de arquivos */
#define SCAN_TIMEOUT_MS 400
#define MAX_CLIENTS     32
#define BUF_SIZE        65536

/* Free Fire — endpoints de autenticação (onde substituímos device_id) */
static const char * const FF_AUTH_HOSTS[] = {
    "loginext.garena.com",
    "login.garena.com",
    "account.garena.com",
    "ff.garena.com",
    "ffapi.garena.com",
    "auth.freefire.sg",
    "logingate.garena.com",
    NULL
};

/* Campos de device fingerprint que substituímos no corpo HTTP */
static const char * const DEVICE_ID_FIELDS[] = {
    "\"device_id\":",
    "\"deviceId\":",
    "\"device_fingerprint\":",
    "\"fingerprint\":",
    "\"openid\":",
    "device_id=",
    "deviceId=",
    NULL
};

/* ================================================================
 * CORES / TERMINAL
 * ================================================================ */
#define RST  "\033[0m"
#define RED  "\033[31m"
#define GRN  "\033[32m"
#define YEL  "\033[33m"
#define BLU  "\033[34m"
#define MAG  "\033[35m"
#define CYN  "\033[36m"
#define WHT  "\033[97m"
#define BOLD "\033[1m"
#define DIM  "\033[2m"

static void clear_screen() { printf("\033[H\033[2J"); fflush(stdout); }

static void print_banner()
{
    clear_screen();
    printf(BOLD CYN
    "  ██╗     ███████╗ █████╗ ██╗  ██╗███████╗\n"
    "  ██║     ██╔════╝██╔══██╗██║ ██╔╝██╔════╝\n"
    "  ██║     █████╗  ███████║█████╔╝ ███████╗\n"
    "  ██║     ██╔══╝  ██╔══██║██╔═██╗ ╚════██║\n"
    "  ███████╗███████╗██║  ██║██║  ██╗███████║\n"
    "  ╚══════╝╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝\n"
    RST);
    printf(BOLD WHT
    "  ██████╗ ██╗   ██╗██████╗  █████╗ ███████╗███████╗\n"
    "  ██╔══██╗╚██╗ ██╔╝██╔══██╗██╔══██╗██╔════╝██╔════╝\n"
    "  ██████╔╝ ╚████╔╝ ██████╔╝███████║███████╗███████╗\n"
    "  ██╔══██╗  ╚██╔╝  ██╔═══╝ ██╔══██║╚════██║╚════██║\n"
    "  ██████╔╝   ██║   ██║     ██║  ██║███████║███████║\n"
    "  ╚═════╝    ╚═╝   ╚═╝     ╚═╝  ╚═╝╚══════╝╚══════╝\n"
    RST);
    printf(DIM CYN "  ─────────────────────────────────────────────────────\n" RST);
    printf(BOLD "  " GRN "v" VERSION WHT "  |  doutrinaKernel  |  Free Fire Replay Passer\n" RST);
    printf(DIM CYN "  ─────────────────────────────────────────────────────\n\n" RST);
}

/* ================================================================
 * ESTRUTURAS DE DADOS
 * ================================================================ */
struct DeviceInfo {
    std::string ip;
    std::string hostname;
    bool        bypass_login   = false; /* bypass histórico de login */
    bool        is_source      = false; /* este device jogou         */
    bool        is_target      = false; /* este device recebe replay */
    std::string target_device_id;       /* fingerprint do target (para substituição) */
    int         last_seen_sec  = 0;
};

struct Config {
    std::vector<DeviceInfo> devices;
    std::string             replay_dir;      /* onde estão os .json/.bin */
    std::string             save_dir;        /* onde salvar no target    */
    std::mutex              mtx;
    std::atomic<bool>       proxy_running{false};
    std::atomic<bool>       server_running{false};
    std::string             local_ip;
};

static Config g_cfg;

/* ================================================================
 * HELPERS: rede
 * ================================================================ */
static std::string get_local_ip()
{
    struct ifaddrs *ifas = nullptr, *p;
    std::string     best;

    if (getifaddrs(&ifas) != 0)
        return "127.0.0.1";

    for (p = ifas; p; p = p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET)
            continue;
        std::string name = p->ifa_name ? p->ifa_name : "";
        if (name == "lo")
            continue;
        char buf[INET_ADDRSTRLEN] = {};
        inet_ntop(AF_INET,
            &((struct sockaddr_in *)p->ifa_addr)->sin_addr,
            buf, sizeof(buf));
        best = buf;
        /* prefere wlan/wifi */
        if (name.find("wlan") != std::string::npos ||
            name.find("wifi") != std::string::npos)
            break;
    }

    freeifaddrs(ifas);
    return best.empty() ? "127.0.0.1" : best;
}

static std::string get_subnet_prefix(const std::string &ip)
{
    auto pos = ip.rfind('.');
    if (pos == std::string::npos) return "192.168.1.";
    return ip.substr(0, pos + 1);
}

/* ping simples via TCP connect com timeout */
static bool host_alive(const std::string &ip, int port = 7777, int timeout_ms = 400)
{
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (fd < 0) return false;

    struct sockaddr_in sa {};
    sa.sin_family = AF_INET;
    sa.sin_port   = htons((uint16_t)port);
    inet_pton(AF_INET, ip.c_str(), &sa.sin_addr);

    connect(fd, (struct sockaddr *)&sa, sizeof(sa));

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    struct timeval tv { 0, timeout_ms * 1000 };
    int r = select(fd + 1, nullptr, &fds, nullptr, &tv);
    close(fd);
    return r > 0;
}

static std::string resolve_hostname(const std::string &ip)
{
    struct sockaddr_in sa {};
    sa.sin_family = AF_INET;
    inet_pton(AF_INET, ip.c_str(), &sa.sin_addr);
    char host[NI_MAXHOST] = {};
    if (getnameinfo((struct sockaddr *)&sa, sizeof(sa),
                    host, sizeof(host), nullptr, 0, NI_NAMEREQD) == 0)
        return host;
    return ip;
}

/* ================================================================
 * SCAN DE REDE
 * ================================================================ */
static std::vector<std::string> scan_subnet(const std::string &prefix,
                                             bool verbose = true)
{
    std::vector<std::string> found;
    std::mutex               found_mtx;
    std::vector<std::thread> threads;

    if (verbose) {
        printf("  " YEL "Escaneando %s0/24..." RST "\n", prefix.c_str());
        fflush(stdout);
    }

    for (int i = 1; i <= 254; i++) {
        std::string ip = prefix + std::to_string(i);
        threads.emplace_back([ip, &found, &found_mtx]() {
            if (host_alive(ip, 80, SCAN_TIMEOUT_MS) ||
                host_alive(ip, 443, SCAN_TIMEOUT_MS) ||
                host_alive(ip, 7777, SCAN_TIMEOUT_MS) ||
                host_alive(ip, 8765, SCAN_TIMEOUT_MS)) {
                std::lock_guard<std::mutex> lk(found_mtx);
                found.push_back(ip);
            }
        });
    }

    for (auto &t : threads) t.join();
    std::sort(found.begin(), found.end());
    return found;
}

/* ================================================================
 * PROXY HTTP — bypass histórico de login
 * ================================================================ */

static bool is_ff_auth_host(const std::string &host)
{
    for (int i = 0; FF_AUTH_HOSTS[i]; i++) {
        if (host.find(FF_AUTH_HOSTS[i]) != std::string::npos)
            return true;
    }
    return false;
}

/*
 * Substitui o valor de device_id/fingerprint no corpo HTTP.
 * Preserva o tamanho do JSON (padding com zeros se necessário) para
 * não quebrar Content-Length.
 */
static std::string replace_device_id(const std::string &body,
                                      const std::string &fake_id)
{
    std::string out = body;

    for (int i = 0; DEVICE_ID_FIELDS[i]; i++) {
        std::string field = DEVICE_ID_FIELDS[i];
        size_t pos = 0;

        while ((pos = out.find(field, pos)) != std::string::npos) {
            pos += field.size();

            /* pula espaços e aspas de abertura */
            while (pos < out.size() && (out[pos] == ' ' || out[pos] == '"'))
                pos++;

            /* encontra fim do valor */
            size_t val_start = pos;
            char   end_char  = (out[pos - 1] == '"') ? '"' : '\0';
            size_t val_end   = val_start;

            if (end_char == '"') {
                val_end = out.find('"', val_start);
            } else {
                while (val_end < out.size() &&
                       out[val_end] != '&' && out[val_end] != ',' &&
                       out[val_end] != '}' && out[val_end] != '\n')
                    val_end++;
            }

            if (val_end == std::string::npos) break;

            std::string orig = out.substr(val_start, val_end - val_start);
            std::string repl = fake_id;

            /* padding para mesmo tamanho */
            if (repl.size() < orig.size())
                repl.append(orig.size() - repl.size(), '0');
            else if (repl.size() > orig.size())
                repl = repl.substr(0, orig.size());

            out.replace(val_start, orig.size(), repl);
        }
    }

    return out;
}

/* Extrai header HTTP de uma string */
static std::string extract_header(const std::string &req, const std::string &key)
{
    std::string lower_key = key;
    std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);
    std::string lower_req = req;
    std::transform(lower_req.begin(), lower_req.end(), lower_req.begin(), ::tolower);

    auto pos = lower_req.find(lower_key + ":");
    if (pos == std::string::npos) return {};

    pos += key.size() + 1;
    while (pos < req.size() && req[pos] == ' ') pos++;
    auto end = req.find("\r\n", pos);
    if (end == std::string::npos) end = req.size();
    return req.substr(pos, end - pos);
}

/* Thread de proxy por cliente */
static void proxy_client_thread(int client_fd, std::string client_ip)
{
    /* verifica se este IP tem bypass ativo */
    bool bypass = false;
    std::string fake_device_id;

    {
        std::lock_guard<std::mutex> lk(g_cfg.mtx);
        for (auto &d : g_cfg.devices) {
            if (d.ip == client_ip && d.bypass_login) {
                bypass          = true;
                fake_device_id  = d.target_device_id;
                break;
            }
        }
    }

    char buf[BUF_SIZE];
    int  n = recv(client_fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { close(client_fd); return; }
    buf[n] = '\0';

    std::string request(buf, (size_t)n);

    /* extrai host de destino */
    std::string host = extract_header(request, "Host");
    if (host.empty()) { close(client_fd); return; }

    /* porta */
    uint16_t dst_port = 80;
    auto colon = host.rfind(':');
    if (colon != std::string::npos) {
        dst_port = (uint16_t)std::stoi(host.substr(colon + 1));
        host     = host.substr(0, colon);
    }

    /* se bypass ativo e host de auth do FF → modifica device_id */
    if (bypass && is_ff_auth_host(host)) {
        auto hdr_end = request.find("\r\n\r\n");
        if (hdr_end != std::string::npos) {
            std::string headers = request.substr(0, hdr_end + 4);
            std::string body    = request.substr(hdr_end + 4);
            body    = replace_device_id(body, fake_device_id);
            request = headers + body;

            /* atualiza Content-Length se presente */
            auto cl_pos = request.find("Content-Length:");
            if (cl_pos != std::string::npos) {
                auto cl_end = request.find("\r\n", cl_pos);
                if (cl_end != std::string::npos) {
                    std::string new_cl = "Content-Length: " +
                                         std::to_string(body.size());
                    request.replace(cl_pos, cl_end - cl_pos, new_cl);
                }
            }
        }
    }

    /* conecta ao servidor real */
    struct addrinfo hints {}, *res;
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    std::string port_str = std::to_string(dst_port);

    if (getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0) {
        close(client_fd);
        return;
    }

    int srv_fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (srv_fd < 0 || connect(srv_fd, res->ai_addr, res->ai_addrlen) < 0) {
        freeaddrinfo(res);
        close(client_fd);
        if (srv_fd >= 0) close(srv_fd);
        return;
    }
    freeaddrinfo(res);

    /* envia requisição (possivelmente modificada) */
    send(srv_fd, request.data(), request.size(), 0);

    /* relay bidirecional */
    while (true) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(client_fd, &fds);
        FD_SET(srv_fd, &fds);
        int maxfd = std::max(client_fd, srv_fd) + 1;
        struct timeval tv { 30, 0 };
        int r = select(maxfd, &fds, nullptr, nullptr, &tv);
        if (r <= 0) break;

        if (FD_ISSET(client_fd, &fds)) {
            int nb = recv(client_fd, buf, sizeof(buf), 0);
            if (nb <= 0) break;
            send(srv_fd, buf, (size_t)nb, 0);
        }
        if (FD_ISSET(srv_fd, &fds)) {
            int nb = recv(srv_fd, buf, sizeof(buf), 0);
            if (nb <= 0) break;
            send(client_fd, buf, (size_t)nb, 0);
        }
    }

    close(srv_fd);
    close(client_fd);
}

/* Thread principal do proxy HTTP */
static void proxy_server_thread()
{
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) return;

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in sa {};
    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = INADDR_ANY;
    sa.sin_port        = htons(PROXY_PORT);

    if (bind(srv, (struct sockaddr *)&sa, sizeof(sa)) < 0 ||
        listen(srv, MAX_CLIENTS) < 0) {
        close(srv);
        return;
    }

    g_cfg.proxy_running = true;

    while (g_cfg.proxy_running) {
        struct sockaddr_in cli_sa {};
        socklen_t cli_len = sizeof(cli_sa);
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(srv, &fds);
        struct timeval tv { 1, 0 };
        if (select(srv + 1, &fds, nullptr, nullptr, &tv) <= 0) continue;

        int cli = accept(srv, (struct sockaddr *)&cli_sa, &cli_len);
        if (cli < 0) continue;

        std::string client_ip = inet_ntoa(cli_sa.sin_addr);
        std::thread(proxy_client_thread, cli, client_ip).detach();
    }

    close(srv);
}

/* ================================================================
 * SERVIDOR DE TRANSFERÊNCIA DE ARQUIVOS (JSON + BIN)
 * ================================================================ */

/* envia um arquivo para socket */
static bool send_file(int fd, const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;

    uintmax_t sz = fs::file_size(path);
    std::string name = fs::path(path).filename().string();

    /* protocolo simples: name_len(4) + name + size(8) + data */
    uint32_t nlen = htonl((uint32_t)name.size());
    send(fd, &nlen, 4, 0);
    send(fd, name.data(), name.size(), 0);
    uint64_t fsz = htobe64(sz);
    send(fd, &fsz, 8, 0);

    char buf[65536];
    uintmax_t sent = 0;
    while (sent < sz) {
        f.read(buf, std::min((uintmax_t)sizeof(buf), sz - sent));
        std::streamsize rd = f.gcount();
        if (rd <= 0) break;
        send(fd, buf, (size_t)rd, 0);
        sent += (uintmax_t)rd;
    }
    return sent == sz;
}

/* recebe um arquivo de socket */
static bool recv_file(int fd, const std::string &save_dir)
{
    uint32_t nlen = 0;
    if (recv(fd, &nlen, 4, MSG_WAITALL) != 4) return false;
    nlen = ntohl(nlen);
    if (nlen == 0 || nlen > 4096) return false;

    std::string name(nlen, '\0');
    if (recv(fd, &name[0], nlen, MSG_WAITALL) != (int)nlen) return false;

    uint64_t fsz = 0;
    if (recv(fd, &fsz, 8, MSG_WAITALL) != 8) return false;
    fsz = be64toh(fsz);
    if (fsz == 0 || fsz > 500ULL * 1024 * 1024) return false;

    fs::create_directories(save_dir);
    std::string out_path = save_dir + "/" + name;
    std::ofstream f(out_path, std::ios::binary);
    if (!f) return false;

    char buf[65536];
    uint64_t recvd = 0;
    while (recvd < fsz) {
        uint64_t to_recv = std::min((uint64_t)sizeof(buf), fsz - recvd);
        int r = recv(fd, buf, (size_t)to_recv, 0);
        if (r <= 0) break;
        f.write(buf, r);
        recvd += (uint64_t)r;
    }
    f.close();
    return recvd == fsz;
}

/* envia todos os arquivos JSON + BIN de um diretório */
static void send_replay_files(int fd, const std::string &dir)
{
    uint32_t count = 0;
    std::vector<std::string> files;

    for (auto &entry : fs::directory_iterator(dir)) {
        auto ext = entry.path().extension().string();
        if (ext == ".json" || ext == ".bin" || ext == ".pb")
            files.push_back(entry.path().string());
    }

    count = htonl((uint32_t)files.size());
    send(fd, &count, 4, 0);

    for (auto &f : files) {
        bool ok = send_file(fd, f);
        printf("  " GRN "→ " RST "%s  [%s]\n",
               fs::path(f).filename().c_str(), ok ? GRN "OK" RST : RED "FAIL" RST);
    }
}

/* servidor que aguarda conexão do target e envia replay */
static void file_server_thread(std::string dir)
{
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) return;

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in sa {};
    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = INADDR_ANY;
    sa.sin_port        = htons(FILE_PORT);

    if (bind(srv, (struct sockaddr *)&sa, sizeof(sa)) < 0 ||
        listen(srv, 4) < 0) {
        close(srv);
        return;
    }

    printf("  " YEL "Aguardando conexão do target na porta " WHT "%d" RST "...\n",
           FILE_PORT);
    fflush(stdout);

    g_cfg.server_running = true;
    struct sockaddr_in cli {};
    socklen_t len = sizeof(cli);
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(srv, &fds);
    struct timeval tv { 60, 0 };
    if (select(srv + 1, &fds, nullptr, nullptr, &tv) > 0) {
        int cli_fd = accept(srv, (struct sockaddr *)&cli, &len);
        if (cli_fd >= 0) {
            printf("  " GRN "Target conectado: " WHT "%s\n" RST,
                   inet_ntoa(cli.sin_addr));
            send_replay_files(cli_fd, dir);
            close(cli_fd);
        }
    } else {
        printf("  " RED "Timeout: nenhum target conectou em 60s\n" RST);
    }

    g_cfg.server_running = false;
    close(srv);
}

/* cliente que conecta no source e recebe os arquivos */
static void receive_replay_files(const std::string &source_ip,
                                  const std::string &save_dir)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return; }

    struct sockaddr_in sa {};
    sa.sin_family = AF_INET;
    sa.sin_port   = htons(FILE_PORT);
    inet_pton(AF_INET, source_ip.c_str(), &sa.sin_addr);

    struct timeval tv { 30, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        printf("  " RED "Falha ao conectar em %s:%d: %s\n" RST,
               source_ip.c_str(), FILE_PORT, strerror(errno));
        close(fd);
        return;
    }

    uint32_t count = 0;
    if (recv(fd, &count, 4, MSG_WAITALL) != 4) {
        close(fd); return;
    }
    count = ntohl(count);
    printf("  " GRN "Recebendo %u arquivo(s) de replay...\n" RST, count);

    fs::create_directories(save_dir);
    for (uint32_t i = 0; i < count; i++) {
        bool ok = recv_file(fd, save_dir);
        printf("  " BLU "← " RST "arquivo %u/%u  [%s]\n", i + 1, count,
               ok ? GRN "OK" RST : RED "FAIL" RST);
    }

    close(fd);
    printf("  " GRN "Arquivos salvos em: " WHT "%s\n" RST, save_dir.c_str());
}

/* ================================================================
 * MENU: listar dispositivos
 * ================================================================ */
static void print_devices()
{
    std::lock_guard<std::mutex> lk(g_cfg.mtx);

    if (g_cfg.devices.empty()) {
        printf("  " DIM "Nenhum dispositivo cadastrado. Use [2] Escanear rede.\n" RST);
        return;
    }

    printf("  %-4s %-16s %-24s %-8s %-8s %-8s\n",
           "Nº", "IP", "Hostname", "Source", "Target", "Bypass");
    printf("  " DIM "──────────────────────────────────────────────────────────────\n" RST);

    int idx = 1;
    for (auto &d : g_cfg.devices) {
        printf("  " BOLD "%-4d" RST " " YEL "%-16s" RST " %-24s " GRN "%-8s" RST
               " " BLU "%-8s" RST " " MAG "%-8s" RST "\n",
               idx,
               d.ip.c_str(),
               d.hostname.empty() ? d.ip.c_str() : d.hostname.c_str(),
               d.is_source ? "SIM" : "não",
               d.is_target ? "SIM" : "não",
               d.bypass_login ? "ATIVO" : "off");
        idx++;
    }
}

/* ================================================================
 * INPUT HELPERS
 * ================================================================ */
static std::string read_line(const char *prompt)
{
    printf("  %s", prompt);
    fflush(stdout);
    std::string line;
    std::getline(std::cin, line);
    return line;
}

static int read_int(const char *prompt, int min_val, int max_val)
{
    for (;;) {
        std::string s = read_line(prompt);
        try {
            int v = std::stoi(s);
            if (v >= min_val && v <= max_val) return v;
        } catch (...) {}
        printf("  " RED "Valor inválido. Digite entre %d e %d.\n" RST, min_val, max_val);
    }
}

/* ================================================================
 * MENU PRINCIPAL
 * ================================================================ */
static void menu_scan_network()
{
    std::string prefix = get_subnet_prefix(g_cfg.local_ip);
    auto ips = scan_subnet(prefix);

    std::lock_guard<std::mutex> lk(g_cfg.mtx);
    g_cfg.devices.clear();

    printf("  " GRN "%zu dispositivo(s) encontrado(s):\n" RST, ips.size());

    for (auto &ip : ips) {
        if (ip == g_cfg.local_ip) continue; /* ignora este device */
        DeviceInfo d;
        d.ip       = ip;
        d.hostname = resolve_hostname(ip);
        g_cfg.devices.push_back(d);
        printf("  " YEL "  %-16s" RST " %s\n", ip.c_str(), d.hostname.c_str());
    }

    if (g_cfg.devices.empty()) {
        printf("  " RED "Nenhum dispositivo encontrado. Verifique o WiFi.\n" RST);
    }
}

static void menu_add_manual()
{
    std::string ip = read_line("IP do dispositivo: ");
    if (ip.empty()) return;

    std::lock_guard<std::mutex> lk(g_cfg.mtx);
    for (auto &d : g_cfg.devices) {
        if (d.ip == ip) {
            printf("  " YEL "IP já cadastrado.\n" RST);
            return;
        }
    }

    DeviceInfo d;
    d.ip       = ip;
    d.hostname = resolve_hostname(ip);
    g_cfg.devices.push_back(d);
    printf("  " GRN "Dispositivo adicionado: %s (%s)\n" RST,
           ip.c_str(), d.hostname.c_str());
}

static void menu_configure_device()
{
    if (g_cfg.devices.empty()) {
        printf("  " RED "Nenhum dispositivo cadastrado.\n" RST);
        return;
    }

    print_devices();
    int idx = read_int("\n  Número do dispositivo: ", 1,
                       (int)g_cfg.devices.size()) - 1;

    std::lock_guard<std::mutex> lk(g_cfg.mtx);
    DeviceInfo &d = g_cfg.devices[(size_t)idx];

    printf("\n  " BOLD "Configurando: " YEL "%s" RST " (%s)\n\n",
           d.ip.c_str(), d.hostname.c_str());
    printf("  [1] Marcar como SOURCE (device que jogou)   [atual: %s]\n",
           d.is_source ? GRN "SIM" RST : "não");
    printf("  [2] Marcar como TARGET (recebe replay)      [atual: %s]\n",
           d.is_target ? GRN "SIM" RST : "não");
    printf("  [3] Bypass histórico de login               [atual: %s]\n",
           d.bypass_login ? MAG "ATIVO" RST : "off");
    printf("  [4] Definir device_id do TARGET (para bypass)\n");
    printf("  [5] Voltar\n");

    int opt = read_int("\n  Opção: ", 1, 5);
    switch (opt) {
    case 1:
        d.is_source = !d.is_source;
        printf("  " GRN "Source: %s\n" RST, d.is_source ? "SIM" : "não");
        break;
    case 2:
        d.is_target = !d.is_target;
        printf("  " GRN "Target: %s\n" RST, d.is_target ? "SIM" : "não");
        break;
    case 3:
        d.bypass_login = !d.bypass_login;
        if (d.bypass_login && d.target_device_id.empty()) {
            printf("  " YEL "⚠ Defina o device_id do TARGET (opção 4) para bypass completo.\n" RST);
        }
        printf("  " MAG "Bypass histórico de login: %s\n" RST,
               d.bypass_login ? "ATIVO" : "DESATIVADO");
        if (d.bypass_login) {
            printf("  " DIM "→ Este device NÃO aparecerá no histórico de login do FreeFire\n" RST);
            printf("  " DIM "→ Configure o FreeFire para usar proxy: %s:%d\n" RST,
                   g_cfg.local_ip.c_str(), PROXY_PORT);
        }
        break;
    case 4: {
        lk.unlock(); /* evita deadlock no read_line */
        std::string did = read_line("Device ID do TARGET (fingerprint): ");
        lk.lock();
        d.target_device_id = did;
        printf("  " GRN "Device ID salvo.\n" RST);
        break;
    }
    default: break;
    }
}

static void menu_bypass_info()
{
    printf("\n");
    printf("  " BOLD MAG "═══════ BYPASS HISTÓRICO DE LOGIN ═══════\n" RST);
    printf("\n");
    printf("  " WHT "Como funciona:\n" RST);
    printf("  " DIM "O dispositivo SOURCE (que jogou de verdade) NÃO\n");
    printf("  aparece no histórico de login do Free Fire.\n");
    printf("  Somente o TARGET aparece no histórico.\n\n");
    printf("  Os arquivos JSON e BIN do replay são salvos normalmente.\n\n" RST);
    printf("  " WHT "Configuração necessária no SOURCE:\n" RST);
    printf("  " GRN "1." RST " Conecte o Source no mesmo WiFi deste Termux\n");
    printf("  " GRN "2." RST " Vá em Configurações Wi-Fi → Proxy Manual\n");
    printf("  " GRN "3." RST " Host: " YEL "%s" RST "\n", g_cfg.local_ip.c_str());
    printf("  " GRN "4." RST " Porta: " YEL "%d" RST "\n", PROXY_PORT);
    printf("  " GRN "5." RST " Ative o bypass para o IP do Source no menu [3]\n");
    printf("  " GRN "6." RST " O Source joga normalmente — histórico fica limpo\n");
    printf("\n");
    printf("  " WHT "Resultado:\n" RST);
    printf("  Source joga  → " GRN "JSON + BIN salvos" RST " → " GRN "NÃO aparece no histórico\n" RST);
    printf("  Target recebe replay → " GRN "aparece no histórico\n" RST);
    printf("\n");
    read_line("Pressione Enter para voltar... ");
}

static void menu_start_proxy()
{
    if (g_cfg.proxy_running) {
        printf("  " YEL "Proxy já está rodando na porta %d.\n" RST, PROXY_PORT);
        return;
    }

    std::thread(proxy_server_thread).detach();

    for (int i = 0; i < 20 && !g_cfg.proxy_running; i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

    if (g_cfg.proxy_running) {
        printf("  " GRN "✔ Proxy HTTP iniciado na porta " YEL "%d\n" RST, PROXY_PORT);
        printf("  " DIM "Configure o Source: proxy %s:%d\n" RST,
               g_cfg.local_ip.c_str(), PROXY_PORT);
    } else {
        printf("  " RED "Falha ao iniciar proxy. Verifique permissões.\n" RST);
    }
}

static void menu_send_replay()
{
    std::string src_dir = g_cfg.replay_dir;
    if (src_dir.empty()) {
        src_dir = read_line("Diretório dos replays (JSON/BIN): ");
        if (src_dir.empty()) return;
        g_cfg.replay_dir = src_dir;
    }

    if (!fs::exists(src_dir)) {
        printf("  " RED "Diretório não encontrado: %s\n" RST, src_dir.c_str());
        return;
    }

    std::thread(file_server_thread, src_dir).detach();
}

static void menu_receive_replay()
{
    /* encontra source */
    std::string source_ip;
    {
        std::lock_guard<std::mutex> lk(g_cfg.mtx);
        for (auto &d : g_cfg.devices) {
            if (d.is_source) { source_ip = d.ip; break; }
        }
    }

    if (source_ip.empty()) {
        source_ip = read_line("IP do dispositivo SOURCE: ");
        if (source_ip.empty()) return;
    }

    std::string save = g_cfg.save_dir;
    if (save.empty()) {
        save = read_line("Diretório para salvar (Enter = ./replays): ");
        if (save.empty()) save = "./replays";
        g_cfg.save_dir = save;
    }

    receive_replay_files(source_ip, save);
}

static void menu_set_dirs()
{
    printf("  Diretório atual dos replays (source): " YEL "%s" RST "\n",
           g_cfg.replay_dir.empty() ? "(não definido)" : g_cfg.replay_dir.c_str());
    printf("  Diretório atual de salvamento (target): " YEL "%s" RST "\n",
           g_cfg.save_dir.empty() ? "(não definido)" : g_cfg.save_dir.c_str());
    printf("\n");

    std::string s = read_line("Novo dir de replay (Enter = manter): ");
    if (!s.empty()) g_cfg.replay_dir = s;

    std::string t = read_line("Novo dir de salvamento (Enter = manter): ");
    if (!t.empty()) g_cfg.save_dir = t;

    printf("  " GRN "Configurado.\n" RST);
}

/* ================================================================
 * MODO PRIVADO: auto-deleta após 5 segundos
 * ================================================================ */
static void private_module_mode(const char *self_path)
{
    print_banner();
    printf("  " MAG BOLD "┌─────────────────────────────────────────┐\n");
    printf("  │        MÓDULO PRIVADO  LEAKS BYPASS     │\n");
    printf("  │   Iniciando em modo seguro...            │\n");
    printf("  └─────────────────────────────────────────┘\n" RST);
    printf("\n");

    for (int i = 5; i > 0; i--) {
        printf("  " YEL "Auto-deletando em " BOLD "%d" RST YEL " segundo%s..." RST "\r",
               i, i == 1 ? "" : "s");
        fflush(stdout);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    printf("\n  " GRN "Módulo ativado. Iniciando passador...\n\n" RST);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    /* deleta o próprio binário */
    if (self_path && unlink(self_path) == 0) {
        printf("  " DIM "Arquivo removido da home.\n\n" RST);
    }

    /* continua para o menu principal */
}

/* ================================================================
 * MAIN
 * ================================================================ */
int main(int argc, char *argv[])
{
    bool private_mode = false;
    std::string self_path;

    if (argc >= 1 && argv[0]) {
        char rp[4096] = {};
        if (realpath(argv[0], rp)) self_path = rp;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--private") == 0) private_mode = true;
    }

    signal(SIGPIPE, SIG_IGN);

    g_cfg.local_ip  = get_local_ip();
    g_cfg.replay_dir = "";
    g_cfg.save_dir   = "";

    if (private_mode) {
        private_module_mode(self_path.c_str());
    } else {
        print_banner();
    }

    printf("  " DIM "IP local: " YEL "%s\n" RST, g_cfg.local_ip.c_str());
    printf("  " DIM "Proxy:    " YEL "%s:%d\n\n" RST,
           g_cfg.local_ip.c_str(), PROXY_PORT);

    for (;;) {
        printf(BOLD CYN "  ╔══════════════════════════════════════════╗\n");
        printf("  ║          LEAKS BYPASS — MENU PRINCIPAL   ║\n");
        printf("  ╚══════════════════════════════════════════╝\n" RST);
        printf("\n");
        printf("  " GRN "[1]" RST " Escanear rede (descobrir dispositivos)\n");
        printf("  " GRN "[2]" RST " Adicionar IP manualmente\n");
        printf("  " GRN "[3]" RST " Configurar dispositivo (source/target/bypass)\n");
        printf("  " GRN "[4]" RST " Listar dispositivos\n");
        printf("  " MAG "[5]" RST " Iniciar Proxy HTTP (bypass histórico de login)\n");
        printf("  " MAG "[6]" RST " Como funciona o bypass? (info)\n");
        printf("  " BLU "[7]" RST " ENVIAR replay → target (server no source)\n");
        printf("  " BLU "[8]" RST " RECEBER replay ← source (cliente no target)\n");
        printf("  " YEL "[9]" RST " Configurar diretórios\n");
        printf("  " RED "[0]" RST " Sair\n");
        printf("\n");
        printf("  Status proxy: " "%s" "\n",
               g_cfg.proxy_running.load() ? GRN "RODANDO" RST : DIM "inativo" RST);
        printf("\n");

        int opt = read_int("  Opção: ", 0, 9);
        printf("\n");

        switch (opt) {
        case 1: menu_scan_network();     break;
        case 2: menu_add_manual();       break;
        case 3: menu_configure_device(); break;
        case 4: print_devices();         break;
        case 5: menu_start_proxy();      break;
        case 6: menu_bypass_info();      break;
        case 7: menu_send_replay();      break;
        case 8: menu_receive_replay();   break;
        case 9: menu_set_dirs();         break;
        case 0:
            g_cfg.proxy_running  = false;
            g_cfg.server_running = false;
            printf("  " DIM "Encerrando...\n" RST);
            return 0;
        }
        printf("\n");
    }
}
