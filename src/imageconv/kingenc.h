//--------------------------------------------------------------------------------------------------
// File		: kingenc.h
// Desc		: HuC6272用イメージエンコーダ  
//--------------------------------------------------------------------------------------------------
#ifndef	__KING_ENCODER_H__
#define	__KING_ENCODER_H__

#include "common.h"
#include "encoder.h"

class KingEncoder : public Encoder {
public:
	KingEncoder(s32 type, bool outputClut, s32 bpp);
	virtual ~KingEncoder();
	virtual s32 exec(Image *image, Clut *clut, const char *outputfile) override;

private:
	s32 OutputFullColor(const char *outputfile, Image *image, Clut *clut);
	s32 OutputIndexColor(const char *outputfile, Image *image, Clut *clut);
	Image *MakeBlockImage(Image *padImg, u32 bx, u32 by);
	Image *MakeDotImage(Image *padImg);
	void PackTile(u16 **dest, Image *padImg, u32 index);
	void PackIndexColorTile(u16 **dest, Image *image, u32 index);
	void PackFullColorTile(u16 **dest, Image *image, u32 index);
	Image *PackIndexColorBitmap(Image *image);
	Image *PackFullColorBitmap(Image *image);

	bool	mIsTiled;
	s32		mTargetBpp;
};

#endif	// __KING_ENCODER_H__
