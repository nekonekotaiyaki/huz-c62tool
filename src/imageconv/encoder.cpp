//--------------------------------------------------------------------------------------------------
// File		: encoder.cpp
// Desc		: エンコーダ基底クラス 
//--------------------------------------------------------------------------------------------------
#include "encoder.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <math.h>


//--------------------------------------------------------------------------------------------------
// Encoder
// Desc		: コンストラクタ 
// Param	: エンコードタイプ 
//			: CLUTを出力するかどどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Encoder::Encoder(s32 type, bool outputClut)
{
	mType = type;
	mIsOutputClut = outputClut;
}
//--------------------------------------------------------------------------------------------------
// ~Encoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Encoder::~Encoder()
{
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// BGRToRGB
// Desc		: BGR順をRGB順に変更する  
// Param	: BGR
// Return	: RGB
//--------------------------------------------------------------------------------------------------
u32 Encoder::BGRToRGB(u32 src)
{
	u8 b = (src & 0xff0000) >> 16;
	u8 g = (src & 0x00ff00) >>  8;
	u8 r = (src & 0x0000ff) >>  0;
	return ((r << 16) | (g << 8) | b);
}
//--------------------------------------------------------------------------------------------------
// RGBToYUV16
// Desc		: RGB24をYUV16へ変換 
// Param	: RGB24
// Return	: YUV16
//--------------------------------------------------------------------------------------------------
u16 Encoder::RGBToYUV16(u32 src)
{
	u8 R = (src & 0xff0000) >> 16;
	u8 G = (src & 0x00ff00) >> 8;
	u8 B = (src & 0x0000ff) >> 0;
	u8 Y = ClampU8( 0.299 * R + 0.587  * G + 0.114  * B);
	u8 U = ClampU8(-0.169 * R - 0.3316 * G + 0.500  * B + 128);
	u8 V = ClampU8( 0.500 * R - 0.4186 * G - 0.0813 * B + 128);

	// 四捨五入して4bitにする。
	// 248異常は15で止める（オーバーフローで0に戻らないように） 
	u8 U4 = (U >= 248) ? 0xf0 : ((U + 8) & 0xf0) >> 0;
	u8 V4 = (V >= 248) ? 0x0f : ((V + 8) & 0xf0) >> 4;
	return ((Y << 8) | U4 | V4);
}
//--------------------------------------------------------------------------------------------------
// RGBToYUV24
// Desc		: RGB24をYUV24へ変換 
// Param	: RGB24
// Return	: YUV24
//--------------------------------------------------------------------------------------------------
u32 Encoder::RGBToYUV24(u32 src)
{
	u8 R = (src & 0xff0000) >> 16;
	u8 G = (src & 0x00ff00) >> 8;
	u8 B = (src & 0x0000ff) >> 0;
	u8 Y = ClampU8( 0.299 * R + 0.587  * G + 0.114  * B);
	u8 U = ClampU8(-0.169 * R - 0.3316 * G + 0.500  * B + 128);
	u8 V = ClampU8( 0.500 * R - 0.4186 * G - 0.0813 * B + 128);
	return ((Y << 16) | (U << 8) | (V << 0));
}
//--------------------------------------------------------------------------------------------------
// ClampU8
// Desc		: 0-255にクランプする 
// Param	: 符号付き整数 
// Return	: unsigned char
//--------------------------------------------------------------------------------------------------
u8 Encoder::ClampU8(s32 value)
{
	if (value < 0) {
		value = 0;
	}
	if (value > 255) {
		value = 255;
	}
	return ((u8)value);
}
//--------------------------------------------------------------------------------------------------
// ClampU8
// Desc		: 0-255にクランプする 
// Param	: 符号付き整数 
// Return	: unsigned char
//--------------------------------------------------------------------------------------------------
u8 Encoder::ClampU8(double value)
{
	if (value < 0) {
		value = 0;
	}
	if (value > 255) {
		value = 255;
	}
	return ((u8)value);
}
//--------------------------------------------------------------------------------------------------
// OutputClut
// Desc		: CLUTを出力する 
// Param	: 出力するCLUT
//			: 出力ファイル名（ベース名） 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Encoder::OutputClut(Clut *clut, const char *outputfile)
{
	if (!clut) {
		fprintf(stderr, "clut data is null.\n");
		return (-1);
	}
	if (clut->count() > 512) {
		fprintf(stderr, "clut size is too large.: %d\n", clut->count());
		return (-1);
	}

	std::string filename = std::string(outputfile) + ".clut";

	// 変換 
	u16 yuv[512] = {0};	// bmpの最大パレット数 
	if (clut->format() != CLUT_FORMAT_YUV) {

		// RGBにしてしまう 
		if (clut->format() == CLUT_FORMAT_BGR) {
			clut->convertBGRToRGB();
		}

		// YVU844変換 
		u8 *data = clut->data();
		for (s32 i = 0; i < clut->count(); i++) {
			u8 r = data[0];
			u8 g = data[1];
			u8 b = data[2];
			yuv[i] = RGBToYUV16((r << 16) | (g << 8) | b);
			data += clut->stride();
		}
	}
	else {
		memcpy(yuv, clut->data(), clut->count() * clut->stride());
	}

	// 出力 
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		C62IMAGEHEADER header = {
			C62IMG_TYPE_CLUT,
			clut->numBits(),
			(u16)(sizeof(u16) * clut->count()),
			(u16)clut->count(),
			1,
			{0}
		};
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		fwrite(yuv, header.size, 1, fp);
		fclose(fp);
		return (0);
	}
	fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// ConvertToFullColorImage
// Desc		: 24bitイメージに変換する 
// Param	: 変換元イメージ 
//			: CLUT
// Return	: 変換後のイメージ 
//--------------------------------------------------------------------------------------------------
Image *Encoder::ConvertToFullColorImage(Image *srcImg, Clut *clut)
{
	Image *outImg;

	// 24bitじゃない場合 
	if (srcImg->depth() == 8) {
		u32 img24_pitch = srcImg->width() * 3;
		u8 *img24 = new u8[img24_pitch * srcImg->height()];
		u8 *src = srcImg->data();
		for (s32 y = 0; y < srcImg->height(); y++) {
			u8 *dest = img24 + (y * img24_pitch);
			for (s32 x = 0; x < srcImg->width(); x++) {
				u8 index = *src;
				u8 *color = clut->data() + (clut->stride() * index);
				memcpy(dest, color, 3);
				src++;
				dest += 3;
			}
		}

		// フォーマット 
		u32 format;
		if (clut->format() == CLUT_FORMAT_RGB) {
			format = IMAGE_FORMAT_RGB;
		}
		else if (clut->format() == CLUT_FORMAT_BGR) {
			format = IMAGE_FORMAT_BGR;
		}
		else {
			format = IMAGE_FORMAT_YUV;	// ありえない 
		}

		// 24bitイメージ 
		outImg = new Image(
			img24,
			img24_pitch,
			srcImg->width(),
			srcImg->height(),
			24,
			format);
	}
	else {
		u8 *img24 = new u8[srcImg->size()];
		memcpy(img24, srcImg->data(), srcImg->size());

		// コピー 
		outImg = new Image(
			img24,
			srcImg->pitch(),
			srcImg->width(),
			srcImg->height(),
			srcImg->depth(),
			srcImg->format());
	}
	return (outImg);
}
//--------------------------------------------------------------------------------------------------
// ConvertToYuvImage
// Desc		: 24bitイメージを、YUVの24bitイメージに変換する。
//			: 画素はYUV844に丸めた値（UVの下位4bitは0）。ピクセルは、Y,U,Vの順のバイト列 
// Param	: 変換元イメージ（24bit、RGBまたはBGR） 
// Return	: 変換後のイメージ 
//--------------------------------------------------------------------------------------------------
Image *Encoder::ConvertFullColorToYuvImage(Image *srcImg)
{
	if (srcImg->depth() <= 8) {
		fprintf(stderr, "ConvertFullColorToYuvImage: src image is not full color.\n");
		return (nullptr);
	}

	u32 pitch = srcImg->width() * 3;
	u8 *buf = new u8[pitch * srcImg->height()];
	bool isRgb = (srcImg->format() == IMAGE_FORMAT_RGB);
 
	for (u32 y = 0; y < srcImg->height(); y++) {
		u8 *src = srcImg->data() + (y * srcImg->pitch());
		u8 *dest = buf + (y * pitch);
		for (u32 x = 0; x < srcImg->width(); x++) {
			u8 r, g, b;
			if (isRgb) {
				r = src[0];
				g = src[1];
				b = src[2];
			}
			else {
				r = src[2];
				g = src[1];
				b = src[0];
			}
			u16 yuv = RGBToYUV16(((u32)r << 16) | ((u32)g << 8) | b);
			dest[0] = (u8)((yuv >> 8) & 0xff);	// Y
			dest[1] = (u8)(yuv & 0xf0);			// U
			dest[2] = (u8)((yuv & 0x0f) << 4);	// V
			src += 3;
			dest += 3;
		}
	}

	// YUV24イメージを生成 
	Image *output = new Image(
		buf,
		pitch,
		srcImg->width(),
		srcImg->height(),
		24,
		IMAGE_FORMAT_YUV);
	return (output);
}
//--------------------------------------------------------------------------------------------------
// Make128x128PaddedImage
// Desc		: 128x128アライメントでパディングしたイメージを生成 
// Param	: 元イメージ 
// Return	: 変換後のイメージ 
//--------------------------------------------------------------------------------------------------
Image *Encoder::Make128x128PaddedImage(Image *srcImg)
{
	// 128x128の単位でバッファを拡張 
	// 余りは０で埋める 
	u32 w = ((srcImg->width() + 127) / 128) * 128;
	u32 h = ((srcImg->height() + 127) / 128) * 128;
	u32 d = srcImg->pitch() / srcImg->width();
	u32 pitch = w * d;

	// バッファ確保 
	u8 *buf = new u8[pitch * h];
	memset(buf, 0, pitch * h);	

	// ピクセルコピー 
	for (u32 y = 0; y < srcImg->height(); y++) {
		u8 *dest = buf + (y * pitch);
		u8 *src = srcImg->data() + (y * srcImg->pitch());
		memcpy(dest, src, srcImg->pitch());
	}

	// イメージ生成 
	Image *outImg = new Image(buf, pitch, w, h, srcImg->depth(), srcImg->format());
	return (outImg);
}
//--------------------------------------------------------------------------------------------------
// MakeKeyColorMask
// Desc		: 抜け色のマスクを作る。拡張時の余白は抜け色扱い 
// Param	: 元イメージ 
//			: 出力イメージ幅 
//			: 出力イメージ高さ  
// Return	: マスク（1が抜け色）
//			: nullptr=フルカラー 
//--------------------------------------------------------------------------------------------------
u8 *Encoder::MakeKeyColorMask(Image *srcImg, u32 w, u32 h)
{
	// インデックスカラーだけ 
	if (srcImg->depth() > 8) {
		return (nullptr);
	}

	// キーカラーのときは1、そうでないときは0
	u8 *mask = new u8[w * h];
	for (u32 y = 0; y < h; y++) {
		for (u32 x = 0; x < w; x++) {
			bool isKey = (x >= srcImg->width()) || (y >= srcImg->height());
			if (!isKey) {
				u8 *src = srcImg->data();
				isKey = (src[(y * srcImg->pitch()) + x] == 0);
			}
			mask[(y * w) + x] = isKey ? 1 : 0;
		}
	}
	return (mask);
}
//--------------------------------------------------------------------------------------------------
// SetKeyColor
// Desc		: 出力CLUTの0番に、元画像のインデックス0の色を入れる 
//			: 0番は抜け色（透明）で、色は表示されない。元の絵を確認しやすくするために入れる 
//			: 元がパレット画像でなければ何もしない（0番は黒のまま） 
// Param	: 出力CLUT（YUV844。0番を書き換える） 
//			: 元イメージ 
//			: 元CLUT 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Encoder::SetKeyColor(u16 *yuvClut, Image *srcImg, Clut *srcClut)
{
	if ((srcImg->depth() > 8) || !srcClut) {
		return;
	}

	u8 *data = srcClut->data();
	u8 R, G, B;
	u32 color;
	if (srcClut->format() == CLUT_FORMAT_BGR) {
		R = data[0];
		G = data[1];
		B = data[2];
	}
	else {
		R = data[2];
		G = data[1];
		B = data[0];
	}
	color = ((u32)R << 16) | ((u32)G << 8) | B;
	yuvClut[0] = RGBToYUV16(color);
}

