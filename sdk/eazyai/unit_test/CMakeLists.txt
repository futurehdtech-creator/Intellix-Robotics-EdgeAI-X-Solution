###############################################################################
 # ambarella/packages/eazyai/CMakeLists.txt
 #
 # History:
 #  2022/08/23 - [Junshuai ZHU] create this file
 #
 # Copyright (c) 2022 Ambarella International LP
 #
 # This file and its contents ( "Software" ) are protected by intellectual
 # property rights including, without limitation, U.S. and/or foreign
 # copyrights. This Software is also the confidential and proprietary
 # information of Ambarella International LP and its licensors. You may not use, reproduce,
 # disclose, distribute, modify, or otherwise prepare derivative works of this
 # Software or any portion thereof except pursuant to a signed license agreement
 # or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
 # In the absence of such an agreement, you agree to promptly notify and return
 # this Software to Ambarella International LP.
 #
 # This file includes sample code and is only for internal testing and evaluation.  If you
 # distribute this sample code (whether in source, object, or binary code form), it will be
 # without any warranty or indemnity protection from Ambarella International LP or its affiliates.
 #
 # THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 # INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
 # MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 # IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
 # INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 # (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 # LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
 # INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 # CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 # ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 # POSSIBILITY OF SUCH DAMAGE.
 #
##############################################################################

cmake_minimum_required (VERSION 3.0)
set(PROJECT_NAME test_eazyai)
project(${PROJECT_NAME})
set(CMAKE_BUILD_TYPE "RELEASE")
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -Wall -fPIC -g -ggdb -std=gnu++11 -fvisibility=hidden -fsanitize=address")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -Wall -fPIC -std=gnu++11 -fvisibility=hidden")

if (EA_INC)
	set(EA_INC_PATH ${EA_INC})
else ()
	set(EA_INC_PATH ${PROJECT_SOURCE_DIR}/../inc)
endif ()
include_directories(${EA_INC_PATH})
if (NOT EXISTS ${EA_INC_PATH})
	message(FATAL_ERROR "EA_INC path ${EA_INC_PATH} doesn't exist.")
endif ()
message(STATUS "EA_INC: ${EA_INC_PATH}")

if (EA_LIB)
	set(EA_LIB_PATH ${EA_LIB})
else ()
	set(EA_LIB_PATH ${PROJECT_SOURCE_DIR}/../build/libeazyai.so)
endif ()
if (NOT EXISTS ${EA_LIB_PATH})
	message(FATAL_ERROR "EA_LIB path ${EA_LIB_PATH} doesn't exist.")
endif ()
message(STATUS "EA_LIB: ${EA_LIB_PATH}")

if (EA_P_INC)
	set(EA_P_INC_PATH ${EA_P_INC})
else ()
	set(EA_P_INC_PATH ${PROJECT_SOURCE_DIR}/../inc)
endif ()
include_directories(${EA_P_INC_PATH})
if (NOT EXISTS ${EA_P_INC_PATH})
	message(FATAL_ERROR "EA_P_INC path ${EA_P_INC_PATH} doesn't exist.")
endif ()
message(STATUS "EA_P_INC: ${EA_P_INC_PATH}")

if (EA_P_LIB)
	set(EA_P_LIB_PATH ${EA_P_LIB})
else ()
	set(EA_P_LIB_PATH ${PROJECT_SOURCE_DIR}/../build/libeazyai_postprocess.so)
endif ()
if (NOT EXISTS ${EA_P_LIB_PATH})
	message(FATAL_ERROR "EA_P_LIB path ${EA_P_LIB_PATH} doesn't exist.")
endif ()
message(STATUS "EA_P_LIB: ${EA_P_LIB_PATH}")

if (LUA_INC)
	set(LUA_INC_PATH ${LUA_INC})
elseif (LUA_INCLUDE_DIR)
	set(LUA_INC_PATH ${LUA_INCLUDE_DIR})
else ()
	set(LUA_INC_PATH ${PROJECT_SOURCE_DIR}/3rd_party/lua-5.4.4/src)
endif ()

if (LUA_LIBRARY)
	set(LUA_LIB_PATH ${LUA_LIBRARY})
elseif (LUA_LIB)
	set(LUA_LIB_PATH ${LUA_LIB})
else ()
	set(LUA_LIB_PATH ${LUA_INC_PATH}/liblua.a)
endif ()

if (NOT (EXISTS ${LUA_INC_PATH}/lua.h AND
	EXISTS ${LUA_INC_PATH}/lualib.h AND
	EXISTS ${LUA_INC_PATH}/lauxlib.h))
	message(FATAL_ERROR "Please install lua headers. For more info, user could refer to ${PROJECT_SOURCE_DIR}/3rd_party/readme.sh")
endif ()
if (NOT EXISTS ${LUA_LIB_PATH})
	message(FATAL_ERROR "Please install lua library. For more info, user could refer to ${PROJECT_SOURCE_DIR}/3rd_party/readme.sh")
endif ()
message(STATUS "LUA_INC: ${LUA_INC_PATH}")
message(STATUS "LUA_LIB: ${LUA_LIB_PATH}")

if (EIGEN_INC)
	set(EIGEN_INC_PATH ${EIGEN_INC})
else ()
	set(EIGEN_INC_PATH ${PROJECT_SOURCE_DIR}/3rd_party/eigen-3.4.0)
endif ()
if (NOT (EXISTS ${EIGEN_INC_PATH}/Eigen/Cholesky AND
	EXISTS ${EIGEN_INC_PATH}/Eigen/Core))
	message(FATAL_ERROR "Please download Eigen library. For more info, user could refer to ${PROJECT_SOURCE_DIR}/3rd_party/readme.sh")
endif ()
message(STATUS "EIGEN_INC: ${EIGEN_INC_PATH}")

# Compile libeazyai_arm_postprocess
set(EAZYAI_ARM_POSTPROCESS_LIB_NAME eazyai_arm_postprocess)
set(NN_ARM_TASK_HEADER_DIR ${PROJECT_SOURCE_DIR}/nn_arm_task)
set(EAZYAI_ARM_POSTPROCESS_INC
	${EIGEN_INC_PATH}
	${LUA_INC_PATH}
    ${EA_P_INC_PATH}
	${NN_ARM_TASK_HEADER_DIR}
	${NN_ARM_TASK_HEADER_DIR}/bisenet
	${NN_ARM_TASK_HEADER_DIR}/centernet
	${NN_ARM_TASK_HEADER_DIR}/common
	${NN_ARM_TASK_HEADER_DIR}/deeplabv3
	${NN_ARM_TASK_HEADER_DIR}/depth_anything
	${NN_ARM_TASK_HEADER_DIR}/face/fd_blur
	${NN_ARM_TASK_HEADER_DIR}/face/lffd
	${NN_ARM_TASK_HEADER_DIR}/face/retinaface
	${NN_ARM_TASK_HEADER_DIR}/fairmot
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/inc/
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/thirdparty/
	${NN_ARM_TASK_HEADER_DIR}/hfnet
	${NN_ARM_TASK_HEADER_DIR}/mobilenetv2_nv12
	${NN_ARM_TASK_HEADER_DIR}/opennet
	${NN_ARM_TASK_HEADER_DIR}/save_cvflow_out_to_file
	${NN_ARM_TASK_HEADER_DIR}/ssd
	${NN_ARM_TASK_HEADER_DIR}/yolo_det_common
	${NN_ARM_TASK_HEADER_DIR}/yolov6
	${NN_ARM_TASK_HEADER_DIR}/yolox
	${NN_ARM_TASK_HEADER_DIR}/yolov8
	${NN_ARM_TASK_HEADER_DIR}/yolov10
	${NN_ARM_TASK_HEADER_DIR}/yolop
	${NN_ARM_TASK_HEADER_DIR}/u2net
	${NN_ARM_TASK_HEADER_DIR}/fastsam
	${NN_ARM_TASK_HEADER_DIR}/classification
	${NN_ARM_TASK_HEADER_DIR}/rt_detr
	${NN_ARM_TASK_HEADER_DIR}/yolo11)

set(EAZYAI_ARM_POSTPROCESS_SRC
	${NN_ARM_TASK_HEADER_DIR}/nn_arm.c
	${NN_ARM_TASK_HEADER_DIR}/bisenet/bisenet.cpp
	${NN_ARM_TASK_HEADER_DIR}/centernet/centernet.c
	${NN_ARM_TASK_HEADER_DIR}/common/nn_arm_show_result.cpp
	${NN_ARM_TASK_HEADER_DIR}/common/nn_lua.c
	${NN_ARM_TASK_HEADER_DIR}/deeplabv3/deeplabv3.c
	${NN_ARM_TASK_HEADER_DIR}/depth_anything/depth_anything.cpp
	${NN_ARM_TASK_HEADER_DIR}/face/fd_blur/fgfd.c
	${NN_ARM_TASK_HEADER_DIR}/face/lffd/lffd.c
	${NN_ARM_TASK_HEADER_DIR}/face/retinaface/retinaface.c
	${NN_ARM_TASK_HEADER_DIR}/fairmot/fairmot.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/src/hungarian_wrap.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/src/kalman_filter.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/src/mot.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/src/multi_tracker.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/src/s_track.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/src/tracking_log.cpp
	${NN_ARM_TASK_HEADER_DIR}/fairmot/multi_tracking/thirdparty/Hungarian.cpp
	${NN_ARM_TASK_HEADER_DIR}/hfnet/hfnet.cpp
	${NN_ARM_TASK_HEADER_DIR}/mobilenetv2_nv12/mobilenetv2_nv12.c
	${NN_ARM_TASK_HEADER_DIR}/opennet/opennet.c
	${NN_ARM_TASK_HEADER_DIR}/save_cvflow_out_to_file/save_cvflow_out_to_file.c
	${NN_ARM_TASK_HEADER_DIR}/ssd/ssd.c
	${NN_ARM_TASK_HEADER_DIR}/yolo_det_common/yolo_det_common.c
	${NN_ARM_TASK_HEADER_DIR}/yolov6/yolov6.c
	${NN_ARM_TASK_HEADER_DIR}/yolox/yolox.c
	${NN_ARM_TASK_HEADER_DIR}/yolov8/yolov8_det.c
	${NN_ARM_TASK_HEADER_DIR}/yolov8/yolov8_seg.cpp
	${NN_ARM_TASK_HEADER_DIR}/yolov10/yolov10.c
	${NN_ARM_TASK_HEADER_DIR}/yolop/yolop.cpp
	${NN_ARM_TASK_HEADER_DIR}/u2net/u2net.cpp
	${NN_ARM_TASK_HEADER_DIR}/fastsam/fastsam.cpp
	${NN_ARM_TASK_HEADER_DIR}/classification/classification.c
	${NN_ARM_TASK_HEADER_DIR}/rt_detr/rt_detr.c
	${NN_ARM_TASK_HEADER_DIR}/yolo11/yolo11_seg.cpp
	${NN_ARM_TASK_HEADER_DIR}/yolo11/yolo11_det.c)

set(QRCODE_OPENCV_VERSION 3.4.3)
if (USE_OPENCV_VERSION)
	message(STATUS "Searching OpenCV ${USE_OPENCV_VERSION}")
	find_package(OpenCV ${USE_OPENCV_VERSION} REQUIRED)
else ()
	find_package(OpenCV REQUIRED)
endif ()
message(STATUS "OPENCV version ${OpenCV_VERSION}")
message(STATUS "OPENCV include ${OpenCV_INCLUDE_DIRS}")

get_filename_component(EA_LIB_DIR ${EA_LIB_PATH} DIRECTORY)
find_library(EA_UTILS_LIB NAMES eazyai_utils PATHS ${EA_LIB_DIR} NO_DEFAULT_PATH)
find_library(EA_COMM_LIB NAMES eazyai_comm PATHS ${EA_LIB_DIR} NO_DEFAULT_PATH)
find_library(EA_NNCTRL_LIB NAMES nnctrl PATHS ${EA_LIB_DIR} NO_DEFAULT_PATH)
find_library(EA_CAVALRY_MEM_LIB NAMES cavalry_mem PATHS ${EA_LIB_DIR} NO_DEFAULT_PATH)
find_library(EA_VPROC_LIB NAMES vproc PATHS ${EA_LIB_DIR} NO_DEFAULT_PATH)

set(EAZYAI_EXTRA_LIBS)
if (EA_UTILS_LIB)
	list(APPEND EAZYAI_EXTRA_LIBS ${EA_UTILS_LIB})
endif ()
if (EA_COMM_LIB)
	list(APPEND EAZYAI_EXTRA_LIBS ${EA_COMM_LIB})
endif ()
if (EA_NNCTRL_LIB)
	list(APPEND EAZYAI_EXTRA_LIBS ${EA_NNCTRL_LIB})
endif ()
if (EA_CAVALRY_MEM_LIB)
	list(APPEND EAZYAI_EXTRA_LIBS ${EA_CAVALRY_MEM_LIB})
endif ()
if (EA_VPROC_LIB)
	list(APPEND EAZYAI_EXTRA_LIBS ${EA_VPROC_LIB})
endif ()
message(STATUS "EAZYAI_EXTRA_LIBS: ${EAZYAI_EXTRA_LIBS}")

find_library(OPENCV_PROTOBUF_LIB NAMES protobuf)
find_library(OPENCV_TBB_LIB NAMES tbb)
find_library(OPENCV_PNG_LIB NAMES png16 png)
find_library(OPENCV_JPEG_LIB NAMES jpeg)
find_library(OPENCV_Z_LIB NAMES z)
find_library(OPENCV_ABSL_LOG_INTERNAL_MESSAGE_LIB NAMES absl_log_internal_message)
find_library(OPENCV_ABSL_LOG_INTERNAL_NULLGUARD_LIB NAMES absl_log_internal_nullguard)
find_library(OPENCV_ABSL_HASH_LIB NAMES absl_hash)
find_library(OPENCV_ABSL_SPINLOCK_WAIT_LIB NAMES absl_spinlock_wait)

set(OPENCV_EXTRA_LIBS)
if (OPENCV_PROTOBUF_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_PROTOBUF_LIB})
endif ()
if (OPENCV_TBB_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_TBB_LIB})
endif ()
if (OPENCV_PNG_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_PNG_LIB})
endif ()
if (OPENCV_JPEG_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_JPEG_LIB})
endif ()
if (OPENCV_Z_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_Z_LIB})
endif ()
if (OPENCV_ABSL_LOG_INTERNAL_MESSAGE_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_ABSL_LOG_INTERNAL_MESSAGE_LIB})
endif ()
if (OPENCV_ABSL_LOG_INTERNAL_NULLGUARD_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_ABSL_LOG_INTERNAL_NULLGUARD_LIB})
endif ()
if (OPENCV_ABSL_HASH_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_ABSL_HASH_LIB})
endif ()
if (OPENCV_ABSL_SPINLOCK_WAIT_LIB)
	list(APPEND OPENCV_EXTRA_LIBS ${OPENCV_ABSL_SPINLOCK_WAIT_LIB})
endif ()
message(STATUS "OPENCV_EXTRA_LIBS: ${OPENCV_EXTRA_LIBS}")

if (${QRCODE_OPENCV_VERSION} VERSION_LESS ${OpenCV_VERSION}
	OR ${QRCODE_OPENCV_VERSION} VERSION_EQUAL ${OpenCV_VERSION})
	message(STATUS "Found OpenCV version higher than ${QRCODE_OPENCV_VERSION}. QRCODE Enabled.")
	add_definitions(-DBUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_QRCODE)
	list(APPEND EAZYAI_ARM_POSTPROCESS_INC ${NN_ARM_TASK_HEADER_DIR}/qrcode)
	list(APPEND EAZYAI_ARM_POSTPROCESS_SRC ${NN_ARM_TASK_HEADER_DIR}/qrcode/qrcode.cpp)
else ()
	message(STATUS "Found OpenCV version lower than ${QRCODE_OPENCV_VERSION}. QRCODE Disabled.")
endif ()

add_library(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} SHARED ${EAZYAI_ARM_POSTPROCESS_SRC})
target_link_libraries(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} ${EA_LIB_PATH})
target_link_libraries(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} ${EA_P_LIB_PATH})
target_include_directories(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} PRIVATE ${EAZYAI_ARM_POSTPROCESS_INC})
target_link_libraries(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} ${LUA_LIB_PATH})
target_link_libraries(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} ${EAZYAI_EXTRA_LIBS})
set_target_properties(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} PROPERTIES LINKER_LANGUAGE CXX)
if (NOT DISABLE_OPENCV)  # Use "cmake -DDISABLE_OPENCV=Y .." to disable opencv related functions
	add_definitions(-DBUILD_AMBARELLA_EAZYAI_PACKAGE_OPENCV_SUPPORT)
	target_link_libraries(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} opencv_core;opencv_imgproc;opencv_imgcodecs;opencv_objdetect)
	target_link_libraries(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} ${OPENCV_EXTRA_LIBS})
endif ()

# Compile executable test_eazyai
aux_source_directory(${PROJECT_SOURCE_DIR}/nn_input EAZYAI_UNIT_TEST_NN_INPUT_SRC)
set(EAZYAI_UNIT_TEST_SRC ${EAZYAI_UNIT_TEST_NN_INPUT_SRC}
	${PROJECT_SOURCE_DIR}/nn_inference/nn_inference.c
	${PROJECT_SOURCE_DIR}/nn_preprocess/nn_preprocess.c
	${PROJECT_SOURCE_DIR}/nn_postprocess/nn_postprocess.c
	${PROJECT_SOURCE_DIR}/nn_show_results/nn_show_results.c
	${PROJECT_SOURCE_DIR}/utils/params_parser.c
	${PROJECT_SOURCE_DIR}/utils/file_parser.c
	${PROJECT_SOURCE_DIR}/utils/test_eazyai_params.c
	${PROJECT_SOURCE_DIR}/utils/utils.c test_eazyai.c)

add_executable(${PROJECT_NAME} ${EAZYAI_UNIT_TEST_SRC})
target_include_directories(${PROJECT_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/nn_inference
	${NN_ARM_TASK_HEADER_DIR} ${PROJECT_SOURCE_DIR}/nn_preprocess
	${PROJECT_SOURCE_DIR}/nn_postprocess ${PROJECT_SOURCE_DIR}/nn_show_results
	${PROJECT_SOURCE_DIR}/utils ${PROJECT_SOURCE_DIR}/nn_input ${PROJECT_SOURCE_DIR})
target_link_libraries(${PROJECT_NAME} ${EA_LIB_PATH})
target_link_libraries(${PROJECT_NAME} ${EAZYAI_ARM_POSTPROCESS_LIB_NAME})
target_link_libraries(${PROJECT_NAME} pthread)
target_link_libraries(${PROJECT_NAME} ${EAZYAI_EXTRA_LIBS})
target_link_libraries(${PROJECT_NAME} ${OPENCV_EXTRA_LIBS})

set(EAZYAI_EXTRA_TEST_TARGETS
	test_eazyai_client
	test_eazyai_display
	test_eazyai_nn_stress
	test_eazyai_server)

add_executable(test_eazyai_client ${PROJECT_SOURCE_DIR}/test_eazyai_client.cpp)
add_executable(test_eazyai_display ${PROJECT_SOURCE_DIR}/test_eazyai_display.c)
add_executable(test_eazyai_nn_stress ${PROJECT_SOURCE_DIR}/test_eazyai_nn_stress.cpp)
add_executable(test_eazyai_server ${PROJECT_SOURCE_DIR}/test_eazyai_server.cpp)

foreach (_target IN LISTS EAZYAI_EXTRA_TEST_TARGETS)
	target_include_directories(${_target} PRIVATE
		${NN_ARM_TASK_HEADER_DIR}
		${PROJECT_SOURCE_DIR}/inc
		${PROJECT_SOURCE_DIR}/utils
		${PROJECT_SOURCE_DIR})
	target_link_libraries(${_target} ${EA_LIB_PATH})
	target_link_libraries(${_target} pthread)
	target_link_libraries(${_target} ${EAZYAI_EXTRA_LIBS})
	target_link_libraries(${_target} ${OPENCV_EXTRA_LIBS})
endforeach ()

add_definitions(-DEA_MACH_SIMULATOR)
add_definitions(-DEIGEN_MPL2_ONLY)  # For Eigen library to use MPL2 license related part only

set(NN_ARM_HEADER_FILE ${NN_ARM_TASK_HEADER_DIR}/nn_arm.h)
set(NN_ARM_RESULT_HEADER_FILE ${NN_ARM_TASK_HEADER_DIR}/nn_arm_result.h)
set(NN_ARM_VER_PREFIX NN_ARM)
execute_process(COMMAND awk "/define ${NN_ARM_VER_PREFIX}_VERSION_MAJOR/{print $3}" ${NN_ARM_HEADER_FILE}
				OUTPUT_VARIABLE NN_ARM_SO_VER_MAJOR
				OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND awk "/define ${NN_ARM_VER_PREFIX}_VERSION_MINOR/{print $3}" ${NN_ARM_HEADER_FILE}
				OUTPUT_VARIABLE NN_ARM_SO_VER_MINOR
				OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND awk "/define ${NN_ARM_VER_PREFIX}_VERSION_PATCH/{print $3}" ${NN_ARM_HEADER_FILE}
				OUTPUT_VARIABLE NN_ARM_SO_VER_PATCH
				OUTPUT_STRIP_TRAILING_WHITESPACE)
message(STATUS "Set NN_ARM library version: ${NN_ARM_SO_VER_MAJOR}.${NN_ARM_SO_VER_MINOR}.${NN_ARM_SO_VER_PATCH}")
set_target_properties(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} PROPERTIES
	VERSION ${NN_ARM_SO_VER_MAJOR}.${NN_ARM_SO_VER_MINOR}.${NN_ARM_SO_VER_PATCH}
	SOVERSION ${NN_ARM_SO_VER_MAJOR})

install(FILES ${NN_ARM_HEADER_FILE} ${NN_ARM_RESULT_HEADER_FILE} DESTINATION c/inc/unit_test)
set(INSTALL_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
install(TARGETS ${EAZYAI_ARM_POSTPROCESS_LIB_NAME} LIBRARY DESTINATION c/lib PERMISSIONS ${INSTALL_PERMISSIONS})
set(INSTALL_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION exe PERMISSIONS ${INSTALL_PERMISSIONS})
install(TARGETS ${EAZYAI_EXTRA_TEST_TARGETS} RUNTIME DESTINATION exe PERMISSIONS ${INSTALL_PERMISSIONS})

if (NOT DISABLE_RPATH) # Use "cmake -DDISABLE_RPATH=Y ..." to disable RPATH
	message(STATUS "RPATH ENABLED")
	set_target_properties(${EAZYAI_ARM_POSTPROCESS_LIB_NAME} PROPERTIES INSTALL_RPATH "$ORIGIN;$ORIGIN/postprocess")
	set_target_properties(${PROJECT_NAME} PROPERTIES INSTALL_RPATH "$ORIGIN/../c/lib")
	set_target_properties(${EAZYAI_EXTRA_TEST_TARGETS} PROPERTIES INSTALL_RPATH "$ORIGIN/../c/lib")
else ()
	message(STATUS "RPATH DISABLED")
endif ()
