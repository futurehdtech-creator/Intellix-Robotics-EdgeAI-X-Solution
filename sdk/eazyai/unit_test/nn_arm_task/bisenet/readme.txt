### Setup DSP
board # quick_ipc.sh --vsrc_mode 1280x720 --hdmi 720p --fb_res 320x180 --stream_A 720p --enc_dummy_latency 6 --reallocate_mem overlay,0x04009000

### Vout
board # test_eazyai -m 0 -d 1 --model_path bisenet_cavalry.bin -n bisenet --lua_file bisenet.lua -c 2 --roi 0,0,512,1280

### Stream
board # test_eazyai -m 0 -d 1 --model_path bisenet_cavalry.bin -n bisenet --lua_file bisenet.lua -c 2 --roi 0,0,512,1280 -s 0

### File mode
board # rmmod cavalry && modprobe cavalry && cavalry_load -f /lib/firmware/cavalry.bin
board # test_eazyai -m 1 -d 1 --model_path bisenet_cavalry.bin -n bisenet --lua_file bisenet.lua --isrc "i:Placeholder=dra_img|t:jpeg|r:0,0,512,1280" --output_dir ./out