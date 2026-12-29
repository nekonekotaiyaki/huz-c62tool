//--------------------------------------------------------------------------------------------------
// File		: cmd_rmpv.cpp
// Desc		: rmpvコマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_rmpv.h"
#include "cmd_common.h"
#include <stdio.h>
#include <string.h>

extern "C" {
#include "argtable3/argtable3.h"
}

//--------------------------------------------------------------------------------------------------
// cmd_rmpv
// Desc		: コマンド処理 
// Param	: 引数の数 
//			: 引数配列 
//			: アプリ名 
//			: アプリバージョン 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_rmpv(int argc, char *argv[], const char *appName, const char *version)
{
	struct arg_int *bpp = arg_int0(
		NULL, "bpp", "<24|7|6|5|4>", "24=dct, 7-4=rle with clut (default: 24)");
	struct arg_int *frame = arg_int0(
		NULL, "frame", "<30|20|15|12|10|6|5|4|3|2|1>", "frame rate (default: 15)");
	struct arg_int *qc = arg_int0(
		NULL, "qc", "<0-15|-1>", "DCT quantum coefficient, -1 for auto (default: -1), bpp=24 only");
	struct arg_str *outfile = arg_str0(
		"o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infile = arg_str1(
		NULL, NULL, "<input>", "input movie file (anything ffmpeg can read)");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { bpp, frame, qc, outfile, infile, help, end };

	// デフォルト値 
	bpp->ival[0] = 24;
	frame->ival[0] = 15;
	qc->ival[0] = -1;	// -1 = auto

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: movieconv rmpv");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "movieconv rmpv");
		fprintf(stderr, "Try 'movieconv rmpv --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --bpp チェック 
	s32 bppVal = bpp->ival[0];
	if ((bppVal != 24) && ((bppVal < 4) || (bppVal > 7))) {
		fprintf(stderr, "movieconv rmpv: --bpp must be 24, 7, 6, 5 or 4\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --frame チェック(60の約数で30以下) 
	s32 frameVal = frame->ival[0];
	if ((frameVal <= 0) || ((60 % frameVal) != 0) || (frameVal > 30)) {
		fprintf(stderr, "movieconv rmpv: --frame must be a divisor of 60 and <= 30\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --qc チェック(-1はauto、それ以外は0-15)
	s32 qcVal = qc->ival[0];
	if ((qcVal != -1) && ((qcVal < 0) || (qcVal > 15))) {
		fprintf(stderr, "movieconv rmpv: --qc must be between 0 and 15 (or omit for auto)\n");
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

	u16 width, height;
	std::string outRmpv = outputfile + ".rmpv";
	s32 result = ExtractVideoToRmpv(
		inputfile, bppVal, frameVal, qcVal, outRmpv, outputfile, &width, &height);
	return (result);
}
