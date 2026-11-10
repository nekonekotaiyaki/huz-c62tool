//--------------------------------------------------------------------------------------------------
// File		: supenc.cpp
// Desc		: HuC6270用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#include "supenc.h"
#include "c62img.h"
#include "colorquant/colorquant.h"
#include <stdio.h>
#include <string.h>
#include <string>


//--------------------------------------------------------------------------------------------------
// SupEncoder
// Desc		: コンストラクタ 
// Param	: タイプ 
//			: CLUTを出力するかどうか 
//			: ビット深度 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupEncoder::SupEncoder(s32 type, bool outputClut, s32 bpp)
	: Encoder(type, outputClut)
{
	mTargetBpp = bpp;
}
//--------------------------------------------------------------------------------------------------
// ~SupEncoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupEncoder::~SupEncoder()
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
s32 SupEncoder::exec(Image *image, Clut *clut, const char *outputfile)
{
	// サイズチェック 
	if ((image->width() > 256) || (image->height() > 256)) {
		fprintf(stderr, "7up cg/sg image wdith and height must be 256 or less.\n");
		return (-1);
	}

	// キャラクタサイズ 
	bool isSg = (mType == C62IMG_TYPE_SSG);
	s32 chrSize = isSg ? 16 : 8;
	if (((image->width() % chrSize) != 0) || ((image->height() % chrSize) != 0)) {
		fprintf(stderr, "7up %s wdith and height must be multiple of %d.\n",
			(isSg ? "sg" : "cg"), chrSize);
		return (-1);
	}

	// 128x128の倍数でバッファ拡張
	Image *srcImg;
	{
		// フルカラーに一旦変換 
		Image *fullImg = ConvertToFullColorImage(image, clut);

		// 128x128拡張 
		Image *padImg = Make128x128PaddedImage(fullImg);
		delete fullImg;

		// YUVにしてから減色する 
		Image *yuvImg = ConvertFullColorToYuvImage(padImg);
		u8 *mask = MakeKeyColorMask(image, padImg->width(), padImg->height());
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
		u32 reducedPitch = padImg->width() * sizeof(u16);
		delete[] mask;
		delete yuvImg;

		// CLUTを書き出す 
		if (mIsOutputClut) {

			// CLUTを取得 
			s32 n = 1 << mTargetBpp;
			u16 *yuv = cq.makeClut(mTargetBpp);	// YUV844。Clutが所有する

			// 抜け色を保存 
			SetKeyColor(yuv, image, clut);

			// 書き出し 
			Clut *newClut = new Clut((u8*)yuv, n, sizeof(u16), CLUT_FORMAT_YUV);
			s32 result = OutputClut(newClut, outputfile);
			delete newClut;
			if (result < 0) {
				delete reducedImg;
				return (-1);
			}
		}

		// srcImgを作り直す 
		srcImg = new Image(
			(u8*)reducedImg,
			reducedPitch,
			padImg->width(),
			padImg->height(),
			mTargetBpp,
			IMAGE_FORMAT_INDEX);

		// キャラ分割  
		s32 type = isSg ? IMAGE_CHARTYPE_16x16 : IMAGE_CHARTYPE_8x8;
		srcImg->makeCharacterTable(type);

		// 破棄 
		delete padImg;
	}

	// 出力 
	s32 result;
	if (isSg) {
		result = OutputSG(outputfile, srcImg);
	}
	else {
		result = OutputCG(outputfile, srcImg);
	}

	// 破棄	 
	delete srcImg;

	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// OutputCG
// Desc		: CGイメージを出力する 
// Param	: 出力ファイル名 
//			: 元イメージ（ピクセルあたり16bit） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupEncoder::OutputCG(const char *outputfile, Image *img)
{
	s32 result;
	if (mTargetBpp == 8) {
		result = OutputCG8(outputfile, img);
	}
	else {
		result = OutputCG4(outputfile, img);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// OutputSG
// Desc		: SGイメージを出力する 
// Param	: 出力ファイル名 
//			: 元イメージ（ピクセルあたり16bit） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupEncoder::OutputSG(const char *outputfile, Image *img)
{
	s32 result;
	if (mTargetBpp == 8) {
		result = OutputSG8(outputfile, img);
	}
	else {
		result = OutputSG4(outputfile, img);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// OutputCG4
// Desc		: 4bitCGイメージを出力する 
// Param	: 出力ファイル名 
//			: 元イメージ（ピクセルあたり16bit） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupEncoder::OutputCG4(const char *outputfile, Image *img)
{
	s32 block_xnum = img->width() / 128;
	s32 block_ynum = img->height() / 128;
	s32 fullCw = img->width() / 8;

	std::string filename = std::string(outputfile) + ".scg";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (!fp) {
		fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
		return (-1);
	}

	// ヘッダ作成 
	C62IMAGEHEADER header = {
		(u8)mType,
		4,
		0,
		(u16)img->width(),
		(u16)img->height(),
		{0},
	};
	struct PARAMETER {
		u32 data_size;
		u8 block_xnum;
		u8 block_ynum;
		u8 padding[2];
	} *parameter = (PARAMETER*)&header.parameter[0];

	// ブロック数 
	parameter->data_size = block_xnum * block_ynum * 256 * 32;	// 面あたり256個 x32byte
	parameter->block_xnum = block_xnum;
	parameter->block_ynum = block_ynum;

	// 書き出し 
	fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
	for (s32 by = 0; by < block_ynum; by++) {
		for (s32 bx = 0; bx < block_xnum; bx++) {

			// 128x128面1枚 = 8x8タイル16x16個、単純ラスタ順 
			for (s32 ty = 0; ty < 16; ty++) {
				for (s32 tx = 0; tx < 16; tx++) {
					s32 gx = bx * 16 + tx;
					s32 gy = by * 16 + ty;
					s32 index = gy * fullCw + gx;

					u16 cg0[8];
					u16 cg1[8];
					PackCGPlane(img, index, 0, cg0, cg1);
					fwrite(cg0, sizeof(u16), 8, fp);
					fwrite(cg1, sizeof(u16), 8, fp);
				}
			}
		}
	}

	// ファイル閉じ 
	fclose(fp);

	// OK
	return (0);
}
//--------------------------------------------------------------------------------------------------
// OutputSG4
// Desc		: 4bitSGイメージを出力する 
// Param	: 出力ファイル名 
//			: 元イメージ（ピクセルあたり16bit） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupEncoder::OutputSG4(const char *outputfile, Image *img)
{
	s32 block_xnum = img->width() / 128;
	s32 block_ynum = img->height() / 128;
	s32 fullCw = img->width() / 16;

	std::string filename = std::string(outputfile) + ".ssg";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (!fp) {
		fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
		return (-1);
	}

	// ヘッダ作成 
	C62IMAGEHEADER header = {
		(u8)mType,
		4,
		0,
		(u16)img->width(),
		(u16)img->height(),
		{0},
	};
	struct PARAMETER {
		u32 data_size;
		u8 block_xnum;
		u8 block_ynum;
		u8 padding[2];
	} *parameter = (PARAMETER*)&header.parameter[0];

	// ブロック数 
	parameter->data_size = block_xnum * block_ynum * 64 * 128;	// 面あたり64個 x128byte
	parameter->block_xnum = block_xnum;
	parameter->block_ynum = block_ynum;

	// 書き出し 
	fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
	for (s32 by = 0; by < block_ynum; by++) {
		for (s32 bx = 0; bx < block_xnum; bx++) {

			// 128x128面1枚 = 16x16タイル8x8個、列ペア 
			for (s32 pair = 0; pair < 4; pair++) {
				for (s32 row = 0; row < 8; row++) {
					for (s32 col = 0; col < 2; col++) {
						s32 colInBlock = pair * 2 + col;
						s32 gx = bx * 8 + colInBlock;
						s32 gy = by * 8 + row;
						s32 index = gy * fullCw + gx;
						
						u16 sg0[16];
						u16 sg1[16];
						u16 sg2[16];
						u16 sg3[16];
						PackSGPlane(img, index, 0, sg0, sg1, sg2, sg3);
						fwrite(sg0, sizeof(u16), 16, fp);
						fwrite(sg1, sizeof(u16), 16, fp);
						fwrite(sg2, sizeof(u16), 16, fp);
						fwrite(sg3, sizeof(u16), 16, fp);
					}
				}
			}
		}
	}

	// ファイル閉じ 
	fclose(fp);

	// OK
	return (0);
}
//--------------------------------------------------------------------------------------------------
// OutputCG8
// Desc		: 8bitCGイメージを出力する 
// Param	: 出力ファイル名 
//			: 元イメージ（ピクセルあたり16bit） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupEncoder::OutputCG8(const char *outputfile, Image *img)
{
	s32 block_xnum = img->width() / 128;
	s32 block_ynum = img->height() / 128;
	s32 fullCw = img->width() / 8;

	std::string filename = std::string(outputfile) + ".scg";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (!fp) {
		fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
		return (-1);
	}

	// ヘッダ作成 
	C62IMAGEHEADER header = {
		(u8)mType,
		8,
		0,
		(u16)img->width(),
		(u16)img->height(),
		{0},
	};
	struct PARAMETER {
		u32 data_size;
		u8 block_xnum;
		u8 block_ynum;
		u8 padding[2];
	} *parameter = (PARAMETER*)&header.parameter[0];

	// ブロック数 
	// 8bitだから単純に2倍 
	parameter->data_size = block_xnum * block_ynum * 256 * 32 * 2;	// 面あたり256個 x32byte
	parameter->block_xnum = block_xnum;
	parameter->block_ynum = block_ynum;

	static const s32 nibbleShifts[2] = {0, 4};

	// 書き出し 
	// 下位4bit、上位4bitの面を出力する 
	fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
	for (s32 plane = 0; plane < 2; plane++) {
		for (s32 by = 0; by < block_ynum; by++) {
			for (s32 bx = 0; bx < block_xnum; bx++) {

				// 128x128面1枚 = 8x8タイル16x16個、単純ラスタ順 
				for (s32 ty = 0; ty < 16; ty++) {
					for (s32 tx = 0; tx < 16; tx++) {
						s32 gx = bx * 16 + tx;
						s32 gy = by * 16 + ty;
						s32 index = gy * fullCw + gx;
	
						u16 cg0[8];
						u16 cg1[8];
						PackCGPlane(img, index, nibbleShifts[plane], cg0, cg1);
						fwrite(cg0, sizeof(u16), 8, fp);
						fwrite(cg1, sizeof(u16), 8, fp);
					}
				}
			}
		}
	}

	// ファイル閉じ 
	fclose(fp);

	// OK
	return (0);
}
//--------------------------------------------------------------------------------------------------
// OutputSG8
// Desc		: 8bitSGイメージを出力する 
// Param	: 出力ファイル名 
//			: 元イメージ（ピクセルあたり16bit） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SupEncoder::OutputSG8(const char *outputfile, Image *img)
{
	s32 block_xnum = img->width() / 128;
	s32 block_ynum = img->height() / 128;
	s32 fullCw = img->width() / 16;

	std::string filename = std::string(outputfile) + ".ssg";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (!fp) {
		fprintf(stderr, "cannot open file.:%s\n", filename.c_str());
		return (-1);
	}

	// ヘッダ作成 
	C62IMAGEHEADER header = {
		(u8)mType,
		8,
		0,
		(u16)img->width(),
		(u16)img->height(),
		{0},
	};
	struct PARAMETER {
		u32 data_size;
		u8 block_xnum;
		u8 block_ynum;
		u8 padding[2];
	} *parameter = (PARAMETER*)&header.parameter[0];

	// ブロック数 
	// 8bitだから単純に2倍 
	parameter->data_size = block_xnum * block_ynum * 64 * 128 * 2;	// 面あたり64個 x128byte
	parameter->block_xnum = block_xnum;
	parameter->block_ynum = block_ynum;

	static const s32 nibbleShifts[2] = {0, 4};

	// 書き出し 
	// 下位4bit、上位4bitの面を出力する 
	fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
	for (s32 plane = 0; plane < 2; plane++) {
		for (s32 by = 0; by < block_ynum; by++) {
			for (s32 bx = 0; bx < block_xnum; bx++) {

				// 128x128面1枚 = 16x16タイル8x8個、列ペア 
				for (s32 pair = 0; pair < 4; pair++) {
					for (s32 row = 0; row < 8; row++) {
						for (s32 col = 0; col < 2; col++) {
							s32 colInBlock = pair * 2 + col;
							s32 gx = bx * 8 + colInBlock;
							s32 gy = by * 8 + row;
							s32 index = gy * fullCw + gx;
							
							u16 sg0[16];
							u16 sg1[16];
							u16 sg2[16];
							u16 sg3[16];
							PackSGPlane(img, index, nibbleShifts[plane], sg0, sg1, sg2, sg3);
							fwrite(sg0, sizeof(u16), 16, fp);
							fwrite(sg1, sizeof(u16), 16, fp);
							fwrite(sg2, sizeof(u16), 16, fp);
							fwrite(sg3, sizeof(u16), 16, fp);
						}
					}
				}
			}
		}
	}

	// ファイル閉じ 
	fclose(fp);

	// OK
	return (0);
}
//--------------------------------------------------------------------------------------------------
// PackCGPlane
// Desc		: 8x8タイル1枚を4bit分、cg0(ch1|ch0)/cg1(ch3|ch2)のワードペア形式でパックする 
// Param	: 元イメージ（ピクセルあたり16bit） 
//			: キャラクタインデックス 
//			: ニブルシフト（4bitなら0、8bitなら4）  
//			: 出力先1
//			: 出力先2
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
void SupEncoder::PackCGPlane(Image *img, s32 index, s32 nibbleShift, u16 *cg0, u16 *cg1)
{
	// ビットプレーン生成 
	for (s32 y = 0; y < 8; y++) {
		u16 word0 = 0;	// ch1|ch0
		u16 word1 = 0;	// ch3|ch2
		for (s32 x = 0; x < 8; x++) {
			u32 pixel = img->getCharacterPixel(index, x, y);
			u32 nibble = (pixel >> nibbleShift) & 0xf;
			u32 ch0 = (nibble >> 0) & 1;
			u32 ch1 = (nibble >> 1) & 1;
			u32 ch2 = (nibble >> 2) & 1;
			u32 ch3 = (nibble >> 3) & 1;
			word0 |= (ch0 << ( 7 - x));
			word0 |= (ch1 << (15 - x));
			word1 |= (ch2 << ( 7 - x));
			word1 |= (ch3 << (15 - x));
		}
		cg0[y] = word0;
		cg1[y] = word1;
	}
}
//--------------------------------------------------------------------------------------------------
// PackSGPlane
// Desc		: 16x16タイル1枚を4bit分、sg0-sg3の独立プレーンでパックする 
// Param	: 元イメージ（ピクセルあたり16bit） 
//			: キャラクタインデックス 
//			: ニブルシフト（4bitなら0、8bitなら4）  
//			: 出力先1
//			: 出力先2
//			: 出力先3
//			: 出力先4
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
void SupEncoder::PackSGPlane(
	Image *img, s32 index, s32 nibbleShift, u16 *sg0, u16 *sg1, u16 *sg2, u16 *sg3)
{
	for (s32 y = 0; y < 16; y++) {
		u16 word0 = 0;
		u16 word1 = 0;
		u16 word2 = 0;
		u16 word3 = 0;
		for (s32 x = 0; x < 16; x++) {
			u32 pixel = img->getCharacterPixel(index, x, y);
			u32 nibble = (pixel >> nibbleShift) & 0xf;
			word0 |= ((nibble >> 0) & 1) << (15 - x);
			word1 |= ((nibble >> 1) & 1) << (15 - x);
			word2 |= ((nibble >> 2) & 1) << (15 - x);
			word3 |= ((nibble >> 3) & 1) << (15 - x);
		}
		sg0[y] = word0;
		sg1[y] = word1;
		sg2[y] = word2;
		sg3[y] = word3;
	}
}

