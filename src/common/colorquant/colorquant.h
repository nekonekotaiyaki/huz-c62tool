//--------------------------------------------------------------------------------------------------
// File		: colorquant.h
// Desc		: 減色クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__COLOR_QUANTIZER_H__
#define	__COLOR_QUANTIZER_H__

#include "common.h"
#include <map>
#include <vector>

class ColorQuantizer {
public:
	ColorQuantizer();
	virtual ~ColorQuantizer();
	void setKeyMask(u32 mask);
	s32 addPixels(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, const u8 *mask=nullptr);
	s32 buildPalletes();
	u16 *reduce16(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, u8 target_bpp, const u8 *mask=nullptr);
	u16 *makeClut(u8 target_bpp);
	u32 *srcClut(u8 bpp);

private:
	// 抜け色になってしまう番号か 
	inline bool IsKeyIndex(u32 index) {
		return ((index & mKeyMask) == 0);
	}

	typedef std::vector<std::pair<u32,u32> > ColorVec;	// 色、出現回数
	s32 MedianCut(u32 *out, ColorVec &colors, s32 k);
	s32 WidestAxis(const ColorVec &colors, s32 begin, s32 end, s32 *extent);
	u32 AverageColor(const ColorVec &colors, s32 begin, s32 end);
	static bool CompAxisY(const std::pair<u32, u32> &a, const std::pair<u32, u32> &b);
	static bool CompAxisU(const std::pair<u32, u32> &a, const std::pair<u32, u32> &b);
	static bool CompAxisV(const std::pair<u32, u32> &a, const std::pair<u32, u32> &b);
	static bool CompPixelCount(const std::pair<u32, u32> &a, const std::pair<u32, u32> &b);

	inline s32 AxisValue(u32 color, s32 axis) {
		return ((color >> (axis * 8)) & 0xff);
	}

	u32	mKeyMask;	// 番号のうち、このビットが全部0のものは使わない 
	std::map<u32, u32>	mPixelBuff;	// YUV844の色→出現回数 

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
