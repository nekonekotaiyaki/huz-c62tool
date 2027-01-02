//--------------------------------------------------------------------------------------------------
// File		: vecmath.h
// Desc		: 行列とベクトル。計算は PC でするので、全部 double
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_VECMATH_H__
#define	__MODELCONV_VECMATH_H__

#include <math.h>

struct VEC3 {
	double x, y, z;
};
struct QUAT {
	double x, y, z, w;
};

// 向きと位置。点 p は、m × p + t に動く
struct MTX {
	double m[3][3];
	double t[3];
};

VEC3 vecAdd(const VEC3 &a, const VEC3 &b);
VEC3 vecSub(const VEC3 &a, const VEC3 &b);
VEC3 vecScale(const VEC3 &a, double s);
VEC3 vecCross(const VEC3 &a, const VEC3 &b);
double vecDot(const VEC3 &a, const VEC3 &b);
double vecLength(const VEC3 &a);
VEC3 vecNormalize(const VEC3 &a, const VEC3 &def);

MTX mtxIdentity();
MTX mtxMultiply(const MTX &a, const MTX &b);
MTX mtxFromTRS(const VEC3 &t, const QUAT &r, const VEC3 &s);
MTX mtxInverse(const MTX &a);			// つぶれた行列なら、単位行列
MTX mtxOrthonormal(const MTX &a);		// 拡大と歪みを取って、向きと位置だけにする
double mtxDeterminant(const MTX &a);
VEC3 mtxPoint(const MTX &a, const VEC3 &p);
VEC3 mtxVector(const MTX &a, const VEC3 &v);		// 向きだけ
MTX mtxNormal(const MTX &a);			// 法線を動かすための行列。歪んだ拡大でも、面に垂直なままになる
QUAT quatSlerp(const QUAT &a, const QUAT &b, double rate);
QUAT mtxToQuat(const MTX &a);			// 向きだけの行列から

#endif	// __MODELCONV_VECMATH_H__
