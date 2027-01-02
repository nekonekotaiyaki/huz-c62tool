//--------------------------------------------------------------------------------------------------
// File		: apicviewer.h
// Desc		: APICビューワー 
//--------------------------------------------------------------------------------------------------
#ifndef	__APIC_VIEWER_H__
#define	__APIC_VIEWER_H__

#include "d3dviewer.h"
#include "c62img.h"
#include <directxmath/DirectXMath.h>

class ApicViewer : public D3DViewer {
public:
	ApicViewer(u8 *img, u8 *clut, const char *appName, const char *version);
	virtual ~ApicViewer();
	virtual s32 show() override;

private:
	virtual s32 SetupPipeline(
		const char *vsCode, u32 vsLen, const char *psCode, u32 psLen) override;
	s32 InitVertexBuffer(ID3D11Device *dev);
	s32 InitShader(ID3D11Device *dev, const char *vsCode, u32 vsLen, const char *psCode, u32 psLen);
	s32 InitConstantBuffer(ID3D11Device *dev);
	s32 InitTexture(ID3D11Device *dev);
	s32 SetupRender(SDL_Window *window);
	void SetKeyVisible(SDL_Window *window, bool isVisible);
	void RenderFrame(
		DirectX::XMMATRIX *world,
		DirectX::XMMATRIX *view,
		DirectX::XMMATRIX *proj);

	u8	*mFileData;
	u8	*mClut;
	ID3D11Buffer	*mCB_VS;
	ID3D11Buffer	*mCB_PS;
	ID3D11Buffer	*mCB_View;
	bool			mIsKeyVisible;	// 抜け色を、元の絵の色で見せるか 
	ID3D11Texture2D				*mTex;
	ID3D11ShaderResourceView	*mTexSRV;
};

#endif	// __APIC_VIEWER_H__

