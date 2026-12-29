//--------------------------------------------------------------------------------------------------
// File		: cmd_mix.cpp
// Desc		: mixコマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_mix.h"
#include "cmd_common.h"
#include "mediautility.h"
#include "mixenc.h"
#include <stdio.h>
#include <string.h>

extern "C" {
#include "argtable3/argtable3.h"
}

//--------------------------------------------------------------------------------------------------
// cmd_mix
// Desc		: コマンド処理 
// Param	: 引数の数 
//			: 引数配列 
//			: アプリ名 
//			: アプリバージョン 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_mix(int argc, char *argv[], const char *appName, const char *version)
{
	struct arg_int *bpp = arg_int0(
		NULL, "bpp", "<24|7|6|5|4>", "24=dct, 7-4=rle with clut (default: 24)");
	struct arg_int *frame = arg_int0(
		NULL, "frame", "<30|20|15|12|10|6|5|4|3|2|1>", "frame rate (default: 15)");
	struct arg_int *sample = arg_int0(
		NULL, "sample", "<32|16|8|4>", "adpcm sample rate type in kHz (default: 16)");
	struct arg_int *line = arg_int0(
		NULL, "line", "<263|262>", "video line num (default: 263)");
	struct arg_int *qc = arg_int0(
		NULL, "qc", "<0-15|-1>", "DCT quantum coefficient, -1 for auto (default: -1), bpp=24 only");
	struct arg_str *outfile = arg_str0(
		"o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infile = arg_str1(
		NULL, NULL, "<input>", "input movie file (anything ffmpeg can read)");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { bpp, frame, sample, line, qc, outfile, infile, help, end };

	// デフォルト値 
	bpp->ival[0] = 24;
	frame->ival[0] = 15;
	sample->ival[0] = 16;
	line->ival[0] = 263;
	qc->ival[0] = -1;	// -1 = auto

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: movieconv mix");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "movieconv mix");
		fprintf(stderr, "Try 'movieconv mix --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --bpp チェック 
	s32 bppVal = bpp->ival[0];
	if ((bppVal != 24) && ((bppVal < 4) || (bppVal > 7))) {
		fprintf(stderr, "movieconv mix: --bpp must be 24, 7, 6, 5 or 4\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --frame チェック(60の約数で30以下) 
	s32 frameVal = frame->ival[0];
	if ((frameVal <= 0) || ((60 % frameVal) != 0) || (frameVal > 30)) {
		fprintf(stderr, "movieconv mix: --frame must be a divisor of 60 and <= 30\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --sample チェック 
	s32 sampleVal = sample->ival[0];
	if ((sampleVal != 32) && (sampleVal != 16) && (sampleVal != 8) && (sampleVal != 4)) {
		fprintf(stderr, "movieconv mix: --sample must be 32, 16, 8 or 4\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --line チェック 
	s32 lineVal = line->ival[0];
	if ((lineVal != 263) && (lineVal != 262)) {
		fprintf(stderr, "movieconv mix: --line must be 263 or 262\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --qc チェック(-1はauto、それ以外は0-15)
	s32 qcVal = qc->ival[0];
	if ((qcVal != -1) && ((qcVal < 0) || (qcVal > 15))) {
		fprintf(stderr, "movieconv mix: --qc must be between 0 and 15 (or omit for auto)\n");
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

	s32 result;

	// 音声抽出(一時ファイル。チャンネル数は動画から自動判別) 
	s32 chanVal;
	result = ExtractAudioToAdp(inputfile, sampleVal, lineVal, "tmp", &chanVal);
	if (result < 0) {
		return (-1);
	}

	// 映像抽出(一時ファイル。clutは最終出力名で作る) 
	u16 width, height;
	result = ExtractVideoToRmpv(
		inputfile, bppVal, frameVal, qcVal, "tmp.rmpv", outputfile, &width, &height);
	if (result < 0) {
		return (-1);
	}

	// ミックス 
	fprintf(stdout, "output MIX...");
	fflush(stdout);

	MediaUtility nul = MediaUtility("nul");
	std::string out = outputfile + ".mix";
	MixEncoder enc = MixEncoder(appName, version);
	if (chanVal == 1) {
		result = enc.mixAndOutput(
			out.c_str(), "tmp.rmpv", "tmp.adp", nullptr, lineVal == 262);
		nul.deleteFile("tmp.adp");
	}
	else {
		result = enc.mixAndOutput(
			out.c_str(), "tmp.rmpv", "tmp_L.adp", "tmp_R.adp", lineVal == 262);
		nul.deleteFile("tmp_L.adp");
		nul.deleteFile("tmp_R.adp");
	}
	nul.deleteFile("tmp.rmpv");

	if (result < 0) {
		nul.deleteFile(out.c_str());
		fprintf(stderr, "cannot output mix file.\n");
	}
	else {
		fprintf(stdout, "done.\n");
		fflush(stdout);
	}

	return (result);
}
