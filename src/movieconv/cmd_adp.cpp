//--------------------------------------------------------------------------------------------------
// File		: cmd_adp.cpp
// Desc		: adpコマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_adp.h"
#include "cmd_common.h"
#include <stdio.h>
#include <string.h>

extern "C" {
#include "argtable3/argtable3.h"
}

//--------------------------------------------------------------------------------------------------
// cmd_adp
// Desc		: コマンド処理 
// Param	: 引数の数 
//			: 引数配列 
//			: アプリ名 
//			: アプリバージョン 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_adp(int argc, char *argv[], const char *appName, const char *version)
{
	struct arg_int *sample = arg_int0(
		NULL, "sample", "<32|16|8|4>", "adpcm sample rate in kHz (default: 16)");
	struct arg_int *line = arg_int0(
		NULL, "line", "<263|262>", "video line num (default: 263)");
	struct arg_str *outfile = arg_str0(
		"o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infile = arg_str1(
		NULL, NULL, "<input>", "input movie file (anything ffmpeg can read)");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { sample, line, outfile, infile, help, end };

	// デフォルト値 
	sample->ival[0] = 16;
	line->ival[0] = 263;

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: movieconv adp");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "movieconv adp");
		fprintf(stderr, "Try 'movieconv adp --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --sample チェック 
	s32 sampleVal = sample->ival[0];
	if ((sampleVal != 32) && (sampleVal != 16) && (sampleVal != 8) && (sampleVal != 4)) {
		fprintf(stderr, "movieconv adp: --sample must be 32, 16, 8 or 4\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --line チェック 
	s32 lineVal = line->ival[0];
	if ((lineVal != 263) && (lineVal != 262)) {
		fprintf(stderr, "movieconv adp: --line must be 263 or 262\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// 入出力ファイル(outputfileは拡張子なしのベース名として保持する) 
	// -oが指定された場合はその値をそのまま使う(切り詰めない)。 
	// -oが無い場合のみ、入力ファイル名から拡張子を除去してベース名にする。 
	std::string inputfile = std::string(infile->sval[0]);
	std::string outputfile;
	if (outfile->count > 0) {
		outputfile = std::string(outfile->sval[0]);
	}
	else {
		size_t pos = inputfile.rfind('.');
		outputfile = (pos == std::string::npos) ? inputfile : inputfile.substr(0, pos);
	}

	arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));

	// 音声抽出(最終出力名へ直接。チャンネル数は動画から自動判別) 
	s32 chanVal;
	s32 result = ExtractAudioToAdp(inputfile, sampleVal, lineVal, outputfile, &chanVal);
	return (result);
}
