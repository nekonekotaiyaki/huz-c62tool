//--------------------------------------------------------------------------------------------------
// File		: cmd_c6271.cpp
// Desc		: c6271コマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_c6271.h"
#include "cmd_common.h"
#include "c62img.h"
#include "rainenc.h"
#include <stdio.h>

extern "C" {
#include "argtable3/argtable3.h"
}

//--------------------------------------------------------------------------------------------------
// cmd_c6271_dct
// Desc		: DCTサブコマンド 
// Param	: 引数の数 
//			: 引数配列 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_c6271_dct(int argc, char *argv[])
{
	struct arg_int *qc	= arg_int0(
		NULL, "qc", "<0-15|-1>", "DCT quantum coefficient, -1 for auto (default: -1=auto)");
	struct arg_str *nrl = arg_str0(NULL, "nrl", "<RRGGBB>", "enable NRL, set color as hex RGB");
	struct arg_dbl *gamma = arg_dbl0(NULL, "gamma","<0.3-0.7>","gamma value (default: 0.3)");
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infiles = arg_strn(NULL, NULL, "<file>", 1, MAXFILES, "input bmp files");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { qc, nrl, gamma, outfile, infiles, help, end };

	qc->ival[0]	= -1;   // -1 = auto
	gamma->dval[0] = 0.3;

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: imageconv c6271 dct");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "imageconv c6271 dct");
		fprintf(stderr, "Try 'imageconv c6271 dct --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --nrl パース
	bool useNRL = false;
	u32  rgbNRL = 0;
	if (nrl->count > 0) {
		if (strlen(nrl->sval[0]) != 6) {
			fprintf(stderr, "c6271 dct: --nrl must be exactly 6 hex digits (e.g. FF0000)\n");
			arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
			return (-1);
		}
		char *e = nullptr;
		long rgb = strtol(nrl->sval[0], &e, 16);
		if (e[0] != '\0') {
			fprintf(stderr, "c6271 dct: --nrl must be hex RGB (e.g. FF0000)\n");
			arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
			return (-1);
		}
		rgbNRL = (u32)rgb;
		useNRL = true;
	}

	// --qc チェック(-1はauto、それ以外は0-15)
	s32 qcVal = qc->ival[0];
	if ((qcVal != -1) && ((qcVal < 0) || (qcVal > 15))) {
		fprintf(stderr, "c6271 dct: --qc must be between 0 and 15 (or omit for auto)\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --gamma チェック
	float gammaVal = (float)gamma->dval[0];
	if ((gammaVal < 0.3f) || (gammaVal > 0.7f)) {
		fprintf(stderr, "c6271 dct: --gamma must be between 0.3 and 0.7\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// 出力ファイルリスト構築
	std::vector<std::string> inputs;
	std::vector<std::string> outputs;
	if (CollectInputFiles(infiles->sval, infiles->count, inputs) < 0) {
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}
	if (outfile->count > 0) {
		outputs.push_back(outfile->sval[0]);
	}
	BuildOutputFiles(inputs, outputs);

	// エンコード
	s32 err = 0;
	RainbowEncoder enc(C62IMG_TYPE_RPIC, false);
	enc.initDCT(useNRL, rgbNRL, qcVal, gammaVal);
	for (s32 i = 0; i < (s32)inputs.size(); i++) {
		Image *image = nullptr;
		Clut  *clut_data = nullptr;
		if (LoadBmp(inputs[i].c_str(), &image, &clut_data) < 0) {
			err++;
			continue;
		}
		if (enc.exec(image, clut_data, outputs[i].c_str()) < 0) {
			err++;
		}
		delete image;
		if (clut_data) {
			delete clut_data;
		}
	}

	arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
	return ((err == 0) ? 0 : -1);
}

//--------------------------------------------------------------------------------------------------
// cmd_c6271_rle
// Desc		: RLEサブコマンド 
// Param	: 引数の数 
//			: 引数配列 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_c6271_rle(int argc, char *argv[])
{
	struct arg_int *bpp = arg_int0(NULL, "bpp", "<4|5|6|7>", "bits per pixel (default: 4)");
	struct arg_lit *clut = arg_lit0(NULL, "clut",	"output clut file");
	struct arg_str *common = arg_str0(
		NULL, "common-clut", "<file>", "share one clut among all images, output filename (without extension)");
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infiles = arg_strn(NULL, NULL, "<file>", 1, MAXFILES, "input bmp files");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { bpp, clut, common, outfile, infiles, help, end };

	bpp->ival[0] = 4;

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: imageconv c6271 rle");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "imageconv c6271 rle");
		fprintf(stderr, "Try 'imageconv c6271 rle --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// 4bit, 5bit, 6bit, 7bit
	if ((bpp->ival[0] < 4) || (bpp->ival[0] > 7)) {
		fprintf(stderr, "c6271 rle: --bpp must be from 4 to 7.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// パレットを共有するときは、イメージごとのclutは出さない 
	bool useCommon = (common->count > 0);
	bool outputClut = (clut->count > 0) && !useCommon;

	std::vector<std::string> inputs;
	std::vector<std::string> outputs;
	if (CollectInputFiles(infiles->sval, infiles->count, inputs) < 0) {
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}
	if (outfile->count > 0) {
		outputs.push_back(outfile->sval[0]);
	}
	BuildOutputFiles(inputs, outputs);

	s32 err = 0;
	RainbowEncoder enc(C62IMG_TYPE_RPIC, outputClut);
	enc.initRLE(bpp->ival[0]);

	// 全イメージから色を集めて、共有するパレットを作る 
	if (useCommon) {
		for (s32 i = 0; i < (s32)inputs.size(); i++) {
			Image *image = nullptr;
			Clut  *clut_data = nullptr;
			if (LoadBmp(inputs[i].c_str(), &image, &clut_data) < 0) {
				err++;
				continue;
			}
			if (enc.addCommonColors(image, clut_data) < 0) {
				err++;
			}
			delete image;
			if (clut_data) {
				delete clut_data;
			}
		}
		if ((err > 0) || (enc.buildCommonClut(common->sval[0]) < 0)) {
			fprintf(stderr, "c6271 rle: cannot make common clut.\n");
			arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
			return (-1);
		}
	}

	for (s32 i = 0; i < (s32)inputs.size(); i++) {
		Image *image = nullptr;
		Clut  *clut_data = nullptr;
		if (LoadBmp(inputs[i].c_str(), &image, &clut_data) < 0) {
			err++;
			continue;
		}
		if (enc.exec(image, clut_data, outputs[i].c_str()) < 0) {
			err++;
		}
		delete image;
		if (clut_data) {
			delete clut_data;
		}
	}

	arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
	return ((err == 0) ? 0 : -1);
}

