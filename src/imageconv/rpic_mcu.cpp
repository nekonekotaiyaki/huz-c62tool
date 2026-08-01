//--------------------------------------------------------------------------------
// File		: rpic_mcu.cpp
// Desc		: rainbow picture MCU
//--------------------------------------------------------------------------------
#include "rpic_mcu.h"
#include "rpic_dct.h"
#include <stdio.h>
#include <math.h>
#include <algorithm>

namespace RPIC {

//--------------------------------------------------------------------------------
// McuData
// Desc		: コンストラクタ 
// Param	: 元画像 YUV24
//			: キャラクタインデックス 
// Return	: なし 
//--------------------------------------------------------------------------------
McuData::McuData(Image *srcImg, u32 index, u32 colorNRL)
{
	// 同じ色？ 
	mIsSameColor = srcImg->isCharacterSameTargetColor(index, colorNRL);

	// サブサンプリング 
	// YUV420
	// Imageの持っているピクセルはリトルエンディアンで、VUYの順なので注意 	

	// Y
	for (s32 i = 0; i < 8; i++) {
		for (s32 j = 0; j < 8; j++) {
			u32 pixel = srcImg->getCharacterPixel(index, j, i);
			s32 dest_index = (i * 8) + j;
			Y[dest_index] = (s32)(pixel & 0x0000ff) >> 0;
		}
	}

	// UV
	for (s32 i = 0; i < 8; i += 2) {
		for (s32 j = 0; j < 8; j += 2) {
			s32 sumU = 0;
			s32 sumV = 0;
			for (s32 dy = 0; dy < 2; dy++) {
				for (s32 dx = 0; dx < 2; dx++) {
					u32 pixel = srcImg->getCharacterPixel(index, j+dx, i+dy);
					sumU += (pixel & 0x00ff00) >> 8;
					sumV += (pixel & 0xff0000) >> 16;
				}
			}
			s32 dest_index = ((i / 2) * 4) + (j / 2);
			U[dest_index] = (s32)(sumU + 2) / 4;
			V[dest_index] = (s32)(sumV + 2) / 4;
		}
	}

	/*
	// ハフマンデコードに失敗しまくるのを防ぐためのおまじない 
	ClampPlane(Y, 64, -2, 2);
	ClampPlane(U, 16, -2, 2);
	ClampPlane(V, 16, -2, 2);
	*/
}
//--------------------------------------------------------------------------------
// ~McuData
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------
McuData::~McuData()
{
}
//--------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------
// ClampPlanes
// Desc		: 面の差分を一定の範囲で抑えて揺れを防ぎたい 
// Param	: 対象の面へのポインタ  
//			: 面のサイズ 
//			: 最小値 
//			: 最大値 
// Return	: なし 
//--------------------------------------------------------------------------------
void McuData::ClampPlane(s32 *plane, s32 num, s32 min, s32 max)
{
	// 平均を出す 
	s32 av = 0;
	for (s32 i = 0; i < num; i++) {
		av += plane[i];
	}
	av = (av + (num / 2)) / num;

	// ずれを抑え込んでみる 
	for (int i = 0; i < num; i++) {
		s32 d = plane[i] - av;
		d = std::clamp(d, min, max);
		plane[i] = av + d;
	}
}

//--------------------------------------------------------------------------------
// Mcu
// Desc		: コンストラクタ  
// Param	: 左上 
//			: 左下 
//			: 右上 
//			: 右下 
// Return	: なし 
//--------------------------------------------------------------------------------
Mcu::Mcu(McuData *lt, McuData *lb, McuData *rt, McuData *rb)
{
	mLeftTop = lt;		// index0
	mLeftBottom = lb;	// index1
	mRightTop = rt;		// index2
	mRightBottom = rb;	// index3

	CopyBlock();
}
//--------------------------------------------------------------------------------
// ~Mcu
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------
Mcu::~Mcu()
{
	if (mLeftTop) {
		delete mLeftTop;
	}
	if (mLeftBottom) {
		delete mLeftBottom;
	}
	if (mRightTop) {
		delete mRightTop;
	}
	if (mRightBottom) {
		delete mRightBottom;
	}
}
//--------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------
// CopyBlock
// Desc		: ブロック位置に合わせてコピー 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------
void Mcu::CopyBlock()
{
	McuData *srcData[] = {
		mLeftTop,
		mLeftBottom,
		mRightTop,
		mRightBottom,
	};

	// Y
	for (s32 i = 0; i < 4; i++) {
		float *destY = &mSourceSample[i * 64];
		s32 *srcY = &srcData[i]->Y[0];
		for (s32 j = 0; j < 64; j++) {
			destY[j] = (float)(srcY[j] - 0x80);
		}
	}

	// Chroma
	// 各面に再配置する 
	float *destU = &mSourceSample[4 * 64];
	float *destV = &mSourceSample[5 * 64];
	for (s32 i = 0; i < 4; i++) {
		s32 *srcU = &srcData[i]->U[0];
		s32 *srcV = &srcData[i]->V[0];
		for (s32 y = 0; y < 4; y++) {
			for (s32 x = 0; x < 4; x++) {
				s32 dest_x = ((i >> 1) * 4) + x;
				s32 dest_y = ((i & 1) * 4) + y;
				s32 destIdx = (dest_y * 8) + dest_x;
				s32 srcIdx = (y * 4) + x;
				destU[destIdx] = (float)(srcU[srcIdx] - 0x80);
				destV[destIdx] = (float)(srcV[srcIdx] - 0x80);
			}
		}
	}
}

//--------------------------------------------------------------------------------
// McuBlock
//--------------------------------------------------------------------------------
// McuBlock
// Desc		: コンストラクタ 
// Param	: インデックス 
//			: MCUテーブル  
//			: 数 
// Return	: なし 
//--------------------------------------------------------------------------------
McuBlock::McuBlock(s32 index, Mcu *mcu[], u32 num)
{
	for (s32 i = 0; i < (s32)num; i++) {
		if (i < 16) {
			mData[i] = mcu[i];
		}
		else {
			mData[i] = nullptr;
		}
	}

	// ブロックインデックス 
	mIndex = index;
}
//--------------------------------------------------------------------------------
// ~McuBlock
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------
McuBlock::~McuBlock()
{
	for (s32 i = 0; i < 16; i++) {
		if (mData[i]) {
			delete mData[i];
		}
	}
}
//--------------------------------------------------------------------------------
// getMcuPlanes
// Desc		: ブロック中のMCUのサンプリングデータを取得する 
// Param	: 受取先ポインタ 
// Return	: なし 
//--------------------------------------------------------------------------------
void McuBlock::getMcuPlanes(float *addr)
{
	for (s32 i = 0; i < 16; i++) {
		memcpy(addr, mData[i]->sourceSample(), sizeof(float)*6*64);
		addr += (6*64);
	}
}
//--------------------------------------------------------------------------------
// setMcuPlanes
// Desc		: ブロック中のMCUのDCTデータを設定する 
// Param	: 設定元ポインタ 
// Return	: なし 
//--------------------------------------------------------------------------------
void McuBlock::setMcuPlanes(s32 *addr)
{
	for (s32 i = 0; i < 16; i++) {
		s32 *resultAddr = mData[i]->dctResult();
		memcpy(resultAddr, addr, sizeof(s32)*6*64);

		/*
		for (s32 j = 0; j < 6; j++) {
			s32 *src = addr + (j*64);
			s32 *dest = resultAddr + (j*64);
			memcpy(dest, src, sizeof(s32)*64);
		}
		*/
		addr += (6*64);
	}
}


}	// RPIC

