//--------------------------------------------------------------------------------------------------
// File		: apicviewer.cpp
// Desc		: APICビューワー 
//--------------------------------------------------------------------------------------------------
#include "apicviewer.h"
#include "aurdec.h"
#include <stdio.h>
#include <string.h>
#include <SDL_syswm.h>

// カラーモード 
#define	APIC_CMODE_I6C3		(0)
#define	APIC_CMODE_I5C4		(1)
#define	APIC_CMODE_I4C5		(2)
#define	APIC_CMODE_I3C6		(3)
#define	APIC_CMODE_INDEX	(4)

// 頂点構造体 
struct VERTEX {
	float	pos[3];
	float	nor[3];
	float	uv[2];
};

// vs用定数バッファ 
struct VSCB {
	float	ObjectMtx[4 * 4];
	float	VpMtx[4 * 4];
	float	NormalMtx[4 * 4];
	float	LightDirCoef[4];
};

// ps用定数バッファ 
struct PSCB {
	u32 I_mask;
	u32 C_mask;
	u32 I_bits;
	u32 C_bits;
	u32 Clut[512 / 2];
};

// ps用定数バッファ（見せ方） 
struct VIEWCB {
	u32 IsKeyVisible;
	u32 Padding[3];
};

static const char *VsCode = R"(
// 定数バッファ 
cbuffer ConstBuff : register(b0) {
	float4x4	ObjectMtx;
	float4x4	VpMtx;
	float4x4	NormalMtx;
	float4		LightDirCoef;
};

struct VS_INPUT {
	float3	Position : POSITION0;
	float3	Normal : NORMAL0;
	float2	TexUV : TEXCOORD0;
};
struct VS_OUTPUT {
	float4	Position : SV_POSITION;
	float4	TexUV : TEXCOORD0;
	float4 I : COLOR0;
};

// エントリ 
VS_OUTPUT main(VS_INPUT Input)
{
	VS_OUTPUT Output = (VS_OUTPUT)0;

	// 座標変換 
	float4x4 wvpMtx = ObjectMtx * VpMtx;
	float4 Pos = mul(float4(Input.Position, 1.0), wvpMtx);

	// 法線をビュー変換 
	float3 Nor = mul(Input.Normal, (float3x3)NormalMtx);
	//float3 Nor = mul((float3x3)NormalMtx, Input.Normal);
	Nor = normalize(Nor);
	
	// ライト 
	// サンプルの都合で両面表示する。元来は２枚のポリゴンでやるべきだろうが
	// 面倒でZバッファを用意していないので手抜きさせてもらいました 
	float3 LightDir = LightDirCoef.xyz;
	float LightDiffuse = LightDirCoef.w;
	float d = dot(Nor, -LightDir);
	if (d < 0.0) {
		d = -d;
	}
	float Coef = clamp(d, 0.0, 1.0) * LightDiffuse;
	Coef = clamp(Coef, 0.0, 1.0);

	// 出力 
	Output.Position = Pos;
	Output.TexUV = float4(Input.TexUV.xy, 0.0, 0.0);
	Output.I = float4(Coef, 0.0, 0.0, 0.0);
	return (Output);
}
)";

static const char *PsCode = R"(
// 定数バッファ 
cbuffer ConstBuff : register(b0) {
	uint	I_mask;
	uint	C_mask;
	uint	I_bits;
	uint	C_bits;
	uint4	Clut[512 / 8];
};
cbuffer ViewBuff : register(b1) {
	uint	IsKeyVisible;
};

struct PS_INPUT {
	float4	Position : SV_POSITION;
	float4	TexUV : TEXCOORD0;
	float4 I : COLOR0;
};

// テクスチャバッファ 
Texture2D<uint> gTBuff : register(t0);

// エントリ 
float4 main(PS_INPUT Input) : SV_Target
{
	// テクスチャデータ取得  
	int2 uv = int2(Input.TexUV.xy);
	int tbuff = gTBuff.Load(int3(uv, 0));

	// 抜け色。テクセルが0なら、HuC6273は描かない。
	// 抜け色だと分かるように、はじめは、元の絵の色（パレットの0番）で見せる 
	bool isKey = (tbuff == 0);
	if (isKey && (IsKeyVisible == 0)) {
		discard;
	}
	
	// ライトを反映  
	uint I = 0;
	uint C = tbuff & C_mask;
	uint IC = 0;
	if (I_bits > 0) {
		float lumi = clamp(Input.I.r, 0.0, 1.0);
		float I_max = (float)((1 << I_bits) - 1);
		I = (uint)(clamp(lumi * I_max, 0, I_max));
	}

	// 色 
	//I = 7;
	IC = (I << C_bits) | C;

	// 抜け色には、光を当てない 
	if (isKey) {
		IC = 0;
	}

	// I-Cカラーモードは、下位4bitが全部0だと、HuC6261で透明になる。
	// 抜け色と違って、絵を作るときの間違いなので、いつも穴のまま見せる 
	else if ((I_bits > 0) && ((IC & 15) == 0)) {
		discard;
	}

	// YUV844
	uint regIdx = IC >> 3; // ÷8
	uint compIdx = (IC >> 1) & 3;
	uint4 vec = Clut[regIdx];
	uint data = vec[compIdx];
	uint shift = (IC & 1) * 16;
	uint yuv = (data >> shift) & 0xffff;
	float Y = (float)((yuv >> 8) & 0xff);
	float U = (float)((yuv >> 4) & 0x0f) * 16.0;	// << 4
	float V = (float)((yuv >> 0) & 0x0f) * 16.0;	// << 4

	// YUV -> RGB
	float R = Y + 1.4075 * (V - 128.0);
	float G = Y - 0.3455 * (U - 128.0) - (0.7169 * (V - 128.0));
	float B = Y + 1.7790 * (U - 128.0);

	// 正規化＋クランプ 
	R = saturate(R / 255.0);
	G = saturate(G / 255.0);
	B = saturate(B / 255.0);

	// RGBA
	return float4(R, G, B, 1.0);
}
)";


//--------------------------------------------------------------------------------------------------
// ApicViewer
// Desc		: コンストラクタ 
// Param	: アプリ名 
//			: バージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ApicViewer::ApicViewer(u8 *img, u8 *clut, const char *appName, const char *version)
	: D3DViewer(new AuroraDecoder(), appName, version)
{
	// ファイル情報 
	// 破棄はしない 
	mFileData = img;
	mClut = clut;

	// 定数バッファ 
	mCB_VS = nullptr;
	mCB_PS = nullptr;
	mCB_View = nullptr;
	mIsKeyVisible = true;

	// テクスチャ 
	mTex = nullptr;
	mTexSRV = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~ApicViewer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ApicViewer::~ApicViewer()
{
	if (mCB_VS) {
		mCB_VS->Release();
	}
	if (mCB_PS) {
		mCB_PS->Release();
	}
	if (mCB_View) {
		mCB_View->Release();
	}
	if (mTexSRV) {
		mTexSRV->Release();
	}
	if (mTex) {
		mTex->Release();
	}
}
//--------------------------------------------------------------------------------------------------
// show
// Desc		: 表示 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::show()
{
	s32 result;

	// イメージを展開 
	result = mDecoder->exec(mFileData, mClut);
	if (result < 0) {
		return (-1);
	}

	// 初期化 
	result = SDL_Init(SDL_INIT_VIDEO);
	if (result < 0) {
		fprintf(stderr, "%s\n", SDL_GetError());
		return (-1);
	}

	// ウィンドウ作成 
	SDL_Window *window = CreateViewerWindow();
	if (!window) {
		SDL_Quit();
		fprintf(stderr, "%s\n", SDL_GetError());
		return (-1);
	}

	// 描画を初期化 
	result = SetupRender(window);
	if (result < 0) {
		return (-1);
	}

	// 行列作成 
	float fovy = DirectX::XMConvertToRadians(60.0f);
	float aspect = 256.0f / 240.0f;
	float nearZ = 1.0f;
	float farZ = 1000.0f;
	DirectX::XMVECTOR eye = DirectX::XMVectorSet(0.0f, 0.0f, -1.5f, 1.0f);
	DirectX::XMVECTOR at = DirectX::XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
	DirectX::XMVECTOR up = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 1.0f);
	DirectX::XMMATRIX world = DirectX::XMMatrixIdentity();;
	DirectX::XMMATRIX proj = DirectX::XMMatrixPerspectiveFovRH(fovy, aspect, nearZ, farZ);
	DirectX::XMMATRIX view = DirectX::XMMatrixLookAtRH(eye, at, up);

	// 待ち 
	// 1枚あたりのバッファを64KBにしてみた 
	bool running = true;
	SDL_Event ev;
	u32 startTime = SDL_GetTicks();
	float angle = 0.0f;
	SetKeyVisible(window, true);
	while (running) {
		if (SDL_PollEvent(&ev)) {
			if (ev.type == SDL_QUIT) {
				running = false;
			}
			else if ((ev.type == SDL_KEYDOWN) && (ev.key.repeat == 0) && (ev.key.keysym.sym == SDLK_k)) {
				SetKeyVisible(window, !mIsKeyVisible);
			}
		}

		// 1/60
		u32 now = SDL_GetTicks();
		if ((now - startTime) >= 17) {
			angle += DirectX::XMConvertToRadians(0.5f);
			world = DirectX::XMMatrixRotationY(angle);
			RenderFrame(&world, &view, &proj);
			startTime = now;
		}
	}

	// 終了 
	SDL_DestroyWindow(window);
	SDL_Quit();
	return (0);	
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// SetupPipeline
// Desc		: パイプラインの初期化 
// Param	: 頂点シェーダーコード 
//			: 頂点シェーダーサイズ 
//			: ピクセルシェーダーコード 
//			: ピクセルシェーダーサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::SetupPipeline(const char *vsCode, u32 vsLen, const char *psCode, u32 psLen)
{
	HRESULT hr;
	AuroraDecoder *dec = (AuroraDecoder*)mDecoder;
	ID3D11Device *dev = dec->device();
	s32 result;

	// 頂点バッファ 
	result = InitVertexBuffer(dev);
	if (result < 0) {
		return (-1);
	}

	// シェーダーコンパイル 
	result = InitShader(dev, vsCode, vsLen, psCode, psLen);
	if (result < 0) {
		return (-1);
	}

	// 定数バッファ生成 
	result = InitConstantBuffer(dev);
	if (result < 0) {
		return (-1);
	}

	// テクスチャSRV生成 
	result = InitTexture(dev);
	if (result < 0) {
		return (-1);
	}

	// ラスタライザステート 
	D3D11_RASTERIZER_DESC rsDesc = {};
	rsDesc.FillMode = D3D11_FILL_SOLID;
	rsDesc.CullMode = D3D11_CULL_NONE; // カリングOFF
	rsDesc.FrontCounterClockwise = FALSE;
	rsDesc.DepthClipEnable = TRUE;
	hr = dev->CreateRasterizerState(&rsDesc, &mRS);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to create rasterizer state.:%x\n", hr);
		return (-1);
	}

	// 設定する 
	{
		ID3D11DeviceContext *ctx = dec->context();

		// 深度バッファ 
		ctx->OMSetDepthStencilState(nullptr, 0);

		// ラスタライザーステート 
		ctx->RSSetState(mRS);
		ctx->RSSetViewports(1, &mViewport);

		// インプットレイアウト 
		ctx->IASetInputLayout(mInputLayout);

		// 頂点バッファ 
		u32 strides = sizeof(VERTEX);
		u32 offsets = 0;
		ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
		ctx->IASetVertexBuffers(0, 1, &mVB, &strides, &offsets);

		// 頂点シェーダー 
		ctx->VSSetShader(mVS, nullptr, 0);
		ctx->VSSetConstantBuffers(0, 1, &mCB_VS);

		// ピクセルシェーダー 
		ctx->PSSetShader(mPS, nullptr, 0);
		ctx->PSSetConstantBuffers(0, 1, &mCB_PS);
		ctx->PSSetShaderResources(0, 1, &mTexSRV);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// InitVertexBuffer
// Desc		: 頂点バッファを初期化する 
// Param	: ID3D11Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::InitVertexBuffer(ID3D11Device *dev)
{
	float w = (float)mDecoder->width();
	float h = (float)mDecoder->height();

	VERTEX vertices[4] = {
		{{-0.5f, 0.5f, 0.0f}, {0, 0, 1.0f}, {0, 0}},	// 左上 
		{{ 0.5f, 0.5f, 0.0f}, {0, 0, 1.0f}, {w, 0}},	// 右上 
		{{-0.5f,-0.5f, 0.0f}, {0, 0, 1.0f}, {0, h}},	// 左下 
		{{ 0.5f,-0.5f, 0.0f}, {0, 0, 1.0f}, {w, h}},	// 右下 
	};

	D3D11_BUFFER_DESC bd;
	bd.ByteWidth = sizeof(VERTEX) * 4;
	bd.Usage = D3D11_USAGE_DEFAULT;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = 0;
	bd.MiscFlags = 0;
	bd.StructureByteStride = 0;

	D3D11_SUBRESOURCE_DATA initialData;
	initialData.pSysMem = vertices;
	initialData.SysMemPitch = 0;
	initialData.SysMemSlicePitch = 0;

	// 作成 
	HRESULT hr = dev->CreateBuffer(&bd, &initialData, &mVB);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to CreateBuffer.\n");
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// InitShader
// Desc		: シェーダーを初期化する 
// Param	: ID3D11Device*
//			: 頂点シェーダーコード 
//			: 頂点シェーダーコードサイズ 
//			: ピクセルシェーダーコード 
//			: ピクセルシェーダーサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::InitShader(
	ID3D11Device *dev, const char *vsCode, u32 vsLen, const char *psCode, u32 psLen)
{
	s32 result;
	HRESULT hr;
	ID3DBlob *vs = nullptr;
	ID3DBlob *ps = nullptr;

	// 頂点シェーダー 
	{
		// コンパイル 
		result = CompileShader(&vs, "vs_5_0", vsCode, vsLen);
		if (result < 0) {
			return (-1);
		}

		// オブジェクト生成 
		hr = dev->CreateVertexShader(
			vs->GetBufferPointer(),
			vs->GetBufferSize(),
			nullptr,
			&mVS);

		// 失敗 
		if (FAILED(hr)) {
			fprintf(stderr, "failed to vertex buffer.\n");
			vs->Release();
			return (-1);
		}
	}

	// ピクセルシェーダー 
	{
		// コンパイル 
		result = CompileShader(&ps, "ps_5_0", psCode, psLen);
		if (result < 0) {
			return (-1);
		}

		// オブジェクト生成 
		hr = dev->CreatePixelShader(
			ps->GetBufferPointer(),
			ps->GetBufferSize(),
			nullptr,
			&mPS);

		// 失敗 
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CraetePixelBuffer.\n");
			ps->Release();
			return (-1);
		}
	}

	// 頂点要素定義  
	D3D11_INPUT_ELEMENT_DESC element[3] = {
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};

	// レイアウト生成 
	hr = dev->CreateInputLayout(
		element,
		3,
		vs->GetBufferPointer(),
		vs->GetBufferSize(),
		&mInputLayout);

	// 破棄 
	vs->Release();
	ps->Release();

	// 失敗 
	if (FAILED(hr)) {
		fprintf(stderr, "failed to CreateInputLayout.\n");
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// InitConstantBuffer
// Desc		: 定数バッファを初期化する 
// Param	: ID3D11Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::InitConstantBuffer(ID3D11Device *dev)
{
	s32 result;
	HRESULT hr;

	// 頂点シェーダー用 
	{
		// バッファ作成 
		D3D11_BUFFER_DESC bd;
		bd.ByteWidth = ALIGN(sizeof(VSCB), 16);
		bd.Usage = D3D11_USAGE_DYNAMIC;
		bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		bd.MiscFlags = 0;
		bd.StructureByteStride = 0;

		// 作成 
		hr = dev->CreateBuffer(&bd, nullptr, &mCB_VS);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to create constant buffer for VS.\n");
			return (-1);
		}
	}

	// ピクセルシェーダー用（見せ方） 
	{
		D3D11_BUFFER_DESC bd;
		bd.ByteWidth = ALIGN(sizeof(VIEWCB), 16);
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bd.CPUAccessFlags = 0;
		bd.MiscFlags = 0;
		bd.StructureByteStride = 0;

		// 作成 
		hr = dev->CreateBuffer(&bd, nullptr, &mCB_View);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to create constant buffer for view.\n");
			return (-1);
		}
	}

	// ピクセルシェーダー用 
	{
		PSCB pscb = {0};
		AuroraDecoder *dec = (AuroraDecoder*)mDecoder;
		u8 colorMode = dec->colorMode();
		u16 *clut = dec->clut();

		// パレットをコピー 
		u32 size = sizeof(u16) * 512;
		memcpy(pscb.Clut, clut, size);

		// ビット数を設定 
		static const u32 IC_bits[][2] = {
			{6, 3}, {5, 4}, {4, 5}, {3, 6}, {0, 9},
		};
		pscb.I_bits = IC_bits[colorMode][0];
		pscb.C_bits = IC_bits[colorMode][1];
		if (colorMode != APIC_CMODE_INDEX) {
			pscb.I_mask = ((1 << pscb.I_bits) - 1) << pscb.C_bits;
			pscb.C_mask = ((1 << pscb.C_bits) - 1) << 0;
		}
		else {
			pscb.I_mask = 0;
			pscb.C_mask = 0x1ff;
		}

		// バッファ作成 
		{
			D3D11_BUFFER_DESC bd;
			bd.ByteWidth = ALIGN(sizeof(PSCB), 16);
			bd.Usage = D3D11_USAGE_DEFAULT;
			bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			bd.CPUAccessFlags = 0;
			bd.MiscFlags = 0;
			bd.StructureByteStride = 0;

			D3D11_SUBRESOURCE_DATA initialData;
			initialData.pSysMem = &pscb;
			initialData.SysMemPitch = 0;
			initialData.SysMemSlicePitch = 0;

			// 作成 
			hr = dev->CreateBuffer(&bd, &initialData, &mCB_PS);
			if (FAILED(hr)) {
				fprintf(stderr, "failed to create constant buffer for PS.\n");
				return (-1);
			}
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// InitTexture
// Desc		: テクスチャを初期化する 
// Param	: ID3D11Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::InitTexture(ID3D11Device *dev)
{
	HRESULT hr;
	D3D11_TEXTURE2D_DESC desc = {0};
	desc.Width = mDecoder->width();
	desc.Height = mDecoder->height();
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R16_UINT;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;

	// 初期データ 
	u16 *p = (u16*)mDecoder->data();
	D3D11_SUBRESOURCE_DATA initialData = {0};
	initialData.pSysMem = mDecoder->data();
	initialData.SysMemPitch = mDecoder->pitch();
	initialData.SysMemSlicePitch = 0;

	// 作成 
	hr = dev->CreateTexture2D(&desc, &initialData, &mTex);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to CreateTextire2D.\n");
		return (-1);
	}

	// SRV生成 
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
	memset(&srvDesc, 0, sizeof(D3D11_SHADER_RESOURCE_VIEW_DESC));
	srvDesc.Format = desc.Format;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MostDetailedMip = 0;
	srvDesc.Texture2D.MipLevels = 1;
	hr = dev->CreateShaderResourceView(mTex, &srvDesc, &mTexSRV);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to CreateShaderResourceView.\n");
		return (-1);
	}


	return (0);
}
//--------------------------------------------------------------------------------------------------
// SetupRender
// Desc		: 描画を初期化する 
// Param	: SLD_Window* 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ApicViewer::SetupRender(SDL_Window *window)
{
	// HWNDを取得 
	SDL_SysWMinfo wmInfo;
	SDL_VERSION(&wmInfo.version);
	SDL_GetWindowWMInfo(window, &wmInfo);

	// DirectX11の初期化 
	HWND hWnd = wmInfo.info.win.window;
	ID3D11Device *dev = ((AuroraDecoder*)mDecoder)->device();
	return (InitD3D(hWnd, dev, VsCode, strlen(VsCode), PsCode, strlen(PsCode)));
}
//--------------------------------------------------------------------------------------------------
// SetKeyVisible
// Desc		: 抜け色を、元の絵の色で見せるか、抜いて見せるかを決める。ウィンドウのタイトルにも出す 
// Param	: ウィンドウ 
//			: true=元の絵の色で見せる、false=抜く 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void ApicViewer::SetKeyVisible(SDL_Window *window, bool isVisible)
{
	mIsKeyVisible = isVisible;

	VIEWCB viewcb = {0};
	viewcb.IsKeyVisible = isVisible ? 1 : 0;
	ID3D11DeviceContext *ctx = ((AuroraDecoder*)mDecoder)->context();
	ctx->UpdateSubresource(mCB_View, 0, nullptr, &viewcb, 0, 0);

	std::string title = mTitle + (isVisible ? "  [K] 抜け色: 見せる" : "  [K] 抜け色: 抜く");
	SDL_SetWindowTitle(window, title.c_str());
}
//--------------------------------------------------------------------------------------------------
// RenderFrame
// Desc		: フレーム描画 
// Param	: ワールド行列 
//			: ビュー行列 
//			: プロジェクション行列 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void ApicViewer::RenderFrame(
	DirectX::XMMATRIX *world,
	DirectX::XMMATRIX *view,
	DirectX::XMMATRIX *proj)
{
	AuroraDecoder *dec = (AuroraDecoder*)mDecoder;
	ID3D11DeviceContext *ctx = dec->context();
	
	// 定数バッファの更新 
	{

		// 行列 
		DirectX::XMMATRIX vp = *view * *proj;
		DirectX::XMMATRIX normal = DirectX::XMMatrixInverse(nullptr, *world);
		vp = DirectX::XMMatrixTranspose(vp);
		*world = DirectX::XMMatrixTranspose(*world);
		normal = DirectX::XMMatrixTranspose(normal);

		// ライト 
		DirectX::XMVECTOR light = DirectX::XMVectorSet(0.0f, 0.5f, -1.0f, 0.0f);
		light = DirectX::XMVector3Normalize(light);
		light = DirectX::XMVectorSetW(light, 1.0f);

		// 設定 
		VSCB vscb = {0};
		DirectX::XMStoreFloat4x4((DirectX::XMFLOAT4X4*)vscb.ObjectMtx, *world);
		DirectX::XMStoreFloat4x4((DirectX::XMFLOAT4X4*)vscb.VpMtx, vp);
		DirectX::XMStoreFloat4x4((DirectX::XMFLOAT4X4*)vscb.NormalMtx, normal);
		DirectX::XMStoreFloat4((DirectX::XMFLOAT4*)vscb.LightDirCoef, light);

		// 書き込み 
		D3D11_MAPPED_SUBRESOURCE mappedRes = {0};
		HRESULT hr = ctx->Map(
			mCB_VS,
			0,
			D3D11_MAP_WRITE_DISCARD,
			0,
			&mappedRes);
		if (SUCCEEDED(hr)) {
			memcpy(mappedRes.pData, &vscb, sizeof(VSCB));
			ctx->Unmap(mCB_VS, 0);
		}
	}


	// クリア 
	float color[] = {0.5f, 0.5f, 0.5f, 1.0f};
	ctx->ClearRenderTargetView(mDBuffView, color);

	// OMに設定する 
	ID3D11RenderTargetView *rtv[] = { mDBuffView };
	ctx->OMSetRenderTargets(1, rtv, nullptr);

	// 描画 		
	ctx->PSSetShaderResources(0, 1, &mTexSRV);
	ctx->PSSetConstantBuffers(0, 1, &mCB_PS);
	ctx->PSSetConstantBuffers(1, 1, &mCB_View);
	ctx->Draw(4, 0);

	// 表示 
	mSwapChain->Present(1, 0);
}


