// Proofloop • measure contrast using the rendered screenshot, not style tokens.
// One row per input rectangle. A missed foreground sample is inconclusive.
#include <png.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace std;
static double linear(int x){
    double v=x/255.0;
    return v<=0.04045?v/12.92:pow((v+.055)/1.055,2.4);
}
static double luminance(int rgb){
    return .2126*linear((rgb>>16)&255)+.7152*linear((rgb>>8)&255)+.0722*linear(rgb&255);
}
static int dist(int x,int y){
    int d=0;
    for(int n:{0,8,16})d+=abs(((x>>n)&255)-((y>>n)&255));
    return d;
}
int main(int argc,char** argv){
    png_image img{};img.version=PNG_IMAGE_VERSION;
    try{
        if(argc!=2||!png_image_begin_read_from_file(&img,argv[1]))throw runtime_error("unreadable-png");
        if(img.width>16000||img.height>16000||uint64_t(img.width)*img.height>64000000)throw runtime_error("image-size");
        img.format=PNG_FORMAT_RGB;
        vector<unsigned char> data(PNG_IMAGE_SIZE(img));
        if(!png_image_finish_read(&img,nullptr,data.data(),0,nullptr))throw runtime_error("invalid-pixels");
        int x0,y0,x1,y1,target;
        while(cin>>x0>>y0>>x1>>y1>>target){
            if(x0<0||y0<0||x0>=x1||y0>=y1||x1>int(img.width)||y1>int(img.height))throw runtime_error("invalid-rectangle");
            array<int,4096> bins={};
            int ink=0,best=1024,fg=0;
            for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
                size_t p=3*(size_t(y)*img.width+x);
                int r=data[p],g=data[p+1],b=data[p+2];
                int rgb=(r<<16)|(g<<8)|b;
                ++bins[((r>>4)<<8)|((g>>4)<<4)|(b>>4)];
                int d=dist(rgb,target&0xffffff);
                if(d<best){best=d;fg=rgb;}
                if(d<=6)++ink;
            }
            int peak=int(max_element(bins.begin(),bins.end())-bins.begin());
            int64_t R=0,G=0,B=0;
            for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
                size_t p=3*(size_t(y)*img.width+x);
                int r=data[p],g=data[p+1],b=data[p+2];
                if((((r>>4)<<8)|((g>>4)<<4)|(b>>4))==peak){R+=r;G+=g;B+=b;}
            }
            auto n=bins[peak];
            int bg=(int(R/n)<<16)|(int(G/n)<<8)|int(B/n);
            double a=luminance(fg),b=luminance(bg);
            cout<<ink<<' '<<fg<<' '<<bg<<' '<<(max(a,b)+.05)/(min(a,b)+.05)<<'\n';
        }
        if(!cin.eof())throw runtime_error("invalid-input");
        png_image_free(&img);
    }catch(const exception& e){png_image_free(&img);cerr<<e.what()<<'\n';return 2;}
}
