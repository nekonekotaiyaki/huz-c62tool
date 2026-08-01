//--------------------------------------------------------------------------------------------------
// File		: cmd_c6273.cpp
// Desc		: c6273コマンド 
//--------------------------------------------------------------------------------------------------
#include "cmd_c6273.h"
#include "cmd_common.h"
#include "c62img.h"
#include "aurenc.h"
#include <stdio.h>
#include <string.h>

extern "C" {
#include "argtable3/argtable3.h"
}

// imageconv c6273 --mode=[i6c3|i5c4|i4c5|i3c6|index] [--clut] files...

int cmd_c6273(int argc, char *argv[])
{
	struct arg_str *mode = arg_str0(NULL, "mode", "<i6c3|i5c4|i4c5|i3c6|index>", "palette mode (default: i6c3)");
	struct arg_lit *clut = arg_lit0(NULL, "clut", "output clut file");
	struct arg_lit *packet = arg_lit0(NULL, "packet", "output packet file");
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_str *infiles = arg_strn(NULL, NULL,  "<file>", 1, MAXFILES, "input bmp files");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_end *end	 = arg_end(10);
	void *argtable[] = { mode, clut, packet, outfile, infiles, help, end };

	// デフォルト 
	mode->sval[0] = "i6c3"; // default

	int nerrors = arg_parse(argc, argv, argtable);

	if (help->count > 0) {
		printf("Usage: imageconv c6273");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, "imageconv c6273");
		fprintf(stderr, "Try 'imageconv c6273 --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --mode パース
	struct {
		const char *name;
		s32 type;
	} modeTbl[] = {
		{ "i6c3",  APIC_CMODE_I6C3  },
		{ "i5c4",  APIC_CMODE_I5C4  },
		{ "i4c5",  APIC_CMODE_I4C5  },
		{ "i3c6",  APIC_CMODE_I3C6  },
		{ "index", APIC_CMODE_INDEX },
	};
	s32 modeVal = -1;
	for (s32 i = 0; i < 5; i++) {
		if (strcmp(mode->sval[0], modeTbl[i].name) == 0) {
			modeVal = modeTbl[i].type;
			break;
		}
	}
	if (modeVal < 0) {
		fprintf(stderr, "c6273: --mode must be i6c3, i5c4, i4c5, i3c6 or index\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return -1;
	}

	bool outputClut = (clut->count > 0);
	bool outputPacket = (packet->count > 0);

	std::vector<std::string> inputs;
	std::vector<std::string> outputs;
	if (CollectInputFiles(infiles->sval, infiles->count, inputs) < 0) {
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}
	if (outfile->count > 0) {
		outputs.push_back(outfile->sval[0]);
	}
	BuildOutputFiles(inputs, outputs);

	s32 err = 0;
	AuroraEncoder enc(C62IMG_TYPE_APIC, outputClut, outputPacket, modeVal);
	for (int i = 0; i < (int)inputs.size(); i++) {
		Image *image = nullptr;
		Clut  *clut_data = nullptr;
		if (LoadBmp(inputs[i].c_str(), &image, &clut_data) < 0) {
			err++;
			continue;
		}
		if (enc.exec(image, clut_data, outputs[i].c_str()) < 0) {
			err++;
		}
		delete image;
		if (clut_data) {
			delete clut_data;
		}
	}

	arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
	return ((err == 0) ? 0 : -1);
}
