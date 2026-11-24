-- CV75 single-camera face path for a native 3840x2160 VIN.
-- canvas0/stream0: untouched 4K source; canvas1: manual-feed 1080p source;
-- stream1: 1080p EFM output written by face_mask_efm.
-- Sensor/bridge/AAA must already expose vsrc_id 0.

vsrc_0 = {
  vsrc_id = 0,
  mode = "3840x2160",
  hdr_mode = "linear",
  fps = 30,
  bits = 0,
}

chan_0 = {
  id = 0,
  vsrc = vsrc_0,
  vsrc_ctx = 0,
  img_stats_src_chan = "chan_0",
  sensor_ctrl = 1,
  max_padding_width = 0,
  idsp_fps = 0,
  lens_warp = 0,
  max_main_input_width = 0,
  mctf_cmpr = 1,
  c2y_burst_tile = 1,
  extra_downscale = 0,
  high_perf_enable = 1,
  main = {
    max_output = {3840, 0},
    input = {0, 0, 3840, 2160},
    output = {0, 0, 3840, 2160},
  },
  second = {
    max_output = {0, 0},
    input = {0, 0, 0, 0},
    output = {0, 0, 0, 0},
  },
  third = {
    max_output = {1920, 0},
    input = {0, 0, 3840, 2160},
    output = {0, 0, 1920, 1080},
  },
  fourth = {
    max_output = {0, 0},
    input = {0, 0, 0, 0},
    output = {0, 0, 0, 0},
  },
  fifth = {
    max_output = {0, 0},
    input = {0, 0, 0, 0},
    output = {0, 0, 0, 0},
  },
  pyramid = {
    input_buf_id = 0,
    scale_type = 0,
    buf_addr = 0,
    buf_size = 0,
    manual_feed = 0,
    item_num = 0,
    layer_map = 0,
    layers = {
      {crop_win = {0, 0, 0, 0}},
      {crop_win = {0, 0, 0, 0}},
      {crop_win = {0, 0, 0, 0}},
      {crop_win = {0, 0, 0, 0}},
      {crop_win = {0, 0, 0, 0}},
      {crop_win = {0, 0, 0, 0}},
    },
  },
}

stream_0 = {
  id = 0,
  max_size = {3840, 2160},
  max_M = 1,
  fast_seek_enable = 0,
  two_ref_enable = 0,
  max_svct_layers_minus_1 = 0,
  max_num_minus_1_ltrs = 0,
  codec_enable = 0,
}

stream_1 = {
  id = 1,
  max_size = {1920, 1080},
  max_M = 1,
  fast_seek_enable = 0,
  two_ref_enable = 0,
  max_svct_layers_minus_1 = 0,
  max_num_minus_1_ltrs = 0,
  possible_enc_src_map = 0,
  codec_enable = 0,
  efm_enable = 1,
  efm_buf_num = 3,
  efm_size = {1920, 1080},
  efm_skip_waiting = 1,
}

_resource_config_ = {
  version = 1,
  log_level = 1,
  channels = {chan_0},
  canvas = {
    {
      type = "encode",
      size = {3840, 2160},
      source = {"chan_0.main"},
      extra_dram_buf = 0,
    },
    {
      type = "encode",
      size = {1920, 1080},
      source = {"chan_0.third"},
      extra_dram_buf = 2,
      manual_feed = 1,
      feed_frame_num = 5,
    },
  },
  streams = {stream_0, stream_1},
}

return _resource_config_
