local virtual_mode = {
  width = 1920,
  height = 1080,
  bits = 12,
  max_fps = 60,
  default_fps = 30,
  hdr_mode = "linear",
  video_type = "rgb_raw",
  sensor_id = 0x3014,
  agc_db_step = 0x00180000,
}

local virtual_vin = {
  vsrc_id = 0,
  mode = "1080p",
  hdr_mode = "linear",
  fps = 30,
  bits = 0,
  virt_mode_cfg_enable = 1,
  virt_mode_cfg = virtual_mode,
}

local channel = {
  id = 0,
  vsrc = virtual_vin,
  vsrc_ctx = 0,
  img_stats_src_chan = "chan_0",
  sensor_ctrl = 1,
  max_padding_width = 0,
  idsp_fps = 0,
  lens_warp = 0,
  max_main_input_width = 0,
  mctf_cmpr = 1,
  main = {
    max_output = {0, 0},
    input = {0, 0, 0, 0},
    output = {0, 0, 1920, 1080},
  },
}

_resource_config_ = {
  version = 1,
  log_level = 0,
  channels = {channel},
  canvas = {
    {type = "encode", size = {0, 0}, source = {"chan_0.main"}, extra_dram_buf = 0},
  },
  streams = {
    -- Keep slot A so the SDK resource table places EFM in slot B.
    {id = 0, max_size = {1920, 1080}, max_M = 1, codec_enable = 0},
    {
      id = 1,
      max_size = {1920, 1080},
      max_M = 1,
      possible_enc_src_map = 0,
      codec_enable = 0,
      efm_enable = 1,
      efm_buf_num = 3,
      efm_size = {1920, 1080},
      efm_skip_waiting = 1,
    },
  },
}

return _resource_config_
