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

// 使わないエントリの色。黒（Y=0、U=V=128）。ピクセルは、Y=bit0-7、U=bit8-15、V=bit16-23 
#define	CQ_UNUSED_COLOR		(0x00808000)

//--------------------------------------------------------------------------------------------------
// ColorQuantizer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ColorQuantizer::ColorQuantizer()
{
	// 0番だけが抜け色 
	mKeyMask = 0xffffffff;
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
// setKeyMask
// Desc		: 抜け色になる番号を決める。番号のうち、マスクのビットが全部0のものは、色を割り当てない 
//			: buildPalletesの前に呼ぶ。呼ばなければ、0番だけが抜け色 
// Param	: マスク（0x0f なら、0、16、32、48……を使わない） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void ColorQuantizer::setKeyMask(u32 mask)
{
	mKeyMask = mask;
}
//--------------------------------------------------------------------------------------------------
// addPixels
// Desc		: ビットマップファイルを読み込んでピクセルをバッファする 
// Param	: イメージへのポインタ 
//			: イメージ幅 
//			: イメージ高さ  
//			: イメージピッチ  
//			: ビット深度 
//			: 抜け色マスク 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ColorQuantizer::addPixels(u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, const u8 *mask)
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

			// 抜け色は無視 
			if (mask && mask[(y *  w) + x]) {
				p += 3;
				continue;
			}

			u8 py = p[0];
			u8 pu = p[1];
			u8 pv = p[2];
			u32 pixel = (pv << 16) | (pu << 8) | py;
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
	u32 *clutTable[] = {mClut9, mClut8, mClut7, mClut6, mClut5, mClut4, mClut3, mClut2};
	u32 numCluts = sizeof(num) / sizeof(u32);
	for (s32 i = 0; i < numCluts; i++) {

		// 抜け色になる番号は使わない（0番は、いつも使わない） 
		s32 usable = 0;
		for (s32 j = 0; j < num[i]; j++) {
			if (!IsKeyIndex(j)) {
				usable++;
			}
		}

		// 使える数だけ、色を作る 
		ColorVec work = ColorVec(pixelVec);
		std::vector<u32> made(usable);
		s32 madeCount = MedianCut(made.data(), work, usable);

		// 使える番号に、順番に入れる 
		// 余った場合は、最初の色で埋める。最近傍は先に見つけた番号を選ぶので、選ばれない
		s32 next = 0;
		for (s32 j = 0; j < num[i]; j++) {
			if (IsKeyIndex(j)) {
				clutTable[i][j] = CQ_UNUSED_COLOR;
				continue;
			}
			clutTable[i][j] = made[(next < madeCount) ? next : 0];
			next++;
		}
	}
	return (0);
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
//			: 抜け色マスク 
// Return	: 減色後のイメージ（NULLは失敗） 
//--------------------------------------------------------------------------------------------------
u16 *ColorQuantizer::reduce16(
	u8 *img, u32 w, u32 h, u32 pitch, u16 bpp, u8 target_bpp, const u8 *mask)
{
	// パレットを取得 
	u32 *clut = srcClut(target_bpp);
	if (!clut) {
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

			// 抜け色は0 
			if (mask && mask[(y * w) + x]) {
				*destLine = 0;
				srcLine += 3;
				destLine++;
				continue;
			}

			u8 imgY = srcLine[0];
			u8 imgU = srcLine[1];
			u8 imgV = srcLine[2];
			s32 d = 0x7fffffff;
			u16 destIndex = 1;

			// 抜け色になる番号は、とばす。0番は、いつも抜け色なので、1番から探す 
			for (s32 pltt = 1; pltt < num; pltt++) {
				if (IsKeyIndex(pltt)) {
					continue;
				}
				s32 dY = imgY - (u8)((clut[pltt] & 0x0000ff) >> 0);
				s32 dU = imgU - (u8)((clut[pltt] & 0x00ff00) >> 8);
				s32 dV = imgV - (u8)((clut[pltt] & 0xff0000) >> 16);

				// 距離 
				s32 dist = (dY*dY) + (dU*dU) + (dV*dV);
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
	// パレットを取得 
	u32 *clut = srcClut(target_bpp);
	if (!clut) {
		return (nullptr);
	}

	// YUV844に変換 
	s32 num = (1 << target_bpp);
	u16 *yuvClut = new u16[num];
	for (s32 i = 0; i < num; i++) {

		// ピクセルは、Y=bit0-7、U=bit8-15、V=bit16-23
		u32 src = clut[i];
		u16 Y = (src & 0x0000ff) >> 0;
		u16 U = (src & 0x00ff00) >> 8;
		u16 V = (src & 0xff0000) >> 16;
		yuvClut[i] = (u16)((Y << 8) | (U &  0xf0) | (V >> 4));
	}
	return (yuvClut);
}
//--------------------------------------------------------------------------------------------------
// srcClut
// Desc		: 指定ビット深度のパレットを返す 
// Param	: ビット深度 
// Return	: パレットへのポインタ 
//--------------------------------------------------------------------------------------------------
u32 *ColorQuantizer::srcClut(u8 bpp)
{
	u32 *clut;
	switch (bpp) {
	case 9: clut = mClut9; break;
	case 8: clut = mClut8; break;
	case 7: clut = mClut7; break;
	case 6: clut = mClut6; break;
	case 5: clut = mClut5; break;
	case 4: clut = mClut4; break;
	case 3: clut = mClut3; break;
	case 2: clut = mClut2; break;
	default:
		fprintf(stderr, "not supported clut size: %d\n", 1<<bpp);
		return (nullptr);
	}
	return (clut);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// MedianCut
// Desc		: メディアンカットで、k色のパレットを作る 
//			: 広がりが最大の範囲を、その軸の中央値で分割していく 
// Param	: 出力先（作った色数分だけ書く）
//			: 色と出現回数の配列（作業用に並び替えられる）
//			: 作る色数 
// Return	: 作った色数 
//--------------------------------------------------------------------------------------------------
s32 ColorQuantizer::MedianCut(u32 *out, ColorVec &colors, s32 k)
{
	static bool (*const comp[3])(const std::pair<u32, u32>&, const std::pair<u32, u32>&) = {
		CompAxisY, CompAxisU, CompAxisV
	};
 
	// 分割位置を管理。ranges[i]から、ranges[i+1]の手前までが1つの範囲 
	std::vector<s32> ranges = {0, (s32)colors.size()};
 
	while ((s32)ranges.size() - 1 < k) {
 
		// 分割対象を選ぶ。軸毎の広がりが最大の範囲（色が1つの範囲は分割できない） 
		s32 target = -1;
		s32 targetAxis = 0;
		s32 targetExtent = 0;
		for (s32 i = 0; i < (s32)ranges.size() - 1; i++) {
			s32 extent;
			s32 axis = WidestAxis(colors, ranges[i], ranges[i + 1], &extent);
			if ((ranges[i + 1] - ranges[i] >= 2) && (extent > targetExtent)) {
				target = i;
				targetAxis = axis;
				targetExtent = extent;
			}
		}
		if (target < 0) {
			break;
		}
 
		// 中央値で分割 
		s32 mid = (ranges[target] + ranges[target + 1]) / 2;
		std::nth_element(
			colors.begin() + ranges[target],
			colors.begin() + mid,
			colors.begin() + ranges[target + 1],
			comp[targetAxis]);
		ranges.insert(ranges.begin() + target + 1, mid);
	}
 
	// 範囲の色がパレットの色 
	for (s32 i = 0; i < (s32)ranges.size() - 1; i++) {
		out[i] = AverageColor(colors, ranges[i], ranges[i + 1]);
	}
	return ((s32)ranges.size() - 1);
}
//--------------------------------------------------------------------------------------------------
// WidestAxis
// Desc		: 範囲内で、最も広がりが大きい軸を返す 
// Param	: 色と出現回数の配列 
//			: 範囲の開始 
//			: 範囲の終了（含まない） 
//			: 広がりの出力先 
// Return	: 軸（0=Y、1=U、2=V） 
//--------------------------------------------------------------------------------------------------
s32 ColorQuantizer::WidestAxis(const ColorVec &colors, s32 begin, s32 end, s32 *extent)
{
	s32 minV[3] = {255, 255, 255};
	s32 maxV[3] = {0, 0, 0};
	for (s32 i = begin; i < end; i++) {
		for (s32 a = 0; a < 3; a++) {
			s32 v = (colors[i].first >> (a * 8)) & 0xff;
			minV[a] = std::min(minV[a], v);
			maxV[a] = std::max(maxV[a], v);
		}
	}
 
	s32 axis = 0;
	for (s32 a = 1; a < 3; a++) {
		if ((maxV[a] - minV[a]) > (maxV[axis] - minV[axis])) {
			axis = a;
		}
	}
	*extent = maxV[axis] - minV[axis];
	return (axis);
}
//--------------------------------------------------------------------------------------------------
// AverageColor
// Desc		: 範囲内の色の、出現回数で重み付けした平均を返す 
//			: U、Vは、YUV844の4bitに丸める（CLUTに出力される値で最近傍を選ぶため） 
// Param	: 色と出現回数の配列 
//			: 範囲の開始 
//			: 範囲の終了（含まない） 
// Return	: 色（Y=bit0-7、U=bit8-15、V=bit16-23） 
//--------------------------------------------------------------------------------------------------
u32 ColorQuantizer::AverageColor(const ColorVec &colors, s32 begin, s32 end)
{
	u64 sum[3] = {0, 0, 0};
	u64 total = 0;
	for (s32 i = begin; i < end; i++) {
		for (s32 a = 0; a < 3; a++) {
			sum[a] += (u64)((colors[i].first >> (a * 8)) & 0xff) * colors[i].second;
		}
		total += colors[i].second;
	}
 
	// 四捨五入 
	u32 y = (u32)((sum[0] + (total / 2)) / total);
	u32 u = (u32)((sum[1] + (total / 2)) / total);
	u32 v = (u32)((sum[2] + (total / 2)) / total);
	u = std::min<u32>((u + 8) & 0xf0, 0xf0);
	v = std::min<u32>((v + 8) & 0xf0, 0xf0);
	return ((v << 16) | (u << 8) | y);
}
//--------------------------------------------------------------------------------------------------
// CompAxisY / CompAxisU / CompAxisV
// Desc		: 色を、Y、U、Vの値で比較する関数（メディアンカットの並び替え用） 
// Param	: a
//			: b
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool ColorQuantizer::CompAxisY(const std::pair<u32,u32> &a, const std::pair<u32,u32> &b)
{
	return ((a.first & 0x0000ff) < (b.first & 0x0000ff));
}
bool ColorQuantizer::CompAxisU(const std::pair<u32,u32> &a, const std::pair<u32,u32> &b)
{
	return ((a.first & 0x00ff00) < (b.first & 0x00ff00));
}
bool ColorQuantizer::CompAxisV(const std::pair<u32,u32> &a, const std::pair<u32,u32> &b)
{
	return ((a.first & 0xff0000) < (b.first & 0xff0000));
}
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
