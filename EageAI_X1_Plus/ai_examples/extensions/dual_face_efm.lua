-- CV75 dual EFM (face mosaic):
--   chan_0: IMX678 4K VIN -> main downscaled to 1920x1080 -> canvas0 (manual_feed)
--   chan_1: IMX662 1080p   -> main 1920x1080              -> canvas1 (manual_feed)
--   stream0/stream1: EFM output written back by face_mask
vsrc_0 = { vsrc_id = 0, mode = "3840x2160", hdr_mode = "linear", fps = 30, bits = 0 }
vsrc_1 = { vsrc_id = 1, mode = "1920x1080", hdr_mode = "linear", fps = 30, bits = 0 }

chan_0 = {
  id = 0, vsrc = vsrc_0, vsrc_ctx = 0, img_stats_src_chan = "chan_0",
  sensor_ctrl = 1, max_padding_width = 0, idsp_fps = 0, lens_warp = 0,
  max_main_input_width = 0, mctf_cmpr = 1, c2y_burst_tile = 1,
  extra_downscale = 0, high_perf_enable = 1,
  main   = { max_output = {1920, 0}, input = {0, 0, 3840, 2160}, output = {0, 0, 1920, 1080} },
  second = { max_output = {0, 0},    input = {0, 0, 3840, 2160}, output = {0, 0, 0, 0} },
  third  = { max_output = {0, 0},    input = {0, 0, 3840, 2160}, output = {0, 0, 0, 0} },
  fourth = { max_output = {0, 0},    input = {0, 0, 3840, 2160}, output = {0, 0, 0, 0} },
  fifth  = { max_output = {0, 0},    input = {0, 0, 0, 0},       output = {0, 0, 0, 0} },
  pyramid = {
    input_buf_id = 0, scale_type = 0, buf_addr = 0x0, buf_size = 0x0,
    manual_feed = 0, item_num = 0, layer_map = 0x3f,
    layers = { {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}},
               {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}} },
  },
}

chan_1 = {
  id = 1, vsrc = vsrc_1, vsrc_ctx = 0, img_stats_src_chan = "chan_1",
  sensor_ctrl = 1, max_padding_width = 0, idsp_fps = 0, lens_warp = 0,
  max_main_input_width = 0, mctf_cmpr = 1, c2y_burst_tile = 1,
  extra_downscale = 0, high_perf_enable = 1,
  main   = { max_output = {1920, 0}, input = {0, 0, 1920, 1080}, output = {0, 0, 1920, 1080} },
  second = { max_output = {0, 0},    input = {0, 0, 1920, 1080}, output = {0, 0, 0, 0} },
  third  = { max_output = {0, 0},    input = {0, 0, 1920, 1080}, output = {0, 0, 0, 0} },
  fourth = { max_output = {0, 0},    input = {0, 0, 1920, 1080}, output = {0, 0, 0, 0} },
  fifth  = { max_output = {0, 0},    input = {0, 0, 0, 0},       output = {0, 0, 0, 0} },
  pyramid = {
    input_buf_id = 0, scale_type = 0, buf_addr = 0x0, buf_size = 0x0,
    manual_feed = 0, item_num = 0, layer_map = 0x3f,
    layers = { {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}},
               {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}}, {crop_win={0,0,0,0}} },
  },
}

stream_0 = { id = 0, max_size = {1920, 1080}, max_M = 1, fast_seek_enable = 0,
             two_ref_enable = 0, max_svct_layers_minus_1 = 0, max_num_minus_1_ltrs = 0,
             codec_enable = 0, efm_enable = 1, efm_buf_num = 3,
             efm_size = {1920, 1080}, efm_skip_waiting = 1, possible_enc_src_map = 0 }
stream_1 = { id = 1, max_size = {1920, 1080}, max_M = 1, fast_seek_enable = 0,
             two_ref_enable = 0, max_svct_layers_minus_1 = 0, max_num_minus_1_ltrs = 0,
             codec_enable = 0, efm_enable = 1, efm_buf_num = 3,
             efm_size = {1920, 1080}, efm_skip_waiting = 1, possible_enc_src_map = 0 }

_resource_config_ = {
  version = 1,
  log_level = 1,
  channels = { chan_0, chan_1 },
  canvas = {
    { type = "encode", size = {1920, 1080}, source = {"chan_0.main"}, extra_dram_buf = 2,
      enc_dummy_latency = 4, manual_feed = 1, feed_frame_num = 5 },
    { type = "encode", size = {1920, 1080}, source = {"chan_1.main"}, extra_dram_buf = 2,
      enc_dummy_latency = 4, manual_feed = 1, feed_frame_num = 5 },
  },
  streams = { stream_0, stream_1 },
}

return _resource_config_
