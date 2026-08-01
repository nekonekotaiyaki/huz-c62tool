//--------------------------------------------------------------------------------------------------
// File		: d3dviewer.cpp
// Desc		: D3D11で描画する 
//--------------------------------------------------------------------------------------------------
#include "d3dviewer.h"
#include <d3dcompiler.h>

//--------------------------------------------------------------------------------------------------
// D3DViewer
// Desc		: コンストラクタ 
// Param	: デコーダ 
//			: アプリ名 
//			: バージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
D3DViewer::D3DViewer(Decoder *dec, const char *appName, const char *version)
	: Viewer(dec, appName, version)
{
	mSwapChain = nullptr;
	mDBuffView = nullptr;
	mInputLayout = nullptr;
	mVS = nullptr;
	mPS = nullptr;
	mVB = nullptr;
	mRS = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~D3DViewer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
D3DViewer::~D3DViewer()
{
	if (mDBuffView) {
		mDBuffView->Release();
	}
	if (mSwapChain) {
		mSwapChain->Release();
	}
	if (mInputLayout) {
		mInputLayout->Release();
	}
	if (mVS) {
		mVS->Release();
	}
	if (mPS) {
		mPS->Release();
	}
	if (mVB) {
		mVB->Release();
	}
	if (mRS) {
		mRS->Release();
	}
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// InitD3D
// Desc		: スワップチェーンを生成して描画準備する 
// Param	: ウィンドウハンドル 
//			: ID3D11Device*
//			: 頂点シェーダーコード 
//			: 頂点シェーダーコードサイズ 
//			: ピクセルシェーダーコード 
//			: ピクセルシェーダーコードサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 D3DViewer::InitD3D(
	HWND hWnd,
	ID3D11Device *dev,
	const char *vsCode,
	u32 vsLen,
	const char *psCode,
	u32 psLen)
{
	HRESULT hr;

	// DXGIDeviceをつくる 
	IDXGIDevice *dxgiDev = nullptr;
	hr = dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDev);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to get IDXGIDevice.:%x\n", hr);
		return (-1);
	}

	// DXGIDeviceからDXGIAdapterを取得する 
	IDXGIAdapter *adapter = nullptr;
	hr = dxgiDev->GetAdapter(&adapter);
	dxgiDev->Release();
	if (FAILED(hr)) {
		fprintf(stderr, "failed to get IDXGIAdapter.:%x\n", hr);
		return (-1);
	}

	// DXGIAdapterからDXGIFactory2を取得する 
	IDXGIFactory2 *factory = nullptr;
	hr = adapter->GetParent(__uuidof(IDXGIFactory2), (void**)&factory);
	adapter->Release();
	if (FAILED(hr)) {
		fprintf(stderr, "failed to get IDXGIFactory2.:%x\n", hr);
		return (-1);
	}

	// スワップチェインの情報を設定 
	DXGI_SWAP_CHAIN_DESC1 scd = {};
	scd.Width = mWindowWidth;
	scd.Height = mWindowHeight;
	scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	scd.BufferCount = 2;
	scd.SampleDesc.Count = 1;
	scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

	// DXGIFactory2でCreateSwapChainForHwndを呼び出す 
	IDXGISwapChain1 *swapChain1 = nullptr;
	hr = factory->CreateSwapChainForHwnd(
		dev,
		hWnd,
		&scd,
		nullptr,
		nullptr,
		&swapChain1);
	if (FAILED(hr)) {
		factory->Release();
		fprintf(stderr, "failed to create IDXGISwapChain1.%x\n", hr);
		return (-1);
	}

	// DXGISwapChainを取得する 
	hr = swapChain1->QueryInterface(__uuidof(IDXGISwapChain), (void**)&mSwapChain);
	swapChain1->Release();
	factory->Release();
	if(FAILED(hr)) {
		fprintf(stderr, "failed to get IDXGISwapChain.:%x\n", hr);
		return (-1);
	}

	// バックバッファ取得 
	ID3D11Texture2D *backBuffer = nullptr;
	hr = mSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to get backbuffer.:%x\n", hr);
		return (-1);
	}

	// 書き込み先を生成 
	hr = dev->CreateRenderTargetView(backBuffer, nullptr, &mDBuffView);
	backBuffer->Release();
	if (FAILED(hr)) {
		fprintf(stderr, "failed to create renderTargetView for backbuffer.:%x\n", hr);
		return (-1);
	}

	// ビューポートを設定 
	mViewport.TopLeftX = 0.0f;
	mViewport.TopLeftY = 0.0f;
	mViewport.Width = (float)mWindowWidth;
	mViewport.Height = (float)mWindowHeight;
	mViewport.MinDepth = 0.0f;
	mViewport.MaxDepth = 1.0f;

	// パイプラインの初期化 
	s32 result = SetupPipeline(vsCode, vsLen, psCode, psLen);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// CompileShader
// Desc		: シェーダーをコンパイルする 
// Param	: コンパイル後のデータを受け取る 
//			: シェーダーモデル 
//			: コード 
//			: 文字列サイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 D3DViewer::CompileShader(ID3DBlob **out, const char *target, const char *shaderCode, u32 size)
{
	ID3DBlob *code = nullptr;
	ID3DBlob *err = nullptr;
	HRESULT hr = D3DCompile(
		shaderCode,
		size,
		nullptr,
		nullptr,
		nullptr,
		"main",
		target,
		D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
		//D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION,
		0,
		&code,
		&err);

	// エラー 
	if (FAILED(hr)) {
		if (err) {
			fprintf(stderr, "failed to D3DCompile.: %s\n", err->GetBufferPointer());
			err->Release();
		}
		else {
			fprintf(stderr, "failed to D3DCompile.: %x\n", hr);
		}
		return (-1);
	}
	*out = code;
	return (0);
}

