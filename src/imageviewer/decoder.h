//--------------------------------------------------------------------------------------------------
// File		: decoder.h
// Desc		: デコーダ基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__DECODER_H__
#define	__DECODER_H__

#include "common.h"

class Decoder {
public:
	Decoder();
	virtual ~Decoder();
	virtual s32 exec(u8 *image, u8 *clut) = 0;

	inline u32 width() {
		return (mWidth);
	}
	inline u32 height() {
		return (mHeight);
	}
	inline u32 pitch() {
		return (mPitch);
	}
	inline u8 *data() {
		return (mData);
	}

protected:
	u32 YUV16ToRGB(u16 src);
	u32 YUV24ToRGB(u32 src);
	u8 ClampU8(float v);
	void WriteRGB(u8 *dest, u32 rgb);
	void WriteBGR(u8 *dest, u32 rgb);
	void WritePixel(u32 rgb, s32 x, s32 y);

	u32 mWidth;
	u32	mHeight;
	u32	mPitch;
	u8	*mData;
};

#endif	// __DECODER_H__
