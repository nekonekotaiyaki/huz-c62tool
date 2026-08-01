//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: エントリ 
//--------------------------------------------------------------------------------------------------
#include "common.h"
#include "cmd_adp.h"
#include "cmd_pcm.h"
#include <string.h>
#include <stdio.h>

#define APP_NAME	("audioconv")
#define APP_VERSION	("0.02")

//--------------------------------------------------------------------------------------------------
// サブコマンドディスパッチテーブル 
//--------------------------------------------------------------------------------------------------
struct SUBCOMMAND {
	const char *name;
	int (*func)(int argc, char *argv[]);
};

static const SUBCOMMAND subcommands[] = {
	{ "adp", cmd_adp },
	{ "pcm", cmd_pcm },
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
	printf("  audioconv adp [--sample=N] [--channels=N] [--line=N] [-o file] input.wav\n");
	printf("  audioconv pcm [-o file] input.wav\n");
	printf("\n");
	printf("COMMANDs:\n");
	printf("  adp  HuC6230 ADPCM  - 4bit adpcm, sample rate 32/16/8/4kHz, 1/2ch\n");
	printf("  pcm  Raw PCM        - 44100Hz/stereo/16bit fixed (CD audio format)\n");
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
		return (subcommands[i].func(argc - 1, argv + 1));
	}

	fprintf(stderr, "audioconv: unknown subcommand '%s'\n", subcmdName);
	fprintf(stderr, "Try 'audioconv' for usage.\n");
	return (-1);
}
