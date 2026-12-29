//--------------------------------------------------------------------------------------------------
// File		: rainbowenc.h
// Desc		: HuC6271用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#include "rainenc.h"
#include "bmpreader.h"
#include "colorquant/colorquant.h"
#include "rpic_mcu.h"
#include "rpic_huffenc.h"
#include "rpic_rle.h"
#include <stdio.h>
#include <vector>

//--------------------------------------------------------------------------------------------------
// RainbowEncoder
// Desc		: コンストラクタ 
// Param	: タイプ 
//			: CLUTを出力するかどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainbowEncoder::RainbowEncoder(s32 type, bool outputClut)
	: Encoder(type, outputClut)
{
	mExporter = new RPIC::Exporter();
	mDct = nullptr;
	mCommonQuant = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~RainbowEncoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainbowEncoder::~RainbowEncoder()
{
	delete mExporter;
	if (mDct) {
		delete mDct;
	}
	if (mCommonQuant) {
		delete mCommonQuant;
	}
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
s32 RainbowEncoder::exec(Image *image, Clut *clut, const char *outputfile)
{
	// 初期化  
	mExporter->reset();

	// 16の倍数でチェック 
	if (((image->width() % 16) != 0) || ((image->height() % 16) != 0)) {
		fprintf(stderr, "rainbow picture wdith and height must be multiple of 16.\n");
		return (-1);
	}

	// 横幅は16x16=256でなければならない 
	if (image->width() != 256) {
		fprintf(stderr, "rainbow picture wdith must be just 256 pixel.\n");
		return (-1);
	}

	/*
	 * データは許容して、表示側で選ぶほうがいいかな？ 
	// 高さは16x15=240以下でなければならない 
	if (image->height() > 240) {
		fprintf(stderr, "rainbow picture height must be 240 or under pixel.\n");
		return (-1);
	}
	*/

	// イメージはフルカラーにする 
	Image *srcImg = ConvertToFullColorImage(image, clut);

	// フルカラーならDCT、パレットならRLE 
	s32 result;
	if (mTargetBpp == 24) {
		result = EncodeDCT(outputfile, srcImg);
	}
	else {

		// YUVにしてから減色する 
		Image *yuvImg = ConvertFullColorToYuvImage(srcImg);
		u8 *mask = MakeKeyColorMask(image, srcImg->width(), srcImg->height());
		ColorQuantizer ownQuant;
		ColorQuantizer *cq = mCommonQuant;
		if (!cq) {

			// このイメージだけのパレットを作る 
			cq = &ownQuant;
			cq->addPixels(
				yuvImg->data(),
				yuvImg->width(),
				yuvImg->height(),
				yuvImg->pitch(),
				24,
				mask);
			cq->buildPalletes();
		}
		u16 *reducedImg = cq->reduce16(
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

		u32 n = 1 << mTargetBpp;
		u16 *yuv = cq->makeClut(mTargetBpp);	// YUV844。Clutが所有する 

		// 抜け色を保存する。パレットを共有するときは、イメージごとに変えられない 
		if (!mCommonQuant) {
			SetKeyColor(yuv, image, clut);
		}

		// エンコード 
		Clut *newClut = new Clut((u8*)yuv, n, sizeof(u16), CLUT_FORMAT_YUV);
		Image *newImg = new Image(
			(u8*)reducedImg,
			reducedPitch,
			srcImg->width(),
			srcImg->height(),
			mTargetBpp,
			IMAGE_FORMAT_INDEX);
		result = EncodeRLE(outputfile, newImg, newClut);
		delete newImg;
		delete newClut;
	}
	delete srcImg;
	return (result);
}
//--------------------------------------------------------------------------------------------------
// initDCT
// Desc		: DCTパラメータを設定する 
// Param	: NRLを利用するかどうか 
//			: NRLカラー（RGB） 
//			: 係数（0-15）
//			: ガンマ値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainbowEncoder::initDCT(bool useNRL, u32 rgbNRL, u8 qc, float gamma)
{
	mTargetBpp = 24;
	mGamma = gamma;
	mIsUseNRL = useNRL;

	// NRLカラー 
	u32 yuv = RGBToYUV24(rgbNRL);
	u8 y = (yuv & 0xff0000) >> 16;
	u8 u = (yuv & 0x00ff00) >> 8;
	u8 v = (yuv & 0x0000ff) >> 0;
	mNRLColor = (y | (u << 8) | (v << 16));

	// 初期化しておく 
	if (!mDct) {
		delete mDct;
	}
	mDct = new RPIC::Dct(qc);
}
//--------------------------------------------------------------------------------------------------
// initRLE
// Desc		: RLEパラメータを設定する 
// Param	: ターゲットビット深度 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainbowEncoder::initRLE(u32 bpp)
{
	mTargetBpp = bpp;
}
//--------------------------------------------------------------------------------------------------
// addCommonColors
// Desc		: 全イメージで共有するパレットのために、色を集める。execの前に、全イメージぶん呼ぶ 
// Param	: 入力イメージ 
//			: 入力CLUT 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowEncoder::addCommonColors(Image *image, Clut *clut)
{
	if (!mCommonQuant) {
		mCommonQuant = new ColorQuantizer();
	}

	// YUVにしてから集める 
	Image *srcImg = ConvertToFullColorImage(image, clut);
	Image *yuvImg = ConvertFullColorToYuvImage(srcImg);
	u8 *mask = MakeKeyColorMask(image, srcImg->width(), srcImg->height());
	s32 result = mCommonQuant->addPixels(
		yuvImg->data(),
		yuvImg->width(),
		yuvImg->height(),
		yuvImg->pitch(),
		24,
		mask);
	delete[] mask;
	delete yuvImg;
	delete srcImg;
	return (result);
}
//--------------------------------------------------------------------------------------------------
// buildCommonClut
// Desc		: 集めた色から、全イメージで共有するパレットを作って出力する 
// Param	: 出力ファイル名（ベース名） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowEncoder::buildCommonClut(const char *outputfile)
{
	if (!mCommonQuant || (mCommonQuant->buildPalletes() < 0)) {
		return (-1);
	}

	// YUV844。Clutが所有する 
	u16 *yuv = mCommonQuant->makeClut(mTargetBpp);
	if (!yuv) {
		return (-1);
	}
	Clut clut((u8*)yuv, 1 << mTargetBpp, sizeof(u16), CLUT_FORMAT_YUV);
	return (OutputClut(&clut, outputfile));
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// EncodeDCT
// Desc		: DCTによる符号化 
// Param	: 出力ファイル名（ベース名） 
//			: 対象のイメージ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowEncoder::EncodeDCT(const char *outputfile, Image *image)
{
	// DCTの初期化 
	s32 result = mDct->init();
	if (result < 0) {
		return (-1);
	}

	// YUV24に変換 
	u32 rowbytes = image->width() * 3;	// 24bit
	u32 size = rowbytes * image->height();
	u8 *yuv24 = new u8[size];
	u8 *dest = yuv24;
	for (s32 y = 0; y < (s32)image->height(); y++) {
		u32 offset = y * image->pitch();
		u8 *src = image->data() + offset;
		for (s32 x = 0; x < image->width(); x++) {
			u8 b = src[0];
			u8 g = src[1];
			u8 r = src[2];
			u32 color = RGBToYUV24((r << 16) | (g << 8) | b);
			dest[0] = (color & 0xff0000) >> 16;
			dest[1] = (color & 0x00ff00) >> 8;
			dest[2] = (color & 0x0000ff);
			dest += 3;
			src += (image->depth() / 8);
		}
	}

	// YUV24のイメージ生成 
	Image *imgYUV = new Image(
		yuv24,
		rowbytes,
		image->width(),
		image->height(),
		24,
		IMAGE_FORMAT_YUV);

	// エンコード 
	result = EncodeDCTSub(imgYUV, outputfile);

	// 破棄 
	delete imgYUV;
	
	// OK 
	return (result);
}
//--------------------------------------------------------------------------------------------------
// EncodeRLE
// Desc		: RLEによる符号化 
// Param	: 出力ファイル名（ベース名）
//			: 対象データ 
//			: 対象のパレットデータ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowEncoder::EncodeRLE(const char *outputfile, Image *image, Clut *clut)
{
	s32 kr_block_num = image->height() / 16;	// ブロック単位で管理 
	u8 bpp = clut->numBits();

	// ブロック単位で行う 
	for (s32 i = 0; i < kr_block_num; i++) {
		RPIC::RLE rle;
		mExporter->addRLEBlock(rle.encode(i, image, bpp));
	}

	// Clutを出力 
	if (mIsOutputClut) {
		s32 result = OutputClut(clut, outputfile);
		if (result < 0) {
			return (-1);
		}
	}

	// イメージを出力 
	return (mExporter->exportRLE(image->width(), image->height(), outputfile));
}

//--------------------------------------------------------------------------------------------------
// EncodeDCTSub
// Desc		: DCT圧縮する 
// Param	: 入力YUVイメージ 
//			: 出力ファイル名（ベース名）
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowEncoder::EncodeDCTSub(Image *input, const char *outputfile)
{
	// 8x8分割 
	input->makeCharacterTable(IMAGE_CHARTYPE_8x8);

	// 圧縮して出力 
	std::vector<RPIC::McuBlock*> mcuBlocks;
	{
		const u32 cw = input->width() >> 3;		// 256決め打ちになっているはず 
		const u32 ch = input->height() >> 3;
		std::vector<RPIC::Mcu*> mcuTable;
		for (s32 i = 0; i < (s32)ch; i += 2) {
			for (s32 j = 0; j < (s32)cw; j += 2) {
				RPIC::McuData *lt = new RPIC::McuData(input, ((i+0)*cw)+(j+0), mNRLColor);
				RPIC::McuData *lb = new RPIC::McuData(input, ((i+1)*cw)+(j+0), mNRLColor);
				RPIC::McuData *rt = new RPIC::McuData(input, ((i+0)*cw)+(j+1), mNRLColor);
				RPIC::McuData *rb = new RPIC::McuData(input, ((i+1)*cw)+(j+1), mNRLColor);
				mcuTable.push_back(new RPIC::Mcu(lt, lb, rt, rb));
			}
			mcuBlocks.push_back(
				new RPIC::McuBlock(mcuBlocks.size(), mcuTable.data(), mcuTable.size()));
			mcuTable.clear();
		}

		// DCT実行 
		mDct->exec(mcuBlocks.data(), mcuBlocks.size());
	}

	// 処理を開始する 
	for (s32 i = 0; i < (s32)mcuBlocks.size(); i++) {

		// データ
		RPIC::Exporter::DCTBlock *dctBlock = new RPIC::Exporter::DCTBlock();
		RPIC::HuffmanEncoder huff = RPIC::HuffmanEncoder(dctBlock->huffmanWriter());
		bool hasQt = false;

		// 最初のデータのみ量子化テーブルを書き出す 
		if (i == 0) {
			huff.writeQuantumTable(mDct->qtsource());
			hasQt = true;
		}

		// ブロックは横に16個のMCUを持つ 
		// 256x16ラスター 
		s32 skipCount = 0;
		for (s32 j = 0; j < 16; j++) {
			RPIC::Mcu *mcu = mcuBlocks[i]->mcu(j);

			// DCTの結果を取得するアドレス 
			s32 *dctResult = mcu->dctResult();
#if 0
			printf("%d: mcu=%d, dct=%d,%d,%d,%d,%d,%d\n",
				i,
				j,
				dctResult[0 * 64],
				dctResult[1 * 64],
				dctResult[2 * 64],
				dctResult[3 * 64],
				dctResult[4 * 64],
				dctResult[5 * 64]);
#endif

			// NRL
			if (mIsUseNRL) {
				if (mcu->isSameColor()) {
					skipCount++;
					continue;
				}

				// 溜まっていたらフラッシュ 
				if (skipCount > 0) {
					huff.writeNRL(skipCount);
					skipCount = 0;
				}
			}

			// 量子化する 
			if (mDct->isUseAutoQc()) {
				mDct->quantize(dctResult, mGamma);
			}

			// 量子化係数を書き出す 
			huff.writeQuantumCoef(mDct->qtcoef());

			// ハフマン符号化 
			huff.compress(
				&dctResult[0 * 64],		// y1
				&dctResult[1 * 64],		// y2
				&dctResult[2 * 64],		// y3
				&dctResult[3 * 64],		// y4
				&dctResult[4 * 64],		// u
				&dctResult[5 * 64]);	// v
		}

		// 残りをフラッシュ 
		if (skipCount > 0) {
			huff.writeNRL(skipCount);
		}

		// まとめる 
		huff.terminate();
		dctBlock->buildData(hasQt);

		// 追加 
		mExporter->addDCTBlock(dctBlock);
	}
	//printf("input:%d,%d\n", input->width(), input->height());
	return (mExporter->exportDCT(input->width(), input->height(), mNRLColor, outputfile));
}

