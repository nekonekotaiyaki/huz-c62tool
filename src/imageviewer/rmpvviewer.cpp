//--------------------------------------------------------------------------------------------------
// File		: rmpvviewer.cpp
// Desc		: RMPVビューワー 
//--------------------------------------------------------------------------------------------------
#include "rmpvviewer.h"
#include "raindec.h"
#include <stdio.h>
#include <SDL_syswm.h>


static const char *VsCode = R"(
// 定数バッファ 
cbuffer ConstBuff : register(b0) {
	float4x4	WorldMtx;
	float4x4	ProjMtx;
};

struct VS_INPUT {
	float3 pos : POSITION0;
};
struct VS_OUTPUT {
	float4 pos : SV_POSITION;
};

// エントリ 
VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;
	float4 worldPos = mul(float4(input.pos, 1), WorldMtx);
	output.pos = mul(worldPos, ProjMtx);
	return output;
}
)";

static const char *PsCode = R"(
// 定数バッファ 
cbuffer ConstBuff : register(b1) {
	uint4 ScreenSize;	// scrw, scrh, imgw, imgh
};

struct PS_INPUT {
	float4 pos : SV_POSITION;
};

// YUV888バッファ 
Buffer<uint>	InBuff : register(t0); 

// エントリ 
float4 main(PS_INPUT input) : SV_Target
{
	// 定数バッファのパラメータ 
	uint scrW = ScreenSize.x;
	uint scrH = ScreenSize.y;
	uint imgW = ScreenSize.z;
	uint imgH = ScreenSize.w;

	// スクリーンのベースサイズは256x256 
	uint scaleY = scrH / 256;

	// センタリングするための余白 
	int offsetY = int((256 - imgH) / 2) * scaleY;

	// スクリーン座標の補正 
	int posX = int(input.pos.x);
	int posY = int(input.pos.y) - offsetY;

	// 上の余白 
	if ((posY < 0) || (posY >= (imgH * scaleY))) {
		return float4(0,0,0,1);
	}

	// 画像アクセス座標  
	uint imgPosX = uint(posX * imgW / scrW);
	uint imgPosY = uint(posY / scaleY);

	// 取り出し 
	uint buffIdx = (imgPosY * imgW) + imgPosX;
	uint pixel = InBuff[buffIdx];

	// YUV取り出し 
	float Y = (pixel & 0xff0000) >> 16;
	float U = (pixel & 0x00ff00) >> 8;
	float V = (pixel & 0x0000ff) >> 0;
	//return float4(Y/255.0, Y/255.0, Y/255.0, 1);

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
// RmpvViewer
// Desc		: コンストラクタ 
// Param	: アプリ名 
//			: バージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RmpvViewer::RmpvViewer(u8 *img, u8 *clut, const char *appName, const char *version)
	: D3DViewer(new RainbowDecoder(true), appName, version)
{
	// ファイル情報 
	// 破棄はしない 
	mFileData = img;
	mClut = clut;

	// デフォルトサイズ 
	mImageWidth = 256;
	mImageHeight = 240;

	// 定数バッファ 
	mCB_VS = nullptr;
	mCB_PS = nullptr;

	// フレーム番号 
	mFrameNo = -1;
}
//--------------------------------------------------------------------------------------------------
// ~RmpvViewer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RmpvViewer::~RmpvViewer()
{
	if (mCB_VS) {
		mCB_VS->Release();
	}
	if (mCB_PS) {
		mCB_PS->Release();
	}
}
//--------------------------------------------------------------------------------------------------
// show
// Desc		: 表示 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RmpvViewer::show()
{
	struct RMPV_PARAM {
		u8	kr_block_num;
		u8	frame_rate;
		u16	frame_count;
		u32	data_size;
	};
	struct RMPV_OFFSET {
		u32	offset;
		u32	size;
	};

	RainbowDecoder *dec = (RainbowDecoder*)mDecoder;

	// RMPVデータ取得 
	C62IMAGEHEADER *rmpv_header = (C62IMAGEHEADER*)mFileData;
	RMPV_PARAM *rmpv_param = (RMPV_PARAM*)&rmpv_header->parameter[0];
	RMPV_OFFSET *rmpv_ofs = (RMPV_OFFSET*)(mFileData + sizeof(C62IMAGEHEADER));

	// RLEはclutがないと表示できない 
	if ((rmpv_header->bpp <= 8) && !mClut) {
		fprintf(stderr, "this file needs clut.\n");
		return (-1);
	}

	// イメージ用ヘッダを作っておく 
	C62IMAGEHEADER rpicHeader = {
		C62IMG_TYPE_RPIC,
		rmpv_header->bpp,
		0,					// 現状不定 
		rmpv_header->width,
		rmpv_header->height,
		{
			rmpv_param->kr_block_num
		}
	};

	// 取っておく 
	mImageWidth = rmpv_header->width;
	mImageHeight = rmpv_header->height;

	// 初期化 
	s32 result = SDL_Init(SDL_INIT_VIDEO);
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

	// 待ち 
	// 1枚あたりのバッファを64KBにしてみた 
	bool running = true;
	SDL_Event ev;
	u32 frame = 0;
	u32 timing = 0;
	u32 frameTiming = 60 / rmpv_param->frame_rate;
	u32 startTime = SDL_GetTicks();
	while (running) {
		if (SDL_PollEvent(&ev)) {
			if (ev.type == SDL_QUIT) {
				running = false;
			}
		}

		// 1/60
		u32 now = SDL_GetTicks();
		if ((now - startTime) >= 17) {

			// タイミングチェック  
			if ((++timing % frameTiming) == 0) {
				timing = 0;

				if (frame < rmpv_param->frame_count) {

					// フレーム番号 
					mFrameNo = frame;

					// イメージをシェーダーに転送する 
					u8 *data = mFileData + rmpv_ofs[frame].offset;
					rpicHeader.size = (u16)rmpv_ofs[frame].size;
					TransImage(&rpicHeader, data);

					// 描画 
					RenderFrame();

					// 次のフレーム 
					frame++;
				}
			}
			startTime = SDL_GetTicks();
		}
	}

	// 終了 
	SDL_DestroyWindow(window);
	SDL_Quit();
	return (0);	
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// SetupRender
// Desc		: 描画を初期化する 
// Param	: SLD_Window* 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RmpvViewer::SetupRender(SDL_Window *window)
{
	// HWNDを取得 
	SDL_SysWMinfo wmInfo;
	SDL_VERSION(&wmInfo.version);
	SDL_GetWindowWMInfo(window, &wmInfo);

	// DirectX11の初期化 
	HWND hWnd = wmInfo.info.win.window;
	ID3D11Device *dev = ((RainbowDecoder*)mDecoder)->device();
	return (InitD3D(hWnd, dev, VsCode, strlen(VsCode), PsCode, strlen(PsCode)));
}
//--------------------------------------------------------------------------------------------------
// RenderFrame
// Desc		: フレーム描画 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RmpvViewer::RenderFrame()
{
	RainbowDecoder *dec = (RainbowDecoder*)mDecoder;
	ID3D11DeviceContext *ctx = dec->context();

	// クリア 
	float color[] = {0.5f, 0.5f, 0.5f, 1.0f};
	ctx->ClearRenderTargetView(mDBuffView, color);

	// OMに設定する 
	ID3D11RenderTargetView *rtv[] = { mDBuffView };
	ctx->OMSetRenderTargets(1, rtv, nullptr);

	// ピクセルシェーダーにSRVを再セットする  
	// UAVと排他らしい 
	ID3D11ShaderResourceView *srv[] = { dec->srv() };
	ID3D11UnorderedAccessView *nullUAV[] = { nullptr, nullptr };
	ctx->CSSetUnorderedAccessViews(0, 2, nullUAV, nullptr);
	ctx->PSSetShaderResources(0, 1, srv);

	// 描画 		
	ctx->Draw(4, 0);

	// 表示 
	mSwapChain->Present(1, 0);
}

//--------------------------------------------------------------------------------------------------
// TransImage
// Desc		: 画像を転送する 
// Param	: イメージヘッダ 
//			: イメージデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RmpvViewer::TransImage(C62IMAGEHEADER *header, u8 *data)
{
	u8 imgBuffer[sizeof(C62IMAGEHEADER) + (64 * 1024)];
	u8 *p = imgBuffer;

	// ヘッダ 
	memcpy(p, header, sizeof(C62IMAGEHEADER));
	p += sizeof(C62IMAGEHEADER);
	
	// イメージ 
	memcpy(p, data, header->size);

	// デコードしてバックバッファに転送する  
	((RainbowDecoder*)mDecoder)->execAndTransfer(mFrameNo, imgBuffer, mClut);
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
s32 RmpvViewer::SetupPipeline(const char *vsCode, u32 vsLen, const char *psCode, u32 psLen)
{
	HRESULT hr;
	RainbowDecoder *dec = (RainbowDecoder*)mDecoder;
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
		u32 strides = 12;	// vec3
		u32 offsets = 0;
		ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
		ctx->IASetVertexBuffers(0, 1, &mVB, &strides, &offsets);

		// 頂点シェーダー 
		ctx->VSSetShader(mVS, nullptr, 0);
		ctx->VSSetConstantBuffers(0, 1, &mCB_VS);

		// ピクセルシェーダー 
		ID3D11ShaderResourceView *srv[1] = { dec->srv() };
		ctx->PSSetShader(mPS, nullptr, 0);
		ctx->PSSetConstantBuffers(1, 1, &mCB_PS);
		ctx->PSSetShaderResources(0, 1, srv);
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
s32 RmpvViewer::InitVertexBuffer(ID3D11Device *dev)
{
	struct VERTEX {
		float pos[3];
	} vertices[4] = {
		{{-0.5f, 0.5f, 0.0f}},	// 左上 
		{{ 0.5f, 0.5f, 0.0f}},	// 右上 
		{{-0.5f,-0.5f, 0.0f}},	// 左下 
		{{ 0.5f,-0.5f, 0.0f}},	// 右下 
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
s32 RmpvViewer::InitShader(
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
	D3D11_INPUT_ELEMENT_DESC element[1] = {
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};

	// レイアウト生成 
	hr = dev->CreateInputLayout(
		element,
		1,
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
s32 RmpvViewer::InitConstantBuffer(ID3D11Device *dev)
{
	float scrw = (float)mWindowWidth;
	float scrh = (float)mWindowHeight;
	s32 result;
	HRESULT hr;

	// 頂点シェーダー用 
	{
		float zn = 0.0f;
		float zf = 1.0f;

		struct VSCB {
			float worldMtx[4][4];
			float projMtx[4][4];
		} vscb = {0};

		// スケーリング 
		vscb.worldMtx[0][0] = scrw;
		vscb.worldMtx[1][1] = scrh;
		vscb.worldMtx[2][2] = 1.0f;
		vscb.worldMtx[3][3] = 1.0f;

		// 正射影（左手） 
		vscb.projMtx[0][0] = 2.0f / scrw;
		vscb.projMtx[1][1] = 2.0f / scrh;
		vscb.projMtx[2][2] = 1.0f / (zf-zn);
		vscb.projMtx[2][3] = zn / (zn-zf);
		vscb.projMtx[3][3] = 1.0f;

		// バッファ作成 
		{
			D3D11_BUFFER_DESC bd;
			bd.ByteWidth = ALIGN(sizeof(VSCB), 16);
			bd.Usage = D3D11_USAGE_DEFAULT;
			bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			bd.CPUAccessFlags = 0;
			bd.MiscFlags = 0;
			bd.StructureByteStride = 0;

			D3D11_SUBRESOURCE_DATA initialData;
			initialData.pSysMem = &vscb;
			initialData.SysMemPitch = 0;
			initialData.SysMemSlicePitch = 0;

			// 作成 
			hr = dev->CreateBuffer(&bd, &initialData, &mCB_VS);
			if (FAILED(hr)) {
				fprintf(stderr, "failed create to constant buffer for VS.\n");
				return (-1);
			}
		}
	}

	// ピクセルシェーダー用 
	{
		struct PSCB {
			u32 screenSize[4];
		} pscb = {
			mWindowWidth,
			mWindowHeight,
			mImageWidth,
			mImageHeight
		};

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
