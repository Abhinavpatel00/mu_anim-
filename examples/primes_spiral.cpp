#include "anim.hpp"

#include <vector>

using namespace mu_anim;

namespace {

std::vector<bool> sieve(uint32_t limit) {
    std::vector<bool> prime(limit + 1u, true);
    prime[0] = false;
    if (limit >= 1u) prime[1] = false;
    for (uint32_t p = 2; p * p <= limit; ++p) {
        if (!prime[p]) continue;
        for (uint32_t n = p * p; n <= limit; n += p) prime[n] = false;
    }
    return prime;
}

std::vector<Vec3> ulam_positions(uint32_t count, float spacing) {
    std::vector<Vec3> positions(count + 1u);
    const int dx[] = {1, 0, -1, 0};
    const int dy[] = {0, 1, 0, -1};
    int x = 0, y = 0, direction = 0;
    uint32_t n = 1;
    positions[n] = v3(0.0f, -0.2f, 0.0f);

    for (uint32_t length = 1; n < count; ++length) {
        for (int leg = 0; leg < 2 && n < count; ++leg) {
            for (uint32_t step = 0; step < length && n < count; ++step) {
                x += dx[direction];
                y += dy[direction];
                ++n;
                positions[n] = v3(x * spacing, y * spacing - 0.2f, 0.0f);
            }
            direction = (direction + 1) % 4;
        }
    }
    return positions;
}

} // namespace

int main() {
    constexpr uint32_t count = 441; // 21 × 21 cells
    const auto primes = sieve(count);
    const auto positions = ulam_positions(count, 0.30f);

    Scene scene(1280, 720, "Primes in the Ulam spiral");
    scene.background(hex(0x07111F));
    scene.fps(30);

    auto title = scene.text("PRIMES IN THE ULAM SPIRAL", 0.43f)
                     .move_to(v3(0, 3.55f))
                     .fill(hex(0xE2E8F0));
    auto subtitle = scene.text("Numbers wind outward from 1. Prime numbers light up.", 0.22f)
                        .move_to(v3(0, 3.15f))
                        .fill(hex(0x94A3B8));

    // Composites remain as a quiet number grid underneath the prime markers.
    for (uint32_t n = 1; n <= count; ++n) {
        auto cell = scene.dot(positions[n], 0.026f)
                        .fill(hex(0x52627A))
                        .opacity(0.42f);
        scene.add(cell);
    }

    std::vector<Animation> reveal_primes;
    reveal_primes.reserve(86);
    for (uint32_t n = 2; n <= count; ++n) {
        if (!primes[n]) continue;
        auto marker = scene.dot(positions[n], n < 20 ? 0.067f : 0.055f)
                          .fill(n < 20 ? hex(0xFBBF24) : hex(0x38BDF8))
                          .glow(n < 20 ? 0.9f : 0.65f)
                          .opacity(0.0f);
        scene.add(marker);
        reveal_primes.push_back(SetOpacity(marker, 1.0f).rate(ANIM_RATE_MANIM_SMOOTH));
    }

    auto footer = scene.text("The diagonal streaks come from arithmetic patterns.", 0.25f)
                      .move_to(v3(0, -3.55f))
                      .fill(hex(0xCBD5E1));

    scene.play(0.75f, Write(title));
    scene.play(0.45f, FadeIn(subtitle));
    scene.play_lagged(reveal_primes, 5.0f, 0.055f);
    scene.play(0.65f, Write(footer));
    scene.wait(0.8f);
    scene.render_mp4("build/primes_spiral.mp4");
}
