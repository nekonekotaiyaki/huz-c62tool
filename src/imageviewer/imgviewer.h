//--------------------------------------------------------------------------------------------------
// File		: imgviewer.h
// Desc		: 画像ビューワー 
//--------------------------------------------------------------------------------------------------
#ifndef	__IMAGE_VIEWER_H__
#define	__IMAGE_VIEWER_H__

#include "viewer.h"

class ImageViewer : public Viewer {
public:
	ImageViewer(Decoder *dec, u8 *img, u8 *clut, const char *appName, const char *version);
	virtual ~ImageViewer();
	virtual s32 show() override;
private:
	bool	mIsDecoded;
};

#endif	// __IMAGE_VIEWER_H__

