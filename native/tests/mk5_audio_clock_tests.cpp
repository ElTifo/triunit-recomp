// MK1's sound clock (issue 51): the YM2151 takes a timer-control write 8 of its clocks later, and the board heard through the
// game's scheduler is the board run on its own, sample by sample. Argument: roms/mk1.
#include "../src/mk5_audio.cpp"
#include <cstdio>
#include <fstream>
#include <iterator>
namespace {
void need(bool value,const std::string& why){if(!value)throw std::runtime_error(why);}
void selection_cue(){
 using Board=mk5audio::WilliamsAudio::Impl;
 // A sustained synthetic OKI voice makes both ends of the envelope observable.
 std::vector<uint8_t> chip(0x40000,0);
 chip[1]=1;chip[4]=0x30;
 Board board(std::vector<uint8_t>(0x40000),std::move(chip),std::vector<uint8_t>(0x40000));
 board.start_request=0;board.capture_start(0x80);board.capture_start(0x10);
 const auto& samples=board.start_voice;
 need(samples.size()==Board::cue_rate*14/10 && samples.front()==0 && samples.back()==0,"cue length and silent endpoints");
 need(samples[Board::attack]>0 && samples[1]<samples[Board::attack] && samples[samples.size()-2]<samples.back()+1,"cue attack and release");
 board.play_cue();
 for(size_t i=0;i<Board::attack*2;++i)need(board.cue_sample()==samples[i],"cue keeps the chip sample rate");
 board.play_cue();
 need(board.cue_sample()==samples[Board::attack*2],"two unlocks do not restart the attack");
 board.release_cue();
 for(size_t i=0;i<Board::confirm_fade;++i){
  const auto value=board.cue_sample();
  need(i+1==Board::confirm_fade?value==0:value>0,"confirmation releases the cue without a cut");
 }
 need(board.cue_sample()==0 && board.oki.Status()==0xf0,"the board's voices stay untouched");
}
std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
void late_mode_write(){
 mk5audio::WilliamsAudio::Impl board(std::vector<uint8_t>(0x40000),std::vector<uint8_t>(0x40000),std::vector<uint8_t>(0x40000));   // no program: the chip alone
 board.chips(1000);
 for(const auto& [reg,value]:{std::pair<int,int>{0x10,0xf0},{0x11,0},{0x14,0x05}}){board.ym.write_address(uint8_t(reg));board.ym.write_data(uint8_t(value));}   // timer A: 64 periods of 64 clocks, its interrupt on
 const auto start=mk5audio::YmTime{1000,0}.AfterClocks(8),end=start.AfterClocks(64*64);
 board.chips(start.cycle);need(board.timers[0].cycle==UINT64_MAX,"the timer starts before the 8 clocks");
 board.chips(start.cycle+1);need(board.timers[0].cycle==end.cycle && board.timers[0].fraction==end.fraction,"the timer does not start 8 clocks after the write");
 board.chips(end.cycle);need(!board.firq,"the timer's interrupt is early");
 board.chips(end.cycle+1);need(board.firq,"the timer's interrupt is late");
}
void reference_clock(const std::filesystem::path& roms){
 mk5audio::WilliamsAudio audio(read(roms/"mks-u3.rom"),read(roms/"mks-u12.rom"),read(roms/"mks-u13.rom"));
 audio.UseReferenceScheduler();
 need(audio.MainSliceCycles(0)==395,"first scanline budget");
 need(audio.MainSliceCycles(394)==1,"last whole cycle before the scanline");
 need(audio.MainSliceCycles(395)==395,"fractional deadline stalled graphics");
 bool refused=false;
 try{audio.UseReferenceScheduler();}catch(const std::logic_error&){refused=true;}
 need(refused,"changed the clock of a running sound board");
}
std::vector<int16_t> play(const std::filesystem::path& roms,bool game){
 mk5audio::WilliamsAudio audio(read(roms/"mks-u3.rom"),read(roms/"mks-u12.rom"),read(roms/"mks-u13.rom"));
 constexpr uint64_t second=100000000;
 const auto to=[&](uint64_t t){game?audio.AdvanceMainTo(t):audio.AdvanceTo(t);};
 const auto write=[&](uint64_t t,uint16_t v){to(t);game?audio.TmsInstructionWrite(t,v):audio.TmsWrite(t,v);};
 write(0,0);write(second/100,0x100);write(second,0x101);to(5*second);   // reset, then a music
 need(audio.Frontier().empty(),"sound frontier "+audio.Frontier());return audio.Pcm();
}
}
int main(int argc,char** argv){try{
 need(argc==2,"argument: roms/mk1");late_mode_write();selection_cue();reference_clock(argv[1]);
 const auto alone=play(argv[1],false),game=play(argv[1],true);
 const size_t n=std::min(alone.size(),game.size());need(n>=239000,"short sound");
 size_t first=0;while(first<n && alone[first]==game[first])++first;
 need(first==n,"the game's sound leaves the board's at sample "+std::to_string(first));
 int peak=0;for(size_t k=n/2;k<n;++k)peak=std::max(peak,std::abs(int(alone[k])));
 need(peak>1000,"no music: peak "+std::to_string(peak));
 std::printf("MK1 sound clock: PASS, %zu samples equal, peak %d\n",n,peak);return 0;
}catch(const std::exception& e){std::fprintf(stderr,"MK1 sound clock: %s\n",e.what());return 1;}}
