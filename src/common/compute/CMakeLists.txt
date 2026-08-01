# src/common/compute/CMakeLists.txt

# computeライブラリ 
add_library(compute STATIC
	compute.h
	compute.cpp
)

# パスを通す 
target_include_directories(compute PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

# リンク 
target_link_libraries(compute PRIVATE
	d3d11
	d3dcompiler_47
)


