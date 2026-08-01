//--------------------------------------------------------------------------------------------------
// File		: rpic_stage_idct.h
// Desc		: IDCT処理ステージ 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_STAGE_IDCT_H__
#define	__RPIC_STAGE_IDCT_H__

#include "common.h"
#include "compute/compute.h"

namespace RPIC {

// IDctステージ 
class IDctStage : public Compute::Stage {
public:
	struct PARAM {
		float *dct_in;
		u32 num;
	};

	IDctStage(ID3D11DeviceContext *ctx, ID3D11Buffer *upload, ID3D11Buffer *readback);
	virtual ~IDctStage();
	s32 init(ID3D11Device *dev) override;
	s32 shutdown() override;
	s32 exec(void *param) override;

private:
	ID3D11Buffer	*mCBuff;		// cosテーブル 
};

}	// PRIC
#endif	// __RPIC_STAGE_IDCT_H__
