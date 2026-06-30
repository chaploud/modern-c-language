# 03. 地震ドメインの実プロトコル（SeedLink / miniSEED / ShakeAlert）

*2026-06-30 / 提案のみ・未実装*

当プロジェクトの題材は地震テレメトリなので、「実際の地震ネットワークが何を使っているか」を
押さえておくと、自前プロトコルの設計判断の妥当性を確認でき、相互運用の道も見えます。

## SeedLink + miniSEED（FDSN 標準）

- **miniSEED**: 地震波形の事実上の標準フォーマット。SEED（Standard for the Exchange of
  Earthquake Data, 1980 年代〜）の波形サブセット。データは **512 バイトレコード**にパックされる。
- **SeedLink**: その miniSEED レコードを **TCP/IP 上で準リアルタイムにストリーミング**する
  アプリ層プロトコル。既定ポートは **TCP 18000**（TLS は 18500）。
- **サーバー実装**: IRIS/EarthScope の **ringserver** が、ディレクトリを走査して miniSEED を
  準リアルタイム配信する代表実装。
- **SeedLink v4**（移行中）: **再接続時に再開できる深いバッファ**を持ち、切断からの復帰耐性を強化。
  将来の miniSEED v3 ストリーミングの土台。

→ 当プロジェクトの「4 バイト長前置き + ペイロード を TCP で」という枠組みは、SeedLink の発想
（**固定/区切りレコードを TCP で準リアルタイム配信**）と整合的。**再接続時の再開バッファ**という
v4 の方向性は、§02 で挙げた store-and-forward と同じ問題意識です。

## ShakeAlert のテレメトリ設計に学ぶ

- **1 秒パケット**: ShakeAlert は高速分散テレメトリで波形を **1 秒単位のパケット**で処理センターへ送る。
  低遅延・高可用・堅牢なリンクが要件。
- **Steim 圧縮**: 波形は **Steim 圧縮（第一階差分）**で符号化。**大地震ではサンプル間差分が増えて
  圧縮効率が落ち**、データ量が増える。
- **大地震時の遅延**: 2019 Ridgecrest 系列では、(1) 大イベントでの圧縮効率低下によるスループット増、
  (2) 強震動でアンテナ自体が揺れる、の両方で **最大 ~30 秒の遅延異常**。携帯回線系は強震動中も
  低遅延を維持できたが、長距離・低品質の無線リンクは数十〜数百秒の遅延を被った。

→ 教訓:
1. **「平時の帯域」だけ見て設計すると大地震でピーク需要に負ける**。当プロジェクトの「トリガー時送信」は
   この観点で正しい（常時波形ストリーミングよりピークに強い）。連続波形を足すなら Steim 系差分圧縮が前提。
2. **回線品質の劣化を前提に**遅延・途絶耐性（§02 の store-and-forward / FEC）を入れる価値が高い。
3. **トランスポートの冗長化**（携帯＋無線など複数経路）も実システムでは効く。

## 提案（当プロジェクトへの当てはめ）

- **相互運用を狙うなら**: イベント通知は自前のままでも、**連続波形を扱う場合は miniSEED/SeedLink 互換**を
  検討する価値がある（既存の地震ネットワーク資産・ツールに乗れる）。少なくとも「レコード指向 + TCP
  ストリーミング + 再開バッファ」という SeedLink の構造は良い手本。
- **当面の自前設計の妥当性**: 「トリガー時のみイベント送信」「長さ前置きフレーム」は、ShakeAlert/SeedLink の
  発想と矛盾せず、デモ・教育用途として筋が良い。拡張余地（CRC・store-and-forward・CBOR・FEC）は
  §01/§02 の通り。

## 出典

- [Protocol — SeedLink (FDSN docs)](https://docs.fdsn.org/projects/seedlink/en/latest/protocol.html)
- [SeedLink & Seismic Data Streams — Seismology Research Centre](https://www.src.com.au/seedlink-seismic-data-streams/)
- [SeedLink service moving / v4 — EarthScope](https://www.earthscope.org/news/seedlink-service-is-moving-as-part-of-our-cloud-transition/)
- [SEED Reference Manual V2.4 (FDSN, PDF)](http://www.fdsn.org/pdf/SEEDManual_V2.4.pdf)
- [How to configure ringserver as a SeedLink streaming server — IRIS SeisCode](https://seiscode.iris.washington.edu/projects/ringserver/wiki/How_to_configure_ringserver_as_a_SeedLink_streaming_server)
- [Latency of Waveform Data Delivery during the 2019 Ridgecrest Sequence and its Effect on ShakeAlert — USGS](https://pubs.usgs.gov/publication/70263342)
- [ShakeAlert EEW Performance During the Mw 7.0 Offshore Cape Mendocino Earthquake — BSSA](https://pubs.geoscienceworld.org/ssa/bssa/article/doi/10.1785/0120250232/728682/ShakeAlert-Earthquake-Early-Warning-System)
