//--------------------------------------------------------------------------------------------------
// File		: bmpscaler.h
// Desc		: ビットマップスケーラー 
//--------------------------------------------------------------------------------------------------
#ifndef	__BITMAP_SCALER_H__
#define	__BITMAP_SCALER_H__

#include "common.h"
#include "simplebmp.h"

class BitmapScaler : public SimpleBitmap {
public:
	BitmapScaler();
	virtual ~BitmapScaler();
	s32 scaleAndOutput(const char *file);

	inline u32 width() {
		return (mWidth);
	}
	inline u32 height() {
		return (mHeight);
	}

private:
	u32	mWidth;
	u32	mHeight;
};

#endif	// __BITMAP_SCALER_H__
