//--------------------------------------------------------------------------------------------------
// File		: rpic_stage_idct.cpp
// Desc		: IDCT処理ステージ 
//--------------------------------------------------------------------------------------------------
#include "rpic_stage_idct.h"
#include <dxgi1_6.h>
#include <stdio.h>
#include <string.h>
#include <math.h>


// IDct
// シェーダーコード 
#if defined(COMPILE_SHADER)
const char *IDctCode = R"(
// コサインテーブルアクセスマクロ 
#define GET_COS(idx)	CosTable[(idx) >> 2][(idx) & 3]

// 定数バッファ 
cbuffer ConstBuff : register(b0) {
	float4 CosTable[16];
};

// I/Oバッファ 
RWBuffer<float> InBuff : register(u0);	// 入力UAV
RWBuffer<float>	OutBuff : register(u1);	// 出力UAV

// スレッド共有メモリ 
groupshared float PlaneBuff[6][8][8];

// エントリ 
// 1D IDCT
[numthreads(8,8,6)]
void main(
	uint3 DTid : SV_DispatchThreadID,
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	// f(x)=(1/2)C(0)*F(0)+Σ(c(u)F(u)cos(((2i+1)uπ)/16)
	uint mcuIndex = GId.x;		// 0-15 横方向のMCUの位置 
	uint blockIndex = GId.y;	// 0-14 縦方向のブロックの位置（MCUx16で1ブロック）
    uint x = GTid.x;			// データのx方向 
    uint y = GTid.y;			// データのy方向
	uint z = GTid.z;			// yuv420のy1,y2,y3,y4,u,vをを指す0-5が入っている 

	// データバッファ内のオフセットを算出 
	// mcu毎。float[64]*6でmcu。そこから、zぶんオフセット 
	uint sizePerPlane = 64;
	uint sizePerMcu = (sizePerPlane * 6);
	uint sizePerBlock = (sizePerMcu * 16);
	uint inputDataTop = (blockIndex * sizePerBlock) + (sizePerMcu * mcuIndex) + (z * sizePerPlane);

	// それぞれの面を取得 
	PlaneBuff[z][y][x] = InBuff[inputDataTop + (y * 8) + x];

	// 同期 
	GroupMemoryBarrierWithGroupSync();

	// row 
	// c0=sqrt(1/8)=0.35355339059327376220042218105242
	// c1-7=1/2=0.5
	float sum = 0.0;
	for (int u = 0; u < 8; u++) {
		float cu = (u == 0) ? 0.353553390593273 : 0.5;
		float cosX = GET_COS((x * 8) + u);
		float d = PlaneBuff[z][y][u];
		sum += cu * d * cosX;
	}

	PlaneBuff[z][y][x] = sum * 2.0;	// スケールする。この値がちょうどいい 

	// 同期 
	GroupMemoryBarrierWithGroupSync();

	// col
	// c0=sqrt(1/8)=0.35355339059327376220042218105242
	// c1-7=1/2=0.5
	sum = 0.0;
	for (int v = 0; v < 8; v++) {
		float cv = (v == 0) ? 0.353553390593273 : 0.5;
		float cosY = GET_COS((y * 8) + v);
		float d = PlaneBuff[z][v][x];
		sum += cv * d * cosY;
	}

	// 書き出し 
	OutBuff[inputDataTop + ((y * 8) + x)] = sum * 2.0;	// スケールする。この値がちょうどいい 
}
)";
#else
#include "idct_cs.tbl"
#endif

namespace RPIC {

//--------------------------------------------------------------------------------------------------
// IDctStage
// Desc		: コンストラクタ 
// Param	: ID3D11DeviceContext*
//			: アップロードバッファ  
//			: リードバックバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
IDctStage::IDctStage(ID3D11DeviceContext *ctx, ID3D11Buffer *upload, ID3D11Buffer *readback)
	: Compute::Stage(ctx, upload, readback)
{
	mCBuff = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~IDctStage
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
IDctStage::~IDctStage()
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
s32 IDctStage::init(ID3D11Device *dev)
{
	// シェーダー生成 
#if defined(COMPILE_SHADER)
	u32 size = strlen(IDctCode);
#else
	u32 size = sizeof(IDctCode);
#endif
	s32 result = CreateShader(dev, "idct_cs", (const char*)IDctCode, size);
	if (result < 0) {
		return (-1);
	}

	// 定数バッファを生成 
	// float cosTable[64]
	{
		// コサインテーブル 
		// IDCT用（xy共有） 
		const float PI = 3.1415926535897932384626433832795f;
		float data[64];
		for (s32 i = 0; i < 8; i++) {
			for (s32 u = 0; u < 8; u++) {
				data[(i * 8) + u] = cosf((((2*i+1)*u*PI)/16.0f));
			}
		}

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(float)*64, 16);	// cosTable 
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		D3D11_SUBRESOURCE_DATA initData = {};
		initData.pSysMem = data;
		initData.SysMemPitch = 0;
		initData.SysMemSlicePitch = 0;

		// 生成 
		HRESULT hr = dev->CreateBuffer(&desc, &initData, &mCBuff);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateBuffer for constant buffer.: %x\n", hr);
			return (-1);
		}
	}

	// バッファ 
	{
		const u32 numElements = (6*64)*16*15;	// MCU x16 x15

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(float)*numElements, 16);
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// FLOAT
		D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
		uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
		uavDesc.Format = DXGI_FORMAT_R32_FLOAT;
		uavDesc.Buffer.FirstElement = 0;
		uavDesc.Buffer.NumElements = numElements;

		// 入力バッファ 
		{
			HRESULT hr = dev->CreateBuffer(&desc, nullptr, &mInBuff);
			if (FAILED(hr)) {
				fprintf(stderr, "failed to CreateBuffer for input.: %x\n", hr);
				return (-1);
			}
	
			hr = dev->CreateUnorderedAccessView(mInBuff, &uavDesc, &mInUAV);
			if (FAILED(hr)) {
				fprintf(stderr, "failed to create UAV for input.: %x\n", hr);
				return (-1);
			}
		}

		// 出力バッファ 
		{
			HRESULT hr = dev->CreateBuffer(&desc, nullptr, &mOutBuff);
			if (FAILED(hr)) {
				fprintf(stderr, "failed to create buffer for output.: %x\n", hr);
				return (-1);
			}

			hr = dev->CreateUnorderedAccessView(mOutBuff, &uavDesc, &mOutUAV);
			if (FAILED(hr)) {
				fprintf(stderr, "failed to create UAV for output.: %x\n", hr);
				return (-1);
			}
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
s32 IDctStage::shutdown()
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
s32 IDctStage::exec(void *param)
{
	// ブロック数 
	u32 num = ((PARAM*)param)->num;

	// 入力データを書き込む 
	s32 result;
	result = WriteData(mInBuff, ((PARAM*)param)->dct_in, sizeof(float)*(6*64)*16*num);
	if (result < 0) {
		return (-1);
	}

	// IDCT
	ID3D11UnorderedAccessView *uav[] = {mInUAV, mOutUAV};
	mCtx->CSSetShader(mCS, nullptr, 0);
	mCtx->CSSetConstantBuffers(0, 1, &mCBuff);
	mCtx->CSSetUnorderedAccessViews(0, 2, uav, nullptr);

	// 呼び出し 
	// MCUの数とyuv420のデータ数 
	// MCU番号 (0-15)
	// ブロック番号(0-14) 最大14
	// ブロック種類 (0-5 : Y1,Y2,Y3,Y4,U,V)
	mCtx->Dispatch(16, num, 1);
	return (0);
}

}	// RPIC
