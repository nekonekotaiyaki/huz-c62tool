//--------------------------------------------------------------------------------------------------
// File		: audiofifo.h
// Desc		: オーディオ用フィーフォ 
//--------------------------------------------------------------------------------------------------
#ifndef	__AUDIO_FIFO_H__
#define	__AUDIO_FIFO_H__

#include "common.h"
#include <vector>
#include <atomic>

class AudioFifo {
public:
	AudioFifo(u32 size) {
		mHead = 0;
		mTail = 0;
		mSize = size;
		mBuffer = std::vector<float>(mSize);
	}
	virtual ~AudioFifo() { }

	void push(float value) {
		mBuffer[mTail] = value;
		mTail = (mTail + 1) % mSize;
	}
	u32 pop(u32 n) {
		u32 available = size();
		u32 count = (n > available) ? available : n;
		mHead = (mHead + count) % mSize;
		return (count);
	}
	u32 peek(float *dest, u32 n) {
		u32 available = size();
		u32 count = (n > available) ? available : n;
		for (s32 i = 0; i < (s32)count; i++) {
			dest[i] = mBuffer[(mHead + i) % mSize];
		}
		return (count);
	}

	inline u32 size() {
		return (mTail + mSize - mHead) % mSize;
	}
	inline void clear() {
		mHead = 0;
		mTail = 0;
	}

private:
	std::vector<float>	mBuffer;
	std::atomic<u32>	mHead;
	std::atomic<u32>	mTail;
	u32	mSize;
};

#endif	// __AUDIO_FIFO_H__
