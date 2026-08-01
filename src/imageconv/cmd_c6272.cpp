//--------------------------------------------------------------------------------------------------
// File		: cmd_c6272.cpp
// Desc		: c6272コマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_c6272.h"
#include "cmd_common.h"
#include "c62img.h"
#include "kingenc.h"
#include <stdio.h>

extern "C" {
#include "argtable3/argtable3.h"
}

//--------------------------------------------------------------------------------------------------
// cmd_c6272
// Desc		: コマンド処理  
// Param	: 引数の数 
//			: 引数配列 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_c6272(int argc, char *argv[])
{
	struct arg_int *bpp = arg_int0(NULL, "bpp", "<2|4|8|16|24>", "bits per pixel (default: 16)");
	struct arg_lit *tile = arg_lit0(NULL, "tile", "tile mode 8x8");
	struct arg_lit *clut = arg_lit0(NULL, "clut", "output clut file");
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infiles = arg_strn(NULL, NULL, "<file>", 1, MAXFILES, "input bmp files");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { bpp, tile, clut, outfile, infiles, help, end };

	bpp->ival[0] = 16; // default

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: imageconv c6272");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "imageconv c6272");
		fprintf(stderr, "Try 'imageconv c6272 --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --bpp チェック
	s32 bppVal = bpp->ival[0];
	const s32 validBpp[] = { 2, 4, 8, 16, 24 };
	bool bppOk = false;
	for (s32 i = 0; i < 5; i++) {
		if (bppVal == validBpp[i]) {
			bppOk = true;
			break;
		}
	}
	if (!bppOk) {
		fprintf(stderr, "c6272: --bpp must be 2, 4, 8, 16 or 24\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// フォーマット決定
	s32 format = (tile->count > 0) ? C62IMG_TYPE_KCG : C62IMG_TYPE_KPIC;
	bool outputClut = (clut->count > 0);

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
	KingEncoder enc(format, outputClut, bppVal);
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
	return (((err == 0) ? 0 : -1));
}

