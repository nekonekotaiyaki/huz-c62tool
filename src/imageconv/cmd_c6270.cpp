//--------------------------------------------------------------------------------------------------
// File		: cmd_c6270.cpp
// Desc		: c6270コマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_c6270.h"
#include "cmd_common.h"
#include "c62img.h"
#include "supenc.h"
#include <stdio.h>

extern "C" {
#include "argtable3/argtable3.h"
}

//--------------------------------------------------------------------------------------------------
// cmd_c6270
// Desc		: コマンド処理 
// Param	: 引数の数 
//			: 引数配列 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_c6270(int argc, char *argv[])
{
	struct arg_int *bpp = arg_int0(NULL, "bpp", "<4|8>", "bits per pixel (default: 4)");
	struct arg_lit *spr = arg_lit0(NULL, "spr", "sprite mode 16x16 (default: bg 8x8)");
	struct arg_lit *clut = arg_lit0(NULL, "clut", "output clut file");
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infiles = arg_strn(NULL, NULL, "<file>", 1, MAXFILES, "input bmp files");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { bpp, spr, clut, outfile, infiles, help, end };

	bpp->ival[0] = 4;

	int nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: imageconv c6270");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "imageconv c6270");
		fprintf(stderr, "Try 'imageconv c6270 --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// 4bit or 8bit
	if ((bpp->ival[0] != 4) && (bpp->ival[0] != 8)) {
		fprintf(stderr, "c6270: --bpp must be 4 or 8.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// フォーマット決定
	s32 format = (spr->count > 0) ? C62IMG_TYPE_SSG : C62IMG_TYPE_SCG;
	bool outputClut = (clut->count > 0);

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
	SupEncoder enc(format, outputClut, bpp->ival[0]);
	for (int i = 0; i < (int)inputs.size(); i++) {
		Image *image = nullptr;
		Clut  *clut_data = nullptr;

		// bmpのロード 
		if (LoadBmp(inputs[i].c_str(), &image, &clut_data) < 0) {
			err++;
			continue;
		}

		// 処理 
		if (enc.exec(image, clut_data, outputs[i].c_str()) < 0) {
			err++;
		}

		// 破棄 
		delete image;
		if (clut_data) {
			delete clut_data;
		}
	}
	arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
	return ((err == 0) ? 0 : -1);
}

