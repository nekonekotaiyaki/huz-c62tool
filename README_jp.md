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
| **huz-c62tool** | 画像、音声、動画、3D モデルの変換と、CD のイメージ作り | GPLv3 以降 |

遊ぶときも、ゲームを作るときも、[huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) から始めてください。`make_huz.sh` が、各リポジトリでできたものを集めて、そのまま使える `huz/` フォルダーを作ります。

## 内容

このリポジトリでは以下の実行ファイルをビルドします。

- `imageconv` — 画像変換ツール
- `audioconv` — 音声変換ツール
- `movieconv` — 動画変換ツール(ffmpegが必要、下記参照)
- `modelconv` — 3D モデル変換ツール(glTF の `.glb` → HuC6273 の `.amdl` と `.amot`)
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

その他のツール(`imageconv`, `audioconv`, `modelconv`, `cdmake`, `imageviewer`)はffmpegを必要としません。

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

### 3D モデルを変換する(modelconv)

```bash
modelconv model.glb
```

`model.amdl`と、中に入っていた絵(`model_0.png`など)ができます。Blender などで、glTF のバイナリ(`.glb`)に書き出したものを読みます。圧縮は切ってください。

- 三角形を、ボーンと材質ごとの部品に分けて、帯(トライアングルストリップ)につなぎます。HuC6273 は帯の途中で行列を替えられないので、1枚の三角形は、一番強く引かれているボーン1つに付きます。
- 部品は、そのまま HuC6273 のコマンドの列になっています。テクスチャのメモリに置いて、マクロとして動かせます。終わりの印(`0xBEEF`)は入っていません。
- 絵の大きさは 256x256 までです。1枚の面の中で繰り返す貼り方は、使えません。
- 絵は、そのまま取り出すだけです。BMP に直してから、`imageconv`で`.apic`にしてください。
- 動き(アニメーション)は、1つずつ`.amot`になります。別のファイルに入っている動きは、`--motion=walk.glb`のように足します(いくつでも並べられます)。ボーンは、名前で探します。
- 動きのキーは、ずれが小さいうちは間引きます。`--error=0.002`のように、ずれてよい長さをメートルで変えられます。
- `--bones=24`のように渡すと、ボーンをその数まで減らします。全部の動きを見て、親にまとめてもずれの小さいものから選びます。行列の計算と、動きのデータが減って、関節の継ぎ目も少なくなります。物を持たせる手など、残したいボーンは`--keep=RightHand`のように指定します(いくつでも並べられます)。
- 拡大する動きと、形だけが変わる動き(モーフ)は、変換しません。

`.amdl`の中身です。数はどれも、下の桁が先です。

| 順番 | 中身 |
|---|---|
| 見出し(16バイト) | 種類(25)、0、ボーンの数、材質の数、部品の数、0(各2バイト)、この後のバイト数(4バイト) |
| 大きさ(8バイト) | 頂点の座標の 1.0 の長さ(4バイト。1m = 65536)、ボーンの名前の場所(4バイト。ファイルの先頭から数えたバイト数) |
| ボーン(24バイトずつ) | 親の番号(2バイト。なければ -1)、名前の位置(2バイト。名前の場所から数えたバイト数)、親から見た向き(クォータニオン x y z w。各2バイト、1.0 = 32767)、親から見た位置(x y z。各4バイト、1m = 65536)。親は、必ず先に出てくる |
| 材質(8バイトずつ) | 絵の番号(2バイト。なければ 0xFFFF)、0(2バイト)、色(R G B A。各1バイト) |
| 部品(12バイトずつ) | ボーンの番号、材質の番号(各2バイト)、コマンドの始まり、長さ(各4バイト。2バイトで1つと数える) |
| コマンド | 三角形の帯。絵があれば`u v x y z nx ny nz`、なければ`x y z nx ny nz`の並び。座標は、ボーンから見た位置 |
| 名前 | ボーンの名前(UTF-8)。1つずつ、0 で終わる |

`.amot`の中身です。時刻は 1秒 = 60 です。

| 順番 | 中身 |
|---|---|
| 見出し(16バイト) | 種類(24)、0、動くボーンの数、長さ(各2バイト)、回転のキーの数、この後のバイト数(各4バイト) |
| 目次(16バイトずつ) | ボーンの番号、回転のキーの数、位置のキーの数、0(各2バイト)、最初の回転のキーの番号、最初の位置のキーの番号(各4バイト) |
| 回転のキー(12バイトずつ) | 時刻、次のキーまでの長さの逆数(1.0 = 32768。最後のキーは 0)、親から見た向き(クォータニオン x y z w。1.0 = 32767)(各2バイト) |
| 位置のキー(16バイトずつ) | 時刻、次のキーまでの長さの逆数(各2バイト)、親から見た位置(x y z。各4バイト、1m = 65536)。4バイトの境目から始まる |

キーの間は、`前の値 + (後ろの値 - 前の値) × (今の時刻 - 前の時刻) × 逆数`です。割り算は要りません。回転も、同じ式で混ぜるだけで、長さを1に直す必要はありません。そのときのずれも入れて、キーを打ってあります。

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
