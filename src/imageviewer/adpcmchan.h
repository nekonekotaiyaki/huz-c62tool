//--------------------------------------------------------------------------------------------------
// File		: adpcmchan.h
// Desc		: ADPCMチャンネル 
//--------------------------------------------------------------------------------------------------
#ifndef	__ADPCM_CHANNEL_H__
#define	__ADPCM_CHANNEL_H__

#include "common.h"
#include "adpcmdec.h"
#include "audiofifo.h"
#include "streamresampler.h"
#include <queue>

// ADPCM出力定義 
#define	ADP_OUT_FREQ			(44100)
#define	ADP_OUT_FRAME_SAMPLES	(512)
#define	ADP_FIFO_SIZE			(65536)

class AdpcmChannel {
public:
	AdpcmChannel();
	virtual ~AdpcmChannel();

	void reset();
	void fetch();
	void fetch(s16 *output, s16 input);
	void process32k(u64 lineInPeriod);
	void get(float *outL, float *outR, u32 outSamples);

	inline void pushData(s16 data) {
		mBuffer.push(data);
	}

	inline void setFreqType(u32 type) {
		mFreqType = type;
	}
	inline u32 fetchIntervalLines() {
		return (32 >> mFreqType);
	}

	inline void setRate(u32 rate) {
		mResampler->init(rate);
	}
	inline void setInterpEnabled(bool f) {
		mIsInterpEnabled = f;
	}

	inline void setVolue(float vol) {
		mVolume = (vol < 0.0f) ? 0 : (vol > 1.0f) ? 1.0f : vol;
	}
	inline void setPan(float pan) {
		mPan = (pan < -1.0f) ? -1.0f : (pan > 1.0f) ? 1.0f : pan;
	}
	inline float volume() {
		return (mVolume);
	}
	inline float pan() {
		return (mPan);
	}
	inline void play() {
		mIsPlaying = true;
	}
	inline void stop() {
		mIsPlaying = false;
	}
	inline bool isPlaying() {
		return (mIsPlaying);
	}

	// デバッグ用 
	inline u32 fifoSize() {
		return (mFifo->size());
	}
	
private:
	AudioFifo		*mFifo;
	AdpcmDecoder	*mDecoder;
	StreamResampler	*mResampler;
	std::queue<s16>	mBuffer;

	s16		mDecodedSamples[4];	// 各サンプルのPCM値 
	float	mStepBases[4];		// 各サンプルの開始PCM値 
	float	mStepDeltas[4];		// 各サンプルの移動距離 d(n)
	float	mLastFinalSample;	// 前回のフェッチのPCM値 

	u32		mFreqType;
	float	mVolume;
	float	mPan;
	bool	mIsPlaying;
	bool	mIsInterpEnabled;
};

#endif	// __ADPCM_CHANNEL_H__
