#!/bin/bash
#
# eazyai_video_cfg.sh
#
# History:
#	2024/03/08 - [Qiangqiang Zhang] created file
#
# Copyright (c) 2024 Ambarella International LP
#
# This file and its contents ("Software") are protected by intellectual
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
#################################################################################################

#################################################################################################
# For shellcheck
# Introduce exclude types of warnings
# SC2034: <var> appears unused. Verify it or export it. (Because variables may be used in included files)
# SC2154: <var> is referenced but not assigned. (Because variables may be defined in included files)
#
# shellcheck disable=SC2034,SC2154
#
# Execute the following command on the command line to check the shell script
# 	build $ shellcheck eazyai_video_cfg.sh
#################################################################################################


SUPPORTED_CV_ARCH_LIST="cv2 \n cv22 \n cv25 \n cv28 \n cv5 \n cv52 \n cv72 \n cv75 \n n1"
SUPPORTED_BOARD_LIST="cv2_chestnut \n cv22_walnut \n cv25_hazelnut \n cv25m_pinenut \n cv28m_cashewnut \n cv5_timn \n cv52_crco \n cv72_gage \n cv72_xiezhi \n cv72_cooper_mini \n cv75_ptpd \n cv75m_srsn \n n1_cooper_max \n n1_655_cooper_pro"
SUPPORTED_LYCHEE_BOARD_LIST="cv72_cooper_mini \n n1_cooper_max \n n1_655_cooper_pro"
SUPPORTED_OS_LIST="SDK \n Lychee"

# For vin prepare commands
CV72_XIEZHI_DEFAULT_VIN_PREPARE_CMD="modprobe max96712 id=0x01 dts_addr=1 poc_rst_time=150"
CV72_COOPER_MINI_DEFAULT_VIN_PREPARE_CMD="modprobe max96712 id=0x01 dts_addr=1"
N1_DEFAULT_VIN_PREPARE_CMD="modprobe max96712 id=0x01 dts_addr=1 use_max20087=0"

set_common_default_params()
{
	# Special Command
	TEST_ENCODE_CMD="test_encode"
	TEST_MEMPART_CMD="test_mempart"

	# sudo ==> Super User do, sudo -K ==> remove timestamp file completely
	# After the password of sudo is entered, "sudo xxx" no need to enter the password before timeout.
	SWITCH_SUDO="0"
	DEFAULT_SUDO_PASSWORD=""
	# For Lychee, "--no-vout-reset"
	# Don't reset VOUT when DSP enters IDLE or preview state
	NO_VOUT_RESET="0"

	DEFAULT_SENSOR="imx274_mipi"
	DEFAULT_VSRC_MODE="1080p"
	DEFAULT_VSRC_FPS="30"
	DEFAULT_IMG_3A_PROFILE_TYPE="0"

	DEFAULT_EFM_BUF_NUM="3"
	# For dsp_v5
	EFM_SRC_BUFFER="16"
	# For test_encode, --enc-mode, Specify encode mode, default is 0. 0: Advanced ISO mode, 5: HDR line interleaved mode.
	DEFAULT_ENCODE_MODE_PARAMS=""

	lua_extra_downscale_flag="0"

	DEFAULT_SOURCE_BUF_ALIGN_RES="16x8"
	DEFAULT_SOURCE_BUF_MIN_RES="320x240"
	DEFAULT_SOURCE_BUF_MAX_RES="7680x4320" # 8K

	DEFAULT_YUV_INPUT_SOURCE_RES="1920x1080"

	DEFAULT_MAIN_SOURCE_BUF_W="1920"
	DEFAULT_MAIN_SOURCE_BUF_H="1080"

	DEFAULT_SECOND_SOURCE_BUF_W="720"
	DEFAULT_SECOND_SOURCE_BUF_H="480"
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="720x4096"

	DEFAULT_THIRD_SOURCE_BUF_W="1280"
	DEFAULT_THIRD_SOURCE_BUF_H="720"

	DEFAULT_FOURTH_SOURCE_BUF_W="1280"
	DEFAULT_FOURTH_SOURCE_BUF_H="720"

	DEFAULT_FIFTH_SOURCE_BUF_W="1280"
	DEFAULT_FIFTH_SOURCE_BUF_H="720"

	DEFAULT_PYRAMID_INPUT_BUF_ID="0"
	DEFAULT_PYRAMID_SCALE_TYPE="0"
	DEFAULT_PYRAMID_MANUAL_FEED="0"
	DEFAULT_PYRAMID_ITEM_NUM="0"
	DEFAULT_PYRAMID_LAYER_MAP="0x0"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="6"
	MAX_PYRAMID_LAYER_MAP="0x3F"
	# Refer to "PYRAMID_ALIGN_WIDTH" and "PYRAMID_ALIGN_HEIGHT" in arch_v5/iav_enc_pyramid.c
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="4x2"

	# NULL is disable
	# 0(default):align to 64 bytes; 1:align to 128 bytes; 2:align to 256 bytes; 3:align to 512 bytes.
	CANVAS_BUF_ALIGN_TYPE=""

	DEFAULT_FB_UNNECESSARY="0"
	DEFAULT_FB_NUM="2"
	DEFAULT_FB_W="720"
	DEFAULT_FB_H="480"
	# cv25m_pinenut, CV28 --> /dev/fb0
	# S5L, CV2, CV22, cv25_hazelnut --> /dev/fb1
	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="1"

	DEFAULT_STREAM_ALIGN_RES="4x4"
	DEFAULT_MAX_STREAM_0_W="1920"
	DEFAULT_MAX_STREAM_0_H="1080"

	DEFAULT_CAVALRY_UNNECESSARY="0"

	DEFAULT_STREAM_ENCODE_TYPE="H.265"
	SUPPORTED_STREAM_ENCODE_TYPE_LIST="H.264 \n H.265 \n MJPEG"

	DEFAULT_MAX_STREAM_AREA="$((3840*2160*30))"  # 4Kp30
	DEFAULT_ENABLE_DEBUG_STITCH="0"
	DEFAULT_VOUT_ID="1"
	HAVE_VOUT_PROFILE="1"
	VOUT_PROFILE="default"
	VOUT_DEFAULT_PROFILE_MAX_WIDTH="1920"
	DEFAULT_NEED_ORS_FOR_VOUT_FB="1"
	OSD_RESCALER_FOR_VOUT_LUA="disable"
	OSD_RESCALER_W_FOR_VOUT_LUA="0"
	OSD_RESCALER_H_FOR_VOUT_LUA="0"

	# VOUT
	DEFAULT_VOUT_0_STATUS="disable"
	DEFAULT_VOUT_1_STATUS="disable"
	DEFAULT_VOUT_2_STATUS="on"

	# For CV5, the settings are different and overridden
	OVERLAY_MEM_PART_BUF_ID="4"
	OVERLAY_MEM_REGION="DSP_PRIVATE_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="27"
	BLUR_MEM_REGION="DSP_PRIVATE_MEM_REGION"
	USR_MEM_PART_BUF_ID="2"
	USR_MEM_REGION="DSP_PRIVATE_MEM_REGION"
}

set_cv5_timn_and_cv52_crco_default_params()
{
	ADDTIONAL_VIN_OPTION="vinc_id=8 bus_id=3"

	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv5, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	# Only valid for CV5/CV52, in default, DSP is using 64 bytes as alignment while CVflow is using 128 bytes as alignment.
	# With 1 is set, DSP canvas buffer which CVflow will use will use the same alignment with CVflow,
	# then CVflow can use the data from DSP buffer directly.
	# NULL is disable
	# 0(default):align to 64 bytes; 1:align to 128 bytes; 2:align to 256 bytes; 3:align to 512 bytes.
	CANVAS_BUF_ALIGN_TYPE="1"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="1408x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	ENABLE_EXTERNAL_MEMORY="1"
	# Move the option of "blur-enable" into lua for CV5
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV5: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv72_gage_default_params()
{
	ADDTIONAL_VIN_OPTION="vinc_id=8"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv72, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="2048x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv72_cooper_mini_default_params()
{
	# For UART, USB Enhanced SERIAL A is valid
	# the sensor is connected to VIN0-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${CV72_COOPER_MINI_DEFAULT_VIN_PREPARE_CMD}"
	DEFAULT_SENSOR="os08a10_mipi_brg"
	ADDTIONAL_VIN_OPTION="brg_id=0x1"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv72, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="2048x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv72_cooper_mini_lychee_default_params()
{
	# For Lychee, modprobe module
	SWITCH_SUDO="1"
	DEFAULT_SUDO_PASSWORD="ambarella"
	# For Lychee, add "--no-vout-reset", Don't reset VOUT when DSP enters IDLE or preview state
	# It is the server version, and VOUT will not display the Lychee desktop
	NO_VOUT_RESET="0"
	DO_NOT_SUPPORT_VOUT="0"  # For this board, lychee doesn't have desktop, so it doesn't use HDMI

	# For UART, USB Enhanced SERIAL A is valid
	# the sensor is connected to VIN0-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${CV72_COOPER_MINI_DEFAULT_VIN_PREPARE_CMD}"
	DEFAULT_SENSOR="os08a10_mipi_brg"
	ADDTIONAL_VIN_OPTION="brg_id=0x1"
	# For image 3A profile, set it for ROBOT scenarios. 10: ROBOT
	DEFAULT_IMG_3A_PROFILE_TYPE="10"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv72, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# for encode mode
	DEFAULT_ENCODE_MODE_PARAMS="--enc-mode 0"
	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="2048x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv72_xiezhi_default_params()
{
	# For UART, USB Enhanced SERIAL A is valid
	# the sensor is connected to VIN0-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${CV72_XIEZHI_DEFAULT_VIN_PREPARE_CMD}"

	# VIN0 PortA ---> SONY 3MP ISX031 YUV
	# modprobe ambds_brg mipi=1 slave=1 w=1920 h=1536 start_y=4 brg_id=0x1 yuv_mode=1 bits=8
	DEFAULT_SENSOR="ambds_brg" # Dummy Sensor, bridge
	ADDTIONAL_VIN_OPTION="mipi=1 slave=1 w=1920 h=1536 start_y=4 brg_id=0x1 yuv_mode=1 bits=8"
	DEFAULT_YUV_INPUT_SOURCE_RES="1920x1080"

	# YUV sensor
	DEFAULT_VSRC_MODE="0"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv72, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="2048x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv75_ptpd_default_params()
{
	ADDTIONAL_VIN_OPTION="vinc_id=0"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv72, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="0"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"
	# VOUT
	DEFAULT_VOUT_0_STATUS="on"
	DEFAULT_VOUT_1_STATUS="disable"
	DEFAULT_VOUT_2_STATUS="disable"

	# mipi DSI output mode, 10: MIPI DSI RGB888 24bit
	LOAD_MODULE_LCD_R9611="1"
	LOAD_MODULE_LCD_R9611_OPTIONS="voutid=0 dsi_output_mode=10"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="2048x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="6"
	MAX_PYRAMID_LAYER_MAP="0x3F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# /dev/fb0
	DEFAULT_FB_ID="0"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv75m_srsn_default_params()
{
	ADDTIONAL_VIN_OPTION="vinc_id=0"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# on cv75, vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="0"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"
	# VOUT
	DEFAULT_VOUT_0_STATUS="on"
	DEFAULT_VOUT_1_STATUS="disable"
	DEFAULT_VOUT_2_STATUS="disable"

	# mipi DSI output mode, 10: MIPI DSI RGB888 24bit
	LOAD_MODULE_LCD_R9611="1"
	LOAD_MODULE_LCD_R9611_OPTIONS="voutid=0 dsi_output_mode=10"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="2048x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="6"
	MAX_PYRAMID_LAYER_MAP="0x3F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# /dev/fb0
	DEFAULT_FB_ID="0"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_n1_cooper_max_default_params()
{
	# the sensor is connected to CH1-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${N1_DEFAULT_VIN_PREPARE_CMD}"
	DEFAULT_SENSOR="os08a10_mipi_brg"
	ADDTIONAL_VIN_OPTION="brg_id=0x1"
	# For image 3A profile, set it for ROBOT scenarios. 10: ROBOT
	DEFAULT_IMG_3A_PROFILE_TYPE="10"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="1408x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

# For n1_cooper_max, Lychee
set_n1_cooper_max_lychee_default_params()
{
	# For Lychee, modprobe module
	SWITCH_SUDO="1"
	DEFAULT_SUDO_PASSWORD="ambarella"
	# For Lychee, "--no-vout-reset"
	# Don't reset VOUT when DSP enters IDLE or preview state
	NO_VOUT_RESET="1"
	DO_NOT_SUPPORT_VOUT="1"

	# the sensor is connected to CH1-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${N1_DEFAULT_VIN_PREPARE_CMD}"
	DEFAULT_SENSOR="os08a10_mipi_brg"
	ADDTIONAL_VIN_OPTION="brg_id=0x1"
	# For image 3A profile, set it for ROBOT scenarios. 10: ROBOT
	DEFAULT_IMG_3A_PROFILE_TYPE="10"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"
	VOUT_DEVICE="vout_lua"
	# vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="2"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# for encode mode
	DEFAULT_ENCODE_MODE_PARAMS="--enc-mode 0"
	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="1408x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# CV5, CV52 or CV72 --> /dev/fb2
	DEFAULT_FB_ID="2"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

# n1_655_cooper_pro, cooper sdk
set_n1_655_cooper_pro_default_params()
{
	# the sensor is connected to CH1-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${N1_DEFAULT_VIN_PREPARE_CMD}"
	DEFAULT_SENSOR="os08a10_mipi_brg"
	ADDTIONAL_VIN_OPTION="brg_id=0x1"
	# For image 3A profile, set it for ROBOT scenarios. 10: ROBOT
	DEFAULT_IMG_3A_PROFILE_TYPE="10"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"

	# Only support h264
	DEFAULT_STREAM_ENCODE_TYPE="H.264"
	SUPPORTED_STREAM_ENCODE_TYPE_LIST="H.264 \n MJPEG"

	VOUT_DEVICE="vout_lua"
	# vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="0"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# VOUT
	DEFAULT_VOUT_0_STATUS="on"
	DEFAULT_VOUT_1_STATUS="disable"
	DEFAULT_VOUT_2_STATUS="disable"

	# mipi DSI output mode, 10: MIPI DSI RGB888 24bit
	# check lcd_r9611's firmware ==>
	# rmmod lcd_r9611; modprobe lcd_r9611 i2c_connected=1 i2c_addr_map=1
	# test_vout_dev -r 0 info
	# flash the firmware ==> test_vout_dev -r 0 --firmware_update /lib/firmware/lcd_r9611/LT9611UXC_DSI_4Lane_V4.2.11.bin
	LOAD_MODULE_LCD_R9611="1"
	LOAD_MODULE_LCD_R9611_OPTIONS="voutid=0 dsi_output_mode=10"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="1408x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# Only /dev/fb0
	DEFAULT_FB_ID="0"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

# n1_655_cooper_pro, Lychee
set_n1_655_cooper_pro_lychee_default_params()
{
	# For Lychee, modprobe module
	SWITCH_SUDO="1"
	DEFAULT_SUDO_PASSWORD="ambarella"
	# For Lychee, "--no-vout-reset"
	# Don't reset VOUT when DSP enters IDLE or preview state
	NO_VOUT_RESET="1"
	DO_NOT_SUPPORT_VOUT="1"

	# the sensor is connected to CH1-A by serdes, this command is for modprobe serdes
	DEFAULT_VIN_PREPARE_CMD="${N1_DEFAULT_VIN_PREPARE_CMD}"
	DEFAULT_SENSOR="os08a10_mipi_brg"
	ADDTIONAL_VIN_OPTION="brg_id=0x1"
	# For image 3A profile, set it for ROBOT scenarios. 10: ROBOT
	DEFAULT_IMG_3A_PROFILE_TYPE="10"

	# for encode mode
	DEFAULT_ENCODE_MODE_PARAMS="--enc-mode 0"

	# modprobe cavalry --> load driver + load ucode
	# cavalry_load --> start CVFlow. It has already been run in DSP monitor
	# Also, cavalry_load should be run when DSP is in "INIT" status.
	ALWAYS_DO_NOT_LOAD_CAVALRY="1"
	LUA_CHAN_0_BASIC_CONFIG_FOR_DSP_V6="1"

	# Only support h264
	DEFAULT_STREAM_ENCODE_TYPE="H.264"
	SUPPORTED_STREAM_ENCODE_TYPE_LIST="H.264 \n MJPEG"

	VOUT_DEVICE="vout_lua"
	# vout_hdmi_lua is necessary if enable hdmi
	USE_VOUT_HDMI_LUA="1"
	DEFAULT_VOUT_ID="0"
	HAVE_VOUT_PROFILE="0"
	# use vout_lua
	DEFAULT_NEED_ORS_FOR_VOUT_FB="0"

	# VOUT
	DEFAULT_VOUT_0_STATUS="on"
	DEFAULT_VOUT_1_STATUS="disable"
	DEFAULT_VOUT_2_STATUS="disable"

	# mipi DSI output mode, 10: MIPI DSI RGB888 24bit
	# check lcd_r9611's firmware ==>
	# rmmod lcd_r9611; modprobe lcd_r9611 i2c_connected=1 i2c_addr_map=1
	# test_vout_dev -r 0 info
	# flash the firmware ==> test_vout_dev -r 0 --firmware_update /lib/firmware/lcd_r9611/LT9611UXC_DSI_4Lane_V4.2.11.bin
	LOAD_MODULE_LCD_R9611="1"
	LOAD_MODULE_LCD_R9611_OPTIONS="voutid=0 dsi_output_mode=10"

	# For dsp_v6
	EFM_SRC_BUFFER="24"

	DEFAULT_MAX_STREAM_AREA="$(((7680*4320*30) + (3840*2160*30)))" # 8Kp30 + 4Kp30
	DEFAULT_SECOND_SOURCE_BUF_MAX_RES="1408x4096"
	DEFAULT_PYRAMID_LAYER_MAP_NUM="7"
	MAX_PYRAMID_LAYER_MAP="0x7F"
	DEFAULT_ENABLE_DEBUG_STITCH="1"
	# This flag can move the buffer to the DRAM share pool between CVflow and DSP.
	# For CV7x, DSP can only access 4GB DRAM space(32 bit address),
	# but CVFlow can access all DRAM spaces(40 bit address)
	ENABLE_EXTERNAL_MEMORY="0"

	# Move the option of "blur-enable" into lua for CV72
	# Scale up the small resolution images in pyramid to the screen for blur
	# The pyramid_map for CV72: layer_6->layer_0 ==> 111 1111
	# Enable layer_6, layer_5 or layer_4 according to the strength of blur.
	# Enable all possible layers(layer_6, layer_5 and layer_4) in the current script
	# If pyramid_manual_feed is enabled, blur will use extra memory to cache data
	ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS="1"
	# For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
	OVERLAY_MEM_REGION="DSP_SHARED_MEM_REGION"
	BLUR_MEM_PART_BUF_ID="30"
	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY="1"
	# The img_scale_w and img_scale_h must be set on cv5x when img_scale is enabled
	SET_IMG_SCALE_RES_FLAG="1"

	# Only /dev/fb0
	DEFAULT_FB_ID="0"
	# Refer to "PYRAMID_ROI_WIDTH_ALIGN" and "PYRAMID_ROI_HEIGHT_ALIGN" in arch_v6/iav_ioctl.h
	DEFAULT_PYRAMID_LAYER_ALIGN_RES="2x2"
}

set_cv28m_cashewnut_default_params()
{
	VOUT_DEVICE="mipi_dsi"
	DEFAULT_VOUT_ID="0"
	LOAD_MODULE_LCD_R9611="1"
	# VOUT_PROFILE_VOUT0_1_1080P_WITH_OSD32BIT = 5
	# MAX_WIDTH is 1280 in defalut_vout_profile[0]
	VOUT_PROFILE="5"

	# on cv28m_cashewnut, 4K VIN is not supported
	# limit vsrc, hdmi_res and stream_res <= 1080p
	# VProc input limited to 2048x2048
	LIMIT_VSRC_MAX_RES="1920x1080"
	LIMIT_HDMI_MAX_RES="1920x1080"
	LIMIT_STREAM_MAX_RES="1920x1080"

	# cv25m_pinenut, CV28 --> /dev/fb0
	DEFAULT_FB_ID="0"
}

set_cv25m_pinenut_default_params()
{
	VOUT_DEVICE="lcd"
	DEFAULT_VOUT_ID="0"
	# For avoiding insufficient OSD SMEM.
	# And width cannot exceed 1280 under profile[0] on cv25m_pinenut
	VOUT_PROFILE="5"

	# The Ethernet and HDMI cannot be enabled at the same time on cv25m_pinenut
	SPECIAL_HDMI_USAGE_WARNING_FOR_CV25M_PINENUT="1"

	LOAD_MODULE_IT66121="1"
	LOAD_MODULE_DIGITAL_VOUT="1"

	# maximum 653184 (5MP31 + 480p30)
	LIMIT_VSRC_MAX_RES="1920x1080"
	LIMIT_HDMI_MAX_RES="1920x1080"
	LIMIT_STREAM_MAX_RES="1920x1080"

	# cv25m_pinenut, CV28 --> /dev/fb0
	DEFAULT_FB_ID="0"
}

set_default_params()
{
	# set default params
	set_common_default_params

	if [ "${system_board_bsp_name}" = "cv5_timn" ] || [ "${system_board_bsp_name}" = "cv52_crco" ]; then
		set_cv5_timn_and_cv52_crco_default_params
	fi

	if [ "${system_board_bsp_name}" = "cv72_gage" ]; then
		set_cv72_gage_default_params
	fi

	if [ "${system_board_bsp_name}" = "cv72_xiezhi" ]; then
		set_cv72_xiezhi_default_params
	fi

	if [ "${system_board_bsp_name}" = "cv72_cooper_mini" ]; then
		if [ "${system_board_os_name}" = "Lychee" ]; then
			set_cv72_cooper_mini_lychee_default_params
		else
			set_cv72_cooper_mini_default_params
		fi
	fi

	if [ "${system_board_bsp_name}" = "cv75_ptpd" ]; then
		set_cv75_ptpd_default_params
	fi

	if [ "${system_board_bsp_name}" = "cv75m_srsn" ]; then
		set_cv75m_srsn_default_params
	fi

	if [ "${system_board_bsp_name}" = "n1_cooper_max" ]; then
		if [ "${system_board_os_name}" = "Lychee" ]; then
			set_n1_cooper_max_lychee_default_params
		else
			set_n1_cooper_max_default_params
		fi
	fi

	if [ "${system_board_bsp_name}" = "n1_655_cooper_pro" ]; then
		if [ "${system_board_os_name}" = "Lychee" ]; then
			set_n1_655_cooper_pro_lychee_default_params
		else
			set_n1_655_cooper_pro_default_params
		fi
	fi

	if [ "${system_board_bsp_name}" = "cv28m_cashewnut" ]; then
		set_cv28m_cashewnut_default_params
	fi

	if [ "${system_board_bsp_name}" = "cv25m_pinenut" ]; then
		set_cv25m_pinenut_default_params
	fi
}

