# src/imageviewer/CMakeLists.txt

set(IDCT_CODE_TBL ${CMAKE_SOURCE_DIR}/src/imageviewer/idct_cs.tbl)
set(PACK_CODE_TBL ${CMAKE_SOURCE_DIR}/src/imageviewer/pack_cs.tbl)
set(IDCT_CODE_BIN ${CMAKE_SOURCE_DIR}/bin/idct_cs.bin)
set(PACK_CODE_BIN ${CMAKE_SOURCE_DIR}/bin/pack_cs.bin)

# IDctテーブル生成  
add_custom_command(
	OUTPUT ${IDCT_CODE_TBL}
	COMMAND bin2hex ${IDCT_CODE_TBL} "IDctCode" ${IDCT_CODE_BIN}
	DEPENDS bin2hex
	COMMENT "generating ${IDCT_CODE_TBL}..."
)
# Packテーブル生成  
add_custom_command(
	OUTPUT ${PACK_CODE_TBL}
	COMMAND bin2hex ${PACK_CODE_TBL} "PackCode" ${PACK_CODE_BIN}
	DEPENDS bin2hex
	COMMENT "generating ${PACK_CODE_TBL}..."
)

# bin2hexをターゲット化 
add_custom_target(generate_idct_shader_tables
	DEPENDS ${IDCT_CODE_TBL} ${PACK_CODE_TBL}
)

# SDL2
find_package(SDL2 REQUIRED)

# OpenAL
find_package(OpenAL REQUIRED)

# 実行ファイル 
set_source_files_properties(rpic_stage_idct.cpp PROPERTIES OBJECT_DEPENDS ${IDCT_CODE_TBL})
set_source_files_properties(rpic_stage_pack.cpp PROPERTIES OBJECT_DEPENDS ${PACK_CODE_TBL})
add_executable(imageviewer
	main.cpp
	viewer.h
	viewer.cpp
	d3dviewer.h
	d3dviewer.cpp
	imgviewer.h
	imgviewer.cpp
	apicviewer.h
	apicviewer.cpp
	rmpvviewer.h
	rmpvviewer.cpp
	mixviewer.h
	mixviewer.cpp
	decoder.h
	decoder.cpp
	supdec.h
	supdec.cpp
	raindec.h
	raindec.cpp
	kingdec.h
	kingdec.cpp
	aurdec.h
	aurdec.cpp
	rpic_idct.h
	rpic_idct.cpp
	rpic_stage_idct.h
	rpic_stage_idct.cpp
	rpic_stage_pack.h
	rpic_stage_pack.cpp
	rpic_dctmcu.h
	rpic_dctmcu.cpp
	rpic_huffdec.h
	rpic_huffdec.cpp
	rpic_bitreader.h
	rpic_bitreader.cpp
	rpic_rram.h
	rpic_rram.cpp
	apic_iccolor.h
	apic_iccolor.cpp
	adpcmdec.h
	adpcmdec.cpp
	adpcmchan.h
	adpcmchan.cpp
	streamresampler.h
	streamresampler.cpp
	${IDCT_CODE_TBL}
	${PACK_CODE_TBL}
)

target_include_directories(imageviewer PRIVATE
	$ENV{MINGW_PREFIX}/include
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_SOURCE_DIR}/src/common/adp
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(imageviewer PRIVATE
	SDL2::SDL2
	OpenAL::OpenAL
	samplerate
	compute
	huffman
	adp
)
add_dependencies(imageviewer generate_idct_shader_tables)


