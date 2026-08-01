//--------------------------------------------------------------------------------------------------
// File		: cmd_pcm.cpp
// Desc		: pcmコマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_pcm.h"
#include "cmd_common.h"
#include "wavreader/riffdefs.h"
#include <stdio.h>
#include <string.h>

extern "C" {
#include "argtable3/argtable3.h"
}

// static functions
static s32 OutputPCM(const char *filename, const u8 *pcm, u32 size);

//--------------------------------------------------------------------------------------------------
// cmd_pcm
// Desc		: コマンド処理 
// Param	: 引数の数 
//			: 引数配列 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_pcm(int argc, char *argv[])
{
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infile = arg_str1(NULL, NULL, "<wav>", "input wav file");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { outfile, infile, help, end };

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: audioconv pcm");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		printf("\n");
		printf("  note: pcm is fixed to 44100Hz / stereo / 16bit (CD audio format).\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "audioconv pcm");
		fprintf(stderr, "Try 'audioconv pcm --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// 入出力ファイル(outputfileは拡張子なしのベース名として保持する) 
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

	// pcmはCD音源固定:44100Hz / stereo / 16bit 
	u8 *pcm = nullptr;
	u32 pcmSize = 0;
	if (LoadAndConvertWav(inputfile, 44100, WAV_FORMAT_STEREO16, &pcm, &pcmSize) < 0) {
		return (-1);
	}

	// PCMを出力 
	s32 result = OutputPCM((outputfile + ".pcm").c_str(), pcm, pcmSize);
	delete[] pcm;

	if (result < 0) {
		fprintf(stderr, "cannot output file.\n");
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// OutputPCM
// Desc		: pcmファイルを書き出す 
//			: 書き出すデータへのポインタ 
//			: データサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
static s32 OutputPCM(const char *filename, const u8 *pcm, u32 size)
{
	FILE *fp = fopen(filename, "wb");
	if (fp) {
		fwrite(pcm, size, 1, fp);
		fclose(fp);
		return (0);
	}
	return (-1);
}

