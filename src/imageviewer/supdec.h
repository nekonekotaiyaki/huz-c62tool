//--------------------------------------------------------------------------------------------------
// File		: supdec.h
// Desc		: HuC6270用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#ifndef	__7UP_DECODER_H__
#define	__7UP_DECODER_H__

#include "common.h"
#include "decoder.h"

class SupDecoder : public Decoder {
public:
	SupDecoder();
	virtual ~SupDecoder();
	virtual s32 exec(u8 *image, u8 *clut) override;

private:
	s32 DecodeSG(u8 *imageTop, u8 *clutTop, u8 bpp, u8 block_xnum, u8 block_ynum);
	s32 DecodeCG(u8 *imageTop, u8 *clutTop, u8 bpp, u8 block_xnum, u8 block_ynum);
	void DecodeSGBlock(const u16 **cursor, u8 *buff, s32 pitch, s32 bx, s32 by, s32 nibbleShift);
	void DecodeCGBlock(const u16 **cursor, u8 *buff, s32 pitch, s32 bx, s32 by, s32 nibbleShift);
	void UnpackSGPlane(const u16 **cursor, u8 *dest, s32 pitch, s32 nibbleShift);
	void UnpackCGPlane(const u16 **cursor, u8 *dest, s32 pitch, s32 nibbleShift);
	void ApplyClut(const u8 *buff, s32 pitch, u8 *clutTop);
};

#endif	// __7UP_DECODER_H__
