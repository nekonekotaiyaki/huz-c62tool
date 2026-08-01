//--------------------------------------------------------------------------------------------------
// File		: colorquant.cpp
// Desc		: 減色クラス 
//--------------------------------------------------------------------------------------------------
#include "colorquant.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>


//--------------------------------------------------------------------------------------------------
// ColorQuantizer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ColorQuantizer::ColorQuantizer()
{
}
//--------------------------------------------------------------------------------------------------
// ~ColorQuantizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ColorQuantizer::~ColorQuantizer()
{
}
//--------------------------------------------------------------------------------------------------
// addPixels
// Desc		: ビットマップファイルを読み込んでピクセルをバッファする 
// Param	: イメージへのポインタ 
//			: イメージ幅 
//			: イメージ高さ  
//			: イメージピッチ  
//			: ビット深度 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ColorQuantizer::addPixels(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp)
{
	// ビットマップファイルを読み込み（24bitのみ）
	if (bpp != 24) {
		fprintf(stderr, "bitmap pixel depth is not 24bit (bpp=%d).\n", bpp);
		return (-1);
	}

	// ピクセルを取り出す 
	for (s32 y = 0; y < h; y++) {
		u8 *p = img + (y * pitch);
		for (s32 x = 0; x < w; x++) {
			u8 b = p[0];
			u8 g = p[1];
			u8 r = p[2];
			u32 pixel = (r << 16) | (g << 8) | b;
			std::map<u32,u32>::iterator it = mPixelBuff.find(pixel);
			if (it != mPixelBuff.end()) {
				mPixelBuff[pixel]++;
			}
			else {
				mPixelBuff[pixel] = 1;
			}
			p += 3;
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// buildPalletes
// Desc		: 7bit-4bitのBGRパレットを生成する 
// Param	: なし 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ColorQuantizer::buildPalletes()
{
	if (mPixelBuff.empty()) {
		fprintf(stderr, "pixel is not found.\n");
		return (-1);
	}

	// 使用回数でソートする 
	std::vector<std::pair<u32,u32>> pixelVec(mPixelBuff.begin(), mPixelBuff.end());
	std::sort(pixelVec.begin(), pixelVec.end(), CompPixelCount);

	// 各種パレットを作成 
	// 9bitから2bitまで 
	s32 num[] = {1<<9, 1<<8, 1<<7, 1<<6, 1<<5, 1<<4, 1<<3, 1<<2};	
	s32 availableColors = (s32)pixelVec.size();
	u32 *clutTable[] = {mClut9, mClut8, mClut7, mClut6, mClut5, mClut4, mClut3, mClut2};
	u32 numCluts = sizeof(num) / sizeof(u32);
	for (s32 i = 0; i < numCluts; i++) {
		s32 loopCount = std::min(num[i], availableColors);

		// 存在するサイズで回す 
		s32 j = 0;
		for (; j < loopCount; j++) {
			clutTable[i][j] = pixelVec[j].first;
		}

		// 余った場合は0埋め 
		for (; j < num[i]; j++) {
			clutTable[i][j] = 0;
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// reduce
// Desc		: 減色して8bit/4bitイメージで返す  
// Param	: ソースイメージへのポインタ 
//			: イメージ幅 
//			: イメージ高さ  
//			: イメージピッチ   
//			: イメージビット深度 
//			: ターゲットビット深度（7bit-4bit）
// Return	: 減色後のイメージ（NULLは失敗） 
//--------------------------------------------------------------------------------------------------
u8 *ColorQuantizer::reduce(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, u8 target_bpp)
{
	// RGBパレットを取得 
	u32 *rgbClut = srcClut(target_bpp);
	if (!rgbClut) {
		return (nullptr);
	}

	// 最近傍色法で減色してみる 
	s32 num = (1 << target_bpp);
	u8 *outImg;
	if (bpp == 4) {
		outImg = new u8[(w/2) * h];
		for (s32 y = 0; y < h; y++) {
			u8 *srcLine = img + (y * pitch);
			u8 *destLine = outImg + (y * (w/2));
			for (s32 x = 0; x < w; x += 2) {
				u8 destIndex = 0;
				for (s32 i = 0; i < 2; i++) {
					u8 imgB = srcLine[0];
					u8 imgG = srcLine[1];
					u8 imgR = srcLine[2];
					s32 d = 0x7fffffff;
					for (s32 pltt = 0; pltt < num; pltt++) {
						s32 R = imgR - (u8)((rgbClut[pltt] & 0xff0000) >> 16);
						s32 G = imgG - (u8)((rgbClut[pltt] & 0x00ff00) >> 8);
						s32 B = imgB - (u8)((rgbClut[pltt] & 0x0000ff) >> 0);

						// 距離 
						s32 dist = (R*R) + (G*G) + (B*B);
						if (dist < d) {
							d = dist;
							destIndex |= (pltt << (i*4));
						}
					}
					srcLine += 3;
				}
				*destLine = destIndex;
				destLine++;
			}
		}
	}
	else {
		outImg = new u8[w * h];
		for (s32 y = 0; y < h; y++) {
			u8 *srcLine = img + (y * pitch);
			u8 *destLine = outImg + (y * w);
			for (s32 x = 0; x < w; x++) {
				u8 imgB = srcLine[0];
				u8 imgG = srcLine[1];
				u8 imgR = srcLine[2];
				s32 d = 0x7fffffff;
				u8 destIndex = 0;
				for (s32 pltt = 0; pltt < num; pltt++) {
					s32 R = imgR - (u8)((rgbClut[pltt] & 0xff0000) >> 16);
					s32 G = imgG - (u8)((rgbClut[pltt] & 0x00ff00) >> 8);
					s32 B = imgB - (u8)((rgbClut[pltt] & 0x0000ff) >> 0);

					// 距離 
					s32 dist = (R*R) + (G*G) + (B*B);
					if (dist < d) {
						d = dist;
						destIndex = pltt;
					}
				}
				*destLine = destIndex;
				srcLine += 3;
				destLine++;
			}
		}
	}
	return (outImg);
}
//--------------------------------------------------------------------------------------------------
// reduce16
// Desc		: 減色して16bitイメージで返す  
// Param	: ソースイメージへのポインタ 
//			: イメージ幅 
//			: イメージ高さ  
//			: イメージピッチ   
//			: イメージビット深度 
//			: ターゲットビット深度（9bit-2bit）
// Return	: 減色後のイメージ（NULLは失敗） 
//--------------------------------------------------------------------------------------------------
u16 *ColorQuantizer::reduce16(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, u8 target_bpp)
{
	// RGBパレットを取得 
	u32 *rgbClut = srcClut(target_bpp);
	if (!rgbClut) {
		fprintf(stderr, "illegal clut target bpp.:%d\n", target_bpp);
		return (nullptr);
	}

	// 最近傍色法で減色してみる 
	s32 num = (1 << target_bpp);
	u16 *outImg = new u16[w * h];
	for (s32 y = 0; y < h; y++) {
		u8 *srcLine = img + (y * pitch);
		u16 *destLine = outImg + (y * w);
		for (s32 x = 0; x < w; x++) {
			u8 imgB = srcLine[0];
			u8 imgG = srcLine[1];
			u8 imgR = srcLine[2];
			s32 d = 0x7fffffff;
			u16 destIndex = 0;
			for (s32 pltt = 0; pltt < num; pltt++) {
				s32 R = imgR - (u8)((rgbClut[pltt] & 0xff0000) >> 16);
				s32 G = imgG - (u8)((rgbClut[pltt] & 0x00ff00) >> 8);
				s32 B = imgB - (u8)((rgbClut[pltt] & 0x0000ff) >> 0);

				// 距離 
				s32 dist = (R*R) + (G*G) + (B*B);
				if (dist < d) {
					d = dist;
					destIndex = (u16)pltt;
				}
			}
			*destLine = destIndex;
			srcLine += 3;
			destLine++;
		}
	}
	return (outImg);
}
//--------------------------------------------------------------------------------------------------
// makeClut
// Desc		: CLUTファイルをYUVで出力する （RGB→YUV）
// Param	: ビット深度（9bit-3bit）
// Return	: yuvCLUTへのポインタ 
//--------------------------------------------------------------------------------------------------
u16 *ColorQuantizer::makeClut(u8 target_bpp)
{
	// RGBパレットを取得 
	u32 *rgbClut = srcClut(target_bpp);
	if (!rgbClut) {
		return (nullptr);
	}

	// YUV844に変換 
	s32 num = (1 << target_bpp);
	u16 *yuvClut = new u16[num];
	for (s32 i = 0; i < num; i++) {
		u32 src = rgbClut[i];
		u8 R = (src & 0xff0000) >> 16;
		u8 G = (src & 0x00ff00) >> 8;
		u8 B = (src & 0x0000ff) >> 0;
		double Y =  0.2990 * R + 0.5870 * G + 0.1140 * B;
		double U = -0.1686 * R - 0.3311 * G + 0.4997 * B + 128;
		double V =  0.4998 * R - 0.4185 * G - 0.0813 * B + 128;
		yuvClut[i] = ((((s32)Y & 0xff) << 8)|((((s32)U & 0xff) >> 4) << 4)|((((s32)V & 0xff) >> 4) << 0));
	}
	return (yuvClut);
}
//--------------------------------------------------------------------------------------------------
// srcClut
// Desc		: 指定ビット深度のRGBパレットを返す 
// Param	: ビット深度 
// Return	: パレットへのポインタ 
//--------------------------------------------------------------------------------------------------
u32 *ColorQuantizer::srcClut(u8 bpp)
{
	u32 *rgbClut;
	switch (bpp) {
	case 9: rgbClut = mClut9; break;
	case 8: rgbClut = mClut8; break;
	case 7: rgbClut = mClut7; break;
	case 6: rgbClut = mClut6; break;
	case 5: rgbClut = mClut5; break;
	case 4: rgbClut = mClut4; break;
	case 3: rgbClut = mClut3; break;
	case 2: rgbClut = mClut2; break;
	default:
		fprintf(stderr, "not supported clut size: %d\n", 1<<bpp);
		return (nullptr);
	}
	return (rgbClut);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CompPixelCount
// Desc		: ピクセル出現回数を比較する関数 
// Param	: a
//			: b
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool ColorQuantizer::CompPixelCount(const std::pair<u32,u32> &a, const std::pair<u32,u32> &b)
{
	return (a.second > b.second);	// 出現回数で降順 
}
