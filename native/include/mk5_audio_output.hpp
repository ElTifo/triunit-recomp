#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
namespace mk5audio {
using AudioConsumer=std::function<void(const int16_t*,size_t)>;
void SetGameAudioConsumer(AudioConsumer);
// The live sink's queued PCM in percent of its startup reserve (-1: none playing).
inline std::atomic<int> output_reserve_percent{-1};
// The same for the run-ahead guard, against at most 60 ms: a reserve made whole again after a close call does not make the
// queue that was enough before it look half empty.
inline std::atomic<int> output_guard_percent{-1};
inline void NoteReserve(bool playing,uint64_t queued,uint64_t target){   // samples at 48 kHz
 output_reserve_percent=playing?int(queued*100/target):0;output_guard_percent=playing?int(queued*100/std::min<uint64_t>(target,60*48)):0;
}
// QPC ticks the game's thread spent in WaveOutSink::Push (a full queue or the device waits there); the window takes them.
inline std::atomic<int64_t> push_ticks{0};
// The live sink's sound held where it is (true) and let go on from there: the pause (mk5_window). Empty: none.
inline std::function<void(bool)> hold_output;
enum class WaveOutPacket : unsigned { Ms10=10, Ms20=20 };
class WaveOutSink {
 struct Impl;std::unique_ptr<Impl> impl;
public:
 explicit WaveOutSink(unsigned channels=1,WaveOutPacket packet=WaveOutPacket::Ms20);~WaveOutSink();
 WaveOutSink(const WaveOutSink&)=delete;WaveOutSink& operator=(const WaveOutSink&)=delete;
 void Push(const int16_t*,size_t);void Drain();
 uint64_t Submitted()const;uint64_t Completed()const;
 uint64_t Underruns()const;
 unsigned QueueCapacityMs()const;unsigned StartupReserveMs()const;
 uint64_t MaxProducerGapMs()const;
};
}
