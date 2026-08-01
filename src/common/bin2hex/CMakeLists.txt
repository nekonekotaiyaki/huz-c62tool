# src/common/bin2hex/CMakeLists.txt

# ファイル追加 
add_executable(bin2hex
	main.cpp
)

# パスを通す 
target_include_directories(bin2hex PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
)


