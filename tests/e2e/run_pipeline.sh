#!/usr/bin/env bash
# エンドツーエンドのスモークテスト。
# サーバーを起動し、3 つのエッジに地震波を注入して発報させ、
# サーバーが広域アラートを上げることを確認する。
#
# 使い方: run_pipeline.sh <server-bin> <edge-bin>
# CTest から $<TARGET_FILE:...> 経由で呼ばれる。
set -euo pipefail

SERVER_BIN="${1:?server バイナリのパスが必要}"
EDGE_BIN="${2:?edge バイナリのパスが必要}"

WORK="$(mktemp -d)"
SRV_LOG="$WORK/server.log"
SERVER_PID=""

cleanup() {
  if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
    kill -INT "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
  fi
  rm -rf "$WORK"
}
trap cleanup EXIT

# 衝突しにくいポートを選ぶ（PID 由来）。失敗したら数回ずらして再試行。
start_server() {
  local base=$((20000 + (RANDOM % 20000)))
  for off in 0 1 2 3 4; do
    PORT=$((base + off))
    "$SERVER_BIN" --port "$PORT" --min-sensors 3 --window-ms 120000 >"$SRV_LOG" 2>&1 &
    SERVER_PID=$!
    # 待ち受け開始を待つ（最大 ~3 秒）。
    for _ in $(seq 1 30); do
      if grep -q "待ち受け中" "$SRV_LOG" 2>/dev/null; then
        return 0
      fi
      if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        break  # 起動失敗（ポート衝突など）。次のポートへ。
      fi
      sleep 0.1
    done
    SERVER_PID=""
  done
  echo "サーバーを起動できませんでした" >&2
  cat "$SRV_LOG" >&2 || true
  return 1
}

start_server
echo "サーバー起動: port=$PORT pid=$SERVER_PID"

# 3 観測点から地震波を注入。各エッジは順に実行（短時間で完了する）。
for s in SITE-01 SITE-02 SITE-03; do
  "$EDGE_BIN" --host 127.0.0.1 --port "$PORT" --sensor-id "$s" \
    --duration 20 --inject --seed 7 >/dev/null 2>&1 || true
done

# サーバーがアラートを記録するまで待つ（最大 ~10 秒）。
for _ in $(seq 1 100); do
  if grep -q "広域アラート" "$SRV_LOG"; then
    echo "PASS: 広域アラートを確認"
    grep "広域アラート" "$SRV_LOG"
    exit 0
  fi
  sleep 0.1
done

echo "FAIL: 広域アラートが出ませんでした" >&2
echo "---- サーバーログ ----" >&2
cat "$SRV_LOG" >&2
exit 1
