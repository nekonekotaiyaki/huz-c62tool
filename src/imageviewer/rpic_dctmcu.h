//--------------------------------------------------------------------------------------------------
// File		: rpic_dctmcu.h
// Desc		: DCT MCU
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_DCT_MCU_H__
#define	__RPIC_DCT_MCU_H__

#include "common.h"

namespace RPIC {

// MCU
class DctMcu {
public:
	DctMcu(s32 *dct, u8 *yuv);
	virtual ~DctMcu();

	inline float *data() {
		return (mBuffer);
	}
	inline u8 *correct_yuv() {
		return (mCorrectYUV);
	}
private:
	float	mBuffer[6 * 64];
	u8		mCorrectYUV[3];
};

// MCUブロック MCUx16
class DctMcuBlock {
public:
	DctMcuBlock(DctMcu *table[]);
	virtual ~DctMcuBlock();
	inline DctMcu *mcu(s32 index) {
		return (mMcuTable[index]);
	}
private:
	DctMcu	*mMcuTable[16];
};

}	// RPIC

#endif	// __RPIC_DCT_MCU_H__
