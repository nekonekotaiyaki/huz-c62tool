//--------------------------------------------------------------------------------------------------
// File		: resampler.cpp
// Desc		: リサンプラ 
//--------------------------------------------------------------------------------------------------
#include "resampler.h"
#include "wavreader/riffdefs.h"
#include <samplerate.h>
#include <stdio.h>

//--------------------------------------------------------------------------------------------------
// Resampler
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Resampler::Resampler()
{
}
//--------------------------------------------------------------------------------------------------
// ~Resampler
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Resampler::~Resampler()
{
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: リサンプル実行 
// Param	: 書き出し先ポインタへのポインタ 
//			: 書き出しサイズを受け取るポインタ 
//			: 書き出し周波数 
//			: 元データへのポインタ 
//			: 元データサイズ 
//			: 元データの周波数 
//			: 現在のフォーマット 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Resampler::exec(
	void **destBuff,
	u32 *destSize,
	u32 destFreq,
	const u8 *srcBuff,
	u32 srcSize,
	u32 srcFreq,
	u32 format)
{
	u32 channels = ((format == WAV_FORMAT_STEREO8) || (format == WAV_FORMAT_STEREO16)) ? 2 : 1;
	u32 bps = ((format == WAV_FORMAT_MONO8) || (format == WAV_FORMAT_STEREO8)) ? 8 : 16;
	u32 numSamples = srcSize / (channels * (bps / 8));

	// floatへ 
	float *inBuff = new float[numSamples * channels];
	{
		// -1から1へ 
		s32 n = (s32)(numSamples *channels);
		if (bps == 8) {
			for (s32 i = 0; i < n; i++) {
				inBuff[i] = ((float)srcBuff[i] - 128.0f) / 128.0f;
			}
		}
		else {
			s16 *p = (s16*)srcBuff;
			for (s32 i = 0; i < n; i++) {
				inBuff[i] = (float)p[i] / 32768.0f;
			}
		}
	}

	// 変換後バッファのメモリ確保  
	double ratio = (double)destFreq / (double)srcFreq;
	u32 numOutFrames = (u32)(numSamples * ratio * 1);
	float *outBuff = new float[numOutFrames * channels];

	// 設定 
	SRC_DATA src_data = {};
	{
		src_data.data_in = inBuff;
		src_data.input_frames = numSamples;
		src_data.data_out = outBuff;
		src_data.output_frames = numOutFrames;
		src_data.src_ratio = ratio;
		src_data.end_of_input = 1;
	}

	// リサンプル 
	s32 result = src_simple(&src_data, SRC_SINC_BEST_QUALITY, channels);
	if (result != 0) {
		delete[] inBuff;
		delete[] outBuff;
		fprintf(stderr, "cannot resample %d to %d\n", srcFreq, destFreq);
		return (-1);
	}

	// メモリ確保  
	numSamples = src_data.output_frames_gen;
	*destSize = numSamples * channels * (bps / 8);
	u8 *out = new u8[*destSize];

	// 戻す 
	if (bps == 8) {
		s32 n = numSamples * channels;
		for (s32 i = 0; i < n; i++) {
			// 0-255
			s32 sample = (s32)(outBuff[i] * 128.0f + 128.0f);
			if (sample < 0) {
				sample = 0;
			}
			if (sample > 255) {
				sample = 255;
			}
			out[i] = (u8)sample;
		}
	}
	else {
		s16 *p = (s16*)out;
		s32 n = numSamples * channels;
		for (s32 i = 0; i < n; i++) {
			// -32768-32767
			s32 sample = (s32)(outBuff[i] * 32768.0f);
			if (sample < -32768) {
				sample = -32768;
			}
			if (sample > 32767) {
				sample = 32767;
			}
			p[i] = (s16)sample;
		}
	}

	*destBuff = (void*)out;

	delete[] inBuff;
	delete[] outBuff;
	return (0);	
}
