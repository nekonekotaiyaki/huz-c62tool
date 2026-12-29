//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: エントリ 
//--------------------------------------------------------------------------------------------------
#include "common.h"
#include "cmd_mix.h"
#include "cmd_rmpv.h"
#include "cmd_adp.h"
#include <string.h>
#include <stdio.h>

#define APP_NAME	("movieconv")
#define APP_VERSION	("0.02")

//--------------------------------------------------------------------------------------------------
// サブコマンドディスパッチテーブル 
//--------------------------------------------------------------------------------------------------
struct SUBCOMMAND {
	const char *name;
	int (*func)(int argc, char *argv[], const char *appName, const char *version);
};

static const SUBCOMMAND subcommands[] = {
	{ "mix",  cmd_mix },
	{ "rmpv", cmd_rmpv },
	{ "adp",  cmd_adp },
	{ nullptr, nullptr }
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
	printf("  movieconv mix  [--bpp=N] [--frame=N] [--sample=N] [--line=N] [--qc=N] [-o file] input\n");
	printf("  movieconv rmpv [--bpp=N] [--frame=N] [--qc=N] [-o file] input\n");
	printf("  movieconv adp  [--sample=N] [--line=N] [-o file] input\n");
	printf("\n");
	printf("  note: audio channels (mono/stereo) are auto-detected from the source movie.\n");
	printf("  note: --bpp=24 is dct, --bpp=7..4 is rle. rle outputs a .clut file too.\n");
	printf("\n");
	printf("COMMANDs:\n");
	printf("  mix   video + audio combined into a single .mix file\n");
	printf("  rmpv  video only, output as .rmpv (HuC6271 rainbow)\n");
	printf("  adp   audio only, output as .adp (HuC6230 adpcm, via audioconv)\n");
	printf("\n");
	printf("Common options:\n");
	printf("  -o <file>   output filename (without extension)\n");
	printf("  -h, --help  show help for each subcommand\n");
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

	// サブコマンド名 
	const char *subcmdName = argv[1];

	// サブコマンドチェック 
	for (s32 i = 0; subcommands[i].name; i++) {
		if (strcmp(subcmdName, subcommands[i].name) != 0) {
			continue;
		}

		// argv[1](サブコマンド名)を新しいargv[0]扱いにして渡す 
		return (subcommands[i].func(argc - 1, argv + 1, APP_NAME, APP_VERSION));
	}

	fprintf(stderr, "movieconv: unknown subcommand '%s'\n", subcmdName);
	fprintf(stderr, "Try 'movieconv' for usage.\n");
	return (-1);
}
