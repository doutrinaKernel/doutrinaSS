#!/usr/bin/env bash
# LeaksBypass — instalador Android/Termux

NG='\033[38;2;0;255;80m'
NGD='\033[38;2;0;200;60m'
NGX='\033[38;2;0;140;40m'
DIM='\033[2m'
B='\033[1m'
RD='\033[38;2;255;80;80m'
YL='\033[38;2;200;255;100m'
R='\033[0m'

clear
printf "${B}${NG}"
cat << 'EOF'
  ██╗     ███████╗ █████╗ ██╗  ██╗███████╗
  ██║     ██╔════╝██╔══██╗██║ ██╔╝██╔════╝
  ██║     █████╗  ███████║█████╔╝ ███████╗
  ██║     ██╔══╝  ██╔══██║██╔═██╗ ╚════██║
  ███████╗███████╗██║  ██║██║  ██╗███████║
  ╚══════╝╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝
EOF
printf "${R}"
printf "  ${NGX}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${R}\n"
printf "  ${DIM}Passador de Replay Anti-Forense — Android${R}\n"
printf "  ${NGX}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${R}\n\n"
printf "  ${B}${NG}◈  LEAKS — COMPILADOR${R}\n\n"

# ── dependências ──────────────────────────────────────────────────────────────
printf "  ${DIM}Verificando dependências...${R}\n"

if ! command -v clang++ >/dev/null 2>&1; then
    printf "  ${YL}⚙  Instalando clang...${R}\n"
    pkg install -y clang 2>/dev/null || apt-get install -y clang 2>/dev/null || {
        printf "  ${RD}✘ Instale manualmente: pkg install clang${R}\n"
        exit 1
    }
fi

# ── download da source ────────────────────────────────────────────────────────
SRC="leaks_source.cpp"
URL="https://raw.githubusercontent.com/doutrinaKernel/doutrinaSS/claude/win32-executable-rcp40t/leaks_source.cpp"

printf "  ${DIM}Baixando source...${R}\n"
if command -v curl >/dev/null 2>&1; then
    curl -fsSL "$URL" -o "$SRC" 2>/dev/null
else
    wget -qO "$SRC" "$URL" 2>/dev/null
fi

if [ ! -f "$SRC" ] || [ ! -s "$SRC" ]; then
    printf "  ${RD}✘ Falha ao baixar source. Verifique a conexao.${R}\n"
    exit 1
fi

printf "  ${NG}✔  Source obtida${R}\n\n"
printf "  ${B}${NGD}Compilando... aguarde${R}\n\n"

# ── animação em background, compilação em foreground ─────────────────────────
# Sem nenhum arquivo temporário — stderr capturado em variável shell
(
    while true; do
        for f in '▰▱▱▱▱▱▱▱▱▱' '▰▰▱▱▱▱▱▱▱▱' '▰▰▰▱▱▱▱▱▱▱' \
                 '▰▰▰▰▱▱▱▱▱▱' '▰▰▰▰▰▱▱▱▱▱' '▰▰▰▰▰▰▱▱▱▱' \
                 '▰▰▰▰▰▰▰▱▱▱' '▰▰▰▰▰▰▰▰▱▱' '▰▰▰▰▰▰▰▰▰▱' '▰▰▰▰▰▰▰▰▰▰'; do
            printf "\r  ${NG}${f}${R}  ${DIM}compilando...${R}"
            sleep 0.18
        done
    done
) &
ANIMPID=$!

COMPILE_ERR=$(clang++ -O2 -std=c++17 -o LeaksBypass "$SRC" -lpthread 2>&1)
STATUS=$?

kill "$ANIMPID" 2>/dev/null
wait "$ANIMPID" 2>/dev/null
printf "\r  ${NG}▰▰▰▰▰▰▰▰▰▰${R}  ${DIM}compilando...${R}\n\n"

rm -f "$SRC"

if [ "$STATUS" -ne 0 ]; then
    printf "  ${RD}✘ Erro de compilacao:${R}\n"
    printf "  ${DIM}%s${R}\n" "$COMPILE_ERR"
    exit 1
fi

printf "  ${B}${NG}✔  Compilado com sucesso${R}\n"
printf "  ${NGX}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${R}\n\n"
printf "  ${DIM}Iniciando LeaksBypass...${R}\n\n"
sleep 0.6

exec ./LeaksBypass
