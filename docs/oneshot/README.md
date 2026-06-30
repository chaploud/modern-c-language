# docs/oneshot — 単発の調査・提案レポート置き場

ここは、その時々の調査メモや設計提案を **積んでいく** 場所です。
本体の `docs/`（toolchain / architecture / conventions など「現状の仕様」）とは性格が違い、
ここは **「まだ実装していない検討・提案」** を日付つきで残します。

> いずれも **提案であって、現在のコードには未反映** です。
> 現状のワイヤ形式は「cJSON で JSON 化 → 4 バイト長前置きフレーム → TCP」（`src/libquake/protocol.c`）、
> 送信はトリガー時のみ（`src/edge/main.c`）です。

## 一覧

| 日付 | レポート | 主題 |
|------|---------|------|
| 2026-06-30 | [01 ワイヤフォーマット比較](2026-06-30-01-wire-format.md) | JSON/CBOR/MessagePack/Protobuf/FlatBuffers と当プロジェクトでの選択 |
| 2026-06-30 | [02 帯域・通信途絶・誤り訂正](2026-06-30-02-bandwidth-resilience-fec.md) | 帯域削減・store-and-forward・MQTT/CoAP/QUIC・FEC vs ARQ・CRC |
| 2026-06-30 | [03 地震ドメインの実プロトコル](2026-06-30-03-seismic-domain-protocols.md) | SeedLink/miniSEED・Steim 圧縮・ShakeAlert テレメトリの知見 |
| 2026-06-30 | [04 静的解析 linter サーベイと IWYU 実験](2026-06-30-04-linter-survey-iwyu.md) | C23 向け静的解析の比較・IWYU 実験（未使用 include をコードへ反映済み） |

各レポートは「現状 → 課題 → 選択肢の比較 → 提案 → 当プロジェクトへの当てはめ → 出典」の順で書いています。
