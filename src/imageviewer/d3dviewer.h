//--------------------------------------------------------------------------------------------------
// File		: d3dviewer.h
// Desc		: D3D11で描画する 
//--------------------------------------------------------------------------------------------------
#ifndef	__D3D_VIEWER_H__
#define	__D3D_VIEWER_H__

#include "common.h"
#include "viewer.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>


class D3DViewer : public Viewer {
public:
	D3DViewer(Decoder *dec, const char *appName, const char *version);
	virtual ~D3DViewer();

protected:
	s32 InitD3D(
		HWND hWnd,
		ID3D11Device *dev,
		const char *vsCode,
		u32 vsLen,
		const char *psCode,
		u32 psLen);
	virtual s32 SetupPipeline(const char *vsCode, u32 vsLen, const char *psCode, u32 psLen) = 0;
	s32 CompileShader(ID3DBlob **out, const char *target, const char *shaderCode, u32 size);

	IDXGISwapChain			*mSwapChain;
	ID3D11InputLayout		*mInputLayout;
	ID3D11Buffer			*mVB;
	ID3D11VertexShader		*mVS;
	ID3D11PixelShader		*mPS;
	ID3D11RenderTargetView	*mDBuffView;
	ID3D11RasterizerState	*mRS;
	D3D11_VIEWPORT			mViewport;
};


#endif	// __D3D_VIEWER_H__
