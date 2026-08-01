//--------------------------------------------------------------------------------------------------
// File		: streamresampler.h
// Desc		: ストリーム用リサンプラ 
//--------------------------------------------------------------------------------------------------
#ifndef	__STREAM_RESAMPLER_H__
#define	__STREAM_RESAMPLER_H__

#include "common.h"
#include <samplerate.h>


class StreamResampler {
public:
	StreamResampler(float out_rate);
	virtual ~StreamResampler();

	s32 exec(float *dest, u32 outFrames, const float *src, u32 inFrames);

	inline void init(float rate) {
		mInSampleRate = rate;
		mRatio = mOutSampleRate / mInSampleRate;
	}

	inline float inRate() {
		return (mInSampleRate);
	}
	inline float outRate() {
		return (mOutSampleRate);
	}
	inline double ratio() {
		return (mRatio);
	}
	inline long inputFramesUsed() {
		return (mInputFramesUsed);
	}
	inline long outputFramesGen() {
		return (mOutputFramesGen);
	}


private:
	SRC_STATE	*mState;
	float	mInSampleRate;
	float	mOutSampleRate;
	double	mRatio;
	long	mInputFramesUsed;
	long	mOutputFramesGen;

};

#endif	// __STREAM_RESAMPLER_H__
