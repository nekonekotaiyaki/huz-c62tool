# src/common/huffman/CMakeLists.txt

# ハフマンテーブルジェネレータをビルドする 
add_subdirectory(huffdec_tbl_gen)

# テーブル生成  
set(HUFFDEC_TBL_CPP ${CMAKE_SOURCE_DIR}/src/common/huffman/huffdec_tbl.cpp)
add_custom_command(
	OUTPUT ${HUFFDEC_TBL_CPP}
	COMMAND huffdec_tbl_gen ${HUFFDEC_TBL_CPP}
	DEPENDS huffdec_tbl_gen
	COMMENT "generating huffdec_tbl.cpp..."
)

# ハフマンテーブル生成をターゲット化 
add_custom_target(gen_huffdec_tbl
	DEPENDS ${HUFFDEC_TBL_CPP}
)

# huffman用のファイル追加 
add_library(huffman STATIC
	huffman.h
	huffman.cpp
	huffenc_tbl.cpp
	${HUFFDEC_TBL_CPP}	# 生成後よ？ 
)

# 依存を定義 
add_dependencies(huffman gen_huffdec_tbl)

# パスを通す 
target_include_directories(huffman PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)


