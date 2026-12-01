#!/usr/bin/env bash
# LeaksBypass — instalador Android/Termux
set -e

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
need_pkg() {
    command -v "$1" >/dev/null 2>&1
}

printf "  ${DIM}Verificando dependências...${R}\n"

if ! need_pkg clang++; then
    printf "  ${YL}⚙  Instalando clang (Termux)...${R}\n"
    pkg install -y clang 2>/dev/null || apt-get install -y clang 2>/dev/null || {
        printf "  ${RD}✘ Nao foi possivel instalar clang. Instale manualmente: pkg install clang${R}\n"
        exit 1
    }
fi

if ! need_pkg curl && ! need_pkg wget; then
    pkg install -y curl 2>/dev/null || apt-get install -y curl 2>/dev/null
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

# ── compilação ────────────────────────────────────────────────────────────────
printf "  ${B}${NGD}Compilando... aguarde${R}\n\n"

# barra de progresso animada
_bar() {
    local spin=('▰▱▱▱▱▱▱▱▱▱' '▰▰▱▱▱▱▱▱▱▱' '▰▰▰▱▱▱▱▱▱▱' \
                '▰▰▰▰▱▱▱▱▱▱' '▰▰▰▰▰▱▱▱▱▱' '▰▰▰▰▰▰▱▱▱▱' \
                '▰▰▰▰▰▰▰▱▱▱' '▰▰▰▰▰▰▰▰▱▱' '▰▰▰▰▰▰▰▰▰▱' '▰▰▰▰▰▰▰▰▰▰')
    local i=0
    while kill -0 "$1" 2>/dev/null; do
        printf "\r  ${NG}${spin[$i]}${R}  ${DIM}compilando...${R}"
        i=$(( (i+1) % 10 ))
        sleep 0.18
    done
    printf "\r  ${NG}▰▰▰▰▰▰▰▰▰▰${R}  ${DIM}compilando...${R}\n\n"
}

ERRFILE="${TMPDIR:-$HOME}/.lb_err_$$"
clang++ -O2 -std=c++17 -o LeaksBypass "$SRC" -lpthread 2>"$ERRFILE" &
CPID=$!
_bar $CPID
wait $CPID
STATUS=$?

if [ $STATUS -ne 0 ]; then
    printf "  ${RD}✘ Erro de compilacao:${R}\n"
    [ -f "$ERRFILE" ] && cat "$ERRFILE"
    rm -f "$ERRFILE" "$SRC"
    exit 1
fi

rm -f "$ERRFILE" "$SRC"

printf "  ${B}${NG}✔  Compilado com sucesso${R}\n"
printf "  ${NGX}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${R}\n\n"
printf "  ${DIM}Iniciando LeaksBypass...${R}\n\n"
sleep 0.8

exec ./LeaksBypass
