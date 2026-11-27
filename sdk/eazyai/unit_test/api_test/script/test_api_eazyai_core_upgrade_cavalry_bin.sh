#!/bin/bash
#
# test_api_eazyai_core_upgrade_cavalry_bin.sh
#
# History:
#	2023/05/05 - [Du You] created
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

# Parameter Initialization
ARGS=$(getopt -o a:,h \
--long arch_dir:,help \
-n "$0" -- "$@")
if [ $? -ne 0 ]; then
	print_error "Failed to get parameters, terminating..."
fi

eval set -- "${ARGS}"

while true
do
	case "$1" in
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
			echo "  -a|--arch_dir   path of folder containing arch-specific cavalry binary files."
			echo "usage e.g.:"
			echo "  $0 -a /sdcard/mmcblk1/api_test/material/cv22_cv25"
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

echo "arch_dir:   $arch_dir"

if [ "$arch_dir" = "" ]; then
	print_error "Parameter --arch_dir error!"
	exit -1
fi

find $arch_dir -maxdepth 1 -type f -name "*_cavalry.bin" | while read -r cavalry_bin_file; do
	if [ ! -f $cavalry_bin_file.bak ]; then
    	echo make backup of $cavalry_bin_file
		mv $cavalry_bin_file $cavalry_bin_file.bak
	fi
done

find $arch_dir -maxdepth 1 -type f -name "*_cavalry.bin.bak" | while read -r cavalry_bin_file_bak; do
    echo upgrade $cavalry_bin_file_bak
	cavalry_gen -f $cavalry_bin_file_bak -t ${cavalry_bin_file_bak%.bak}
done

echo "Done"
echo "Old cavalry binary files are saved as *_cavalry.bin.bak."
