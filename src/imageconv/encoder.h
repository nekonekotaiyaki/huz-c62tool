//--------------------------------------------------------------------------------------------------
// File		: encoder.h
// Desc		: エンコーダ基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__ENCODER_H__
#define	__ENCODER_H__

#include "common.h"
#include "image.h"
#include "clut.h"

class Encoder {
public:
	Encoder(s32 type, bool outputClut);
	virtual ~Encoder();
	virtual s32 exec(Image *image, Clut *clut, const char *outputfile) = 0;

protected:
	u32 BGRToRGB(u32 src);
	u16 RGBToYUV16(u32 src);
	u32 RGBToYUV24(u32 src);
	u8 ClampU8(s16 value);
	u8 ClampU8(s32 value);
	u8 ClampU8(double value);
	s32 OutputClut(Clut *clut, const char *outputfile);
	Image *ConvertToFullColorImage(Image *srcImg, Clut *clut);
	Image *ConvertFullColorToYuvImage(Image *srcImg);
	Image *Make128x128PaddedImage(Image *srcImg);
	u8 *MakeKeyColorMask(Image *srcImg, u32 w, u32 h);
	void SetKeyColor(u16 *yuvClut, Image *srcImg, Clut *srcClut);

	s32	mType;
	bool	mIsOutputClut;
};

#endif	// __ENCODER_H__
