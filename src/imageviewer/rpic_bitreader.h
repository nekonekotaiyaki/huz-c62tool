//--------------------------------------------------------------------------------------------------
// File		: rpic_bitreader.h
// Desc		: ビットリーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_BITREADER_H__
#define	__RPIC_BITREADER_H__

#include "common.h"

namespace RPIC {

class BitReader {
public:
	BitReader(u8 *addr, u32 size);
	virtual ~BitReader();

	u32 peek(u32 bits);
	void skip(u32 bits);

	inline bool isExhausted() {
		return (restBits() < 9);
	}
	inline u32 numBits() {
		return (mNumBits);
	}
	inline u32 restBits() {
		return (mNumBits - mBitPos);
	}
	inline u32 restBytes() {
		return ((restBits() + 7) / 8);
	}
	inline u8 current() {
		return (mBuffer[mBitPos / 8]);
	}
	inline u32 bitPosition() {
		return (mBitPos);
	}
	inline u32 bytePosition() {
		return (mBitPos / 8);
	}

private:
	u8	*mBuffer;
	u32	mNumBits;
	u32	mBitPos;
};

}	// RPIC

#endif	// __RPIC_BITREADER_H__
