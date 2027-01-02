//--------------------------------------------------------------------------------------------------
// File		: motion.cpp
// Desc		: 動きを、軽く再生できる形にする
//			: V810 の割り算は、掛け算の3倍かかる。平方根は、もっとかかる。なので、再生するときに要らないようにしておく
//			: ・キーの間の長さの逆数を、先に計算して、キーに入れる
//			: ・回転は、クォータニオンをまっすぐ混ぜるだけにする。長さが1より短くなって、形が少し縮むので、縮みも誤差として測って、大きくなる前にキーを打つ
//--------------------------------------------------------------------------------------------------
#include "motion.h"
#include <algorithm>
#include <map>
#include <math.h>
#include <stdio.h>

#define	QUAT_ONE		(32767.0)
#define	LENGTH_ONE		(65536.0)
#define	KEY_MAX			(0x7fff)

static ROTATEKEY MakeRotate(s32 time, const QUAT &q);
static double RotateError(const ROTATEKEY &a, const ROTATEKEY &b, s32 time, const QUAT &goal);

//--------------------------------------------------------------------------------------------------
// MakeRotate
// Desc		: 回転のキーを作る
// Param	: 時刻
//			: 向き
// Return	: キー
//--------------------------------------------------------------------------------------------------
static ROTATEKEY MakeRotate(s32 time, const QUAT &q)
{
	return { time, { (s16)floor(q.x * QUAT_ONE + 0.5), (s16)floor(q.y * QUAT_ONE + 0.5), (s16)floor(q.z * QUAT_ONE + 0.5), (s16)floor(q.w * QUAT_ONE + 0.5) } };
}
//--------------------------------------------------------------------------------------------------
// RotateError
// Desc		: 2つのキーの間をまっすぐ混ぜた向きと、本当の向きのずれ。長さが1の棒の先が、どれだけずれるか
// Param	: 前のキー
//			: 後ろのキー
//			: 時刻
//			: 本当の向き
// Return	: ずれ
//--------------------------------------------------------------------------------------------------
static double RotateError(const ROTATEKEY &a, const ROTATEKEY &b, s32 time, const QUAT &goal)
{
	double rate = (b.time > a.time) ? ((double)(time - a.time) / (b.time - a.time)) : 0.0;
	double q[4];
	for (s32 i = 0; i < 4; i++) {
		q[i] = (a.q[i] + (b.q[i] - a.q[i]) * rate) / QUAT_ONE;
	}
	// 再生するときと同じ式で、行列にする。長さを1に直していないので、縮みも出る
	const double m[3][3] = {
		{ 1 - 2 * (q[1] * q[1] + q[2] * q[2]), 2 * (q[0] * q[1] - q[2] * q[3]), 2 * (q[0] * q[2] + q[1] * q[3]) },
		{ 2 * (q[0] * q[1] + q[2] * q[3]), 1 - 2 * (q[0] * q[0] + q[2] * q[2]), 2 * (q[1] * q[2] - q[0] * q[3]) },
		{ 2 * (q[0] * q[2] - q[1] * q[3]), 2 * (q[1] * q[2] + q[0] * q[3]), 1 - 2 * (q[0] * q[0] + q[1] * q[1]) },
	};
	MTX g = mtxFromTRS({ 0, 0, 0 }, goal, { 1, 1, 1 });
	double worst = 0.0;
	for (s32 j = 0; j < 3; j++) {
		VEC3 d = { m[0][j] - g.m[0][j], m[1][j] - g.m[1][j], m[2][j] - g.m[2][j] };
		worst = std::max(worst, vecLength(d));
	}
	return (worst);
}
//--------------------------------------------------------------------------------------------------
// BuildRotate
// Desc		: 回転のキーを打つ。ずれが大きくならないところまで、できるだけ遠くへ飛ばす
// Param	: 出力先
//			: 1コマごとの向き
//			: ずれの上限（長さが1の棒の先で）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Motion::BuildRotate(MOTIONTRACK *track, const std::vector<QUAT> &samples, double limit)
{
	std::vector<ROTATEKEY> all;
	for (size_t i = 0; i < samples.size(); i++) {
		all.push_back(MakeRotate((s32)i, samples[i]));
	}
	size_t now = 0;
	track->rotates.push_back(all[0]);
	while (now + 1 < all.size()) {
		size_t next = now + 1;
		for (size_t to = now + 2; to < all.size(); to++) {
			double worst = 0.0;
			for (size_t i = now + 1; i < to; i++) {
				worst = std::max(worst, RotateError(all[now], all[to], (s32)i, samples[i]));
			}
			if (worst > limit) {
				break;
			}
			next = to;
		}
		track->rotates.push_back(all[next]);
		now = next;
	}
	// ずっと同じなら、キーは1つでいい
	double worst = 0.0;
	for (size_t i = 0; i < samples.size(); i++) {
		worst = std::max(worst, RotateError(all[0], all[0], 0, samples[i]));
	}
	if (worst <= limit) {
		track->rotates.resize(1);
	}
}
//--------------------------------------------------------------------------------------------------
// BuildMove
// Desc		: 位置のキーを打つ
// Param	: 出力先
//			: 1コマごとの位置
//			: ずれの上限（m）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Motion::BuildMove(MOTIONTRACK *track, const std::vector<VEC3> &samples, double limit)
{
	auto error = [&](size_t a, size_t b, size_t i) {
		double rate = (b > a) ? ((double)(i - a) / (b - a)) : 0.0;
		return (vecLength(vecSub(vecAdd(samples[a], vecScale(vecSub(samples[b], samples[a]), rate)), samples[i])));
	};
	auto add = [&](size_t i) {
		const VEC3 &t = samples[i];
		track->moves.push_back({ (s32)i, { (s32)floor(t.x * LENGTH_ONE + 0.5), (s32)floor(t.y * LENGTH_ONE + 0.5), (s32)floor(t.z * LENGTH_ONE + 0.5) } });
	};
	add(0);
	double still = 0.0;
	for (size_t i = 0; i < samples.size(); i++) {
		still = std::max(still, error(0, 0, i));
	}
	if (still <= limit) {
		return;
	}
	size_t now = 0;
	while (now + 1 < samples.size()) {
		size_t next = now + 1;
		for (size_t to = now + 2; to < samples.size(); to++) {
			double worst = 0.0;
			for (size_t i = now + 1; i < to; i++) {
				worst = std::max(worst, error(now, to, i));
			}
			if (worst > limit) {
				break;
			}
			next = to;
		}
		add(next);
		now = next;
	}
}
//--------------------------------------------------------------------------------------------------
// build
// Desc		: 動きを作る。1秒に MOTION_RATE 回の姿勢を求めてから、間引く
// Param	: モデル
//			: 動きが入っている glTF
//			: 動き
//			: ずれの上限（m。1つのボーンで、一番遠い頂点がずれてよい長さ）
// Return	: 作れれば true
//--------------------------------------------------------------------------------------------------
bool Motion::build(const Model &model, Glb *glb, const GLBANIMATION &animation, double tolerance)
{
	name = animation.name;
	length = (s32)floor(animation.length * MOTION_RATE + 0.5);
	sampleCount = 0;
	missing = 0;
	tracks.clear();
	if (length > KEY_MAX) {
		fprintf(stderr, "animation is too long: %s\n", name.c_str());
		return (false);
	}

	// 名前で、ボーンとノードを結び付ける
	std::map<std::string, s32> table;
	for (size_t i = 0; i < glb->nodes.size(); i++) {
		table.insert(std::make_pair(glb->nodes[i].name, (s32)i));
	}
	std::vector<s32> nodeOf;
	for (const MODELBONE &b : model.bones) {
		auto it = table.find(b.name);
		nodeOf.push_back((it == table.end()) ? -1 : it->second);
		missing += (it == table.end()) ? 1 : 0;
	}

	// 1コマごとの、親から見た姿勢
	std::vector<std::vector<QUAT> > rotates(model.bones.size());
	std::vector<std::vector<VEC3> > moves(model.bones.size());
	for (s32 frame = 0; frame <= length; frame++) {
		if (!glb->pose(animation, (double)frame / MOTION_RATE)) {
			return (false);
		}
		std::vector<MTX> world;
		for (size_t i = 0; i < model.bones.size(); i++) {
			const MODELBONE &b = model.bones[i];
			MTX parent = (b.parent >= 0) ? world[b.parent] : mtxIdentity();
			world.push_back((nodeOf[i] >= 0) ? mtxOrthonormal(glb->nodes[nodeOf[i]].world) : mtxMultiply(parent, b.local));
			MTX local = mtxMultiply(mtxInverse(parent), world[i]);
			QUAT q = mtxToQuat(local);
			if (frame > 0) {				// 前のコマと、近いほうの符号にそろえる。反対だと、遠回りになる
				const QUAT &last = rotates[i].back();
				if (last.x * q.x + last.y * q.y + last.z * q.z + last.w * q.w < 0.0) {
					q = { -q.x, -q.y, -q.z, -q.w };
				}
			}
			rotates[i].push_back(q);
			moves[i].push_back({ local.t[0], local.t[1], local.t[2] });
		}
	}

	for (size_t i = 0; i < model.bones.size(); i++) {
		const MODELBONE &b = model.bones[i];
		MOTIONTRACK track;
		track.bone = (s32)i;
		if (b.reach <= 0.0) {
			continue;						// 何も付いていない
		}
		BuildRotate(&track, rotates[i], tolerance / b.reach);
		BuildMove(&track, moves[i], tolerance);
		sampleCount += (length + 1) * 2;

		// 休みの姿勢のまま動かないなら、書かない
		VEC3 rest = { b.local.t[0], b.local.t[1], b.local.t[2] };
		if ((track.rotates.size() == 1) && (RotateError(track.rotates[0], track.rotates[0], 0, mtxToQuat(b.local)) <= tolerance / b.reach)) {
			track.rotates.clear();
		}
		if ((track.moves.size() == 1) && (vecLength(vecSub(moves[i][0], rest)) <= tolerance)) {
			track.moves.clear();
		}
		if (!track.rotates.empty() || !track.moves.empty()) {
			tracks.push_back(track);
		}
	}
	return (true);
}
