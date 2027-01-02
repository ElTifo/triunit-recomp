// Diagnostic only. Fresh reset and cabinet inputs, no state import.
#include "mk5_audio.hpp"
#include "mk5_audio_link.hpp"
#include "mk5_task_body.hpp"
#include <fstream>
#include <iostream>

static bool unseen[0x80000];
static unsigned remaining;
static bool after;

void ServiceVramWord(uint32_t address,uint16_t word){
    std::cout<<"VRAM_WORD "<<address<<' '<<word<<'\n';
}

void ServiceObserve(uint32_t pc,const ResetTrace& s){
    if(pc<0xff800000 || (pc&15))throw std::runtime_error("Bad service PC");
    bool& pending=unseen[(pc-0xff800000)/16];
    const bool first=pending;
    if(first){pending=false;--remaining;}
    if(first || after){
        std::cout<<"POINT "<<s.reference_cycles<<' '<<pc<<' '<<s.status;
        for(auto v:s.a)std::cout<<' '<<v;
        for(auto v:s.b)std::cout<<' '<<v;
        std::cout<<'\n';
    }
    after=first || (after && (s.status&0x02000000u));
}

static std::vector<uint8_t> chip(const std::filesystem::path& file){
    std::ifstream f(file,std::ios::binary);
    if(!f)throw std::runtime_error("Missing audio ROM");
    return {std::istreambuf_iterator<char>(f),{}};
}

int wmain(int argc,wchar_t** argv)try{
    if(argc!=5)return 2;
    const std::filesystem::path root=argv[1],rom=root/"mk1";
    std::ifstream spec{std::filesystem::path(argv[3])};
    uint64_t horizon;
    unsigned count;
    if(!(spec>>horizon>>count))return 2;
    for(unsigned i=0;i<count;++i){
        uint32_t pc;
        if(!(spec>>pc) || pc<0xff800000 || (pc&15) || unseen[(pc-0xff800000)/16])return 2;
        unseen[(pc-0xff800000)/16]=true;
        ++remaining;
    }
    std::vector<std::pair<uint64_t,uint32_t>> tape;
    uint64_t at;
    uint32_t value;
    while(spec>>at>>value)tape.emplace_back(at,value);
    if(!spec.eof() || tape.empty())return 2;
    auto program=LoadMk5Program(root);
    mk5audio::WilliamsAudio audio(chip(rom/"mks-u3.rom"),chip(rom/"mks-u12.rom"),chip(rom/"mks-u13.rom"));
    // Same audio and raster timebase as the reset oracle in mk5_boot_flow_cli.
    audio.UseReferenceScheduler();
    mk5audio::GameAudioScope scope(audio);
    Mk5BoardState f;
    f.cmos=LoadMk5CmosSnapshot(argv[2]);
    Mk5MemoryBuffers m;
    auto& s=f.check.cpu;
    BootDiState di;
    Mk5IrqController irq(program,s,m);
    Mk5TaskBodyRunner runner(program,f,m,irq,di);
    const uint32_t dsw=std::stoul(argv[4]);
    const BootDiInputs released{0xffffffffu,(dsw<<16)|0xffff};
    Mk5BootInputs boot;
    boot.ports=released;
    boot.pending=0x400;
    boot.raster_from_reset=true;
    boot.stop_at_main=true;
    auto result=runner.Boot(boot);
    TaskBodyInputs in;
    in.dsw=dsw;in.main_dsw=dsw;in.sound_status=0x80;in.quiet_di=released;in.active_di=released;
    if(result.stop!=TaskBodyStop::MainLoop || s.reference_cycles>=tape.front().first)
        throw std::runtime_error("Unexpected service boot boundary: stop "+std::to_string(int(result.stop))+" PC "+std::to_string(result.pc)+" cycle "+std::to_string(s.reference_cycles));
    auto graphics=LoadMk5GlyphBank(root);
    runner.AttachVideo(graphics,false);
    size_t pos=0;
    while(s.reference_cycles<horizon){
        while(pos<tape.size() && tape[pos].first<=s.reference_cycles){
            const auto v=tape[pos++].second;
            in.active_di->in01=v>0xffff?v:0xffff0000u|v;   // IN0 alone, or IN0 and IN1
        }
        const auto next=pos<tape.size()?tape[pos].first:horizon;
        in.instruction_budget=uint32_t(std::min<uint64_t>(10000,1+(next-s.reference_cycles-1)/64));
        result=runner.ContinueMain(in,64);
        if(result.stop!=TaskBodyStop::Budget && result.stop!=TaskBodyStop::DiLimit){
            std::cerr<<"frontier "<<std::hex<<result.pc<<std::dec<<" cycle "<<s.reference_cycles
                     <<" stop "<<int(result.stop)<<'\n';
            return 1;
        }
    }
    for(const auto& w:s.writes){
        const auto a=w.address_bit;
        if((a>=0x00400000 && a<0x00400030) || (a>=0x0187fff0 && a<0x01880010) ||
           (a==0x01d81070 && w.source_pc==0xffe26c00))
            std::cout<<"BUS "<<w.source_pc<<' '<<a<<' '<<w.value<<'\n';
    }
    std::cout<<"END "<<s.reference_cycles<<' '<<pos<<' '<<remaining<<' '<<after<<'\n';
    return pos==tape.size() && !remaining && !after?0:1;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
