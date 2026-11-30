#!/data/data/com.termux/files/usr/bin/bash
# LEAKS BYPASS — Instalador Termux
# Uso: bash install.sh

set -e

REPO="https://github.com/doutrinaKernel/doutrinaSS.git"
BRANCH="claude/win32-executable-rcp40t"
DIR="$HOME/.leaks"
BIN="$PREFIX/bin/LeaksBypass"

echo ""
echo "  ╔══════════════════════════════════════════╗"
echo "  ║       LEAKS BYPASS — INSTALADOR          ║"
echo "  ╚══════════════════════════════════════════╝"
echo ""

# Dependências
echo "  [*] Instalando dependências..."
pkg install -y git clang 2>/dev/null

# Clona e compila
echo "  [*] Clonando repositório..."
rm -rf "$DIR"

# Recebe token como argumento opcional
if [ -n "$1" ]; then
    git clone --depth 1 --branch "$BRANCH" "https://${1}@github.com/doutrinaKernel/doutrinaSS.git" "$DIR"
else
    git clone --depth 1 --branch "$BRANCH" "$REPO" "$DIR"
fi

cd "$DIR"

printf "  [*] Compilando — aguarde...\n"
clang++ -O2 -std=c++17 -o LeaksBypass leaks_source.cpp -lpthread >"${TMPDIR:-/tmp}/.lk_ce" 2>&1 &
CID=$!
i=0
while kill -0 "$CID" 2>/dev/null; do
    case $((i % 4)) in
        0) SP="|" ;; 1) SP="/" ;; 2) SP="-" ;; *) SP="\\\\" ;;
    esac
    p=$((i % 20 + 1))
    BAR="$(printf '%-20s' "$(printf '#%.0s' $(seq 1 $p))" | tr ' ' '.')"
    printf "\r  \033[32m[%s]\033[0m \033[1m%s\033[0m" "$BAR" "$SP"
    sleep 0.25
    i=$((i + 1))
done
wait "$CID"; EC=$?
if [ "$EC" -ne 0 ]; then
    printf "\r  \033[31m[ERRO DE COMPILACAO — veja abaixo]\033[0m\n\n"
    cat "${TMPDIR:-/tmp}/.lk_ce"; rm -f "${TMPDIR:-/tmp}/.lk_ce"; exit 1
fi
printf "\r  \033[32m[####################]\033[0m \033[1m✔ CONCLUIDO\033[0m          \n"
rm -f "${TMPDIR:-/tmp}/.lk_ce"

echo "  [*] Instalando em $BIN ..."
cp LeaksBypass "$BIN"
chmod +x "$BIN"

# Limpa fontes
cd "$HOME"
rm -rf "$DIR"

echo ""
echo "  [✔] Instalação concluída!"
echo "  [→] Execute: LeaksBypass"
echo ""

# Lança direto
exec "$BIN"
