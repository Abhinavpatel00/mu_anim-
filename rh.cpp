#include "anim.hpp"

#include <cmath>
#include <complex>
#include <vector>

using namespace mu_anim;
using cd = std::complex<double>;

// 3b1b Classic Color Palette
const Color MANIM_BG     = hex(0x141414);
const Color MANIM_BLUE   = hex(0x58C4DD);
const Color MANIM_YELLOW = hex(0xFFFF00);
const Color MANIM_PINK   = hex(0xFC6255);
const Color MANIM_GREEN  = hex(0x83C167);
const Color MANIM_GREY   = hex(0x888888);

// Dirichlet eta series accelerated with Borwein's binomial weights
static cd zeta_critical(double sigma, double t) {
    const cd s(sigma, t);
    const int n = 36;
    
    static std::vector<double> d;
    if (d.empty()) {
        d.resize(n + 1, 0.0);
        double term = 1.0, sum = 0.0;
        for (int i = 0; i <= n; ++i) {
            if (i > 0) term *= 4.0 * (n - i + 1) * (n + i - 1) / ((2.0 * i - 1) * (2.0 * i));
            sum += term;
            d[i] = sum;
        }
    }

    cd eta_sum(0.0, 0.0);
    for (int k = 0; k < n; ++k) {
        double sign = (k % 2 == 0) ? 1.0 : -1.0;
        double weight = d[n] - d[k];
        eta_sum += sign * weight * std::pow(static_cast<double>(k + 1), -s);
    }

    cd denom = d[n] * (1.0 - std::pow(2.0, 1.0 - s));
    if (std::abs(denom) < 1e-12) return cd(0.0, 0.0);
    return eta_sum / denom;
}

struct ReelState {
    Scene* scene;
    Mobject s_plane;
    Mobject w_plane;
    Mobject s_dot;
    Mobject w_dot;
    Mobject spiral;
    Tracker t_tracker;
    std::vector<double> zeros;
    std::vector<bool> marked;
    std::vector<Mobject> zero_dots;
};

// Data-oriented updater executed every frame to rebuild the spiral and track intersections
static void update_reel_scene(AnimScene*, AnimId, float, void* user) {
    auto* st = static_cast<ReelState*>(user);
    const double t_max = static_cast<double>(st->t_tracker.value());
    const double sigma = 0.5;

    // 1. Move input parameter
    Vec3 s_pos = st->scene->complex_point(st->s_plane, static_cast<float>(sigma), static_cast<float>(t_max));
    st->s_dot.move_to(s_pos);

    // 2. Extrude the zeta spiral trajectory
    st->spiral.clear_paths();
    const int steps = static_cast<int>(t_max * 30.0) + 2;
    cd current_z(0.0, 0.0);

    for (int i = 0; i <= steps; ++i) {
        double t = (t_max * i) / steps;
        cd z = zeta_critical(sigma, t);
        if (i == steps) current_z = z;

        Vec3 pt = st->scene->complex_point(st->w_plane, static_cast<float>(z.real()), static_cast<float>(z.imag()));
        if (i == 0) st->spiral.begin_subpath(pt);
        else        st->spiral.line_to(pt);
    }

    // 3. Update the transformed output dot
    Vec3 w_pos = st->scene->complex_point(st->w_plane, static_cast<float>(current_z.real()), static_cast<float>(current_z.imag()));
    st->w_dot.move_to(w_pos);

    // 4. Trigger state changes when passing non-trivial zeros
    for (size_t i = 0; i < st->zeros.size(); ++i) {
        if (!st->marked[i] && t_max >= st->zeros[i]) {
            st->marked[i] = true;
            st->zero_dots[i].opacity(1.0f).scale(1.5f).color(MANIM_PINK);
        }
    }
}

int main() {
    // Initialize 9:16 Reel format with 60 FPS target
    Scene scene(1080, 1920, "Riemann Hypothesis Reel");
    scene.fps(60);
    scene.background(MANIM_BG);

    // ---------------------------------------------------------
    // Scene Cut 1: The Domain Setup (0.0s - 8.5s)
    // ---------------------------------------------------------
    scene.next_section("The_Critical_Line");

    Mobject main_title = scene.text("The Riemann Hypothesis", 0.5f)
                              .color(hex(0xFFFFFF))
                              .move_to(v3(0.0f, 6.0f));

    // Top Panel: s-plane
    Mobject s_plane = scene.complex_plane(-2.0f, 3.0f, 1.0f, 0.0f, 35.0f, 5.0f, 6.0f, 5.5f, true)
                           .move_to(v3(0.0f, 2.5f))
                           .opacity(0.7f);
    
    Mobject s_label = scene.tex("s = \\frac{1}{2} + it", 0.4f)
                           .color(MANIM_YELLOW)
                           .next_to(s_plane, v3(0, 1), 0.3f);

    Vec3 crit_bot = scene.complex_point(s_plane, 0.5f, 0.0f);
    Vec3 crit_top = scene.complex_point(s_plane, 0.5f, 35.0f);
    Mobject crit_line = scene.line(crit_bot, crit_top)
                             .stroke(MANIM_YELLOW, 3.0f)
                             .glow(0.2f);

    scene.play(1.5f, Write(main_title), FadeIn(s_plane, v3(0, -0.5f)));
    scene.play(1.0f, Write(s_label));
    scene.play(2.0f, ShowPassingFlash(crit_line.clone().stroke(MANIM_YELLOW, 6.0f), 0.5f));
    scene.play(1.0f, Create(crit_line));
    scene.wait(3.0f);

    // ---------------------------------------------------------
    // Scene Cut 2: The Zeta Mapping (8.5s - 18.0s)
    // ---------------------------------------------------------
    scene.next_section("The_Zeta_Transformation");

    // Bottom Panel: w-plane
    Mobject w_plane = scene.complex_plane(-3.0f, 4.0f, 1.0f, -3.0f, 3.0f, 1.0f, 6.0f, 5.0f, true)
                           .move_to(v3(0.0f, -4.0f))
                           .opacity(0.7f);

    Mobject w_label = scene.tex("\\zeta\\left(\\frac{1}{2} + it\\right)", 0.4f)
                           .color(MANIM_BLUE)
                           .next_to(w_plane, v3(0, 1), 0.3f);

    Vec3 w_origin = scene.complex_point(w_plane, 0.0f, 0.0f);
    Mobject target_origin = scene.cross(scene.dot(w_origin, 0.0f), 0.2f)
                                 .stroke(MANIM_PINK, 4.0f);

    Tracker t_tracker = scene.tracker(0.0f);
    Mobject t_readout = scene.variable("t = ", t_tracker, 1, 0.35f)
                             .color(MANIM_GREY)
                             .move_to(v3(-2.5f, 5.2f));

    Mobject spiral = scene.vmobject()
                          .stroke(MANIM_BLUE, 3.5f)
                          .glow(0.4f);
    
    Mobject s_dot = scene.dot(crit_bot, 0.12f).color(MANIM_YELLOW).glow(0.5f);
    Mobject w_dot = scene.dot(w_origin, 0.12f).color(MANIM_BLUE).glow(0.5f);

    std::vector<double> zeros = {14.1347, 21.0220, 25.0109, 30.4249, 32.9351};
    std::vector<Mobject> zero_dots;
    for (double z_t : zeros) {
        Vec3 zp = scene.complex_point(s_plane, 0.5f, static_cast<float>(z_t));
        zero_dots.push_back(scene.dot(zp, 0.1f).color(MANIM_YELLOW).opacity(0.0f));
    }

    ReelState state{
        &scene, s_plane, w_plane, s_dot, w_dot, spiral, t_tracker,
        zeros, std::vector<bool>(zeros.size(), false), zero_dots
    };

    spiral.updater(update_reel_scene, &state, {}, {t_tracker.native_id()}, ANIM_UPDATER_TIME_DERIVED);

    scene.play(1.5f, FadeIn(w_plane, v3(0, 0.5f)), Write(w_label), FadeIn(t_readout));
    scene.play(0.5f, FadeIn(target_origin), FadeIn(s_dot), FadeIn(w_dot));
    
    scene.add(spiral);
    for (auto& zd : zero_dots) scene.add(zd);

    // Continuous 7.5 second spiral execution mapping the parameter space
    scene.play(7.5f, t_tracker.animate_to(34.0f).rate(ANIM_RATE_SMOOTH));

    // ---------------------------------------------------------
    // Scene Cut 3: The Non-Trivial Zeros (18.0s - 26.0s)
    // ---------------------------------------------------------
    scene.next_section("Non_Trivial_Zeros");

    Mobject conclusion = scene.tex("\\zeta(s) = 0 \\implies \\operatorname{Re}(s) = \\frac{1}{2}", 0.45f)
                              .color(MANIM_PINK)
                              .move_to(v3(0.0f, -0.5f));

    // Flash the origin to emphasize the intersections
    scene.play(1.0f, PulseGlow(target_origin, 1.5f, 1.5f), 
                     Circumscribe(w_label, MANIM_PINK, 0.2f));
    scene.wait(0.5f);
    
    // Conclude by pulling focus back to the domain
    scene.play(1.5f, Write(conclusion));
    scene.wait(2.0f);
    
    scene.play(1.5f, FadeOut(s_plane), FadeOut(w_plane), FadeOut(spiral), FadeOut(crit_line));
    scene.wait(1.5f);

    scene.render_mp4("riemann_reel_9x16.mp4");
    return 0;
}
