#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

echo "==> [1/6] System packages"
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  curl unzip zip jq git ca-certificates \
  clang lld llvm build-essential pkg-config

echo "==> [2/6] Blood compiler (Linux, v0.0.28)"
if ! command -v blood >/dev/null 2>&1 && [ ! -x /usr/local/bin/blood ]; then
  curl -fsSL https://blood-lang.org/install.sh | bash -s -- --version 0.0.28
fi
if [ -x "$HOME/.blood/bin/blood" ]; then
  sudo ln -sf "$HOME/.blood/bin/blood" /usr/local/bin/blood
  sudo chmod +x "$HOME/.blood/bin/blood" || true
fi
export PATH="$HOME/.blood/bin:/usr/local/bin:$PATH"
blood --version || /usr/local/bin/blood --version

echo "==> [3/6] Tooling dirs (.local is gitignored)"
mkdir -p .local/tooling .local/26.4.1 .local/build/oracles .local/build/blood

echo "==> [4/6] Vineflower decompiler"
VINEFLOWER_JAR=".local/tooling/vineflower.jar"
if [ ! -f "$VINEFLOWER_JAR" ]; then
  curl -fL -o "$VINEFLOWER_JAR" \
    "https://github.com/Vineflower/vineflower/releases/download/1.10.1/vineflower-1.10.1.jar"
fi

echo "==> [5/6] Minecraft Java 26.4.1 client jar (official Mojang manifest)"
JAR_PATH=".local/26.4.1/26.4.1.jar"
MANIFEST_URL="https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"
if [ ! -f "$JAR_PATH" ]; then
  VERSION_URL="$(curl -fsSL "$MANIFEST_URL" | jq -r '.versions[] | select(.id=="26.4.1") | .url' | head -n 1)"
  if [ -z "$VERSION_URL" ] || [ "$VERSION_URL" = "null" ]; then
    echo "ERROR: 26.4.1 not found in Mojang version manifest." >&2
    echo "Place the jar manually at $JAR_PATH (never commit it)." >&2
    exit 1
  fi
  CLIENT_URL="$(curl -fsSL "$VERSION_URL" | jq -r '.downloads.client.url')"
  CLIENT_SHA1="$(curl -fsSL "$VERSION_URL" | jq -r '.downloads.client.sha1')"
  echo "Downloading client.jar from: $CLIENT_URL"
  curl -fL -o "$JAR_PATH" "$CLIENT_URL"
  echo "${CLIENT_SHA1}  ${JAR_PATH}" | sha1sum -c -
else
  echo "Jar already present: $JAR_PATH"
fi

echo "==> [6/6] Decompile 26.4.1 with Vineflower (all CPU cores)"
SOURCES_DIR=".local/26.4.1/sources"
if [ ! -d "$SOURCES_DIR" ] || [ -z "$(ls -A "$SOURCES_DIR" 2>/dev/null)" ]; then
  mkdir -p "$SOURCES_DIR"
  CORES="$(nproc || echo 4)"
  java -Xms512m -Xmx4g -jar "$VINEFLOWER_JAR" \
    --thread-count="$CORES" \
    -dgs=1 -hdc=0 -rbr=0 -asc=1 -udv=0 \
    "$JAR_PATH" "$SOURCES_DIR"
else
  echo "Sources already present: $SOURCES_DIR"
fi

echo "==> Versions"
echo "blood: $(/usr/local/bin/blood --version 2>/dev/null || echo missing)"
echo "java: $(java -version 2>&1 | head -n 1)"
echo "javac: $(javac -version 2>&1 | head -n 1)"
echo "python3: $(python3 --version 2>&1)"
echo "clang: $(clang --version | head -n 1)"
echo "cores: $(nproc || echo unknown)"
echo "jar: $JAR_PATH"
echo "sources: $SOURCES_DIR"
echo "==> Setup complete. Use: blood check | blood test | python3 tools/parity.py"