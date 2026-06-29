# セルフレビュー

「便利なテスト/e2e の仕組みはあるか」「対応していないものを安易にワークアラウンドしていないか」
という観点で全体を見直した記録。各ワークアラウンドは最新情報を調べたうえで、
「素直な対応」に置き換えられるものは置き換え、残すものは理由を明示した。

## 1. テスト/e2e の仕組み

| 仕組み | 内容 |
|--------|------|
| 単体テスト | cmocka 6 スイート。CTest 登録（`ctest --preset …`） |
| **e2e スモークテスト** | `tests/e2e/run_pipeline.sh`。サーバー + エッジ 3 台を実起動し、広域アラート出力を検査。CTest に `e2e_pipeline` として登録 |
| サニタイザ | `nix-asan` / `asan` プリセットで単体・e2e の両方を ASan/UBSan 下で実行（ネットワークコードのリーク/UB も検査） |
| 決定論 | `sensor_sim` は xorshift で seed 固定 → テスト再現性あり |

> 当初 e2e は手元で手動実行していただけだったので、**スクリプト化して CTest に組み込んだ**。
> `ctest` 一発で単体 7 + e2e 1 がすべて走り、サニタイザ下でも通る。

## 2. ワークアラウンドの是非（調査と判断）

### 2.1 macOS で clang-tidy が SDK ヘッダを見つけられない → ✅ Nix で解消

- **当初**: Homebrew の clang-tidy は macOS SDK を知らず `'stdlib.h' file not found` になるため、
  `--extra-arg=-isysroot $(xcrun --show-sdk-path)` を手で渡していた。
- **調査**: nixpkgs は `llvmPackages_20.clang-tools`（clang-format/clang-tidy）と
  Clang 20・GCC 15 を提供し、Nix の clang ラッパーは sysroot を構成済みで持つ。
- **対応**: `flake.nix` で再現可能な開発環境を追加。Nix シェル内では
  **sysroot を渡さなくても clang-tidy がヘッダエラー 0・警告 0** で通ることを確認した。
  `scripts/lint.sh` は Nix シェル内（`IN_NIX_SHELL`）では sysroot を渡さないようにした。
  Homebrew パスでの sysroot 付与は、その環境では標準的な正攻法なので残す。

### 2.2 CI のコンパイラ取得が `curl | bash`（apt.llvm.org）→ ✅ Nix で解消

- **当初**: C23 の `#embed` には Clang 19+/GCC 15 が要るが、ubuntu-24.04 標準は古い。
  そのため `llvm.sh` を `curl | sudo bash` していた（サプライチェーン上のリスク）。
  コミットのセキュリティレビューでも指摘された。
- **対応**: CI を **Nix ベース** に全面刷新。`nix develop` 内でビルド/テストするので
  `curl | bash` も apt PPA も不要。あわせてセキュリティ指摘を是正した:
  - `permissions: contents: read`（最小権限）を追加。
  - サードパーティ Action をすべて **コミット SHA で固定**（`pinact`）。
  - vcpkg パスも CI で別ジョブとして回し、代替経路の回帰も担保。

### 2.3 cppcheck が C23 `#embed` を解釈できない → ✅ コンパイラ基盤の解析器へ置き換え

- **調査**: cppcheck 2.21 は独自パーサが `#embed` 未対応で `version.c` を構文エラーにする
  （nixpkgs 2.21.1 でも同様）。広く調べると、`#embed` を扱える静的解析は **実際のコンパイラを
  フロントエンドに持つもの**——clang static analyzer / GCC `-fanalyzer`——に限られる。
  cppcheck にも `--clang`（clang のパーサを使う）実験オプションはあるが、より堅実な道を選んだ。
- **対応**: **cppcheck を廃止し、GCC `-fanalyzer` に置き換えた**（`.cppcheck-suppressions` も削除）。
  - `-fanalyzer` は GCC 内蔵の有名な静的解析器で、コンパイラそのものなので `#embed` を
    ネイティブに解釈する → **抑制などの回避策が一切不要**。
  - 既存の clang-tidy（`clang-analyzer-*` = clang static analyzer）と合わせ、
    **独立した 2 つのコンパイラ基盤エンジン**で解析する構成になり、cppcheck が担っていた
    「相補的な別エンジン」の役割もむしろ強化された。
  - `analyzer` / `nix-analyzer` プリセット（GCC + `-fanalyzer` + `-Werror`）で実機検証し、
    `#embed` を含む全ソースで **検出 0** を確認。

### 2.4 テストフレームワークが vcpkg に Unity が無い → ✅ 妥当な代替（ワークアラウンドではない）

- Unity（ThrowTheSwitch）は vcpkg にポートが無い。**cmocka** は vcpkg にも nixpkgs にもあり、
  モック対応・CTest 連携も良いので採用。機能上の妥協はない。

### 2.5 実行ファイルを `-std=gnu23` でビルド → ✅ 意図的な設計（ワークアラウンドではない）

- ライブラリは厳格 `-std=c23 -pedantic`（純 ISO・移植性・テスト容易性）。
- POSIX ソケットを使う実行ファイルだけ `gnu23`。`__STRICT_ANSI__` 下で隠れる宣言を
  機能テストマクロで継ぎ接ぎするより、プラットフォーム層を gnu23 と明示する方が一貫する。
  「純粋ロジック層／プラットフォーム層」の境界を規格レベルで表す設計判断。

## 3. 残る既知の限界（正直な記録）

- **地震処理は簡略化**: STA/LTA・マグニチュード式・相関判定は題材用。実運用の精度ではない（意図的）。
- **リングバッファのランニング合計**: 浮動小数の加減算を続けるため、非常に長いストリームでは
  誤差が蓄積しうる。長時間運用が要件なら Kahan 加算や定期再計算に置き換える余地がある。
- **相関器の相異なる観測点カウントが O(n²)**: 観測点数が小さい前提なら十分。大規模ならハッシュ集合へ。
- **CI はこの環境では実行できない**（GitHub Actions のため）。代わりに actionlint で静的検証し、
  各ジョブのコマンドをローカルの Nix シェル内で同手順で再現して通ることを確認した。

## 4. 品質ゲートの結果（確認済み）

| 項目 | 結果 |
|------|------|
| Clang 20 / GCC 15 ビルド | 警告 0（Nix・vcpkg 両経路） |
| clang-tidy | 自前コードの指摘 0（Nix では sysroot ハック不要） |
| GCC -fanalyzer | 検出 0（`#embed` をネイティブ解釈、抑制不要） |
| 単体 + e2e テスト | 7/7 PASS |
| ASan/UBSan（単体 + e2e） | 違反 0 |
| `-Werror` Release | 通過 |
| actionlint | 警告 0、Action は SHA 固定・最小権限 |
