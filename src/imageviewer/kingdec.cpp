//--------------------------------------------------------------------------------------------------
// File		: kingdec.cpp
// Desc		: HuC6272用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#include "kingdec.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>

//--------------------------------------------------------------------------------------------------
// KingDecoder
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingDecoder::KingDecoder()
{
}
//--------------------------------------------------------------------------------------------------
// ~KingDecoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingDecoder::~KingDecoder()
{
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: デコードしてビットマップにする 
// Param	: イメージファイル  
//			: CLUTファイル 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingDecoder::exec(u8 *image, u8 *clut)
{
	C62IMAGEHEADER *header = (C62IMAGEHEADER*)image;
	struct PARAMETER {
		u32	data_size;
		u8	block_xnum;
		u8	block_ynum;
		u8	padding[2];
	} *parameter = (PARAMETER*)&header->parameter[0];
	u8 bpp = header->bpp;
	u8 *imageTop = image + sizeof(C62IMAGEHEADER);
	u8 *clutTop = nullptr;
	u16 clutNum;

	// 情報 
	mWidth = header->width; 
	mHeight = header->height;
	mPitch = mWidth * 3;
	mData = new u8[mPitch * mHeight];

	// 零埋め 
	memset(mData, 0, mPitch * mHeight);

	// Clut
	if (clut) {
		C62IMAGEHEADER *clutHeader = (C62IMAGEHEADER*)clut;
		clutNum = clutHeader->size / sizeof(u16);	
		clutTop = clut + sizeof(C62IMAGEHEADER);

		// CLUTのサイズをチェック 
		if (bpp < 16) {
			if ((1 << bpp) > clutNum) {
				fprintf(stderr, "clut size is short.\n");
				return (-1);
			}
		}
	}
	else {
		if (bpp < 16) {
			fprintf(stderr, "bpp(%d) needs clut.\n", bpp);
			return (-1);
		}
	}

	// デコードする 
	s32 result = -1;
	switch (header->type) {
	case C62IMG_TYPE_KCG:
		result = DecodeTiledImage(
			imageTop, clutTop, bpp, parameter->block_xnum, parameter->block_ynum);
		break;
	case C62IMG_TYPE_KPIC:
		result = DecodeDotImage(imageTop, clutTop, bpp);
		break;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// DecodeTiledImage
// Desc		: 外部ブロックイメージのデコード 
// Param	: イメージデータポインタ 
//			: CLUTデータポインタ 
//			: イメージのビット深度 
//			: 横方向のブロック数（128x128） 
//			: 縦方法のブロック数（128x128）
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingDecoder::DecodeTiledImage(u8 *imageTop, u8 *clutTop, u8 bpp, u8 block_xnum, u8 block_ynum)
{
	// タイルあたりのオフセット 
	u32 stride = GetCharacterKramStride(bpp); 
	if (stride < 0) {
		fprintf(stderr, "invalid bit per pixel\n");
		return (-1);
	}

	u16 *clut = (u16*)clutTop;
	u16 *src = (u16*)imageTop;
	for (s32 by = 0; by < block_ynum; by++) {
		s32 y = by * 128;
		for (s32 bx = 0; bx < block_xnum; bx++) {
			s32 x = bx * 128;
			DecodeBlock(&src, clut, bpp, x, y, stride);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// DecodeDotImage
// Desc		: 内部ドットイメージのデコード 
// Param	: イメージデータポインタ 
//			: CLUTデータポインタ 
//			: イメージのビット深度 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingDecoder::DecodeDotImage(u8 *imageTop, u8 *clutTop, u8 bpp)
{
	u16 *src = (u16*)imageTop;
	u16 *clut = (u16*)clutTop;
	switch (bpp) {
	case 24:
		for (s32 y = 0; y < mHeight; y++) {
			for (s32 x = 0; x < mWidth; x += 2) {
				u8 u = (src[0] & 0xff00) >> 8;
				u8 v = (src[0] & 0x00ff) >> 0;
				u8 y1 = (src[1] & 0xff00) >> 8;
				u8 y0 = (src[1] & 0x00ff) >> 0;
				u32 rgb0 = YUV24ToRGB((y0 << 16) | (u << 8) | v);
				u32 rgb1 = YUV24ToRGB((y1 << 16) | (u << 8) | v);
				WritePixel(rgb0, x+0, y);
				WritePixel(rgb1, x+1, y);
				src += 2;
			}
		}
		break;
	case 16:
		for (s32 y = 0; y < mHeight; y++) {
			for (s32 x = 0; x < mWidth; x++) {
				u8 y0 = (*src & 0x00ff) >> 0;
				u8 u0 = (*src & 0x0f00) >> 8;
				u8 v0 = (*src & 0xf000) >> 12;
				u32 rgb = YUV16ToRGB((y0 << 8) | (u0 << 4) | v0);
				WritePixel(rgb, x, y);
				src++;
			}
		}
		break;
	case 8:
		for (s32 y = 0; y < mHeight; y++) {
			for (s32 x = 0; x < mWidth; x += 2) {
				u8 *p = (u8*)src;
				for (s32 i = 0; i < 2; i++) {
					u8 index = p[i] & 0xff;
					u32 rgb = YUV16ToRGB(clut[index]);
					WritePixel(rgb, x+i, y);
				}
				src++;
			}
		}
		break;
	case 4:
		for (s32 y = 0; y < mHeight; y++) {
			for (s32 x = 0; x < mWidth; x += 4) {
				u8 *p = (u8*)src;
				u8 index[4];
				index[0] = (p[0] >> 4) & 0xf;
				index[1] = (p[0] >> 0) & 0xf;
				index[2] = (p[1] >> 4) & 0xf;
				index[3] = (p[1] >> 0) & 0xf;
				for (s32 i = 0; i < 4; i++) {
					u32 rgb = YUV16ToRGB(clut[index[i]]);
					WritePixel(rgb, x+i, y);
				}
				src++;
			}
		}
		break;
	case 2:
		for (s32 y = 0; y < mHeight; y++) {
			for (s32 x = 0; x < mWidth; x += 8) {
				u8 *p = (u8*)src;
				u8 idx[8];
				idx[0] = (p[0] >> 6) & 0x3;
				idx[1] = (p[0] >> 4) & 0x3;
				idx[2] = (p[0] >> 2) & 0x3;
				idx[3] = (p[0] >> 0) & 0x3;
				idx[4] = (p[1] >> 6) & 0x3;
				idx[5] = (p[1] >> 4) & 0x3;
				idx[6] = (p[1] >> 2) & 0x3;
				idx[7] = (p[1] >> 0) & 0x3;
				for (s32 i = 0; i < 8; i++) {
					u32 rgb = YUV16ToRGB(clut[idx[i]]);
					WritePixel(rgb, x+i, y);
				}
				src++;
			}
		}
		break;
	}

	return (0);
}
//--------------------------------------------------------------------------------------------------
// GetCharacterKramStride
// Desc		: 16bit展開時のビット深度あたりのキャラクタ(8ドット)のバイト数を返す 
// Param	: ビット深度 
// Return	: バイト数 
//--------------------------------------------------------------------------------------------------
u32 KingDecoder::GetCharacterKramStride(u8 bpp)
{
	// キャラクタあたりのKRAM(16bit)のオフセット 
	switch (bpp) {
	case 24: return (64);
	case 16: return (64); 
	case 8: return (32);
	case 4: return (16);
	case 2: return (8);
	}
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// DecodeBlock
// Desc		: 外部ブロックイメージのデータブロック（128x128）のデコードを行う 
// Param	: ブロックの先頭ポインタ 
//			: CLUTの先頭ポインタ 
//			: ビット深度 
//			: ブロックX 
//			: ブロックY 
//			: タイルあたりのバイト幅  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingDecoder::DecodeBlock(u16 **src, u16 *clut, u8 bpp, s32 bxTop, s32 byTop, u32 stride)
{
	const s32 BLOCK_TILE_COLS = 16;	// 128 / 8
	const s32 BLOCK_TILE_ROWS = 16;	// 128 / 8
	for (s32 ty = 0; ty < BLOCK_TILE_COLS; ty++) {
		s32 y = byTop + ty * 8;
		for (s32 tx = 0; tx < BLOCK_TILE_ROWS; tx++) {
			s32 x = bxTop + tx * 8;
			DecodeTile(*src, clut, bpp, x, y);
			(*src) += stride;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// DecodeTile
// Desc		: ブロックからタイルを取り出す 
// Param	: タイルの先頭ポインタ 
//			: CLUTの先頭ポインタ 
//			: ビッド深度 
//			: タイルX 
//			: タイルY 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingDecoder::DecodeTile(u16 *tile, u16 *clut, u8 bpp, s32 txTop, s32 tyTop)
{
	switch (bpp) {
	case 24:
		// Y0Y1UV = 32bit = 2ピクセル 
		for (s32 i = 0; i < 32; i++) {
			u16 hi = tile[i * 2 + 0];
			u16 lo = tile[i * 2 + 1];
			u8 y0 = (hi & 0x00ff) >> 0;
			u8 y1 = (hi & 0xff00) >> 8;
			u8 u = (lo & 0x00ff) >> 0;
			u8 v = (lo & 0xff00) >> 8;
			u32 p0 = YUV24ToRGB((y0 << 16) | (u << 8) | v);
			u32 p1 = YUV24ToRGB((y1 << 16) | (u << 8) | v);
			s32 cx0 = txTop + (i * 2 + 0) % 8;
			s32 cy0 = tyTop + (i * 2 + 0) / 8;
			s32 cx1 = txTop + (i * 2 + 1) % 8;
			s32 cy1 = tyTop + (i * 2 + 1) / 8;
			WritePixel(p0, cx0, cy0);
			WritePixel(p1, cx1, cy1);
		}
		break;
	case 16:
		// UVY = 16bit = 1ピクセル 
		for (s32 i = 0; i < 64; i++) {
			u8 u = (tile[i] & 0xf000) >> 12;
			u8 v = (tile[i] & 0x0f00) >> 8;
			u8 y = (tile[i] & 0x00ff) >> 0;
			u32 p = YUV16ToRGB((y << 8) | (u << 4) | v);
			s32 cx = txTop + i % 8;
			s32 cy = tyTop + i / 8;
			WritePixel(p, cx, cy);
		}
		break;
	case 8:
		// p0, p1 = 16bit
		for (s32 i = 0; i < 32; i++) {
			u16 v = tile[i];
			u8 index0 = (v & 0xff00) >> 8; 
			u8 index1 = (v & 0x00ff) >> 0;
			u32 p0 = YUV16ToRGB(clut[index0]);
			u32 p1 = YUV16ToRGB(clut[index1]);
			s32 cx0 = txTop + (i * 2 + 0) % 8;
			s32 cy0 = tyTop + (i * 2 + 0) / 8;
			s32 cx1 = txTop + (i * 2 + 1) % 8;
			s32 cy1 = tyTop + (i * 2 + 1) / 8;
			WritePixel(p0, cx0, cy0);
			WritePixel(p1, cx1, cy1);
		}
		break;
	case 4:
		// p0, p1, p2, p3 = 16bit
		for (s32 i = 0; i < 16; i++) {
			u16 v = tile[i];
			for (s32 j = 0; j < 4; j++) {
				u8 index = (v >> (12 - (j * 4))) & 0x0f;
				u32 p = YUV16ToRGB(clut[index]);
				s32 cx = txTop + ((i * 4) + j) % 8;
				s32 cy = tyTop + ((i * 4) + j) / 8;
				WritePixel(p, cx, cy);
			}
		}
		break;
	case 2:
		// p0, p1, p2, p3, p4, p5, p6, p7 = 16bit
		for (s32 i = 0; i < 8; i++) {
			u16 v = tile[i];
			for (s32 j = 0; j < 8; j++) {
				u8 index = (v >> (14 - (j * 2))) & 0x03;
				u32 p = YUV16ToRGB(clut[index]);
				s32 cx = txTop + ((i * 8) + j) % 8;
				s32 cy = tyTop + ((i * 8) + j) / 8;
				WritePixel(p, cx, cy);
			}
		}
		break;
	}
}

