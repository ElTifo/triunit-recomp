// Headless Test Switch probe. Use the same reset, scheduler and input provider as the cabinet.
#include "../../native/mk2/mk2_task_batch.hpp"
#include "../../native/mk2/mk2_executor.hpp"
#include "../../native/mk2/mk2_valid_cmos_continuation.hpp"
#include "../../native/mk2/mk2_valid_cmos_startup.hpp"
#include "../../native/mk2/mk2_dcs.hpp"
#include "mk5_program.hpp"
#include <fstream>
#include <iostream>
#include <set>

namespace mk2 {
static std::set<uint32_t> wanted;
static bool follow;
void ServiceObserve(const ResetTrace& s){
    const bool first=wanted.erase(s.next_pc)!=0;
    if(first || follow){
        std::cout<<"POINT "<<s.cycles<<' '<<s.next_pc<<' '<<s.status;
        for(auto v:s.a)std::cout<<' '<<v;
        for(auto v:s.b)std::cout<<' '<<v;
        std::cout<<'\n';
    }
    follow=first || (follow && (s.status&0x02000000u));
}
}

int wmain(int argc,wchar_t** argv)try{
    if(argc!=5 || std::stoul(argv[4])!=mk2::kTestSwitchDsw)return 2;
    std::ifstream spec{std::filesystem::path(argv[3])};
    uint64_t horizon,at;
    uint32_t count,value;
    if(!(spec>>horizon>>count) || !count)return 2;
    for(unsigned i=0;i<count;++i)
        if(!(spec>>value) || !mk2::wanted.insert(value).second)return 2;
    std::vector<std::pair<uint64_t,uint32_t>> tape;
    while(spec>>at>>value)tape.emplace_back(at,value|0xffff0000u);
    if(!spec.eof() || tape.empty())return 2;
    std::ifstream seed(std::filesystem::path(argv[2]),std::ios::binary);
    const std::vector<uint8_t> image{std::istreambuf_iterator<char>(seed),{}};
    if(Sha256(image)!=mk2::kTestSwitchFactorySha256)return 2;
    const auto dir=std::filesystem::path(argv[1])/"mk2";
    const auto program=mk2::LoadProgram(dir);
    const auto rom=mk2::LoadDcsDataRoms(dir);
    const auto boot=mk2::DecodeDcsBoot({rom.begin(),rom.begin()+0x1000});
    auto machine=std::make_unique<mk2::DcsBootMachine>(boot,rom);
    machine->dsp.SetTraceObservation(false);
    mk2::GeneratedBoot generated(program,*machine,&image,mk2::kTestSwitchDsw);
    auto startup=mk2::DeliverAs<mk2::ValidCmosContinuation>(generated);
    if(startup.ready.cycles*16>=tape.front().first)return 2;
    size_t pos=0;
    const auto end=mk2::RunTestSwitch(program,std::move(startup),*machine,[&](uint64_t tick){
        while(pos<tape.size() && tape[pos].first<=tick)++pos;
        return pos?tape[pos-1].second:0xffffffffu;
    },[&]{return machine->LastMainCycles()<horizon;});
    std::cout<<"END "<<end.cycles<<' '<<pos<<' '<<mk2::wanted.size()<<' '<<mk2::follow<<'\n';
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
