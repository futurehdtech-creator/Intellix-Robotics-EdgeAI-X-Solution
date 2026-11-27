# CMake init cache for eazyai/unit_test (cross/sysroot)

# Use the local toolchain file so the command line stays short.
if (DEFINED CMAKE_CURRENT_LIST_FILE)
	get_filename_component(_EAZYAI_INIT_CACHE_DIR "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
	set(CMAKE_TOOLCHAIN_FILE "${_EAZYAI_INIT_CACHE_DIR}/toolchain-aarch64.cmake" CACHE FILEPATH "")
else ()
	# Fallback: assume CMake is invoked from the repository root.
	set(CMAKE_TOOLCHAIN_FILE "unit_test/toolchain-aarch64.cmake" CACHE FILEPATH "")
endif ()

# Optional: set this to your cross toolchain 'bin' directory to force full compiler paths.
set(TOOLCHAIN_BIN_DIR "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/bin" CACHE PATH "")

set(EA_INC   "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include/libeazyai" CACHE PATH "")
set(EA_LIB   "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/lib/libeazyai.so" CACHE FILEPATH "")

set(EA_P_INC "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include/libeazyai-postprocess" CACHE PATH "")
set(EA_P_LIB "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/lib/libeazyai_postprocess.so" CACHE FILEPATH "")

# Lua (headers + shared library)
set(LUA_INCLUDE_DIR "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include" CACHE PATH "")
set(LUA_LIBRARY     "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/lib64/liblua.so" CACHE FILEPATH "")

set(EIGEN_INC "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include/eigen3" CACHE PATH "")

# Note: OpenCV_DIR is typically the directory containing OpenCVConfig.cmake.
set(OpenCV_DIR "/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include/opencv4" CACHE PATH "")
