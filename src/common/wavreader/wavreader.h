//--------------------------------------------------------------------------------------------------
// File		: wavreader.h
// Desc		: wavリーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__WAV_READER_H__
#define	__WAV_READER_H__

#include "common.h"
#include "riffdefs.h"
#include <stdio.h>

// リーダー 
class WavReader {
public:
	WavReader();
	virtual ~WavReader();
	s32 open(const char *filename);
	s32 close();
	s32 read(void *out, u32 size);
	s32 rewind();
	inline u32 size() {
		return (mSize);
	}
	inline u32 sampleRate() {
		return (mSampleRate);
	}
	inline u16 format() {
		return (mFormat);
	}
	inline u16 channels() {
		if ((mFormat == WAV_FORMAT_MONO8) ||
			(mFormat == WAV_FORMAT_MONO16)) {
			return (1);
		}
		return (2);
	}
	inline u16 bps() {
		if ((mFormat == WAV_FORMAT_MONO8) ||
			(mFormat == WAV_FORMAT_STEREO8)) {
			return (8);
		}
		return (16);
	}
private:
	FILE	*mFile;
	u32	mDataOffset;
	u32	mSize;
	u32	mSampleRate;
	u32	mFormat;
	u32	mBytesPerSec;
	u16	mBlockAlign;
};

#endif	// __WAV_READER_H__
