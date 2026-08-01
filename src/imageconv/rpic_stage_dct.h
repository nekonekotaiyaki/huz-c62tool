//--------------------------------------------------------------------------------------------------
// File		: rpic_stage_dct.h
// Desc		: DCT処理ステージ 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_STAGE_DCT_H__
#define	__RPIC_STAGE_DCT_H__

#include "common.h"
#include "compute/compute.h"
#include "rpic_mcu.h"

namespace RPIC {

// Dctステージ 
class DctStage : public Compute::Stage {
public:
	struct PARAM {
		McuBlock **blocks;	// ポインタ配列 
		u32 num;
	};

	DctStage(
		ID3D11DeviceContext *ctx,
		ID3D11Buffer *upload,
		ID3D11Buffer *readback,
		float *ct,
		float *qt);
	virtual ~DctStage();
	s32 init(ID3D11Device *dev) override;
	s32 shutdown() override;
	s32 exec(void *param) override;

private:
	s32 ReadResult(McuBlock *blocks[], u32 num);

	ID3D11Buffer	*mCBuff;		// cosテーブル、量子化テーブル  
	float			mCos[64];
	float			mQt[128];
};

}	// PRIC
#endif	// __RPIC_STAGE_DCT_H__
