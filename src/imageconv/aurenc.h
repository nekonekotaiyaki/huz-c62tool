//--------------------------------------------------------------------------------------------------
// File		: aurenc.h
// Desc		: HuC6273用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#ifndef	__AURORA_ENCODER_H__
#define	__AURORA_ENCODER_H__

#include "common.h"
#include "encoder.h"

// カラーモード 
#define	APIC_CMODE_I6C3		(0)
#define	APIC_CMODE_I5C4		(1)
#define	APIC_CMODE_I4C5		(2)
#define	APIC_CMODE_I3C6		(3)
#define	APIC_CMODE_INDEX	(4)

class AuroraEncoder : public Encoder {
public:
	AuroraEncoder(s32 type, bool outputClut, bool outputPacket, s32 colorMode);
	virtual ~AuroraEncoder();
	virtual s32 exec(Image *image, Clut *clut, const char *outputfile) override;

private:
	u32 GetPow2(u32 n);
	u16 *GenerateGradClut(u32 *inYUV, s32 Ibits, s32 Cbits);
	s32 OutputImage(u16 *img, u32 w, u32 h, const char *outputfile);
	s32 OutputPacket(u16 *img, u32 w, u32 h, const char *outputfile);

	s32	mColorMode;
	bool	mIsOutputPacket;
};

#endif	// __AURORA_ENCODER_H__
