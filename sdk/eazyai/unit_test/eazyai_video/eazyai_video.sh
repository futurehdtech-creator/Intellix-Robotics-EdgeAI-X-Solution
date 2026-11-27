#!/bin/bash
#
# eazyai_video.sh
#
# History:
#	2020/10/12 - [Qiangqiang Zhang] created file
#	2021/09/19 - [Qiangqiang Zhang] modified file
#	2023/06/15 - [Qiangqiang Zhang] rename to eazyai_video.sh
#
# Copyright (c) 2020 Ambarella International LP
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
# SC1090: Can't follow non-constant source. Use a directive to specify location. (the source's var is a predefined constant)
# SC1091: Not following: <file> was not specified as input. (Because external files are included)
# SC2016: Expressions don't expand in single quotes, use double quotes for that. (The expression is printed to the file as it is)
# SC2034: <var> appears unused. Verify it or export it. (Because variables may be used in included files)
# SC2154: <var> is referenced but not assigned. (Because variables may be defined in included files)
# SC2181: Check exit code directly with e.g. 'if mycmd;', not indirectly with $?. (mycmd is too long)
#
# shellcheck disable=SC1090,SC1091,SC2016,SC2034,SC2154,SC2181
#
# Execute the following command on the command line to check the shell script
# 	build $ shellcheck eazyai_video.sh
#################################################################################################


EAZYAI_VIDEO_VERSION="0.1.2"
MODIFIED_DATE="20250627"


RUN_EAZYAI_VIDEO_FOLDER="/tmp/run_eazyai_video"
RUN_EAZYAI_VIDEO_SCRIPT="run_eazyai_video.sh"
RUN_EAZYAI_VIDEO_LUA="run_eazyai_video.lua"
EAZYAI_VIDEO_INFO_FILE="eazyai_video_info.yaml"
# Use lua to set HDMI for CV5x/CV7x
RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA="run_eazyai_video_vout_hdmi.lua"
RUN_EAZYAI_VIDEO_LOG="run_eazyai_video.log"
RUN_EAZYAI_VIDEO_DMESG="run_eazyai_video.dmesg"
EAZYAI_VIDEO_PATH="$(dirname "$(readlink -f "$0")")"
RUN_EAZYAI_VIDEO_CREATE_LUA_SCRIPT="${EAZYAI_VIDEO_PATH}/create_lua.sh"
RUN_EAZYAI_VIDEO_CREATE_VIDEO_INFO_SCRIPT="${EAZYAI_VIDEO_PATH}/create_video_info.sh"
RUN_EAZYAI_VIDEO_COMMON_FUNC_SCRIPT="${EAZYAI_VIDEO_PATH}/common_func_for_eazyai_video.sh"
RUN_EAZYAI_VIDEO_CONFIG_FILE="${EAZYAI_VIDEO_PATH}/eazyai_video_cfg.sh"

KERNEL_VERSION=$(uname -r)
ENABLE_ALL_PYRAMID_LAYER_FLAG="0xffff"
# The vin for yuv input, ds_brg = Dummy Sensor bridge
# lt6911    -> 1080P60(1 mipi port), do not need FW
# lt6911uxc -> 4Kp30(1 mipi port), need specified FW(LT6911UXC_YUV422_CSI_23122003.bin)
# lt6911uxe -> 4Kp60(1 mipi port), need specified FW(LT6911UXE_CSI_YUV422_8BIT_MipiTxRegCtrl_20240115.bin)
YUV_INPUT_VIN_LIST="lt6911 \n lt6911uxc \n lt6911uxe \n ambds_brg \n"

# !!! Note: Please increase SAVE_MAP_NUM if new save_map type is needed !!!
# Include: run_eazyai_video_log, dmesg
SAVE_MAP_NUM=2
# End for save the file


############################# For saving log in print_func #############################
CUSTOMIZED_SAVE_ERROR_LOG_FUNC='
	if [ "${save_log_flag}" = "1" ]; then
		echo -e "ERROR: $1" >> "${RUN_EAZYAI_VIDEO_LOG}" 2>&1
		echo -e "$div_str" >> "${RUN_EAZYAI_VIDEO_LOG}" 2>&1
	fi
	if [ "${save_dmesg_flag}" = "1" ]; then
		dmesg > ${RUN_EAZYAI_VIDEO_DMESG} 2>&1
	fi
	if [ "${save_dir}" != "" ]; then
		cp ${RUN_EAZYAI_VIDEO_FOLDER}/* ${save_dir} 2>/dev/null
	fi'

CUSTOMIZED_SAVE_INFO_LOG_FUNC='
	if [ "${save_log_flag}" = "1" ]; then
		echo -e "$1" >> "${RUN_EAZYAI_VIDEO_LOG}" 2>&1
	fi'
############################# For saving log in print_func #############################

# Change to the working directory
change_to_working_dir()
{
	user_current_absolute_path="$(pwd)"

	# Create Working directory
	if [ -d "${RUN_EAZYAI_VIDEO_FOLDER}" ]; then
		echo ""
	else
		mkdir -p "${RUN_EAZYAI_VIDEO_FOLDER}"
		if [ "$?" != "0" ]; then
			echo -e "ERROR: Failed to create directory[${RUN_EAZYAI_VIDEO_FOLDER}] !"
			exit 1
		fi
		chmod 755 "${RUN_EAZYAI_VIDEO_FOLDER}"
	fi

	cd "${RUN_EAZYAI_VIDEO_FOLDER}" || exit 1
	#echo "Change the directory to [ ${RUN_EAZYAI_VIDEO_FOLDER} ] !"
}

include_common_func_script()
{
	if [ -f "${RUN_EAZYAI_VIDEO_COMMON_FUNC_SCRIPT}" ]; then
		source "${RUN_EAZYAI_VIDEO_COMMON_FUNC_SCRIPT}"
	else
		echo -e "ERROR: Can't find ${RUN_EAZYAI_VIDEO_COMMON_FUNC_SCRIPT} !"
		exit 1
	fi
}

include_config_file()
{
	if [ -f "${RUN_EAZYAI_VIDEO_CONFIG_FILE}" ]; then
		source "${RUN_EAZYAI_VIDEO_CONFIG_FILE}"
	else
		echo -e "ERROR: Can't find ${RUN_EAZYAI_VIDEO_CONFIG_FILE} !"
		exit 1
	fi
}

prepare_to_run_script()
{
	# Change to the working directory
	change_to_working_dir

	# include common_file
	include_common_func_script

	# check env
	check_environment

	## get board_name, os_name
	export_amba_conf
	sys_get_board_name="${SYS_BOARD_BSP}"
	sys_get_os_name="$(get_board_os_name)"
	check_rval "${sys_get_os_name}" "Get board_os_name[${sys_get_os_name}] failed !"

	# include configuration files
	include_config_file
}

# start to run script
prepare_to_run_script

print_help()
{
	print_info "
		\r[Vin]
			\r--vin_prepare                   Specify the command before loading the VIN module.
			\r                                For n1_cooper_max/n1_655_cooper_pro,
			\r                                the default is \"${N1_DEFAULT_VIN_PREPARE_CMD}\".
			\r                                For cv72_xiezhi, the default is \"${CV72_XIEZHI_DEFAULT_VIN_PREPARE_CMD}\".
			\r                                For cv72_cooper_mini, the default is \"${CV72_COOPER_MINI_DEFAULT_VIN_PREPARE_CMD}\".
			\r                                The other boards are NULL.
			\r--vin                           Specify the module name for VIN, only support single VIN.
			\r                                For n1_cooper_max/n1_655_cooper_pro, the default is \"os08a10_mipi_brg\"(connect to VIN0-A).
			\r                                For cv72_xiezhi, the default is \"isx031 yuv\"(connect to VIN0-A).
			\r                                For cv72_cooper_mini, the default is \"os08a10_mipi_brg\"(connect to VIN0-A).
			\r                                The other boards are \"imx274_mipi\".
			\r                                For HDMI input, set it to \"lt6911\", \"lt6911uxc\" or \"lt6911uxe\" based on the actual adapter.
			\r                                For Dummy Sensor, set it to \"ambds\".
			\r--vin_addition                  Specify the additional options for VIN.
			\r                                For n1_cooper_max/n1_655_cooper_pro, the default is \"brg_id=0x1\".
			\r                                For cv5_timn/cv52_crco, the default is \"vinc_id=8 bus_id=3\".
			\r                                For cv72_gage, the default is \"vinc_id=8\".
			\r                                For cv72_xiezhi, the default is \"mipi=1 slave=1 w=1920 h=1536 start_y=4 brg_id=0x1 yuv_mode=1 bits=8\".
			\r                                For cv75_ptpd/cv75m_srsn, the default is \"vinc_id=0\".
			\r                                The other boards are NULL.
			\r--vsrc_mode                     Specify the input resolution for VIN, default is 1080p, 0 is self-adaptive.
			\r                                If HDMI/YUV input, set it to 0.
			\r--yuv_src                       Specify the resolution of YUV input, default is 1920x1080.
			\r--vsrc_fps                      Specify the fps for VIN, default is 30, 0 is self-adaptive.

		\r[Vout]
			\r--hdmi                          Specify the output resolution for HDMI.
			\r--fb_unnecessary                Set to 1 to disable VOUT frame buffer if not needed, default is 0.
			\r--fb_num                        Specify the cycle buffer number of frame buffer, default is 2.
			\r--fb_res                        Specify the resolution for frame buffer. The default is \"720x480\".

		\r[Stream]
			\r--stream_A                      Specify stream A output, it comes from main_buf.
			\r                                The stream_A and stream_B can be encoded independently.
			\r--stream_B                      Specify stream B output, it comes from fourth_buf.
			\r                                This script supports up to 2 streams.
			\r--h264                          Specify the encoding method of stream as H.264.
			\r                                It is valid for close stream. No parameters required.
			\r--h265                          Specify the encoding method of stream as H.265.
			\r                                It is valid for close stream. No parameters required.
			\r--mjpeg                         Specify the encoding method of stream as MJPEG.
			\r                                It is valid for close stream. No parameters required.
			\r--efm                           Enable EFM. It is only valid for close stream. No parameters required.
			\r--efm_num                       Specify the buffer number for EFM, it is only valid for close stream.
			\r--efr                           Enable EFR, only support fed NV12 RAW to VIN buffer. No parameters required.
			\r--encode_mode                   Specify encode mode, default is 5.
			\r--enc_dummy_latency             Specify encode latency between image pipeline and encode pipeline.
			\r--blur                          Enable blur. No parameters required.

		\r[Source Buffer]
			\r--second_source_buf_in_win      Specify the input window of second source buffer.
			\r                                The format is \"offset_x,offset_y,width,height\", default is \"0,0,0,0\".
			\r--second_source_buf_res         Specify the resolution for second_source_buf.
			\r--fifth_source_buf_res          Specify the resolution for fifth_source_buf.

		\r[Pyramid]
			\r--pyramid_auto_map              Specify the masked value to enable active pyramid layers in auto mode.
			\r                                If set to \"${ENABLE_ALL_PYRAMID_LAYER_FLAG}\", it will enable all pyramid layers.
			\r--pyramid_manual_map            Specify the masked value to enable active pyramid layers in manual mode.
			\r                                If set to \"${ENABLE_ALL_PYRAMID_LAYER_FLAG}\", it will enable all pyramid layers.
			\r--pyramid_input_buf_id          Specify the input source buffer ID for the pyramid buffer.
			\r--pyramid_frame_rate            Specify the pyramid frame rate, it must be less than idsp_fps.
			\r--pyramid_scale_type            Specify the pyramid downsampling rate. 0: Downsampled by sqrt{2},
			\r                                1: Downsampled by 2, 2: Arbitrary Scale.
			\r--pyramid_item_num              Specify the buffer numbers for pyramid manual feed which is maintained by IAV driver.
			\r--pyramid_layer_1_rescale_size  Specify the resolution for layer_1 when scale_type is 2. For example: \"640x480\".
			\r                                Note: If the remaining pyramid layers are enabled, the downscaling ratio are fixed to 1/2.

		\r[Canvas]
			\r--enable_canvas_manual_feed     Enable canvas manual feed for second source buffer. Default is disable. No parameters required.
			\r--canvas_manual_feed_frame_num  Specify the buffer number for canvas manual feed which is maintained by IAV driver. Default is 8.
			\r--disable_canvas_0_ext_mem      Disable the external memory that can be shared by CVflow and DSP of canvas_0.
			\r                                The canvas_0_ext_mem is enabled for cv5_timn by default. No parameters required.

		\r[System]
			\r--idle                          Set DSP to IDLE which will disable all VOUT display and stream. No parameters required.
			\r--preview                       Set DSP to preview state. No parameters required.
			\r--load_cavalry                  Load cavalry. No parameters required.
			\r--cavalry_unnecessary           Set to 1 not to modprobe cavalry driver for CVflow, default is 0.
			\r--load_cavalry_hotlink          Specify the cavalry hotlink slot file that needs to be loaded.
			\r--reallocate_mem                Reallocate memory part size. Only overlay, blur and usr is supported.
			\r                                For example: \"--reallocate_mem overlay,0x04009000\", \"--reallocate_mem blur,0x04009000\"
			\r                                or \"--reallocate_mem overlay,0x04009000:blur,0x04009000:usr,0x4000000\".
			\r--sudo_password                 Specify the password of sudo for Lychee, default is \"ambarella\".

		\r[Special Case]
			\r--img_scale                     Enable img scale. For special case,
			\r                                set scale-max-in-w to 720, set scale-max-out-w to 224. No parameters required.
			\r--customer_lua                  Specify the custom lua file from users. For example: \"--customer_lua ${HOME}/customer.lua\".
			\r--customer_vout_lua             Specify the custom VOUT lua file from users for CV5x.
			\r                                For example: \"--customer_vout_lua ${HOME}/customer_vout.lua\".
			\r--gen_ref_script                If current board is not supported, user can generate the reference script/lua based on the supported board.
			\r                                For example:
			\r                                \"--gen_ref_script cv22_walnut\", it means treating the current board as cv22_walnut
			\r                                and the OS as SDK to generate script.
			\r                                \"--gen_ref_script n1_cooper_max,Lychee\", it means treating the current board as n1_cooper_max
			\r                                and the OS as Lychee to generate script.

		\r[Debug]
			\r--help|-h                       Print help info. No parameters required.
			\r--version                       Print version info. No parameters required.
			\r--show_supported_info|-s        Print the supported board list and OS list. No parameters required.
			\r--show_video_info               Show all video information. No parameters required.
			\r--save_params_list              Save the parameter list to the specified file.
			\r--save_dir                      Specify the customized directory to save debugging files. Default is null.
			\r                                If \"save_dir\" is specified,
			\r                                the script will automatically copy all files under \"${RUN_EAZYAI_VIDEO_FOLDER}\" to \"\${save_dir}\".
			\r                                For example: \"--save_dir ${HOME}\" means saving all files under \"${RUN_EAZYAI_VIDEO_FOLDER}\" to \"${HOME}\".
			\r--save_map                      Specify the map to save debugging files. The distribution of the save_map is \"save_log_flag, save_dmesg_flag\".
			\r                                For example: \"--save_map 1,0\" means saving \"${RUN_EAZYAI_VIDEO_LOG}\" to \"${RUN_EAZYAI_VIDEO_FOLDER}\".
			\r--not_run                       Create the full scripts without executing. No parameters required.
			\r--close_summary_info            Do not print summary information. No parameters required.
	"

	print_info "\nUsage: Please refer to the following command: "
	print_info "\n[Examples to set up canvas buffer for network input]"
	print_info "  eazyai_video.sh --hdmi 1080p"
	print_info "  eazyai_video.sh --vin imx290_mipi --hdmi 1080p"
	print_info "  eazyai_video.sh --vin imx455 --vin_addition \"bus_addr=0x30000 fpga=0\" --vsrc_mode 8K --vsrc_fps 30  \\
					\r       --second_source_buf_res 720x480 --hdmi 1080p --stream_A 8K --stream_B 4K --disable_canvas_0_ext_mem"
	print_info "  eazyai_video.sh --vin imx586_mipi --vin_addition \"vinc_id=0 bus_id=5 cphy=1\" --vsrc_mode 7680x4320 --vsrc_fps 0 --second_source_buf_res 0x0 --hdmi 1080p"
	print_info "  eazyai_video.sh --stream_A 1080p"
	print_info "  eazyai_video.sh --hdmi 1080p --stream_A 1080p --enc_dummy_latency 4"
	print_info "  eazyai_video.sh --stream_A 1080p --blur --enc_dummy_latency 3"
	print_info "  eazyai_video.sh --stream_A 1080p --h264 --efm --stream_B 1080p --mjpeg --efm --reallocate_mem usr,0x4000000"

	print_info "\n[Examples to set up pyramid buffer for network input]"
	print_info "  eazyai_video.sh --hdmi 1080p --pyramid_manual_map 0x3F"
	print_info "  eazyai_video.sh --hdmi 1080p --fb_res 1920x1080 --fifth_source_buf_res 832x832 --pyramid_manual_map 0x3F --pyramid_input_buf_id 4 --pyramid_item_num 5"
	print_info "  eazyai_video.sh --vsrc_mode 3840x2160 --stream_A 480p --hdmi 720p --enc_dummy_latency 4 --pyramid_manual_map 0x03 --pyramid_scale_type 2 --pyramid_layer_1_rescale_size 720x480"
	print_info "  eazyai_video.sh --vin lt6911 --hdmi 1080p --stream_A 1080p --enc_dummy_latency 5 --pyramid_manual_map 0x03 --pyramid_input_buf_id 0 --pyramid_scale_type 2 --pyramid_item_num 8 \
--pyramid_layer_1_rescale_size 640x480"

	print_info "\n\r[Version      : ${EAZYAI_VIDEO_VERSION}]"
	print_info "\r[Modified Date: ${MODIFIED_DATE}]\n"
}

# Check the number of input parameters
if [ $# -lt 1 ]; then
	print_help
	print_error "Wrong Command, please refer to usage as above!"
fi

print_video_info()
{
	local info
	if [ -f "${EAZYAI_VIDEO_INFO_FILE}" ] && [ -r "${EAZYAI_VIDEO_INFO_FILE}" ]; then
		info="$(cat "${EAZYAI_VIDEO_INFO_FILE}")"
		echo -e "\033[32m${info}\033[0m"
	else
		print_error "\"${EAZYAI_VIDEO_INFO_FILE}\" does not exist or cannot be read,
			\r have you run this script yet ?"
	fi
}

# set_stream_encode_type $enc_type
set_stream_encode_type()
{
	local enc_type && enc_type=$1
	if [ "${enc_type}" = "" ]; then
		print_error "The stream_encode_type is null !"
	fi

	if [ "${current_setup_stream_index}" = "A" ]; then
		stream_A_encode_type="${enc_type}"
	elif [ "${current_setup_stream_index}" = "B" ]; then
		stream_B_encode_type="${enc_type}"
	else
		print_error "Please enable stream first before setting up stream encode_type !"
	fi
}

save_params_list_to_file()
{
	if [ "${params_list_file}" = "" ]; then
		print_error "Please specify params_list_file !"
	fi

	if [ "${params_list_file:0:1}" != "/" ] && [ "${params_list_file:0:1}" != "~" ]; then
		params_list_file="${user_current_absolute_path}""/""${params_list_file}"
	fi

	touch "${params_list_file}" || print_error "Failed to create \"${params_list_file}\" !"

	echo -e "${EAZYAI_VIDEO_PARAMS_LIST}" > "${params_list_file}"
}


EAZYAI_VIDEO_PARAMS_LIST="\
[vin_prepare, vin, vin_addition, vsrc_mode, yuv_src, vsrc_fps,
hdmi, fb_unnecessary, fb_num, fb_res,
stream_A, stream_B, h264, h265, mjpeg, efm, efm_num, efr, encode_mode, enc_dummy_latency, blur,
second_source_buf_in_win, second_source_buf_res, fifth_source_buf_res,
pyramid_auto_map, pyramid_manual_map, pyramid_input_buf_id, pyramid_frame_rate,
pyramid_scale_type, pyramid_item_num, pyramid_layer_1_rescale_size,
enable_canvas_manual_feed, canvas_manual_feed_frame_num, disable_canvas_0_ext_mem,
idle, preview, load_cavalry, cavalry_unnecessary, load_cavalry_hotlink, reallocate_mem, sudo_password,
img_scale, customer_lua, customer_vout_lua, gen_ref_script,
help, version, show_supported_info, show_video_info, save_params_list, save_dir, save_map, not_run, close_summary_info]
"

# Parameter Initialization
ARGS=$(getopt -o h,s \
--long vin_prepare:,vin:,vin_addition:,vsrc_mode:,yuv_src:,vsrc_fps:,\
hdmi:,fb_unnecessary:,fb_num:,fb_res:,\
stream_A:,stream_B:,h264,h265,mjpeg,efm,efm_num:,efr,encode_mode:,enc_dummy_latency:,blur,\
second_source_buf_in_win:,second_source_buf_res:,fifth_source_buf_res:,\
pyramid_auto_map:,pyramid_manual_map:,pyramid_input_buf_id:,pyramid_frame_rate:,pyramid_scale_type:,pyramid_item_num:,pyramid_layer_1_rescale_size:,\
enable_canvas_manual_feed,canvas_manual_feed_frame_num:,disable_canvas_0_ext_mem,\
idle,preview,load_cavalry,cavalry_unnecessary:,load_cavalry_hotlink:,reallocate_mem:,sudo_password:,\
img_scale,customer_lua:,customer_vout_lua:,gen_ref_script:,\
help,version,show_supported_info,show_video_info,save_params_list:,save_dir:,save_map:,not_run,close_summary_info \
-n "$0" -- "$@")
if [ $? -ne 0 ]; then
	print_error "Failed to get parameters, terminating..."
fi

eval set -- "${ARGS}"
while true
do
	case "$1" in
		--vin_prepare)
			case "$2" in
				"")
					print_error "Option --vin_prepare, no argument"
				;;
				*)
					vin_prepare=$2
					shift 2
				;;
			esac
		;;
		--vin)
			case "$2" in
				"")
					print_error "Option --vin, no argument"
				;;
				*)
					vin=$2
					shift 2
				;;
			esac
		;;
		--vin_addition)
			case "$2" in
				"")
					print_error "Option --vin_addition, no argument"
				;;
				*)
					vin_addition=$2
					shift 2
				;;
			esac
		;;
		--vsrc_mode)
			case "$2" in
				"")
					print_error "Option --vsrc_mode, no argument"
				;;
				*)
					vsrc_mode=$2
					shift 2
				;;
			esac
		;;
		--yuv_src)
			case "$2" in
				"")
					print_error "Option --yuv_src, no argument"
				;;
				*)
					yuv_src=$2
					shift 2
				;;
			esac
		;;
		--vsrc_fps)
			case "$2" in
				"")
					print_error "Option --vsrc_fps, no argument"
				;;
				*)
					vsrc_fps=$2
					shift 2
				;;
			esac
		;;
		--hdmi)
			case "$2" in
				"")
					print_error "Option --hdmi, no argument"
				;;
				*)
					enable_hdmi=1
					hdmi_res=$2
					shift 2
				;;
			esac
		;;
		--fb_unnecessary)
			case "$2" in
				"")
					print_error "Option --fb_unnecessary, no argument"
				;;
				*)
					fb_unnecessary=$2
					shift 2
				;;
			esac
		;;
		--fb_num)
			case "$2" in
				"")
					print_error "Option --fb_num, no argument"
				;;
				*)
					fb_num=$2
					shift 2
				;;
			esac
		;;
		--fb_res)
			case "$2" in
				"")
					print_error "Option --fb_res, no argument"
				;;
				*)
					fb_res=$2
					shift 2
				;;
			esac
		;;
		--stream_A) # from main buffer or second buffer
			case "$2" in
				"")
					print_error "Option --stream_A, no argument"
				;;
				*)
					enable_stream_A=1
					stream_A_res=$2
					stream_A_encode_type=""
					stream_A_enable_efm="0"
					current_setup_stream_index="A"
					shift 2
				;;
			esac
		;;
		--stream_B)  # only from fourth buffer
			case "$2" in
				"")
					print_error "Option --stream_B, no argument"
				;;
				*)
					enable_stream_B=1
					stream_B_res=$2
					stream_B_encode_type=""
					stream_B_enable_efm="0"
					current_setup_stream_index="B"
					shift 2
				;;
			esac
		;;
		--h264)   ### Only valid for close stream
			set_stream_encode_type "H.264"
			shift 1
		;;
		--h265)  ### Only valid for close stream
			set_stream_encode_type "H.265"
			shift 1
		;;
		--mjpeg)  ### Only valid for close stream
			set_stream_encode_type "MJPEG"
			shift 1
		;;
		--efm)  ### Only valid for close stream
			if [ "${current_setup_stream_index}" = "A" ]; then
				stream_A_enable_efm="1"
			elif [ "${current_setup_stream_index}" = "B" ]; then
				stream_B_enable_efm="1"
			else
				print_error "Please enable stream first before enable EFM !"
			fi
			shift 1
		;;
		--efm_num)  ### Only valid for close stream
			case "$2" in
				"")
					print_error "Option --efm_num, no argument"
				;;
				*)
					if [ "${current_setup_stream_index}" = "A" ]; then
						stream_A_efm_num=$2
					elif [ "${current_setup_stream_index}" = "B" ]; then
						stream_B_efm_num=$2
					else
						print_error "Please enable stream first before setting up efm_num !"
					fi
					shift 2
				;;
			esac
		;;
		--efr)
			enable_efr="1"
			shift 1
		;;
		--encode_mode)
			case "$2" in
				"")
					print_error "Option --encode_mode, no argument"
				;;
				*)
					specify_encode_mode=1
					encode_mode=$2
					shift 2
				;;
			esac
		;;
		--enc_dummy_latency)
			case "$2" in
				"")
					print_error "Option --enc_dummy_latency, no argument"
				;;
				*)
					enable_enc_dummy_latency=1
					enc_dummy_latency=$2
					shift 2
				;;
			esac
		;;
		--blur)
			enable_blur=1
			shift 1
		;;
		--second_source_buf_in_win)
			case "$2" in
				"")
					print_error "Option --second_source_buf_in_win, no argument"
				;;
				*)
					second_source_buf_in_win=$2
					shift 2
				;;
			esac
		;;
		--second_source_buf_res)
			case "$2" in
				"")
					print_error "Option --second_source_buf_res, no argument"
				;;
				*)
					second_source_buf_res=$2
					shift 2
				;;
			esac
		;;
		--fifth_source_buf_res)
			case "$2" in
				"")
					print_error "Option --fifth_source_buf_res, no argument"
				;;
				*)
					fifth_source_buf_res=$2
					shift 2
				;;
			esac
		;;
		--pyramid_auto_map)
			case "$2" in
				"")
					print_error "Option --pyramid_auto_map, no argument"
				;;
				*)
					enable_pyramid_auto=1
					pyramid_auto_map=$2
					shift 2
				;;
			esac
		;;
		--pyramid_manual_map)
			case "$2" in
				"")
					print_error "Option --pyramid_manual_map, no argument"
				;;
				*)
					enable_pyramid_manual=1
					pyramid_manual_map=$2
					shift 2
				;;
			esac
		;;
		--pyramid_input_buf_id) # This script only supports main_buf or fifth_buf as the input of pyramid
			case "$2" in
				"")
					print_error "Option --pyramid_input_buf_id, no argument"
				;;
				*)
					pyramid_input_buf_id=$2
					shift 2
				;;
			esac
		;;
		--pyramid_frame_rate) # Specify the pyramid frame rate, it must be less than idsp_fps
			case "$2" in
				"")
					print_error "Option --pyramid_frame_rate, no argument"
				;;
				*)
					pyramid_frame_rate=$2
					shift 2
				;;
			esac
		;;
		--pyramid_scale_type)
			case "$2" in
				"")
					print_error "Option --pyramid_scale_type, no argument"
				;;
				*)
					enable_pyramid_scale_type="1"
					pyramid_scale_type=$2
					shift 2
				;;
			esac
		;;
		--pyramid_item_num)
			case "$2" in
				"")
					print_error "Option --pyramid_item_num, no argument"
				;;
				*)
					pyramid_item_num=$2
					shift 2
				;;
			esac
		;;
		--pyramid_layer_1_rescale_size)
			case "$2" in
				"")
					print_error "Option --pyramid_layer_1_rescale_size, no argument"
				;;
				*)
					enable_pyramid_layer_1_rescale_size=1
					pyramid_layer_1_rescale_size=$2
					shift 2
				;;
			esac
		;;
		--enable_canvas_manual_feed)
			enable_canvas_manual_feed=1
			shift 1
		;;
		--canvas_manual_feed_frame_num)
			case "$2" in
				"")
					print_error "Option --canvas_manual_feed_frame_num, no argument"
				;;
				*)
					canvas_manual_feed_frame_num=$2
					shift 2
				;;
			esac
		;;
		--disable_canvas_0_ext_mem)
			disable_canvas_0_ext_mem=1
			shift 1
		;;
		--idle)
			enable_idle=1
			shift 1
		;;
		--preview)
			enable_preview=1
			shift 1
		;;
		--load_cavalry)
			enable_load_cavalry=1
			shift 1
		;;
		--cavalry_unnecessary)
			case "$2" in
				"")
					print_error "Option --cavalry_unnecessary, no argument"
				;;
				*)
					cavalry_unnecessary=$2
					shift 2
				;;
			esac
		;;
		--load_cavalry_hotlink)
			case "$2" in
				"")
					print_error "Option --load_cavalry_hotlink, no argument"
				;;
				*)
					cavalry_hotlink_file=$2
					shift 2
				;;
			esac
		;;
		--reallocate_mem)
			case "$2" in
				"")
					print_error "Option --reallocate_mem, no argument"
				;;
				*)
					reallocate_mem="$2"
					shift 2
				;;
			esac
		;;
		--sudo_password)
			case "$2" in
				"")
					print_error "Option --sudo_password, no argument"
				;;
				*)
					sudo_password="$2"
					shift 2
				;;
			esac
		;;
		--img_scale)
			img_scale=1
			shift 1
		;;
		--customer_lua)
			case "$2" in
				"")
					print_error "Option --customer_lua, no argument"
				;;
				*)
					customer_lua=$2
					shift 2
				;;
			esac
		;;
		--customer_vout_lua)
			case "$2" in
				"")
					print_error "Option --customer_vout_lua, no argument"
				;;
				*)
					customer_vout_lua=$2
					shift 2
				;;
			esac
		;;
		--gen_ref_script)
			case "$2" in
				"")
					print_error "Option --gen_ref_script, no argument"
				;;
				*)
					gen_ref_script=1
					gen_ref_script_param=$2     # board_name or board_name,os_name
					shift 2
				;;
			esac
		;;

		-h|--help)
			print_help
			exit 0
		;;
		--version)
			print_info "\r[Version       : ${EAZYAI_VIDEO_VERSION}]"
			print_info "\r[Modified Date : ${MODIFIED_DATE}]\n"
			exit 0
		;;
		-s|--show_supported_info)
			show_supported_info_func "${SUPPORTED_BOARD_LIST}" "${SUPPORTED_LYCHEE_BOARD_LIST}" "${SUPPORTED_OS_LIST}"
			exit 0
		;;
		--show_video_info)
			print_video_info
			exit 0
		;;
		--save_params_list)
			case "$2" in
				"")
					print_error "Option --save_params_list, no argument"
				;;
				*)
					params_list_file=$2
					save_params_list_to_file
					exit 0
				;;
			esac
		;;
		--save_dir)
			case "$2" in
				"")
					print_error "Option --save_dir, no argument"
				;;
				*)
					save_dir=$2
					shift 2
				;;
			esac
		;;
		--save_map)
			case "$2" in
				"")
					print_error "Option --save_map, no argument"
				;;
				*)
					save_map="$2"
					shift 2
				;;
			esac
		;;
		--not_run)
			enable_not_run=1
			shift 1
		;;
		--close_summary_info)
			close_summary_info=1
			shift 1
		;;

		--)
			shift
			break
		;;
		*)
			print_error "Internal error!"
		;;
	esac
done

for arg in "$@"
do
	echo -e "\033[31m Warning: Ignore parameters '${arg}' in ARGS !\033[0m"
done

# check "--save_map, --save_dir", and set save_flag
set_save_params()
{
	# check "--save_map"
	if [ "${save_map}" = "" ] ; then
		save_log_flag="0"
		save_dmesg_flag="0"
	else
		check_save_map "${SAVE_MAP_NUM}" "${save_map}"

		# set save_flag
		save_log_flag="$(echo "${save_map}" |awk -F ',' '{printf $1}')"
		save_dmesg_flag="$(echo "${save_map}" |awk -F ',' '{printf $2}')"

		print_info "The save_map is [${save_log_flag},${save_dmesg_flag}] "
	fi

	# check save_dir
	if [ "${save_dir}" != "" ]; then
		# relative path
		if [ "${save_dir:0:1}" != "/" ]; then
			save_dir="${user_current_absolute_path}/${save_dir}"
		fi

		check_save_dir "${save_dir}"
		print_info "The save_dir is [${save_dir}] "
	fi
}

set_system_bsp_board_name()
{
	# check intput_param --gen_ref_script
	if [ "${gen_ref_script}" = "1" ]; then
		if [ "$(echo "${gen_ref_script_param}" | grep ",")" != "" ]; then
			system_board_bsp_name="${gen_ref_script_param%,*}"
			system_board_os_name="${gen_ref_script_param#*,}"
		else
			system_board_bsp_name="${gen_ref_script_param}"
			system_board_os_name="SDK"
		fi
		check_board_and_os_name "${SUPPORTED_BOARD_LIST}" "${SUPPORTED_LYCHEE_BOARD_LIST}" "${SUPPORTED_OS_LIST}" \
			"${system_board_bsp_name}" "${system_board_os_name}" "referenced"
		print_info "Current board is [ ${sys_get_board_name} ], OS is [ ${sys_get_os_name} ],
		\r refer to board:[${system_board_bsp_name}] and OS:[${system_board_os_name}] to generate the script !"
	else
		system_board_bsp_name="${sys_get_board_name}"
		system_board_os_name="${sys_get_os_name}"
		check_board_and_os_name "${SUPPORTED_BOARD_LIST}" "${SUPPORTED_LYCHEE_BOARD_LIST}" "${SUPPORTED_OS_LIST}" \
			"${system_board_bsp_name}" "${system_board_os_name}" "bsp"
		print_info "Current board is [ ${system_board_bsp_name} ] and OS is [ ${system_board_os_name} ] !"
	fi
}

set_global_params()
{
	# For Lychee, "--no-vout-reset"
	# Don't reset VOUT when DSP enters IDLE or preview state
	if [ "${NO_VOUT_RESET}" = "1" ]; then
		g_extra_idle_param="--no-vout-reset"
		g_extra_encode_param="--no-vout-reset"
	else
		g_extra_idle_param=""
		g_extra_encode_param=""
	fi
}

check_reallocate_mem_params()
{
	if [ "${reallocate_mem}" = "" ]; then
		print_error "The reallocate_mem is null !"
	fi

	local reallocate_mem_type_num  ## it is 1 if "overlay,0x400"
	reallocate_mem_type_num="$(echo "${reallocate_mem}" | awk -F ":" '{print NF}')"

	local reallocate_mem_params && local reallocate_mem_params_type && local reallocate_mem_params_size
	local last_reallocate_mem_params_type && last_reallocate_mem_params_type=""
	if [ "${reallocate_mem_type_num}" -ge "1" ]; then
		local param_index && param_index=1
		while [ "${param_index}" -le "${reallocate_mem_type_num}" ]; do
			reallocate_mem_params="$(echo "${reallocate_mem}" | cut -d ':' -f ${param_index})"

			if [ "$(echo "${reallocate_mem_params}" | grep ",")" = "" ]; then
				print_error "The format of single reallocate_mem is wrong !"
			else
				check_param_with_separator "," "${reallocate_mem_params}" "2" "get_reallocate_mem_type_size"
				reallocate_mem_params_type="$(echo "${reallocate_mem_params}" | cut -d ',' -f 1)"
				reallocate_mem_params_size="$(echo "${reallocate_mem_params}" | cut -d ',' -f 2)"
			fi

			if [ "${reallocate_mem_params_type}" != "overlay" ] && [ "${reallocate_mem_params_type}" != "blur" ] \
				&& [ "${reallocate_mem_params_type}" != "usr" ]; then
				print_error "Only support overlay, blur or usr for reallocate_mem_params_type!"
			fi
			if [ "$(assert_value_is_hex "${reallocate_mem_params_size}")" != "${ASSERT_TRUE}" ]; then
				print_error "For ${reallocate_mem_params_type}, the reallocate_mem_params_size[${reallocate_mem_params_size}] is not hexadecimal !"
			fi

			if [ "${last_reallocate_mem_params_type}" = "${reallocate_mem_params_type}" ]; then
				print_error "Please set different types for multiple reallocate_mem !"
			fi
			last_reallocate_mem_params_type=${reallocate_mem_params_type}

			if [ "${reallocate_mem_params_type}" = "overlay" ]; then
				reallocate_overlay_mem_size="${reallocate_mem_params_size}"
				enable_reallocate_overlay_mem="1"
			elif [ "${reallocate_mem_params_type}" = "blur" ]; then
				reallocate_blur_mem_size="${reallocate_mem_params_size}"
				enable_reallocate_blur_mem="1"
			elif [ "${reallocate_mem_params_type}" = "usr" ]; then
				reallocate_usr_mem_size="${reallocate_mem_params_size}"
				enable_reallocate_usr_mem="1"
			else
				print_error "Unknown reallocate_mem_params_type !"
			fi

			param_index=$((param_index+1))
		done
	else
		print_error "The format of reallocate_mem is wrong !"
	fi

	if [ "${enable_reallocate_overlay_mem}" = "1" ]; then
		print_info "The reallocate_mem [ type: overlay, size:${reallocate_overlay_mem_size} ] !"
	fi
	if [ "${enable_reallocate_blur_mem}" = "1" ]; then
		print_info "The reallocate_mem [ type: blur, size:${reallocate_blur_mem_size} ] !"
	fi
	if [ "${enable_reallocate_usr_mem}" = "1" ]; then
		print_info "The reallocate_mem [ type: usr, size:${reallocate_usr_mem_size} ] !"
	fi
}

check_and_reset_input_param()
{
	# check --vin
	if [ "${vin}" = "" ]; then
		vin="${DEFAULT_SENSOR}"
	else
		if [ ! -f "$(modinfo -n "${vin}")" ]; then
			print_error "Can't find VIN module [${vin}] !"
		fi

		print_info "The VIN is [ ${vin} ] !"
	fi
	if [ "$(echo -e "${YUV_INPUT_VIN_LIST}" | grep -w "${vin}")" != "" ]; then
		yuv_input_flag="1"
	fi

	# check --yuv_src
	if [ "${yuv_src}" = "" ]; then
		yuv_input_source_res="${DEFAULT_YUV_INPUT_SOURCE_RES}"
	else
		check_res_normal_format "${yuv_src}" "yuv_src_res"
		yuv_input_source_res="${yuv_src}"
		print_info "The resolution of yuv_input_source is [ ${yuv_input_source_res} ] !"
	fi

	# check --vsrc_mode
	if [ "${vsrc_mode}" = "" ]; then
		vsrc_mode="${DEFAULT_VSRC_MODE}"  # 1080p
		if [ "${vsrc_mode}" = "0" ]; then # YUV input
			print_info "!!! Please make sure the output resolution of VIN >= ${yuv_input_source_res} !!!"
		else
			print_info "!!! Please make sure the output resolution of VIN >= [vsrc_mode:${vsrc_mode}] !!!"
		fi
	else
		if [ "${vsrc_mode}" = "0" ]; then
			print_info "The vsrc_mode is [${vsrc_mode}] for self-adaptive !"
		else
			vsrc_mode="$(check_and_convert_res "${vsrc_mode}" "${VIN_SUPPORTED_RES_LIST}" "vsrc_mode")"
			check_rval "${vsrc_mode}" "check_and_convert_res for vsrc_mode failed !"
			print_info "The vsrc_mode is [${vsrc_mode}] !"
		fi
	fi

	# check --vsrc_fps
	if [ "${vsrc_fps}" = "" ]; then
		lua_vsrc_fps="${DEFAULT_VSRC_FPS}"
	else
		if [ "${vsrc_fps}" -lt "0" ]; then
			print_error "vsrc_fps[${vsrc_fps}] less than zero !"
		fi
		lua_vsrc_fps="${vsrc_fps}"
	fi
	if [ "${yuv_input_flag}" = "1" ]; then
		lua_vsrc_fps="0"
		print_info "When yuv as input, lua_vsrc_fps be set to 0 !"
	fi
	print_info "The vsrc_fps is [${lua_vsrc_fps}] !"

	# check --hdmi
	if [ "${enable_hdmi}" = "1" ] && [ "${DO_NOT_SUPPORT_VOUT}" = "1" ]; then
		print_error "HDMI is not supported for now !"
	fi
	if [ "${USE_VOUT_HDMI_LUA}" = "1" ] && [ "${enable_hdmi}" = "1" ]; then
		NEED_VOUT_HDMI_LUA_FLAG="1"
	fi
	if [ "${hdmi_res}" != "" ]; then
		if [ "${VOUT_DEVICE}" = "mipi_dsi" ]; then
			hdmi_res="$(check_and_convert_res "${hdmi_res}" "${MIPI_DSI_SUPPORTED_RES_LIST}" "mipi_dsi_res")"
			check_rval "${hdmi_res}" "check_and_convert_res for hdmi_res_mipi_dsi failed !"
		elif [ "${VOUT_DEVICE}" = "lcd" ]; then
			hdmi_res="$(check_and_convert_res "${hdmi_res}" "${LCD_SUPPORTED_RES_LIST}" "lcd_res")"
			check_rval "${hdmi_res}" "check_and_convert_res for hdmi_res_lcd failed !"
		else
			hdmi_res="$(check_and_convert_res "${hdmi_res}" "${VOUT_SUPPORTED_RES_LIST}" "hdmi_res")"
			check_rval "${hdmi_res}" "check_and_convert_res for hdmi_res failed !"
		fi

		hdmi_w=${hdmi_res%x*}
		hdmi_h=${hdmi_res#*x}
		print_info "The resolution of hdmi is [ ${hdmi_w}x${hdmi_h} ] !"
	fi

	# check --fb_unnecessary
	if [ "${fb_unnecessary}" != "" ]; then
		if [ "${fb_unnecessary}" != "0" ] && [ "${fb_unnecessary}" != "1" ]; then
			print_error "Please set fb_unnecessary to 0 or 1 !"
		fi

		if [ "${fb_unnecessary}" = "0" ] && [ "${enable_hdmi}" != "1" ]; then
			print_error "If user want to set fb_unnecessary, please set hdmi first!"
		fi
		print_info "fb_unnecessary is [ ${fb_unnecessary} ]"
	else
		fb_unnecessary="${DEFAULT_FB_UNNECESSARY}"
	fi

	# check --fb_num
	if [ "${fb_num}" != "" ]; then
		if [ "${fb_num}" -gt "10" ] || [ "${fb_num}" -lt "2" ]; then
			print_error "The current script limit the range of fb_num to [2, 10] !"
		fi

		if [ "${fb_num}" != "" ] && [ "${enable_hdmi}" != "1" ]; then
			print_error "If user want to set fb_num, please set hdmi first!"
		fi
		print_info "The buffernum of frame buffer is [ ${fb_num} ] !"
	else
		fb_num="${DEFAULT_FB_NUM}"
	fi

	# check --fb_res
	if [ "${fb_res}" != "" ]; then
		fb_res="$(check_and_convert_res "${fb_res}" "${FB_SUPPORTED_RES_LIST}" "fb_res")"
		check_rval "${fb_res}" "check_and_convert_res for fb_res failed !"

		if [ "${fb_res}" != "" ] && [ "${enable_hdmi}" != "1" ]; then
			print_error "If user want to set fb_res, please set hdmi first!"
		fi

		fb_w=${fb_res%x*}
		fb_h=${fb_res#*x}
		print_info "The resolution of frame buffer is [ ${fb_w}x${fb_h} ] !"
	fi

	# check --stream_A
	if [ "${stream_A_res}" != "" ]; then
		stream_A_res="$(check_and_convert_stream_res "${stream_A_res}" "${DEFAULT_STREAM_ALIGN_RES}" "stream_A_res")"
		check_rval "${stream_A_res}" "check_and_convert_stream_res for stream_A_res failed !"

		stream_A_w=${stream_A_res%x*}
		stream_A_h=${stream_A_res#*x}
		print_info "The resolution of stream_A is [ ${stream_A_w}x${stream_A_h} ] !"
	fi

	# check --stream_B
	if [ "${stream_B_res}" != "" ]; then
		stream_B_res="$(check_and_convert_stream_res "${stream_B_res}" "${DEFAULT_STREAM_ALIGN_RES}" "stream_B_res")"
		check_rval "${stream_B_res}" "check_and_convert_stream_res for stream_B_res failed !"

		stream_B_w=${stream_B_res%x*}
		stream_B_h=${stream_B_res#*x}
		print_info "The resolution of stream_B is [ ${stream_B_w}x${stream_B_h} ] !"
	fi

	# check --encode_type, H means H.265, h means H.264, m means MJPEG
	if [ "${enable_stream_A}" = "1" ]; then
		if [ "${stream_A_encode_type}" = "" ]; then
			stream_A_encode_type="${DEFAULT_STREAM_ENCODE_TYPE}"
		fi
		if [ "$(echo -e "${SUPPORTED_STREAM_ENCODE_TYPE_LIST}" | grep -w "${stream_A_encode_type}")" = "" ]; then
			print_error "Unsupported stream_A encode type[${stream_A_encode_type}] ! \n\tOnly support: [${SUPPORTED_STREAM_ENCODE_TYPE_LIST// \\n/,}]"
		fi
	fi
	if [ "${enable_stream_B}" = "1" ]; then
		if [ "${stream_B_encode_type}" = "" ]; then
			stream_B_encode_type="${DEFAULT_STREAM_ENCODE_TYPE}"
		fi
		if [ "$(echo -e "${SUPPORTED_STREAM_ENCODE_TYPE_LIST}" | grep -w "${stream_B_encode_type}")" = "" ]; then
			print_error "Unsupported stream_B encode type[${stream_B_encode_type}] ! \n\tOnly support: [${SUPPORTED_STREAM_ENCODE_TYPE_LIST// \\n/,}]"
		fi
	fi

	# check --efm
	# check --efm_num
	if [ "${stream_A_efm_num}" != "" ]; then
		if [ "${stream_A_enable_efm}" != "1" ]; then
			print_error "Please enable stream_A_efm before setting up stream_A_efm_num !"
		fi
		if [ "${stream_A_efm_num}" -lt "3" ] || [ "${stream_A_efm_num}" -gt "10" ]; then
			print_error "The stream_A_efm_num should be [3, 10] !"
		fi
	fi
	if [ "${stream_B_efm_num}" != "" ]; then
		if [ "${stream_B_enable_efm}" != "1" ]; then
			print_error "Please enable stream_A_efm before setting up stream_B_efm_num !"
		fi
		if [ "${stream_B_efm_num}" -lt "3" ] || [ "${stream_B_efm_num}" -gt "10" ]; then
			print_error "The stream_B_efm_num should be [3, 10] !"
		fi
	fi

	# check --efr
	if [ "${enable_efr}" = "1" ]; then
		vin="ambds"
		vin_addition="vin_virtual_flag=1 custom_format_enable=1 virtual_vsrc_num=1"
		if [ ! -f "$(modinfo -n "ambds")" ]; then
			print_error "Can't find VIN module [ambds] !"
		fi
		print_info "!!! For enable EFR, force setting VIN to [${vin}] and vin_addition to [${vin_addition}] !"
	fi

	# check --encode_mode
	if [ "${encode_mode}" != "" ]; then
		if [ "${encode_mode}" != "0" ] && [ "${encode_mode}" != "1" ] && [ "${encode_mode}" != "2" ] && \
			[ "${encode_mode}" != "3" ] && [ "${encode_mode}" != "5" ] && [ "${encode_mode}" != "6" ] && \
			[ "${encode_mode}" != "9" ]; then
			print_error "The range of encode_mode is [0|1|2|3|5|6|9] !"
		fi
		print_info "The encode_mode is [ ${encode_mode} ] !"
	fi

	# check --enc_dummy_latency
	if [ "${enc_dummy_latency}" != "" ]; then
		if [ "${enc_dummy_latency}" -lt "0" ] || [ "${enc_dummy_latency}" -gt "8" ]; then
			print_error "The range of enc_dummy_latency is [0, 8] !"
		fi
		print_info "The enc_dummy_latency is [ ${enc_dummy_latency} ] !"
	fi

	# check --second_source_buf_in_win
	if [ "${second_source_buf_in_win}" != "" ]; then
		lua_second_source_buf_in_x="$(echo "${second_source_buf_in_win}" | cut -d ',' -f 1)"
		lua_second_source_buf_in_y="$(echo "${second_source_buf_in_win}" | cut -d ',' -f 2)"
		lua_second_source_buf_in_w="$(echo "${second_source_buf_in_win}" | cut -d ',' -f 3)"
		lua_second_source_buf_in_h="$(echo "${second_source_buf_in_win}" | cut -d ',' -f 4)"
		if [ "${lua_second_source_buf_in_x}" = "" ] || [ "${lua_second_source_buf_in_y}" = "" ] || \
			[ "${lua_second_source_buf_in_w}" = "" ] || [ "${lua_second_source_buf_in_h}" = "" ]; then
			print_error "The format for second_source_buf_in_win[${second_source_buf_in_win}] is error !"
		fi
		if [ "${lua_second_source_buf_in_w}" = "0" ] || [ "${lua_second_source_buf_in_h}" = "0" ]; then
			print_error "The second_source_buf_in_w or second_source_buf_in_h cannot be set to 0 !"
		fi
		print_info "The second_source_buf_in_win is [${lua_second_source_buf_in_x},${lua_second_source_buf_in_y},${lua_second_source_buf_in_w},${lua_second_source_buf_in_h}] !"
	else
		lua_second_source_buf_in_x="0"
		lua_second_source_buf_in_y="0"
		lua_second_source_buf_in_w="0"
		lua_second_source_buf_in_h="0"
	fi

	# check --second_source_buf_res
	if [ "${second_source_buf_res}" != "" ]; then
		check_res_normal_format "${second_source_buf_res}" "second_source_buf_res"
		print_info "The resolution of second_source_buffer is [ ${second_source_buf_res} ] !"
	fi

	# check --fifth_source_buf_res
	if [ "${fifth_source_buf_res}" != "" ]; then
		check_res_normal_format "${fifth_source_buf_res}" "fifth_source_buf_res"
		print_info "The resolution of fifth_source_buf is [ ${fifth_source_buf_res} ] !"
	fi

	# check --pyramid_auto_map
	if [ "${pyramid_auto_map}" != "" ]; then
		if [ "$(echo "${pyramid_auto_map}" | tr "[:upper:]" "[:lower:]")" = "${ENABLE_ALL_PYRAMID_LAYER_FLAG}" ]; then
			pyramid_auto_map=${MAX_PYRAMID_LAYER_MAP}
		fi

		check_pyramid_layer_map "${pyramid_auto_map}" "${DEFAULT_PYRAMID_LAYER_MAP_NUM}"
		print_info "The layer map of pyramid in auto mode is [ ${pyramid_auto_map} ] !"
	fi

	# check --pyramid_manual_map
	if [ "${pyramid_manual_map}" != "" ]; then
		if [ "$(echo "${pyramid_manual_map}" | tr "[:upper:]" "[:lower:]")" = "${ENABLE_ALL_PYRAMID_LAYER_FLAG}" ]; then
			pyramid_manual_map=${MAX_PYRAMID_LAYER_MAP}
		fi

		check_pyramid_layer_map "${pyramid_manual_map}" "${DEFAULT_PYRAMID_LAYER_MAP_NUM}"
		print_info "The layer map of pyramid in manual mode is [ ${pyramid_manual_map} ] !"
	fi

	# check --pyramid_input_buf_id
	if [ "${pyramid_input_buf_id}" != "" ]; then
		if [ "${pyramid_input_buf_id}" != "0" ] && [ "${pyramid_input_buf_id}" != "4" ]; then
			print_error "The range of pyramid_input_buf_id should be 0 or 4 !"
		fi
		print_info "The pyramid_input_buf_id is [ ${pyramid_input_buf_id} ] !"
	fi

	# check --pyramid_frame_rate
	if [ "${pyramid_frame_rate}" != "" ]; then
		if [ "${enable_pyramid_manual}" = "1" ]; then
			print_error "pyramid_manual_feed and pyramid_frame_rate can not be enabled at the same time !"
		fi
		if [ "${pyramid_frame_rate}" -le "0" ]; then
			print_error "The range of pyramid_frame_rate should be greater than 0 !"
		fi
		print_info "The pyramid_frame_rate is [ ${pyramid_frame_rate} ] !"
	fi

	# check --pyramid_scale_type
	if [ "${pyramid_scale_type}" != "" ]; then
		if [ "${pyramid_scale_type}" -gt 2 ] || [ "${pyramid_scale_type}" -lt 0 ]; then
			print_error "The range of pyramid_scale_type should be [0, 2] !"
		fi
		print_info "The pyramid_scale_type is [ ${pyramid_scale_type} ] !"
	fi

	# check --pyramid_item_num
	if [ "${pyramid_item_num}" != "" ]; then
		case "${pyramid_item_num}" in
			0|4|5|6|7|8|9|10|11|12)
				print_info "The pyramid_item_num is [ ${pyramid_item_num} ] !"
			;;
			*)
				print_error "pyramid_item_num should be 0 or [4, 12]!"
			;;
		esac
	fi

	# check --pyramid_layer_1_rescale_size
	if [ "${pyramid_layer_1_rescale_size}" != "" ]; then
		check_res_normal_format "${pyramid_layer_1_rescale_size}" "pyramid_layer_1_rescale_size"
		pyramid_layer_1_rescale_size_w=${pyramid_layer_1_rescale_size%x*}
		pyramid_layer_1_rescale_size_h=${pyramid_layer_1_rescale_size#*x}
		print_info "The pyramid_layer_1_rescale_size is [ ${pyramid_layer_1_rescale_size} ] !"
	fi

	# check --enable_canvas_manual_feed
	if [ "${enable_canvas_manual_feed}" = "1" ]; then
		print_info "The canvas_manual_feed_id is [ 1 ] !"
		print_info "* Note for canvas_manual_feed:
					\r *   In canvas manual feed mode, IAV has the following limitations.
					\r *     1. Only support 1 canvas for manual feed.
					\r *     2. Only support \"encode\" canvas for manual feed.
					\r *     3. When canvas is in manual-feed mode, it cannot be used for VOUT or encoding.
					\r *     4. Do not support canvas manual feed in Multi-Region Dewarp Mode.
		"
	fi

	# check --canvas_manual_feed_frame_num
	if [ "${enable_canvas_manual_feed}" = "1" ]; then
		if [ "${canvas_manual_feed_frame_num}" = "" ]; then
			canvas_manual_feed_frame_num="8"
		else
			# This value should be in the range of [4, 12]
			if [ "${canvas_manual_feed_frame_num}" -lt "4" ] || [ "${canvas_manual_feed_frame_num}" -gt "12" ]; then
				print_error "canvas_manual_feed_frame_num exceeds the range of [4, 12]!"
			fi
		fi
		print_info "The canvas_manual_feed_frame_num is [ ${canvas_manual_feed_frame_num} ] !"
	fi

	# check --cavalry_unnecessary
	if [ "${cavalry_unnecessary}" != "" ]; then
		if [ "${cavalry_unnecessary}" != "0" ] && [ "${cavalry_unnecessary}" != "1" ]; then
			print_error "Please set cavalry_unnecessary to 0 or 1 !"
		fi
		print_info "cavalry_unnecessary is [${cavalry_unnecessary}] !"
	else
		cavalry_unnecessary="${DEFAULT_CAVALRY_UNNECESSARY}"
	fi

	# check --load_cavalry_hotlink
	if [ "${cavalry_hotlink_file}" != "" ]; then
		if [ ! -e "${cavalry_hotlink_file}" ]; then
			print_error "The cavalry_hotlink_file[${cavalry_hotlink_file}] does not exist !"
		fi
	fi

	# check --reallocate_mem
	if [ "${reallocate_mem}" != "" ]; then
		check_reallocate_mem_params
	fi

	# check --sudo_password
	if [ "${sudo_password}" = "" ]; then
		if [ "${SWITCH_SUDO}" = "1" ]; then
			sudo_cmd="echo \"${DEFAULT_SUDO_PASSWORD}\" | sudo -S "

			if [ "${gen_ref_script}" = "1" ] || [ "${enable_not_run}" = "1" ]; then
				print_info "Ignore checking default sudo password[${DEFAULT_SUDO_PASSWORD}] !"
			else
				check_sudo_password "${DEFAULT_SUDO_PASSWORD}" # check if the default password is correct
			fi
		else
			sudo_cmd=""
		fi
	else
		if [ "${SWITCH_SUDO}" = "1" ]; then
			sudo_cmd="echo \"${sudo_password}\" | sudo -S "

			if [ "${gen_ref_script}" = "1" ] || [ "${enable_not_run}" = "1" ]; then
				print_info "Ignore checking sudo password[${sudo_password}] !"
			else
				check_sudo_password "${sudo_password}" # check if the password is correct
			fi
		else
			print_error "For the current system, there is no need to set sudo_password !"
		fi
	fi

	# check --customer_lua
	if [ "${customer_lua}" != "" ]; then
		if [ "${customer_lua:0:1}" = "/" ]; then
			:    # do nothing for absolute path
		else
			customer_lua="${user_current_absolute_path}/${customer_lua}"
		fi
		if [ ! -r "${customer_lua}" ]; then
			print_error "The customer_lua:[${customer_lua}] does not exist or is unreadable !"
		else
			print_info "The customer_lua is [${customer_lua}] !"
		fi
	fi

	# check --customer_vout_lua
	if [ "${customer_vout_lua}" != "" ]; then
		if [ "${NEED_VOUT_HDMI_LUA_FLAG}" != "1" ]; then
			print_error "CV5_VOUT_HDMI is not enableed, so customer_vout_lua lua is unnecessary !"
		fi

		if [ "${customer_vout_lua:0:1}" = "/" ]; then
			:    # do nothing for absolute path
		else
			customer_vout_lua="${user_current_absolute_path}/${customer_vout_lua}"
		fi
		if [ ! -r "${customer_vout_lua}" ]; then
			print_error "The customer_vout_lua:[${customer_vout_lua}] does not exist or is unreadable !"
		else
			print_info "The customer_vout_lua is [${customer_vout_lua}] !"
		fi
	fi

	# check --gen_ref_script in set_system_bsp_board_name()
	if [ "${gen_ref_script}" = "1" ] || [ "${enable_not_run}" = "1" ]; then
		force_disable_run_cmd="1"
	else
		force_disable_run_cmd="0"
	fi

	# check --save_dir and --save_map in check_save_map(), check_save_dir()

	############### After checking all the input parameters, check the following configuration ###############
	if [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ] \
		&& [ "${enable_idle}" != "1" ] && [ "${enable_preview}" != "1" ]; then
		print_error "There is no hdmi, stream, preview or idle, please refer to the usage to specify them !"
	fi
	if [ "${enable_preview}" = "1" ]; then
		if [ "${enable_hdmi}" = "1" ] || [ "${enable_stream_A}" = "1" ] || [ "${enable_stream_B}" = "1" ]; then
			print_info "!!! Only set DSP to preview, will NOT start hdmi/stream !"
		fi
	fi

	# the max resolution's limitation of HDMI or stream for special_board
	if [ "${enable_hdmi}" = "1" ] && [ "${LIMIT_HDMI_MAX_RES}" != "" ]; then
		check_res_max_limit "${LIMIT_HDMI_MAX_RES}" "${hdmi_w}x${hdmi_h}" "limit_hdmi_res"
	fi

	if [ "${enable_stream_A}" = "1" ] && [ "${LIMIT_STREAM_MAX_RES}" != "" ]; then
		check_res_max_limit "${LIMIT_STREAM_MAX_RES}" "${stream_A_w}x${stream_A_h}" "limit_stream_a_res"
	fi

	if [ "${enable_stream_B}" = "1" ] && [ "${LIMIT_STREAM_MAX_RES}" != "" ]; then
		check_res_max_limit "${LIMIT_STREAM_MAX_RES}" "${stream_B_w}x${stream_B_h}" "limit_stream_b_res"
	fi

	# special hdmi warning
	if [ "${SPECIAL_HDMI_USAGE_WARNING_FOR_CV25M_PINENUT}" = "1" ]; then
		# The Ethernet and HDMI cannot be enabled at the same time
		if [ "${enable_hdmi}" = "1" ] && { [ "${enable_stream_A}" = "1" ] || [ "${enable_stream_B}" = "1" ]; }; then
			print_error "On ${system_board_bsp_name}, the Ethernet and HDMI cannot be enabled at the same time !"
		fi

		if [ "${enable_hdmi}" = "1" ]; then
			print_with_red "\n *************************************************************************************************"
			print_with_red "* Note: HDMI is not available by default on ${system_board_bsp_name}, please check the following modification."
			print_with_red "*       For detail, please refer to the Doxygen documents in SDK package."
			print_with_red "* 1. make menuconfig --> Board ---> Ethernet and Vout0 Selection (Vout0)"
			print_with_red "* 2. Switch SW1_1 to ON and disconnect J31 on the board."
			print_with_red "* !!! The cv25m_pinenut uses LCD to simulate VOUT, so please set VOUT_ID to DIGITAL_VOUT to enable VOUT !!!!"
			print_with_red "*************************************************************************************************\n"

			usleep 900000 # 900ms
		fi
	fi
}

# run_and_save_fg_cmd_to_file $cmd $delay_time $cmd_flag
run_and_save_fg_cmd_to_file()
{
	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for run_and_save_fg_cmd_to_file is not equal to [3] !"
	fi
	run_and_save_fg_cmd_to_file_func "$1" "$2" "$3,${force_disable_run_cmd}" "${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
}

run_and_save_bg_cmd_to_file()
{
	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for run_and_save_bg_cmd_to_file is not equal to [3] !"
	fi
	run_and_save_bg_cmd_to_file_func "$1" "$2" "$3,${force_disable_run_cmd}" "${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
}

# load_module "$module_name" "$options" "$reload".
# If "$reload" is 1, it means "rmmod ${module} && modprobe ${module}" when module has been loaded
# Otherwise, if the module has been loaded, it will not be loaded
load_module()
{
	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for load_module is not equal to [3] !"
	fi
	load_module_func "$1" "$2" "$3" "${sudo_cmd}" "${force_disable_run_cmd},${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
}

# load_cavalry "$cv_arch_list" "$arch_name" "$cavalry_module_reload" "$cavalry_load_reload"
load_cavalry()
{
	if [ "$#" != "4" ]; then
		print_error "The number[$#] of input parameters for load_cavalry is not equal to [4] !"
	fi

	local cavalry_module_reload && local cavalry_load_reload
	cavalry_module_reload="$3" && cavalry_load_reload="$4"

	load_cavalry_module_func "$1" "$2" "${cavalry_module_reload}" "${sudo_cmd}" \
			"${force_disable_run_cmd},${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
	cavalry_load_func "$1" "$2" "${cavalry_load_reload}" \
			"${force_disable_run_cmd},${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
}

# reallocate_memory_part_size "$overlay_part_id,$overlay_part_size,overlay_region(or null)" "$blur_part_id,$blur_part_size,blur_region(or null)" "$usr_part_id,$usr_part_size,usr_region(or null)"
reallocate_memory_part_size()
{
	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for reallocate_memory_part_size is not equal to [3] !"
	fi
	reallocate_memory_part_size_func "$1" "$2" "$3" "${force_disable_run_cmd},${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
}

reset_system()
{
	reset_system_func "${save_log_flag},${RUN_EAZYAI_VIDEO_LOG}"
}

start_create_sh_script()
{
	# Add the script header
	rm -rf ${RUN_EAZYAI_VIDEO_SCRIPT}
	echo -e "#!/bin/bash\n" > ${RUN_EAZYAI_VIDEO_SCRIPT}

	# For the generated script to run independently
	echo -e "\n##############################################################################################################" >> ${RUN_EAZYAI_VIDEO_SCRIPT}
	echo -e "### These functions are saved so that the generated script can run independently" >> ${RUN_EAZYAI_VIDEO_SCRIPT}

	save_check_rval_func_to_file "${RUN_EAZYAI_VIDEO_SCRIPT}"

	echo -e "##############################################################################################################\n" >> ${RUN_EAZYAI_VIDEO_SCRIPT}
}

end_create_sh_script()
{
	echo -e "\n" >> ${RUN_EAZYAI_VIDEO_SCRIPT}

	echo -e "\n#end\n" >> ${RUN_EAZYAI_VIDEO_SCRIPT}
	chmod +x ${RUN_EAZYAI_VIDEO_SCRIPT}
}


set_source_buffer_param()
{
	#################### for vsrc_mode and main buffer, ratio 1/4x < ratio < 8x ####################
	if [ "${vsrc_mode}" = "0" ]; then
		lua_vsrc_mode="0"
		vsrc_w="${yuv_input_source_res%x*}" && vsrc_h="${yuv_input_source_res#*x}"
		print_info "!!! The vsrc_mode is 0 and set main_buf_res to ${yuv_input_source_res} by default !!!"
	else
		lua_vsrc_mode="$(check_and_convert_res "${vsrc_mode}" "${VIN_SUPPORTED_RES_LIST}" "vsrc_mode")"
		check_rval "${lua_vsrc_mode}" "check_and_convert_res for lua_vsrc_mode failed !"
		if [ "${LIMIT_VSRC_MAX_RES}" != "" ]; then
			check_res_max_limit "${LIMIT_VSRC_MAX_RES}" "${lua_vsrc_mode}" "limit_vsrc_on_${system_board_bsp_name}"
		fi
		vsrc_w="${lua_vsrc_mode%x*}" && vsrc_h="${lua_vsrc_mode#*x}"

		if [ "${yuv_input_flag}" = "1" ]; then
			lua_vsrc_mode="0"
			print_info "When YUV is input, set vsrc_mode to 0 and main_buf_res to [${vsrc_w}x${vsrc_h}]"
		fi
	fi
	lua_main_source_buf_w="${vsrc_w}"
	lua_main_source_buf_h="${vsrc_h}"
	main_buf_area=$((lua_main_source_buf_w * lua_main_source_buf_h))

	#################### for second buffer, ratio: 1/16x < ratio <= 1x, 720x4096, 1408x4096(cv5) ####################
	# The small buffer
	local second_input_w && local second_input_h # for check
	if [ "${lua_second_source_buf_in_w}" = "0" ]; then
		second_input_w="${lua_main_source_buf_w}"
	else
		second_input_w="${lua_second_source_buf_in_w}"
	fi
	if [ "${lua_second_source_buf_in_h}" = "0" ]; then
		second_input_h="${lua_main_source_buf_h}"
	else
		second_input_h="${lua_second_source_buf_in_h}"
	fi
	if [ "$((lua_second_source_buf_in_x + lua_second_source_buf_in_w))" -gt "${lua_main_source_buf_w}" ] || \
		[ "$((lua_second_source_buf_in_y + lua_second_source_buf_in_h))" -gt "${lua_main_source_buf_h}" ]; then
		print_error "The window of second_buffer_input cannot exceed main_source_buf !"
	fi

	if [ "${second_source_buf_res}" = "" ]; then
		lua_second_source_buf_w="${DEFAULT_SECOND_SOURCE_BUF_W}"
		lua_second_source_buf_h="${DEFAULT_SECOND_SOURCE_BUF_H}"
	else
		lua_second_source_buf_w="${second_source_buf_res%x*}"
		lua_second_source_buf_h="${second_source_buf_res#*x}"
	fi

	# second buffer cannot be larger or equal to the max zoom out factor 6 when large downscale disabled.
	# lua_main_source_buf_w >= 6 * lua_second_source_buf_w
	if [ "${second_input_w}" -ge $((6 * lua_second_source_buf_w)) ] || [ "${second_input_h}" -ge $((6 * lua_second_source_buf_h)) ]; then
		lua_extra_downscale_flag="1"
		print_info "Enable extra_downscale !"
	fi

	assert_source_buf_res_is_correct "${DEFAULT_SOURCE_BUF_ALIGN_RES}" "${DEFAULT_SOURCE_BUF_MIN_RES}" "${DEFAULT_SOURCE_BUF_MAX_RES}" \
		"${second_input_w}x${second_input_h}" "${lua_second_source_buf_w}x${lua_second_source_buf_h}" \
		"1/16,1" "0,1" "second_buf"
	# max is 720x4096, max is 1408x4096 on cv5
	if [ "${DEFAULT_SECOND_SOURCE_BUF_MAX_RES}" != "" ]; then
		check_res_max_limit "${DEFAULT_SECOND_SOURCE_BUF_MAX_RES}" "${lua_second_source_buf_w}x${lua_second_source_buf_h}" "second_buf"
	fi
	second_buf_area=$((lua_second_source_buf_w * lua_second_source_buf_h))

	#################### for third buffer, for HDMI, always default:1280x720, ratio: 1/8x < ratio < 8x ####################
	if [ "${enable_hdmi}" = "1" ]; then
		lua_third_source_buf_w=${DEFAULT_THIRD_SOURCE_BUF_W}
		lua_third_source_buf_h=${DEFAULT_THIRD_SOURCE_BUF_H}
		assert_source_buf_res_is_correct "${DEFAULT_SOURCE_BUF_ALIGN_RES}" "${DEFAULT_SOURCE_BUF_MIN_RES}" "${DEFAULT_SOURCE_BUF_MAX_RES}" \
			"${lua_main_source_buf_w}x${lua_main_source_buf_h}" "${lua_third_source_buf_w}x${lua_third_source_buf_h}" \
			"1/8,8" "0,0" "third_buf"
	else
		lua_third_source_buf_w=0
		lua_third_source_buf_h=0
	fi

	#################### for fourth buffer, only for stream_B ####################
	# ratio: 1/16x < ratio < 8x, normal max fourth buffer is 1280x4096
	# EFM is not from fourth buffer
	if [ "${enable_stream_B}" = "1" ] && [ "${stream_B_enable_efm}" = "0" ]; then
		lua_fourth_source_buf_w="${stream_B_res%x*}"
		lua_fourth_source_buf_h="${stream_B_res#*x}"

		assert_source_buf_res_is_correct "${DEFAULT_SOURCE_BUF_ALIGN_RES}" "${DEFAULT_SOURCE_BUF_MIN_RES}" "${DEFAULT_SOURCE_BUF_MAX_RES}" \
			"${lua_main_source_buf_w}x${lua_main_source_buf_h}" "${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}" \
			"1/16,8" "0,0" "fourth_buf"

		## normal max_fourth_buffer is 1280x4096, max is 2048x4096 on cv5
		## Since stream_res is an enumeration type(ENCODE_SUPPORTED_RES_LIST), only 1080p or 4K greater than the limitation
		## if it's 1080p, the script will add "--debug-stitched" to test_encode on the board that excludes cv5
		## if it's 4K, IAV will enable stitch automatically. So ignore the check
		if [ "${lua_fourth_source_buf_w}" -gt "1280" ] || [ "${lua_fourth_source_buf_h}" -gt "4096" ]; then
			echo "" # Ignore syntax errors
		fi
	else
		if [ "${fourth_source_buf_res}" != "" ]; then
			print_error "In the current script, the fourth buffer is only for stream_B, if user don’t have enable stream_B, there is no need to set fourth_source_buf !"
		fi
		lua_fourth_source_buf_w=0
		lua_fourth_source_buf_h=0
	fi

	#################### for fifth buffer, default:1280X720, ratio: 1/8x < ratio < 8x ####################
	# When VIN width <= 2048, the maximum is 2048; when 2048 < VIN width < 3840, the maximum is the same as VIN width
	if [ "${enable_pyramid_manual}" = "1" ] || [ "${enable_pyramid_auto}" = "1" ]; then
		if [ "${pyramid_input_buf_id}" = "4" ]; then
			if [ "${fifth_source_buf_res}" = "" ]; then
				lua_fifth_source_buf_w=${DEFAULT_FIFTH_SOURCE_BUF_W}
				lua_fifth_source_buf_h=${DEFAULT_FIFTH_SOURCE_BUF_H}
			else
				lua_fifth_source_buf_w=${fifth_source_buf_res%x*}
				lua_fifth_source_buf_h=${fifth_source_buf_res#*x}
			fi
			assert_source_buf_res_is_correct "${DEFAULT_SOURCE_BUF_ALIGN_RES}" "${DEFAULT_SOURCE_BUF_MIN_RES}" "${DEFAULT_SOURCE_BUF_MAX_RES}" \
				"${lua_main_source_buf_w}x${lua_main_source_buf_h}" "${lua_fifth_source_buf_w}x${lua_fifth_source_buf_h}" \
				"1/8,8" "0,0" "fifth_buf"
			if [ "${vsrc_w}" -le "2048" ] && [ "${lua_fifth_source_buf_w}" -gt "2048" ]; then
				print_error "lua_fifth_source_buf_w:[${lua_fifth_source_buf_w}] must be less than or equal to 2048 when vsrc_w:[${vsrc_w}] !"
			fi
			if [ "${vsrc_w}" -gt "2048" ] && [ "${lua_fifth_source_buf_w}" -gt "${vsrc_w}" ]; then
				print_error "lua_fifth_source_buf_w:[${lua_fifth_source_buf_w}] must be less than or equal to vsrc_w:[${vsrc_w}] !"
			fi
		else
			lua_fifth_source_buf_w=0
			lua_fifth_source_buf_h=0
		fi
	else
		if [ "${fifth_source_buf_res}" != "" ]; then
			print_error "In the current script, the fifth buffer is only for pyramid, if user don’t have enable pyramid, there is no need to set fifth_source_buf !"
		fi
		lua_fifth_source_buf_w=0
		lua_fifth_source_buf_h=0
	fi
}

set_stream_config_param()
{
	if [ "${yuv_input_flag}" = "1" ]; then # When yuv as input, fps is adaptive and lua_vsrc_fps is 0
		print_info "When yuv is used as input, fps is adaptive, please pay attention to the maximum performance of board."
	else
		if [ "${enable_stream_A}" = "1" ]; then
			if [ "$((stream_A_w * stream_A_h * lua_vsrc_fps))" -gt "${DEFAULT_MAX_STREAM_AREA}" ]; then
				print_error "stream_A is greater than DEFAULT_MAX_STREAM_AREA:[${DEFAULT_MAX_STREAM_AREA}]"
			fi
		fi
		if [ "${enable_stream_B}" = "1" ]; then
			if [ "$((stream_B_w * stream_B_h * lua_vsrc_fps))" -gt "${DEFAULT_MAX_STREAM_AREA}" ]; then
				print_error "stream_B is greater than DEFAULT_MAX_STREAM_AREA:[${DEFAULT_MAX_STREAM_AREA}]"
			fi
		fi
		if [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
			if [ "$(((stream_A_w * stream_A_h * lua_vsrc_fps) + (stream_B_w * stream_B_h * lua_vsrc_fps)))" -gt "${DEFAULT_MAX_STREAM_AREA}" ]; then
				print_error "stream_A + stream_B is greater than DEFAULT_MAX_STREAM_AREA:[${DEFAULT_MAX_STREAM_AREA}]"
			fi
		fi
	fi

	# for stream config in lua
	# no stream
	if [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ]; then
		lua_stream_0_max_w=${DEFAULT_MAX_STREAM_0_W}
		lua_stream_0_max_h=${DEFAULT_MAX_STREAM_0_H}
	# only stream_A
	elif [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
		lua_stream_0_max_w=${stream_A_w}
		lua_stream_0_max_h=${stream_A_h}
	# only stream_B, stream_0_config and stream_1_config are necessary when stream_B is enabled
	elif [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
		lua_stream_0_max_w=${stream_B_w}
		lua_stream_0_max_h=${stream_B_h}
		lua_stream_1_max_w=${stream_B_w}
		lua_stream_1_max_h=${stream_B_h}
	# stream_A and stream_B
	elif [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
		lua_stream_0_max_w=${stream_A_w}
		lua_stream_0_max_h=${stream_A_h}
		lua_stream_1_max_w=${stream_B_w}
		lua_stream_1_max_h=${stream_B_h}
	else
		print_error "Unknown status for stream config in lua !"
	fi

	if [ "${lua_second_source_buf_w}" = "0" ] || [ "${lua_second_source_buf_h}" = "0" ]; then
		second_source_buf_is_null="1"
	fi

	# Main buffer for stream_A
	if [ "${enable_stream_A}" = "1" ]; then
		if [ "${stream_A_w}" -gt "${lua_main_source_buf_w}" ] || [ "${stream_A_h}" -gt "${lua_main_source_buf_h}" ]; then
			print_error "The stream_A_res:[$stream_A_res] is greater than main_source_buf_res[${lua_main_source_buf_w}x${lua_main_source_buf_h}], please check \"--vsrc_mode \" !"
		fi
		if [ "${stream_A_enable_efm}" != "1" ]; then
			if [ "${stream_A_w}" -lt "${lua_main_source_buf_w}" ] || [ "${stream_A_h}" -lt "${lua_main_source_buf_h}" ]; then
				print_info "Warning: The stream is cropped from main_source_buf,
				\r  because stream_A_res:[$stream_A_res] is less than main_source_buf_res[${lua_main_source_buf_w}x${lua_main_source_buf_h}] !"
			fi
		fi
		stream_A_source_buf_id="0"
	fi
	# canvas_0 always exist, and canvas_buf and source_buf correspond one to one
	stream_A_canvas_buf_id="${stream_A_source_buf_id}"

	# stream_B only from fourth source buffer, stream_B_res and fourth_source_buffer_res are consistent
	# fourth_source_buf may be mapped to canvas_1, canvas_2 or canvas_3
	if [ "${enable_stream_B}" = "1" ]; then
		if [ "${second_source_buf_is_null}" = "1" ]; then
			if [ "${enable_hdmi}" = "1" ]; then
				stream_B_canvas_buf_id=2
			else
				stream_B_canvas_buf_id=1
			fi
		else
			if [ "${enable_hdmi}" = "1" ]; then
				stream_B_canvas_buf_id=3
			else
				stream_B_canvas_buf_id=2
			fi
		fi
	fi
}

set_pyramid_buffer_param()
{
	# for pyramid input buffer
	if [ "${pyramid_input_buf_id}" = "" ]; then
		pyramid_input_buf_id="${DEFAULT_PYRAMID_INPUT_BUF_ID}"
	fi

	# Note: If stream and pyramid want to get data from the same source_buf at the same time, it can only be main_source_buf
	lua_pyramid_input_buf_id="${pyramid_input_buf_id}"

	# Specify the pyramid frame rate, it must be less than idsp_fps
	# test_yuvcap -c 0 -P 0~0 -f ./ -r 8 -v # for pyramid 15fps, PTS should be about 6000, PTS [191176280-*6000*]
	if [ "${pyramid_frame_rate}" != "" ]; then
		lua_pyramid_frame_rate="
		frame_rate = ${pyramid_frame_rate},
		fps_locked_enable = 1,
		"
	fi

	# This script only supports main_buf or fifth_buf as the input of pyramid
	if [ "${enable_pyramid_auto}" = "1" ] || [ "${enable_pyramid_manual}" = "1" ]; then
		if [ "${lua_pyramid_input_buf_id}" = "0" ]; then
			if [ "${lua_main_source_buf_w}" = "0" ] || [ "${lua_main_source_buf_h}" = "0" ]; then
				print_error "pyramid_input_buf_id is 0, Please specify main source buffer !"
			fi
			pyramid_input_res="${lua_main_source_buf_w}x${lua_main_source_buf_h}"
		fi

		if [ "${lua_pyramid_input_buf_id}" = "4" ]; then
			if [ "${lua_fifth_source_buf_w}" = "0" ] || [ "${lua_fifth_source_buf_h}" = "0" ]; then
				print_error "pyramid_input_buf_id is 4, Please specify fifth source buffer !"
			fi
			pyramid_input_res="${lua_fifth_source_buf_w}x${lua_fifth_source_buf_h}"
		fi
	fi

	# for pyramid_scale_type
	if [ "${pyramid_scale_type}" = "" ];then
		lua_pyramid_scale_type="${DEFAULT_PYRAMID_SCALE_TYPE}"
	elif [ "${pyramid_scale_type}" = "0" ] || [ "${pyramid_scale_type}" = "1" ] || \
		[ "${pyramid_scale_type}" = "2" ]; then
		if [ "${pyramid_scale_type}" = "2" ] && [ "${enable_pyramid_layer_1_rescale_size}" != "1" ]; then
			print_error "Please set up pyramid_layer_1_rescale_size when pyramid_scale_type is 2 !"
		fi
		lua_pyramid_scale_type="${pyramid_scale_type}"
	else
		print_error "pyramid_scale_type is out of range[0, 2]!"
	fi

	# for manual_feed
	if [ "${enable_pyramid_manual}" = "1" ]; then
		lua_pyramid_manual_feed="1"
	else
		lua_pyramid_manual_feed="${DEFAULT_PYRAMID_MANUAL_FEED}"
	fi

	#for pyramid_item_num
	if [ "${pyramid_item_num}" = "" ]; then
		lua_pyramid_item_num="${DEFAULT_PYRAMID_ITEM_NUM}" # If value is 0, it will be set to the default value 6.
	else
		lua_pyramid_item_num="${pyramid_item_num}"
	fi

	# for lua_pyramid_layer_map
	if [ "${enable_pyramid_auto}" = "1" ] && [ "${enable_pyramid_manual}" != "1" ]; then
		lua_pyramid_layer_map="${pyramid_auto_map}"
	elif [ "${enable_pyramid_auto}" = "1" ] && [ "${enable_pyramid_manual}" = "1" ]; then
		print_error "Cannot set pyramid_auto_map and pyramid_manual_map at the same time !"
	elif [ "${enable_pyramid_auto}" != "1" ] && [ "${enable_pyramid_manual}" = "1" ]; then
		lua_pyramid_layer_map="${pyramid_manual_map}"
	elif [ "${enable_pyramid_auto}" != "1" ] && [ "${enable_pyramid_manual}" != "1" ]; then
		lua_pyramid_layer_map="${DEFAULT_PYRAMID_LAYER_MAP}"
	fi

	# for pyramid_layer_1_rescale_size
	if [ "${enable_pyramid_layer_1_rescale_size}" = "1" ]; then
		# check scale_type
		if [ "${lua_pyramid_scale_type}" != "2" ]; then
			print_error "rescale_size can be set only when pyramid_scale_type is 2 !"
		fi

		# For simplicity, limit pyramid to only get data from main or fifth buffer
		if [ "${lua_pyramid_input_buf_id}" = "0" ]; then
			pyramid_layer_0_w="${lua_main_source_buf_w}"
			pyramid_layer_0_h="${lua_main_source_buf_h}"
		elif [ "${lua_pyramid_input_buf_id}" = "4" ]; then
			pyramid_layer_0_w="${lua_fifth_source_buf_w}"
			pyramid_layer_0_h="${lua_fifth_source_buf_h}"
		else
			print_error "Unknown pyramid_input_buf_id:${lua_pyramid_input_buf_id} !"
		fi

		if [ "${pyramid_layer_1_rescale_size_w}" -gt "${pyramid_layer_0_w}" ] || [ "${pyramid_layer_1_rescale_size_h}" -gt "${pyramid_layer_0_h}" ] || \
			[ "${pyramid_layer_1_rescale_size_w}" -lt "$((pyramid_layer_0_w / 8))" ] || [ "${pyramid_layer_1_rescale_size_h}" -lt "$((pyramid_layer_0_h / 8))" ];
		then
			print_error "pyramid_layer_1_rescale_size is out of pyramid_layer_0_size ratio range[1/8x < ratio <= 1x] !"
		fi
		lua_pyramid_layer_1_rescale_size="rescale_size = {${pyramid_layer_1_rescale_size_w}, ${pyramid_layer_1_rescale_size_h}},"
		pyramid_layer_1_rescale_res="${pyramid_layer_1_rescale_size_w}x${pyramid_layer_1_rescale_size_h}"
	else
		lua_pyramid_layer_1_rescale_size=""
	fi

	# set layer_map_num
	if [ "${DEFAULT_PYRAMID_LAYER_MAP_NUM}" = "7" ]; then
		lua_pyramid_layer_7_crop_win_param="{
				crop_win = {0, 0, 0 ,0},
			},"
	fi
}

set_lua_canvas_buffer_config_params()
{
	if [ "${enable_hdmi}" = "1" ]; then
		if [ "${DEFAULT_VOUT_ID}" = "0" ]; then
			lua_canvas_buf_2_vout_id_param="vout_id = 0,"
		elif [ "${DEFAULT_VOUT_ID}" = "2" ]; then
			lua_canvas_buf_2_vout_id_param="vout_id = 2,"
		else
			lua_canvas_buf_2_vout_id_param="vout_id = 1,"
		fi
	fi

	# For canvas buffer align
	# NULL is disable, 0(default):align to 64 bytes; 1:align to 128 bytes; 2:align to 256 bytes; 3:align to 512 bytes
	if [ -n "${CANVAS_BUF_ALIGN_TYPE}" ]; then
		lua_canvas_1_align_cfg="
			src_buf_align_type_enable = 1,
			src_buf_align_type = ${CANVAS_BUF_ALIGN_TYPE},"
		print_info "!!! Warning: Add align_type[${CANVAS_BUF_ALIGN_TYPE}](0:64 bytes, 1:128 bytes, 2:256 bytes, 3:512 bytes) to canvas_1 so that CVflow can directly use the data from this canvas !"
	fi

	# for canvas manual feed
	if [ "${enable_canvas_manual_feed}" = "1" ]; then
		lua_canvas_1_manual_feed_cfg="manual_feed = 1,
		feed_frame_num = ${canvas_manual_feed_frame_num},"
		canvas_manual_feed_cfg_info="Enable canvas_manual_feed in [canvas_1], feed_frame_num is [${canvas_manual_feed_frame_num}] !"
	fi

	# Enable the external buffers which CVflow and DSP can share
	if [ "${ENABLE_EXTERNAL_MEMORY}" = "1" ]; then
		# the external memory of canvas_0 is enabled by default. And user can disable it with "--disable_canvas_0_ext_mem"
		if [ "${disable_canvas_0_ext_mem}" = "1" ]; then
			lua_canvas_0_ext_mem_cfg=""
		else
			lua_canvas_0_ext_mem_cfg="ext_mem = 1,"
			canvas_0_external_memory_info="Canvas_0 can be used for the source buffer of CV algorithm !"
		fi

		# check the external memory of canvas_1
		if [ "${second_source_buf_is_null}" != "1" ]; then
			lua_canvas_1_ext_mem_cfg="ext_mem = 1,"
			canvas_1_external_memory_info="Canvas_1 can be used for the source buffer of CV algorithm !"
		fi
	fi

	# Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K
	if [ "${MAIN_SOURCE_BUF_8K_DISABLE_EXTERNAL_MEMORY}" = "1" ]; then
		if [ "${lua_main_source_buf_w}x${lua_main_source_buf_h}" = "7680x4320" ] \
			&& [ "${lua_canvas_0_ext_mem_cfg}" != "" ]; then
			print_error "Due to the limitation of share memory, canvas_0_ext_mem cannot be enabled when main buffer is 8K !"
		fi
	fi
}

start_to_load_cavalry()
{
	if [ "${cavalry_unnecessary}" = "1" ] || [ "${ALWAYS_DO_NOT_LOAD_CAVALRY}" = "1" ]; then
		return 0
	else
		load_cavalry "${SUPPORTED_CV_ARCH_LIST}" "${AMBARELLA_ARCH}" "0" "0"
	fi
}

only_load_cavalry()
{
	force_disable_run_cmd="0"
	start_to_load_cavalry
	print_info "\n Load cavalry End !"
}

start_to_idle_mode()
{
	print_info "!!!!!!! System will enter IDLE mode !!!!!!!"

	echo "-- No need lua in idle mode" > ${RUN_EAZYAI_VIDEO_LUA}

	# Make sure DSP ucode is loaded.
	if [ "$(get_iav_state)" = "Init" ]; then
		run_and_save_fg_cmd_to_file "init.sh --na" "1" "run_save"
	fi

	run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --idle --nopreview ${g_extra_idle_param}" "1" "run_save"
	reset_system
}

start_modprobe_sensor_param()
{
	# ${vin} has been assigned value in check_and_reset_input_param()

	# check vin_addition
	# get vinc_id from vin_addition_param for check interrupt
	if [ "${vin_addition}" = "" ]; then
		if [ "${ADDTIONAL_VIN_OPTION}" != "" ]; then
			vin_addition_param="${ADDTIONAL_VIN_OPTION}"
		else
			vin_addition_param=""
		fi
	else
		vin_addition_param="${vin_addition}"
	fi

	 # Only for YUV Input
	if [ "${yuv_input_flag}" = "1" ]; then
		RAW_CAPTURE_FLAG_FOR_YUV_INPUT="raw_capture = 1,          -- only for YUV input"
	fi

	# set sensor_cmds
	local sensor_cmds
	sensor_cmds="${sudo_cmd} modprobe ${vin} ${vin_addition_param}"

	##### set up vin_prepare commands
	local vin_prepare_cmds
	if [ "${vin_prepare}" = "" ]; then
		if [ "${DEFAULT_VIN_PREPARE_CMD}" = "" ] || [ "${vin}" = "ambds" ]; then
			vin_prepare_cmds=""
		else
			vin_prepare_cmds="${sudo_cmd} ${DEFAULT_VIN_PREPARE_CMD} && "
		fi
	else
		if [ "${vin_prepare//' '/}" = "" ]; then
			vin_prepare_cmds=""    # vin_prepare are all spaces
		else
			vin_prepare_cmds="${vin_prepare} && "
		fi
	fi

	# run
	if [ "$(lsmod | grep "${vin}" |grep -v grep)" = "" ]; then
		run_and_save_fg_cmd_to_file "${vin_prepare_cmds}${sensor_cmds}" "1" "run_save"
	else
		run_and_save_fg_cmd_to_file "${vin_prepare_cmds}${sensor_cmds}" "1" "save"
	fi

	# get vsrc_id
	if [ "${force_disable_run_cmd}" = "1" ]; then
		lua_vsrc_id="0" # Unable to get vsrc_id if "modprobe xxx" is not running, force setting to 0
	else
		lua_vsrc_id="$(get_vsrc_id ${vin})"; check_rval "${lua_vsrc_id}" "${lua_vsrc_id}"
	fi
	print_info "Set vsrc_id to [${lua_vsrc_id}] !"
}

set_vout_profile()
{
	local local_vout_profile && local local_iav_state
	# vout_profile can only be set once(and the command can be executed only once) before entering preview
	# vout and stream share the internal memory of DSP, vout_profile default is 0
	if [ "${HAVE_VOUT_PROFILE}" = "1" ] && [ "${enable_hdmi}" = "1" ]; then
		######################## for cv25m_pinenut, cv28m_cashewnut###########################
		if [ "${VOUT_PROFILE}" != "default" ]; then
			# if "default" exists, vout_profile has not been set
			local_vout_profile="$(get_vout_profile)" && local_iav_state="$(get_iav_state)"
			if [ "$(echo "${local_vout_profile}" | grep 'default')" != "" ] && [ "${local_iav_state}" = "Init" ]; then
				run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --idle --nopreview --vout-profile ${VOUT_PROFILE}" "1" "run_save"
			else
				run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --idle --nopreview --vout-profile ${VOUT_PROFILE}" "1" "save"
			fi
		fi

		######################## normal board ########################
		if [ "${VOUT_PROFILE}" = "default" ]; then
			local_vout_profile="$(get_vout_profile)" && local_iav_state="$(get_iav_state)"
			if [ "${hdmi_w}" -gt "${VOUT_DEFAULT_PROFILE_MAX_WIDTH}" ]; then # width cannot exceed 1920 under profile[0]
				if [ "$(echo "${local_vout_profile}" | grep default)" != "" ] && [ "${local_iav_state}" = "Init" ]; then
					run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --idle --nopreview --vout-profile 1" "1" "run_save"
				else
					local pre_profile && pre_profile="$(echo "${local_vout_profile}" | tr -cd "0-9")"
					if [ "${pre_profile}" != "1" ]; then
						print_error "vout_profile[hdmi_w<${VOUT_DEFAULT_PROFILE_MAX_WIDTH}] was not set to 1 last time, it cannot be set again and cannot satisfy hdmi_w:[${hdmi_w}] !"
					else
						run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --idle --nopreview --vout-profile 1" "1" "save"
					fi
				fi
			fi
		fi
	fi
}

start_to_init_system()
{
	# In order to generate scripts based on the initial state of board each time
	# "init.sh --vin" will always load the DSP firmware. ucode cannot be loaded repeatedly
	# test_encode will boot DSP. When DSP is booted, DSP firmware cannot be loaded again. Else, DSP will hang right away.
	if [ "$(get_iav_state)" = "Init" ]; then
		run_and_save_fg_cmd_to_file "init.sh --na" "1" "run_save"
	else
		run_and_save_fg_cmd_to_file "init.sh --na" "1" "save"
	fi

	start_modprobe_sensor_param

	set_vout_profile

	# Restore the system to its initial state
	# For generate the script according to the initial state of the board
	if [ "${force_disable_run_cmd}" = "1" ]; then
		print_info "Enable not_run, don't run reset_system() !"
	else
		reset_system
	fi
}

start_to_modprobe_module_for_special_board()
{
	### If blur is enabled, we need to specify the VOUT_DEVICE to disable some functions shared by Blur and VOUT
	### so need to modprobe the modules related to VOUT_DEVICE
	if [ "${enable_hdmi}" = "1" ] || [ "${enable_blur}" = "1" ]; then
		# for cv28m_cashewnut, if the module has been loaded, it will not be loaded
		if [ "${LOAD_MODULE_LCD_R9611}" = "1" ]; then
			load_module "lcd_r9611" "${LOAD_MODULE_LCD_R9611_OPTIONS}" "0"
		fi

		# For cv25m_pinenut, "it66121" and "digital_vout output_mode=5" are loaded by default
		# if the module has been loaded, it will not be loaded
		if [ "${LOAD_MODULE_IT66121}" = "1" ]; then
			load_module "it66121" "" "0"
		fi
		if [ "${LOAD_MODULE_DIGITAL_VOUT}" = "1" ]; then
			load_module "digital_vout" "output_mode=5" "0"
		fi
	fi
}

start_reallocate_memory()
{
	# for reallocate memory
	local reallocate_mem_overlay_param && local reallocate_mem_blur_param && local reallocate_mem_usr_param
	reallocate_mem_overlay_param="null" && reallocate_mem_blur_param="null" && reallocate_mem_usr_param="null"

	if [ "${reallocate_mem}" != "" ]; then
		if [ "${enable_reallocate_overlay_mem}" = "1" ]; then
			reallocate_mem_overlay_param="${OVERLAY_MEM_PART_BUF_ID},${reallocate_overlay_mem_size},${OVERLAY_MEM_REGION}"
		fi

		if [ "${enable_reallocate_blur_mem}" = "1" ]; then
			reallocate_mem_blur_param="${BLUR_MEM_PART_BUF_ID},${reallocate_blur_mem_size},${BLUR_MEM_REGION}"
		fi

		if [ "${enable_reallocate_usr_mem}" = "1" ]; then
			reallocate_mem_usr_param="${USR_MEM_PART_BUF_ID},${reallocate_usr_mem_size},${USR_MEM_REGION}"
		fi

		reallocate_memory_part_size "${reallocate_mem_overlay_param}" "${reallocate_mem_blur_param}" "${reallocate_mem_usr_param}"
	fi
}

start_aaa_service()
{
	if [ "${force_disable_run_cmd}" = "1" ]; then
		run_and_save_bg_cmd_to_file "test_aaa_service -a > /dev/null &" "1" "save"
	else
		if [ "$(pgrep -f test_aaa_service)" = "" ]; then
			run_and_save_bg_cmd_to_file "test_aaa_service -a > /dev/null &" "1" "run_save"
		fi
	fi
}

start_to_set_dummy_latency_param()
{
	# For dummy_latency
	# Note: canvas_manual_feed and canvas_enc_dummy_latency cannot exist at the same time, and IAV will also check it.
	if [ "${enable_enc_dummy_latency}" = "1" ]; then
		lua_canvas_0_enc_dummy_latency="enc_dummy_latency = ${enc_dummy_latency},"
		# In the current script, canvas_1 will not be used for encoding or HDMI, so enc_dummy_latency is not necessary for canvas_1.
		lua_canvas_2_enc_dummy_latency="enc_dummy_latency = ${enc_dummy_latency},"
		lua_canvas_3_enc_dummy_latency="enc_dummy_latency = ${enc_dummy_latency},"
	fi
}

start_to_set_encode_mode_param()
{
	# Specify encode mode. 0: Advanced ISO mode, 5: HDR line interleaved mode.
	if [ "${specify_encode_mode}" = "1" ]; then
		encode_mode_param="--enc-mode ${encode_mode}"
	else
		encode_mode_param="${DEFAULT_ENCODE_MODE_PARAMS}"
	fi
}

start_to_set_app_img_profile_param()
{
	# --app-img-profile [0~10] : The image 3A profile for different scenarios.
	# 0: IPC, 1: BWC, 2: ITS, 3: DVR, 4: DMS, 5: ADAS, 6: OMC, 7: EMIRROR, 8: STEREO,
	# 9: bypass ISP, 10: ROBOT. It has higher priority than Lua script configuration
	app_img_profile_param="--app-img-profile ${DEFAULT_IMG_3A_PROFILE_TYPE}"
}

start_to_set_frame_buffer()
{
	# For frame_buffer
	if [ "${fb_unnecessary}" = "0" ] && [ "${enable_hdmi}" != "1" ]; then
		fb_unnecessary="1"
		print_info "Set fb_unnecessary to 1 when disable hdmi !"
	fi

	if [ "${fb_unnecessary}" = "0" ]; then
		if [ "${fb_res}" = "" ]; then # fb_res is empty
			fb_w="${DEFAULT_FB_W}"
			fb_h="${DEFAULT_FB_H}"

			# osd cannot do downscale
			if [ "${fb_w}" -gt "${hdmi_w}" ] || [ "${fb_h}" -gt "${hdmi_h}" ]; then
				fb_w="${hdmi_w}"
				fb_h="${hdmi_h}"
				print_info "The fb_res[${fb_w}x${fb_h}] is greater than hdmi_res, adjust fb_res to [${hdmi_w}x${hdmi_h}] !"
			fi

			if [ "${fb_w}" -gt "1920" ] || [ "${fb_h}" -gt "1080" ]; then
				fb_w="1920"
				fb_h="1080"
				print_info "Current fb_res is greater than 1920x1080, set fb_res to [1920x1080] !"
			fi

			fb_res="$(check_and_convert_res "${fb_w}x${fb_h}" "${FB_SUPPORTED_RES_LIST}" "fb_res")"
			check_rval "${fb_res}" "check_and_convert_res for fb_res failed !"
			print_info "Automatically set fb_res to [${fb_res}] !"
		else
			# fb_res is not empty, the format of fb_res has been checked before
			if [ "${fb_w}" -gt "${hdmi_w}" ] || [ "${fb_h}" -gt "${hdmi_h}" ]; then
				print_error "The [fb_res:${fb_res}] can't be greater than [hdmi_res:${hdmi_res}] !"
			fi
		fi

		# modprobe ambarella_fb
		load_module "ambarella_fb" "resolution=${fb_res} mode=clut8bpp buffernum=${fb_num}" "1"

		# For ors
		if [ "${DEFAULT_NEED_ORS_FOR_VOUT_FB}" = "1" ]; then
			# CV5x has dedicated blur hardware.
			# For CV2x, only one OSD scaler, but both "--ors" and "blur" need to enable "OSD scaler", and "idle" does not clear the status of "OSD scaler"
			# To avoid errors about "blur  --> idle --> ors"
			# So always add "--blur-enable 0" to disable "blur" before try to enable "--ors"
			ors_param="--ors ${hdmi_res} --blur-enable 0"
		else # use vout_lua on cv5
			ors_param=""
			OSD_RESCALER_FOR_VOUT_LUA="enable"
			OSD_RESCALER_W_FOR_VOUT_LUA="${hdmi_w}"
			OSD_RESCALER_H_FOR_VOUT_LUA="${hdmi_h}"
		fi
	else  # fb is unnecessary
		ors_param=""
		# set it for vout_lua
		fb_w="0"
		fb_h="0"
	fi
}

start_to_set_hdmi_param()
{
	# For HDMI params
	if [ "${enable_hdmi}" = "1" ]; then
		if [ "${hdmi_w}" -gt "${lua_main_source_buf_w}" ] || [ "${hdmi_h}" -gt "${lua_main_source_buf_h}" ]; then
			print_error "The output resolution of HDMI[${hdmi_res}] is larger than vsrc[${lua_main_source_buf_w}x${lua_main_source_buf_h}], \
			\n\r\t please check the setting of \"--vsrc_mode \" !"
		fi

		### VOUT always need mixer
		if [ "${VOUT_DEVICE}" = "mipi_dsi" ]; then # for cv28m_cashewnut
			hdmi_param="--mipi_dsi ${hdmi_res} --mixer 1 --blur-enable 0"
		elif [ "${VOUT_DEVICE}" = "lcd" ]; then # for cv25m_pinenut
			hdmi_param="--lcd ${hdmi_res} --yuv422 1 --mixer 1 --blur-enable 0"
		elif [ "${VOUT_DEVICE}" = "vout_lua" ]; then # for cv5_timn
			hdmi_param="--vout-cfg ${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}"
		else
			hdmi_param="--hdmi ${hdmi_res} --mixer 1 --blur-enable 0"
		fi
	else
		hdmi_param=""
	fi
}

start_to_set_efr_param()
{
	if [ "${enable_efr}" = "1" ]; then
		efr_param="--enc-raw-nv12 1 --raw-capture 1"

		### For lua
		lua_virt_mode_cfg_for_vsrc="
	virt_mode_cfg_enable = 1,
	virt_mode_cfg = virt_mode_cfg_0,"
	fi
}

start_to_set_stream_param()
{
	# If the biggest stream resolution is 8K, please add "--gop 2" option for all streams when start encoding streams.
	# IAV will add it automatically.

	# For EFM
	if [ "${stream_A_enable_efm}" = "1" ]; then
		stream_A_canvas_buf_id="${EFM_SRC_BUFFER}"
		if [ "${stream_A_efm_num}" = "" ]; then
			stream_A_efm_num="${DEFAULT_EFM_BUF_NUM}"
		fi

		local stream_A_efm_w && local stream_A_efm_h
		stream_A_efm_w=${stream_A_res%x*}
		stream_A_efm_h=${stream_A_res#*x}
		lua_stream_0_efm_cfg="
        efm_enable = 1, -- 0: disable; 1: enable
        efm_skip_waiting = 1, -- Enable skip waiting for DSP's response when starting/stopping EFM streams.
        efm_buf_num = ${stream_A_efm_num}, -- buffer number should at range [3-10]
        efm_size = {${stream_A_efm_w}, ${stream_A_efm_h}}, \
        "
	fi
	if [ "${stream_B_enable_efm}" = "1" ]; then
		stream_B_canvas_buf_id="${EFM_SRC_BUFFER}"
		if [ "${stream_B_efm_num}" = "" ]; then
			stream_B_efm_num="${DEFAULT_EFM_BUF_NUM}"
		fi

		local stream_B_efm_w && local stream_B_efm_h
		stream_B_efm_w=${stream_B_res%x*}
		stream_B_efm_h=${stream_B_res#*x}
		lua_stream_1_efm_cfg="
        efm_enable = 1, -- 0: disable; 1: enable
        efm_skip_waiting = 1, -- Enable skip waiting for DSP's response when starting/stopping EFM streams.
        efm_buf_num = ${stream_B_efm_num}, -- buffer number should at range [3-10]
        efm_size = {${stream_B_efm_w}, ${stream_B_efm_h}}, \
        "
	fi

	# EFM from IAV_PART_USR
	if [ "${stream_A_enable_efm}" = "1" ] || [ "${stream_B_enable_efm}" = "1" ]; then
		local iav_part_usr
		iav_part_usr=$(grep -w IAV_PART_USR < /proc/ambarella/cma | awk '{print $3}' | cut -d "(" -f 1)
		if [ -z "${iav_part_usr}" ]; then
			print_error "Please malloc IAV_PART_USR memory for EFM !"
		fi
	fi

	# get encode_type_param
	if [ -n "${stream_A_encode_type}" ]; then
		stream_A_encode_type_param="$(convert_enc_type_to_enc_type_param "${stream_A_encode_type}")"
		check_rval "${stream_A_encode_type_param}" "Get stream_A_encode_type_param failed !"
	fi
	if [ -n "${stream_B_encode_type}" ]; then
		stream_B_encode_type_param="$(convert_enc_type_to_enc_type_param "${stream_B_encode_type}")"
		check_rval "${stream_B_encode_type_param}" "Get stream_B_encode_type_param failed !"
	fi

	# For stream params
	if [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ]; then
		stream_param=""
	elif [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
		stream_param="-A -b ${stream_A_canvas_buf_id} -${stream_A_encode_type_param} ${stream_A_res} -e"
	elif [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
		stream_param="-B -b ${stream_B_canvas_buf_id} -${stream_B_encode_type_param} ${stream_B_res} -e"
	elif [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
		stream_param="-A -b ${stream_A_canvas_buf_id} -${stream_A_encode_type_param} ${stream_A_res} -e -B -b ${stream_B_canvas_buf_id} -${stream_B_encode_type_param} ${stream_B_res} -e"
	else
		print_error "Unknown configurations for stream_param !"
	fi
}

start_to_set_blur_param()
{
	# For Blur params
	if [ "${enable_blur}" = "1" ]; then
		if [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ]; then
			print_error "Please enable stream, blur is displayed on the stream !"
		fi

		if [ "${enable_hdmi}" = "1" ]; then
			print_error "After the blur is enabled, this script limits the hdmi output, so don't set hdmi parameters !"
		fi

		if [ "${ENABLE_BLUR_FROM_PYRAMID_IN_CANVAS}" = "1" ]; then
			# Set the option of blur-enable in lua
			blur_param=""
			lua_canvas_0_blur_enable="blur_enable = 1,"
			lua_canvas_3_blur_enable="blur_enable = 1,"

			# layer_6->layer_0 ==> 111 1111, enable all possible layers(layer_6,layer_5 and layer_4 ==> hex:0x70) for blur
			if [ "$((lua_pyramid_layer_map & (1 << 6)))" = "0" ]; then
				lua_pyramid_layer_map="$(dec2hex "$((lua_pyramid_layer_map | (1 << 6)))")"
			fi
			if [ "$((lua_pyramid_layer_map & (1 << 5)))" = "0" ]; then
				lua_pyramid_layer_map="$(dec2hex "$((lua_pyramid_layer_map | (1 << 5)))")"
			fi
			if [ "$((lua_pyramid_layer_map & (1 << 4)))" = "0" ]; then
				lua_pyramid_layer_map="$(dec2hex "$((lua_pyramid_layer_map | (1 << 4)))")"
			fi
			# pyramid_scale_type cannot be set to 0 (1/sqrt(2)) when enable_blur, IAV will check it.
			if [ "${enable_pyramid_scale_type}" = "1" ]; then
				if [ "${lua_pyramid_scale_type}" = "0" ]; then
					print_error "pyramid_scale_type cannot be set to 0 (1/sqrt(2)) when enable_blur, IAV will check it."
				fi
			else
				lua_pyramid_scale_type="1"
				print_info "!!! Note that pyramid_scale_type is set to 1 for blur !"
			fi
			# The following Channel Configuration for single channel is fixed
			extra_channel_0_config_for_blur="
	enable_group = 1,
	group_idx = 0,
	group_order_idx = 0,"

			print_info "\n Note: For different pyramid parameters, the effect of blur will be different."
			print_info "\tFor current blur, pyramid_input_buf_id:[${lua_pyramid_input_buf_id}], pyramid_scale_type:[${lua_pyramid_scale_type}], pyramid_map:[${lua_pyramid_layer_map}]"
		else
			# CV5x has dedicated blur hardware.
			# 1. For CV2x, only one OSD scaler, but both "--ors" and "blur" need to enable "OSD scaler", and "idle" does not clear the status of "OSD scaler"
			# To avoid errors about "ors  --> idle --> blur"
			# So always add "--hdmi 1080p --disable-ors" to disable "ors" before try to enable blur
			# 2. Disable the mixer of vout for blur.
			if [ "${VOUT_DEVICE}" = "mipi_dsi" ]; then # for cv28m_cashewnut
				disable_vout_func_for_blur_param="--mipi_dsi 720p --mixer 0 --disable-ors"
			elif [ "${VOUT_DEVICE}" = "lcd" ]; then # for cv25m_pinenut
				disable_vout_func_for_blur_param="--lcd 720p --mixer 0 --disable-ors"
			else
				disable_vout_func_for_blur_param="--hdmi 720p --mixer 0 --disable-ors"
			fi

			blur_param="--blur-enable 1 --blur-vout-mixer 0 ${disable_vout_func_for_blur_param}"
		fi
	else
		blur_param=""
	fi
}

start_to_create_lua()
{
	if [ ! -f "${RUN_EAZYAI_VIDEO_CREATE_LUA_SCRIPT}" ]; then
		print_error "Can't find \"${RUN_EAZYAI_VIDEO_CREATE_LUA_SCRIPT}\" !"
	fi

	# Create lua
	if [ -f "${customer_lua}" ]; then
		cp "${customer_lua}" "${RUN_EAZYAI_VIDEO_LUA}"
		chmod a+r "${RUN_EAZYAI_VIDEO_LUA}"
	else
		source "${RUN_EAZYAI_VIDEO_CREATE_LUA_SCRIPT}"
	fi

	# For vout_hdmi_lua in cv5
	if [ "${NEED_VOUT_HDMI_LUA_FLAG}" = "1" ]; then
		if [ -f "${customer_vout_lua}" ]; then
			cp "${customer_vout_lua}" "${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}"
			chmod a+r "${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}"
		else
			source "${RUN_EAZYAI_VIDEO_CREATE_LUA_SCRIPT}"
		fi
	fi
}

start_to_set_special_cases_param()
{
	## For special cases
	if [ "${img_scale}" = 1 ]; then
		if [ "${SET_IMG_SCALE_RES_FLAG}" = "1" ]; then
			img_scale_param="-L --btype off --img-scale 1 --img-scale-format 0 --img-scale-max-in 720x480 --img-scale-max-out 224x224"
		else
			img_scale_param="-L --btype off --img-scale 1 --img-scale-max-in-w 720 --img-scale-max-out-w 224"
		fi
	fi

	## The vsrc(VIN_SUPPORTED_RES_LIST) is an enumeration type.
	## If VIN is greater than 3M, debug-stitched will be automatically opened, so 4K will enable stitch automatically
	## The normal max_fourth_buffer is 1280x4096, max is 2048x4096 on cv5
	## Since stream_res is an enumeration type(ENCODE_SUPPORTED_RES_LIST), only 1080p or 4K greater than the limitation
	## If stream_res and vsrc is 1080p, the script need to add "--debug-stitched" to test_encode on the board that excludes cv5
	if [ "${lua_vsrc_mode}" = "1920x1080" ]; then
		if [ "${enable_stream_B}" = "1" ] && [ "${stream_B_res}" = "1920x1080" ] \
			&& [ "${DEFAULT_ENABLE_DEBUG_STITCH}" = "0" ]; then
			stitch_param="--debug-stitched 1"
		fi
	fi
	## For special cases
}

start_test_encode()
{
	# test_encode
	if [ "${enable_preview}" = "1" ]; then
		run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --resource-cfg ${RUN_EAZYAI_VIDEO_LUA} ${app_img_profile_param} ${g_extra_encode_param}" "1" "run_save"
	else
		run_and_save_fg_cmd_to_file "${TEST_ENCODE_CMD} --resource-cfg ${RUN_EAZYAI_VIDEO_LUA} ${hdmi_param} ${efr_param} ${blur_param} ${ors_param} ${stream_param} ${encode_mode_param} ${img_scale_param} ${stitch_param} ${app_img_profile_param} ${g_extra_encode_param}" "1" "run_save"
	fi
}

start_rtsp_server()
{
	if [ "${enable_stream_A}" = "1" ] || [ "${enable_stream_B}" = "1" ]; then
		if [ "${force_disable_run_cmd}" = "1" ]; then
			run_and_save_bg_cmd_to_file "rtsp_server &" "1" "save"
		else
			if [ "$(pgrep -f rtsp_server)" = "" ]; then
				run_and_save_bg_cmd_to_file "rtsp_server &" "1" "run_save"
			fi
		fi
	fi
}

start_load_cavalry_hotlink_slot_file()
{
	if [ "${cavalry_hotlink_file}" != "" ]; then
		if [ -z "$(command -v cavalry_load)" ]; then
			print_error "Unable to find command cavalry_load !"
		fi
		if [ ! -e "${cavalry_hotlink_file}" ]; then
			print_error "The cavalry_hotlink_file[${cavalry_hotlink_file}] does not exist !"
		fi

		run_and_save_fg_cmd_to_file "cavalry_load -e ${cavalry_hotlink_file}" "1" "run_save"
	fi
}

print_warning_and_save_hint_code_for_customized_lua()
{
	if [ -f "${customer_lua}" ]; then
		print_info "\n### Use customer-defined lua: [${customer_lua}]"
	fi

	if [ "${NEED_VOUT_HDMI_LUA_FLAG}" = "1" ] && [ -f "${customer_vout_lua}" ]; then
		print_info "\n### Use customer-defined vout_lua: [${customer_vout_lua}]"
	fi

	print_info "\r### !!! Please refer to the following commands and create new commands based on customized lua, and then continue to run them !!! ### \n \
			\r### ${TEST_ENCODE_CMD} --resource-cfg ${customer_lua} ${hdmi_param} ${blur_param} ${ors_param} ${stream_param} \
					${encode_mode_param} ${img_scale_param} ${stitch_param} ${app_img_profile_param} ${g_extra_encode_param}"
	if [ "${enable_stream_A}" = "1" ] || [ "${enable_stream_B}" = "1" ]; then
		print_info "\r### rtsp_server &"
	fi
	print_info ""

	echo -e "### !!! Please refer to the following commands and create new commands based on customized lua, and then continue to run them !!! ###" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
	echo -e "### ${TEST_ENCODE_CMD} --resource-cfg ${customer_lua} ${hdmi_param} ${blur_param} ${ors_param} ${stream_param} \
				${encode_mode_param} ${img_scale_param} ${stitch_param} ${app_img_profile_param} ${g_extra_encode_param}" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"

	if [ "${enable_stream_A}" = "1" ] || [ "${enable_stream_B}" = "1" ]; then
		echo -e "### rtsp_server &" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
	fi
}

save_param_to_script_for_eazyai_video()
{
	# for idle mode, cavalry is loaded by default
	if [ "${enable_idle}" = "1" ]; then
		start_to_idle_mode
		start_to_load_cavalry
		return 0
	fi

	start_to_init_system

	start_to_modprobe_module_for_special_board

	start_to_load_cavalry

	start_reallocate_memory

	start_aaa_service

	### for test_encode
	start_to_set_dummy_latency_param
	start_to_set_encode_mode_param
	start_to_set_app_img_profile_param

	# set source buffer and pyramid buffer param
	set_source_buffer_param
	set_stream_config_param
	set_pyramid_buffer_param
	set_lua_canvas_buffer_config_params

	start_to_set_frame_buffer

	start_to_set_hdmi_param

	start_to_set_efr_param

	start_to_set_stream_param

	start_to_set_blur_param

	start_to_create_lua

	start_to_set_special_cases_param

	if [ "${customer_lua}" != "" ] || [ "${customer_vout_lua}" != "" ]; then
		print_warning_and_save_hint_code_for_customized_lua
		return 0
	fi

	start_test_encode

	start_rtsp_server

	start_load_cavalry_hotlink_slot_file
}

handle_generated_file()
{
	if [ ! -f "${RUN_EAZYAI_VIDEO_SCRIPT}" ]; then
		print_error "Can't find \"${RUN_EAZYAI_VIDEO_SCRIPT}\" !"
	fi

	if [ ! -f "${RUN_EAZYAI_VIDEO_LUA}" ]; then
		print_error "Can't find \"${RUN_EAZYAI_VIDEO_LUA}\" !"
	fi

	# for vout_lua
	if [ "${NEED_VOUT_HDMI_LUA_FLAG}" = "1" ]; then
		if [ ! -f "${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}" ]; then
			print_error "Can't find \"${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}\" !"
		fi
	fi

	if [ "${save_log_flag}" = "1" ]; then
		if [ ! -f "${RUN_EAZYAI_VIDEO_LOG}" ]; then
			print_error "Can't find \"${RUN_EAZYAI_VIDEO_LOG}\" !"
		fi
	fi

	if [ "${save_dmesg_flag}" = "1" ]; then
		dmesg > ${RUN_EAZYAI_VIDEO_DMESG} 2>&1
		if [ ! -f "${RUN_EAZYAI_VIDEO_DMESG}" ]; then
			print_error "Can't find \"${RUN_EAZYAI_VIDEO_DMESG}\" !"
		fi
	fi
}

check_final_state()
{
	# for check reallocate memory
	if [ "${enable_reallocate_overlay_mem}" = "1" ]; then
		check_cma_size "overlay" "${reallocate_overlay_mem_size}"
	fi
	if [ "${enable_reallocate_blur_mem}" = "1" ]; then
		check_cma_size "blur" "${reallocate_blur_mem_size}"
	fi
	if [ "${enable_reallocate_usr_mem}" = "1" ]; then
		check_cma_size "usr" "${reallocate_usr_mem_size}"
	fi

	# check iav_state
	local final_iav_state
	final_iav_state="$(get_iav_state)"
	if [ "${final_iav_state}" = "IDLE" ]; then
		print_info "The system is in [idle] mode !"
		return 0
	fi

	# check vin_idsp interrupt
	if [ "${vin}" != "ambds" ]; then
		local vinc_id_value && local vinc_id_param
		vinc_id_param="$(echo "${vin_addition_param}" | sed 's/ /\n/g' | grep vinc_id=)"
		if [ "${vinc_id_param}" = "" ]; then
			vinc_id_value="0"
		else
			vinc_id_value="${vinc_id_param#*=}"
		fi

		local interrupt_diff && local interrupt_num_0 && local interrupt_num_1
		interrupt_num_0="$(get_vin_idsp_interrupt_num "vin${vinc_id_value}_idsp")"; check_rval "${interrupt_num_0}" "Get interrupt_0_for_[vinc_id:${vinc_id_value}] failed !"
		sleep 1
		interrupt_num_1="$(get_vin_idsp_interrupt_num "vin${vinc_id_value}_idsp")"; check_rval "${interrupt_num_1}" "Get interrupt_1_for_[vinc_id:${vinc_id_value}]  failed !"
		interrupt_diff="$((interrupt_num_1 - interrupt_num_0))"

		if [ "${interrupt_diff}" = "0" ]; then
			print_error "Check dsp status failed, there is no change in the number of interrupts !"
		fi
	fi
}

get_info_from_system()
{
	# get pyramid info
	pyramid_all_layer_res=""   ### ${layer_0_w}x${layer_0_h},${layer_1_w}x${layer_1_h},${layer_2_w}x${layer_2_h}
	pyramid_valid_layer_num=0
	pyramid_valid_layer_dict=""    ### valid_index:res,valid_index:res
	local iav_state && iav_state="$(get_iav_state)"
	if [ "${iav_state}" = "Preview" ] || [ "${iav_state}" = "Encoding" ]; then
		pyramid_all_layer_res="$(get_pyramid_all_layer_res "${DEFAULT_PYRAMID_LAYER_MAP_NUM}")"
		check_rval "${pyramid_all_layer_res}" "Get pyramid_all_layer_res failed !"

		local index && local res && local w && local h
		for index in $(seq 0 "$((DEFAULT_PYRAMID_LAYER_MAP_NUM - 1))"); do
			res="$(echo "${pyramid_all_layer_res}" | cut -d , -f $((index + 1)))"
			w="${res%x*}"
			h="${res#*x}"
			if [ "${w}" -ne 0 ] && [ "${h}" -ne 0  ]; then   ## valid_layer
				if [ "${pyramid_valid_layer_dict}" = "" ]; then
					pyramid_valid_layer_dict="${index}:${res}"
				else
					pyramid_valid_layer_dict="${pyramid_valid_layer_dict}"",""${index}:${res}"
				fi
				pyramid_valid_layer_num="$((pyramid_valid_layer_num + 1))"
			fi
		done
	fi
}

start_create_video_info()
{
	if [ -f "${RUN_EAZYAI_VIDEO_CREATE_VIDEO_INFO_SCRIPT}" ] \
		&& [ -x "${RUN_EAZYAI_VIDEO_CREATE_VIDEO_INFO_SCRIPT}" ]; then
		source "${RUN_EAZYAI_VIDEO_CREATE_VIDEO_INFO_SCRIPT}"
	else
		print_error "\"${RUN_EAZYAI_VIDEO_CREATE_VIDEO_INFO_SCRIPT}\" does not exist or cannot be executed !"
	fi
}

print_summary()
{
	print_info "\n================================================================"
	print_info "Summary:"

	print_info "\n\t Current board name is: [${sys_get_board_name}], OS is: [${sys_get_os_name}]"
	if [ "${gen_ref_script}" = "1" ]; then
		print_info "\t Reference board name is: [${system_board_bsp_name}], OS is: [${system_board_os_name}]"
	fi

	if [ "${enable_idle}" = "1" ]; then
		print_info "\n\t Cavalry Status: [$(get_cavalry_status)]"
		print_info "\n\t DSP enters: [idle mode]\n"
		print_info "=============================================================="
		return 0
	fi

	print_info "\n\t VIN is: [${vin}]"
	print_info "\t Vsrc_mode is: [${lua_vsrc_mode}]"
	print_info "\t Vsrc_fps is: [${lua_vsrc_fps}]"

	if [ "${enable_preview}" = "1" ]; then
		print_info "\n\t DSP enters: [preview]"
	fi

	print_info "\n\t Cavalry Status: [$(get_cavalry_status)]"

	# Reallocate memory info
	if [ "${enable_reallocate_overlay_mem}" = "1" ] || [ "${enable_reallocate_blur_mem}" = "1" ] \
		|| [ "${enable_reallocate_usr_mem}" = "1" ]; then
		print_info "\n\t Reallocate memory info:"
	fi
	if [ "${enable_reallocate_overlay_mem}" = "1" ]; then
		print_info "\t\t Reallocate overlay memory to: [${reallocate_overlay_mem_size}]"
	fi
	if [ "${enable_reallocate_blur_mem}" = "1" ]; then
		print_info "\t\t Reallocate blur memory to: [${reallocate_blur_mem_size}]"
	fi
	if [ "${enable_reallocate_usr_mem}" = "1" ]; then
		print_info "\t\t Reallocate usr memory to: [${reallocate_usr_mem_size}]"
	fi

	if [ "${fb_unnecessary}" = "1" ]; then
		print_info "\n\t Framebuffer is: [unnecessary]"
	else
		print_info "\n\t Framebuffer is [necessary]:"
		print_info "\t\t Framebuffer id: [${DEFAULT_FB_ID}]"
		print_info "\t\t Framebuffer number: [${fb_num}]"
		print_info "\t\t Framebuffer resolution: [${fb_res}]"
	fi

	if [ "${enable_enc_dummy_latency}" = "1" ]; then
		print_info "\n\t The enc_dummy_latency is: [${enc_dummy_latency}]"
	fi

	if [ "${specify_encode_mode}" = "1" ]; then
		print_info "\n\t The encode_mode is: [${encode_mode}]"
	fi

	if [ "${enable_blur}" = "1" ]; then
		print_info "\n\t Blur is: [Enable]:"
		print_info "\t\t blur-vout-mixer is: [0]"
	fi

	# For canvas
	print_info "\n\t Canvas info: "
	# Only enabel preview
	if [ "${enable_preview}" = "1" ] && [ "${enable_hdmi}" != "1" ] \
			&& [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			print_info "\t There are [two] canvas_buffer:"
			print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
			print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			print_info "\t There are [one] canvas_buffer:"
			print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
		fi
	else
		# Only HDMI
		if [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [three] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
				print_info "\t\t [canvas_2, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				hdmi_canvas_id="2"
			else
				print_info "\t There are [two] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				hdmi_canvas_id="1"
			fi
		# HDMI and stream_A
		elif [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [three] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
				print_info "\t\t [canvas_2, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				hdmi_canvas_id="2"
			elif [ "${second_source_buf_is_null}" = "1" ]; then
				print_info "\t There are [two] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				hdmi_canvas_id="1"
			fi
		# HDMI and stream_B
		elif [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [four] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
				print_info "\t\t [canvas_2, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_3, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
				hdmi_canvas_id="2"
			elif [ "${second_source_buf_is_null}" = "1" ]; then
				print_info "\t There are [three] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_2, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
				hdmi_canvas_id="1"
			fi
		# HDMI and stream_A, stream_B
		elif [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [four] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
				print_info "\t\t [canvas_2, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_3, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
				hdmi_canvas_id="2"
			elif [ "${second_source_buf_is_null}" = "1" ]; then
				print_info "\t There are [three] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: prev  , resolution: ${lua_third_source_buf_w}x${lua_third_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_2, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
				hdmi_canvas_id="1"
			fi
		# Only stream_A
		elif [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [two] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
			elif [ "${second_source_buf_is_null}" = "1" ]; then
				print_info "\t There are [one] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
			fi
		# Only stream_B
		elif [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [three] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_2, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
			elif [ "${second_source_buf_is_null}" = "1" ]; then
				print_info "\t There are [two] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_1, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
			fi
		# Only stream_A and stream_B
		elif [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
			if [ "${second_source_buf_is_null}" != "1" ]; then
				print_info "\t There are [three] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				print_info "\t\t [canvas_1, type: encode, resolution: ${lua_second_source_buf_w}x${lua_second_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_2, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
			elif [ "${second_source_buf_is_null}" = "1" ]; then
				print_info "\t There are [two] canvas_buffer:"
				print_info "\t\t [canvas_0, type: encode, resolution: ${lua_main_source_buf_w}x${lua_main_source_buf_h}]"
				if [ "${stream_B_enable_efm}" != "1" ]; then # No EFM
					print_info "\t\t [canvas_1, type: encode, resolution: ${lua_fourth_source_buf_w}x${lua_fourth_source_buf_h}]"
				fi
			fi
		fi   ### End for hdmi/stream
	fi   ### End for enable_preview
	if [ "${enable_canvas_manual_feed}" = "1" ]; then
		print_info "\t ${canvas_manual_feed_cfg_info}"
	fi
	if [ "${ENABLE_EXTERNAL_MEMORY}" = "1" ]; then
		if [ "${canvas_0_external_memory_info}" != "" ]; then
			print_info "\t ${canvas_0_external_memory_info}"
		fi
		if [ "${canvas_1_external_memory_info}" != "" ]; then
			print_info "\t ${canvas_1_external_memory_info}"
		fi
	fi

	# For pyramid
	print_info "\n\t Pyramid info :"
	print_info "\t\t pyramid_input_buf_id: [${lua_pyramid_input_buf_id}]"
	print_info "\t\t pyramid_scale_type: [${lua_pyramid_scale_type}]"
	print_info "\t\t pyramid_manual_feed: [${lua_pyramid_manual_feed}]"
	print_info "\t\t pyramid_item_num: [${lua_pyramid_item_num}]"
	print_info "\t\t pyramid_layer_map: [${lua_pyramid_layer_map}]"
	if [ "${pyramid_all_layer_res}" != "" ]; then
		local pyramid_layer_idx && local pyramid_layer_res
		for pyramid_layer_idx in $(seq 0 "$((DEFAULT_PYRAMID_LAYER_MAP_NUM - 1))"); do
			pyramid_layer_res="$(echo "${pyramid_all_layer_res}" | cut -d "," -f "$((pyramid_layer_idx + 1))")"
			print_info "\t\t   pyramid_layer_${pyramid_layer_idx}_res: [${pyramid_layer_res}]"
		done
	fi

	# For HDMI
	if [ "${enable_hdmi}" = "1" ]; then
		print_info "\n\t There is [HDMI]:"
		print_info "\t\t [HDMI, from canvas_id: ${hdmi_canvas_id}, resolution: ${hdmi_res}]"
	fi

	# For stream
	if [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
		print_info "\n\t There is only [stream_A]:"
		print_info "\t\t [stream_A, from canvas_id: ${stream_A_canvas_buf_id}, resolution: ${stream_A_res}, type: ${stream_A_encode_type}]"
	elif [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
		print_info "\n\t There is only [stream_B]:"
		print_info "\t\t [stream_B, from canvas_id: ${stream_B_canvas_buf_id}, resolution: ${stream_B_res}, type: ${stream_B_encode_type}]"
	elif [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
		print_info "\n\t There are [stream_A] and [stream_B]:"
		print_info "\t\t [stream_A, from canvas_id: ${stream_A_canvas_buf_id}, resolution: ${stream_A_res}, type: ${stream_A_encode_type}]"
		print_info "\t\t [stream_B, from canvas_id: ${stream_B_canvas_buf_id}, resolution: ${stream_B_res}, type: ${stream_B_encode_type}]"
	else
		print_info "\n\t There is: [No stream]"
	fi

	# For generated files
	print_info "\n\t In the current case:"
	if [ "${gen_ref_script}" = "1" ]; then
		print_info "\t The file is generated with reference to [ ${system_board_bsp_name} ]"
		print_info "\t\t [generated reference shell script : ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_SCRIPT}]"
		print_info "\t\t [generated reference lua          : ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_LUA}]"
		if [ "${NEED_VOUT_HDMI_LUA_FLAG}" = "1" ]; then
			print_info "\t\t [generated reference vout_hdmi_lua: ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}]"
		fi
	else
		# script
		print_info "\t\t [shell script : ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_SCRIPT}]"

		# lua
		print_info "\t\t [lua          : ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_LUA}]"

		# vout_hdmi_lua
		if [ "${NEED_VOUT_HDMI_LUA_FLAG}" = "1" ]; then
			print_info "\t\t [vout_hdmi_lua: ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_VOUT_HDMI_LUA}]"
		fi

		# video info
		print_info "\t\t [video_info   : ${RUN_EAZYAI_VIDEO_FOLDER}/${EAZYAI_VIDEO_INFO_FILE}]"
	fi
	if [ "${save_log_flag}" = "1" ]; then
		print_info "\t\t [log          : ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_LOG}]"
	fi
	if [ "${save_dmesg_flag}" = "1" ]; then
		print_info "\t\t [dmesg        : ${RUN_EAZYAI_VIDEO_FOLDER}/${RUN_EAZYAI_VIDEO_DMESG}]"
	fi

	# the customized directory to save created files
	if [ "${save_dir}" != "" ]; then
		print_info "\n\t Customized directory for saving files: "

		print_info "\t\t [Customized directory : ${save_dir}]"
		local file_names
		if [ "${save_log_flag}" = "1" ]; then file_names=", ${RUN_EAZYAI_VIDEO_LOG}"; fi
		if [ "${save_dmesg_flag}" = "1" ]; then file_names="${file_names}, ${RUN_EAZYAI_VIDEO_DMESG}"; fi
		print_info "\t\t [Files                : ${RUN_EAZYAI_VIDEO_SCRIPT}, ${RUN_EAZYAI_VIDEO_LUA}${file_names}]"
	fi

	print_info "================================================================"
}

main()
{
	set_save_params
	set_system_bsp_board_name
	# From eazyai_video_cfg.sh, set default parameters according to system_board_bsp_name
	set_default_params
	set_global_params

	if [ "${enable_load_cavalry}" = "1" ]; then
		only_load_cavalry
		exit 0
	fi

	check_and_reset_input_param

	start_create_sh_script
	save_param_to_script_for_eazyai_video
	end_create_sh_script

	handle_generated_file

	if [ "${customer_lua}" != "" ] || [ "${customer_vout_lua}" != "" ]; then
		exit 0
	fi

	if [ "${force_disable_run_cmd}" = "1" ]; then
		print_info "+++ Only generate the reference script, do not run the generated script +++"
	else
		check_final_state
	fi

	get_info_from_system

	start_create_video_info

	if [ "${close_summary_info}" != "1" ]; then
		print_summary
	fi

	if [ "${force_disable_run_cmd}" = "1" ]; then
		print_info "[eazyai_video.sh]The reference script is generated successfully !"
	else
		print_info "[eazyai_video.sh]Initialization successful on [${sys_get_board_name}] !"
	fi

	if [ "${save_dir}" != "" ]; then
		cp -rf ${RUN_EAZYAI_VIDEO_FOLDER}/* "${save_dir}"
	fi
}

main
