//--------------------------------------------------------------------------------------------------
// File		: rpic_idct.h
// Desc		: rainbow picture IDCT クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_IDCT_H__
#define	__RPIC_IDCT_H__

#include "common.h"
#include "compute/compute.h"

namespace RPIC {

class IDct : public Compute {
public:
	IDct(bool renderWithGpu);
	virtual ~IDct();
	virtual s32 init() override;
	virtual s32 shutdown() override;
	s32 exec(u32 *idct_out, float *dct_in, s32 *corr_yuv, u32 num);

	// RLEイメージをGPU転送のため、UAVバッファに書き込む 
	s32 writeImage(u8 *imageBuffer, u32 size);

	inline ID3D11ShaderResourceView *outputSRV() {
		return (mInitialized ? mStages[1]->outSRV() : nullptr);
	}
private:
	bool	mRenderWithGpu;
};

}	// RPIC

#endif	// __RPIC_IDCT_H__
