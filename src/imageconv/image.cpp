//--------------------------------------------------------------------------------------------------
// File		: image.cpp
// Desc		: イメージ 
//--------------------------------------------------------------------------------------------------
#include "image.h"
#include <string.h>

//--------------------------------------------------------------------------------------------------
// Image
// Desc		: コンストラクタ 
// Param	: データ 
//			: データ幅 
//			: 幅 
//			: 高さ 
//			: ビット深度 
//			: フォーマット 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Image::Image(u8 *data, u32 pitch, u32 w, u32 h, u32 bpp, u32 format)
{
	mData = data;
	mWidth = w;
	mHeight = h;
	mPitch = pitch;
	mDepth = bpp;
	mFormat = format;
	mCharType = IMAGE_CHARTYPE_UNKNOWN;
}
//--------------------------------------------------------------------------------------------------
// ~Image
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Image::~Image()
{
	if (mData) {
		delete[] mData;
	}
}
//--------------------------------------------------------------------------------------------------
// makeCharacterTable
// Desc		: キャラクタ単位で分割する 
// Param	: 分割タイプ  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Image::makeCharacterTable(s32 type)
{
	// タイプがおかしい 
	if ((type != IMAGE_CHARTYPE_8x8) && (type != IMAGE_CHARTYPE_16x16)) {
		return (-1);
	}

	const s32 size = (type == IMAGE_CHARTYPE_8x8) ? 8 : 16;

	// 指定サイズで分割するため 
	if (((mWidth % size) != 0) || ((mHeight % size) != 0)) {
		return (-1);
	}

	// 空っぽにする 
	mCharacterTable.clear();

	// キャラの数 
	s32 cw = mWidth / size;
	s32 ch = mHeight / size;

	// テーブルを確保する 
	mCharacterTable.resize(cw * ch);

	// 回す 
	u8 *line[16];	// 最大 
	for (s32 y = 0; y < ch; y++) {

		// キャラクタごとのスキャンラインの先頭ポインタ 
		for (s32 i = 0; i < size; i++) {
			u32 offset = ((y * size) + i) * mPitch;
			line[i] = mData + offset;
		}

		// 行の先頭ポインタをオフセットしていく 
		for (s32 x = 0; x < cw; x++) {
			CHARACTER *chr = &mCharacterTable[(y * cw) + x];

			// オフセットはビット深度よる 
			u32 offset = (x * size) * (mPitch / mWidth);
			for (s32 i = 0; i < size; i++) {
				chr->top[i] = line[i] + offset;
			}
		}
	}
	mCharType = type;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// getCharacterPixel
// Desc		: キャラクタからピクセルデータを取り出す 
// Param	: キャラクタインデックス 
//			: x（0-7 or 0-15）
//			: y（0-7 or 0-15）
// Return	: ピクセルデータ 
//--------------------------------------------------------------------------------------------------
u32 Image::getCharacterPixel(s32 index, s32 x, s32 y)
{
	// 未初期化？ 
	if ((mCharType != IMAGE_CHARTYPE_8x8) && (mCharType != IMAGE_CHARTYPE_16x16)) {
		return (0);
	}

	// オーバー？ 
	if ((index < 0) || (index >= (s32)mCharacterTable.size())) {
		return (0);
	}

			
	const s32 size = (mCharType == IMAGE_CHARTYPE_8x8) ? 8 : 16;

	// 0-7 or 0-15の間 
	if (((x < 0) || (x >= size)) || ((y < 0) || (y >= size))) {
		return (0);
	}

	// ライン 
	CHARACTER chr = mCharacterTable[index];
	u8 *line = (u8*)chr.top[y];

	// ピクセル  
	u32 pixel = 0;
	u32 depthBytes = mPitch / mWidth;
	u8 *p = line + depthBytes * x;
	memcpy(&pixel, p, depthBytes);
	return (pixel);
}
//--------------------------------------------------------------------------------------------------
// isCharacterSameColor
// Desc		: キャラクターの色がすべて一緒かどうか 
// Param	: キャラクタ番号 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool Image::isCharacterSameColor(s32 index)
{
	// キャラ分割していない 
	if ((mCharType != IMAGE_CHARTYPE_8x8) && (mCharType != IMAGE_CHARTYPE_16x16)) {
		return (false);
	}

	const u32 size = (mCharType == IMAGE_CHARTYPE_8x8) ? 8 : 16;
	s32 pixel = getCharacterPixel(index, 0, 0);
	for (s32 y = 0; y < size; y++) {
		for (s32 x = 0; x < size; x++) {
			if (pixel != getCharacterPixel(index, x, y)) {
				return (false);
			}
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// isCharacterSameTargetColor
// Desc		: キャラクターの色がすべて一緒かどうか 
// Param	: キャラクタ番号 
//			: 色データ 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool Image::isCharacterSameTargetColor(s32 index, u32 color)
{
	// キャラ分割していない 
	if ((mCharType != IMAGE_CHARTYPE_8x8) && (mCharType != IMAGE_CHARTYPE_16x16)) {
		return (false);
	}

	const u32 size = (mCharType == IMAGE_CHARTYPE_8x8) ? 8 : 16;
	s32 pixel = getCharacterPixel(index, 0, 0);

	// 色が一緒？ 
	if (pixel != color) {
		return (false);
	}

	// すべて一緒？ 
	for (s32 y = 0; y < size; y++) {
		for (s32 x = 0; x < size; x++) {
			if (pixel != getCharacterPixel(index, x, y)) {
				return (false);
			}
		}
	}
	return (true);
}

