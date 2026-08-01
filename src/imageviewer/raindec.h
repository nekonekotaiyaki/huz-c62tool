//--------------------------------------------------------------------------------------------------
// File		: raindec.h
// Desc		: HuC6271用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#ifndef	__RAINBOW_DECODER_H__
#define	__RAINBOW_DECODER_H__

#include "common.h"
#include "decoder.h"
#include "rpic_dctmcu.h"
#include "rpic_idct.h"
#include "rpic_rram.h"

class RainbowDecoder : public Decoder {
public:
	RainbowDecoder(bool transToGpu);
	virtual ~RainbowDecoder();
	virtual s32 exec(u8 *image, u8 *clut) override;

	s32 execAndTransfer(s32 frame, u8 *image, u8 *clut);

	inline ID3D11Device *device() {
		return (mIDct->device());
	}
	inline ID3D11DeviceContext *context() {
		return (mIDct->context());
	}
	inline ID3D11ShaderResourceView *srv() {
		return (mIDct->outputSRV());
	}

private:
	u8 *DecodeDCT(u8 *addr, u8 kr_block_num, u8 NRy, u8 NRu, u8 NRv);
	u8 *DecodeRLE(u8 *addr, u8 kr_block_num, s32 *format);
	s32 DecodeAndTransDCT(s32 frame, u8 *addr, u8 kr_block_num, u8 NRy, u8 NRu, u8 NRv);
	s32 DecodeAndTransRLE(s32 frame, u8 *imageTop, u8 *clutTop, s32 clutNum, u8 kr_block_num);
	s32 CreateImageFromDCT(u8 *imageTop, u8 kr_block_num, u8 NRy, u8 NRu, u8 NRv);
	s32 CreateImageFromRLE(u8 *imageTop, u8 *clutTop, s32 clutNum, u8 kr_block_num);
	s32 DecodeMcuBlock(RPIC::DctMcuBlock **dctBlockOut, s32 frame, u8 *addr, u8 NRy, u8 NRu, u8 NRv);
	s32 GetTermBlockSize(u8 *addr);
	bool IsEndBlock(u8 *addr);

	u8	mQt[128];
	RPIC::IDct	*mIDct;
	RPIC::RRam	*mRRam;
};

#endif	// __RAINBOW_DECODER_H__
