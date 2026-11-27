###########################################################
## History:
##    2022/10/19 - [Qiangqiang Zhang] Create
##
## Copyright (c) 2022 Ambarella International LP
##
## This file and its contents ("Software") are protected by intellectual
## property rights including, without limitation, U.S. and/or foreign
## copyrights. This Software is also the confidential and proprietary
## information of Ambarella International LP and its licensors. You may not use, reproduce,
## disclose, distribute, modify, or otherwise prepare derivative works of this
## Software or any portion thereof except pursuant to a signed license agreement
## or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
## In the absence of such an agreement, you agree to promptly notify and return
## this Software to Ambarella International LP
##
## THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
## INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
## MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
## IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
## INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
## (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
## LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
## INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
## CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
## ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
## POSSIBILITY OF SUCH DAMAGE.
###########################################################


PACKAGE_NAME = cnngui

.PHONY: all clean install

all:

include $(ENV_MAKE_DIR)/inc.ins.mk


CNNGUI_SRCS = cnngui/cnngui.json
CNNGUI_OBJ_PATH = $(OUT_PATH)/cnngui/
CNNGUI_OBJ_PATH_SRCS = $(patsubst %,$(OUT_PATH)/%, $(CNNGUI_SRCS))

### object -> sysroot. The prefix is /usr/share
INSTALL_DATAS_json = $(CNNGUI_OBJ_PATH_SRCS) /ambarella/eazyai


all:
	@mkdir -p $(CNNGUI_OBJ_PATH)
	@cp -drfp $(CNNGUI_SRCS) $(CNNGUI_OBJ_PATH)
	@chmod +x $(CNNGUI_OBJ_PATH_SRCS)
	@echo "Build $(PACKAGE_NAME) Done."

clean:
	@echo "Clean $(PACKAGE_NAME) Done."

install: install_datas_json


