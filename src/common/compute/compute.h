//--------------------------------------------------------------------------------------------------
// File		: compute.h
// Desc		: コンピュートシェーダー基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__COMPUTE_H__
#define	__COMPUTE_H__

#include "common.h"
#include <d3d11.h>
#include <vector>

// バイナリ吐くための定義 
//#define	COMPILE_SHADER
//#define	COMPILE_SHADER_AND_GO	// シェーダーコンパイル後そのまま実行 

class Compute {
public:

	// ステージ基底クラス 
	class Stage {
	public:
		Stage(ID3D11DeviceContext *ctx, ID3D11Buffer *upload, ID3D11Buffer *readback);
		virtual ~Stage();
		virtual s32 init(ID3D11Device *dev) = 0;
		virtual s32 shutdown() = 0;
		virtual s32 exec(void *param) = 0;
		inline ID3D11Buffer *outBuff() {
			return (mOutBuff);
		}
		inline ID3D11UnorderedAccessView *outUAV() {
			return (mOutUAV);
		}
		inline  ID3D11ShaderResourceView *outSRV() {
			return (mOutSRV);
		}
	
	protected:
		void Release();
		s32 WriteData(ID3D11Buffer *target, void *src, u32 size);
		s32 ReadData(ID3D11Buffer *target, void *dest, u32 size);

		s32 CreateShader(
			ID3D11Device *dev,
			const char *name,
			const char *shaderCode,
			u32 size);

		ID3D11DeviceContext			*mCtx;
		ID3D11Buffer				*mUploadBuff;
		ID3D11Buffer				*mReadbackBuff;

		ID3D11ComputeShader			*mCS;
		ID3D11Buffer				*mInBuff;		// 入力バッファ 
		ID3D11Buffer				*mOutBuff;		// 出力バッファ 
		ID3D11UnorderedAccessView	*mInUAV;		// 入力UAV
		ID3D11UnorderedAccessView	*mOutUAV;		// 出力UAV
		ID3D11ShaderResourceView	*mOutSRV;		// ピクセルシェーダ用 
	};

	Compute();
	virtual ~Compute();
	virtual s32 init();
	virtual s32 shutdown();

	inline ID3D11Device *device() {
		return (mDev);
	}
	inline ID3D11DeviceContext *context() {
		return (mCtx);
	}

	inline bool isInitialized() {
		return (mInitialized);
	}

protected:
	D3D_FEATURE_LEVEL			mFeatureLevel;
	ID3D11Device				*mDev;
	ID3D11DeviceContext			*mCtx;
	ID3D11Buffer				*mUploadBuff;	// 書き込みバッファ 
	ID3D11Buffer				*mReadbackBuff;	// 読み取りバッファ 
	std::vector<Stage*>			mStages;

	// 初期化フラグ 
	bool	mInitialized;
};

#endif	// __COMPUTE_H__
