-- CV75 resource template adapted from Cooper DSPv6 cv75_vin0_1080p_linear.lua.
-- Sensor/bridge drivers MUST already expose vsrc_id 0 (and 1 for dual).
-- This is not a sensor initialization script; choose a sensor-supported mode.
local camera_count = 1
local use_efm = false
local channels, canvases, streams = {}, {}, {}
for i = 0, camera_count - 1 do
  local channel = {
    id = i,
    vsrc = {vsrc_id = i, mode = "1080p", hdr_mode = "linear", fps = 30, bits = 0},
    vsrc_ctx = 0, img_stats_src_chan = "chan_" .. i,
    sensor_ctrl = 1, idsp_fps = 0, lens_warp = 0,
    max_main_input_width = 0, mctf_cmpr = 1,
    c2y_burst_tile = 1, high_perf_enable = 1,
    main = {max_output = {1920, 1080}, input = {0, 0, 0, 0}, output = {0, 0, 1920, 1080}},
  }
  _G["chan_" .. i] = channel
  channels[#channels + 1] = channel
  local canvas = {type = "encode", size = {1920, 1080}, source = {"chan_" .. i .. ".main"}, extra_dram_buf = 2, enc_dummy_latency = 4}
  if use_efm then canvas.manual_feed = 1; canvas.feed_frame_num = 5 end
  canvases[#canvases + 1] = canvas
  local stream = {id = i, max_size = {1920, 1080}, max_M = 1, codec_enable = 0,
    fast_seek_enable = 0, two_ref_enable = 0, max_svct_layers_minus_1 = 0, max_num_minus_1_ltrs = 0}
  if use_efm then
    stream.efm_enable = 1; stream.efm_buf_num = 3
    stream.efm_size = {1920, 1080}; stream.efm_skip_waiting = 1
    stream.possible_enc_src_map = 0
  end
  streams[#streams + 1] = stream
end
_resource_config_ = {version = 1, log_level = 1, channels = channels, canvas = canvases, streams = streams}
return _resource_config_
