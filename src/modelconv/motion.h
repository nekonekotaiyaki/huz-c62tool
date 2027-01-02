//--------------------------------------------------------------------------------------------------
// File		: motion.h
// Desc		: 動きを、軽く再生できる形にする
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_MOTION_H__
#define	__MODELCONV_MOTION_H__

#include "common.h"
#include "glb.h"
#include "model.h"
#include <string>
#include <vector>

#define	MOTION_RATE		(60)		// 時刻の単位。1秒が 60

// 回転のキー。次のキーとの間は、まっすぐ混ぜるだけ（長さを1に直さない）
struct ROTATEKEY {
	s32		time;
	s16		q[4];			// x y z w。32767 が 1.0
};
// 位置のキー
struct MOVEKEY {
	s32		time;
	s32		t[3];			// 1m が 65536
};
// ボーン1つの動き。動かないものは、キーが 0 個
struct MOTIONTRACK {
	s32						bone;
	std::vector<ROTATEKEY>	rotates;
	std::vector<MOVEKEY>	moves;
};

class Motion {
public:
	// model の姿勢に、animation を当てる。glb は、animation が入っているもの（モデルと別のファイルでもよい。ノードは名前で探す）
	bool build(const Model &model, Glb *glb, const GLBANIMATION &animation, double tolerance);

	std::string					name;
	s32							length;			// 1秒が MOTION_RATE
	std::vector<MOTIONTRACK>	tracks;
	s32							sampleCount;	// 間引く前の、キーの数
	s32							missing;		// 動きの側に見つからなかったボーン

private:
	void BuildRotate(MOTIONTRACK *track, const std::vector<QUAT> &samples, double limit);
	void BuildMove(MOTIONTRACK *track, const std::vector<VEC3> &samples, double limit);
};

#endif	// __MODELCONV_MOTION_H__
