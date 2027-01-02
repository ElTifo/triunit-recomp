// Replay the Original's time-stamped sound port writes on the native Williams board.
#include "mk5_audio.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>

int main(int argc, char** argv) try {
    if (argc!=5) throw std::invalid_argument("Expected ROM directory, commands, TMS horizon and output");
    const auto read = [&](const char* file) {
        std::ifstream f(std::filesystem::path(argv[1])/file,std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});
    };
    mk5audio::WilliamsAudio board(read("mks-u3.rom"),read("mks-u12.rom"),read("mks-u13.rom"));
    board.UseReferenceScheduler();
    const uint64_t end=std::stoull(argv[3]);
    if (!end || end>62500000) throw std::invalid_argument("Invalid TMS horizon");
    std::ifstream input(argv[2]);
    uint64_t cycle,previous=0;
    unsigned value;
    size_t count=0;
    while (input>>cycle) {
        if (!(input>>value) || value>65535 || (count && cycle<=previous) || cycle>=end)
            throw std::invalid_argument("Invalid sound command");
        board.TmsInstructionWrite(cycle*16,uint16_t(value));
        previous=cycle;
        ++count;
    }
    if (!input.eof() || !count) throw std::invalid_argument("Incomplete command tape");
    board.AdvanceMainTo(end*16);
    if (!board.Frontier().empty()) throw std::runtime_error("U3 frontier "+board.Frontier());
    if (board.Commands().size()!=count) throw std::runtime_error("Sound command lost");
    std::ofstream out(argv[4],std::ios::binary);
    auto put=[&](uint64_t v,int bytes){for(int k=0;k<bytes;++k)out.put(char(v>>(8*k)));};
    for (const auto& e:board.Events()) if (e.address>=0x2000 && e.address<0x4000) {
        put(e.cycle,8);put(e.pc,2);put(e.address,2);put(e.value,1);put(e.bank,1);put(e.write,1);
    }
    out.close();
    if (!out) throw std::runtime_error("U3 trace write failed");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
