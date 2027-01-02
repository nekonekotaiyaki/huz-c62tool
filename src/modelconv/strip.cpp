//--------------------------------------------------------------------------------------------------
// File		: strip.cpp
// Desc		: 三角形を、帯（トライアングルストリップ）につなぐ
//			: 隣の三角形をたどって、行けるところまで伸ばす。行き止まりでは、頂点を1つ重ねて向きを変える（新しい帯を始めると、2つ余分にかかる）
//			: つなぎ方で長さが変わるので、始める順番を変えて何度も試して、一番短いものを使う。時間は、PC がいくらでもかければいい
//--------------------------------------------------------------------------------------------------
#include "strip.h"
#include <algorithm>
#include <map>
#include <random>

#define	TRIAL_COUNT		(48)		// 試す回数
#define	HEAD_COST		(1)			// 帯を1本増やすと、頂点のほかに、コマンドの先頭の語も増える

typedef std::pair<u32, u32>	EDGE;

class StripBuilder {
public:
	StripBuilder(const std::vector<u32> &triangles, s32 vertexMax);
	void build(std::vector<STRIP> *out, std::mt19937 *random);

private:
	s32 Find(u32 from, u32 to, const std::vector<s32> &mine) const;
	s32 CountFree(s32 triangle) const;
	void Run(STRIP *strip, std::vector<s32> *used, s32 triangle, s32 corner) const;

	const std::vector<u32>				&mTriangles;
	std::map<EDGE, std::vector<s32> >	mEdges;		// 辺（向き付き）→ 三角形
	std::vector<u8>						mIsUsed;
	s32									mVertexMax;
};

//--------------------------------------------------------------------------------------------------
// StripBuilder
// Desc		: コンストラクタ。辺から、三角形を引けるようにする
// Param	: 三角形
//			: 1本の頂点の上限
// Return	: なし
//--------------------------------------------------------------------------------------------------
StripBuilder::StripBuilder(const std::vector<u32> &triangles, s32 vertexMax) : mTriangles(triangles)
{
	mVertexMax = vertexMax;
	for (size_t i = 0; i + 2 < triangles.size(); i += 3) {
		for (s32 j = 0; j < 3; j++) {
			mEdges[EDGE(triangles[i + j], triangles[i + (j + 1) % 3])].push_back((s32)(i / 3));
		}
	}
}
//--------------------------------------------------------------------------------------------------
// CountFree
// Desc		: まだ使っていない隣の数。少ないほうから使うと、半端が残りにくい
// Param	: 三角形の番号
// Return	: 数
//--------------------------------------------------------------------------------------------------
s32 StripBuilder::CountFree(s32 triangle) const
{
	s32 count = 0;
	for (s32 j = 0; j < 3; j++) {
		auto it = mEdges.find(EDGE(mTriangles[triangle * 3 + (j + 1) % 3], mTriangles[triangle * 3 + j]));
		if (it == mEdges.end()) {
			continue;
		}
		for (s32 next : it->second) {
			count += (!mIsUsed[next] && (next != triangle)) ? 1 : 0;
		}
	}
	return (count);
}
//--------------------------------------------------------------------------------------------------
// Find
// Desc		: 辺を、この向きで持つ、まだ使っていない三角形を探す
// Param	: 辺の始まり
//			: 辺の終わり
//			: 今の帯で使ったもの
// Return	: 三角形の番号。なければ -1
//--------------------------------------------------------------------------------------------------
s32 StripBuilder::Find(u32 from, u32 to, const std::vector<s32> &mine) const
{
	auto it = mEdges.find(EDGE(from, to));
	if (it == mEdges.end()) {
		return (-1);
	}
	s32 best = -1;
	s32 bestFree = 0;
	for (s32 next : it->second) {
		if (mIsUsed[next] || (std::find(mine.begin(), mine.end(), next) != mine.end())) {
			continue;
		}
		s32 free = CountFree(next);
		if ((best < 0) || (free < bestFree)) {
			best = next;
			bestFree = free;
		}
	}
	return (best);
}
//--------------------------------------------------------------------------------------------------
// Run
// Desc		: 1枚から始めて、伸ばせるだけ伸ばす
// Param	: 帯の出力先
//			: 使った三角形の出力先
//			: 始める三角形
//			: 始める角（0〜2）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void StripBuilder::Run(STRIP *strip, std::vector<s32> *used, s32 triangle, s32 corner) const
{
	strip->clear();
	used->assign(1, triangle);
	for (s32 i = 0; i < 3; i++) {
		strip->push_back(mTriangles[triangle * 3 + (corner + i) % 3]);
	}
	for (;;) {
		size_t n = strip->size();
		u32 a = (*strip)[n - 3];
		u32 b = (*strip)[n - 2];
		u32 c = (*strip)[n - 1];
		bool isOdd = (n & 1) != 0;		// 次の三角形の番号（n - 2）が奇数。向きが入れ替わる

		// 最後の2つの辺から、そのまま続ける
		s32 next = isOdd ? Find(c, b, *used) : Find(b, c, *used);
		if (next >= 0) {
			if ((s32)n + 1 > mVertexMax) {
				return;
			}
		}
		else {
			// 頂点を重ねて、もう1つの辺（a と c）から続ける。a b c を a b a c にすると、形も向きも同じ
			next = isOdd ? Find(a, c, *used) : Find(c, a, *used);
			if ((next < 0) || ((s32)n + 2 > mVertexMax)) {
				return;
			}
			strip->insert(strip->end() - 1, a);
			b = a;
		}
		used->push_back(next);
		for (s32 i = 0; i < 3; i++) {
			u32 v = mTriangles[next * 3 + i];
			if ((v != b) && (v != c)) {
				strip->push_back(v);
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// build
// Desc		: 全部をつなぐ
// Param	: 出力先
//			: 乱数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void StripBuilder::build(std::vector<STRIP> *out, std::mt19937 *random)
{
	s32 count = (s32)(mTriangles.size() / 3);
	std::vector<s32> order(count);
	for (s32 i = 0; i < count; i++) {
		order[i] = i;
	}
	std::shuffle(order.begin(), order.end(), *random);
	mIsUsed.assign(count, 0);

	// 隣が少ないものから始める。数は変わっていくので、そのつど数え直す
	std::vector<std::vector<s32> > lists(4);
	for (s32 t : order) {
		lists[std::min(3, CountFree(t))].push_back(t);
	}
	s32 rest = count;
	while (rest > 0) {
		s32 start = -1;
		for (s32 i = 0; (i < 4) && (start < 0); i++) {
			while (!lists[i].empty()) {
				s32 t = lists[i].back();
				lists[i].pop_back();
				if (!mIsUsed[t]) {
					start = t;
					break;
				}
			}
		}

		STRIP best;
		std::vector<s32> bestUsed;
		double bestCost = 0.0;
		for (s32 corner = 0; corner < 3; corner++) {
			STRIP strip;
			std::vector<s32> used;
			Run(&strip, &used, start, corner);
			double cost = (double)(strip.size() + HEAD_COST) / used.size();
			if (best.empty() || (cost < bestCost)) {
				best = strip;
				bestUsed = used;
				bestCost = cost;
			}
		}
		for (s32 t : bestUsed) {
			mIsUsed[t] = 1;
		}
		rest -= (s32)bestUsed.size();

		// 隣が減った三角形を、並び直す
		for (s32 t : bestUsed) {
			for (s32 j = 0; j < 3; j++) {
				auto it = mEdges.find(EDGE(mTriangles[t * 3 + (j + 1) % 3], mTriangles[t * 3 + j]));
				if (it == mEdges.end()) {
					continue;
				}
				for (s32 next : it->second) {
					if (!mIsUsed[next]) {
						lists[std::min(3, CountFree(next))].push_back(next);
					}
				}
			}
		}
		out->push_back(best);
	}
}
//--------------------------------------------------------------------------------------------------
// stripBuild
// Desc		: 三角形を、帯につなぐ。何度か試して、一番短いものを使う。同じ入力なら、いつも同じ結果になる
// Param	: 出力先
//			: 三角形（頂点の番号が3つずつ。同じ番号を含まないこと）
//			: 1本の頂点の上限
// Return	: なし
//--------------------------------------------------------------------------------------------------
void stripBuild(std::vector<STRIP> *out, const std::vector<u32> &triangles, s32 vertexMax)
{
	std::mt19937 random(1);
	StripBuilder builder(triangles, vertexMax);
	size_t bestCost = 0;
	out->clear();
	if (triangles.empty()) {
		return;
	}
	for (s32 i = 0; i < TRIAL_COUNT; i++) {
		std::vector<STRIP> strips;
		builder.build(&strips, &random);
		size_t cost = strips.size() * HEAD_COST;
		for (const STRIP &s : strips) {
			cost += s.size();
		}
		if (out->empty() || (cost < bestCost)) {
			*out = strips;
			bestCost = cost;
		}
	}
}
