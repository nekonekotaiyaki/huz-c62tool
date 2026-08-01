//--------------------------------------------------------------------------------------------------
// File		: rpic_rram.h
// Desc		: RRAM
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_RRAM_H__
#define	__RPIC_RRAM_H__

#include "common.h"

namespace RPIC {

// RRAM 
class RRam {
public:
	RRam();
	virtual ~RRam();

	void reset();
	void writeMcu(s32 index, s32 *in);
	void readMcu(s32 index, s32 *out);
	void clearBack();
	void dump(s32 index);
	inline void swap() {
		mIndex ^= 1;
	}

private:
	u8	*mBuffer;
	u8	*mWork[2];
	s32	mIndex;
};

}	// RPIC

#endif	// __RPIC_RRAM_H__
