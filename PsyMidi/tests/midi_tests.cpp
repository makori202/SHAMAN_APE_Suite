#include "../Source/MidiGen.h"
#include <cstdio>
#include <set>
using namespace pm;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static bool same(const Pattern& a, const Pattern& b) {
    if (a.notes.size() != b.notes.size()) return false;
    for (size_t i = 0; i < a.notes.size(); ++i) { auto &x = a.notes[i], &y = b.notes[i]; if (x.tick != y.tick || x.len != y.len || x.pitch != y.pitch || x.vel != y.vel) return false; }
    return true;
}
int main() {
    printf("T1 determinism / seeds\n");
    { GenParams g; auto a = generate(g), b = generate(g); CHECK(same(a, b), "same seed differs"); g.seed = 2; auto c = generate(g); CHECK(!same(a, c), "different seed identical"); }

    printf("T2 everything generates, in range, inside the loop\n");
    int combos = 0;
    for (int st = 0; st < kNumStyles; ++st) for (int ro = 0; ro < kNumRoles; ++ro) for (int gr = 0; gr < 4; ++gr) for (int bars : { 1, 2, 4, 8 }) for (int sc = 0; sc < (int) scales().size(); sc += 3) {
        GenParams g; g.style = st; g.role = ro; g.grid = gr; g.bars = bars; g.scale = sc; g.root = (st * 5 + ro) % 12; g.seed = (uint32_t) (combos + 1);
        auto p = generate(g); ++combos;
        CHECK(!p.notes.empty(), "empty st%d role%d grid%d bars%d", st, ro, gr, bars);
        for (auto& n : p.notes) {
            CHECK(n.tick >= 0 && n.len > 0 && n.tick + n.len <= p.lengthTicks(), "bounds st%d ro%d: %d+%d", st, ro, n.tick, n.len);
            CHECK(n.pitch >= 0 && n.pitch <= 127 && n.vel >= 1 && n.vel <= 127, "range");
        }
    }
    printf("   %d combinations\n", combos);

    printf("T3 notes belong to the scale (pitched roles)\n");
    for (int sc = 0; sc < (int) scales().size(); ++sc) for (int ro = 0; ro < kNumRoles; ++ro) { if (ro == Drums) continue;
        GenParams g; g.scale = sc; g.role = ro; g.root = 3; g.bars = 4; g.seed = 7 + (uint32_t) sc;
        auto p = generate(g); std::set<int> ok; for (int i : scales()[(size_t) sc].iv) ok.insert((i + g.root) % 12);
        for (auto& n : p.notes) CHECK(ok.count(n.pitch % 12), "scale %s role %d pitch %d", scales()[(size_t) sc].name, ro, n.pitch);
    }

    printf("T4 psy bass leaves the kick step free\n");
    for (int st : { FullOn, Goa, Dark, PsyTech }) for (uint32_t sd = 1; sd < 20; ++sd) {
        GenParams g; g.style = st; g.role = Bass; g.bars = 4; g.seed = sd; g.humanize = 0.5f; g.swing = 0.3f;
        for (auto& n : generate(g).notes) CHECK(n.tick % kPPQ != 0, "style %d note on the kick at %d", st, n.tick);
    }

    printf("T5 rolling bass really rolls (density 1, full-on)\n");
    { GenParams g; g.style = FullOn; g.role = Bass; g.density = 1.0f; g.variation = 0.0f; g.bars = 2; g.humanize = 0; g.length = 1;
      auto p = generate(g); CHECK((int) p.notes.size() == 8 * 3, "expected 24 notes, got %zu", p.notes.size());
      int soft = 0; for (auto& n : p.notes) if (n.tick % kPPQ == 120) { ++soft; CHECK(n.vel < 100, "first note after the kick should be softer"); } CHECK(soft == 8, "soft %d", soft); }

    printf("T6 off-beat styles put bass on the 8th off-beat\n");
    for (int st : { ProgPsy, Uplifting }) { GenParams g; g.style = st; g.role = Bass; g.density = 1; g.humanize = 0; g.bars = 2;
        int off = 0; for (auto& n : generate(g).notes) if (n.tick % kPPQ == 240) ++off; CHECK(off >= 7, "style %d off-beats %d", st, off); }

    printf("T7 monophonic roles never overlap\n");
    for (int ro : { Bass, Acid, Lead, Pluck, Arp, Guitar, Violin, Flute, Sitar, FxZap }) for (uint32_t sd = 1; sd < 8; ++sd) {
        GenParams g; g.role = ro; g.seed = sd; g.bars = 4; g.style = (int) sd % kNumStyles; g.swing = 0.4f;
        auto p = generate(g); for (size_t i = 0; i + 1 < p.notes.size(); ++i) {
            const bool slide = p.notes[i].slide;
            CHECK(p.notes[i].tick + p.notes[i].len <= p.notes[i + 1].tick + (slide ? 12 : 0), "overlap role %d at %d", ro, p.notes[i].tick); }
    }

    printf("T8 density and swing\n");
    { GenParams g; g.role = Acid; g.bars = 8; size_t lo = 0, hi = 0; for (uint32_t s = 1; s <= 10; ++s) { g.seed = s; g.density = 0.1f; lo += generate(g).notes.size(); g.density = 1.0f; hi += generate(g).notes.size(); }
      CHECK(hi > lo, "density has no effect %zu %zu", lo, hi);
      GenParams a; a.role = Acid; a.humanize = 0; a.swing = 0; GenParams b = a; b.swing = 1.0f; auto pa = generate(a), pb = generate(b);
      bool moved = false; for (size_t i = 0; i < std::min(pa.notes.size(), pb.notes.size()); ++i) if (pa.notes[i].tick != pb.notes[i].tick) moved = true; CHECK(moved, "swing does nothing"); }

    printf("T9 drums: four on the floor on GM kick\n");
    for (int st = 0; st < kNumStyles; ++st) { GenParams g; g.role = Drums; g.style = st; g.bars = 2; auto p = generate(g); int k = 0; for (auto& n : p.notes) if (n.pitch == 36) ++k; CHECK(k == 8, "style %d kicks %d", st, k); }

    printf("T10 standard MIDI file\n");
    { GenParams g; g.role = Chords; g.bars = 4; auto p = generate(g); auto f = toMidiFile(p, 145.0);
      CHECK(f.size() > 30 && f[0] == 'M' && f[1] == 'T' && f[2] == 'h' && f[3] == 'd', "header");
      CHECK(f[12] == (kPPQ >> 8) && f[13] == (kPPQ & 255), "ppq");
      uint32_t len = ((uint32_t) f[18] << 24) | ((uint32_t) f[19] << 16) | ((uint32_t) f[20] << 8) | f[21]; CHECK(len + 22 == f.size(), "track length %u vs %zu", len, f.size());
      CHECK(f[f.size() - 3] == 0xFF && f[f.size() - 2] == 0x2F && f[f.size() - 1] == 0, "end of track");
      // walk events
      size_t i = 22; int on = 0, off = 0; int tick = 0;
      while (i < f.size()) { uint32_t d = 0; while (f[i] & 0x80) d = (d << 7) | (f[i++] & 0x7f); d = (d << 7) | f[i++]; tick += (int) d;
        uint8_t s = f[i]; if (s == 0xFF) { uint8_t ty = f[i + 1]; size_t l = f[i + 2]; i += 3 + l; if (ty == 0x2F) break; } else if ((s & 0xF0) == 0x90) { ++on; i += 3; } else if ((s & 0xF0) == 0x80) { ++off; i += 3; } else { CHECK(false, "unknown status %x", s); break; } }
      CHECK(on == (int) p.notes.size() && off == on, "note counts %d %d %zu", on, off, p.notes.size());
      CHECK(tick == p.lengthTicks(), "file length %d vs %d", tick, p.lengthTicks());
      auto fd = toMidiFile(generate([] { GenParams g; g.role = Drums; return g; }()), 145.0, true); bool ch10 = false; for (size_t k = 22; k + 1 < fd.size(); ++k) if (fd[k] == 0x99) ch10 = true; CHECK(ch10, "drum channel 10"); }

    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails ? 1 : 0;
}
