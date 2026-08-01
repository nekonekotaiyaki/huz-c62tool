//--------------------------------------------------------------------------------------------------
// File		: compute.cpp
// Desc		: コンピュートシェーダー基底クラス 
//--------------------------------------------------------------------------------------------------
#include "compute.h"
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <stdio.h>
#include <string>


//--------------------------------------------------------------------------------------------------
// Compute
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Compute::Compute()
{
	mDev = nullptr;
	mCtx = nullptr;
	mUploadBuff = nullptr;
	mReadbackBuff = nullptr;

	// フラグ 
	mInitialized = false;
}
//--------------------------------------------------------------------------------------------------
// ~Compute
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Compute::~Compute()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: 量子化係数  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Compute::init()
{
	if (mInitialized) {
		return (0);
	}

	HRESULT hr;
	u32 createDeviceFlags = D3D11_CREATE_DEVICE_DEBUG;

	// デバイスの初期化 
	hr = D3D11CreateDevice(
		nullptr,
		D3D_DRIVER_TYPE_HARDWARE,
		nullptr,
		createDeviceFlags,
		nullptr,
		0,
		D3D11_SDK_VERSION,
		&mDev,
		&mFeatureLevel,
		&mCtx);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to D3D11CreateDevice.%x\n", hr);
		return (-1);
	}

	// アップロード  
	{
		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(float)*128*1024, 16);
		desc.Usage = D3D11_USAGE_STAGING;
		desc.BindFlags = 0;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// 生成 
		hr = mDev->CreateBuffer(&desc, nullptr, &mUploadBuff);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateBuffer for upload buffer.: %x\n", hr);
			return (-1);
		}
	}

	// リードバック 
	{
		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = ALIGN(sizeof(float)*128*1024, 16);
		desc.Usage = D3D11_USAGE_STAGING;
		desc.BindFlags = 0;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;

		// 生成 
		hr = mDev->CreateBuffer(&desc, nullptr, &mReadbackBuff);
		if (FAILED(hr)) {
			fprintf(stderr, "failed to CreateBuffer for readback buffer.: %x\n", hr);
			return (-1);
		}
	}
	mInitialized = true;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 Compute::shutdown()
{
	// リセットしとく？ 
	if (mCtx) {
		mCtx->Flush();
		mCtx->ClearState();
	}
	if (mUploadBuff) {
		mUploadBuff->Release();
		mUploadBuff = nullptr;
	}
	if (mReadbackBuff) {
		mReadbackBuff->Release();
		mReadbackBuff = nullptr;
	}
	if (mCtx) {
		mCtx->Release();
		mCtx = nullptr;
	}
	if (mDev) {
		mDev->Release();
		mDev = nullptr;
	}
	mInitialized = false;
	return (0);
}

//--------------------------------------------------------------------------------------------------
// ステージ基底クラス 
//--------------------------------------------------------------------------------------------------
// Stage
// Desc		: コンストラクタ 
// Param	: アップロードバッファ  
//			: リードバックバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Compute::Stage::Stage(ID3D11DeviceContext *ctx, ID3D11Buffer *upload, ID3D11Buffer *readback)
{
	mCtx = ctx;
	mCtx->AddRef();

	mUploadBuff = upload;
	mUploadBuff->AddRef();

	mReadbackBuff = readback;
	mReadbackBuff->AddRef();

	mCS = nullptr;
	mInBuff = nullptr;
	mOutBuff = nullptr;
	mInUAV = nullptr;
	mOutUAV = nullptr;
	mOutSRV = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~Stage
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Compute::Stage::~Stage()
{
	mUploadBuff->Release();
	mReadbackBuff->Release();
	mCtx->Release();

	Release();
}

//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// Release
// Desc		: 破棄 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Compute::Stage::Release()
{
	if (mOutSRV) {
		mOutSRV->Release();
		mOutSRV = nullptr;
	}
	if (mOutUAV) {
		mOutUAV->Release();
		mOutUAV = nullptr;
	}
	if (mInUAV) {
		mInUAV->Release();
		mInUAV = nullptr;
	}
	if (mOutBuff) {
		mOutBuff->Release();
		mOutBuff = nullptr;
	}
	if (mInBuff) {
		mInBuff->Release();
		mInBuff = nullptr;
	}
	if (mCS) {
		mCS->Release();
		mCS = nullptr;
	}
}
//--------------------------------------------------------------------------------------------------
// CreateShader
// Desc		: シェーダー生成  
// Param	: 名前  
//			: シェーダーコード 
//			: サイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Compute::Stage::CreateShader(
	ID3D11Device *dev, const char *name, const char *shaderCode, u32 size)
{
	HRESULT hr;

#if !defined(COMPILE_SHADER)

	// 生成 
	hr = dev->CreateComputeShader(shaderCode, size, nullptr, &mCS);
	if (FAILED(hr)) {
		fprintf(stderr, "failed to CreateComputeShader.: %x\n", hr);
		return (-1);
	}

#else
	fprintf(stdout, "[%s] start to compile...\n", name);

	// シェーダーコンパイル 
	ID3DBlob *code = nullptr;
	ID3DBlob *err = nullptr;
	hr = D3DCompile(
		shaderCode,
		(size == 0) ? strlen(shaderCode) : size,
		nullptr,
		nullptr,
		nullptr,
		"main",
		"cs_5_0",
		D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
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
	else {

		// コンパイルしたファイルを書き出す 
		std::string filename = std::string(name) + ".bin";
		FILE *fp = fopen(filename.c_str(), "wb");
		fwrite(code->GetBufferPointer(), code->GetBufferSize(), 1, fp);
		fclose(fp);
		fprintf(stdout, "outout compiled shader named %s.\n", filename.c_str());
	}

	// デバッグ用。そのまま処理 
#if defined(COMPILE_SHADER_AND_GO)

	// 生成 
	hr = dev->CreateComputeShader(
		code->GetBufferPointer(),
		code->GetBufferSize(),
		nullptr,
		&mCS);

	// 破棄 
	if (code) {
		code->Release();
	}
	if (err) {
		err->Release();
	}

	// エラー 
	if (FAILED(hr)) {
		fprintf(stderr, "failed to CreateComputeShader.: %x\n", hr);
		return (-1);
	}

	// GO!
	printf("and go!\n");
#else
	if (code) {
		code->Release();
	}
	if (err) {
		err->Release();
	}
	exit(-1);
#endif	// COMPILE_SHADER_AND_GO
#endif	// COMPILE_SHADER
	return (0);	
}
//--------------------------------------------------------------------------------------------------
// WriteData
// Desc		: 指定バッファにデータを書き込み 
// Param	: 書き込み先バッファ 
//			: 書き込むデータ 
//			: サイズ  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Compute::Stage::WriteData(ID3D11Buffer *target, void *src, u32 size)
{
	// コピー 
	D3D11_MAPPED_SUBRESOURCE mapped = {};
	HRESULT hr = mCtx->Map(mUploadBuff, 0, D3D11_MAP_WRITE, 0, &mapped);
	if (SUCCEEDED(hr)) {
		memcpy(mapped.pData, src, size);
		mCtx->Unmap(mUploadBuff, 0);

		// CPU => GPU 
		D3D11_BOX srcBox = {};
		srcBox.left = 0;
		srcBox.right = ALIGN(size, 16);
		srcBox.top = 0;
		srcBox.bottom = 1;
		srcBox.front = 0;
		srcBox.back = 1;
		mCtx->CopySubresourceRegion(
			target,
			0,
			0, 0, 0,
			mUploadBuff,
			0,
			&srcBox);
		return (0);
	}
	fprintf(stderr, "failed to Map to uploadBuff.:%x\n", hr);
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// ReadData
// Desc		: 指定バッファの結果を読み出す 
// Param	: 読み取り先バッファ 
//			: 結果を受け取るポインタ 
//			: サイズ  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Compute::Stage::ReadData(ID3D11Buffer *target, void *dest, u32 size)
{
	// GPU => CPU 
	D3D11_BOX srcBox = {};
	srcBox.left = 0;
	srcBox.right = ALIGN(size, 16);
	srcBox.top = 0;
	srcBox.bottom = 1;
	srcBox.front = 0;
	srcBox.back = 1;
	mCtx->CopySubresourceRegion(
		mReadbackBuff,
		0,
		0, 0, 0,
		target,
		0,
		&srcBox);

	// コピー 
	D3D11_MAPPED_SUBRESOURCE mapped = {};
	HRESULT hr = mCtx->Map(mReadbackBuff, 0, D3D11_MAP_READ, 0, &mapped);
	if (SUCCEEDED(hr)) {
		memcpy(dest, mapped.pData, size);
		mCtx->Unmap(mReadbackBuff, 0);
		return (0);
	}
	fprintf(stderr, "failed to Map to readbackBuff.:%x\n", hr);
	return (-1);

}

