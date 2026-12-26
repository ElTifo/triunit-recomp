// The three games' emissives (mk5_look23.hpp): a frame's arena by its key palette, its rules by palette and index (a pen outside the
// indices stays plain); no key, no arena; the projectiles, whatever the arena.
#include "mk5_look23.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
unsigned checks = 0, negatives = 0;
void need(bool c, const std::string& m) { if (!c) throw std::runtime_error(m); }
void check(bool c, const std::string& m) { need(c, m); ++checks; }
void negative(bool c, const std::string& m) { need(c, m); ++negatives; }
}  // namespace

int main() {
    using namespace mk5look23;
    try {
        // A frame: slot 0 the clear, slot 2 the Bridge's sky (its key and a palette of its rules).
        const uint32_t sky = kEmitKeys3[2].palette;
        const auto read = [](uint32_t clear, uint32_t slot2) { return Read(kEmitKeys3, kEmitRules3, [=](unsigned s) { return s == 0 ? clear : s == 2 ? slot2 : 0u; }); };
        const auto none = read(kClear3, 0), g = read(kClear3, sky);
        negative(!none && none.Of(0x0214) == kPlain, "no key, no arena");
        check(g.look == Look::sunset && g.Of(0x0214) == kEmit, "the Bridge's sky glows");
        negative(g.Of(0x0201) == kPlain && g.Of(0x003f) == kPlain && g.Of(0x8214) == kPlain, "its other pens stay");
        negative(!read(kClear2, kEmitKeys2[0].palette), "an MK2 key opens no MK3 arena");
        // Projectiles (Emissive's anywhere): lit with or without an arena key, by their slot's palette and indices alone;
        // a keyed scenery rule still holds beside them.
        {
            static constexpr Key keys[] = {{0x100, Look::pit1}};
            static constexpr Rule scene[] = {{Look::pit1, 0x200, kEmit, Bits({4})}};
            static constexpr Rule any[] = {{Look::any, 0x300, kEmit, 0}, {Look::any, 0x400, kEmit, Bits({2})}};
            const auto keyless = Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 3 ? 0x300 : s == 5 ? 0x400 : s == 6 ? 0x200 : 0; });
            check(keyless && keyless.Of(0x0311) == kEmit && keyless.Of(0x0502) == kEmit, "a projectile glows in an arena with no key");
            negative(keyless.Of(0x0503) == kPlain && keyless.Of(0x0604) == kPlain && keyless.Of(0x8311) == kPlain && keyless.Of(0x0711) == kPlain,
                     "outside its indices, a scenery rule with no key, a blank pen or another slot stay plain");
            const auto keyed = Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 1 ? 0x100 : s == 3 ? 0x300 : s == 6 ? 0x200 : 0; });
            check(keyed.Of(0x0604) == kEmit && keyed.Of(0x0311) == kEmit && keyed.Of(0x0605) == kPlain, "scenery and projectile lit together");
            negative(!Emissive(keys, scene, any, [](unsigned) -> uint32_t { return 0x999; }), "no projectile and no key: nothing lit");
            negative(!Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 3 ? 0x300 : 0; }, [](unsigned, uint32_t) { return false; }),
                     "a slot whose colours are not its palette's (a stale pointer) stays plain");
            // Outside HDR ARCADE the window clears emissive_wanted: no rules, so no mask is built (SDR frames unchanged).
            emissive_wanted = false;
            negative(!Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 1 ? 0x100 : s == 3 ? 0x300 : s == 6 ? 0x200 : 0; }),
                     "no emissive rules outside HDR ARCADE");
            emissive_wanted = true;
        }
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << " (after " << checks << " checks)\n";
        return 1;
    }
    std::cout << "mk5_look23_tests: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
}
