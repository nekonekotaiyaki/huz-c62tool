//--------------------------------------------------------------------------------------------------
// File		: idct.csh
// Desc		: IDCT のコンピュートシェーダー
//--------------------------------------------------------------------------------------------------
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
