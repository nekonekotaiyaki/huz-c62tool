//--------------------------------------------------------------------------------------------------
// File		: aurenc.cpp
// Desc		: HuC6273用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#include "aurenc.h"
#include "c62img.h"
#include "colorquant/colorquant.h"
#include <stdio.h>
#include <string.h>
#include <string>


//--------------------------------------------------------------------------------------------------
// AuroraEncoder
// Desc		: コンストラクタ 
// Param	: タイプ 
//			: CLUTを出力するかどうか 
//			: パケット形式を出力するかどうか 
//			: カラーモード 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AuroraEncoder::AuroraEncoder(s32 type, bool outputClut, bool outputPacket, s32 colorMode)
	: Encoder(type, outputClut)
{
	mColorMode = colorMode;
	mIsOutputPacket = outputPacket;
}
//--------------------------------------------------------------------------------------------------
// ~AuroraEncoder
// Desc		: デストラクタ 
// Param	: なし
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AuroraEncoder::~AuroraEncoder()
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
s32 AuroraEncoder::exec(Image *image, Clut *clut, const char *outputfile)
{
	// サイズチェック 
	if ((image->width() > 256) || (image->height() > 256)) {
		fprintf(stderr, "aurora picture wdith and height must be 256 or less.\n");
		return (-1);
	}

	// パレットの有無  
	if (image->depth() <= 8) {

		// CLUTあるよね？ 
		if (!clut) {
			fprintf(stderr, "clut file is not found.\n");
			return (-1);
		}
	}

	// 24bitにする 
	Image *image24 = ConvertToFullColorImage(image, clut);

	// ターゲットビット深度 
	u8 target_bpp = 9;
	switch (mColorMode) {
	case APIC_CMODE_I6C3: target_bpp = 3; break;
	case APIC_CMODE_I5C4: target_bpp = 4; break;
	case APIC_CMODE_I4C5: target_bpp = 5; break;
	case APIC_CMODE_I3C6: target_bpp = 6; break;
	}

	// カラーモードに合わせて減色する 
	ColorQuantizer cq;
	cq.addPixels(image24->data(), image24->width(), image24->height(), image24->pitch(), 24);
	cq.buildPalletes();
	u16 *reducedImg = cq.reduce16(
		image24->data(),
		image24->width(),
		image24->height(),
		image24->pitch(),
		24,
		target_bpp);

	// 2のべき乗でコピーしなおし 
	u16 *outImg = nullptr;
	u32 w = GetPow2(image24->width());
	u32 h = GetPow2(image24->height());
	{
		// 割り当て 
		outImg = new u16[w * h];
		memset(outImg, 0, w * h * 2);

		// コピー 
		u16 *dest = outImg;
		u16 *src = reducedImg;
		for (s32 y = 0; y < image24->height(); y++) {
			memcpy(dest, src, image24->width() * 2);
			src += image24->width();
			dest += w;
		}
	}

	s32 result;

	// パレットの作成 
	Clut *outClut;
	if (mColorMode != APIC_CMODE_INDEX) {
		s32 Ibits = 9 - target_bpp;
		s32 Cbits = target_bpp;
		u32 *inRGB = cq.srcClut(target_bpp);
		u32 *outRGB = GenerateGradClut(inRGB, Ibits, Cbits);
		outClut = new Clut((u8*)outRGB, 512, sizeof(u32), CLUT_FORMAT_RGB);
	}
	else {
		u32 *data = cq.srcClut(9);
		outClut = new Clut((u8*)data, 512, sizeof(u32), CLUT_FORMAT_RGB);
	}

	// CLUTを書き出す 
	if (mIsOutputClut) {
		result = OutputClut(outClut, outputfile);
		if (result < 0) {
			return (-1);
		}
	}

	// イメージを書き出す 
	result = OutputImage(outImg, w, h, outputfile);

	// OKなら 
	if ((result == 0) && mIsOutputPacket) {
		result = OutputPacket(outImg, w, h, outputfile);
	}

	// 破棄 
	delete[] reducedImg;
	delete image24;
	delete outClut;

	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// GetPow2
// Desc		: 2のべき乗化 
// Param	: 入力値 
// Return	: 2のべき乗（最大256） 
//--------------------------------------------------------------------------------------------------
u32 AuroraEncoder::GetPow2(u32 n)
{
	u32 result = 1;
	while ((result < n) && (result < 256)) {
		result <<= 1;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// GenerateGradClut
// Desc		: グラデーションCLUTを生成する 
// Param	: 入力CLUTへのポインタ 
//			: Iビット 
//			: Cビット 
// Return	: 512サイズのCLUT 
//--------------------------------------------------------------------------------------------------
u32 *AuroraEncoder::GenerateGradClut(u32 *inRGB, s32 Ibits, s32 Cbits)
{
	// この関数ではI=0を黒、I=(1<<Ibits)-1を元の色としてパレットを作っている 
	// パレットそのものがライティングカラーとなるため、元来はゲームによると思われる 
	// サンプルとしてここではそうした。
	// C6273は平行光x2、環境光x1、鏡面反射光x1をIとして求めます。
	// 白っぽくしたいならIの最大を白にします。 

	u32 *outRGB = new u32[512];
	memset(outRGB, 0, sizeof(u32) * 512);

	s32 iCount = 1 << Ibits;
	s32 cCount = 1 << Cbits;
	s32 iMax = iCount - 1;

	for (s32 I = 0; I < iCount; I++) {
		// 黒（I=0）→元の色（I=iMax）の線形補間 
		float t = (float)I / (float)iMax;
		u32 *src = inRGB;
		for (s32 C = 0; C < cCount; C++) {
			u8 R = (u8)((*src >> 16) & 0xff);
			u8 G = (u8)((*src >>  8) & 0xff);
			u8 B = (u8)((*src >>  0) & 0xff);
			u8 oR = (u8)(R * t + 0.5f);
			u8 oG = (u8)(G * t + 0.5f);
			u8 oB = (u8)(B * t + 0.5f);
			s32 idx = (I << Cbits) | C;
			outRGB[idx] = ((u32)oR << 16) | ((u32)oG << 8) | ((u32)oB << 0);
			src++;
		}
	}
	return (outRGB);
}
//--------------------------------------------------------------------------------------------------
// OutputImage
// Desc		: イメージファイルを出力する 
// Param	: イメージデータへのポインタ 
//			: イメージ幅  
//			: イメージ高さ 
//			: ファイルのベース名 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AuroraEncoder::OutputImage(u16 *img, u32 w, u32 h, const char *outputfile)
{
	// データサイズ 
	u32 data_size = w * h * sizeof(u16);

	// ファイルヘッダ 
	// データサイズは収まらないので0 
	C62IMAGEHEADER header = {
		C62IMG_TYPE_APIC,
		16,
		0,
		(u16)w,
		(u16)h,
		{
			(u8)mColorMode,
			(u8)((data_size >>  0) & 0xff),
			(u8)((data_size >>  8) & 0xff),
			(u8)((data_size >> 16) & 0xff),
		}
	};

	// 書き出し 
	std::string filename = std::string(outputfile) + ".apic";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		fwrite(img, data_size, 1, fp);
		fclose(fp);
		return (0);
	}

	fprintf(stderr, "cannot open file.: %s\n", filename.c_str());
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// OutputPacket
// Desc		: イメージファイルをパケット形式で出力する 
// Param	: イメージデータへのポインタ 
//			: イメージ幅  
//			: イメージ高さ 
//			: ファイルのベース名 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AuroraEncoder::OutputPacket(u16 *img, u32 w, u32 h, const char *outputfile)
{
	// ファイルヘッダ 
	// データサイズは収まらないので0 
	C62IMAGEHEADER header = {
		C62IMG_TYPE_APPK,
		0,		// bpp
		0,		// data_size
		(u16)w,
		(u16)h,
		{0},
	};

	// ヘッダパラメータ 
	struct PARAMETER {
		u8	colorMode;
		u8	numBlocks;
		u16	padding;
		u32	size;
	} *parameter = (PARAMETER*)&header.parameter[0];
	parameter->colorMode = (u8)mColorMode;
	parameter->numBlocks = 1;

	// パケット形式 
	struct CMD {
		u16 head;
		std::vector<u16> body;
	};
	const u16 putimgHead = (6 << 12) | (1 << 8);	// PutImage, to texture buffer
	std::vector<CMD> putimgCmd;

	// いろいろやり方があると思うが、
	// 128x128を1バンクとして扱う方法で作る 
	if (w > 128) {
		parameter->numBlocks *= 2;
	}
	if (h > 128) {
		parameter->numBlocks *= 2;
	}

	// 128x1をベースに書き出す 
	parameter->size = 0;
	for (s32 i = 0; i < parameter->numBlocks; i++) {
		s32 xDiv = (w > 128) ? 2 : 1;
		s32 ofsx = (i % xDiv) * 128;
		s32 ofsy = (i / xDiv) * 128;
		s32 bankW = ((ofsx + 128) <= (s32)w) ? 128 : (w - ofsx);
		s32 bankH = ((ofsy + 128) <= (s32)h) ? 128 : (h - ofsy);
		for (s32 y = 0; y < bankH; y++) {

			// スキャンラインのポインタをセット 
			u16 *line = img + ((ofsy + y) * w) + ofsx;

			// コマンド生成 
			CMD cmd;
			{
				// コマンドヘッダ 
				// opcode + subcode + length
				// 長さはデータとターミネーションコードを含んだWORD数 
				// ※ターミネーションコードは省略可能だが、WORD数には含めること 
				cmd.head = putimgHead | (5 + bankW);

				// rect is 4 WORDs
				cmd.body.push_back(ofsx);				// Left
				cmd.body.push_back(ofsy + y);			// Top
				cmd.body.push_back(ofsx + bankW - 1);	// Right
				cmd.body.push_back(ofsy + y);			// Bottom

				// ピクセル 
				for (s32 x = 0; x < bankW; x++) {
					cmd.body.push_back(line[x]);
				}
			}
			putimgCmd.push_back(cmd);

			// サイズ更新 
			parameter->size += ((cmd.head & 0xff) * sizeof(u16));
		}
	}

	// 書き出し 
	std::string filename = std::string(outputfile) + ".appk";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		
		// パケットを書き出す 
		for (s32 i = 0; i < (s32)putimgCmd.size(); i++) {
			CMD cmd = putimgCmd[i];
			fwrite(&cmd.head, sizeof(u16), 1, fp);
			fwrite(cmd.body.data(), sizeof(u16), cmd.body.size(), fp);
		}
		fclose(fp);
		return (0);
	}

	fprintf(stderr, "cannot open file.: %s\n", filename.c_str());
	return (-1);
}

