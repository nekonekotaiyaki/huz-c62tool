//--------------------------------------------------------------------------------------------------
// File		: output.h
// Desc		: 変換した結果を書く
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_OUTPUT_H__
#define	__MODELCONV_OUTPUT_H__

#include "glb.h"
#include "model.h"
#include "motion.h"
#include <string>

bool outputModel(const Model &model, const std::string &base);		// base.amdl
bool outputMotion(const Motion &motion, const std::string &filename);		// .amot
bool outputImages(const Glb &glb, const std::string &base);			// base_番号.png か .jpg

#endif	// __MODELCONV_OUTPUT_H__
