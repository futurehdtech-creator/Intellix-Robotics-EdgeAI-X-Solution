#include "gst_reader.hpp"
#include <fstream>
#include <thread>
int main(int argc,char **argv) {
  try {
    ext::need(argc==8,"URI RAW META COUNT WIDTH HEIGHT CONSUMER_MS");
    std::string uri=argv[1];std::atomic<bool> stop{false};
    bool live=uri.rfind("rtsp://",0)==0;
    ext::Reader reader(uri,std::stoi(argv[5]),std::stoi(argv[6]),live,&stop);
    std::ofstream raw(argv[2],std::ios::binary),meta(argv[3]);
    ext::Frame frame;
    for(int i=0;i<std::stoi(argv[4]) && reader.next(frame);++i) {
      raw.write(reinterpret_cast<const char *>(frame.nv12.data()),frame.nv12.size());
      meta<<frame.seq<<' '<<frame.pts_ns<<'\n';
      if (i%20==0) {meta.flush();raw.flush();}
      if(std::stoi(argv[7]))std::this_thread::sleep_for(std::chrono::milliseconds(std::stoi(argv[7])));
    }
    return 0;
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 2;}
}
