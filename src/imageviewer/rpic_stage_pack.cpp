//--------------------------------------------------------------------------------------------------
// File		: rpic_stage_pack.cpp
// Desc		: パック処理ステージ 
//--------------------------------------------------------------------------------------------------
#include "rpic_stage_pack.h"
#include <stdio.h>

// Pack
// シェーダーコード 
#if defined(COMPILE_SHADER)
const char *PackCode = R"(
// 補正値テーブルアクセスマクロ 
#define GET_CORR_Y(idx)		((CorrTable[(idx) >> 2][(idx) & 3] & 0xff0000) >> 16)
#define GET_CORR_U(idx)		((CorrTable[(idx) >> 2][(idx) & 3] & 0x00ff00) >> 8)
#define GET_CORR_V(idx)		((CorrTable[(idx) >> 2][(idx) & 3] & 0x0000ff))

// 定数バッファ 
cbuffer ConstBuff {
	int4 CorrTable[64];	// 本当は15。1つ余り 
};

// I/Oバッファ 
RWBuffer<float>	InBuff : register(u0);	// 入力UAV
RWBuffer<uint>	OutBuff : register(u1);	// 出力UAV

[numthreads(1,1,1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
	uint mcuIndex = DTid.x;		// 0-15 横方向のMCUの位置 
	uint blockIndex = DTid.y;	// 0-14 縦方向のブロックの位置（MCUx16で1ブロック）

	// 入力バッファ内の先頭アドレス 
	// mcu毎。uint[64]*6でmcu 
	// 8x8 x6
	uint sizePerMcu = (64 * 6);
	uint sizePerMcuBlock = (sizePerMcu * 16);
	uint inputDataTop = (blockIndex * sizePerMcuBlock) + (sizePerMcu * mcuIndex);

	// 補正値 
	uint corr_idx = (blockIndex * 16) + mcuIndex;
	int corr_y = GET_CORR_Y(corr_idx);
	int corr_u = GET_CORR_U(corr_idx);
	int corr_v = GET_CORR_V(corr_idx);

	// 出力バッファの先頭アドレス  
	// 256x240
	uint sizePerCharBlock = (256 * 16);	// 256x16ラスター 
	uint outputDataTop = (blockIndex * sizePerCharBlock) + (mcuIndex * 16);

	// パッキングしてみるテスツ 
	// plane: 0=左上、1=左下、2=右上、3=右下 
	// Y1=0、Y2=1、Y3=2、Y4=3
	// UVは1/4(4x4)を1要素としてYと同様に0-3の面に割り振る 
	uint in_U = (4 * 64);
	uint in_V = (5 * 64);
	for (int plane = 0; plane < 4; plane++) {
		uint in_Y = (plane * 64);
		for (int y = 0; y < 8; y++) {
			uint out_y = ((plane & 1) * 8) + y;
			for (int x = 0; x < 8; x++) {

				// Yデータ 
				float Y = InBuff[inputDataTop + in_Y + ((y * 8) + x)];
				
				// UVデータ 
				// 8x8を4つに分けた4x4。上下左右4つで共有 
				uint uv_y = ((plane  & 1) * 4) + (y / 2);
				uint uv_x = ((plane >> 1) * 4) + (x / 2);
				float U = InBuff[inputDataTop + in_U + (uv_y * 8) + uv_x];
				float V = InBuff[inputDataTop + in_V + (uv_y * 8) + uv_x];

				// データ作成 
				uint data = (clamp((int)floor(Y + 0.5) + corr_y, 0, 255) << 16)
						  | (clamp((int)floor(U + 0.5) + corr_u, 0, 255) <<  8)
						  | (clamp((int)floor(V + 0.5) + corr_v, 0, 255) <<  0);

				// 8x8 x4
				uint out_x = ((plane >> 1) * 8) + x;
				OutBuff[outputDataTop + ((out_y * 256) + out_x)] = data;
			}
		}
	}
}
)";
#else
#include "pack_cs.tbl"
#endif

namespace RPIC {

//--------------------------------------------------------------------------------------------------
// PackStage
// Desc		: コンストラクタ 
// Param	: ID3D11DeviceContext*
//			: アップロードバッファ  
//			: リードバックバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PackStage::PackStage(ID3D11DeviceContext *ctx, ID3D11Buffer *upload, ID3D11Buffer *readback)
	: Compute::Stage(ctx, upload, readback)
{
	mCBuff = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~PackStage
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PackStage::~PackStage()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D11Device* 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 PackStage::init(ID3D11Device *dev)
{
	// シェーダー生成 
#if defined(COMPILE_SHADER)
	u32 size = strlen(PackCode);
#else
	u32 size = sizeof(PackCode);
#endif
	s32 result = CreateShader(dev, "pack_cs", (const char*)PackCode, size);
	if (result < 0) {
		return (-1);
	}

	// 定数バッファを生成 
	// 補正値テーブル s32 corrTable[16 * kr_block_num]
	{
		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(s32)*16*16, 16);	// corrTable 
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// 生成 
		HRESULT hr = dev->CreateBuffer(&desc, nullptr, &mCBuff);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateBuffer for constant buffer.: %x\n", hr);
			return (-1);
		}
	}

	// 出力バッファ 
	{
		const u32 numElements = (4*64)*16*15;	// 256x240

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(u32)*numElements, 16);
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// 生成 
		HRESULT hr = dev->CreateBuffer(&desc, nullptr, &mOutBuff);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateBuffer for output buffer.: %x\n", hr);
			return (-1);
		}

		// UINT32
		D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
		uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
		uavDesc.Format = DXGI_FORMAT_R32_UINT;
		uavDesc.Buffer.FirstElement = 0;
		uavDesc.Buffer.NumElements = numElements;
		hr = dev->CreateUnorderedAccessView(mOutBuff, &uavDesc, &mOutUAV);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateUnorderedAccessView.: %x\n", hr);
			return (-1);
		}

		D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		srvDesc.Format = DXGI_FORMAT_R32_UINT;
		srvDesc.Buffer.FirstElement = 0;
		srvDesc.Buffer.NumElements = numElements;
		hr = dev->CreateShaderResourceView(mOutBuff, &srvDesc, &mOutSRV);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateShaderResourceView.: %x\n", hr);
			return (-1);
		}
	}

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 PackStage::shutdown()
{
	if (mCBuff) {
		mCBuff->Release();
		mCBuff = nullptr;
	}
	Release();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: 実行 
// Param	: パラメータ 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 PackStage::exec(void *param)
{
	s32 result;

	// パッキング処理 
	ID3D11UnorderedAccessView *inUAV = ((PARAM*)param)->inUAV;
	u32 num = ((PARAM*)param)->num;

	// 入力データを書き込む 
	result = WriteData(mCBuff, ((PARAM*)param)->corr_yuv, sizeof(s32)*16*num);
	if (result < 0) {
		return (-1);
	}

	// パッキング 
	ID3D11UnorderedAccessView *uav[] = { inUAV, mOutUAV };
	ID3D11ShaderResourceView *nullSrv[] = { nullptr };
	mCtx->PSSetShaderResources(0, 1, nullSrv);
	mCtx->CSSetShader(mCS, nullptr, 0);
	mCtx->CSSetConstantBuffers(0, 1, &mCBuff);
	mCtx->CSSetUnorderedAccessViews(0, 2, uav, nullptr);

	// 呼び出し 
	// MCU番号 (0-31)
	// ブロック番号(0-14) 最大14
	mCtx->Dispatch(16, num, 1);

	// GPU描画を行わない 
	if (((PARAM*)param)->renderWithGpu == false) {

		// pack後のデータをCPUにリードバックする 
		u32 *idct_out = ((PARAM*)param)->idct_out;
		if (idct_out) {
			result = ReadData(mOutBuff, idct_out, sizeof(u32)*(4*64)*16*num);
			return (result);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// writeImageToUAV
// Desc		: UAVバッファにイメージを書き込む（RLEはCPUでデコードするため） 
// Param	: イメージバッファ（デコードしたRLEイメージ） 
//			: イメージサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 PackStage::writeImageToUAV(u8 *imageBuffer, u32 size)
{
	// 単なるイメージデータをアウトバッファに書き出す  
	s32 result = WriteData(mOutBuff, imageBuffer, size);
	return (result);
}

}	// RPIC
