#!/bin/bash
#
# create_video_info.sh
#
# History:
#	2023/05/31 - [Qiangqiang Zhang] created file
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

#################################################################################################
# For shellcheck
# Introduce exclude types of warnings
# SC2034: <var> appears unused. Verify it or export it. (Maybe this <var> is represented by variables)
# SC2154: <var> is referenced but not assigned. (Because variables may be defined in included files)
#
# shellcheck disable=SC2034,SC2154
#
# Execute the following command on the command line to check the shell script
# 	build $ shellcheck create_video_info.sh
#################################################################################################


save_to_file()
{
	echo -e "$1" >> "${EAZYAI_VIDEO_INFO_FILE}"
}

create_video_info_header()
{
	rm -rf "${EAZYAI_VIDEO_INFO_FILE}"

	# Add the header
	{
		echo -e "#########################################"
		echo -e "############## Video Info ###############\n"
	} > "${EAZYAI_VIDEO_INFO_FILE}"
}

create_video_info_tail()
{
	echo -e "\n################## End ##################\n" >> "${EAZYAI_VIDEO_INFO_FILE}"
}

# save_canvas_params_to_file "$canvas_id,$canvas_res" ...
save_canvas_params_to_file()
{
	local canvas_num && local idx && local param_idx && local params
	local canvas_id && local canvas_res

	if [ "$#" -lt 1 ]; then
		print_error "The number[$#] of input parameters for save_canvas_params_to_file cannot be less than 1 !"
	fi
	if [ "$1" = "" ]; then
		canvas_num=0
	else
		canvas_num=$#
	fi

	{
		echo -e "  Canvas:"
		echo -e "    num: ${canvas_num}"
	} >> "${EAZYAI_VIDEO_INFO_FILE}"

	if [ "${canvas_num}" -gt 0 ]; then
		for param_idx in $(seq 1 "${canvas_num}"); do
			idx="$((param_idx - 1))"
			params="$(eval echo \$"${param_idx}")"
			if [ "$(echo "${params}" | grep ",")" = "" ] || [ "$(echo "${params}" | grep "x")" = "" ]; then
				print_error "The format of ${param_idx}-th parameter for save_canvas_params_to_file is error !"
			fi

			canvas_id="${params%,*}"
			canvas_res="${params#*,}"
			{
				echo -e "    index_${idx}:"
				echo -e "      id: ${canvas_id}"
				echo -e "      res: ${canvas_res}"
			} >> "${EAZYAI_VIDEO_INFO_FILE}"
		done
	fi
}

create_canvas_cfg_to_file()
{
	# Only HDMI
	if [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" != "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "0,${lua_main_source_buf_w}x${lua_main_source_buf_h}" "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		else
			save_canvas_params_to_file "0,${lua_main_source_buf_w}x${lua_main_source_buf_h}"
		fi
	# HDMI and stream_A
	elif [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			save_canvas_params_to_file ""
		fi
	# HDMI and stream_B
	elif [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "0,${lua_main_source_buf_w}x${lua_main_source_buf_h}" "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			save_canvas_params_to_file "0,${lua_main_source_buf_w}x${lua_main_source_buf_h}"
		fi
	# HDMI and stream_A, stream_B
	elif [ "${enable_hdmi}" = "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			save_canvas_params_to_file ""
		fi
	# Only stream_A
	elif [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			save_canvas_params_to_file ""
		fi
	# Only stream_B
	elif [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "0,${lua_main_source_buf_w}x${lua_main_source_buf_h}" "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			save_canvas_params_to_file "0,${lua_main_source_buf_w}x${lua_main_source_buf_h}"
		fi
	# Only stream_A and stream_B
	elif [ "${enable_hdmi}" != "1" ] && [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
		if [ "${second_source_buf_is_null}" != "1" ]; then
			save_canvas_params_to_file "1,${lua_second_source_buf_w}x${lua_second_source_buf_h}"
		elif [ "${second_source_buf_is_null}" = "1" ]; then
			save_canvas_params_to_file ""
		fi
	fi
}

# save_pyramid_params_to_file "$pyramid_valid_layer_dict"
save_pyramid_params_to_file()
{
	local valid_layer_dict && local layer_num && local idx
	local layer_id && local layer_name && local layer_res

	if [ "$#" -ne 1 ]; then
		print_error "The number[$#] of input parameters for save_pyramid_params_to_file is error !"
	fi

	valid_layer_dict=$1    ### valid_index:res,valid_index:res
	if [ "${valid_layer_dict}" = "" ]; then
		layer_num=0
	else
		layer_num="$(echo "${valid_layer_dict}" | awk -F "," '{printf NF}')"
	fi

	{
		echo -e "  Pyramid:"
		echo -e "    num: ${layer_num}"
	} >> "${EAZYAI_VIDEO_INFO_FILE}"

	if [ "${layer_num}" -gt 0 ]; then
		for idx in $(seq 1 "${layer_num}"); do
			layer_id="$(echo "${valid_layer_dict}" | cut -d "," -f "${idx}" | cut -d ":" -f 1)"
			layer_res="$(echo "${valid_layer_dict}" | cut -d "," -f "${idx}" | cut -d ":" -f 2)"

			{
				echo -e "    index_$((idx - 1)):"
				echo -e "      id: ${layer_id}"
				echo -e "      res: ${layer_res}"
			} >> "${EAZYAI_VIDEO_INFO_FILE}"
		done
	fi
}

create_pyramid_cfg_to_file()
{
	save_pyramid_params_to_file "${pyramid_valid_layer_dict}"
}

create_vca_cfg_to_file()
{
	save_to_file "VCA:"

	create_canvas_cfg_to_file
	create_pyramid_cfg_to_file
}

create_stream_cfg_to_file()
{
	local stream_num && local idx
	local stream_1_res && local stream_2_res && local stream_res
	local stream_1_id && local stream_2_id && local stream_id

	save_to_file "  Stream:"

	# only stream_A
	if [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" != "1" ]; then
		stream_num=1
		stream_1_res="${stream_A_res}"
		stream_1_id=1
	# only stream_B
	elif [ "${enable_stream_A}" != "1" ] && [ "${enable_stream_B}" = "1" ]; then
		stream_num=1
		stream_1_id=2
		stream_1_res="${stream_B_res}"
	# stream_A and stream_B
	elif [ "${enable_stream_A}" = "1" ] && [ "${enable_stream_B}" = "1" ]; then
		stream_num=2
		stream_1_id=1
		stream_2_id=2
		stream_1_res="${stream_A_res}"
		stream_2_res="${stream_B_res}"
	# No stream
	else
		stream_num=0
	fi

	save_to_file "    num: ${stream_num}"

	if [ "${stream_num}" -gt 0 ]; then
		for idx in $(seq 1 "${stream_num}"); do
			stream_id="stream_""${idx}""_id"
			stream_res="stream_""${idx}""_res"

			{
				echo -e "    index_$((idx - 1)):"
				echo -e "      id: $(eval echo \$"${stream_id}")"
				echo -e "      res: $(eval echo \$"${stream_res}")"
			} >> "${EAZYAI_VIDEO_INFO_FILE}"
		done
	fi
}

create_vout_cfg_to_file()
{
	local hdmi_num

	if [ "${enable_hdmi}" = "1" ]; then
		hdmi_num=1
	else
		hdmi_num=0
	fi

	{
		echo -e "  Vout:"
		echo -e "    hdmi_num: ${hdmi_num}"
	} >> "${EAZYAI_VIDEO_INFO_FILE}"

	if [ "${hdmi_num}" -gt 0 ]; then
		{
			echo -e "    fb_id: ${DEFAULT_FB_ID}"
		} >> "${EAZYAI_VIDEO_INFO_FILE}"
	fi
}

create_display_cfg_to_file()
{
	save_to_file "Display:"

	create_stream_cfg_to_file
	create_vout_cfg_to_file
}

create_video_info()
{
	create_video_info_header

	create_vca_cfg_to_file
	save_to_file ""
	create_display_cfg_to_file

	create_video_info_tail
}

create_video_info


