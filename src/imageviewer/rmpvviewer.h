//--------------------------------------------------------------------------------------------------
// File		: rmpvviewer.h
// Desc		: 画像ビューワー 
//--------------------------------------------------------------------------------------------------
#ifndef	__RMPV_VIEWER_H__
#define	__RMPV_VIEWER_H__

#include "d3dviewer.h"
#include "c62img.h"

class RmpvViewer : public D3DViewer {
public:
	RmpvViewer(u8 *img, u8 *clut, const char *appName, const char *version);
	virtual ~RmpvViewer();
	virtual s32 show() override;

protected:
	s32 SetupRender(SDL_Window *window);
	void RenderFrame();
	void TransImage(C62IMAGEHEADER *header, u8 *img);

	u8	*mFileData;
	u8	*mClut;
	u32	mImageWidth;
	u32	mImageHeight;
	s32	mFrameNo;

private:
	virtual s32 SetupPipeline(
		const char *vsCode, u32 vsLen, const char *psCode, u32 psLen) override;

	s32 InitVertexBuffer(ID3D11Device *dev);
	s32 InitShader(ID3D11Device *dev, const char *vsCode, u32 vsLen, const char *psCode, u32 psLen);
	s32 InitConstantBuffer(ID3D11Device *dev);

	ID3D11Buffer	*mCB_VS;
	ID3D11Buffer	*mCB_PS;
};

#endif	// __RMPV_VIEWER_H__
