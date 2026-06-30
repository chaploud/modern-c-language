#!/usr/bin/env bash
# エンドツーエンドのスモークテスト。
# 2 シナリオを検証する:
#   (1) 3 観測点が発報 → 広域アラートが出る（陽性）
#   (2) 2 観測点だけ発報 → 広域アラートが出ない（陰性。常時アラートする実装を弾く）
#
# 使い方: run_pipeline.sh <server-bin> <edge-bin>
# CTest から $<TARGET_FILE:...> 経由で呼ばれる。
set -euo pipefail

SERVER_BIN="${1:?server バイナリのパスが必要}"
EDGE_BIN="${2:?edge バイナリのパスが必要}"

WORK="$(mktemp -d)"
SERVER_PID=""

cleanup() {
  if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
    kill -INT "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
  fi
  rm -rf "$WORK"
}
trap cleanup EXIT

# ハング防止の timeout（macOS では coreutils の gtimeout、無ければ素通し）。
TIMEOUT=()
if command -v timeout >/dev/null 2>&1; then
  TIMEOUT=(timeout 30)
elif command -v gtimeout >/dev/null 2>&1; then
  TIMEOUT=(gtimeout 30)
fi

# 指定 min_sensors でサーバーを起動し、PORT/SERVER_PID/SRV_LOG を設定する。
start_server() {
  local min_sensors="$1"
  SRV_LOG="$WORK/server_${min_sensors}_$RANDOM.log"
  local base=$((20000 + (RANDOM % 20000)))
  for off in 0 1 2 3 4; do
    PORT=$((base + off))
    # サーバーは自分で kill -INT して止めるので timeout で包まない
    # （包むと kill→wait が timeout の満了まで待たされる）。全体は CTest の TIMEOUT が縛る。
    "$SERVER_BIN" --port "$PORT" --min-sensors "$min_sensors" \
      --window-ms 120000 >"$SRV_LOG" 2>&1 &
    SERVER_PID=$!
    for _ in $(seq 1 30); do
      if grep -q "待ち受け中" "$SRV_LOG" 2>/dev/null; then
        return 0
      fi
      kill -0 "$SERVER_PID" 2>/dev/null || break
      sleep 0.1
    done
    SERVER_PID=""
  done
  echo "サーバーを起動できませんでした" >&2
  cat "$SRV_LOG" >&2 || true
  return 1
}

stop_server() {
  if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
    kill -INT "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
  fi
  SERVER_PID=""
}

# 指定した観測点群から地震波を注入する。
inject() {
  for s in "$@"; do
    "${TIMEOUT[@]}" "$EDGE_BIN" --host 127.0.0.1 --port "$PORT" --sensor-id "$s" \
      --duration 20 --inject --seed 7 >/dev/null 2>&1 || true
  done
}

# ── シナリオ 1: 3 観測点 → アラートが出る（陽性）──────────────
start_server 3
inject SITE-01 SITE-02 SITE-03
ok=1
for _ in $(seq 1 100); do
  if grep -q "複数観測点が同時に発報" "$SRV_LOG"; then ok=0; break; fi
  sleep 0.1
done
stop_server
if [ "$ok" -ne 0 ]; then
  echo "FAIL(陽性): 3 観測点なのに広域アラートが出ませんでした" >&2
  cat "$SRV_LOG" >&2
  exit 1
fi
echo "PASS(陽性): 3 観測点で広域アラートを確認"

# ── シナリオ 2: 2 観測点 → アラートが出ない（陰性）────────────
start_server 3
inject SITE-01 SITE-02
sleep 1 # イベント処理ぶんの猶予
stop_server
if grep -q "複数観測点が同時に発報" "$SRV_LOG"; then
  echo "FAIL(陰性): 2 観測点しかないのに広域アラートが出ました" >&2
  cat "$SRV_LOG" >&2
  exit 1
fi
echo "PASS(陰性): 2 観測点では広域アラートが出ないことを確認"

echo "e2e: 全シナリオ PASS"
