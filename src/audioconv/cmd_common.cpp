//--------------------------------------------------------------------------------------------------
// File		: cmd_common.cpp
// Desc		: コマンド処理共通 
//--------------------------------------------------------------------------------------------------
#include "cmd_common.h"
#include "resampler.h"
#include "wavreader/wavreader.h"
#include <stdio.h>

//--------------------------------------------------------------------------------------------------
// LoadAndConvertWav
// Desc		: wavを読み込み、指定フォーマット/サンプルレートへ変換する 
// Param	: 入力ファイルパス 
//			: 変換後のサンプルレート 
//			: 変換後のフォーマット(WAV_FORMAT_*) 
//			: 変換後のpcmバッファを受け取るポインタへのポインタ 
//			: 変換後のpcmサイズを受け取るポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 LoadAndConvertWav(
	const std::string &inputfile,
	u32 sampleRate,
	u32 format,
	u8 **outPcm,
	u32 *outSize)
{
	WavReader wav = WavReader();
	u32 pcmSize = 0;
	u8 *pcm = nullptr;
	s32 result;

	// 読み込む 
	result = wav.open(inputfile.c_str());
	if (result < 0) {
		return (-1);
	}
	pcmSize = wav.size();
	pcm = new u8[pcmSize];
	result = wav.read(pcm, wav.size());
	if (result < 0) {
		delete[] pcm;
		return (-1);
	}
	wav.close();

	// 量子化ビット変換  
	{
		u16 bps = ((format == WAV_FORMAT_MONO8) || (format == WAV_FORMAT_STEREO8)) ? 8 : 16;
		if (wav.bps() != bps) {
			u32 numSamples = wav.size() / (wav.bps() / 8);
			u32 newPcmSize = 0;
			u8 *newPcm = nullptr;

			if (bps == 16) {
				newPcmSize = numSamples * 2;
				newPcm = new u8[newPcmSize];
				u8 *src = pcm;
				s16 *dest = (s16*)newPcm;
				for (s32 i = 0; i < (s32)numSamples; i++) {
					dest[i] = ((s32)src[i] - 128) << 8;
				}
			}
			else {
				newPcmSize = numSamples;
				newPcm = new u8[newPcmSize];
				s16 *src = (s16*)pcm;
				u8 *dest = newPcm;
				for (s32 i = 0; i < numSamples; i++) {
					s32 sample = src[i] >> 8;
					dest[i] = (u8)(sample + 128);
				}
			}
			delete[] pcm;
			pcm = newPcm;
			pcmSize = newPcmSize;
		}
	}

	// モノラルステレオ変換 
	{
		u16 channels = ((format == WAV_FORMAT_STEREO8) || (format == WAV_FORMAT_STEREO16)) ? 2 : 1;
		if (wav.channels() != channels) {
			u16 bps = ((format == WAV_FORMAT_MONO8) || (format == WAV_FORMAT_STEREO8)) ? 8 : 16;
			u32 numSamples = pcmSize / (bps / 8);
			u32 newPcmSize = 0;
			u8 *newPcm = nullptr;

			if (channels == 1) {
				newPcmSize = (numSamples / 2) * (bps / 8);
				newPcm = new u8[newPcmSize];
				if (bps == 8) {
					u8 *dest = newPcm;
					for (s32 i = 0; i < (s32)numSamples; i += 2) {
						u8 l = (s32)pcm[i+0];
						u8 r = (s32)pcm[i+1];
						s32 sample = ((s32)r + (s32)l) / 2;
						if (sample > 255) sample = 255;
						*dest = sample;
						dest++;
					}
				}
				else {
					s16 *src = (s16*)pcm;
					s16 *dest = (s16*)newPcm;
					for (s32 i = 0; i < (s32)numSamples; i += 2) {
						s16 l = src[i+0];
						s16 r = src[i+1];
						s32 sample = (s32)(r + l) / 2;
						sample = (s32)(sample * 1.4142f);
						if (sample < -32768) sample = -32768;
						if (sample > 32767) sample = 32767;
						*dest = (s16)sample;
						dest++;
					}
				}
			}
			else {
				newPcmSize = numSamples / (2 * bps / 8);
				newPcm = new u8[newPcmSize];
				if (bps == 8) {
					for (s32 i = 0; i < (s32)numSamples; i++) {
						u8 sample = pcm[i];
						newPcm[(i*2)+0] = sample;
						newPcm[(i*2)+1] = sample;
					}
				}
				else {
					s16 *src = (s16*)pcm;
					s16 *dest = (s16*)newPcm;
					for (s32 i = 0; i < (s32)numSamples; i++) {
						s16 sample = src[i];
						dest[(i*2)+0] = sample;
						dest[(i*2)+1] = sample;
					}
				}
			}
			delete[] pcm;
			pcm = newPcm;
			pcmSize = newPcmSize;
		}
	}

	// リサンプルする必要がある？ 
	if (wav.sampleRate() != sampleRate) {
		void *outBuff;
		u32 outSizeTmp;
		Resampler resampler = Resampler();
		result = resampler.exec(
			&outBuff, &outSizeTmp, sampleRate,
			pcm, pcmSize, wav.sampleRate(), format);
		if (result < 0) {
			delete[] pcm;
			fprintf(stderr, "cannot resample.\n");
			return (-1);
		}
		delete[] pcm;
		pcm = (u8*)outBuff;
		pcmSize = outSizeTmp;
	}

	*outPcm = pcm;
	*outSize = pcmSize;
	return (0);
}

