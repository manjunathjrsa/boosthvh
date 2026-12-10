// r12.9.28 anti-aim pass 2: (1) no two fast packet groups of the same length in a row (Classic_Group_Rhythm), (2) the
// pitch of a standing group is drawn, not held (Classic_Standing_Pitch_Draw).
//
// Evidence (Release logs of 7-9 December 2026, classic mode, fast air with lag compensation broken, 3,344 shots at me
// whose packet could be matched to its two predecessors): head hits per shot 6.8% when the packet had the length of the
// one before (1,138 shots), 4.4% when it did not (2,206 shots); any hit 20% both ways. Standing (81 slow ground shots in
// the mode-0 sessions of 9 December): 33% head hits per shot against 8-10% in the earlier sessions, 36% on the first
// shot of an encounter, pitch up all session.
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

struct Random
{
    std::uint32_t State;
    explicit Random(std::uint32_t seed) : State(seed ? seed : 1u) {}
    unsigned int Next()
    {
        State ^= State << 13; State ^= State >> 17; State ^= State << 5;
        return State;
    }
};

static void Pick_Extra_Rules()
{
    Random random(0x1234567u);
    // Bounds and exclusion over every state
    for (int natural = 2; natural <= 12; ++natural)
        for (int max_extra = 1; max_extra <= 4; ++max_extra)
            for (int last = -1; last <= 18; ++last)
                for (int before = -1; before <= 18; ++before)
                {
                    Classic_Group_Rhythm rhythm;
                    rhythm.Last = last; rhythm.Before = before;
                    for (int draw = 0; draw != 8; ++draw)
                    {
                        const int extra = rhythm.Pick_Extra(natural, max_extra, 14, random.Next(), max_extra >= 2);
                        Check(extra >= 0 && extra <= max_extra, "extra within 0..Max_Extra");
                        Check(natural + extra <= 14 || natural >= 14, "never past the cap");
                        const int top = (std::min)(max_extra, 14 - natural);
                        // One choice (Top 1) and Last excluded: the other one is taken
                        if (top == 1 && natural + 0 == last) Check(extra == 1, "avoids repeating the last length (natural)");
                        if (top == 1 && natural + 1 == last) Check(extra == 0, "avoids repeating the last length (one extra)");
                        // Three or more choices: neither of the last two lengths while a third one exists
                        if (top >= 2 && natural <= 10)
                        {
                            const int length = natural + extra;
                            Check(length != last || length == before, "a three-choice draw avoids the last length");
                            Check(length != before || last == before, "a three-choice draw avoids the one before");
                        }
                    }
                }

    // Without a repeat to avoid the old odds: 30% one extra (weights 7 : 3)
    {
        Classic_Group_Rhythm rhythm;
        int extras = 0;
        constexpr int N = 100000;
        for (int i = 0; i != N; ++i) extras += rhythm.Pick_Extra(5, 1, 14, random.Next(), false);
        const float fraction = static_cast<float>(extras) / N;
        Check(fraction > 0.28f && fraction < 0.32f, "unconstrained draw keeps the old 30%");
    }

    // At the cap there is nothing to add
    {
        Classic_Group_Rhythm rhythm;
        rhythm.Last = 14;
        Check(rhythm.Pick_Extra(14, 3, 14, 99u, true) == 0, "a group already at the cap gets no extra");
        Check(rhythm.Pick_Extra(13, 3, 14, 99u, true) <= 1, "one command under the cap gets at most one");
        Check(rhythm.Pick_Extra(-1, 3, 14, 99u, true) == 0, "unknown natural length gets none");
    }
}

static void Natural_Length()
{
    // 100-tick, margin 0.5: 1280 u/s steps 12.8 units, the break (64.5) comes on the 6th command: 5 choked
    Check(Classic_Natural_Choked(1280.f, 0.01f, 0.5f, 2) == 5, "1280 u/s: 5 choked (5 x 12.8 = 64.0 does not pass 64.5, the 6th command does)");
    Check(Classic_Natural_Choked(1000.f, 0.01f, 0.5f, 2) == 6, "1000 u/s: 6 choked");
    Check(Classic_Natural_Choked(400.f, 0.01f, 0.5f, 2) == 16, "400 u/s: 16 choked (past a 14 cap, which then decides)");
}

// Replays Fakelag.hpp's classic group at a constant speed along x: the real Classic_Choke_Decide with the extra
// commands drawn at each group's start. Returns the lengths (commands choked before each send).
static int Run_Groups(bool new_policy, float speed, int level, int groups, std::uint32_t seed, int* lengths, int maximum = 14)
{
    Random random(seed);
    Classic_Group_Rhythm rhythm;
    const float interval = 0.01f, margin = 0.5f;
    float origin[3] = {}, previous[3] = {}, networked[3] = {};
    int choked = 0, extra_left = 0, count = 0;
    bool start = true;
    for (int command = 0; command < 100000 && count < groups; ++command)
    {
        if (choked == 0 && start)
        {
            const unsigned int rng = random.Next();
            if (new_policy)
                extra_left = Classic_Group_Extra(rhythm, speed, interval, margin, 2, maximum, level, 3, rng);
            else if (level != 0)
                extra_left = static_cast<int>(rng % static_cast<unsigned int>(level + 1));
            else if (speed >= 305.f)
                extra_left = ((rng >> 4) % 10u) < 3u ? 1 : 0;
            else
                extra_left = 0;
            start = false;
        }
        previous[0] = origin[0];
        origin[0] += speed * interval;
        const Classic_Choke_Result result = Classic_Choke_Decide(choked, 2, maximum, previous, origin, networked, &extra_left, margin);
        if (result.Send)
        {
            lengths[count++] = choked;
            rhythm.Note_Send(choked);
            choked = 0;
            start = true;
        }
        else ++choked;
    }
    return count;
}

static float Repeat_Fraction(const int* lengths, int count)
{
    int repeats = 0;
    for (int i = 1; i < count; ++i) repeats += lengths[i] == lengths[i - 1];
    return static_cast<float>(repeats) / static_cast<float>(count - 1);
}

static float Mean_Extra(const int* lengths, int count, int natural)
{
    double sum = 0;
    for (int i = 0; i != count; ++i) sum += lengths[i] - natural;
    return static_cast<float>(sum / count);
}

static void Steady_Speed()
{
    static int lengths[2000];
    // Natural length first: no extras, the exact rule
    {
        float origin[3] = {}, previous[3] = {}, networked[3] = {};
        int choked = 0, length = -1, extra = 0;
        for (int i = 0; i != 40 && length < 0; ++i)
        {
            previous[0] = origin[0]; origin[0] += 1280.f * 0.01f;
            if (Classic_Choke_Decide(choked, 2, 14, previous, origin, networked, &extra, 0.5f).Send) length = choked; else ++choked;
        }
        Check(length == Classic_Natural_Choked(1280.f, 0.01f, 0.5f, 2), "the natural length matches Classic_Choke_Decide");
        Check(length == 5, "1280 u/s breaks after 5 choked commands (the log's 5)");
    }

    for (float speed : { 700.f, 1000.f, 1280.f })
    {
        const int natural = Classic_Natural_Choked(speed, 0.01f, 0.5f, 2);
        Check(natural >= 2 && natural <= 13, "natural length known");
        for (std::uint32_t seed : { 1u, 7u, 99u })
        {
            Check(Run_Groups(true, speed, 0, 2000, seed, lengths) == 2000, "groups produced");
            const float repeats = Repeat_Fraction(lengths, 2000);
            // The speed is constant, so only the extras differ: no repeats at all, the extra stays one command
            Check(repeats == 0.f, "new policy: no two groups of the same length at a steady speed");
            for (int i = 0; i != 2000; ++i)
                Check(lengths[i] == natural || lengths[i] == natural + 1, "new policy: natural or one extra");
            const float mean_extra = Mean_Extra(lengths, 2000, natural);
            Check(mean_extra > 0.45f && mean_extra < 0.55f, "alternating natural / one extra: half the groups carry one");

            Run_Groups(false, speed, 0, 2000, seed, lengths);
            const float old_repeats = Repeat_Fraction(lengths, 2000);
            Check(old_repeats > 0.5f, "old policy repeated the last length most of the time at a steady speed");
        }
    }

    // A learned level (his head hits between my packets): lengths stay within natural..natural+level, and neither of
    // the last two lengths is repeated while a third choice exists
    for (int level = 2; level <= 3; ++level)
    {
        const int natural = Classic_Natural_Choked(1280.f, 0.01f, 0.5f, 2);
        Run_Groups(true, 1280.f, level, 2000, 5u, lengths);
        int immediate = 0, second = 0;
        for (int i = 0; i != 2000; ++i)
        {
            Check(lengths[i] >= natural && lengths[i] <= natural + level, "learned level bounds the extras");
            if (i >= 1) immediate += lengths[i] == lengths[i - 1];
            if (i >= 2) second += lengths[i] == lengths[i - 2];
        }
        Check(immediate == 0, "learned level: no immediate repeat");
        Check(second == 0, "learned level: no repeat of the length before the last either");
    }

    // The cap decides: at a low cap the draw cannot leave it
    {
        const int natural = Classic_Natural_Choked(1280.f, 0.01f, 0.5f, 2);
        Run_Groups(true, 1280.f, 3, 500, 3u, lengths, natural + 1);
        for (int i = 0; i != 500; ++i) Check(lengths[i] <= natural + 1, "groups never pass the cap");
    }
}

// What the evidence says it is worth (log: head hit per shot 6.8% on a repeated length, 4.4% otherwise); the cost of an
// extra command is not known (moved distance 64-70 / 70-76 / 76-84 / 84+ units: 3.9 / 5.3 / 4.0 / 5.8% in the
// 12-07/08 sessions, flat), so the break-even price is checked instead of one guess
static void Shooter_Model()
{
    static int lengths[2000];
    const float natural_rate = 0.044f, repeat_penalty = 0.024f;
    auto rate = [&](bool new_policy, float cost_per_extra) -> float
    {
        const int natural = Classic_Natural_Choked(1200.f, 0.01f, 0.5f, 2);
        Run_Groups(new_policy, 1200.f, 0, 2000, 11u, lengths);
        return natural_rate + repeat_penalty * Repeat_Fraction(lengths, 2000) + cost_per_extra * Mean_Extra(lengths, 2000, natural);
    };
    for (float cost : { 0.f, 0.01f, 0.03f })
        Check(rate(true, cost) < rate(false, cost), "head rate per shot is lower with the rhythm rule up to 3 points per extra command");
    // Break-even: old repeat share 0.58 x 2.4 points = 1.4 points against 0.2 more extra commands per group: 7 points
    Check(rate(true, 0.06f) < rate(false, 0.06f), "still lower at 6 points per extra command");
}

static void Old_Paths_Kept()
{
    Classic_Group_Rhythm rhythm;
    rhythm.Last = 5;
    // Slow: a learned level draws as before (Rng % (level + 1)), nothing otherwise
    for (unsigned int rng = 0; rng != 64; ++rng)
    {
        Check(Classic_Group_Extra(rhythm, 100.f, 0.01f, 0.5f, 2, 14, 2, 3, rng) == static_cast<int>(rng % 3u), "slow learned level: the old draw");
        Check(Classic_Group_Extra(rhythm, 100.f, 0.01f, 0.5f, 2, 14, 0, 3, rng) == 0, "slow, no level: no extra");
        Check(Classic_Group_Extra(rhythm, 1200.f, 0.01f, 0.5f, 2, 14, 0, 0, rng) == 0, "jitter setting 0: no extra");
        Check(Classic_Group_Extra(rhythm, 1200.f, 0.01f, 0.5f, 2, 14, 2, 0, rng) == static_cast<int>(rng % 3u), "jitter setting 0 with a learned level: the old draw");
    }
    // Unreadable speed / interval / margin never reach the length arithmetic
    const std::uint32_t nan_bits = 0x7fc00000u, inf_bits = 0x7f800000u;
    float nan_value, inf_value;
    std::memcpy(&nan_value, &nan_bits, sizeof(nan_value));
    std::memcpy(&inf_value, &inf_bits, sizeof(inf_value));
    Check(Classic_Natural_Choked(nan_value, 0.01f, 0.5f, 2) == -1, "NaN speed");
    Check(Classic_Natural_Choked(inf_value, 0.01f, 0.5f, 2) == -1, "infinite speed");
    Check(Classic_Natural_Choked(1200.f, nan_value, 0.5f, 2) == -1, "NaN interval");
    Check(Classic_Natural_Choked(1200.f, 0.01f, nan_value, 2) == -1, "NaN margin");
    Check(Classic_Natural_Choked(1200.f, 0.5f, 0.5f, 2) == -1, "a slow tick rate is not a break length");
    Check(Classic_Group_Extra(rhythm, nan_value, 0.01f, 0.5f, 2, 14, 0, 3, 7u) == 0, "NaN speed draws nothing");
}

static float Standing_Down_Share(bool seen_head, bool learned_down, std::uint32_t seed)
{
    Random random(seed);
    int down = 0;
    constexpr int N = 200000;
    for (int i = 0; i != N; ++i) down += Classic_Standing_Pitch_Draw(seen_head, learned_down, random.Next()) ? 1 : 0;
    return static_cast<float>(down) / N;
}

static void Standing_Pitch()
{
    const float fresh = Standing_Down_Share(false, false, 3u);
    Check(fresh > 0.49f && fresh < 0.51f, "no head hit yet: 50/50");
    Check(Standing_Down_Share(false, true, 3u) > 0.49f && Standing_Down_Share(false, true, 3u) < 0.51f, "no head hit yet: the learner's side does not matter");
    const float down = Standing_Down_Share(true, true, 4u);
    Check(down > 0.64f && down < 0.66f, "after a head hit, 65% for the pitch the learner moved to (down)");
    const float up = Standing_Down_Share(true, false, 5u);
    Check(up > 0.34f && up < 0.36f, "after a head hit, 65% for the pitch the learner moved to (up)");
    // The worst a shooter can do is bounded: neither pitch is ever below 35% of his groups
    Check(down < 0.7f && up > 0.3f, "neither pitch can be camped");

    // Shooter model (per-shot head rates from the logs): a shooter who has learned the pitch I hold hits 36% (first
    // shot of an encounter, 12-09) and 12% on the other one (12-05..08 standing average ~10%). A fixed pitch gives
    // him 36% once he has it; the draw caps him at the average
    const float on_pitch = 0.36f, off_pitch = 0.12f;
    const float fixed_vs_learned = on_pitch;
    const float mixed_vs_learned = 0.5f * on_pitch + 0.5f * off_pitch;
    Check(mixed_vs_learned < fixed_vs_learned - 0.1f, "against a shooter who learned my pitch the draw is more than 10 points better");
    // Against a shooter who aims at the other pitch (r10.3's darkniger: 0 head hits in 35 shots on up) the draw gives
    // up part of that; the worst case over both kinds of shooter is what falls
    const float fixed_worst = (std::max)(fixed_vs_learned, off_pitch);
    const float mixed_worst = (std::max)(mixed_vs_learned, 0.5f * on_pitch + 0.5f * off_pitch);
    Check(mixed_worst < fixed_worst, "the worst case over shooter types falls");
}

int main()
{
    Pick_Extra_Rules();
    Natural_Length();
    Steady_Speed();
    Shooter_Model();
    Old_Paths_Kept();
    Standing_Pitch();
    std::printf("aa2_group_rhythm ok\n");
    return 0;
}
