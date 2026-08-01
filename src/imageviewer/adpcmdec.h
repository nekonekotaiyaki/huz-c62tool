//--------------------------------------------------------------------------------------------------
// File		: adpcmdec.h
// Desc		: adpcmデコーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__ADPCM_DECODER_H__
#define	__ADPCM_DECODER_H__

#include "common.h"
#include "adp_common.h"
#include <vector>

class AdpcmDecoder {
public:
	AdpcmDecoder();
	virtual ~AdpcmDecoder();
	void reset();
	void exec(s16 *output, s16 input);

private:
	ADP_STATE	mState;
};

#endif	// __ADPCM_DECODER_H__

