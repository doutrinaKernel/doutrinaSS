#!/data/data/com.termux/files/usr/bin/bash
# LEAKS BYPASS — Instalador Termux
# Uso: bash install.sh

set -e

REPO="https://github.com/doutrinaKernel/LeaksPasserit.git"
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
    TOKEN_URL="https://${1}@github.com/doutrinaKernel/LeaksPasserit.git"
    git clone "$TOKEN_URL" "$DIR"
else
    git clone "$REPO" "$DIR"
fi

cd "$DIR"

echo "  [*] Compilando — aguarde..."
# CORREÇÃO: removido -static (causava erro ld.lld no Termux)
clang++ -O2 -std=c++17 -o LeaksBypass leaks_source.cpp -lpthread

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
