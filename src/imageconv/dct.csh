//--------------------------------------------------------------------------------------------------
// File		: dct.csh
// Desc		: DCT と量子化のコンピュートシェーダー
//--------------------------------------------------------------------------------------------------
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
