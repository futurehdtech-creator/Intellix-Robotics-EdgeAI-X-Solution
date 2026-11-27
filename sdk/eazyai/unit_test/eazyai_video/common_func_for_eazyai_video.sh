#!/bin/bash
#
# common_func_for_eazyai_video.sh
#
# History:
#	2021/08/26 - [Qiangqiang Zhang] created file
#
# Copyright (c) 2021 Ambarella International LP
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
#
# shellcheck disable=SC1090,SC1091,SC2009,SC2012,SC2028,SC2129,SC2034,SC2154,SC2181,SC2016
#
# Execute the following command on the command line to check the shell script
# 	build $ shellcheck common_func_for_eazyai_video.sh
#################################################################################################


# Need sensor support, common case
# From enum amba_video_mode{} in iav_common.h
VIN_SUPPORTED_RES_LIST="vga \n 640x480 \n 480p \n 720x480 \n 720p \n 1280x720 \n wxga \n 1280x800 \n \
	1080p \n 1920x1080 \n 1920x1536 \n 4K \n qfhd \n 2160p \n 3840x2160 \n 8K \n 7680x4320"

# Follow ambhdmi_drv.c
# HDMI: 480P/720P/1080P/2160P
VOUT_SUPPORTED_RES_LIST="480p \n 720x480 \n 720p \n 1280x720 \n 1280x800 \n 1080p \n 1920x1080 \n \
	4K \n qfhd \n 2160p \n 3840x2160 \n 8K \n 7680x4320"

# Common resolution, generally not more than 1080p
FB_SUPPORTED_RES_LIST="320x180 \n 480p \n 720x480 \n 720p \n 1280x720 \n 1280x800 \n 1080p \n 1920x1080"

# Common resolution, from digital.c
LCD_SUPPORTED_RES_LIST="480p \n 720x480 \n 720p \n 1280x720 \n 1080p \n 1920x1080"

# Common resolution
MIPI_DSI_SUPPORTED_RES_LIST="720p \n 1280x720 \n 1080p \n 1920x1080"

# Common resolution, from stream_cfg.c
# Stream: 4x4 alignment, MAX is 7680x4320, MIN is 320x240
ENCODE_SUPPORTED_RES_LIST="vga \n 640x480 \n 480p \n 720x480 \n 720p \n 1280x720 \n wxga \n 1280x800 \n \
	1080p \n 1920x1080 \n 1080x1080 \n 1920x1536 \n 4K \n qfhd \n 2160p \n 3840x2160 \n 8K \n 7680x4320"

EAZYAI_VIDEO_FUNC_RETURN_ERROR="Eazyai_video_return_error : "


PROMPT_FOR_RUNNING_CMD_ERROR="\
Please try to get more information from \"eazyai_video.sh --help\" and \"dmesg\" first to debug the issue, or ping Ambarella support team for more help."

# print_error $msg
print_error()
{
	div_str="===================================================================="
	echo -e "\033[31m ERROR: $1 \033[0m"
	echo -e "\033[31m $div_str \033[0m"

	eval "${CUSTOMIZED_SAVE_ERROR_LOG_FUNC}"

	exit 1
}

# print_error_with_flag $msg
# Add error flags for checking
print_error_with_flag()
{
	echo -e "${EAZYAI_VIDEO_FUNC_RETURN_ERROR} $1 "

	eval "${CUSTOMIZED_SAVE_ERROR_LOG_FUNC}"

	exit 1
}

# print_run_cmd_error $msg
print_run_cmd_error()
{
	div_str="===================================================================="
	echo -e "\033[31m ERROR: $1 \033[0m"
	echo -e "\033[31m $PROMPT_FOR_RUNNING_CMD_ERROR \033[0m"
	echo -e "\033[31m $div_str \033[0m"

	eval "${CUSTOMIZED_SAVE_ERROR_LOG_FUNC}"

	exit 1
}

# print_info $msg
print_info()
{
	echo -e "\033[32m $1 \033[0m"

	eval "${CUSTOMIZED_SAVE_INFO_LOG_FUNC}"
}

# print_info_no_new_line $msg
print_info_no_new_line()
{
	echo -e -n "\033[32m $1 \033[0m"

	eval "${CUSTOMIZED_SAVE_INFO_LOG_FUNC}"
}

# print_error_no_exit $msg
print_error_no_exit()
{
	div_str="===================================================================="
	echo -e "\033[31m ERROR: $1 \033[0m"
	echo -e "\033[31m $div_str \033[0m"

	eval "${CUSTOMIZED_SAVE_ERROR_LOG_FUNC}"
}

# print_with_red $msg
print_with_red()
{
	echo -e "\033[31m $1 \033[0m"

	eval "${CUSTOMIZED_SAVE_INFO_LOG_FUNC}"
}

# print_info_no_newline $msg
print_info_no_newline()
{
	echo -e -n "\033[32m $1\033[0m"

	eval "${CUSTOMIZED_SAVE_INFO_LOG_FUNC}"
}

# check_rval $rval $msg
check_rval()
{
	local rval && local msg
	rval="$1" && msg="$2"

	if [ "$(echo "${rval}" | grep "${EAZYAI_VIDEO_FUNC_RETURN_ERROR}")" != "" ]; then
		print_error "${msg}"
	fi
}

# Check ENV
check_environment()
{
	local CHECK_ENV && CHECK_ENV=""
	if [ -z "$(command -v getopt)" ]; then
		CHECK_ENV+="getopt,"
	fi
	if [ -z "$(command -v dmesg)" ]; then
		CHECK_ENV+="dmesg,"
	fi
	if [ -z "$(command -v lsmod)" ]; then
		CHECK_ENV+="lsmod,"
	fi
	if [ -z "$(command -v modprobe)" ]; then
		CHECK_ENV+="modprobe,"
	fi
	if [ -z "$(command -v modinfo)" ]; then
		CHECK_ENV+="modinfo,"
	fi
	if [ -z "$(command -v rmmod)" ]; then
		CHECK_ENV+="rmmod,"
	fi
	if [ -z "$(command -v killall)" ]; then
		CHECK_ENV+="killall,"
	fi
	if [ -z "$(command -v ps)" ]; then
		CHECK_ENV+="ps,"
	fi
	if [ -z "$(command -v grep)" ]; then
		CHECK_ENV+="grep,"
	fi
	if [ -z "$(command -v pgrep)" ]; then
		CHECK_ENV+="pgrep,"
	fi
	if [ -z "$(command -v awk)" ]; then
		CHECK_ENV+="awk,"
	fi
	if [ -z "$(command -v cut)" ]; then
		CHECK_ENV+="cut,"
	fi
	if [ -z "$(command -v tr)" ]; then
		CHECK_ENV+="tr,"
	fi
	if [ -z "$(command -v sed)" ]; then
		CHECK_ENV+="sed,"
	fi
	if [ -z "$(command -v uname)" ]; then
		CHECK_ENV+="uname,"
	fi

	if [ -n "${CHECK_ENV}" ]; then
		print_error "Check env error, please install \"${CHECK_ENV%,*}\" !"
	fi
}

# dec2hex $dec
dec2hex()
{
	printf "0x%x" "$1"
}

# hex2dec $hex
hex2dec()
{
	echo -e -n "$(($1))"
}

# Delete spaces and tabs at the beginning and end of string
# trim_string $string
trim_string()
{
	local str && str="$1"

	local trim_str
	trim_str="$(echo "${str}" | sed 's/^[ \t]*//g' | sed 's/[ \t]*$//g')"

	echo "${trim_str}"
}

# round_up $value $align
# return: aligned_value
round_up()
{
	local value && local align
	local remainder

	value="$1" && align="$2"

	if [ "$#" != "2" ]; then
		print_error_with_flag "The number[$#] of input parameters for round_up is not equal to [2] !"
	fi

	if [ "${value}" = "" ] || [ "${align}" = "" ] ; then
		print_error_with_flag "For round_up, the value or align is null !"
	fi

	remainder="$((value % align))"
	if [ "${remainder}" != "0" ]; then
		value="$((value - remainder + align))"
	fi

	echo "${value}"
}

# get_int_abs_value $value_1 $value_2
# return: abs_value
get_int_abs_value()
{
	local value_1 && local value_2 && local diff_value
	value_1="$1" && value_2="$2"

	if [ "$#" != "2" ]; then
		print_error_with_flag "The number[$#] of input parameters for get_int_abs_value is not equal to [2] !"
	fi

	diff_value="$((value_1 - value_2))"
	if [ "${diff_value}" -lt "0" ]; then
		echo "-${diff_value}"
	else
		echo "${diff_value}"
	fi
}

# convert_enc_type_to_enc_type_param $encode_type
# return: encode_type_param
convert_enc_type_to_enc_type_param()
{
	local encode_type && encode_type=$1

	if [ "${encode_type}" = "H.264" ]; then
		echo "h"
	elif [ "${encode_type}" = "H.265" ]; then
		echo "H"
	elif [ "${encode_type}" = "MJPEG" ]; then
		echo "m"
	else
		print_error_with_flag "Unknown encode_type[${encode_type}] !"
	fi
}

ASSERT_TRUE="assert_true"
ASSERT_FALSE="assert_false"
# assert_value_is_positive_int $value
assert_value_is_positive_int()
{
	local value && value="$1"

	if [ "${value}" != "" ] && [ "$(echo -e "${value}" | grep "[^0-9]")" = "" ]; then
		if [ "${#value}" -gt "1" ] && [ "${value:0:1}" = "0" ]; then
			echo "${ASSERT_FALSE}"
		elif [ "${#value}" = "1" ] && [ "${value}" = "0" ]; then
			echo "${ASSERT_FALSE}"
		else
			echo "${ASSERT_TRUE}"
		fi
	else
		echo "${ASSERT_FALSE}"
	fi
}

# Dependent on assert_value_is_positive_int()
# assert_value_is_positive_fraction $value
assert_value_is_positive_fraction()
{
	local value && local numerator && local denominator

	value="$1"

	if [ "$(echo "${value}" | grep '/')" != "" ]; then
		numerator="${value%/*}"
		denominator="${value#*/}"
		if [ "$(assert_value_is_positive_int "${numerator}")" = "${ASSERT_TRUE}" ] \
			&& [ "$(assert_value_is_positive_int "${denominator}")" = "${ASSERT_TRUE}" ] \
			&& [ "${numerator}" -lt "${denominator}" ]; then
			echo "${ASSERT_TRUE}"
		else
			echo "${ASSERT_FALSE}"
		fi
	else
		echo "${ASSERT_FALSE}"
	fi
}

# assert_value_is_natural_number $value
# include: Positive integers and zero
assert_value_is_natural_number()
{
	local value && value="$1"

	if [ "${value}" != "" ] && [ "$(echo -e "${value}" | grep "[^0-9]")" = "" ]; then
		if [ "${#value}" -gt "1" ] && [ "${value:0:1}" = "0" ]; then
			echo "${ASSERT_FALSE}"
		else
			echo "${ASSERT_TRUE}"
		fi
	else
		echo "${ASSERT_FALSE}"
	fi
}

# assert_value_is_hex $value
assert_value_is_hex()
{
	local value && local hex
	value="$1"

	if [ "${value}" != "" ] && [ "${value:0:2}" = "0x" ]; then
		hex="${value#*0x}"
		if [ "${hex}" != "" ] && [ "$(echo "${hex}" | grep "[^0-9a-fA-F]")" = "" ]; then
			echo "${ASSERT_TRUE}"
		else
			echo "${ASSERT_FALSE}"
		fi
	else
		echo "${ASSERT_FALSE}"
	fi
}

# assert_is_cv_arch $cv_arch_list $arch_name
assert_is_cv_arch()
{
	local cv_arch_list && local arch_name
	cv_arch_list="$1" && arch_name="$2"

	if [ "${cv_arch_list}" != "" ] && [ "${arch_name}" != "" ] \
		&& [ "$(echo -e "${cv_arch_list}" | grep -w "${arch_name}")" != "" ]; then
		echo "${ASSERT_TRUE}"
	else
		echo "${ASSERT_FALSE}"
	fi
}

# convert_lower_to_upper $value
# return: upper_case
convert_lower_to_upper()
{
	local value && value="$1"

	if [ "${value}" = "" ]; then
		print_error_with_flag "The value[${value}] for convert_lower_to_upper is null !"
	fi

	echo "${value}" | tr "[:lower:]" "[:upper:]"
}

# convert_upper_to_lower $value
# return: lower_case
convert_upper_to_lower()
{
	local value && value="$1"

	if [ "${value}" = "" ]; then
		print_error_with_flag "The value[${value}] for convert_upper_to_lower is null !"
	fi

	echo "${value}" | tr "[:upper:]" "[:lower:]"
}

# convert_hex_lower_to_upper $value
# return: hex_upper_case
convert_hex_lower_to_upper()
{
	local value && value="$1"

	if [ "${value}" = "" ]; then
		print_error_with_flag "The value[${value}] for convert_hex_lower_to_upper is null !"
	fi

	echo "${value}" | tr 'a-f' 'A-F'
}

# check_sudo_password $password
check_sudo_password()
{
	local password && password="$1"

	if [ -z "$(command -v sudo)" ]; then
		print_error "The command[sudo] does not exist !"
	fi

	local check_password_rval
	check_password_rval="$(sudo -k && echo "${password}" | sudo -lS &> /dev/null ; echo $?)"
	if [ "${check_password_rval}" != "0" ]; then
		print_error "The sudo_password[${password}] is invalid for User[$(whoami)] !"
	fi
}

# Dependent on assert_value_is_positive_int()
# check_param_with_separator $sep $param $defined_param_num $msg
check_param_with_separator()
{
	local sep && local param && local defined_param_num && local msg
	local sep_num && local index && local flag
	sep="$1" && param="$2" && defined_param_num="$3" && msg="$4"

	if [ "${sep}" = "" ] || [ "${#sep}" != "1" ]; then
		print_error "The format of separator[${sep}] for check_param_with_separator[${msg}] is error !"
	fi
	if [ "${msg}" = "" ]; then
		print_error "The msg[${msg}] for check_param_with_separator is null !"
	fi

	if [ "$(echo "${param}" | grep "${sep}")" != "" ] \
		&& [ "$(assert_value_is_positive_int "${defined_param_num}")" = "${ASSERT_TRUE}" ] \
		&& [ "${defined_param_num}" -ge "2" ] \
		&& [ "$(echo "${param}" | awk -F "${sep}" '{printf NF}')" = "${defined_param_num}" ]; then

		sep_num="$(echo "${param}" | awk -F "${sep}" '{print NF-1}')"
		if [ "${sep_num}" != "$((defined_param_num - 1))" ]; then
			print_error "The sep_num[${sep_num}] for check_param_with_separator[${msg}] is error !"
		fi

		for index in $(seq 1 "${defined_param_num}"); do
			flag="$(echo "${param}" | cut -d "${sep}" -f "${index}")"
			if [ "${flag}" = "" ]; then
				print_error "The format of param[${param}] for check_param_with_separator[${msg}] is error !"
			fi
		done
	else
		print_error "The format of input parameters[${param}] for check_param_with_separator[${msg}] is error !"
	fi
}

# check_cma_size $type $size
check_cma_size()
{
	local type && local size && local sys_mem_size

	type="$1" && size="$2"

	if [ "$#" != "2" ]; then
		print_error "The number[$#] of input parameters for check_cma_size is not equal to [2] !"
	fi
	if [ "$(assert_value_is_hex "${size}")" != "${ASSERT_TRUE}" ]; then
		print_error "The size[${size}] for check_cma_size must be hexadecimal !"
	fi

	if [ "${type}" = "overlay" ]; then
		sys_mem_size=$(grep IAV_PART_OVERLAY < /proc/ambarella/cma | awk '{print $3}' | cut -d "(" -f 1)
		if [ "$((sys_mem_size))" != "$((size))" ]; then		# Convert Hex to Dec
			print_error "current_system_overlay_mem_size:[${sys_mem_size}] and reallocate_mem_size:[${size}] don't match !"
		fi
	elif [ "${type}" = "blur" ]; then
		sys_mem_size=$(grep IAV_PART_BLUR < /proc/ambarella/cma | awk '{print $3}' | cut -d "(" -f 1)
		if [ "$((sys_mem_size))" != "$((size))" ]; then		# Convert Hex to Dec
			print_error "current_system_blur_mem_size:[${sys_mem_size}] and reallocate_mem_size:[${size}] don't match !"
		fi
	elif [ "${type}" = "usr" ]; then
		sys_mem_size=$(grep IAV_PART_USR < /proc/ambarella/cma | awk '{print $3}' | cut -d "(" -f 1)
		if [ "$((sys_mem_size))" != "$((size))" ]; then		# Convert Hex to Dec
			print_error "current_system_usr_mem_size:[${sys_mem_size}] and reallocate_mem_size:[${size}] don't match !"
		fi
	else
		print_error "Unsupported type[${type}] for check_cma_size !"
	fi
}

# return $iav_state
get_iav_state()
{
	local iav_state

	iav_state="$(${TEST_ENCODE_CMD} --show-system-state | sed -n '3p' | awk '{print $4}')"

	echo "${iav_state}"
}

# return $cavalry_status
CAVALRY_STATUS_STARTED="Started"
CAVALRY_STATUS_STOPPED="Stopped"
CAVALRY_STATUS_UNKNOWN="Unknown"
get_cavalry_status()
{
	local status && local cavalry_status

	if [ "$(lsmod | grep cavalry |grep -v grep)" = "" ]; then
		# Unable to get "Cavalry Status" due to cavalry_module not being loaded
		echo "${CAVALRY_STATUS_STOPPED}"
		return 0
	fi

	status="$(grep "Cavalry Status" < /proc/ambarella/cavalry_cma | cut -d ':' -f 2)"
	# special format on cv72
	if [ "$(echo "${status}" | grep ",")" != "" ]; then
		status=${status%,*}
	fi
	cavalry_status="$(eval echo "${status}")"    ### Remove Spaces

	echo "${cavalry_status}"
}

# return $vout_profile
get_vout_profile()
{
	local vout_profile

	vout_profile="$(${TEST_ENCODE_CMD} --show-dspboot-params |grep "vout_profile" | awk -F ': ' '{print $2}')"

	echo "${vout_profile}"
}

# Dependent on assert_value_is_natural_number()
# get_vin_idsp_interrupt_num $vin_idsp_name
# return : interrupt_num
get_vin_idsp_interrupt_num()
{
	local vin_idsp_name && local interrupts

	vin_idsp_name="$1"
	if [ "$(echo "${vin_idsp_name}" | grep "vin._idsp")" = "" ]; then
		print_error_with_flag "The vin_idsp_name:[${vin_idsp_name}] is error !"
	fi

	interrupts="$(grep -w "${vin_idsp_name}" < /proc/interrupts | awk '{print $2}')"
	if [ "$(assert_value_is_natural_number "${interrupts}")" = "${ASSERT_TRUE}" ]; then
		echo "${interrupts}"
	else
		print_error_with_flag "get_vin_idsp_interrupt_num[${interrupts}] for [${vin_idsp_name}] failed !"
	fi
}

# get_vsrc_id $vin_module_name
# return : vsrc_id
get_vsrc_id()
{
	local vin_module_name && local sensor_name
	local vsrc_id

	# get sensor name
	vin_module_name="$1"
	sensor_name="${vin_module_name%%_*}"  ### such as: os08a10_mipi_brg --> os08a10

	# get vsrc_id
	vsrc_id="$(test_encode --show-vsrc-info | grep "${sensor_name}" | grep vsrc | awk -F 'vsrc' '{print $2}' | cut -d [ -f 2 | cut -d ] -f 1)"

	# check vsrc_id
	if [ -z "${vsrc_id}" ]; then
		print_error_with_flag "The vsrc_id is empty, please check Vsrc information with 'test_encode --show-vsrc-info' !"
	else
		if [ -z "$(echo "${vsrc_id}" | tr -d '[:digit:]')" ]; then
			echo "${vsrc_id}"    ### vsrc_id is pure number
		else
			print_error_with_flag "The vsrc_id[${vsrc_id}] is not a pure number, please check Vsrc information with 'test_encode --show-vsrc-info' !"
		fi
	fi
}

# show_supported_info_func $supported_board_list $supported_lychee_board_list $supported_os_list
show_supported_info_func()
{
	local supported_board_list && local supported_lychee_board_list && local supported_os_list

	supported_board_list="$1"
	supported_lychee_board_list="$2"
	supported_os_list="$3"

	print_info "The supported boards are : [ ${supported_board_list// \\n/,} ]"
	print_info "The boards that supported Lychee are : [ ${supported_lychee_board_list// \\n/,} ]"
	print_info "The supported OS are : [ ${supported_os_list// \\n/,} ]"
}

export_amba_conf()
{
	# /etc/ambarella.conf does not exist in Lychee
	if [ -f "/etc/ambarella.conf" ]; then
		source /etc/ambarella.conf
	fi

	# get ${SYS_BOARD_BSP} and ${AMBARELLA_ARCH}
	if [ -z "${AMBARELLA_ARCH}" ] || [ -z "${SYS_BOARD_BSP}" ]; then
		print_error "Unable to obtain AMBARELLA_ARCH or SYS_BOARD_BSP !"
	fi
}

# For SDK3.0,      cat /etc/os-release ==> NAME=Flexible
# For amba-build,  cat /etc/os-release ==> NAME=Cooper
# For yocto-build, cat /etc/os-release ==> NAME="Poky (Yocto Project Reference Distro)"
# For Lychee,      cat /etc/os-release ==> NAME=Lychee
# For Ubuntu,      cat /etc/os-release ==> NAME="Ubuntu"
get_board_os_name()
{
	if [ ! -e "/etc/os-release" ]; then
		print_error_with_flag "The \"/etc/os-release\" does not exist !"
	fi

	local get_os_name_from_file && local get_os_name
	get_os_name_from_file="$(source /etc/os-release && echo "${NAME}")"
	get_os_name="$(echo "${get_os_name_from_file}" | cut -d " " -f 1)"

	# For this script, the behavior of SDK3.0, amba-build, and yocto-build should be consistent.
	if [ "${get_os_name}" = "Flexible" ] \
		|| [ "${get_os_name}" = "Cooper" ] || [ "${get_os_name}" = "Poky" ]; then
		echo "SDK"
	elif [ "${get_os_name}" = "Lychee" ]; then
		echo "Lychee"
	else
		print_error_with_flag "Unknown OS_NAME[${get_os_name}] !"
	fi
}

# check_res_normal_format $res $msg
check_res_normal_format()
{
	local res && local msg
	local w && local h

	res="$1" && msg="$2"

	if [ "$#" != "2" ]; then
		print_error "The number[$#] of input parameters for check_res_normal_format[${msg}] is not equal to [2] !"
	fi

	if [ "$(echo "${res}" | grep "x")" != "" ]; then
		w=${res%x*} && h=${res#*x}
		if [ "$(assert_value_is_natural_number "${w}")" != "${ASSERT_TRUE}" ] \
			|| [ "$(assert_value_is_natural_number "${h}")" != "${ASSERT_TRUE}" ]; then
			print_error "The width and height of the resolution[${res}] for [${msg}] must be natural_number !"
		fi
	else
		print_error "The format of res[${res}] for check_res_normal_format[${msg}] is wrong, refer to 1280x720 !"
	fi
}

# return : res_common_format
convert_res_to_common_format()
{
	local res
	res="$1"

	if [ "$(echo "${res}" |grep "x")" != "" ]; then
		echo "${res}"
	else
		case "${res}" in
			vga)
				echo "640x480"
			;;
			480p)
				echo "720x480"
			;;
			720p)
				echo "1280x720"
			;;
			wxga)
				echo "1280x800"
			;;
			1080p)
				echo "1920x1080"
			;;
			4K|qfhd|2160p)
				echo "3840x2160"
			;;
			8K)
				echo "7680x4320"
			;;
			*)
				print_error_with_flag "Convert resolution to common format failed !"
			;;
		esac
	fi
}

# check_and_convert_res "${res}" "${support_list}" "${msg}"
# reutrn: converted_res
check_and_convert_res()
{
	local res && local support_list && local msg && local rval

	res="$1" && support_list="$2" && msg="$3"

	if [ "$#" != "3" ]; then
		print_error_with_flag "The number[$#] of input parameters for check_and_convert_res[${msg}] is not equal to [3] !"
	fi

	if [ "$(echo -e "${support_list}" | grep -w "${res}")" = "" ]; then
		print_error_with_flag "Unsupported res:[${res}] for [${msg}] !"
	fi

	rval="$(convert_res_to_common_format "${res}")"

	echo "${rval}"
}


# Refer to stream_cfg.c
# Stream: 4x4 alignment
# check_and_convert_stream_res "${res}" "${stream_align_res}" "${msg}"
# reutrn: converted_res
check_and_convert_stream_res()
{
	local res && local stream_align_res && local msg
	local stream_w && local stream_h && local stream_align_w && local stream_align_h
	local rval

	res="$1" && stream_align_res="$2" && msg="$3"

	if [ "$#" != "3" ]; then
		print_error_with_flag "The number[$#] of input parameters for check_and_convert_stream_res[${msg}] is not equal to [3] !"
	fi

	# convert to WidthxHeight
	rval="$(convert_res_to_common_format "${res}")"
	if [ "$(echo "${rval}" | grep "${EAZYAI_VIDEO_FUNC_RETURN_ERROR}")" != "" ]; then
		print_error_with_flag "For ${msg}, convert_res_to_common_format failed !"
	fi

	# Stream: 4x4 alignment
	stream_w=${rval%x*}
	stream_h=${rval#*x}
	stream_align_w=${stream_align_res%x*}
	stream_align_h=${stream_align_res#*x}

	if [ "$((stream_w % stream_align_w))" != "0" ]; then
		print_error_with_flag "stream_w must be multiple of ${stream_align_w} !"
	fi
	if [ "$((stream_h % stream_align_h))" != "0" ]; then
		print_error_with_flag "stream_h must be multiple of ${stream_align_h} !"
	fi

	echo "${rval}"
}

# check_res_max_limit $max_res $res $msg
check_res_max_limit()
{
	local max_res && local max_w && local max_h
	local res && local w && local h
	local msg

	max_res="$1" && res="$2" && msg="$3"

	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for check_res_max_limit[${msg}] is not equal to [3] !"
	fi

	check_res_normal_format "${max_res}" "${msg}"
	check_res_normal_format "${res}" "${msg}"

	max_w="${max_res%x*}" && max_h="${max_res#*x}"
	w="${res%x*}" && h="${res#*x}"
	if [ "${w}" -gt "${max_w}" ] || [ "${h}" -gt "${max_h}" ]; then
		print_error "The res[${res}] exceeds the limit of max_res[${max_res}] for [${msg}] !"
	fi
}

# check_res_min_limit $min_res $res $msg
check_res_min_limit()
{
	local min_res && local min_w && local min_h
	local res && local w && local h
	local msg

	min_res="$1" && res="$2" && msg="$3"

	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for check_res_min_limit[${msg}] is not equal to [3] !"
	fi

	check_res_normal_format "${min_res}" "${msg}"
	check_res_normal_format "${res}" "${msg}"

	min_w="${min_res%x*}" && min_h="${min_res#*x}"
	w="${res%x*}" && h="${res#*x}"
	if [ "${w}" -lt "${min_w}" ] || [ "${h}" -lt "${min_h}" ]; then
		print_error "The res[${res}] exceeds the limit of min_res[${max_res}] for [${msg}] !"
	fi
}

# check_stream_res_align $res $align_res $msg
check_stream_res_align()
{
	local res && local res_w && local res_h
	local align_res && local align_w && local align_h
	local msg

	res="$1" && align_res="$2" && msg="$3"

	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for check_stream_res_align[${msg}] is not equal to [3] !"
	fi

	check_res_normal_format "${res}" "${msg}"
	check_res_normal_format "${align_res}" "${msg}"

	res_w="${res%x*}" && res_h="${res#*x}"
	align_w="${align_res%x*}" && align_h="${align_res#*x}"

	# check alignment
	if [ "$((res_w % align_w))" != "0" ]; then
		print_error "Width[${res_w}] is not a multiples of [${align_w}] for check_stream_res_align[$msg] !"
	fi
	if [ "$((res_h % align_h))" != "0" ]; then
		print_error "Height[${res_h}] is not a multiples of [${align_h}] for check_stream_res_align[$msg] !"
	fi
}

# Check the limitation of offset, 2x2 alignment
# check_source_buffer_offset_limitation $align_res $res $msg
check_source_buffer_offset_limitation()
{
	local align_res && local res && local msg
	local align_w && local align_h && local offset_x && local offset_y
	align_res="$1" && res="$2" && msg="$3"

	if [ "$#" != "3" ]; then
		print_error "The number[$#] of input parameters for check_source_buffer_offset_limitation[${msg}] is not equal to [3] !"
	fi

	check_res_normal_format "${align_res}" "${msg}"
	check_res_normal_format "${res}" "${msg}"

	align_w="${align_res%x*}" && align_h="${align_res#*x}"
	offset_x="${res%x*}" && offset_y="${res#*x}"

	if [ "$((offset_x % align_w))" != "0" ]; then
		print_error "offset_x[${offset_x}] is not a multiples of ${align_w} !"
	fi

	if [ "$((offset_y % align_h))" != "0" ]; then
		print_error "offset_y[${offset_y}] is not a multiples of ${align_h} !"
	fi
}

# Dependent on assert_value_is_positive_int(), assert_value_is_positive_fraction()
# Usage: check_length_ratio $src $dest $ratio $included_flag $msg
# ratio ==> min_ratio,max_ratio
# included_flag ==> min_included,max_included
check_length_ratio()
{
	local src && local dest && local ratio && local included_flag
	local min_ratio && local max_ratio
	local min_included && local max_included && local msg
	local min_ratio_numerator && local min_ratio_denominator
	local max_ratio_numerator && local max_ratio_denominator

	src="$1" && dest="$2" && ratio="$3" && included_flag="$4" && msg="$5"

	if [ "$#" != "5" ]; then
		print_error "The number[$#] of input parameters for check_length_ratio[${msg}] is not equal to [5] !"
	fi

	###### check length
	if [ "$(assert_value_is_positive_int "${src}")" != "${ASSERT_TRUE}" ] \
		|| [ "$(assert_value_is_positive_int "${dest}")" != "${ASSERT_TRUE}" ]; then
		print_error "The src:[${src}] and dest:[${dest}] must be positive integer !"
	fi

	###### Split ratio
	if [ "$(echo "${ratio}" | grep ",")" != "" ]; then
		min_ratio="${ratio%,*}" && max_ratio="${ratio#*,}"
	else
		print_error "The format of ratio[${ratio}] for check_length_ratio[${msg}] must include \",\" !"
	fi

	# check min_ratio
	if [ "$(assert_value_is_positive_fraction "${min_ratio}")" = "${ASSERT_TRUE}" ]; then # as fraction
		min_ratio_numerator="${min_ratio%/*}"
		min_ratio_denominator="${min_ratio#*/}"
	elif [ "$(assert_value_is_positive_int "${min_ratio}")" = "${ASSERT_TRUE}" ]; then # as positive_int
		min_ratio_numerator="${min_ratio}"
		min_ratio_denominator="1"
	else
		print_error "The format of min_ratio:[${min_ratio}] is incorrect, only integer and fraction are supported !"
	fi

	# check max_ratio
	if [ "$(assert_value_is_positive_fraction "${max_ratio}")" = "${ASSERT_TRUE}" ]; then # as fraction
		max_ratio_numerator="${max_ratio%/*}"
		max_ratio_denominator="${max_ratio#*/}"
	elif [ "$(assert_value_is_positive_int "${max_ratio}")" = "${ASSERT_TRUE}" ]; then # as positive_int
		max_ratio_numerator="${max_ratio}"
		max_ratio_denominator="1"
	else
		print_error "The format of max_ratio:[${max_ratio}] is incorrect, only integer and fraction are supported !"
	fi

	# min_ratio_numerator/min_ratio_denominator <= max_ratio_numerator/max_ratio_denominator
	# min_ratio_numerator * max_ratio_denominator <= max_ratio_numerator * min_ratio_denominator
	# Negate: min_ratio_numerator * max_ratio_denominator > max_ratio_numerator * min_ratio_denominator
	if [ "$((min_ratio_numerator * max_ratio_denominator))" -gt "$((max_ratio_numerator * min_ratio_denominator))" ]; then
		print_error "The min_ratio:[${min_ratio}] must be less than or equal to max_ratio:[${max_ratio}] !"
	fi

	###### Split included_flag
	if [ "$(echo "${included_flag}" | grep ",")" != "" ]; then
		min_included="${included_flag%,*}" && max_included="${included_flag#*,}"
	else
		print_error "The format of included_flag[${included_flag}] for check_length_ratio[${msg}] must include \",\" !"
	fi

	# check included_flag
	if [ "${min_included}" != "0" ] && [ "${min_included}" != "1" ]; then
		print_error "The value of min_included[${min_included}] is incorrect !"
	fi
	if [ "${max_included}" != "0" ] && [ "${max_included}" != "1" ]; then
		print_error "The value of max_included[${max_included}] is incorrect !"
	fi

	###### start check range
	# src * min_ratio_numerator/min_ratio_denominator < dest < src * max_ratio_numerator/max_ratio_denominator
	# dest * min_ratio_denominator > src * min_ratio_numerator && dest * max_ratio_denominator < src * max_ratio_numerator
	# Negate: dest * min_ratio_denominator <= src * min_ratio_numerator || dest * max_ratio_denominator >= src * max_ratio_numerator
	if [ "${min_included}" = "0" ] && [ "${max_included}" = "0" ]; then
		if [ "$((dest * min_ratio_denominator))" -le "$((src * min_ratio_numerator))" ] \
			|| [ "$((dest * max_ratio_denominator))" -ge "$((src * max_ratio_numerator))" ]; then
			print_error "Check [${src},${dest},${min_ratio},${max_ratio},${min_included},${max_included}] for [${msg}] failed !"
		fi
	fi

	# src * min_ratio_numerator/min_ratio_denominator <= dest < src * max_ratio_numerator/max_ratio_denominator
	# dest * min_ratio_denominator >= src * min_ratio_numerator && dest * max_ratio_denominator < src * max_ratio_numerator
	# Negate: dest * min_ratio_denominator < src * min_ratio_numerator || dest * max_ratio_denominator >= src * max_ratio_numerator
	if [ "${min_included}" = "1" ] && [ "${max_included}" = "0" ]; then
		if [ "$((dest * min_ratio_denominator))" -lt "$((src * min_ratio_numerator))" ] \
			|| [ "$((dest * max_ratio_denominator))" -ge "$((src * max_ratio_numerator))" ]; then
			print_error "Check [${src},${dest},${min_ratio},${max_ratio},${min_included},${max_included}] for [${msg}] failed !"
		fi
	fi

	# src * min_ratio_numerator/min_ratio_denominator < dest <= src * max_ratio_numerator/max_ratio_denominator
	# dest * min_ratio_denominator > src * min_ratio_numerator && dest * max_ratio_denominator <= src * max_ratio_numerator
	# Negate: dest * min_ratio_denominator <= src * min_ratio_numerator || dest * max_ratio_denominator > src * max_ratio_numerator
	if [ "${min_included}" = "0" ] && [ "${max_included}" = "1" ]; then
		if [ "$((dest * min_ratio_denominator))" -le "$((src * min_ratio_numerator))" ] \
			|| [ "$((dest * max_ratio_denominator))" -gt "$((src * max_ratio_numerator))" ]; then
			print_error "Check [${src},${dest},${min_ratio},${max_ratio},${min_included},${max_included}] for [${msg}] failed !"
		fi
	fi

	# src * min_ratio_numerator/min_ratio_denominator <= dest <= src * max_ratio_numerator/max_ratio_denominator
	# dest * min_ratio_denominator >= src * min_ratio_numerator && dest * max_ratio_denominator <= src * max_ratio_numerator
	# Negate: dest * min_ratio_denominator < src * min_ratio_numerator || dest * max_ratio_denominator > src * max_ratio_numerator
	if [ "${min_included}" = "1" ] && [ "${max_included}" = "1" ]; then
		if [ "$((dest * min_ratio_denominator))" -lt "$((src * min_ratio_numerator))" ] \
			|| [ "$((dest * max_ratio_denominator))" -gt "$((src * max_ratio_numerator))" ]; then
			print_error "Check [${src},${dest},${min_ratio},${max_ratio},${min_included},${max_included}] for [${msg}] failed !"
		fi
	fi
}

# check_source_buffer_res_limitation $res $align_res $min_res $max_res $msg
check_source_buffer_res_limitation()
{
	local res && local res_w && local res_h
	local align_res && local align_w && local align_h
	local min_res && local min_w && local min_h
	local max_res && local max_w && local max_h
	local msg

	res="$1" && align_res="$2" && min_res="$3" && max_res="$4" && msg="$5"

	if [ "$#" != "5" ]; then
		print_error "The number[$#] of input parameters for check_source_buffer_res_limitation[${msg}] is not equal to [5] !"
	fi

	check_res_normal_format "${res}" "${msg}"
	check_res_normal_format "${align_res}" "${msg}"
	check_res_normal_format "${min_res}" "${msg}"
	check_res_normal_format "${max_res}" "${msg}"

	res_w="${res%x*}" && res_h="${res#*x}"
	align_w="${align_res%x*}" && align_h="${align_res#*x}"
	min_w="${min_res%x*}" && min_h="${min_res#*x}"
	max_w="${max_res%x*}" && max_h="${max_res#*x}"

	# check alignment
	if [ "$((res_w % align_w))" != "0" ]; then
		print_error "Width[${res_w}] is not a multiples of [${align_w}] for check_source_buffer_res_limitation[$msg] !"
	fi
	if [ "$((res_h % align_h))" != "0" ]; then
		print_error "Height[${res_h}] is not a multiples of [${align_h}] for check_source_buffer_res_limitation[$msg] !"
	fi

	# check (min, max)
	if [ "${res_w}" != "0" ]; then
		if [ "${res_w}" -lt "${min_w}" ] || [ "${res_w}" -gt "${max_w}" ]; then
			print_error "Width[${res_w}] is out of [${min_w}, ${max_w}] for check_source_buffer_res_limitation[$msg] !"
		fi
	fi
	if [ "${res_h}" != "0" ]; then
		if [ "${res_h}" -lt "${min_h}" ] || [ "${res_h}" -gt "${max_h}" ]; then
			print_error "Height[${res_h}] is out of [${min_h}, ${max_h}] for check_source_buffer_res_limitation[$msg] !"
		fi
	fi
}

# Dependent on check_source_buffer_res_limitation(), check_length_ratio()
# assert_source_buf_res_is_correct $align_res $min_res $max_res $main_buf_res $source_buf_res $ratio $included_flag $msg
# ratio ==> min_ratio,max_ratio
# included_flag ==> min_included,max_included
assert_source_buf_res_is_correct()
{
	local align_res && local min_res && local max_res
	local main_buf_res && local main_buf_w && local main_buf_h
	local source_buf_res && local source_buf_w && local source_buf_h
	local ratio && local included_flag

	align_res="$1" && min_res="$2" && max_res="$3" && main_buf_res="$4"
	source_buf_res="$5" && ratio="$6" && included_flag="$7" && msg="$8"

	if [ "$#" != "8" ]; then
		print_error "The number[$#] of input parameters for assert_source_buf_res_is_correct[${msg}] is not equal to [8] !"
	fi

	check_res_normal_format "${main_buf_res}" "${msg}"
	check_res_normal_format "${source_buf_res}" "${msg}"
	main_buf_w="${main_buf_res%x*}" && main_buf_h="${main_buf_res#*x}"
	source_buf_w="${source_buf_res%x*}" && source_buf_h="${source_buf_res#*x}"

	check_source_buffer_res_limitation "${source_buf_res}" "${align_res}" "${min_res}" "${max_res}" "${msg}"

	if [ "${source_buf_w}" != "0" ]; then
		check_length_ratio "${main_buf_w}" "${source_buf_w}" "${ratio}" "${included_flag}" "${msg}_w"
	fi
	if [ "${source_buf_h}" != "0" ]; then
		check_length_ratio "${main_buf_h}" "${source_buf_h}" "${ratio}" "${included_flag}" "${msg}_h"
	fi
}

# check_pyramid_layer_map $layer_map $max_layer_num
# Dependent hex2dec(), dec2hex() and assert_value_is_hex(), assert_value_is_positive_int()
check_pyramid_layer_map()
{
	local layer_map && local max_layer_num
	local dec_layer_map && local dec_max_layer_map

	layer_map="$1" && max_layer_num="$2"
	if [ "$#" != "2" ]; then
		print_error "The number[$#] of input parameters for check_pyramid_layer_map is not equal to [2] !"
	fi

	# check layer_map
	if [ "$(assert_value_is_hex "${layer_map}")" != "${ASSERT_TRUE}" ]; then
		print_error "The format of layer_map[${layer_map}] is not hexadecimal, refer to 0x3f !"
	fi

	# check max_layer_num
	if [ "$(assert_value_is_positive_int "${max_layer_num}")" != "${ASSERT_TRUE}" ]; then
		print_error "The format of max_layer_num[${max_layer_num}] is error, refer to 6 !"
	fi

	dec_layer_map="$(hex2dec "${layer_map}")"
	dec_max_layer_map="$(((1 << max_layer_num) - 1))"
	if [ "${dec_layer_map}" -lt "0" ] || [ "${dec_layer_map}" -gt "${dec_max_layer_map}" ]; then
		print_error "layer_map:[${layer_map}] is out of max_layer_num[${max_layer_num}]'s range [0, $(dec2hex ${dec_max_layer_map})] !"
	fi
}

# check_save_map $map_num $save_map
check_save_map()
{
	local save_map_num && local save_map
	local defined_total_byte_num && local defined_comma_num
	local total_byte_num && local comma_num && local map_num
	local index && local save_map_flag

	save_map_num="$1" && save_map="$2"

	if [ "$#" != "2" ]; then
		print_error "The number[$#] of input parameters for check_save_map is not equal to [2] !"
	fi

	# check save_map_num
	if [ "$(assert_value_is_positive_int "${save_map_num}")" != "${ASSERT_TRUE}" ]; then
		print_error "The save_map_num[${save_map_num}] must be positive_int !"
	fi
	defined_comma_num=$((save_map_num - 1))
	defined_total_byte_num=$((defined_comma_num + save_map_num))

	# check save_map
	total_byte_num="${#save_map}"
	comma_num="$(echo "${save_map}" | grep -o "," | wc -l)"
	map_num="$(echo "${save_map}" | grep -o "[^,]" | wc -l)"

	if [ "${total_byte_num}" != "${defined_total_byte_num}" ] || [ "${comma_num}" != "${defined_comma_num}" ] \
		|| [ "${map_num}" != "${save_map_num}" ] || [ "$(echo "${save_map}" |grep "[^,0-1]")" != "" ]; then
		print_error "The format of save_map[${save_map}] is error, please refer to usage !"
	fi

	for index in $(seq 1 "${save_map_num}"); do
		save_map_flag="$(echo "${save_map}" | cut -d ',' -f "${index}")"
		if [ "${save_map_flag}" != "0" ] && [ "${save_map_flag}" != "1" ]; then
			print_error "The flag of save_map must all be set 0 or 1, please refer to usage !"
		fi
	done
}

# check_save_dir $save_dir
check_save_dir()
{
	local save_dir && save_dir="$1"

	# check save_dir
	if [ -d "${save_dir}" ]; then
		local dir_all_user_permission && local dir_owner_writable_flag
		dir_all_user_permission="$(ls -ld "${save_dir}" | awk '{print $1}')"
		dir_owner_writable_flag="${dir_all_user_permission:2:1}"
		if [ "${dir_owner_writable_flag}" != "w" ]; then
			print_error "The save_dir[${save_dir}] is not writable for owner !"
		fi
	else
		print_error "The directory[${save_dir}] does not exist, please check it !"
	fi
}

# check_board_and_os_name $supported_board_list $supported_lychee_board_list $supported_os_list $board_name $os_name $msg
check_board_and_os_name()
{
	local supported_board_list && local supported_lychee_board_list && local supported_os_list
	local board_name && local os_name && local msg

	supported_board_list="$1" && supported_lychee_board_list="$2" && supported_os_list="$3"
	board_name="$4" && os_name="$5" && msg="$6"

	if [ "$#" != "6" ]; then
		print_error "The number[$#] of input parameters for check_board_and_os_name is not equal to [5] !"
	fi

	# check board
	if [ "$(echo -e "${supported_board_list}" | grep -w "${board_name}")" = "" ]; then
		print_error "Unsupported ${msg} board_name: [${board_name}] ! \n\tOnly support: [${supported_board_list// \\n/,}]"
	fi

	# check os
	if [ "$(echo -e "${supported_os_list}" | grep -w "${os_name}")" = "" ]; then
		print_error "Unsupported os_name: [${os_name}] ! \n\tOnly support: [${supported_os_list// \\n/,}]"
	fi

	# check lychee_board
	if [ "${os_name}" = "Lychee" ]; then
		if [ "$(echo -e "${supported_lychee_board_list}" | grep -w "${board_name}")" = "" ]; then
			print_error "Lychee is not supported on board[${board_name}] !
				\r\tThe boards that supported Lychee are: [${supported_lychee_board_list// \\n/,}]"
		fi
	fi
}

# save_check_rval_func_to_file $file_name
save_check_rval_func_to_file()
{
	local file_name && file_name="$1"

	if [ "${file_name}" = "" ]; then
		print_error "The file_name[${file_name}] for save_check_rval_func_to_file is null !"
	fi

	echo '
# Must closely follow CMD
check_fg_proc_rval()
{
    if [ "$?" != "0" ]; then
        echo -e "\n\033[31m ERROR: **** FrontGround Process: [$1] return error ! **** \033[0m"
        echo -e "\033[31m ==================================================================== \033[0m"
        exit 1
    fi
}

# Check after sleep
check_bg_proc_rval()
{
    if [ "$(ps | grep "$!" | grep -v grep)" = "" ]; then
        echo -e "\n\033[31m ERROR: **** BackGround Process: [$1] return error ! **** \033[0m"
        echo -e "\033[31m ==================================================================== \033[0m"
        exit 1
    fi
}
	' >> "${file_name}"
}

# run_and_save_fg_cmd_to_file_func $cmd $delay_time $cmd_flag,$force_disable_run_cmd_flag $save_log_flag,$save_log_file
run_and_save_fg_cmd_to_file_func()
{
	local cmd && local delay_time && local cmd_flag && local save_param
	local flag && local force_disable_run_cmd && local save_log_flag && local save_log_file
	local run_cmd_flag && local save_cmd_flag
	cmd="$1" && delay_time="$2" && cmd_flag="$3" && save_param="$4"

	if [ "$#" != "4" ]; then
		print_error "The number[$#] of input parameters for run_and_save_fg_cmd_to_file_func is not equal to [4] !"
	fi

	# check cmd
	if [ "${cmd}" = "" ]; then
		print_error "\n**** The cmd of run_and_save_fg_cmd_to_file_func is null ! ****"
	fi

	# check delay_time
	if [ "${delay_time}" = "" ]; then
		delay_time="1"
	fi

	# check cmd_flag
	if [ "${cmd_flag}" = "" ]; then
		flag="run_save"
		force_disable_run_cmd="0"
	else
		check_param_with_separator "," "${cmd_flag}" "2" "${cmd}"
		flag="${cmd_flag%,*}"
		force_disable_run_cmd="${cmd_flag#*,}"
	fi

	if [ "${flag}" = "run" ]; then
		run_cmd_flag=1
		save_cmd_flag=0
	elif [ "${flag}" = "save" ]; then
		run_cmd_flag=0
		save_cmd_flag=1
	elif [ "${flag}" = "run_save" ]; then
		run_cmd_flag=1
		save_cmd_flag=1
	else
		print_error "\n**** Unknown run_or_save_flag[${flag}] for CMD[${cmd}] in run_and_save_fg_cmd_to_file_func ! ****"
	fi
	################## special case ##################
	if [ "${force_disable_run_cmd}" = "1" ]; then
		run_cmd_flag=0
	fi
	################## special case ##################

	# check save_param
	if [ "${save_param}" = "" ]; then
		save_log_flag="0"
		save_log_file="/dev/null"
	else
		check_param_with_separator "," "${save_param}" "2" "${cmd}"
		save_log_flag="${save_param%,*}"
		save_log_file="${save_param#*,}"
	fi

	###### run CMD
	if [ "${run_cmd_flag}" = 1 ]; then
		if [ "${save_log_flag}" = "1" ]; then
			# print commands on the terminal
			echo -e "\n### ${cmd} \n" 2>&1 | tee -a "${save_log_file}"

			# "2>&1|tee -a log" will change the $?
			local cmd_rval && local start_line && local end_line
			eval "${cmd} >> ${save_log_file}"
			cmd_rval="$?"

			# Echo the log of "CMD >> log_file" to the terminal when enable the save_log_flag.
			start_line=$(grep -n "${cmd}" "${save_log_file}" | tail -n 1 |cut -d ':' -f 1)
			end_line=$(wc -l < "${save_log_file}")
			sed -n "$((start_line + 1)),${end_line}p" "${save_log_file}"

			# check rval
			if [ "${cmd_rval}" -ne 0 ]; then
				print_run_cmd_error "\n**** FrontGround Process: [${cmd}] return error ! ****"
			fi

			# sleep
			sleep ${delay_time}
		else
			# print commands on the terminal
			echo -e "\n### ${cmd} \n"

			# Execute arguments as a shell command. 'eval' is necessary
			eval "${cmd}"
			if [ "$?" != "0" ]; then
				print_run_cmd_error "\n**** FrontGround Process: [${cmd}] return error ! ****"
			fi
			sleep ${delay_time}
		fi
	fi

	###### save CMD to file
	if [ "${save_cmd_flag}" = 1 ]; then
		# Save echo_CMD to script for print commands on the terminal
		echo -n 'echo -e "\n### ' >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
		echo -n -e "${cmd}" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
		echo ' \n"' >> "${RUN_EAZYAI_VIDEO_SCRIPT}"

		# Save CMD to script
		echo -e "${cmd}" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"

		# Save check_ret_function to script
		echo -e "check_fg_proc_rval \"${cmd}\" && sleep ${delay_time}\n" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
	fi
}

# run_and_save_bg_cmd_to_file_func $cmd $delay_time $run_cmd_flag,$force_disable_run_cmd_flag $save_log_flag,$save_log_file
run_and_save_bg_cmd_to_file_func()
{
	local cmd && local delay_time
	local cmd_flag && local flag && local force_disable_run_cmd
	local save_param && local save_log_flag && local save_log_file
	local run_cmd_flag && local save_cmd_flag
	local last_bg_pid && local p_exist_flag && local raw_cmd

	cmd="$1" && delay_time="$2" && cmd_flag="$3" && save_param="$4"

	if [ "$#" != "4" ]; then
		print_error "The number[$#] of input parameters for run_and_save_bg_cmd_to_file_func is not equal to [4] !"
	fi

	# check cmd
	if [ "${cmd}" = "" ]; then
		print_error "\n**** The cmd of run_and_save_bg_cmd_to_file_func is null ! ****"
	fi
	if [ "$(echo "${cmd}" | awk '{print $NF}')" != "&" ]; then
		print_error "\n**** This[${cmd}] is not a background command ****"
	fi
	raw_cmd=${cmd//&/}

	# check delay_time
	if [ "${delay_time}" = "" ]; then
		delay_time=1
	fi

	# check cmd_flag
	if [ "${cmd_flag}" = "" ]; then
		flag="run_save"
		force_disable_run_cmd="0"
	else
		check_param_with_separator "," "${cmd_flag}" "2" "${cmd}"
		flag="${cmd_flag%,*}"
		force_disable_run_cmd="${cmd_flag#*,}"
	fi

	if [ "${flag}" = "run" ]; then
		run_cmd_flag=1
		save_cmd_flag=0
	elif [ "${flag}" = "save" ]; then
		run_cmd_flag=0
		save_cmd_flag=1
	elif [ "${flag}" = "run_save" ]; then
		run_cmd_flag=1
		save_cmd_flag=1
	else
		print_error "\n**** Unknown run_or_save_flag[${flag}] for CMD[${cmd}] in run_and_save_bg_cmd_to_file_func ! ****"
	fi
	################## special case ##################
	if [ "${force_disable_run_cmd}" = "1" ]; then
		run_cmd_flag=0
	fi
	################## special case ##################

	# check save_param
	if [ "${save_param}" = "" ]; then
		save_log_flag="0"
		save_log_file="/dev/null"
	else
		check_param_with_separator "," "${save_param}" "2" "${cmd}"
		save_log_flag="${save_param%,*}"
		save_log_file="${save_param#*,}"
	fi

	# run CMD
	if [ "${run_cmd_flag}" = 1 ]; then
		if [ "${save_log_flag}" = "1" ]; then
			# print commands on the terminal
			echo -e "\n### ${cmd} \n" 2>&1 | tee -a "${save_log_file}"

			# Execute arguments as a shell command. 'eval' is necessary
			eval "${cmd} 2>&1 | tee -a ${save_log_file}"
			last_bg_pid="$!"

			sleep ${delay_time}
			p_exist_flag="$(ps | grep "${last_bg_pid}" | grep -v grep)"
			if [ "${p_exist_flag}" = "" ]; then
				print_run_cmd_error "\n**** BackGround Process: [${cmd}] return error ! ****"
			fi
		else
			# print commands on the terminal
			echo -e "\n### ${cmd} \n"

			# Execute arguments as a shell command. 'eval' is necessary
			eval "${cmd}"

			last_bg_pid="$!" && sleep ${delay_time}
			p_exist_flag="$(ps | grep "${last_bg_pid}" | grep -v grep)"
			if [ "${p_exist_flag}" = "" ]; then
				print_run_cmd_error "\n**** BackGround Process: [${cmd}] return error ! ****"
			fi
		fi
	fi

	# save CMD to file
	if [ "${save_cmd_flag}" = 1 ]; then
		# Save echo_CMD to script for print commands on the terminal
		echo -n 'echo -e "\n### ' >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
		echo -n -e "${cmd}" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
		echo ' \n"' >> "${RUN_EAZYAI_VIDEO_SCRIPT}"

		# Save CMD to script
		echo -e "${cmd}" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"

		# Save check_ret_function to script
		echo -e "sleep ${delay_time} && check_bg_proc_rval \"${cmd}\"\n" >> "${RUN_EAZYAI_VIDEO_SCRIPT}"
	fi
}


####################################################################################################
# load_module_func "$module_name" "$options" "$reload" "$sudo_cmd" "$force_disable_run_cmd,$save_log_flag,$save_log_file"
load_module_func()
{
	local module_name && local options && local reload && local sudo_cmd
	local param && local force_disable_run_cmd && local save_log_flag && local save_log_file
	module_name="$1" && options="$2" && reload="$3" && sudo_cmd="$4" && param="$5"

	if [ "$#" != "5" ]; then
		print_error "The number[$#] of input parameters for load_module_func is not equal to [5] !"
	fi
	if [ "${module_name}" = "" ]; then
		print_error "The module_name[${module_name}] for load_module_func is null !"
	fi

	check_param_with_separator "," "${param}" "3" "load_module_func"
	force_disable_run_cmd="$(echo "${param}" | cut -d ',' -f 1)"
	save_log_flag="$(echo "${param}" | cut -d ',' -f 2)"
	save_log_file="$(echo "${param}" | cut -d ',' -f 3)"

	if [ "${force_disable_run_cmd}" != "1" ]; then
		modinfo "${module_name}" > /dev/null
		if [ "$?" != "0" ]; then
			print_error "Module ${module_name} not found !"
		fi
	fi

	# The module has been loaded
	if [ "$(lsmod | grep "${module_name}" |grep -v grep)" != "" ]; then
		if [ "${reload}" = "1" ]; then   ### rmmod -> modprobe
			run_and_save_fg_cmd_to_file_func "${sudo_cmd} rmmod ${module_name} && ${sudo_cmd} modprobe ${module_name} ${options}" "1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		else
			print_info "The module[${module_name} ${options}] has been loaded !"
		fi
	else
		run_and_save_fg_cmd_to_file_func "${sudo_cmd} modprobe ${module_name} ${options}" "1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
	fi
}

# reset_system_func "$save_log_flag,$save_log_file"
reset_system_func()
{
	local save_param && local save_log_flag && local save_log_file

	if [ "$#" != "1" ]; then
		print_error "The number[$#] of input parameters for reset_system_func is not equal to [1] !"
	fi

	save_param="$1"
	check_param_with_separator "," "${save_param}" "2" "reset_system_func"
	save_log_flag="${save_param%,*}"
	save_log_file="${save_param#*,}"

	if [ "${save_log_flag}" = "1" ] && [ -f "${save_log_file}" ]; then
		save_param="1,${save_log_file}"
	else
		save_param="0,0"
	fi

	# Put system to IDLE
	local iav_state && iav_state="$(get_iav_state)"
	if [ "${iav_state}" != "IDLE" ] && [ "${iav_state}" != "Init" ]; then
		run_and_save_fg_cmd_to_file_func "${TEST_ENCODE_CMD} --idle --nopreview ${g_extra_idle_param}" "1" "run,0" "${save_param}"
	fi

	# killall test_aaa_service
	if [ "$(pgrep -f test_aaa_service)" != "" ]; then
		run_and_save_fg_cmd_to_file_func "killall -15 test_aaa_service" "1" "run,0" "${save_param}"
	fi
	# killall rtsp_server
	if [ "$(pgrep -f rtsp_server)" != "" ]; then
		run_and_save_fg_cmd_to_file_func "killall -15 rtsp_server" "1" "run,0" "${save_param}"
	fi
}

# load_cavalry_module_func "$cv_arch_list" "$arch_name" "$reload" "$sudo_cmd" "$force_disable_run_cmd,$save_log_flag,$save_log_file"
# load cavalry_driver and ucode
load_cavalry_module_func()
{
	local cv_arch_list && local arch_name && local reload && local sudo_cmd && local params
	local force_disable_run_cmd && local save_log_flag && local save_log_file

	cv_arch_list="$1" && arch_name="$2" && reload="$3" && sudo_cmd="$4" && params="$5"

	if [ "$#" != "5" ]; then
		print_error "The number[$#] of input parameters for load_cavalry_module_func is not equal to [5] !"
	fi

	if [ "${cv_arch_list}" = "" ] || [ "${arch_name}" = "" ]; then
		print_error "cv_arch_list or arch_name for load_cavalry_module_func is null !"
	fi
	if [ "$(assert_is_cv_arch "${cv_arch_list}" "${arch_name}")" != "${ASSERT_TRUE}" ]; then
		print_error "Current chip_arch: [${arch_name}] is not a CV chip and canot load cavalry !"
	fi
	check_param_with_separator "," "${params}" "3" "load_cavalry_module_func"
	force_disable_run_cmd="$(echo "${params}" | cut -d ',' -f 1)"
	save_log_flag="$(echo "${params}" | cut -d ',' -f 2)"
	save_log_file="$(echo "${params}" | cut -d ',' -f 3)"

	if [ "${force_disable_run_cmd}" != "1" ]; then
		modinfo cavalry > /dev/null
		if [ $? -ne 0 ]; then
			print_error "Not found cavalry module"
		fi
	fi

	if [ "$(lsmod | grep cavalry |grep -v grep)" != "" ]; then
		if [ "${reload}" = "1" ]; then ### rmmod -> modprobe
			print_info "Re-modprobe cavalry module !"
			run_and_save_fg_cmd_to_file_func "${sudo_cmd} rmmod cavalry && ${sudo_cmd} modprobe cavalry" \
				"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		else
			print_info "Cavalry Module has already been loaded !"
			return 0
		fi
	else
		run_and_save_fg_cmd_to_file_func "${sudo_cmd} modprobe cavalry" \
			"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
	fi
}

# cavalry_load_func "$cv_arch_list" "$arch_name" "$restart" "$force_disable_run_cmd,$save_log_flag,$save_log_file"
# start cavalry
cavalry_load_func()
{
	local cv_arch_list && local arch_name && local restart && local params
	local force_disable_run_cmd && local save_log_flag && local save_log_file

	cv_arch_list="$1" && arch_name="$2" && restart="$3" && params="$4"

	if [ "$#" != "4" ]; then
		print_error "The number[$#] of input parameters for cavalry_load_func is not equal to [4] !"
	fi

	if [ "${cv_arch_list}" = "" ] || [ "${arch_name}" = "" ]; then
		print_error "cv_arch_list or arch_name for cavalry_load_func is null !"
	fi
	if [ "$(assert_is_cv_arch "${cv_arch_list}" "${arch_name}")" != "${ASSERT_TRUE}" ]; then
		print_error "Current chip_arch: [${arch_name}] is not a CV chip and canot load cavalry !"
	fi
	check_param_with_separator "," "${params}" "3" "cavalry_load_func"
	force_disable_run_cmd="$(echo "${params}" | cut -d ',' -f 1)"
	save_log_flag="$(echo "${params}" | cut -d ',' -f 2)"
	save_log_file="$(echo "${params}" | cut -d ',' -f 3)"

	if [ ! -e "/lib/firmware/cavalry.bin" ]; then
		print_error "Not found /lib/firmware/cavalry.bin !"
	fi

	if [ "$(lsmod | grep cavalry |grep -v grep)" = "" ]; then
		print_error "Please load cavalry_module before running cavalry_load !"
	fi

	local cavalry_status && cavalry_status="$(get_cavalry_status)"
	if [ "${cavalry_status}" = "${CAVALRY_STATUS_STARTED}" ]; then
		if [ "${restart}" = "1" ]; then
			print_info "Restart cavalry !"
			run_and_save_fg_cmd_to_file_func "cavalry_load -f /lib/firmware/cavalry.bin -r" \
				"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		else
			print_info "Cavalry Status is \"${CAVALRY_STATUS_STARTED}\" !"
			return 0
		fi
	elif [ "${cavalry_status}" = "${CAVALRY_STATUS_STOPPED}" ]; then
		run_and_save_fg_cmd_to_file_func "cavalry_load -f /lib/firmware/cavalry.bin -r" \
			"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
	else
		print_error "Unknown cavalry_status !"
	fi
}

# Note: For CV5x, overlay in DSP SHARED MEM REGION, blur in DSP PRIVATE MEM REGION
# reallocate_memory_part_size_func "$overlay_part_id,$overlay_part_size,overlay_region(or null)" "$blur_part_id,$blur_part_size,blur_region(or null)" "$usr_part_id,$usr_part_size,usr_region(or null)" "$force_disable_run_cmd,$save_log_flag,$save_log_file"
reallocate_memory_part_size_func()
{
	local overlay_param && local blur_param && local usr_param && local params
	local overlay_enable && local overlay_part_id && local overlay_part_size && local overlay_region && local overlay_region_param
	local blur_enable && local blur_part_id && local blur_part_size && local blur_region && local blur_region_param
	local usr_enable && local usr_part_id && local usr_part_size && local usr_region && local usr_region_param
	local params && local force_disable_run_cmd && local save_log_flag && local save_log_file

	overlay_param="$1" && blur_param="$2" && usr_param="$3" && params="$4"

	if [ "$#" != "4" ]; then
		print_error "The number[$#] of input parameters for reallocate_memory_part_size_func is not equal to [4] !"
	fi

	if [ "${overlay_param}" != "null" ]; then
		check_param_with_separator "," "${overlay_param}" "3" "reallocate_memory_part_size_func_for_check_overlay_param"
		overlay_part_id="$(echo "${overlay_param}" | cut -d ',' -f 1)"
		overlay_part_size="$(echo "${overlay_param}" | cut -d ',' -f 2)"
		overlay_region="$(echo "${overlay_param}" | cut -d ',' -f 3)"

		if [ "$(assert_value_is_natural_number "${overlay_part_id}")" != "${ASSERT_TRUE}" ]; then
			print_error "The overlay_part_id[${overlay_part_id}] for reallocate_memory_part_size_func is not natural_number !"
		fi
		if [ "$(assert_value_is_hex "${overlay_part_size}")" != "${ASSERT_TRUE}" ]; then
			print_error "The overlay_part_size[${overlay_part_size}] for reallocate_memory_part_size_func is not hexadecimal !"
		fi
		if [ "${overlay_region}" = "DSP_PRIVATE_MEM_REGION" ]; then
			echo ""
		elif [ "${overlay_region}" = "DSP_SHARED_MEM_REGION" ]; then
			overlay_region_param="-S"   ### Add "-S" for DSP SHARED MEM REGION
		else
			print_error "The overlay_region[${overlay_region}] is not supported. Only support private or shared !"
		fi

		overlay_enable="1"
	fi

	if [ "${blur_param}" != "null" ]; then
		check_param_with_separator "," "${blur_param}" "3" "reallocate_memory_part_size_func_for_check_blur_param"
		blur_part_id="$(echo "${blur_param}" | cut -d ',' -f 1)"
		blur_part_size="$(echo "${blur_param}" | cut -d ',' -f 2)"
		blur_region="$(echo "${blur_param}" | cut -d ',' -f 3)"

		if [ "$(assert_value_is_natural_number "${blur_part_id}")" != "${ASSERT_TRUE}" ]; then
			print_error "The blur_part_id[${blur_part_id}] for reallocate_memory_part_size_func is not natural_number !"
		fi
		if [ "$(assert_value_is_hex "${blur_part_size}")" != "${ASSERT_TRUE}" ]; then
			print_error "The blur_part_size[${blur_part_size}] for reallocate_memory_part_size_func is not hexadecimal !"
		fi
		if [ "${blur_region}" = "DSP_PRIVATE_MEM_REGION" ]; then
			echo ""
		elif [ "${blur_region}" = "DSP_SHARED_MEM_REGION" ]; then
			blur_region_param="-S"   ### Add "-S" for DSP SHARED MEM REGION
		else
			print_error "The blur_region[${blur_region}] is not supported. Only support private or shared !"
		fi

		blur_enable="1"
	fi

	if [ "${usr_param}" != "null" ]; then
		check_param_with_separator "," "${usr_param}" "3" "reallocate_memory_part_size_func_for_check_usr_param"
		usr_part_id="$(echo "${usr_param}" | cut -d ',' -f 1)"
		usr_part_size="$(echo "${usr_param}" | cut -d ',' -f 2)"
		usr_region="$(echo "${usr_param}" | cut -d ',' -f 3)"

		if [ "$(assert_value_is_natural_number "${usr_part_id}")" != "${ASSERT_TRUE}" ]; then
			print_error "The usr_part_id[${usr_part_id}] for reallocate_memory_part_size_func is not natural_number !"
		fi
		if [ "$(assert_value_is_hex "${usr_part_size}")" != "${ASSERT_TRUE}" ]; then
			print_error "The usr_part_size[${usr_part_size}] for reallocate_memory_part_size_func is not hexadecimal !"
		fi
		if [ "${usr_region}" = "DSP_PRIVATE_MEM_REGION" ]; then
			echo ""
		elif [ "${usr_region}" = "DSP_SHARED_MEM_REGION" ]; then
			usr_region_param="-S"   ### Add "-S" for DSP SHARED MEM REGION
		else
			print_error "The usr_region[${usr_region}] is not supported. Only support private or shared !"
		fi

		usr_enable="1"
	fi

	check_param_with_separator "," "${params}" "3" "reallocate_memory_part_size_func"
	force_disable_run_cmd="$(echo "${params}" | cut -d ',' -f 1)"
	save_log_flag="$(echo "${params}" | cut -d ',' -f 2)"
	save_log_file="$(echo "${params}" | cut -d ',' -f 3)"

	# Start to run
	if [ "${overlay_enable}" = "1" ] || [ "${blur_enable}" = "1" ] || [ "${usr_enable}" = "1" ]; then
		local iav_state && iav_state="$(get_iav_state)"
		if [ "${iav_state}" != "IDLE" ]; then
			run_and_save_fg_cmd_to_file_func "${TEST_ENCODE_CMD} --idle --nopreview ${g_extra_idle_param}" "1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		fi
	fi

	if [ "${overlay_enable}" = "1" ]; then
		if [ "$(grep IAV_PART_OVERLAY < /proc/ambarella/cma)" != "" ]; then  ## cat /proc/ambarella/cma
			run_and_save_fg_cmd_to_file_func "${TEST_MEMPART_CMD} -m ${overlay_part_id} -f" "1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		fi
		run_and_save_fg_cmd_to_file_func "${TEST_MEMPART_CMD} -m ${overlay_part_id} -s ${overlay_part_size} ${overlay_region_param}" \
				"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
	fi

	if [ "${blur_enable}" = "1" ]; then
		if [ "$(grep IAV_PART_BLUR < /proc/ambarella/cma)" != "" ]; then  ## cat /proc/ambarella/cma
			run_and_save_fg_cmd_to_file_func "${TEST_MEMPART_CMD} -m ${blur_part_id} -f" "1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		fi
		run_and_save_fg_cmd_to_file_func "${TEST_MEMPART_CMD} -m ${blur_part_id} -s ${blur_part_size} ${blur_region_param}" \
				"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
	fi

	if [ "${usr_enable}" = "1" ]; then
		if [ "$(grep IAV_PART_USR < /proc/ambarella/cma)" != "" ]; then  ## cat /proc/ambarella/cma
			run_and_save_fg_cmd_to_file_func "${TEST_MEMPART_CMD} -m ${usr_part_id} -f" "1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
		fi
		run_and_save_fg_cmd_to_file_func "${TEST_MEMPART_CMD} -m ${usr_part_id} -s ${usr_part_size} ${usr_region_param}" \
				"1" "run_save,${force_disable_run_cmd}" "${save_log_flag},${save_log_file}"
	fi
}

# calc_pyramid_layer_res $input_res $ds_ratio $ratio_num $align_res
# check the resolution with "test_encode --show-resource-cfg | grep crop_win" or "test_yuvcap -c 0 -P 0~6 -f cap_pyramid"
calc_pyramid_layer_res()
{
	local input_res && local input_w && local input_h
	local ds_ratio && local ratio_num
	local align_res && local align_w && local align_h
	local w_mul && local h_mul && local w && local h

	input_res="$1" && ds_ratio="$2" && ratio_num="$3" && align_res="$4"

	if [ "$#" != "4" ]; then
		print_error_with_flag "The number[$#] of input parameters for calc_pyramid_layer_res is not equal to [4] !"
	fi

	check_res_normal_format "${input_res}" "input_res format"
	check_res_normal_format "${align_res}" "align_res format"

	# "bc" can not be used in EVK
	if [ "${ds_ratio}" = "0" ]; then
		print_error_with_flag "The ds_ratio[${ds_ratio}] for calc_pyramid_layer_res cannot be 0 !"
	fi
	if [ "${ratio_num}" -lt 0 ]; then
		print_error_with_flag "The ratio_num[${ratio_num}] for calc_pyramid_layer_res cannot be less than 0 !"
	fi
	if [ "${ratio_num}" -eq 0 ]; then
		echo "${input_res}"
		return 0
	fi

	input_w="${input_res%x*}" && input_h="${input_res#*x}"
	align_w="${align_res%x*}" && align_h="${align_res#*x}"

	### round_up w
	w_mul="$(echo | awk "{print ${input_w} / (${ds_ratio}**${ratio_num}) / ${align_w}}")"
	if [ "$(echo "${w_mul}" | grep "\.")" = "" ]; then
		w="$(echo | awk "{print ${w_mul} * ${align_w}}")"
	else
		w="$(echo | awk "{print $((${w_mul%.*} + 1)) * ${align_w}}")"
	fi

	### round_up h
	h_mul="$(echo | awk "{print ${input_h} / (${ds_ratio}**${ratio_num}) / ${align_h}}")"
	if [ "$(echo "${h_mul}" | grep "\.")" = "" ]; then
		h="$(echo | awk "{print ${h_mul} * ${align_h}}")"
	else
		h="$(echo | awk "{print $((${h_mul%.*} + 1)) * ${align_h}}")"
	fi

	echo "${w}x${h}"
}

# get_pyramid_all_layer_res ${pyramid_layer_num}
# return ${layer_0_w}x${layer_0_h},${layer_1_w}x${layer_1_h},${layer_2_w}x${layer_2_h} ...
# check the resolution with "test_encode --show-resource-cfg | grep crop_win" or "test_yuvcap -c 0 -P 0~6 -f cap_pyramid"
get_pyramid_all_layer_res()
{
	local layer_num && local all_layer_info && local line_num
	local w && local h && local all_layer_res && local iav_state

	if [ "$#" != "1" ]; then
		print_error_with_flag "The number[$#] of input parameters for get_pyramid_all_layer_res is not equal to [1] !"
	fi

	layer_num=$1

	iav_state="$(get_iav_state)"
	if [ "${iav_state}" != "Preview" ] && [ "${iav_state}" != "Encoding" ]; then
		print_error_with_flag "iav_state[${iav_state}] is not Preview or Encoding, please check !"
	fi

	all_layer_info="$(${TEST_ENCODE_CMD} --show-resource-cfg | grep crop_win)"
	if [ "${all_layer_info}" = "" ]; then
		print_error_with_flag "The all_layer_info got from \"${TEST_ENCODE_CMD} --show-resource-cfg\" is null !"
	fi

	for line_num in $(seq 1 "${layer_num}"); do
		w="$(echo "${all_layer_info}" | sed -n "${line_num}p" | cut -d , -f 3 | tr -d -c "0-9")"
		h="$(echo "${all_layer_info}" | sed -n "${line_num}p" | cut -d , -f 4 | tr -d -c "0-9")"

		if [ "${w}" = "" ] || [ "${h}" = "" ]; then
			print_error_with_flag "Get the w[${w}] or h[${h}] of [${line_num}-th] pyramid_layer failed !"
		else
			if [ "${all_layer_res}" = "" ]; then
				all_layer_res="${w}x${h}"
			else
				all_layer_res="${all_layer_res}"",""${w}x${h}"
			fi
		fi
	done

	echo "${all_layer_res}"
}

