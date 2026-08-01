//--------------------------------------------------------------------------------------------------
// File		: clut.h
// Desc		: カラールックアップテーブル 
//--------------------------------------------------------------------------------------------------
#ifndef	__CLUT_H__
#define	__CLUT_H__

#include "common.h"

// フォーマット 
#define	CLUT_FORMAT_RGB		(0)
#define	CLUT_FORMAT_BGR		(1)
#define	CLUT_FORMAT_YUV		(2)		// YUV844


class Clut {
public:
	Clut(u8 *data, u32 num, u32 stride, u32 format);
	virtual ~Clut();
	u8 numBits();
	s32 convertRGBToBGR();
	s32 convertBGRToRGB();

	inline u8 *data() {
		return (mData);
	}
	inline u32 count() {
		return (mCount);
	}
	inline u32 stride() {
		return (mStride);
	}
	inline u32 format() {
		return (mFormat);
	}


private:
	u8	*mData;
	u32	mCount;
	u32	mStride;
	u32	mFormat;
};


#endif	// __CLUT_H__
