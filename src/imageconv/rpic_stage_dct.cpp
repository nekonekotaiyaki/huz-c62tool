//--------------------------------------------------------------------------------------------------
// File		: rpic_stage_dct.cpp
// Desc		: DCT処理ステージ 
//--------------------------------------------------------------------------------------------------
#include "rpic_stage_dct.h"
#include <dxgi1_6.h>
#include <stdio.h>
#include <string.h>
#include <math.h>


namespace RPIC {

// Dct
// シェーダーコード 
#if defined(COMPILE_SHADER)
const char *DctCode = R"(
// データアクセス 
#define GET_COS(idx)	CosTable[(idx) >> 2][(idx) & 3]
#define GET_QT(idx)		QT[(idx) >> 2][(idx) & 3]

// 定数バッファ 
cbuffer ConstBuff : register(b0) {
	float4 CosTable[16];
	float4 QT[32];
};

// I/Oバッファ 
RWBuffer<float> InBuff : register(u0);	// 入力UAV 
RWBuffer<int>	OutBuff : register(u1);	// 出力UAV 

// スレッド共有メモリ 
groupshared float PlaneBuff[6][8][8];

// エントリー 
// 1D DCT
[numthreads(8,8,6)]
void main(
	uint3 DTid : SV_DispatchThreadID,
	uint3 GTid : SV_GroupThreadID,
	uint3 GId  : SV_GroupID)
{
	// F(u)=Σ(c(u)f(x)cos(((2i+1)uπ)/16)
	uint mcuIndex = GId.x;
	uint blockIndex = GId.y;
	uint u = GTid.x;
	uint v = GTid.y;
	uint z = GTid.z;

	// データバッファ内のオフセットを算出 
	uint sizePerPlane = 64;					// 8x8
	uint sizePerMcu = sizePerPlane * 6;		// y1,y2,y3,y4,u,v
	uint sizePerBlock = sizePerMcu * 16;	// mcu x 16
	uint inputDataTop = (blockIndex * sizePerBlock) + (sizePerMcu * mcuIndex) + (z * sizePerPlane);

	// それぞれの面を取得 
	PlaneBuff[z][v][u] = InBuff[inputDataTop + (v * 8) + u];

	// 同期  
	GroupMemoryBarrierWithGroupSync();

	// row
	// c0=sqrt(1/8)=0.35355339059327376220042218105242
	// c1-7=1/2=0.5
	float cu = (u == 0) ? 0.35355339059327376220042218105242 : 0.5;
	float sum = 0.0;
	for (int x = 0; x < 8; x++) {
		float cosX = GET_COS((u * 8) + x);
		float d = PlaneBuff[z][v][x];
		sum += cu * d * cosX;
	}
	PlaneBuff[z][v][u] = sum * 0.5;	// 1/2

	// 同期  
	GroupMemoryBarrierWithGroupSync();

	// col
	// c0=sqrt(1/8)=0.35355339059327376220042218105242
	// c1-7=1/2=0.5
	float cv = (v == 0) ? 0.35355339059327376220042218105242 : 0.5;
	sum = 0.0f;
	for (int y = 0; y < 8; y++) {
		float cosY = GET_COS((v * 8) + y);
		float d = PlaneBuff[z][y][u];
		sum += cv * d * cosY;
	}
	sum *= 0.5;	// 1/2

	// 量子化 
	uint outputOffset = inputDataTop + ((v * 8) + u);
	uint quantOffsets[6] = {0x00, 0x00, 0x00, 0x00, 0x40, 0x40};

	// 差分がウロウロするとハフマン復号がうまく行かないので丸める処理に修正   
	OutBuff[outputOffset] = (int)round(sum / GET_QT(quantOffsets[z] + (v * 8) + u));
}
)";
#else
#include "dct_cs.tbl"
#endif


//--------------------------------------------------------------------------------------------------
// DctStage
// Desc		: コンストラクタ 
// Param	: ID3D11DeviceContext*
//			: アップロードバッファ  
//			: リードバックバッファ 
//			: コサインテーブル 
//			: 量子化テーブル 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
DctStage::DctStage(
	ID3D11DeviceContext *ctx,
	ID3D11Buffer *upload,
	ID3D11Buffer *readback,
	float *ct,
	float *qt)
	: Compute::Stage(ctx, upload, readback)
{
	mCBuff = nullptr;
	memcpy(mCos, ct, sizeof(float)*64);
	memcpy(mQt, qt, sizeof(float)*128);
}
//--------------------------------------------------------------------------------------------------
// ~DctStage
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
DctStage::~DctStage()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D11Device*
//			: 量子化係数（0-15） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 DctStage::init(ID3D11Device *dev)
{
	// シェーダー生成 
#if defined(COMPILE_SHADER)
	u32 size = strlen(DctCode);
#else
	u32 size = sizeof(DctCode);
#endif
	s32 result = CreateShader(dev, "dct_cs", (const char*)DctCode, size);
	if (result < 0) {
		return (-1);
	}

	HRESULT hr;

	// 定数バッファを生成 
	// float cos[64], qt[128]
	{
		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(float)*192, 16);	// cosTable, quantumTable
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// 初期化データ 
		// 量子化テーブルは係数適用後の値 
		float data[192];
		memcpy(&data[0],  mCos, sizeof(float)*64);
		memcpy(&data[64], mQt, sizeof(float)*128);

		// 生成 
		D3D11_SUBRESOURCE_DATA initData = {};
		initData.pSysMem = data;
		initData.SysMemPitch = 0;
		initData.SysMemSlicePitch = 0;
		hr = dev->CreateBuffer(&desc, &initData, &mCBuff);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateBuffer for constant buffer.: %x\n", hr);
			return (-1);
		}
	}

	// バッファ 
	{
		const u32 numElements = (6*64*16) * 15;	// MCU x16 x15

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(float)*numElements, 16);
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// UAV
		D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
		uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
		uavDesc.Buffer.FirstElement = 0;
		uavDesc.Buffer.NumElements = numElements;

		// 入力バッファ 
		{
			HRESULT hr = dev->CreateBuffer(&desc, nullptr, &mInBuff);
			if (FAILED(hr)) {
				fprintf(stderr, "failed to CreateBuffer for input.: %x\n", hr);
				return (-1);
			}
	
			// FLOAT
			uavDesc.Format = DXGI_FORMAT_R32_FLOAT;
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

			// SINT
			uavDesc.Format = DXGI_FORMAT_R32_SINT;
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
s32 DctStage::shutdown()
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
s32 DctStage::exec(void *param)
{
	s32 result;
	PARAM *p = (PARAM*)param;

	// ブロック 
	McuBlock **blocks = p->blocks;
	u32 num = p->num;

	// 入力データを書き込む 
	const u32 blockElements = (6*64*16);
	std::vector<float> outBuff(blockElements * num);
	for (s32 i = 0; i < num; i++) {
		blocks[i]->getMcuPlanes(outBuff.data() + (i*blockElements));
	}
	result = WriteData(mInBuff, outBuff.data(), sizeof(float)*outBuff.size());
	if (result < 0) {
		return (-1);
	}

	// DCT
	ID3D11UnorderedAccessView *uav[] = {mInUAV, mOutUAV};
	mCtx->CSSetShader(mCS, nullptr, 0);
	mCtx->CSSetConstantBuffers(0, 1, &mCBuff);
	mCtx->CSSetUnorderedAccessViews(0, 2, uav, nullptr);

	// 呼び出し 
	// MCUの数とyuv420のデータ数 
	// DTid.x = MCU番号 (0-15)
	// DTid.y = ブロック番号(0-14) 最大14
	mCtx->Dispatch(16, num, 1);

	// 読み出し 
	result = ReadResult(blocks, num);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// ReadResult
// Desc		: 結果を読み出す 
// Param	: 結果を受け取るポインタ 
//			: サイズ  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 DctStage::ReadResult(McuBlock *blocks[], u32 num)
{
	const u32 blockSize = (6*64)*16 * sizeof(u32);
	u32 size = blockSize * num;
	std::vector<s32> outBuff(size);

	// GPU => CPU 
	s32 result = ReadData(mOutBuff, outBuff.data(), size);
	if (result == 0) {
		s32 *p = outBuff.data();
		for (s32 i = 0; i < (s32)num; i++) {
			blocks[i]->setMcuPlanes(p);
			p += (6*64)*16;
		}
	}
	return (result);
}

}	// RPIC
