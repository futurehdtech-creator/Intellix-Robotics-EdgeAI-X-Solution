#!/bin/bash
#
# test_api_eazyai_core_all.sh
#
# History:
#	2023/01/11 - [Du You] created
#	2023/05/05 - [Du You] modified
#
# Copyright (c) 2023 Ambarella International LP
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

# print_error $msg
print_error()
{
	div_str="===================================================================="
	echo -e "\033[31m ERROR: $1 \033[0m"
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

export_amba_conf()
{
	if [ -f "/etc/ambarella.conf" ]; then
		source /etc/ambarella.conf
	else
		print_error "Can't find /etc/ambarella.conf !"
	fi
}

# Parameter Initialization
ARGS=$(getopt -o m:,i:,o:,a:,h \
--long mode:,input_dir:,output_dir:,arch_dir:,help \
-n "$0" -- "$@")
if [ $? -ne 0 ]; then
	print_error "Failed to get parameters, terminating..."
fi

eval set -- "${ARGS}"

mode=""

while true
do
	case "$1" in
		-m|--mode)
			case "$2" in
				"")
					print_error "Option --mode, no argument"
				;;
				*)
					mode=$2
					shift 2
				;;
			esac
		;;
		-i|--input_dir)
			case "$2" in
				"")
					print_error "Option --input_dir, no argument"
				;;
				*)
					input_dir=$2
					shift 2
				;;
			esac
		;;
		-o|--output_dir)
			case "$2" in
				"")
					print_error "Option --output_dir, no argument"
				;;
				*)
					output_dir=$2
					shift 2
				;;
			esac
		;;
		-a|--arch_dir)
			case "$2" in
				"")
					print_error "Option --arch_dir, no argument"
				;;
				*)
					arch_dir=$2
					shift 2
				;;
			esac
		;;
		-h|--help)
			echo "parameters:"
			echo "  -m|--mode       followed by 'a' or 'm' to select auto cases or manual cases. If not used, the default behavior is to run all cases."
			echo "  -i|--input_dir  path of folder containing test materials."
			echo "  -a|--arch_dir   path of folder containing arch-specific test materials."
			echo "  -o|--output_dir path of folder saving output files."
			echo "usage e.g.:"
			echo "  $0 -i /sdcard/mmcblk1/api_test/material -o /sdcard/mmcblk1/api_test/out -a /sdcard/mmcblk1/api_test/material/cv22_cv25"
			exit 0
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

echo "mode: $mode"
echo "input_dir: $input_dir"
echo "output_dir: $output_dir"
echo "arch_dir: $arch_dir"

if [ "$mode" != "" ] && [ "$mode" != "a" ] && [ "$mode" != "m" ]; then
	print_error "Parameter --mode error!"
	exit -1
fi

if [ "$input_dir" = "" ] || [ "$output_dir" = "" ] || [ "$arch_dir" = "" ]; then
	print_error "Parameter --input_dir, --output_dir or --arch_dir error!"
	exit -1
fi

# get ${SYS_BOARD_BSP}
export_amba_conf

# upgrade cavalry binary files
test_api_eazyai_core_upgrade_cavalry_bin.sh -a $arch_dir

set -x
# p00
# load ucode
init.sh
test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p00$mode

#p01
modprobe cavalry;cavalry_load -f /lib/firmware/cavalry.bin -r
test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p01$mode

#p02
quick_ipc.sh --stream_A 1080p --reallocate_mem overlay,0x00A00000
test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p02$mode

#p03
if [ "${SYS_BOARD_BSP}" = "cv25m_pinenut" ]; then
	print_info "${SYS_BOARD_BSP} does not support p03's HDMI, the test is skipped!"
else
	quick_ipc.sh --hdmi 720p --fb_num 3
	test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p03$mode
fi

#p04
if [ "${SYS_BOARD_BSP}" = "cv25m_pinenut" ]; then
	print_info "${SYS_BOARD_BSP} does not support p04's HDMI, the test is skipped!"
else
	quick_ipc.sh --stream_A 1080p --hdmi 720p --fb_num 3 --reallocate_mem overlay,0x00A00000
	test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p04$mode
fi

#p05
quick_ipc.sh --stream_A 1080p --enc_dummy_latency 4 --reallocate_mem overlay,0x01200000 --pyramid_scale_type 2 --pyramid_layer_1_rescale_size 720x480 --pyramid_manual_map 0x03
test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p05$mode

#p06
quick_ipc.sh --stream_A 1080p --stream_B 720p --blur --reallocate_mem overlay,0x01200000:blur,0x00100000 --img_scale
test_api_eazyai_core -i $input_dir -o $output_dir -a $arch_dir --case_prefix p06$mode

echo "Done"
echo "Please check the report files in $output_dir."
