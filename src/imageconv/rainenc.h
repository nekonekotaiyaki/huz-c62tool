//--------------------------------------------------------------------------------------------------
// File		: rainenc.h
// Desc		: HuC6271用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#ifndef	__RAINBOW_ENCODER_H__
#define	__RAINBOW_ENCODER_H__

#include "common.h"
#include "encoder.h"
#include "rpic_dct.h"
#include "rpic_exporter.h"

class ColorQuantizer;

class RainbowEncoder : public Encoder {
public:
	RainbowEncoder(s32 type, bool outputClut);
	virtual ~RainbowEncoder();
	virtual s32 exec(Image *image, Clut *clut, const char *outputfile) override;
	void initDCT(bool useNRL, u32 rgbNRL, u8 qc, float gamma);
	void initRLE(u32 bpp);
	s32 addCommonColors(Image *image, Clut *clut);
	s32 buildCommonClut(const char *outputfile);

private:
	s32 EncodeDCT(const char *outputfile, Image *image);
	s32 EncodeRLE(const char *outputfile, Image *image, Clut *clut);

	// DCT
	s32 EncodeDCTSub(Image *input, const char *outputfile);

	RPIC::Exporter	*mExporter;
	RPIC::Dct		*mDct;
	ColorQuantizer	*mCommonQuant;	// 全イメージで共有するパレット（nullptr=イメージごとに作る）
	u32				mNRLColor;
	u32				mTargetBpp;
	bool			mIsUseNRL;
	float			mGamma;
};

#endif	// __RAINBOW_ENCODER_H__
