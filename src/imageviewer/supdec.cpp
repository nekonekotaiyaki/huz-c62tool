//--------------------------------------------------------------------------------------------------
// File		: supdec.cpp
// Desc		: HuC6270用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#include "supdec.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>

//--------------------------------------------------------------------------------------------------
// SupDecoder
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupDecoder::SupDecoder()
{
}
//--------------------------------------------------------------------------------------------------
// ~SupDecoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupDecoder::~SupDecoder()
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
s32 SupDecoder::exec(u8 *image, u8 *clut)
{
	// clutがない場合はエラー 
	if (!clut) {
		fprintf(stderr, "clut is null. 7up image needs clut.\n");
		return (-1);
	}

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

	// デコードする 
	s32 result = -1;
	switch (header->type) {
	case C62IMG_TYPE_SSG:
		result = DecodeSG(imageTop, clutTop, bpp, parameter->block_xnum, parameter->block_ynum);
		break;
	case C62IMG_TYPE_SCG:
		result = DecodeCG(imageTop, clutTop, bpp, parameter->block_xnum, parameter->block_ynum);
		break;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// DecodeSG
// Desc		: SGのデコードを行う 
// Param	: イメージ先頭 
//			: CLUT先頭 
//			: ビット深度 
//			: ブロックのX数 
//			: ブロックのY数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupDecoder::DecodeSG(u8 *imageTop, u8 *clutTop, u8 bpp, u8 block_xnum, u8 block_ynum)
{
	// データ面用 
	s32 blockW = block_xnum * 128;
	s32 blockH = block_ynum * 128;
	s32 pitch = blockW;
	s32 size = pitch * blockH;
	u8 *buff = new u8[size];
	memset(buff, 0, size);

	const u16 *cursor = (const u16*)imageTop;
	s32 planeCount = (bpp == 8) ? 2 : 1;

	// ニブルシフト 
	static const s32 nibbleShifts[2] = {0, 4};

	// デコード 
	for (s32 plane = 0; plane < planeCount; plane++) {
		for (s32 by = 0; by < block_ynum; by++) {
			for (s32 bx = 0; bx < block_xnum; bx++) {
				DecodeSGBlock(&cursor, buff, pitch, bx, by, nibbleShifts[plane]);
			}
		}
	}

	// 色を戻す 
	ApplyClut(buff, pitch, clutTop);
	delete[] buff;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// DecodeCG
// Desc		: CGのデコードを行う 
// Param	: イメージ先頭 
//			: CLUT先頭 
//			: ビット深度 
//			: ブロックのX数 
//			: ブロックのY数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupDecoder::DecodeCG(u8 *imageTop, u8 *clutTop, u8 bpp, u8 block_xnum, u8 block_ynum)
{
	// データ面用 
	s32 blockW = block_xnum * 128;
	s32 blockH = block_ynum * 128;
	s32 pitch = blockW;
	s32 size = pitch * blockH;
	u8 *buff = new u8[size];
	memset(buff, 0, size);

	const u16 *cursor = (const u16*)imageTop;
	s32 planeCount = (bpp == 8) ? 2 : 1;

	// ニブルシフト 
	static const s32 nibbleShifts[2] = {0, 4};

	// デコード 
	for (s32 plane = 0; plane < planeCount; plane++) {
		for (s32 by = 0; by < block_ynum; by++) {
			for (s32 bx = 0; bx < block_xnum; bx++) {
				DecodeCGBlock(&cursor, buff, pitch, bx, by, nibbleShifts[plane]);
			}
		}
	}

	// 色を戻す 
	ApplyClut(buff, pitch, clutTop);
	delete[] buff;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// DecodeSGBlock
// Desc		: SGブロック（128x128）のデコード 
// Param	: ソースアドレス 
//			: 出力先バッファ 
//			: バッファピッチ 
//			: ブロックX 
//			: ブロックY 
//			: ニブルシフト数（0=4bit、4=8bit） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupDecoder::DecodeSGBlock(
	const u16 **cursor, u8 *buff, s32 pitch, s32 bx, s32 by, s32 nibbleShift)
{
	for (s32 pair = 0; pair < 4; pair++) {
		for (s32 row = 0; row < 8; row++) {
			for (s32 col = 0; col < 2; col++) {
				s32 colInBlock = pair * 2 + col;
				s32 gx = bx * 8 + colInBlock;
				s32 gy = by * 8 + row;
				u8 *dest = buff + ((gy * 16) * pitch) + (gx * 16);
				UnpackSGPlane(cursor, dest, pitch, nibbleShift);
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// DecodeCGBlock
// Desc		: CGブロック（128x128）のデコード 
// Param	: ソースアドレス 
//			: 出力先バッファ 
//			: バッファピッチ 
//			: ブロックX 
//			: ブロックY 
//			: ニブルシフト数（0=4bit、4=8bit） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupDecoder::DecodeCGBlock(
	const u16 **cursor, u8 *buff, s32 pitch, s32 bx, s32 by, s32 nibbleShift)
{
	const s32 TILE_ROW = 128 / 8;
	const s32 TILE_COL = 128 / 8;
	for (s32 ty = 0; ty < TILE_COL; ty++) {
		for (s32 tx = 0; tx < TILE_COL; tx++) {
			s32 gx = bx * 16 + tx;
			s32 gy = by * 16 + ty;
			u8 *dest = buff + ((gy * 8) * pitch) + (gx * 8);
			UnpackCGPlane(cursor, dest, pitch, nibbleShift);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// UnpackSGPlane
// Desc		: SGビットプレーンのアンパックを行う 
// Param	: ソースアドレス 
//			: 出力先バッファ 
//			: バッファピッチ 
//			: ニブルシフト数（0=4bit、4=8bit） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupDecoder::UnpackSGPlane(const u16 **cursor, u8 *dest, s32 pitch, s32 nibbleShift)
{
	// ソースデータ 
	const u16 *sg0 = *cursor; *cursor += 16;
	const u16 *sg1 = *cursor; *cursor += 16;
	const u16 *sg2 = *cursor; *cursor += 16;
	const u16 *sg3 = *cursor; *cursor += 16;

	// 展開 
	for (s32 y = 0; y < 16; y++) {
		u8 *line = dest + (y * pitch);
		for (s32 x = 0; x < 16; x++) {
			u32 ch0 = (sg0[y] >> (15 - x)) & 1;
			u32 ch1 = (sg1[y] >> (15 - x)) & 1;
			u32 ch2 = (sg2[y] >> (15 - x)) & 1;
			u32 ch3 = (sg3[y] >> (15 - x)) & 1;
			u32 nibble = ch0 | (ch1 << 1) | (ch2 << 2) | (ch3 << 3);
			line[x] |= (u8)(nibble << nibbleShift);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// UnpackCGPlane
// Desc		: CGビットプレーンのアンパックを行う 
// Param	: ソースアドレス 
//			: 出力先バッファ 
//			: バッファピッチ 
//			: ニブルシフト数（0=4bit、4=8bit） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupDecoder::UnpackCGPlane(const u16 **cursor, u8 *dest, s32 pitch, s32 nibbleShift)
{
	// ソースデータ 
	const u16 *cg0 = *cursor; *cursor += 8;
	const u16 *cg1 = *cursor; *cursor += 8;
	
	// 展開 
	for (s32 y = 0; y < 8; y++) {
		u16 word0 = cg0[y];
		u16 word1 = cg1[y];
		u8 *line = dest + (y * pitch);
		for (s32 x = 0; x < 8; x++) {
			u32 ch0 = (word0 >> ( 7 - x)) & 1;
			u32 ch1 = (word0 >> (15 - x)) & 1;
			u32 ch2 = (word1 >> ( 7 - x)) & 1;
			u32 ch3 = (word1 >> (15 - x)) & 1;
			u32 nibble = ch0 | (ch1 << 1) | (ch2 << 2) | (ch3 << 3);
			line[x] |= (u8)(nibble << nibbleShift);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// ApplyClut
// Desc		: イメージバッファにカラーを書き込む 
// Param	: 展開したインデックスバッファ 
//			: バッファピッチ 
//			: CLUT先頭アドレス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupDecoder::ApplyClut(const u8 *buff, s32 pitch, u8 *clutTop)
{
	const u16 *clut = (const u16*)clutTop;
	for (s32 y = 0; y < mHeight; y++) {
		const u8 *srcLine = buff + (y * pitch);
		for (s32 x = 0; x < mWidth; x++) {
			u32 rgb = YUV16ToRGB(clut[srcLine[x]]);
			WritePixel(rgb, x, y);
		}
	}
}
