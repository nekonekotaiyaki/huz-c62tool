//--------------------------------------------------------------------------------------------------
// File		: image.h
// Desc		: イメージ 
//--------------------------------------------------------------------------------------------------
#ifndef	__IMAGE_H__
#define	__IMAGE_H__

#include "common.h"
#include <vector>

#define	IMAGE_FORMAT_RGB		(0)
#define	IMAGE_FORMAT_BGR		(1)
#define	IMAGE_FORMAT_YUV		(2)
#define	IMAGE_FORMAT_INDEX		(3)

#define IMAGE_CHARTYPE_8x8		(0)
#define IMAGE_CHARTYPE_16x16	(1)
#define IMAGE_CHARTYPE_UNKNOWN	(-1)


class Image {
public:
	Image(u8 *data, u32 pitch, u32 w, u32 h, u32 bpp, u32 format);
	virtual ~Image();

	s32 makeCharacterTable(s32 type);
	u32 getCharacterPixel(s32 index, s32 x, s32 y);
	bool isCharacterSameColor(s32 index);
	bool isCharacterSameTargetColor(s32 index, u32 color);

	inline u32 size() {
		return (mPitch * mHeight);
	}
	inline u8 *data() {
		return (mData);
	}
	inline u32 width() {
		return (mWidth);
	}
	inline u32 height() {
		return (mHeight);
	}
	inline u32 pitch() {
		return (mPitch);
	}
	inline u32 depth() {
		return (mDepth);
	}
	inline u32 format() {
		return (mFormat);
	}

private:
	u8	*mData;
	u32	mWidth;
	u32	mHeight;
	u32	mPitch;
	u32	mDepth;
	u32	mFormat;
	s32	mCharType;

	struct CHARACTER {
		void *top[16];	// 最大16x16
	};
	std::vector<CHARACTER> mCharacterTable;
};

#endif	// __IMAGE_H__
