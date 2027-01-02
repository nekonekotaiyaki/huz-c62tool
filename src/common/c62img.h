//--------------------------------------------------------------------------------------------------
// File		: c62img.h
// Desc		: イメージヘッダ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_IMG_H__
#define	__C62_IMG_H__

#include "common.h"

// タイプID 
#define	C62IMG_TYPE_SSG		(0)		// 7up sprite tile format 16x16
#define	C62IMG_TYPE_SCG		(1)		// 7up bg tile format 8x8
#define	C62IMG_TYPE_KCG		(2)		// king bg tile format 8x8
#define	C62IMG_TYPE_KPIC	(3)		// king bitmap image format
#define	C62IMG_TYPE_RPIC	(4)		// rainbow DCT/RLE image format
#define	C62IMG_TYPE_RMPV	(5)		// rainbow motion picture video format
#define	C62IMG_TYPE_APIC	(6)		// aurora texture image format
#define	C62IMG_TYPE_APPK	(7)		// aurora texture image packet format
#define	C62IMG_TYPE_AMOT	(24)	// aurora motion format（modelconvが出力する）
#define	C62IMG_TYPE_AMDL	(25)	// aurora model format（modelconvが出力する）
#define	C62IMG_TYPE_ANM		(27)	// animation format（huz-aceが出力する。フォームの番号の並び）
#define	C62IMG_TYPE_FRM		(28)	// sprite form format（huz-aceが出力する。スプライトの表の形）
#define	C62IMG_TYPE_TMAP	(29)	// tile map format（huz-aceが出力する。BATの形）
#define	C62IMG_TYPE_CLPK	(30)	// clut pack format（huz-aceが出力する。送り先の番号つき）
#define	C62IMG_TYPE_CLUT	(31)	// clut

// 共通ヘッダ 
struct C62IMAGEHEADER {
	u8	type;			// ファイルタイプ 
	u8	bpp;			// ビット深度 
	u16	size;			// イメージサイズ 
	u16	width;			// イメージ幅 
	u16	height;			// イメージ高さ 
	u8 parameter[8];	// タイプ専用情報を入れる 
};

#endif	// __C62_IMG_H__
