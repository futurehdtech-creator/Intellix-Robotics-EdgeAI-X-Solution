###############################################################################
## amba_gst_helper/source/scenarios/multi_src_inference/Makefile
##
## Copyright (C) 2025 Ambarella International LP
##
## This library is free software; you can redistribute it and/or
## modify it under the terms of the GNU Library General Public
## License as published by the Free Software Foundation; either
## version 2 of the License, or (at your option) any later version.
##
##################################################################################

default: all

include ../../../ambabuild/prerequisites.mk

include $(TOP_DIR)/ambabuild/config.mk
include $(TOP_DIR)/ambabuild/extern_lib.mk

COMPONENT_SRC := $(shell find ./ -name '*.c')
COMPONENT_OBJ := $(COMPONENT_SRC:.c=.o)

COMPONENT_INC := -I $(TOP_DIR)/include $(EXTERN_LIB_GST_INC) $(EXTERN_LIB_GST_PLUGIN_BASE_INC) $(EXTERN_LIB_FREETYPE_INC)
COMPONENT_INC += $(EXTERN_LIB_BZIP2_INC) $(EXTERN_LIB_LIBZ_INC) $(EXTERN_LIB_PNG_INC)
COMPONENT_INC += $(EXTERN_LIB_LWAPPUTILS_INC) $(EXTERN_LIB_ALSALIB_INC) $(EXTERN_LIB_GLIB2_INC)
COMPONENT_INC += $(EXTERN_LIB_CAVALRY_MEM_INC) $(EXTERN_LIB_VPROC_INC) $(EXTERN_LIB_NNCTRL_INC)

include $(TOP_DIR)/ambabuild/rules.mk
