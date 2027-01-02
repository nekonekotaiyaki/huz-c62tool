//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: モデル変換ツール。glTF（.glb）を、HuC6273 で描ける形（.amdl）にする
//--------------------------------------------------------------------------------------------------
#include "argtable3/argtable3.h"
#include "common.h"
#include "glb.h"
#include "model.h"
#include "output.h"
#include <stdio.h>

#define	APP_NAME		("modelconv")
#define	APP_VERSION		("0.01")
#define	ERROR_MAX		(20)

static std::string GetBaseName(const char *filename);
static void PrintResult(const Glb &glb, const Model &model);

//--------------------------------------------------------------------------------------------------
// GetBaseName
// Desc		: 拡張子を取る
// Param	: ファイル名
// Return	: 拡張子のない名前
//--------------------------------------------------------------------------------------------------
static std::string GetBaseName(const char *filename)
{
	std::string name = filename;
	size_t dot = name.rfind('.');
	size_t slash = name.find_last_of("/\\");
	if ((dot != std::string::npos) && ((slash == std::string::npos) || (dot > slash))) {
		name.erase(dot);
	}
	return (name);
}
//--------------------------------------------------------------------------------------------------
// PrintResult
// Desc		: 変換した結果の数を出す
// Param	: 読んだ glTF
//			: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PrintResult(const Glb &glb, const Model &model)
{
	const MODELSTAT &s = model.stat;
	size_t words = 0;
	for (const MODELPART &p : model.parts) {
		words += p.commands.size();
	}
	printf("  bones %d, materials %d, images %d, parts %d\n",
		(int)model.bones.size(), (int)model.materials.size(), (int)glb.images.size(), (int)model.parts.size());
	printf("  triangles %d, strips %d, vertices %d (list: %d, %.2f per triangle)\n",
		s.triangles, s.strips, s.vertices, s.triangles * 3, (double)s.vertices / s.triangles);
	printf("  commands %d bytes, 1.0 = %.4f m\n", (int)(words * 2), model.unit);
	for (size_t i = 0; i < model.materials.size(); i++) {
		const MODELMATERIAL &m = model.materials[i];
		printf("  material %d: %s", (int)i, m.name.empty() ? "(no name)" : m.name.c_str());
		if (m.image >= 0) {
			printf(", image %d (%dx%d)", m.image, glb.images[m.image].width, glb.images[m.image].height);
		}
		printf("\n");
	}
	if (s.shared > 0) {
		printf("  %d triangles are shared by two or more bones. Gaps may open there when it moves.\n", s.shared);
	}
	if (s.dropped > 0) {
		printf("  %d triangles have no area and were removed.\n", s.dropped);
	}
	if (s.outUV > 0) {
		printf("  warning: %d UVs are out of the picture and were clamped. Repeated textures are not supported.\n", s.outUV);
	}
	for (const GLBIMAGE &image : glb.images) {
		if ((image.width > 256) || (image.height > 256)) {
			printf("  warning: image %d is %dx%d. HuC6273 can use up to 256x256.\n", (int)(&image - glb.images.data()), image.width, image.height);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ
// Param	: 引数の数
//			: 引数
// Return	: 0=成功
//			: -1=失敗
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_str *output = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_file *input = arg_file1(NULL, NULL, "<file.glb>", "input model (glTF 2.0 binary)");
	struct arg_end *end = arg_end(ERROR_MAX);
	void *table[] = { output, help, input, end };
	int result = -1;

	int errors = arg_parse(argc, argv, table);
	if ((help->count > 0) || (argc < 2)) {
		printf("%s %s\n\nUsage: %s", APP_NAME, APP_VERSION, APP_NAME);
		arg_print_syntax(stdout, table, "\n");
		arg_print_glossary(stdout, table, "  %-25s %s\n");
		result = 0;
	}
	else if (errors > 0) {
		arg_print_errors(stderr, end, APP_NAME);
		fprintf(stderr, "Try '%s --help' for more information.\n", APP_NAME);
	}
	else {
		std::string base = (output->count > 0) ? std::string(output->sval[0]) : GetBaseName(input->filename[0]);
		Glb glb;
		Model model;
		if (glb.load(input->filename[0]) && model.build(glb) && outputModel(model, base) && outputImages(glb, base)) {
			PrintResult(glb, model);
			result = 0;
		}
	}
	arg_freetable(table, sizeof(table) / sizeof(table[0]));
	return (result);
}
