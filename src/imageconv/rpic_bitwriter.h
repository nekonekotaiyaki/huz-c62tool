//--------------------------------------------------------------------------------------------------
// File		: rpic_bitwriter.h
// Desc		: ビットライター 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_BITWRITER_H__
#define	__RPIC_BITWRITER_H__

#include "common.h"

namespace RPIC {

class BitWriter {
public:
	BitWriter(u32 size);
	virtual ~BitWriter();

	void writeHalf(u16 data);
	void writeByte(u8 data);
	void writeBit(u8 bit);
	void writeBits(u32 data, u32 count);
	void flushBits();

	inline u8 data(u32 index) {
		if (index < mSize) {
			return (mBuffer[index]);
		}
		return (0);
	}
	inline u8 *addr() {
		return (mBuffer);
	}
	inline u32 size() {
		return (mPosition);
	}
	inline u32 bitPosition() {
		return (mNumBits);
	}

private:
	u8	*mBuffer;
	u32	mSize;
	u32	mPosition;

	u32	mBitBuffer;
	u32	mBitCount;
	u32	mNumBits;
};

}	// RPIC
#endif	// __RPIC_BITWRITER_H__
