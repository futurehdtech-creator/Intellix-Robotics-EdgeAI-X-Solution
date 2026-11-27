--[[
History:
  2022-10-26 - [Yingjie Xue] created file
  2024-07-30 - [Junshuai ZHU] modified file

Copyright (c) 2024 Ambarella International LP

This file and its contents ("Software") are protected by intellectual
property rights including, without limitation, U.S. and/or foreign
copyrights. This Software is also the confidential and proprietary
information of Ambarella International LP and its licensors. You may not use, reproduce,
disclose, distribute, modify, or otherwise prepare derivative works of this
Software or any portion thereof except pursuant to a signed license agreement
or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
In the absence of such an agreement, you agree to promptly notify and return
this Software to Ambarella International LP.

This file includes sample code and is only for internal testing and evaluation.  If you
distribute this sample code (whether in source, object, or binary code form), it will be
without any warranty or indemnity protection from Ambarella International LP or its affiliates.

THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.

--]]

--[[
This lua file supports:
yolov7, but not yolov7_tiny. yolov7_tiny shares the some configuration as yolov5.
--]]

_nn_arm_nms_config_ = {
	conf_threshold = 0.3,    -- Confidence threshold
	nms_threshold = 0.5,     -- NMS threshold
	top_k = 200,             -- Top k on each class
	class_num = 80,          -- class num
	use_multi_cls = 0,       -- 0: use the best class for one object; 1: use multi classes for one object; > 1: Invalid
	use_exp = 0,             -- 0: disable; 1: enable; If enable, the bbox position is calculated using exponential function(exp), otherwise, use square(pow). Normally yolov3 need to enable this flag, while v5/v7/p disable it.
	anchors_value = {12, 16, 19, 36, 40, 28, 36, 75, 76, 55, 72, 146, 142, 110, 192, 243, 459, 401}, -- Anchors for above three feature maps
	log_level = 2,           -- 0 none, 1 error, 2 notice, 3 debug, 4 verbose.
}
