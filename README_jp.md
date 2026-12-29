# huz-c62tool

c62emu 用のユーティリティツール群です。

このリポジトリでは以下の実行ファイルをビルドします。

- `imageconv` — 画像変換ツール
- `audioconv` — 音声変換ツール
- `movieconv` — 動画変換ツール(ffmpegが必要、下記参照)
- `cdmake` — CD Emulator用のCDEファイル作成ツール(CDEM.INF → CDEM.CDE。入手できた資料から復元)
- `imageviewer` — 画像/音声ビューア(SDL2 + DirectX11)

## ビルド要件

- [MSYS2](https://www.msys2.org/) UCRT64 環境
- CMake 3.16以上
- C++17対応コンパイラ(MSYS2 UCRT64のGCCツールチェインで動作確認済み)

### MSYS2パッケージ

```bash
pacman -S mingw-w64-ucrt-x86_64-cmake
pacman -S mingw-w64-ucrt-x86_64-toolchain
pacman -S mingw-w64-ucrt-x86_64-SDL2
pacman -S mingw-w64-ucrt-x86_64-libsamplerate
```

`argtable3`はソースをこのプロジェクトに同梱(vendor)しており、ビルド時に直接コンパイル・静的リンクされます(別途パッケージのインストールは不要です)。

### 実行時要件: ffmpeg(movieconvのみ)

`movieconv`は実行時に`ffmpeg`を外部プロセスとして呼び出します。ffmpegは**このプロジェクトには同梱されていません**。別途インストールし、`ffmpeg`コマンドに`PATH`が通った状態にしておく必要があります。

- ダウンロード: https://ffmpeg.org/download.html

その他のツール(`imageconv`, `audioconv`, `cdmake`, `imageviewer`)はffmpegを必要としません。

## ビルド方法

```bash
mkdir build && cd build
cmake -G "MinGW Makefiles" ..
cmake --build . --config Release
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
- `imageviewer`はSDL2を動的リンクしています。**`SDL2.dll`を実行ファイルと同じ場所に置く必要があります**(このリポジトリのビルド設定では`bin/`に既にコピーされます)。
- `libsamplerate`と`argtable3`は静的リンクされています。
- DirectX11のヘッダとimportライブラリ(`imageviewer`のビルドに必須)は`mingw-w64-ucrt-x86_64-toolchain`パッケージに含まれています。別途インストールは不要ですが、この`toolchain`パッケージは単なるコンパイラ導入用ではなく、`imageviewer`の**コンパイルに必須の依存**である点に注意してください。

## ライセンス

このプロジェクトは **GNU General Public License v3.0(GPLv3)** の下でライセンスされています。全文は[`LICENSE`](./LICENSE)を参照してください。

このプロジェクトはいくつかのサードパーティライブラリを、それぞれのライセンス(LGPL, BSD, zlibなど)の下で使用しています。詳細(静的/動的リンクの区別、libsamplerateのLGPL遵守に関する注記を含む)は[`THIRD_PARTY_LICENSES.txt`](./THIRD_PARTY_LICENSES.txt)を参照してください。

---
*This document is a Japanese translation of [README.md](./README.md). In case of any discrepancy, the English version takes precedence.*
