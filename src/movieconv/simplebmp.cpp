//--------------------------------------------------------------------------------------------------
// File		: simplebmp.cpp
// Desc		: 簡易ビットマップクラス（24bit専用） 
//--------------------------------------------------------------------------------------------------
#include "simplebmp.h"
#include <stdio.h>
#include <string.h>

//--------------------------------------------------------------------------------------------------
// SimpleBitmap
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SimpleBitmap::SimpleBitmap()
{
}
//--------------------------------------------------------------------------------------------------
// ~SimpleBitmap
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SimpleBitmap::~SimpleBitmap()
{
}

//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// ReadImage 
// Desc		: イメージを読み込み 
// Param	: 入力ファイル 
//			: イメージ幅を受け取るポインタ 
//			: イメージ高さを受け取るポインタ 
//			: イメージのバイト幅を受け取るポインタ 
//			: イメージの
//--------------------------------------------------------------------------------------------------
s32 SimpleBitmap::ReadImage(
	const char *file, u32 *w, u32 *h, u32 *pitch, u16 *bpp, u8 **img, u32 **clut)
{
	// 開く 
	FILE *fp = fopen(file, "rb");
	if (!fp) {
		fprintf(stderr, "read error: %s\n", file);
		return (-1);
	}

	// 読み込み 
	u8 *bmpFile;
	{
		// サイズ 
		fseek(fp, 0, SEEK_END);
		u32 size = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// 読み込み 
		bmpFile = new u8[size];
		fread(bmpFile, size, 1, fp);

		// 閉じ 
		fclose(fp);
	}

	// イメージ取り出し 
	u8 *p = bmpFile;

	// ビットマップかどうか 
	u16 type;
	memcpy(&type, p, 2);
	if (type != 0x4d42) {
		fprintf(stderr, "bitmap format error.\n");
		return (-1);
	}

	// FileHeaderをスキップ 
	p += 14;

	// InfoHeaderの取り出し 
	p += 4;	// biSize
	memcpy(w, p, 4); p += 4;
	memcpy(h, p, 4); p += 4;
	p += 2;	// biPlanes
	memcpy(bpp, p, 2); p += 2;

	// 24ではない 
	if (*bpp != 24) {
		if ((*bpp != 4) || (*bpp != 8)) {
			fprintf(stderr, "invalid bitmap bit count.\n");
			return (-1);
		}

		// カラーテーブル 
		if (*clut) {

			// パレット数 
			u32 biClrUsed;
			p += 16;
			memcpy(&biClrUsed, p, 4); p += 8;
	
			// パレットを確保 
			u32 numCluts = (1 << *bpp);
			*clut = new u32[numCluts];
			memset(*clut, 0, sizeof(u32)*numCluts);
	
			// パレットを読み込む 
			memcpy(*clut, p, sizeof(u32)*biClrUsed);
		}
	}
	else {
		if (clut) {
			*clut = nullptr;
		}
	}

	// イメージ読み込み 
	*pitch = ALIGN(*w * (*bpp / 8), 4);

	// 4bitのときは半分 
	if (*bpp == 4) {
		*pitch /= 2;
	}

	// イメージバッファ 
	u32 size = *pitch * *h;
	*img = new u8[size];

	// bfOffBits
	u32 bfOffBits;
	memcpy(&bfOffBits, bmpFile + 10, 4);

	// 先頭 
	p = bmpFile + bfOffBits;
	memcpy(*img, p, size);

	// OK
	delete[] bmpFile;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// WriteImage
// Desc		: ビットマップイメージを出力する 
// Param	: ファイル名 
//			: 幅 
//			: 高さ 
//			: ピッチ 
//			: ビット深度 
//			: イメージ 
//			: パレット 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SimpleBitmap::WriteImage(const char *file, u32 w, u32 h, u32 pitch, u16 bpp, u8 *img, u32 *clut)
{
	// 開く 
	FILE *fp = fopen(file, "wb");
	if (!fp) {
		fprintf(stderr, "write error: %s\n", file);
		return (-1);
	}

	u32 clutNum = (bpp <= 8) ? (1 << bpp) : 0;
	u32 clutSize = sizeof(u32) * clutNum;
	u32 imgSize = pitch * h;

	struct INFOHEADER {
		u32 biSize;
		u32 biWidth;
		u32 biHeight;
		u16 biPlanes;
		u16 biBitCount;
		u32 biCompression;
		u32 biSizeImage;
		u32 biXPixelPerMeter;
		u32 biYPixelPerMeter;
		u32 biClrUsed;
		u32 biClrImportant;
	};
	INFOHEADER infoHeader = {
		40,
		w,
		h,
		1,
		(u16)bpp,
		0,
		imgSize,
		0,
		0,
		clutNum,
		0,
	};

	// ファイルヘッダ 
	u16 bfType = 0x4d42;
	u32 bfSize = 14+40+clutSize+imgSize;
	u16 bfReserved[2] = {0};
	u32 bfOffBits = 14+40+clutSize;

	// インフォヘッダ 
	//printf("%x,%x\n", bfSize, bfOffBits);

	// ファイルヘッダ 
	fwrite(&bfType, 2, 1, fp);
	fwrite(&bfSize, 4, 1, fp);
	fwrite(bfReserved, 4, 1, fp);
	fwrite(&bfOffBits, 4, 1, fp);

	// インフォヘッダ 
	fwrite(&infoHeader, sizeof(INFOHEADER), 1, fp);

	// カラーテーブル 
	//printf("bpp=%d, clutNum=%d, clutSize=%d\n", bpp, clutNum, clutSize);
	if (clutSize && clut) {
		fwrite(clut, clutSize, 1, fp);
	}

	// イメージ 
	fwrite(img, imgSize, 1, fp);

	// 閉じる 
	fclose(fp);
	return (0);
}

