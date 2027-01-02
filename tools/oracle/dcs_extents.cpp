// DCS framing only. Walk variable-length fields without reconstructing samples.
// Format reference: https://mjrnet.org/pinscape/dcsref/DCS_format_reference.html
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static void require(bool ok) {
    if (!ok) {
        std::fputs("Invalid DCS frame or truncated input\n", stderr);
        std::exit(1);
    }
}

static unsigned word(const uint8_t* p) { return unsigned(p[0]) * 256 + p[1]; }

static void scan(const uint8_t* u2, const uint8_t* data, unsigned size) {
    const auto table = [u2](unsigned i) { return u2 + 0x3000 + word(u2 + 0x3000 + 2*i); };
    unsigned bands = 0, count[16]{}, state[16]{};
    while (bands < 16 && (data[2+bands] & 127) != 127) {
        count[bands] = u2[0xb55+4*bands] >> ((data[2+bands] >> 6) & 1);
        ++bands;
    }
    const unsigned frames = word(data);
    require(frames && bands);
    unsigned bit = 18*8;
    const auto peek = [&](unsigned n) {
        require(n && n <= 9 && bit < size*8);
        // A final short code can require lookahead beyond its last bit.
        return (word(data + bit/8) >> (16 - n - bit%8)) & ((1u << n)-1);
    };
    for (unsigned frame = 0; frame < frames; ++frame) {
        for (unsigned i = 0; i < bands; ++i) {
            unsigned node = 0;
            for (;;) {
                require(node < 61);
                const unsigned entry = word(table(0) + 2*node);
                if (entry & 0x8000) {
                    state[i] += (entry & 255) - 15u;
                    require(state[i] < 16);
                    break;
                }
                require(entry > 1 && entry < 61);
                node += peek(1) ? entry : 1;
                ++bit;
            }
        }
        for (unsigned i = 0; i < bands; ++i) {
            if (!state[i]) continue;
            const unsigned group = i < 3 ? 7 : i < 6 ? 8 : 9;
            const unsigned type = data[2] & 128 ? table(group)[2*state[i]] : state[i];
            require(type && type <= 15);
            if (type > 6) {
                bit += type * count[i];
            } else {
                const unsigned width = u2[0xb95+4*type];
                for (unsigned used = 0; used < count[i];) {
                    const auto* entry = table(type) + 2*peek(width);
                    require(entry[0] && entry[0] <= width);
                    bit += entry[0];
                    used += 1 + (entry[1] >> 7);
                }
            }
        }
        require(bit <= size*8);
        std::printf("%u\n",bit);
    }
}

int main() {
#ifdef _WIN32
    require(_setmode(_fileno(stdin),_O_BINARY) != -1);
#endif
    uint8_t u2[0x4000], length[4];
    require(std::fread(u2,1,sizeof u2,stdin) == sizeof u2);
    for (unsigned i = 0; i < 10; ++i)
        require(word(u2+0x3000+2*i) <= 0xc00);
    std::vector<uint8_t> data;
    while (true) {
        const auto n = std::fread(length,1,4,stdin);
        if (n == 0 && std::feof(stdin)) break;
        require(n == 4);
        const unsigned size = word(length)*65536u + word(length+2);
        require(size >= 18 && size <= 0x100000);
        data.resize(size+1);
        require(std::fread(data.data(),1,size,stdin) == size);
        data[size] = 0;
        scan(u2,data.data(),size);
    }
    return std::ferror(stdout) ? 1 : 0;
}
