#include "third_party/PVRTDecompress/PVRTDecompress.cpp"
extern "C" void decode_pvr(const void *src,unsigned two,unsigned x,unsigned y,unsigned char *out){
    pvr::PVRTDecompressPVRTC(src,two,x,y,out);
}
