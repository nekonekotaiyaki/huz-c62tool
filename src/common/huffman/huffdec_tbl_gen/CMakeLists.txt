# src/common/huffman/huffdec_tbl_gen/CMakeLists.txt

# ファイル追加 
add_executable(huffdec_tbl_gen
	main.cpp
	${CMAKE_SOURCE_DIR}/src/common/huffman/huffenc_tbl.cpp
)

# パスを通す 
target_include_directories(huffdec_tbl_gen PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_SOURCE_DIR}/src/common/huffman
	${CMAKE_CURRENT_SOURCE_DIR}
)


