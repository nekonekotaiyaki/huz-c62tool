//--------------------------------------------------------------------------------------------------
// File		: model.h
// Desc		: モデルを、HuC6273 で描ける形に組み直す
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_MODEL_H__
#define	__MODELCONV_MODEL_H__

#include "common.h"
#include "glb.h"
#include <array>
#include <map>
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

// 2つ以上のボーンにまたがる三角形の頂点のうち、部品とは別のボーンに付いているもの。再生する側が、CPU で動かす
struct JOINTVERTEX {
	s32					base;		// 部品のボーン。動かした後は、ここから見た座標にする
	s32					bone;		// 付いているボーン
	s16					words[6];	// bone から見た、x y z nx ny nz
	std::vector<s32>	places;		// 動かした後の x を書く所。jointParts のコマンドの列をつないだときの、何語目か
};

// 変換した結果の数
struct MODELSTAT {
	s32		triangles;			// 描く三角形
	s32		dropped;			// つぶれていて、捨てた三角形
	s32		joints;				// 2つ以上のボーンにまたがる三角形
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
	std::vector<MODELPART>		jointParts;		// またがる三角形。列には、休みの姿勢の座標が入っている
	std::vector<JOINTVERTEX>	jointVertices;	// base と bone が同じものは、続いている
	double						unit;		// 頂点の座標の 1.0 が、何 m か
	MODELSTAT					stat;
	s32							sourceBones;	// 減らす前のボーンの数
	double						reduceError;	// 減らしたことで、動いたときに頂点がずれる長さ（m。面積で重みを付けた平均の、一番悪いコマ）

private:
	struct VERTEX {
		VEC3	pos;			// 休みの姿勢での、全体の中の場所
		VEC3	nor;
		double	uv[2];
		s32		bone;			// この頂点を動かすボーン
	};
	struct GROUP {				// 同じボーンと材質の三角形。頂点は3つずつ
		s32					bone;
		s32					material;
		bool				isJoint;	// 別のボーンに付いている頂点がある
		std::vector<VERTEX>	vertices;
	};

	void BuildBones(const Glb &glb);
	void BuildGroups(const Glb &glb);
	void AddPrimitive(const Glb &glb, const GLBNODE &node, const GLBPRIMITIVE &prim, s32 nodeIndex);
	void AddTriangle(s32 material, const VERTEX *vertices);
	s32 FindBone(const VEC3 &pos, s32 bone);
	void CalcReach();
	void ReduceBones(s32 boneMax, const std::vector<std::string> &keeps, const GLBLIST &motions);
	void BuildPart(const Glb &glb, const GROUP &group);
	void DivideJoints();
	double GetPathLength(s32 a, s32 b) const;
	void CalcUnit();

	std::vector<s32>	mBoneOf;			// ノードの番号 → ボーンの番号。なければ -1
	std::vector<GROUP>	mGroups;
	std::map<std::array<s64, 3>, s32>	mBoneAt;		// 場所 → そこの頂点を動かすボーン
	std::map<std::array<s16, 8>, std::vector<s32> >	mPlaces;	// 部品のボーン、付いているボーン、座標、法線 → 書く所
	s32									mJointWords;	// またがる三角形の、コマンドの列の長さ
};

#endif	// __MODELCONV_MODEL_H__
