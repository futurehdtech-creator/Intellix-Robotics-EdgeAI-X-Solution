### Setup DSP
board # quick_ipc.sh --hdmi 720p --stream_A 1080p --enc_dummy_latency 5 --reallocate_mem overlay,0x01600000

### Vout
board # test_eazyai -m 0 --model_path onnx_fairmot_cavalry.bin -n fairmot --lua_file fairmot.lua -c 1 -r

### Stream
board # test_eazyai -m 0 --model_path onnx_fairmot_cavalry.bin -n fairmot --lua_file fairmot.lua -c 1 -r -s 0

### File mode
board # rmmod cavalry && modprobe cavalry && cavalry_load -f /lib/firmware/cavalry.bin
board # test_eazyai -m 1 --model_path onnx_fairmot_cavalry.bin -n fairmot --lua_file fairmot.lua --isrc "i:image=dra_img|t:jpeg|c:rgb" --output_dir ./out