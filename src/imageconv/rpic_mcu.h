//--------------------------------------------------------------------------------
// File		: rpic_mcu.h
// Desc		: rainbow picture MCU
//--------------------------------------------------------------------------------
#ifndef	__RPIC_MCU_H__
#define	__RPIC_MCU_H__

#include "common.h"
#include "image.h"
#include <string.h>

namespace RPIC {

// 8x8のデータサイズ（サブランプリング後）
class McuData {
public:
	McuData(Image *srcImg, u32 index, u32 colorNRL);
	virtual ~McuData();

	inline bool isSameColor() {
		return (mIsSameColor);
	}

	s32	Y[64];
	s32	U[16];
	s32	V[16];
private:
	void ClampPlane(s32 *plane, s32 num, s32 min, s32 max);

	bool	mIsSameColor;
};

// 16x16のMCU（McuData x4） 
class Mcu {
public:
	Mcu(McuData *lt, McuData *lb, McuData *rt, McuData *rb);
	virtual ~Mcu();

	inline McuData *leftTop() {
		return (mLeftTop);
	}
	inline McuData *rightTop() {
		return (mRightTop);
	}
	inline McuData *leftBottom() {
		return (mLeftBottom);
	}
	inline McuData *rightBottom() {
		return (mRightBottom);
	}
	inline bool isSameColor() {
		return (mLeftTop->isSameColor() &&
				mRightTop->isSameColor() &&
				mLeftBottom->isSameColor() &&
				mRightBottom->isSameColor());
	}

	inline float *sourceSample() {
		return (mSourceSample);
	}
	inline s32 *dctResult() {
		return (mDctResult);
	}

private:
	void CopyBlock();

	McuData *mLeftTop;
	McuData *mLeftBottom;
	McuData *mRightTop;
	McuData *mRightBottom;

	float	mSourceSample[6*64];
	s32		mDctResult[6*64];
};

// Mcuを16ラスター分 
class McuBlock {
public:
	McuBlock(s32 index, Mcu *mcu[], u32 num);
	virtual ~McuBlock();
	void getMcuPlanes(float *addr);
	void setMcuPlanes(s32 *addr);
	inline Mcu *mcu(s32 index) {
		return (mData[index]);
	}
private:
	s32	mIndex;
	Mcu	*mData[16];	// 256x16ラスター 
};

}	// RPIC

#endif	// __RPIC_MCU_H__
