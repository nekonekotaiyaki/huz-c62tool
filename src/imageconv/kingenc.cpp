//--------------------------------------------------------------------------------------------------
// File		: kingenc.cpp
// Desc		: HuC6272用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#include "kingenc.h"
#include "c62img.h"
#include "colorquant/colorquant.h"
#include <stdio.h>
#include <string.h>
#include <vector>
#include <string>


//--------------------------------------------------------------------------------------------------
// KingEncoder
// Desc		: コンストラクタ 
// Param	: タイプ 
//			: CLUTを出力するかどうか 
//			: 出力ビット深度 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingEncoder::KingEncoder(s32 type, bool outputClut, s32 bpp)
	: Encoder(type, outputClut)
{
	mIsTiled = (type == C62IMG_TYPE_KCG);
	mTargetBpp = bpp;
}
//--------------------------------------------------------------------------------------------------
// ~KingEncoder
// Desc		: デストラクタ 
// Param	: タイプ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingEncoder::~KingEncoder()
{
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: 実行 
// Param	: 入力イメージ 
//			: 入力CLUT 
//			: 出力ファイル名 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingEncoder::exec(Image *image, Clut *clut, const char *outputfile)
{
	// サイズチェック 
	if ((image->width() > 256) || (image->height() > 256)) {
		fprintf(stderr, "king picture wdith and height must be 256 or less.\n");
		return (-1);
	}
	if (mIsTiled && (((image->width() % 8) != 0) || ((image->height() % 8) != 0))) {
		fprintf(stderr, "king tiled picture wdith and height must be multiple of 8.\n");
		return (-1);
	}

	s32 result;

	// 処理 
	switch (mTargetBpp) {
	case 24:
	case 16:
		result = OutputFullColor(outputfile, image, clut);
		break;
	default:
		result = OutputIndexColor(outputfile, image, clut);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// OutputFullColor
// Desc		: フルカラーイメージを出力する（16M、16K） 
// Param	: 出力ファイル名 
//			: イメージ 
//			: CLUT
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingEncoder::OutputFullColor(const char *outputfile, Image *image, Clut *clut)
{
	// 作業用のフルカラーイメージを生成  
	Image *srcImg = ConvertToFullColorImage(image, clut);

	// タイルとビットマップで分ける 
	std::vector<Image*> imgBlocks;
	u8 block_xnum = 0;
	u8 block_ynum = 0;
	if (mIsTiled) {

		// 128x128の倍数でバッファ拡張
		// バッファから8x8テーブルを生成する 
		Image *padImg = Make128x128PaddedImage(srcImg);
		padImg->makeCharacterTable(IMAGE_CHARTYPE_8x8);

		// 128x128に分ける 
		block_xnum = padImg->width() / 128;
		block_ynum = padImg->height() / 128;

		// 128x128ブロック毎のImageを生成する 
		for (u32 by = 0; by < block_ynum; by++) {
			for (u32 bx = 0; bx < block_xnum; bx++) {
				Image *blockImg = MakeBlockImage(padImg, bx, by);
				imgBlocks.push_back(blockImg);
			}
		}
		delete padImg;
	}
	else {
		Image *dotImg = MakeDotImage(srcImg);
		imgBlocks.push_back(dotImg);
	}

	
	// ヘッダ作成 
	C62IMAGEHEADER header = {
		(u8)mType,
		(u8)mTargetBpp,
		0,
		(u16)srcImg->width(),
		(u16)srcImg->height(),
		{0},
	};
	struct PARAMETER {
		u32 data_size;
		u8 block_xnum;
		u8 block_ynum;
		u8 padding[2];
	} *parameter = (PARAMETER*)&header.parameter[0];

	// ブロック数 
	parameter->data_size = imgBlocks.size() * imgBlocks[0]->size();
	parameter->block_xnum = block_xnum;
	parameter->block_ynum = block_ynum;

	// 書き出し 
	s32 result = 0;
	std::string fileExt = mIsTiled ? ".kcg" : ".kpic";
	std::string filename = std::string(outputfile) + fileExt;
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		for (s32 i = 0; i < (s32)imgBlocks.size(); i++) {
			Image *block = imgBlocks[i];
			fwrite(block->data(), block->size(), 1, fp);
		}
		fclose(fp);
	}
	else {
		result = -1;
		fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
	}

	// 破棄 
	for (s32 i = 0; i < (s32)imgBlocks.size(); i++) {
		delete imgBlocks[i];
	}
	delete srcImg;

	// OK
	return (result);
}
//--------------------------------------------------------------------------------------------------
// OutputIndexColor
// Desc		: インデックスカラーイメージを出力する（8bit, 4bit, 2bit） 
// Param	: 出力ファイル名 
//			: イメージ 
//			: CLUT
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingEncoder::OutputIndexColor(const char *outputfile, Image *image, Clut *clut)
{
	// カラーモードに合わせて減色する 
	Image *srcImg = ConvertToFullColorImage(image, clut);
	{
		// YUVにしてから減色する 
		Image *yuvImg = ConvertFullColorToYuvImage(srcImg);
		u8 *mask = MakeKeyColorMask(image, srcImg->width(), srcImg->height());
		ColorQuantizer cq;
		cq.addPixels(
			yuvImg->data(),
			yuvImg->width(),
			yuvImg->height(),
			yuvImg->pitch(),
			24,
			mask);
		cq.buildPalletes();
		u16 *reducedImg = cq.reduce16(
			yuvImg->data(),
			yuvImg->width(),
			yuvImg->height(),
			yuvImg->pitch(),
			24,
			mTargetBpp,
			mask);
		u32 reducedPitch = srcImg->width() * sizeof(u16);
		delete[] mask;
		delete yuvImg;

		// CLUTを書き出す 
		if (mIsOutputClut) {

			// CLUTを取得 
			u32 n = 1 << mTargetBpp;
			u16 *yuv = cq.makeClut(mTargetBpp);	// YUV844。Clutが所有する 

			// 抜け色を保存 
			SetKeyColor(yuv, image, clut);

			// 書き出し 
			Clut *newClut = new Clut((u8*)yuv, n, sizeof(u16), CLUT_FORMAT_YUV);
			s32 result = OutputClut(newClut, outputfile);
			delete newClut;
			if (result < 0) {
				delete srcImg;
				return (-1);
			}
		}

		// srcImgを作り直す 
		Image *plttImg = new Image(
			(u8*)reducedImg,
			reducedPitch,
			srcImg->width(),
			srcImg->height(),
			mTargetBpp,
			IMAGE_FORMAT_INDEX);

		// 設定し直し 
		delete srcImg;
		srcImg = plttImg;
	}

	// タイルとビットマップで分ける 
	std::vector<Image*> imgBlocks;
	u8 block_xnum = 0;
	u8 block_ynum = 0;
	if (mIsTiled) {

		// バッファから8x8テーブルを生成する 
		// 128x128の倍数でバッファ拡張
		Image *padImg = Make128x128PaddedImage(srcImg);
		padImg->makeCharacterTable(IMAGE_CHARTYPE_8x8);

		// 128x128に分ける 
		block_xnum = padImg->width() / 128;
		block_ynum = padImg->height() / 128;

		// 128x128ブロック毎のImageを生成する 
		for (u32 by = 0; by < block_ynum; by++) {
			for (u32 bx = 0; bx < block_xnum; bx++) {
				Image *blockImg = MakeBlockImage(padImg, bx, by);
				imgBlocks.push_back(blockImg);
			}
		}
		delete padImg;
	}
	else {
		Image *dotImg = MakeDotImage(srcImg);
		imgBlocks.push_back(dotImg);
	}
	
	// ヘッダ作成 
	C62IMAGEHEADER header = {
		(u8)mType,
		(u8)mTargetBpp,
		0,
		(u16)srcImg->width(),
		(u16)srcImg->height(),
		{0},
	};
	struct PARAMETER {
		u32 data_size;
		u8 block_xnum;
		u8 block_ynum;
		u8 padding[2];
	} *parameter = (PARAMETER*)&header.parameter[0];

	// ブロック数 
	parameter->data_size = imgBlocks.size() * imgBlocks[0]->size();
	parameter->block_xnum = block_xnum;
	parameter->block_ynum = block_ynum;

	// 書き出し 
	s32 result = 0;
	std::string fileExt = mIsTiled ? ".kcg" : ".kpic";
	std::string filename = std::string(outputfile) + fileExt;
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		for (s32 i = 0; i < (s32)imgBlocks.size(); i++) {
			Image *block = imgBlocks[i];
			fwrite(block->data(), block->size(), 1, fp);
		}
		fclose(fp);
	}
	else {
		result = -1;
		fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
	}

	// 破棄 
	for (s32 i = 0; i < (s32)imgBlocks.size(); i++) {
		delete imgBlocks[i];
	}
	delete srcImg;

	// OK
	return (result);
}

//--------------------------------------------------------------------------------------------------
// MakeBlockImage
// Desc		: 外部ブロックイメージの生成 
// Param	: 元イメージ 
//			: 128x128ブロックX位置
//			: 128x128ブロックY位置
// Return	: 生成したイメージ 
//--------------------------------------------------------------------------------------------------
Image *KingEncoder::MakeBlockImage(Image *padImg, u32 bx, u32 by)
{
	u8 *buf;
	u32 tile_size = 8 * 8;	// 8bit
	u32 format;
	if (mTargetBpp <= 8) {
		tile_size /= (8 / mTargetBpp);
		format = IMAGE_FORMAT_INDEX;
	}
	else {
		tile_size *= sizeof(u16);
		format = IMAGE_FORMAT_YUV;
	}

	// バッファ確保 
	const s32 BLOCK_TILE_COLS = 16;	// 128 / 8
	const s32 BLOCK_TILE_ROWS = 16;	// 128 / 8
	const u32 block_size = (BLOCK_TILE_ROWS * BLOCK_TILE_COLS) * tile_size;
	buf = new u8[block_size];
	memset(buf, 0, block_size);

	// パッキング 
	u8 *dest = buf;
	u32 cw = padImg->width() / 8;
	for (u32 ty = 0; ty < BLOCK_TILE_COLS; ty++) {
		for (u32 tx = 0; tx < BLOCK_TILE_ROWS; tx++) {
			u32 index = (by * BLOCK_TILE_COLS + ty) * cw + (bx * BLOCK_TILE_ROWS + tx);
			PackTile((u16**)&dest, padImg, index);
		}
	}

	// パックされているため１次元イメージとして作成する
	u32 data_size = (u32)(dest - buf);
	Image *blockImg = new Image(
		buf,
		data_size,	// 幅x高さ 
		data_size,	// 幅 
		1,			// 高さ 
		mTargetBpp,
		format);
	return (blockImg);
}
//--------------------------------------------------------------------------------------------------
// MakeDotImage
// Desc		: 内部ドットイメージ作成 
// Param	: 元イメージ 
// Return	: 生成したイメージ 
//--------------------------------------------------------------------------------------------------
Image *KingEncoder::MakeDotImage(Image *padImg)
{
	Image *dotImg;
	if (mTargetBpp < 16) {
		dotImg = PackIndexColorBitmap(padImg);
	}
	else {
		dotImg = PackFullColorBitmap(padImg);
	}
	return (dotImg);
}
//--------------------------------------------------------------------------------------------------
// PackTile
// Desc		: 外部ブロック処理 
// Param	: 出力先ポインタのポインタ 
//			: 元イメージ 
//			: タイルインデックス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingEncoder::PackTile(u16 **dest, Image *padImg, u32 index)
{
	if (mTargetBpp < 16) {
		PackIndexColorTile(dest, padImg, index);
	}
	else {
		PackFullColorTile(dest, padImg, index);
	}
}
//--------------------------------------------------------------------------------------------------
// PackIndexColorTile
// Desc		: インデックスカラー外部ブロックのピクセルパッキング 
// Param	: 出力先ポインタのポインタ 
//			: 元イメージ 
//			: タイルインデックス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingEncoder::PackIndexColorTile(u16 **dest, Image *image, u32 index)
{
	if (mTargetBpp == 2) {

		// 2bit インデックス 1dot = 2bit = 4dot
		for (s32 y = 0; y < 8; y++) {
			u8 p0 = (u8)image->getCharacterPixel(index, 0, y) & 0x3;
			u8 p1 = (u8)image->getCharacterPixel(index, 1, y) & 0x3;
			u8 p2 = (u8)image->getCharacterPixel(index, 2, y) & 0x3;
			u8 p3 = (u8)image->getCharacterPixel(index, 3, y) & 0x3;
			u8 p4 = (u8)image->getCharacterPixel(index, 4, y) & 0x3;
			u8 p5 = (u8)image->getCharacterPixel(index, 5, y) & 0x3;
			u8 p6 = (u8)image->getCharacterPixel(index, 6, y) & 0x3;
			u8 p7 = (u8)image->getCharacterPixel(index, 7, y) & 0x3;
			**dest = (p0 << 14)
				  | (p1 << 12)
				  | (p2 << 10)
				  | (p3 <<  8)
				  | (p4 <<  6)
				  | (p5 <<  4)
				  | (p6 <<  2)
				  | (p7 <<  0);
			(*dest)++;
		}
	}
	else if (mTargetBpp == 4) {

		// 4bit インデックス 1dot = 4bit = 2dot
		for (s32 y = 0; y < 8; y++) {
			for (s32 x = 0; x < 8; x += 4) {
				u8 p0 = (u8)image->getCharacterPixel(index, x+0, y) & 0xf;
				u8 p1 = (u8)image->getCharacterPixel(index, x+1, y) & 0xf;
				u8 p2 = (u8)image->getCharacterPixel(index, x+2, y) & 0xf;
				u8 p3 = (u8)image->getCharacterPixel(index, x+3, y) & 0xf;
				**dest = (p0 << 12) | (p1 << 8) | (p2 << 4) | p3;
				(*dest)++;
			}
		}
	}
	else {
		// 8bit インデックス 1dot = 8bit
		for (s32 y = 0; y < 8; y++) {
			for (s32 x = 0; x < 8; x += 2) {
				u8 p0 = (u8)image->getCharacterPixel(index, x+0, y) & 0xff;
				u8 p1 = (u8)image->getCharacterPixel(index, x+1, y) & 0xff;
				**dest = (p0 << 8) | p1;
				(*dest)++;
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// PackFullColorTile
// Desc		: フルカラー外部ブロックのピクセルパッキング 
// Param	: 出力先ポインタへのポインタ  
//			: 元イメージ  
//			: タイルインデックス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingEncoder::PackFullColorTile(u16 **dest, Image *image, u32 index)
{
	if (mTargetBpp == 24) {
		// 16Mカラー 2dot = 32bit [Y0][Y1][U][V]
		for (s32 y = 0; y < 8; y++) {
			for (s32 x = 0; x < 8; x += 2) {
				u32 p0 = BGRToRGB(image->getCharacterPixel(index, x+0, y));
				u32 p1 = BGRToRGB(image->getCharacterPixel(index, x+1, y));
				u32 yuv0 = RGBToYUV24(p0);
				u32 yuv1 = RGBToYUV24(p1);
				u8 y0 = (yuv0 & 0xff0000) >> 16;
				u8 u0 = (yuv0 & 0x00ff00) >>  8;
				u8 v0 = (yuv0 & 0x0000ff) >>  0;
				u8 y1 = (yuv1 & 0xff0000) >> 16;
				u8 u1 = (yuv1 & 0x00ff00) >>  8;
				u8 v1 = (yuv1 & 0x0000ff) >>  0;
				u8 u = (u0 + u1) >> 1;
				u8 v = (v0 + v1) >> 1;

				// Y=00Hは抜け色になるため1にする 
				if (y0 == 0) {
					y0 = 1;
				}
				if (y1 == 0) {
					y1 = 1;
				}

				u16 hi = (y1 << 8) | y0;
				u16 lo = (v << 8) | u;
				memcpy(*dest, &hi, 2); (*dest)++;
				memcpy(*dest, &lo, 2); (*dest)++;
			}
		}
	}
	else {
		// 64Kカラー 1dot = 16bit [U4V4][Y8]
		for (s32 y = 0; y < 8; y++) {
			for (s32 x = 0; x < 8; x++) {
				u32 pixel = BGRToRGB(image->getCharacterPixel(index, x, y));
				u16 yuv = RGBToYUV16(pixel);

				// Y=00hは抜け色になるため1にする 
				if ((yuv & 0xff00) == 0) {
					yuv |= 0x0100;
				}

				u16 swaped = ((yuv & 0xff00) >> 8) | ((yuv & 0x00ff) << 8);
				memcpy(*dest, &swaped, sizeof(u16));
				(*dest)++;
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// PackIndexColorBitmap
// Desc		: インデックスカラー内部ドットピクセルパッキング
// Param	: 元イメージ 
// Return	: 出力イメージ 
//--------------------------------------------------------------------------------------------------
Image *KingEncoder::PackIndexColorBitmap(Image *image)
{
	// imageはreduce16で減色した16bitイメージ 
	u32 pitch = image->width() / (8 / image->depth());
	u32 size = pitch * image->height();
	u8 *buf = new u8[size];
	memset(buf, 0, size);

	u16 *dest = (u16*)buf;
	if (mTargetBpp == 2) {
		for (u32 y = 0; y < image->height(); y++) {
			u16 *src = (u16*)(image->data() + (y * image->pitch()));
			for (u32 x = 0; x < image->width(); x += 8) {
				u8 p0 = src[0] & 0x3;
				u8 p1 = src[1] & 0x3;
				u8 p2 = src[2] & 0x3;
				u8 p3 = src[3] & 0x3;
				u8 p4 = src[4] & 0x3;
				u8 p5 = src[5] & 0x3;
				u8 p6 = src[6] & 0x3;
				u8 p7 = src[7] & 0x3;
				u8 hi = (p4 << 6) | (p5 << 4) | (p6 << 2) | p7;
				u8 lo = (p0 << 6) | (p1 << 4) | (p2 << 2) | p3;
				u16 packed = (hi << 8) | lo;
				memcpy(dest, &packed, sizeof(u16));
				src += 8;
				dest++;
			}
		}
	}
	else if (mTargetBpp == 4) {
		for (u32 y = 0; y < image->height(); y++) {
			u16 *src = (u16*)(image->data() + (y * image->pitch()));
			for (u32 x = 0; x < image->width(); x += 4) {
				u8 p0 = src[0] & 0xf;
				u8 p1 = src[1] & 0xf;
				u8 p2 = src[2] & 0xf;
				u8 p3 = src[3] & 0xf;
				u16 packed = (p2 << 12) | (p3 << 8) | (p0 << 4) | p1;
				memcpy(dest, &packed, sizeof(u16));
				src += 4;
				dest++;
			}
		}
	}
	else {
		for (u32 y = 0; y < image->height(); y++) {
			u16 *src = (u16*)(image->data() + (y * image->pitch()));
			for (u32 x = 0; x < image->width(); x += 2) {
				u8 p0 = src[0] & 0xff;
				u8 p1 = src[1] & 0xff;
				u16 packed = (p1 << 8) | p0;
				memcpy(dest, &packed, sizeof(u16));
				src += 2;
				dest++;
			}
		}
	}

	// 出力 
	Image *dotImg = new Image(
		buf,
		pitch,
		image->width(),
		image->height(),
		mTargetBpp,
		IMAGE_FORMAT_INDEX);
	return (dotImg);
}
//--------------------------------------------------------------------------------------------------
// PackFullColorBitmnap
// Desc		: フルカラー内部ドットのピクセルパッキング 
// Param	: 元イメージ 
// Return	: 出力イメージ 
//--------------------------------------------------------------------------------------------------
Image *KingEncoder::PackFullColorBitmap(Image *image)
{
	u32 pitch = image->width() * sizeof(u16);
	u32 size = image->height() * pitch;
	u8 *buf = new u8[size];
	u16 *dest = (u16*)buf;
	memset(buf, 0, size);

	if (mTargetBpp == 24) {
		for (u32 y = 0; y < image->height(); y++) {
			u8 *src = image->data() + (y * image->pitch());
			for (u32 x = 0; x < image->width(); x += 2) {
				u32 b0 = src[0];
				u32 g0 = src[1];
				u32 r0 = src[2];
				u32 b1 = src[3];
				u32 g1 = src[4];
				u32 r1 = src[5];
				u32 yuv0 = RGBToYUV24((r0 << 16) | (g0 << 8) | b0);
				u32 yuv1 = RGBToYUV24((r1 << 16) | (g1 << 8) | b1);
				u8 y0 = (yuv0 & 0xff0000) >> 16;
				u8 u0 = (yuv0 & 0x00ff00) >>  8;
				u8 v0 = (yuv0 & 0x0000ff) >>  0;
				u8 y1 = (yuv1 & 0xff0000) >> 16;
				u8 u1 = (yuv1 & 0x00ff00) >>  8;
				u8 v1 = (yuv1 & 0x0000ff) >>  0;
				u8 u = (u0 + u1) >> 1;
				u8 v = (v0 + v1) >> 1;
				dest[0] = (v << 8) | u;
				dest[1] = (y1 << 8) | y0;
				dest += 2;
				src += 6;
			}
		}
	}
	else {
		// 64Kカラー 1dot = 16bit [U4V4][Y8]
		for (u32 y = 0; y < image->height(); y++) {
			u8 *src = image->data() + (y * image->pitch());
			for (u32 x = 0; x < image->width(); x++) {
				u8 b = src[0];
				u8 g = src[1];
				u8 r = src[2];
				u16 yuv = RGBToYUV16((r << 16) | (g << 8) | b);
				u16 swaped = ((yuv & 0xff00) >> 8) | ((yuv & 0x00ff) << 8);
				memcpy(dest, &swaped, sizeof(u16));
				dest++;
				src += 3;
			}
		}
	}

	// 出力 
	Image *dotImg = new Image(
		buf,
		pitch,
		image->width(),
		image->height(),
		mTargetBpp,
		IMAGE_FORMAT_YUV);
	return (dotImg);
}

