//--------------------------------------------------------------------------------------------------
// File		: pack.csh
// Desc		: YUV を1つの値に詰めるコンピュートシェーダー
//--------------------------------------------------------------------------------------------------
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
