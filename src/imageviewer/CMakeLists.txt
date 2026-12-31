# src/imageviewer/CMakeLists.txt

# SDL2
find_package(SDL2 REQUIRED)

# 実行ファイル 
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
)

target_include_directories(imageviewer PRIVATE
	$ENV{MINGW_PREFIX}/include
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_SOURCE_DIR}/src/common/adp
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(imageviewer PRIVATE
	SDL2::SDL2-static
	samplerate
	compute
	d3dcompiler_47
	huffman
	adp
)

# シェーダー 
add_shader(imageviewer idct.csh IDctCode)
add_shader(imageviewer pack.csh PackCode)


