# src/common/argtable3/CMakeLists.txt

# argtable3ライブラリ 
add_library(argtable3 STATIC
	argtable3.h
	argtable3.c
)

# パスを通す 
target_include_directories(argtable3 PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)


