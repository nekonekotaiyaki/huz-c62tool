//--------------------------------------------------------------------------------------------------
// File		: supenc.h
// Desc		: HuC6270用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#ifndef	__7UP_ENCODER_H__
#define	__7UP_ENCODER_H__

#include "common.h"
#include "encoder.h"

class SupEncoder : public Encoder {
public:
	SupEncoder(s32 type, bool outputClut, s32 bpp);
	virtual ~SupEncoder();
	virtual s32 exec(Image *image, Clut *clut, const char *outputfile) override;

private:
	s32 OutputCG(const char *outputfile, Image *img);
	s32 OutputSG(const char *outputfile, Image *img);
	s32 OutputCG4(const char *outputfile, Image *img);
	s32 OutputSG4(const char *outputfile, Image *img);
	s32 OutputCG8(const char *outputfile, Image *img);
	s32 OutputSG8(const char *outputfile, Image *img);
	void PackCGPlane(Image *img, s32 index, s32 nibbleShift, u16 *cg0, u16 *cg1);
	void PackSGPlane(
		Image *img, s32 index, s32 nibbleShift, u16 *sg0, u16 *sg1, u16 *sg2, u16 *sg3);

	s32	mTargetBpp;
};

#endif	// __7UP_ENCODER_H__
