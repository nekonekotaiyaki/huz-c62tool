//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: エントリ 
//--------------------------------------------------------------------------------------------------
#include "cmd_common.h"
#include "cmd_c6270.h"
#include "cmd_c6271.h"
#include "cmd_c6272.h"
#include "cmd_c6273.h"
#include <string.h>
#include <stdio.h>

#define APP_NAME	("imageconv")
#define APP_VERSION	("0.02")

//--------------------------------------------------------------------------------------------------
// デバイスディスパッチテーブル
//--------------------------------------------------------------------------------------------------
struct SUBCOMMAND {
	const char *name;
	int (*func)(int argc, char *argv[]);
};

struct COMMAND {
	const char *name;
	const SUBCOMMAND *subcmds; // nullptr = サブコマンドなし
	int (*func)(int argc, char *argv[]); // サブコマンドなしの場合
};

static const SUBCOMMAND c6271_subcmds[] = {
	{ "dct", cmd_c6271_dct },
	{ "rle", cmd_c6271_rle },
	{ nullptr, nullptr }
};

static const COMMAND devices[] = {
	{ "c6270", nullptr,		cmd_c6270 },
	{ "c6271", c6271_subcmds,  nullptr   },
	{ "c6272", nullptr,		cmd_c6272 },
	{ "c6273", nullptr,		cmd_c6273 },
	{ nullptr, nullptr,		nullptr   }
};


//--------------------------------------------------------------------------------------------------
// プロトタイプ 
//--------------------------------------------------------------------------------------------------
static void PrintUsage();


//--------------------------------------------------------------------------------------------------
// PrintUsage
// Desc		: ユーセージ表示 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void PrintUsage()
{
	printf("%s %s\n\n", APP_NAME, APP_VERSION);
	printf("Usage:\n");
	printf("  imageconv c6270 --bpp=[4|8] [--spr] [--clut] files...\n");
	printf("  imageconv c6271 dct [--qc=N] [--nrl=RRGGBB] [--gamma=N] [--clut] files...\n");
	printf("  imageconv c6271 rle [--bpp=4|5|6|7] [--clut] files...\n");
	printf("  imageconv c6272 --bpp=[2|4|8|16|24] [--tile] [--clut] files...\n");
	printf("  imageconv c6273 --mode=[i6c3|i5c4|i4c5|i3c6|index] [--clut] [--packet] files...\n");
	printf("\n");
	printf("COMMANDs:\n");
	printf("  c6270  HuC6270 7UP	  - tile (bg 8x8 / spr 16x16), 4/8bpp\n");
	printf("  c6271  HuC6271 RAINBOW  - dct (fullcolor MJPEG) / rle (7/6/5/4bpp palette)\n");
	printf("  c6272  HuC6272 KING	  - pixel/tile, 2/4/8/16/24bpp\n");
	printf("  c6273  HuC6273 AURORA   - pixel 16bit, 5 palette modes\n");
	printf("\n");
	printf("Common options:\n");
	printf("  -o <file>   output filename (without extension)\n");
	printf("  -h, --help  show help for each subcommand\n");
	printf("  @file	      read input filenames from file\n");
}

//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ 
// Param	: おまじない 
// Return	: おまじない 
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	if (argc < 2) {
		PrintUsage();
		return (0);
	}

	// コマンド名 
	const char *deviceName = argv[1];

	// コマンドチェック 
	for (s32 i = 0; devices[i].name; i++) {
		if (strcmp(deviceName, devices[i].name) != 0) {
			continue;
		}

		// 見つけた 
		const COMMAND *dev = &devices[i];

		// サブコマンドありデバイス（c6271）
		if (dev->subcmds) {
			if (argc < 3) {
				fprintf(stderr, "Usage: imageconv %s <subcommand> ...\n", deviceName);
				fprintf(stderr, "Subcommands:");
				for (s32 j = 0; dev->subcmds[j].name; j++) {
					fprintf(stderr, " %s", dev->subcmds[j].name);
				}
				fprintf(stderr, "\n");
				return (-1);
			}

			// サブコマンド取得 
			const char *subcmdName = argv[2];

			// サブコマンドチェック 
			for (s32 j = 0; dev->subcmds[j].name; j++) {
				if (strcmp(subcmdName, dev->subcmds[j].name) == 0) {
					// argv[2]以降を渡す（argv[0]はツール名として再構築）
					// argtable3はargv[0]をプログラム名として使うので差し替える
					argv[2] = argv[1]; // "c6271 dct" → argv[0]扱い
					return (dev->subcmds[j].func(argc - 2, argv + 2));
				}
			}
			fprintf(stderr, "imageconv %s: unknown subcommand '%s'\n", deviceName, subcmdName);
			return (-1);
		}

		// サブコマンドなしデバイス（c6270, c6272, c6273）
		//argv[1] = argv[0]; // デバイス名をargv[0]扱いにしない、そのまま渡す
		return (dev->func(argc - 1, argv + 1));
	}

	fprintf(stderr, "imageconv: unknown device '%s'\n", deviceName);
	fprintf(stderr, "Try 'imageconv' for usage.\n");
	return (-1);
}

