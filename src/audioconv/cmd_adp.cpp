//--------------------------------------------------------------------------------------------------
// File		: cmd_adp.cpp
// Desc		: adpコマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_adp.h"
#include "cmd_common.h"
#include "adpcmenc.h"
#include "wavreader/riffdefs.h"
#include <stdio.h>
#include <string.h>

extern "C" {
#include "argtable3/argtable3.h"
}

// static functions
static s32 OutputADPCM(const char *filename, u32 format, u32 sampleRate, const u8 *pcm, u32 size);

//--------------------------------------------------------------------------------------------------
// cmd_adp
// Desc		: コマンド処理 
// Param	: 引数の数 
//			: 引数配列 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
int cmd_adp(int argc, char *argv[])
{
	struct arg_int *sample = arg_int0(NULL, "sample", "<32|16|8|4>", "output sample rate in kHz (default: 16)");
	struct arg_int *channels = arg_int0(NULL, "channels", "<1|2>", "number of channels (default: 2)");
	struct arg_int *line = arg_int0(NULL, "line", "<263|262>", "video line num (default: 263)");
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infile = arg_str1(NULL, NULL, "<wav>", "input wav file");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { sample, channels, line, outfile, infile, help, end };

	// デフォルト値 
	sample->ival[0]   = 16;
	channels->ival[0] = 2;
	line->ival[0]     = 263;

	s32 nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: audioconv adp");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "audioconv adp");
		fprintf(stderr, "Try 'audioconv adp --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --sample チェック(種別→実周波数はライン数と合わせて後で確定) 
	s32 sampleType = sample->ival[0];
	if ((sampleType != 32) && (sampleType != 16) && (sampleType != 8) && (sampleType != 4)) {
		fprintf(stderr, "audioconv adp: --sample must be 32, 16, 8 or 4\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --channels チェック 
	s32 channelsVal = channels->ival[0];
	if ((channelsVal != 1) && (channelsVal != 2)) {
		fprintf(stderr, "audioconv adp: --channels must be 1 or 2\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --line チェック 
	s32 lineVal = line->ival[0];
	if ((lineVal != 263) && (lineVal != 262)) {
		fprintf(stderr, "audioconv adp: --line must be 263 or 262\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}
	s32 lineType = (lineVal == 262) ? 1 : 0;

	// --sample種別 → 実サンプリングレート 
	u32 sampleRate;
	{
		s32 rates[][2] = {
			{31560, 31440},
			{15780, 15720},
			{ 7890,  7860},
			{ 3945,  3930},
		};
		switch (sampleType) {
		case 32: sampleRate = rates[0][lineType]; break;
		case 16: sampleRate = rates[1][lineType]; break;
		case 8:  sampleRate = rates[2][lineType]; break;
		case 4:  sampleRate = rates[3][lineType]; break;
		}
	}

	u32 format = (channelsVal == 1) ? WAV_FORMAT_MONO16 : WAV_FORMAT_STEREO16;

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

	// wav読み込み&変換 
	u8 *pcm = nullptr;
	u32 pcmSize = 0;
	if (LoadAndConvertWav(inputfile, sampleRate, format, &pcm, &pcmSize) < 0) {
		return (-1);
	}

	s32 result = 0;

	// ステレオのときは左右を分けて出力する 
	// HuC6230は各チャンネルをモノラルで持っているためステレオを渡しても意味がないため 
	if (format == WAV_FORMAT_STEREO16) {
		u32 monoSize = pcmSize / 2;
		u8 *pcmL = new u8[monoSize];
		u8 *pcmR = new u8[monoSize];

		u32 numSamples = pcmSize / 2;
		u32 numFrames = numSamples / 2;
		s16 *src = (s16*)pcm;
		s16 *destL = (s16*)pcmL;
		s16 *destR = (s16*)pcmR;
		for (s32 i = 0; i < (s32)numFrames; i++) {
			destL[i] = src[(i * 2) + 0];
			destR[i] = src[(i * 2) + 1];
		}
		delete[] pcm;

		u8 *adpBuffL, *adpBuffR;
		u32 adpSizeL, adpSizeR;
		AdpcmEncoder adp = AdpcmEncoder();
		adp.exec((void**)&adpBuffL, &adpSizeL, (const s16*)pcmL, monoSize);
		adp.exec((void**)&adpBuffR, &adpSizeR, (const s16*)pcmR, monoSize);
		delete[] pcmL;
		delete[] pcmR;

		std::string outL = outputfile + "_L.adp";
		if (OutputADPCM(outL.c_str(), WAV_FORMAT_MONO16, sampleRate, adpBuffL, adpSizeL) < 0) {
			fprintf(stderr, "cannot output left channel.\n");
			result = -1;
		}

		std::string outR = outputfile + "_R.adp";
		if (OutputADPCM(outR.c_str(), WAV_FORMAT_MONO16, sampleRate, adpBuffR, adpSizeR) < 0) {
			fprintf(stderr, "cannot output right channel.\n");
			result = -1;
		}

		delete[] adpBuffL;
		delete[] adpBuffR;
	}
	else {
		u8 *adpBuff;
		u32 adpSize;
		AdpcmEncoder adp = AdpcmEncoder();
		adp.exec((void**)&adpBuff, &adpSize, (const s16*)pcm, pcmSize);
		delete[] pcm;

		result = OutputADPCM((outputfile + ".adp").c_str(), format, sampleRate, adpBuff, adpSize);
		delete[] adpBuff;
	}

	if (result < 0) {
		fprintf(stderr, "cannot output file.\n");
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// OutputADPCM
// Desc		: adpファイルを書き出す 
// Param	: ファイル名 
//			: フォーマット 
//			: サンプル周波数 
//			: 書き出すデータへのポインタ 
//			: データサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
static s32 OutputADPCM(const char *filename, u32 format, u32 sampleRate, const u8 *pcm, u32 size)
{
	FILE *fp = fopen(filename, "wb");
	if (fp) {

		// ヘッダ 
		{
			u32 header[3] = {
				TAG_RIFF,
				8 + 16 + 8 + size,
				TAG_WAVE
			};
			fwrite(header, 12, 1, fp);
		}

		// フォーマット 
		{
			u16 channels = (format == WAV_FORMAT_MONO16) ? 1 : 2;
			u16	pcm_block_align = channels * 16 / 8;
			u16 pcm_bytes_per_sec = pcm_block_align * sampleRate;
			u16	adpcm_block_align = 0;
			u32	adpcm_bytes_per_sec = pcm_bytes_per_sec / 4;
			u16 adpcm_bits_per_sample = 4;
			u32 chunk[2] = { TAG_FMT, 16 };
			u32 waveFmt[4] = {
				(u32)((channels << 16) | (RIFF_FORMAT_ADPCM << 0)),
				sampleRate,
				adpcm_bytes_per_sec,
				(u32)((adpcm_bits_per_sample << 16) | (adpcm_block_align << 0)),
			};
			fwrite(chunk, 8, 1, fp);
			fwrite(waveFmt, 16, 1, fp);
		}

		// データ 
		{
			u32 chunk[2] = { TAG_DATA, size };
			fwrite(chunk, 8, 1, fp);
			fwrite(pcm, size, 1, fp);
		}

		fclose(fp);
		return (0);
	}
	return (-1);
}
