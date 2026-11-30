#include "anim.hpp"

using namespace mu_anim;

int main() {
    Scene scene(1280, 720, "mu_anim C++ quickstart");
    scene.background(hex(0x07111F));

    auto title = scene.text("Animations in C++", 0.55f)
                     .move_to(v3(0, 2.5f))
                     .fill(hex(0xE2E8F0));
    auto ball = scene.circle(0.55f)
                    .move_to(v3(-3.0f, 0))
                    .fill(hex(0x38BDF8))
                    .stroke(hex(0xBAE6FD), 2.0f);

    scene.play(0.8f, Write(title), Grow(ball));
    scene.play(2.0f, ball.animate().shift(v3(6.0f, 0)), Indicate(ball));
    scene.wait(0.3f);
    scene.render_mp4("cpp_quickstart.mp4");
}
