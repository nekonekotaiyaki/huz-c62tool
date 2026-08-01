//--------------------------------------------------------------------------------------------------
// File		: common.h
// Desc		: 共通ヘッダ 
//--------------------------------------------------------------------------------------------------
#ifndef	__COMMON_H__
#define	__COMMON_H__

// タイプ 
typedef unsigned long	u64;
typedef unsigned int	u32;
typedef unsigned short	u16;
typedef unsigned char	u8;
typedef long	s64;
typedef int		s32;
typedef short	s16;
typedef char	s8;

// タグ生成 
#define	MAKE_TAG(a,b,c,d)	(u32)(((d) << 24)|((c) << 16)|((b) << 8)|((a) << 0))

// アライメント 
#define	ALIGN(x, align)		(((x) + ((align)-1)) & ~((align)-1))

#endif	// __COMMON_H__
