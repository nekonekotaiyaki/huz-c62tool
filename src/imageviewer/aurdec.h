//--------------------------------------------------------------------------------------------------
// File		: aurdec.h
// Desc		: HuC6273用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#ifndef	__AURORA_DECODER_H__
#define	__AURORA_DECODER_H__

#include "common.h"
#include "decoder.h"
#include "apic_iccolor.h"

class AuroraDecoder : public Decoder {
public:
	AuroraDecoder();
	virtual ~AuroraDecoder();
	virtual s32 exec(u8 *image, u8 *clut) override;

	inline ID3D11Device *device() {
		return (mICColor->device());
	}
	inline ID3D11DeviceContext *context() {
		return (mICColor->context());
	}

	inline u16 *clut() {
		return (&mClut[0]);
	}
	inline u8 colorMode() {
		return (mColorMode);
	}

private:
	APIC::ICColor	*mICColor;
	u8	mColorMode;
	u16	mClut[512];
};

#endif	// __AURORA_DECODER_H__
