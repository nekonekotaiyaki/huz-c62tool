//--------------------------------------------------------------------------------------------------
// File		: adpcmenc.h
// Desc		: adpcmエンコーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__ADPCM_ENCODER_H__
#define	__ADPCM_ENCODER_H__

#include "common.h"
#include "adp/adp_common.h"

class AdpcmEncoder {
public:
	AdpcmEncoder();
	virtual ~AdpcmEncoder();
	void exec(void **destBuff, u32 *destSize, const s16 *srcBuff, u32 srcSize);
private:
	void Encode(u8 *adp, const s16 *pcm, u32 pcm_size);
};

#endif	// __ADPCM_ENCODER_H__
