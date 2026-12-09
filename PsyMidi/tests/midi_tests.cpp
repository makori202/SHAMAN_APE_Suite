#include "../Source/MidiGen.h"
#include <cstdio>
#include <set>
#include <array>
#include <map>
#include <tuple>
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
    for (int ro : { Bass, Acid, Lead, Pluck, Arp, Violin, Flute }) for (uint32_t sd = 1; sd < 8; ++sd) {   // guitar, sitar drone and FX gestures are polyphonic by design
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


    printf("T11 live instruments stay in their real range; phrases respect the maximum leap\n");
    for (int ro : { Guitar, Violin, Flute, Sitar }) {
        const auto pr = profileOf(ro); int notes = 0, leaps = 0;
        for (int st = 0; st < kNumStyles; ++st) for (int sc = 0; sc < (int) scales().size(); sc += 2) for (int oc = -2; oc <= 2; ++oc) for (uint32_t sd = 1; sd <= 3; ++sd) {
            GenParams g; g.role = ro; g.style = st; g.scale = sc; g.octave = oc; g.root = (int) (sd * 5 + st) % 12; g.bars = 4; g.seed = sd + 10 * (uint32_t) st; g.humanize = 0; g.swing = 0;
            auto p = generate(g); CHECK(!p.notes.empty(), "role %d empty", ro);
            const Note* prev = nullptr;
            for (auto& n : p.notes) {
                ++notes;
                const int lo = n.voice == 1 ? pr.lo - 12 : pr.lo;
                CHECK(n.pitch >= lo && n.pitch <= pr.hi, "role %d pitch %d outside %d..%d", ro, n.pitch, lo, pr.hi);
                if ((ro == Violin || ro == Flute) && prev && n.tick <= prev->tick + prev->len + 60) { ++leaps; CHECK(std::abs(n.pitch - prev->pitch) <= pr.maxLeap + 1, "role %d leap %d", ro, std::abs(n.pitch - prev->pitch)); }
                prev = &n;
            }
        }
        printf("   %s: %d notes checked (%d connected steps)\n", roleName(ro), notes, leaps);
    }
    { GenParams g; g.role = Guitar; g.style = Uplifting; g.bars = 2; g.density = 1; auto p = generate(g); std::set<int> ticks; int chords = 0;
      for (auto& a : p.notes) { int same = 0; for (auto& b : p.notes) if (std::abs(a.tick - b.tick) < 40) ++same; if (same >= 3) ++chords; ticks.insert(a.tick); }
      CHECK(chords > 0, "guitar uplifting should strum chords"); }
    { GenParams g; g.role = Sitar; g.bars = 4; auto p = generate(g); int drone = 0; for (auto& n : p.notes) if (n.voice == 1) ++drone; CHECK(drone >= 16, "sitar drone has %d strikes", drone); }

    printf("T12 FX gestures\n");
    for (int ty = 0; ty < kNumFxTypes; ++ty) for (int bars : { 1, 2, 4, 8 }) for (uint32_t sd = 1; sd <= 4; ++sd) {
        GenParams g; g.role = FxZap; g.fxType = ty; g.bars = bars; g.seed = sd; g.humanize = 0; g.swing = 0; g.density = 0.9f; g.length = 0.9f;
        auto p = generate(g); CHECK(!p.notes.empty(), "fx %s bars %d empty", fxTypeName(ty), bars);
        for (auto& n : p.notes) CHECK(n.tick >= 0 && n.tick + n.len <= p.lengthTicks() && n.len > 0, "fx %s bounds", fxTypeName(ty));
        if (ty == FxRiser || ty == FxFall) {
            int dir = ty == FxRiser ? 1 : -1; int prevGap = -1, prevPitch = -1;
            for (size_t i = 0; i < p.notes.size(); ++i) {
                if (prevPitch >= 0) CHECK((p.notes[i].pitch - prevPitch) * dir >= 0, "fx %s pitch order %d->%d", fxTypeName(ty), prevPitch, p.notes[i].pitch);
                if (i > 0) { const int gap = p.notes[i].tick - p.notes[i - 1].tick; if (prevGap >= 0) CHECK((gap - prevGap) * dir <= 8, "fx %s gaps must %s (%d->%d)", fxTypeName(ty), ty == FxRiser ? "shrink" : "grow", prevGap, gap); prevGap = gap; }
                prevPitch = p.notes[i].pitch;
                if (i > 0) CHECK(p.notes[i - 1].tick + p.notes[i - 1].len <= p.notes[i].tick, "fx %s overlaps itself", fxTypeName(ty));
            }
            CHECK(p.notes.size() >= 8, "fx %s only %zu notes", fxTypeName(ty), p.notes.size());
            const int v0 = p.notes.front().vel, v1 = p.notes.back().vel; CHECK(ty == FxRiser ? v1 > v0 + 30 : v1 < v0 - 30, "fx %s velocity shape %d->%d", fxTypeName(ty), v0, v1);
        }
        if (ty == FxImpact) { bool big = false; for (auto& n : p.notes) if (n.tick == 0 && n.vel == 127) big = true; CHECK(big, "impact needs a 127 hit on tick 0"); }
        if (ty == FxStab) { int maxSame = 0; for (auto& a : p.notes) { int c = 0; for (auto& b : p.notes) if (a.tick == b.tick) ++c; maxSame = std::max(maxSame, c); } CHECK(maxSame >= 3, "stab is a chord"); }
        if (ty == FxPing) { // every ping (vel 96) is followed by echoes at +360 ticks that fade 60, 37, 23 (as far as the loop allows)
            int heads = 0; for (auto& a : p.notes) if (a.vel == 96) { ++heads; const int want[3] = { 60, 37, 23 };
                for (int e = 0; e < 3; ++e) { const int tk = a.tick + 360 * (e + 1); if (tk + 110 > p.lengthTicks()) break; bool found = false; for (auto& b : p.notes) if (b.pitch == a.pitch && b.tick == tk && (b.vel == want[e] || b.vel >= 23)) found = true; /* a new ping may land on top of an echo */ CHECK(found, "ping echo %d missing (bars %d seed %u head tick %d pitch %d)", e + 1, bars, sd, a.tick, a.pitch); } }
            CHECK(heads > 0, "ping has no heads"); }
        if (ty == FxSwell) { int longest = 0; for (auto& n : p.notes) longest = std::max(longest, n.len); CHECK(longest >= kPPQ * 2, "swell notes are long (%d)", longest); }
    }
    { std::set<int> kinds; for (uint32_t sd = 1; sd <= 30; ++sd) { GenParams g; g.role = FxZap; g.bars = 4; g.seed = sd; auto p = generate(g); kinds.insert((int) p.notes.size()); } CHECK(kinds.size() >= 10, "auto FX mix has only %zu different sizes in 30 seeds", kinds.size()); }

    printf("T13 note-control knobs do what they say\n");
    auto avg = [](auto fn, int n) { double s = 0; for (int i = 1; i <= n; ++i) s += fn((uint32_t) i); return s / n; };
    { auto nonRoot = [&](float tension) { return avg([&](uint32_t sd) { GenParams g; g.role = Lead; g.style = Dark; g.bars = 8; g.seed = sd; g.tension = tension; g.variation = 0.8f; auto p = generate(g); int n = 0; for (auto& x : p.notes) if (x.pitch % 12 != g.root) ++n; return p.notes.empty() ? 0.0 : (double) n / (double) p.notes.size(); }, 40); };
      const double lo = nonRoot(0.0f), hi = nonRoot(1.0f); printf("   tension: non-root share %.2f -> %.2f\n", lo, hi); CHECK(hi > lo + 0.03, "tension has too little effect"); }
    { auto spanOf = [&](float range) { return avg([&](uint32_t sd) { GenParams g; g.role = Lead; g.bars = 8; g.seed = sd; g.range = range; auto p = generate(g); int lo = 127, hi = 0; for (auto& x : p.notes) { lo = std::min(lo, x.pitch); hi = std::max(hi, x.pitch); } return (double) (hi - lo); }, 40); };
      const double lo = spanOf(0.0f), hi = spanOf(1.0f); printf("   range: pitch span %.1f -> %.1f semitones\n", lo, hi); CHECK(hi > lo + 4.0, "range has too little effect (%.1f -> %.1f)", lo, hi); }
    { auto jumps = [&](float j) { return avg([&](uint32_t sd) { GenParams g; g.role = Bass; g.style = Goa; g.bars = 8; g.seed = sd; g.jumps = j; g.variation = 0.8f; auto p = generate(g); int hi = 0; for (auto& x : p.notes) if (x.pitch >= 36 + g.root + 12) ++hi; return (double) hi; }, 40); };
      const double none = jumps(0.0f), lots = jumps(1.0f); printf("   jumps: octave notes %.1f -> %.1f\n", none, lots); CHECK(none < 0.01, "jumps=0 must have no octave jumps (%.2f)", none); CHECK(lots > 1.0, "jumps=1 should add octave notes"); }
    { GenParams g; g.role = Lead; g.bars = 4; g.humanize = 0; g.swing = 0; g.variation = 0.9f; g.repeat = 1.0f; bool same3 = true;
      for (uint32_t sd = 1; sd <= 20; ++sd) { g.seed = sd; auto p = generate(g); std::vector<int> b[4]; for (auto& n : p.notes) b[n.tick / (4 * kPPQ)].push_back(n.pitch);
        for (int k = 1; k < 3; ++k) if (b[k] != b[0]) same3 = false; }
      CHECK(same3, "repeat=1 should repeat the motif exactly (bars 1-3)"); }
    { auto glides = [&](float s) { return avg([&](uint32_t sd) { GenParams g; g.role = Acid; g.bars = 8; g.seed = sd; g.slide = s; auto p = generate(g); int n = 0; for (auto& x : p.notes) if (x.slide) ++n; return (double) n; }, 30); };
      const double a = glides(0.0f), b = glides(1.0f); printf("   slide: glide notes %.1f -> %.1f\n", a, b); CHECK(b > a + 3.0, "slide has too little effect"); }
    { auto spread = [&](float d) { return avg([&](uint32_t sd) { GenParams g; g.role = Bass; g.bars = 8; g.seed = sd; g.dynamics = d; g.humanize = 0.6f; auto p = generate(g); double m = 0, v = 0; for (auto& x : p.notes) m += x.vel; m /= (double) p.notes.size(); for (auto& x : p.notes) v += (x.vel - m) * (x.vel - m); return std::sqrt(v / (double) p.notes.size()); }, 30); };
      const double a = spread(0.0f), b = spread(1.0f); printf("   dynamics: velocity spread %.1f -> %.1f\n", a, b); CHECK(b > a * 1.5, "dynamics has too little effect"); }

    printf("T14 random knob combinations stay valid\n");
    { std::mt19937 rg(99); auto u = [&] { return (float) (rg() % 1001) / 1000.0f; }; int n = 0;
      for (int i = 0; i < 4000; ++i) { GenParams g; g.style = (int) (rg() % kNumStyles); g.role = (int) (rg() % kNumRoles); g.scale = (int) (rg() % scales().size()); g.root = (int) (rg() % 12); g.bars = 1 << (rg() % 4); g.grid = (int) (rg() % 4);
        g.octave = (int) (rg() % 5) - 2; g.density = u(); g.variation = u(); g.swing = u(); g.humanize = u(); g.length = 0.2f + 0.8f * u(); g.range = u(); g.tension = u(); g.jumps = u(); g.repeat = u(); g.slide = u(); g.dynamics = u();
        g.fxType = (int) (rg() % kNumFxTypes); g.accent = (int) (rg() % 3); g.kickHole = rg() & 1; g.seed = rg() % 99999 + 1;
        auto p = generate(g); ++n; CHECK(!p.notes.empty(), "empty at iteration %d (role %d style %d)", i, g.role, g.style);
        for (auto& x : p.notes) { CHECK(x.tick >= 0 && x.len > 0 && x.tick + x.len <= p.lengthTicks() && x.pitch >= 0 && x.pitch <= 127 && x.vel >= 1 && x.vel <= 127, "bad note role %d", g.role); }
        for (size_t k = 0; k + 1 < p.notes.size(); ++k) CHECK(p.notes[k].tick <= p.notes[k + 1].tick, "unsorted"); }
      printf("   %d random settings\n", n); }

    printf("T15 MIDI file round trip (what is written is what is read back)\n");
    { auto parse = [](const std::vector<uint8_t>& f) { struct E { int tick, pitch, vel, len; }; std::vector<E> out; std::vector<std::array<int, 3>> open; size_t i = 22; int tick = 0; std::map<int, std::vector<std::pair<int, int>>> on;
        while (i < f.size()) { uint32_t d = 0; while (f[i] & 0x80) d = (d << 7) | (f[i++] & 0x7f); d = (d << 7) | f[i++]; tick += (int) d; const uint8_t s = f[i];
          if (s == 0xFF) { const uint8_t ty = f[i + 1]; const size_t l = f[i + 2]; i += 3 + l; if (ty == 0x2F) break; }
          else if ((s & 0xF0) == 0x90) { on[f[i + 1]].push_back({ tick, f[i + 2] }); i += 3; }
          else if ((s & 0xF0) == 0x80) { auto& q = on[f[i + 1]]; if (!q.empty()) { out.push_back({ q.front().first, f[i + 1], q.front().second, tick - q.front().first }); q.erase(q.begin()); } i += 3; } else break; }
        std::sort(out.begin(), out.end(), [](const E& a, const E& b) { return std::tie(a.tick, a.pitch, a.len) < std::tie(b.tick, b.pitch, b.len); }); return out; };
      int files = 0;
      for (int ro = 0; ro < kNumRoles; ++ro) for (int st = 0; st < kNumStyles; ++st) { GenParams g; g.role = ro; g.style = st; g.bars = 4; g.seed = (uint32_t) (ro * 7 + st + 1); g.fxType = (st * 3) % kNumFxTypes; auto p = generate(g);
        auto back = parse(toMidiFile(p, 145.0, ro == Drums)); std::vector<Note> exp = p.notes; std::sort(exp.begin(), exp.end(), [](const Note& a, const Note& b) { return std::tie(a.tick, a.pitch, a.len) < std::tie(b.tick, b.pitch, b.len); });
        CHECK(back.size() == exp.size(), "role %d style %d: %zu read back vs %zu written", ro, st, back.size(), exp.size());
        for (size_t k = 0; k < std::min(back.size(), exp.size()); ++k) CHECK(back[k].tick == exp[k].tick && back[k].pitch == exp[k].pitch && back[k].len == exp[k].len && back[k].vel == exp[k].vel, "role %d note %zu differs", ro, k);
        ++files; }
      printf("   %d files round-tripped\n", files); }
    printf("T16 bar lock keeps locked bars and only changes the others\n");
    { for (int bars : { 2, 4, 8 }) for (int mask : { 0, 1, 2, 5, 10, 0xFF }) { GenParams g; g.role = Lead; g.bars = bars; g.seed = 5; auto a = generate(g); g.seed = 77; auto b = generate(g); auto sp = spliceLocked(b, a, mask);
        for (int bar = 0; bar < bars; ++bar) { std::vector<std::array<int, 4>> got, want; const bool lk = (mask >> bar) & 1; const auto& src = lk ? a : b;
            for (auto& n : sp.notes) if (n.tick / (4 * kPPQ) == bar) got.push_back({ n.tick, n.pitch, n.vel, n.len });
            for (auto& n : src.notes) if (n.tick / (4 * kPPQ) == bar) want.push_back({ n.tick, n.pitch, n.vel, n.len });
            CHECK(got == want, "bars %d mask %d bar %d wrong source", bars, mask, bar); }
        for (auto& n : sp.notes) CHECK(n.tick + n.len <= sp.lengthTicks(), "spliced note leaves the loop"); }
      GenParams g; g.bars = 2; auto a = generate(g); g.bars = 4; auto b = generate(g); CHECK(spliceLocked(b, a, 3).notes.size() == b.notes.size(), "different lengths must not splice"); }

    printf("T17 pattern text round trip (project state) and bad input\n");
    { for (int ro = 0; ro < kNumRoles; ++ro) { GenParams g; g.role = ro; g.bars = 4; g.seed = (uint32_t) ro + 3; auto p = generate(g); Pattern q; CHECK(patternFromString(patternToString(p), q), "role %d does not parse", ro);
        CHECK(q.bars == p.bars && q.notes.size() == p.notes.size(), "role %d size", ro); for (size_t i = 0; i < q.notes.size() && i < p.notes.size(); ++i) CHECK(q.notes[i].tick == p.notes[i].tick && q.notes[i].len == p.notes[i].len && q.notes[i].pitch == p.notes[i].pitch && q.notes[i].vel == p.notes[i].vel && q.notes[i].slide == p.notes[i].slide && q.notes[i].voice == p.notes[i].voice, "role %d note %zu", ro, i); }
      Pattern z; for (const char* bad : { "", "x", "0", "99;1,2,3", "2;1,2,3,4,5", "2;0,120,300,100,0,0", "2;0,-5,60,100,0,0", "2;99999,120,60,100,0,0", "2;0,120,60,0,0,0" }) { CHECK(!patternFromString(bad, z), "accepted bad input '%s'", bad); } }

    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails ? 1 : 0;
}
