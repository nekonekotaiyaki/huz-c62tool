//--------------------------------------------------------------------------------------------------
// File		: streamresampler.h
// Desc		: ストリーム用リサンプラ 
//--------------------------------------------------------------------------------------------------
#include "streamresampler.h"
#include <stdio.h>


//--------------------------------------------------------------------------------------------------
// StreamResampler
// Desc		: コンストラクタ 
// Param	: 出力サンプリング周波数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
StreamResampler::StreamResampler(float out_rate)
{
	s32 error;
	mState = src_new(SRC_SINC_FASTEST, 1, &error);
	mInSampleRate = 0;
	mOutSampleRate = out_rate;
	mRatio = 0;
	mInputFramesUsed = 0;
	mOutputFramesGen = 0;

	// エラった
	if (!mState) {
		fprintf(stderr, "libsamplerate initialize error.:%d\n", error);
	}
}
//--------------------------------------------------------------------------------------------------
// ~StreamResampler
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
StreamResampler::~StreamResampler()
{
	if (mState) {
		src_delete(mState);
	}
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: リサンプルの実行 
// Param	: 出力バッファ 
//			: 出力サンプル数 
//			: 入力バッファ 
//			: 入力サンプル数 
// Return	:  0=成功
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 StreamResampler::exec(float *destBuff, u32 outFrames, const float *srcBuff, u32 inFrames)
{
	if (!mState || (mRatio == 0)) {
		fprintf(stderr, "libsamplerate is not initialized.\n");
		return (-1);
	}

	SRC_DATA src_data = {};
	{
		src_data.data_in = srcBuff;
		src_data.input_frames = inFrames;
		src_data.data_out = destBuff;
		src_data.output_frames = outFrames;
		src_data.src_ratio = mRatio;
	}
	s32 result = src_process(mState, &src_data);
	if (result != 0) {
		fprintf(stderr, "src_process failed.:%d\n", result);
		return (-1);
	}
	mInputFramesUsed = src_data.input_frames_used;
	mOutputFramesGen = src_data.output_frames_gen;
	return (0);
}

