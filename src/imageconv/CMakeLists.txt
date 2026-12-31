# src/imageconv/CMakeLists.txt

# 実行ファイル 
add_executable(imageconv
	main.cpp
	encoder.h
	encoder.cpp
	image.h
	image.cpp
	clut.h
	clut.cpp
	bmpreader.h
	bmpreader.cpp
	supenc.h
	supenc.cpp
	kingenc.h
	kingenc.cpp
	rainenc.h
	rainenc.cpp
	aurenc.h
	aurenc.cpp
	rpic_bitwriter.h
	rpic_bitwriter.cpp
	rpic_dct.h
	rpic_dct.cpp
	rpic_stage_dct.h
	rpic_stage_dct.cpp
	rpic_mcu.h
	rpic_mcu.cpp
	rpic_huffenc.h
	rpic_huffenc.cpp
	rpic_rle.h
	rpic_rle.cpp
	rpic_exporter.h
	rpic_exporter.cpp
	cmd_common.h
	cmd_common.cpp
	cmd_c6270.h
	cmd_c6270.cpp
	cmd_c6271.h
	cmd_c6271.cpp
	cmd_c6272.h
	cmd_c6272.cpp
	cmd_c6273.h
	cmd_c6273.cpp
)

target_include_directories(imageconv PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(imageconv PRIVATE
	argtable3
	colorquant
	compute
	huffman
)

# シェーダー 
add_shader(imageconv dct.csh DctCode)

