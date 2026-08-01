//--------------------------------------------------------------------------------------------------
// File		: adpcmchan.cpp
// Desc		: ADPCMチャンネル 
//--------------------------------------------------------------------------------------------------
#include "adpcmchan.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

//--------------------------------------------------------------------------------------------------
// AdpcmChannel
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AdpcmChannel::AdpcmChannel()
{
	mFifo = new AudioFifo(ADP_FIFO_SIZE);
	mDecoder = new AdpcmDecoder();
	mResampler = new StreamResampler(ADP_OUT_FREQ);

	// デフォルト 
	mVolume = 1.0f;
	mPan = 0.0f;
	mIsPlaying = false;
	mIsInterpEnabled = false;

	// クリア 
	reset();
}
//--------------------------------------------------------------------------------------------------
// ~AdpcmChannel
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AdpcmChannel::~AdpcmChannel()
{
	delete mFifo;
	delete mDecoder;
	delete mResampler;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmChannel::reset()
{
	mFifo->clear();
	mDecoder->reset();

	// queueを破棄  
	if (!mBuffer.empty()) {
		std::queue<s16> emptyBuffer;
		std::swap(mBuffer, emptyBuffer);
	}

	// 保管データを破棄 
	memset(mDecodedSamples, 0, sizeof(s16)*4);
	memset(mStepBases, 0, sizeof(float)*4);
	memset(mStepDeltas, 0, sizeof(float)*4);
	mLastFinalSample = 0.0f;
}
//--------------------------------------------------------------------------------------------------
// fetch
// Desc		: バッファからデータをデコーダーにフェッチ 
// Param	:  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmChannel::fetch()
{
	// データがない 
	if (mBuffer.empty()) {
		return;
	}

	// データ取り出し 
	s16 input = mBuffer.front();
	mBuffer.pop();

	// デコード 
	//printf("fetch input: %04x\n", (u16)input);
	fetch(mDecodedSamples, input);

	// 32kHzに変換するための準備 
	static const float inv32768 = 1.0f / 32768.0f;	// -1-0に変換するため 
	float currentBase = mLastFinalSample;
	for (s32 i = 0; i < 4; i++) {
		float currentTarget = mDecodedSamples[i] * inv32768;
		mStepBases[i] = currentBase;
		mStepDeltas[i] = currentTarget - currentBase;
		currentBase = currentTarget;
	}

	// 最後のPCMを保存しておく 
	mLastFinalSample = currentBase;
}
//--------------------------------------------------------------------------------------------------
// fetch
// Desc		: 直接データを渡してデコーダーにフェッチ 
// Param	: 出力先のポインタ 
//			: 入力元データ（2byte）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmChannel::fetch(s16 *output, s16 input)
{
	mDecoder->exec(output, input);
}
//--------------------------------------------------------------------------------------------------
// process32k
// Desc		: ADPCMの処理。サンプルレートは32kHzとして動く 
// Param	: 現在のライン番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmChannel::process32k(u64 lineInPeriod)
{
	s32 lineInterval = (s32)fetchIntervalLines();

	// 1サンプルあたり何スロット(32kHz)使うか。
	// 32kHzなら 2ライン*2 / 4サンプル = 1スロット
	// 16kHzなら 4ライン*2 / 4サンプル = 2スロット
	//  8kHzなら 8ライン*2 / 4サンプル = 4スロット
	//  4kHzなら16ライン*2 / 4サンプル = 8スロット
	s32 slotsPerSample = lineInterval * 2 / 4;

	// idxをlineInPeriod毎に1つ進める
	s32 idx = (s32)lineInPeriod % 4;

	// ただしslotsPerSample>1の場合は複数ラインで同じidxを使う
    idx = ((s32)lineInPeriod / slotsPerSample) % 4;

	float out = mStepBases[idx];
	if (mIsInterpEnabled) {
		s32 subStep = ((s32)lineInPeriod % slotsPerSample) + 1;

		// 以下が補間の式 
		// PCM(n-1) + d(n) * (subStep / slotsPerSample)
		out = mStepBases[idx] + (mStepDeltas[idx] * (float)subStep / slotsPerSample);
	}

	// 常に2サンプルpush（1ライン=2スロット固定）
	mFifo->push(out);
	mFifo->push(out);

#if 0

	// 回す 
	for (s32 slot = 0; slot < 2; slot++) {
		s32 totalStep = (s32)lineInPeriod * 2 + slot;

		// どのサンプル区間か（0-3）
		s32 idx = totalStep / slotsPerSample % 4;

		// サンプル区間の進捗（1-slotsPerSample）
		s32 subStep = (totalStep % slotsPerSample) + 1;

		// 補間 
		float out = mStepBases[idx];
		if (mIsInterpEnabled) {

			// 以下が補間の式 
			// PCM(n-1) + d(n) * (subStep / slotsPerSample)
			out = mStepBases[idx] + (mStepDeltas[idx] * (float)subStep / slotsPerSample);
			mFifo->push(out);
		}
		else {
			mFifo->push(out);
		}
	}
#endif
}
//--------------------------------------------------------------------------------------------------
// get
// Desc		: 指定サンプル数をFIFOから取り出して、リサンプルして左右チャンネルで取り出す 
// Param	: 左の出力先 
//			: 右の出力先 
//			: 出力するサンプル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmChannel::get(float *outL, float *outR, u32 outSamples)
{
	if (!mIsPlaying) {
		return;
	}

	double resampleRate = mResampler->ratio();
	s32 inNeeded = (s32)ceil((double)outSamples / resampleRate) + 4;
	s32 available = (s32)mFifo->size();
	s32 inCount = std::min(inNeeded, available);
	if (inCount > 0) {
		std::vector<float> in(inCount);

		// 取り出し 
		mFifo->peek(in.data(), inCount);

		// リサンプル 
		std::vector<float> resampled(outSamples, 0.0f);
		mResampler->exec(resampled.data(), outSamples, in.data(), inCount);

		// ポップ 
		mFifo->pop(mResampler->inputFramesUsed());

		// ゲインをパンに従って振り分け 
		float gainL = (1.0f - mPan) * mVolume;
		float gainR = (1.0f + mPan) * mVolume;

		// コピー  
		s32 gen = mResampler->outputFramesGen();
		for (s32 i = 0; i < (s32)gen; i++) {
			//if (i < 4) printf("out[%d]=%f\n", i, resampled[i]);
			outL[i] += resampled[i] * gainL;
			outR[i] += resampled[i] * gainR;
		}
	}
}

