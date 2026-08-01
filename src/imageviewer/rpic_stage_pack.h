//--------------------------------------------------------------------------------------------------
// File		: rpic_stage_pack.h
// Desc		: パック処理ステージ 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_STAGE_PACK_H__
#define	__RPIC_STAGE_PACK_H__

#include "common.h"
#include "compute/compute.h"

namespace RPIC {

// パッキングステージ 
class PackStage : public Compute::Stage {
public:
	struct PARAM {
		ID3D11UnorderedAccessView *inUAV;
		s32 *corr_yuv;
		u32 *idct_out;
		u32 num;
		bool renderWithGpu;
	};

	PackStage(ID3D11DeviceContext *ctx, ID3D11Buffer *upload, ID3D11Buffer *readback);
	virtual ~PackStage();
	s32 init(ID3D11Device *dev) override;
	s32 shutdown() override;
	s32 exec(void *param) override;

	// RLEをデコードしたイメージをUAVに書き込む 
	s32 writeImageToUAV(u8 *imageBuffer, u32 size);

private:
	ID3D11Buffer	*mCBuff;		// corrテーブル 
};

}	// PRIC
#endif	// __RPIC_STAGE_PACK_H__
