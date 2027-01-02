//--------------------------------------------------------------------------------------------------
// File		: model.h
// Desc		: モデルを、HuC6273 で描ける形に組み直す
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_MODEL_H__
#define	__MODELCONV_MODEL_H__

#include "common.h"
#include "glb.h"
#include <string>
#include <vector>

// ボーン。親は、必ず自分より前にある
struct MODELBONE {
	std::string	name;
	s32			parent;			// なければ -1
	MTX			local;			// 親から見た、向きと位置（休みの姿勢）
	MTX			world;
	double		reach;			// このボーンを回したときに動く、一番遠い頂点までの長さ（休みの姿勢で測る）
};

// 材質
struct MODELMATERIAL {
	std::string	name;
	s32			image;			// 絵の番号。なければ -1
	double		color[4];
};

// 1つのボーンに付いて動く、1つの材質の形。HuC6273 のコマンドの列（マクロ）になっている
struct MODELPART {
	s32					bone;
	s32					material;
	std::vector<u16>	commands;
};

// 変換した結果の数
struct MODELSTAT {
	s32		triangles;			// 描く三角形
	s32		dropped;			// つぶれていて、捨てた三角形
	s32		shared;				// 2つ以上のボーンにまたがる三角形
	s32		strips;
	s32		vertices;			// 帯にしたときの頂点
	s32		outUV;				// 絵の外を指していて、端に寄せた頂点
};

// 動きの入っている glTF。モデルと同じファイルでもよい
typedef std::vector<Glb *>	GLBLIST;

class Model {
public:
	// boneMax が 0 でなければ、ボーンをその数まで減らす。減らすボーンは、motions の中の動きを見て選ぶ。keeps の名前のボーンは残す
	bool build(Glb *glb, s32 boneMax, const std::vector<std::string> &keeps, const GLBLIST &motions);

	std::vector<MODELBONE>		bones;
	std::vector<MODELMATERIAL>	materials;
	std::vector<MODELPART>		parts;
	double						unit;		// 頂点の座標の 1.0 が、何 m か
	MODELSTAT					stat;
	s32							sourceBones;	// 減らす前のボーンの数
	double						reduceError;	// 減らしたことで、動いたときに頂点がずれる長さ（m。面積で重みを付けた平均の、一番悪いコマ）

private:
	struct VERTEX {
		VEC3	pos;			// 休みの姿勢での、全体の中の場所
		VEC3	nor;
		double	uv[2];
	};
	struct GROUP {				// 同じボーンと材質の三角形。頂点は3つずつ
		s32					bone;
		s32					material;
		std::vector<VERTEX>	vertices;
	};

	void BuildBones(const Glb &glb);
	void BuildGroups(const Glb &glb);
	void AddPrimitive(const Glb &glb, const GLBNODE &node, const GLBPRIMITIVE &prim, s32 nodeIndex);
	void AddTriangle(s32 bone, s32 material, const VERTEX *vertices);
	void CalcReach();
	void ReduceBones(s32 boneMax, const std::vector<std::string> &keeps, const GLBLIST &motions);
	void BuildPart(const Glb &glb, const GROUP &group);

	std::vector<s32>	mBoneOf;			// ノードの番号 → ボーンの番号。なければ -1
	std::vector<GROUP>	mGroups;
};

#endif	// __MODELCONV_MODEL_H__
