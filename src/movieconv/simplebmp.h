//--------------------------------------------------------------------------------------------------
// File		: simplebmp.h
// Desc		: 簡易ビットマップクラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__SIMPLE_BITMAP_H__
#define	__SIMPLE_BITMAP_H__

#include "common.h"

class SimpleBitmap {
public:
	SimpleBitmap();
	virtual ~SimpleBitmap();

protected:
	s32 ReadImage(const char *file, u32 *w, u32 *h, u32 *pitch, u16 *bpp, u8 **img, u32 **clut);
	s32 WriteImage(const char *file, u32 w, u32 h, u32 pitch, u16 bpp, u8 *img, u32 *clut);
};

#endif	// __SIMPLE_BITMAP_H__
