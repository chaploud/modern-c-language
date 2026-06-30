# 02. 帯域・通信途絶・誤り訂正

*2026-06-30 / 提案のみ・未実装*

地震テレメトリは「平時は低帯域でよいが、**大地震時にこそ通信が逼迫・途絶する**」のが本質的難所です。
実際 ShakeAlert でも 2019 Ridgecrest 系列で、波形増大による圧縮効率低下と回線品質劣化により
**最大 ~30 秒の遅延**が観測されています（§出典）。「壊れない・遅れない・取りこぼさない」を分けて考えます。

## 現状

- 送信は**トリガー時のみ**（`src/edge/main.c`）。常時波形は流さない＝平時の帯域は元々小さい。
- フレームは **4 バイト長前置き + JSON**。**CRC/チェックサムは無し**（TCP のチェックサム頼り）。
- トランスポートは **TCP 1 本**。再接続・未送信バッファ・キューは無し。
- サーバーは `poll()` で多重化、壊れたフレームはクライアント切断で対処。

## (A) 帯域削減

1. **送信トリガー化**（実装済み）— 常時波形を流さないのが最大の削減。
2. **フォーマット圧縮** — §01 の CBOR/Protobuf でペイロードを 0.3–0.7x。
3. **量子化・固定小数点** — `double` の PGA/比を `float` や固定小数点に。MCU では効果大。
4. **差分・デルタ符号化** — 連続値を送るなら前値との差分（Steim も第一階差分、§03）。
   研究例として offline-first 向けのデルタ符号化テレメトリ形式 MTS-1 もある。
5. **汎用圧縮** — まとめ送り時に zstd/LZ4。ただし大地震時は差分が増え圧縮率が落ちる点に注意（ShakeAlert の教訓）。

## (B) 通信途絶への耐性（store-and-forward / トランスポート）

「途絶しても後で確実に届く」ためのパターン:

- **エッジ側ローカルキュー（store-and-forward）**: 未送信イベントをリング/ディスクに退避し、
  再接続後にフラッシュ。**指数バックオフ**で再接続。**at-least-once + イベント ID で冪等化**
  （重複到着を中央側で吸収）。地震時の最重要対策。
- **トランスポート選択**:

| 方式 | 途絶耐性 | QoS / 再送 | 備考 |
|------|---------|-----------|------|
| TCP（現状） | 接続が切れると都度ロスト（自前キュー要） | ARQ（再送）内蔵 | 単純・信頼。HoL ブロッキングあり |
| **MQTT** | **永続セッションでオフラインキュー** | QoS0/1/2（**QoS1=at-least-once**, QoS2=exactly-once） | ブローカ経由の pub/sub。間欠接続に強い |
| **CoAP** | インフラ無し P2P も可 | confirmable 再送（QoS1 相当） | UDP 上・極小ヘッダ。エッジ単独動作向き |
| **QUIC** | 接続再確立が速い・**HoL 解消** | TLS 統合 | MQTT/QUIC や CoAP/QUIC で遅延・損失改善の報告 |

要点（出典は末尾）:
- **MQTT** は永続セッション＋ブローカのオフラインキューで「間欠接続デバイス」に強い。**QoS1 が at-least-once**。
- **CoAP** は UDP 上の confirmable 再送で QoS1 相当、インフラ無し edge に向く。
- **QUIC** は接続オーバーヘッド削減と HoL ブロッキング回避で、CoAP では UDP/TCP より
  メッセージ損失が小さい（UDP 比 5%、TCP 比 30% 改善の報告）。MQTT/QUIC も遅延削減。

## (C) 誤り訂正（FEC）と完全性（CRC）

- **完全性（まず先に）**: 現状フレームに **CRC が無い**。TCP のチェックサムはゲートウェイ跨ぎや
  メモリ化けを必ずしも捕捉しないため、**フレームに CRC32C を 1 つ足す**のが安価で効果的。
  長さ前置き直後に 4 バイト CRC を置き、デコード時に検証して不一致は `QK_ERR_PARSE`。
- **誤り訂正（FEC）vs 再送（ARQ）**:

| | FEC（前方誤り訂正） | ARQ（再送） |
|---|---|---|
| 方向 | **片方向・放送でも可**（戻り路不要） | 双方向（戻り路必須） |
| 遅延 | 低（待たずに訂正） | RTT ぶん増える |
| 帯域 | 冗長を常時付与 | 平時は無駄が少ない |
| 代表 | Reed-Solomon（MDS=最適）、Raptor/Fountain（rateless・実装容易） | TCP の再送 |

要点:
- **戻り路がある通常リンク**は TCP の ARQ で十分（ただし遅延は RTT ぶん増える）。
- **片方向・高損失リンク（無線/衛星/放送）**では **FEC** が適。Reed-Solomon は理論最適(MDS)、
  Raptor/Fountain は rateless で実装が比較的容易・取りこぼしに強い。
- FEC は**プロアクティブ＝低遅延リアルタイム向き**、ARQ は**リアクティブ＝正確性優先**。
  地震 EEW の片方向無線区間なら UDP + Reed-Solomon/Raptor を検討する価値あり。

## 提案（当プロジェクトへの当てはめ）

1. **すぐ効く・低リスク**: フレームに **CRC32C** を追加（完全性）。コードは小さく、教育的価値も高い。
2. **途絶対策**: エッジに **store-and-forward キュー + 指数バックオフ再接続 + イベント ID 冪等化**。
   地震テレメトリの「ここぞで切れる」に最も効く。
3. **トランスポート拡張（任意）**: ブローカ前提なら **MQTT(QoS1)**、片方向無線なら **UDP+FEC** の
   別バックエンドを `net` 層の差し替えとして提案（ライブラリ層は無依存のまま保つ）。
4. **遅延が問題化したら QUIC** を検討（再接続高速化・HoL 回避）。

## 出典

- [MQTT vs CoAP — EMQ](https://www.emqx.com/en/blog/mqtt-vs-coap) ／ [HiveMQ](https://www.hivemq.com/blog/mqtt-vs-coap-for-iot/) ／ [FlowFuse (2026)](https://flowfuse.com/blog/2026/02/mqtt-vs-coap/)
- [Use of QUIC for CoAP transport in IoT networks — ScienceDirect](https://www.sciencedirect.com/science/article/pii/S2542660523002287)
- [Implementation and Analysis of QUIC for MQTT — arXiv](https://arxiv.org/pdf/1810.07730)
- [Raptor versus Reed Solomon forward error correction codes — ResearchGate](https://www.researchgate.net/publication/224642466_Raptor_versus_Reed_Solomon_forward_error_correction_codes)
- [Forward Error Correction (FEC): Boost WAN Speed & Reliability — TerraZone](https://terrazone.io/forward-error-correction/)
- [MTS-1: A Lightweight Delta-Encoded Telemetry Format — arXiv](https://arxiv.org/pdf/2601.01602)
- [ShakeAlert performance / telemetry latency（§03 と共通） — Ridgecrest latency study, USGS/Caltech](https://pubs.usgs.gov/publication/70263342)
