//--------------------------------------------------------------------------------------------------
// File		: resampler.h
// Desc		: リサンプラ 
//--------------------------------------------------------------------------------------------------
#ifndef	__RESAMPLER_H__
#define	__RESAMPLER_H__

#include "common.h"

class Resampler {
public:
	Resampler();
	virtual ~Resampler();
	s32 exec(
		void **destBuff,
		u32 *destSize,
		u32 destFreq,
		const u8 *srcBuff,
		u32 srcSize,
		u32 srcFreq,
		u32 format);
};

#endif	// __RESAMPLER_H__
