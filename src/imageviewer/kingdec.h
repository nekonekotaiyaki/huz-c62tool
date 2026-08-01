//--------------------------------------------------------------------------------------------------
// File		: kingdec.h
// Desc		: HuC6272用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#ifndef	__KING_DECODER_H__
#define	__KING_DECODER_H__

#include "common.h"
#include "decoder.h"

class KingDecoder : public Decoder {
public:
	KingDecoder();
	virtual ~KingDecoder();
	virtual s32 exec(u8 *image, u8 *clut) override;

private:
	s32 DecodeTiledImage(u8 *imageTop, u8 *clutTop, u8 bpp, u8 block_xnum, u8 block_ynum);
	s32 DecodeDotImage(u8 *imageTop, u8 *clutTop, u8 bpp);
	u32 GetCharacterKramStride(u8 bpp);
	void DecodeBlock(u16 **src, u16 *clut, u8 bpp, s32 bxTop, s32 byTop, u32 stride);
	void DecodeTile(u16 *tile, u16 *clut, u8 bpp, s32 txTop, s32 tyTop);
};

#endif	// __KING_DECODER_H__
