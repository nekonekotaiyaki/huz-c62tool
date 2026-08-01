# src/common/adp/CMakeLists.txt

# adpライブラリ 
add_library(adp STATIC
	adp_common.h
	adp_common.cpp
)

# パスを通す 
target_include_directories(adp PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

