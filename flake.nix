{
  description = "quakelink — モダン C23 地震早期検知パイプライン（再現可能な開発環境）";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs =
    { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (
      system:
      let
        pkgs = import nixpkgs { inherit system; };

        # ビルド・解析ツール。clang-tools は clang-format / clang-tidy を提供する。
        # （nixpkgs では clang 本体は stdenv が、ツール群は clang-tools が提供する）
        # 深い静的解析は GCC -fanalyzer（.#gcc シェル）と clang static analyzer
        # （clang-tidy 経由）で行う。どちらもコンパイラ基盤で C23 #embed を解釈できる。
        tools = with pkgs; [
          cmake
          ninja
          pkg-config
          git
          llvmPackages_20.clang-tools
        ];

        # 依存ライブラリ。Nix パスでは vcpkg の代わりにこれらを使う
        # （find_package(cJSON/cmocka CONFIG) が CMAKE_PREFIX_PATH 経由で解決する）。
        libs = with pkgs; [
          cjson
          cmocka
        ];

        mkDevShell =
          stdenv:
          (pkgs.mkShell.override { inherit stdenv; }) {
            packages = tools ++ libs;
            shellHook = ''
              echo "quakelink dev shell — $(cc --version | head -1)"
              echo "構成例: cmake --preset nix && cmake --build --preset nix && ctest --preset nix"
            '';
          };
      in
      {
        # 既定は Clang 20。GCC 15 は `nix develop .#gcc`。
        devShells.default = mkDevShell pkgs.llvmPackages_20.stdenv;
        devShells.gcc = mkDevShell pkgs.gcc15Stdenv;
      }
    );
}
