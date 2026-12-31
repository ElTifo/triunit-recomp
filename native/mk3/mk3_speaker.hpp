#pragma once
#include <mk3_adsp.hpp>   // --revision puts the selected executor's headers on the include path
#include <stdexcept>

namespace mk3 {
// A transfer updates the speaker through its timestamp BEFORE the new samples enter the FIFO.
struct DacTimeline {
    uint64_t through_ns = 0;
    std::vector<int16_t> pending;
    std::vector<std::pair<size_t,uint64_t>> stops;

    template<class A> friend void Fields(A& a, DacTimeline& t) { a(t.through_ns, t.pending, t.stops); }

    void Observe(const Dcs8k& d, const AdspAccess& a) {
        if (a.kind == 'w' && ((a.address == 0x3fff && !(a.value & 0x800)) || (a.address == 0x3fef && !(a.value & 2))))
            stops.emplace_back(d.dac_blocks.size(), d.local_ns);
    }

    template<class Stream> void Render(const Dcs8k& d, size_t& block, size_t& tail, Stream& audio) {
        const auto ticks = [](uint64_t ns) { return ns ? ns / 32000 + 1 : 0; };
        const auto update = [&](uint64_t ns) {
            if (ns < through_ns) throw std::runtime_error("DCS speaker clock reversed");
            uint64_t left = ticks(ns) - ticks(through_ns);
            through_ns = ns;
            size_t head = 0;
            while (left) {
                float samples[512]{};
                const size_t count = std::min<uint64_t>(512, left);
                for (size_t n = 0; n < count && head < pending.size(); ++n)
                    samples[n] = float(pending[head++]) * (1.f / 32767.f);
                audio.Feed(audio.SourceSamples(), samples, count);
                left -= count;
            }
            pending.erase(pending.begin(), pending.begin() + head);
        };
        auto stop = stops.begin();
        for (; block <= d.dac_blocks.size(); ++block) {
            while (stop != stops.end() && stop->first == block) {
                update(stop->second);
                pending.clear();
                ++stop;
            }
            if (block == d.dac_blocks.size()) break;
            const auto& b = d.dac_blocks[block];
            update(b.ns);
            if (b.first != tail || b.sample_ns != 32000 || pending.size() + b.count >= 32768 ||
                tail > d.pcm.size() || b.count > d.pcm.size() - tail)
                throw std::runtime_error("DCS DAC position, period or queue capacity differs");
            pending.insert(pending.end(), d.pcm.begin() + tail, d.pcm.begin() + tail + b.count);
            tail += b.count;
        }
        if (stop != stops.end() || block != d.dac_blocks.size() || tail != d.pcm.size())
            throw std::runtime_error("Incomplete DCS speaker trace");
        stops.clear();
        update(d.local_ns);
    }
};
}
