//--------------------------------------------------------------------------------------------------
// File		: colorquant.h
// Desc		: 減色クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__COLOR_QUANTIZER_H__
#define	__COLOR_QUANTIZER_H__

#include "common.h"
#include <map>

class ColorQuantizer {
public:
	ColorQuantizer();
	virtual ~ColorQuantizer();
	s32 addPixels(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp);
	s32 buildPalletes();
	u8 *reduce(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, u8 target_bpp);
	u16 *reduce16(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, u8 target_bpp);
	u16 *makeClut(u8 target_bpp);
	u32 *srcClut(u8 bpp);

private:
	static bool CompPixelCount(const std::pair<u32,u32> &a, const std::pair<u32,u32> &b);

	std::map<u32, u32>	mPixelBuff;

	u32	mClut9[1<<9];
	u32	mClut8[1<<8];
	u32	mClut7[1<<7];
	u32	mClut6[1<<6];
	u32	mClut5[1<<5];
	u32	mClut4[1<<4];
	u32	mClut3[1<<3];
	u32	mClut2[1<<2];
};

#endif	// __COLOR_QUANTIZER_H__
