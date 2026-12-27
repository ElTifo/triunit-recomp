// The A-14733 board's filters and mixer against the analog formulas of its parts: gain, corner and sign of each path, no thump, no folding.
#include "../audio/a14733_filter.hpp"
#include <complex>
#include <cstdio>
#include <stdexcept>
#include <string>
namespace {
constexpr double kPi=3.14159265358979323846;
void need(bool value,const std::string& why){if(!value)throw std::runtime_error(why);}
enum Path{Fm,Dac,Oki};
using Complex=std::complex<double>;
Complex measure(Path path,double tone,double heard){   // a full-scale tone into one path: what comes out at `heard` Hz
 mk5audio::A14733 board;Complex sum=0;constexpr int skip=48000,count=48000;
 for(int out=0;out<skip+count;++out){
  for(int k=0;k<4;++k){const double x=std::sin(2*kPi*tone*(out*4.0+k)/mk5audio::A14733::kRate);board.Push(path==Fm?x:0,path==Dac?x:0,path==Oki?x:0);}
  if(out>=skip)sum+=board.Sample()*std::polar(1.0,-2*kPi*heard*out/48000);
 }
 return sum*2.0/double(count);
}
Complex low(double f,double corner,double q){return 1.0/Complex(1-f*f/corner/corner,f/corner/q);}
Complex expected(Path path,double f){   // the capacitor is flat at these tones
 if(path==Fm)return .156*low(f,19369,.9088);
 if(path==Dac)return .135*low(f,14288,.6971);
 return -.150*low(f,3442,3.541)*low(f,1791,.7795);
}
double db(double x){return 20*std::log10(std::max(x,1e-12));}
}
int main(){try{
 const char* names[]={"FM","DAC","ADPCM"};
 for(const Path path:{Fm,Dac,Oki})for(const double f:{200.0,1000.0,1791.0,3442.0,7000.0,12000.0}){
  const double got=db(std::abs(measure(path,f,f))),want=db(std::abs(expected(path,f)));
  need(std::abs(got-want)<.5,std::string(names[path])+" at "+std::to_string(int(f))+" Hz: "+std::to_string(got)+" dB, the parts give "+std::to_string(want));
 }
 // The ADPCM's two stages do not invert: against the DAC, a slow tone comes out upside down.
 need((measure(Oki,50,50)/measure(Dac,50,50)).real()<-1,"the ADPCM's sign");
 // 40 kHz is above what 48 kHz carries: it would land on 8 kHz.
 need(db(std::abs(measure(Dac,40000,8000)))<-80,"40 kHz folds back");
 mk5audio::A14733 still;double loudest=0;
 for(int n=0;n<192000;++n){still.Push(0,-32768,0);if(n%4==3)loudest=std::max(loudest,std::abs(still.Sample()));}
 need(loudest<.5,"a DAC at rest thumps at power-on: "+std::to_string(loudest));
 std::puts("A-14733 filters: PASS");return 0;
}catch(const std::exception& e){std::fprintf(stderr,"A-14733 filters: %s\n",e.what());return 1;}}
