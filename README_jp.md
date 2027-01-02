# huz-c62tool

[English](./README.md)

Huz on HuC62 chipset Emulation System 用の、ユーティリティツール群です。

ファンが作っている、非公式のプロジェクトです。元のハードウェアとソフトウェアの権利を持つ会社とは関係がなく、承認も支援も受けていません。会社名と製品名は、それぞれの持ち主のものです。元の ROM、SDK のバイナリ、マニュアルは、入っていません。

## リポジトリの一覧
| リポジトリ | 中身 | ライセンス |
|---|---|---|
| [huz-c62emu](https://github.com/nekonekotaiyaki/huz-c62emu) | エミュレータ `huz` | GPLv3 以降 |
| [huz-c62manip](https://github.com/nekonekotaiyaki/huz-c62manip) | 設定と起動をする、画面付きのアプリ | GPLv3 以降 |
| [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) | ROM、設定のひな形、全部を集める `make_huz.sh` | GPLv3 以降 |
| [huz-c62dev](https://github.com/nekonekotaiyaki/huz-c62dev) | 開発ツール（コンパイラー、アセンブラー、リンカー、デバッガー） | GPLv3 以降 |
| [huz-c62sdk](https://github.com/nekonekotaiyaki/huz-c62sdk) | ゲームに入れるライブラリ、ヘッダー、見本のゲーム | zlib |
| **huz-c62tool** | 画像、音声、動画の変換と、CD のイメージ作り | GPLv3 以降 |

遊ぶときも、ゲームを作るときも、[huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) から始めてください。`make_huz.sh` が、各リポジトリでできたものを集めて、そのまま使える `huz/` フォルダーを作ります。

## 内容

このリポジトリでは以下の実行ファイルをビルドします。

- `imageconv` — 画像変換ツール
- `audioconv` — 音声変換ツール
- `movieconv` — 動画変換ツール(ffmpegが必要、下記参照)
- `cdmake` — CD Emulator用のCDEファイル作成ツール(CDEM.INF → CDEM.CDE。入手できた資料から復元)
- `imageviewer` — 画像/音声ビューア(SDL2 + DirectX11)。抜け色は、分かるように元の絵の色で表示する。HuC6273 の絵では、K キーで、抜いた表示と切り替える

## ビルド要件

- [MSYS2](https://www.msys2.org/) UCRT64 環境
- CMake 3.16以上
- C++17対応コンパイラ(MSYS2 UCRT64のGCCツールチェインで動作確認済み)

### MSYS2パッケージ

```bash
pacman -S mingw-w64-ucrt-x86_64-cmake
pacman -S mingw-w64-ucrt-x86_64-ninja
pacman -S mingw-w64-ucrt-x86_64-toolchain
pacman -S mingw-w64-ucrt-x86_64-SDL2
pacman -S mingw-w64-ucrt-x86_64-libsamplerate
pacman -S mingw-w64-ucrt-x86_64-directxmath
```

`argtable3`はソースをこのプロジェクトに同梱(vendor)しており、ビルド時に直接コンパイル・静的リンクされます(別途パッケージのインストールは不要です)。

### 実行時要件: ffmpeg(movieconvのみ)

`movieconv`は実行時に`ffmpeg`を外部プロセスとして呼び出します。ffmpegは**このプロジェクトには同梱されていません**。別途インストールし、`ffmpeg`コマンドに`PATH`が通った状態にしておく必要があります。

- ダウンロード: https://ffmpeg.org/download.html

その他のツール(`imageconv`, `audioconv`, `cdmake`, `imageviewer`)はffmpegを必要としません。

## ビルド方法

```bash
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -B build
cmake --build build
```

実行ファイルは`bin/`ディレクトリに出力されます。

### 起動できるCDを作る(cdmake)

`cdmake --regist REGIST.BIN`で、登録ブロックを作れます。データトラックの先頭に、登録ブロック、インフォメーションブロック(`INFO.BIN`)、プログラムの順に置きます。

```ini
[data.track2]
mode = 1
	info:regist.bin
	prog:info.bin
	prog:program.bin
```

登録ブロックの中身はこのプロジェクト独自のもので、自由に使えます。huz-c62envのBIOSのROMは、これが入ったCDだけを起動します。

### リンクに関する補足

- 全ての実行ファイルは静的リンク(`-static -static-libgcc -static-libstdc++`)されているため、実行時にMSYS2/mingwのランタイムDLLは不要です。
- `SDL2`、`libsamplerate`、`argtable3`も静的リンクされています。DLLを一緒に置く必要はありません。
- DirectX11のヘッダとimportライブラリ(`imageviewer`のビルドに必須)は`mingw-w64-ucrt-x86_64-toolchain`パッケージに含まれています。別途インストールは不要ですが、この`toolchain`パッケージは単なるコンパイラ導入用ではなく、`imageviewer`の**コンパイルに必須の依存**である点に注意してください。

## ライセンス

GNU General Public License v3.0 以降（GPL-3.0-or-later）。第3版か、それより後の版の、どちらかを選んで、その条件で使えます。無保証です。
全文は [`LICENSE`](./LICENSE) を参照してください。

このプロジェクトはいくつかのサードパーティライブラリを、それぞれのライセンス(BSD, zlibなど)の下で使用しています。詳細は[`THIRD_PARTY_LICENSES.txt`](./THIRD_PARTY_LICENSES.txt)を参照してください。

(C)2026 Huz Project

---
*This document is a Japanese translation of [README.md](./README.md). In case of any discrepancy, the English version takes precedence.*
