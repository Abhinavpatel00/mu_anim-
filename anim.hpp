#ifndef MU_ANIM_HPP
#define MU_ANIM_HPP

// Small C++11 authoring layer for mu_anim. The rendering engine remains C.
#include "anim.h"

#include <array>
#include <functional>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace mu_anim {

using Vec3 = AnimVec3;
using Color = AnimColor;

inline Vec3 v3(float x, float y, float z = 0.0f) { return AnimVec3{x, y, z}; }
inline Color hex(unsigned rgb) { return anim_hex(rgb); }
inline Color rgba(float r, float g, float b, float a = 1.0f) { return anim_rgba(r, g, b, a); }

class Scene;
class Animation;
class Animator;
class Tracker;

class Mobject {
public:
    Mobject() : scene_(nullptr), id_{0u, 0u} {}

    explicit operator bool() const { return scene_ && ANIM_ID_VALID(id_); }
    AnimId id() const { return id_; }
    AnimId native_id() const { return id_; }
    AnimScene *native_scene() const { return scene_; }
    void validate() const { require(); }

    Mobject fill(Color color, bool recursive = true) const {
        require(); anim_set_fill(scene_, id_, color, recursive); return *this;
    }
    Mobject stroke(Color color, float width = 2.0f, bool recursive = true) const {
        require(); anim_set_stroke(scene_, id_, color, width, recursive); return *this;
    }
    Mobject opacity(float value, bool recursive = true) const {
        require(); anim_set_opacity(scene_, id_, value, recursive); return *this;
    }
    Mobject color(Color value, bool recursive = true) const {
        require(); anim_set_color(scene_, id_, value, recursive); return *this;
    }
    Mobject glow(float value, bool recursive = true) const {
        require(); anim_set_glow(scene_, id_, value, recursive); return *this;
    }
    Mobject sheen(float value, float angle = 0.0f, bool recursive = true) const {
        require(); anim_set_sheen(scene_, id_, value, angle, recursive); return *this;
    }
    Mobject dash(float length, float gap, float offset = 0.0f, bool recursive = true) const {
        require(); anim_set_dash(scene_, id_, length, gap, offset, recursive); return *this;
    }
    Mobject shadow(float pixels, bool recursive = true) const {
        require(); anim_set_shadow(scene_, id_, pixels, recursive); return *this;
    }
    Mobject trim(float start, float end, bool recursive = true) const {
        require(); anim_set_trim(scene_, id_, start, end, recursive); return *this;
    }
    Mobject visible(bool value, bool recursive = true) const {
        require(); anim_set_visible(scene_, id_, value, recursive); return *this;
    }
    Mobject tag(const char *value) const { require(); anim_set_tag(scene_, id_, value); return *this; }
    Mobject fixed_in_frame(bool value = true, bool recursive = true) const {
        require(); anim_set_fixed_in_frame(scene_, id_, value, recursive); return *this;
    }
    Mobject billboard(bool value = true, bool recursive = true) const {
        require(); anim_set_billboard(scene_, id_, value, recursive); return *this;
    }
    Mobject depth_test(bool value = true, bool recursive = true) const {
        require(); anim_set_depth_test(scene_, id_, value, recursive); return *this;
    }
    Mobject roughness(float value, bool recursive = true) const {
        require(); anim_surface_set_roughness(scene_, id_, value, recursive); return *this;
    }
    Mobject wireframe(float density = 1.0f, float alpha = 0.5f, bool recursive = true) const {
        require(); anim_surface_set_wireframe(scene_, id_, density, alpha, recursive); return *this;
    }
    Mobject texture(const char *path, bool lit = true, bool recursive = true) const {
        require(); anim_surface_set_texture(scene_, id_, path, lit, recursive); return *this;
    }
    Mobject checkerboard(Color a, Color b, uint32_t u = 8, uint32_t v = 8, bool recursive = true) const {
        require(); anim_surface_set_checkerboard(scene_, id_, a, b, u, v, recursive); return *this;
    }
    Mobject move_to(Vec3 point) const { require(); anim_move_to(scene_, id_, point); return *this; }
    Mobject shift(Vec3 delta) const { require(); anim_shift(scene_, id_, delta); return *this; }
    Mobject scale(float factor) const { require(); anim_scale(scene_, id_, factor); return *this; }
    Mobject scale(Vec3 factors) const { require(); anim_scale_vec(scene_, id_, factors); return *this; }
    Mobject scale_to_width(float width) const { require(); anim_scale_to_width(scene_, id_, width); return *this; }
    Mobject scale_to_height(float height) const { require(); anim_scale_to_height(scene_, id_, height); return *this; }
    Mobject rotate(float radians, Vec3 axis = v3(0, 0, 1)) const {
        require(); anim_rotate(scene_, id_, radians, axis); return *this;
    }
    Mobject next_to(const Mobject& other, Vec3 direction, float buffer = 0.25f) const {
        require(); other.require();
        if (scene_ != other.scene_) throw std::logic_error("mu_anim: objects belong to different scenes");
        anim_next_to(scene_, id_, other.id_, direction, buffer); return *this;
    }
    Mobject align_to(const Mobject& other, Vec3 direction) const {
        require(); other.require();
        if (scene_ != other.scene_) throw std::logic_error("mu_anim: objects belong to different scenes");
        anim_align_to(scene_, id_, other.id_, direction); return *this;
    }
    Animator animate() const;
    Vec3 center() const { require(); return anim_center(scene_, id_); }
    Vec3 position() const { require(); return anim_pos(scene_, id_); }
    float width() const { require(); return anim_width(scene_, id_); }
    float height() const { require(); return anim_height(scene_, id_); }
    Mobject begin_subpath(Vec3 start) const { require(); anim_vmob_begin_subpath(scene_, id_, start); return *this; }
    Mobject line_to(Vec3 point) const { require(); anim_vmob_line_to(scene_, id_, point); return *this; }
    Mobject quad_to(Vec3 control, Vec3 point) const { require(); anim_vmob_quad_to(scene_, id_, control, point); return *this; }
    Mobject cubic_to(Vec3 c1, Vec3 c2, Vec3 point) const { require(); anim_vmob_cubic_to(scene_, id_, c1, c2, point); return *this; }
    Mobject close_path() const { require(); anim_vmob_close_subpath(scene_, id_); return *this; }
    Mobject clear_paths() const { require(); anim_vmob_clear_paths(scene_, id_); return *this; }
    uint32_t cubic_count() const { require(); return anim_vmob_cubic_count(scene_, id_); }
    uint32_t subpath_count() const { require(); return anim_vmob_subpath_count(scene_, id_); }
    Vec3 point_at(float t) const { require(); return anim_vmob_point_at(scene_, id_, t); }
    Vec3 tangent_at(float t) const { require(); return anim_vmob_tangent_at(scene_, id_, t); }
    float arc_length() const { require(); return anim_vmob_arc_length(scene_, id_); }
    Mobject clone() const { require(); return Mobject(scene_, anim_vmob_clone(scene_, id_)); }
    Mobject save_state() const { require(); anim_save_state(scene_, id_); return *this; }
    Mobject remove() const { require(); anim_remove(scene_, id_); return *this; }
    Mobject add_child(const Mobject& child) const {
        require(); child.require();
        if (scene_ != child.scene_) throw std::logic_error("mu_anim: objects belong to different scenes");
        anim_add_child(scene_, id_, child.id_); return *this;
    }
    Mobject stroke_gradient(Color start, Color end) const {
        require(); anim_vmob_set_stroke_gradient(scene_, id_, start, end); return *this;
    }
    Mobject fill_gradient(Color a, Color b, Vec3 from, Vec3 to, bool recursive = true) const {
        require(); anim_set_fill_gradient_linear(scene_, id_, a, b, from, to, recursive); return *this;
    }
    Mobject radial_gradient(Color inner, Color outer, Vec3 center, float radius, bool recursive = true) const {
        require(); anim_set_fill_gradient_radial(scene_, id_, inner, outer, center, radius, recursive); return *this;
    }
    Mobject clear_gradient(bool recursive = true) const { require(); anim_clear_fill_gradient(scene_, id_, recursive); return *this; }
    Mobject background_stroke(Color color, float width, bool recursive = true) const {
        require(); anim_set_background_stroke(scene_, id_, color, width, recursive); return *this;
    }
    Mobject z_index(float value, bool recursive = true) const { require(); anim_set_z_index(scene_, id_, value, recursive); return *this; }
    Mobject clip(Vec3 low, Vec3 high, bool recursive = true) const { require(); anim_set_clip_rect(scene_, id_, low, high, recursive); return *this; }
    Mobject clear_clip(bool recursive = true) const { require(); anim_clear_clip(scene_, id_, recursive); return *this; }
    Mobject cap_join(AnimCapStyle cap, AnimJoinStyle join, bool recursive = true) const {
        require(); anim_set_cap_join(scene_, id_, cap, join, recursive); return *this;
    }
    Mobject fill_rule(AnimFillRule rule, bool recursive = true) const { require(); anim_set_fill_rule(scene_, id_, rule, recursive); return *this; }
    Mobject updater(AnimUpdaterFn fn, void *user = nullptr, const std::vector<AnimId>& mob_dependencies = {},
                    const std::vector<AnimTrackerId>& tracker_dependencies = {},
                    AnimUpdaterMode mode = ANIM_UPDATER_TIME_DERIVED) const {
        require();
        anim_add_updater_ex(scene_, id_, fn, user, mob_dependencies.data(), static_cast<uint32_t>(mob_dependencies.size()),
            tracker_dependencies.data(), static_cast<uint32_t>(tracker_dependencies.size()), mode);
        return *this;
    }
    Mobject clear_updaters() const { require(); anim_clear_updaters(scene_, id_); return *this; }
    Mobject text_color(const char *source, const char *substring, Color color) const {
        require(); anim_text_set_t2c(scene_, id_, source, substring, color); return *this;
    }
    std::pair<Vec3, Vec3> bounds() const {
        require(); Vec3 low{}, high{}; anim_bbox_world(scene_, id_, &low, &high); return {low, high};
    }
    Mobject child(uint32_t index) const { require(); return Mobject(scene_, anim_child_at(scene_, id_, index)); }
    uint32_t child_count() const { require(); return anim_child_count(scene_, id_); }
    Mobject find_tag(const char *name) const { require(); return Mobject(scene_, anim_find_by_tag(scene_, id_, name)); }

private:
    friend class Scene;
    friend class Animation;
    friend class Animator;
    friend Animation Create(const Mobject&);
    friend Animation Uncreate(const Mobject&);
    friend Animation Write(const Mobject&);
    friend Animation FadeIn(const Mobject&, Vec3, float);
    friend Animation FadeOut(const Mobject&, Vec3, float);
    friend Animation Grow(const Mobject&);
    friend Animation Shift(const Mobject&, Vec3);
    friend Animation MoveTo(const Mobject&, Vec3);
    friend Animation Scale(const Mobject&, float);
    friend Animation Rotate(const Mobject&, float, Vec3);
    friend Animation Indicate(const Mobject&, float, Color);
    friend Animation Transform(const Mobject&, const Mobject&);

    Mobject(AnimScene *scene, AnimId id) : scene_(scene), id_(id) {}
    void require() const {
        if (!*this) throw std::logic_error("mu_anim: use of an empty mobject");
    }
    AnimScene *scene_;
    AnimId id_;
};

class Animation {
public:
    static Animation from_native(AnimScene *scene, AnimSpec spec) { return Animation(scene, spec); }
    Animation(AnimScene *scene, AnimSpec spec) : scene_(scene), spec_(spec) {}
    Animation rate(AnimRateKind value) const {
        Animation result(*this);
        result.spec_ = anim_spec_with_rate(result.spec_, value);
        return result;
    }
    Animation rate(AnimRateFn fn, void *user = nullptr) const {
        Animation result(*this);
        result.spec_ = anim_spec_with_custom_rate(result.spec_, fn, user);
        return result;
    }
    Animation lag(float ratio) const {
        Animation result(*this);
        result.spec_ = anim_spec_with_lag(result.spec_, ratio);
        return result;
    }
    AnimSpec native_spec() const { return spec_; }

private:
    friend class Scene;
    friend class Animator;
    friend Animation Create(const Mobject&);
    friend Animation Uncreate(const Mobject&);
    friend Animation Write(const Mobject&);
    friend Animation FadeIn(const Mobject&, Vec3, float);
    friend Animation FadeOut(const Mobject&, Vec3, float);
    friend Animation Grow(const Mobject&);
    friend Animation Shift(const Mobject&, Vec3);
    friend Animation MoveTo(const Mobject&, Vec3);
    friend Animation Scale(const Mobject&, float);
    friend Animation Rotate(const Mobject&, float, Vec3);
    friend Animation Indicate(const Mobject&, float, Color);
    friend Animation Transform(const Mobject&, const Mobject&);

    AnimScene *scene_;
    AnimSpec spec_;
};

inline Animation Create(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_create(m.native_id())); }
inline Animation Uncreate(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_uncreate(m.native_id())); }
inline Animation Write(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_write(m.native_id())); }
inline Animation DrawBorderThenFill(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_draw_border_then_fill(m.native_id())); }
inline Animation DrawStroke(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_draw_stroke(m.native_id())); }
inline Animation DrawFill(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_draw_fill(m.native_id())); }
inline Animation DrawStrokeAndFill(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_draw_stroke_and_fill(m.native_id())); }
inline Animation FillFade(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_fill_fade(m.native_id())); }
inline Animation Reveal(const Mobject& m, AnimRevealMode mode) { m.validate(); return Animation(m.native_scene(), anim_anim_reveal(m.native_id(), mode)); }
inline Animation FadeIn(const Mobject& m, Vec3 shift = v3(0, 0, 0), float scale = 1.0f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_fade_in(m.native_id(), shift, scale));
}
inline Animation FadeOut(const Mobject& m, Vec3 shift = v3(0, 0, 0), float scale = 1.0f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_fade_out(m.native_id(), shift, scale));
}
inline Animation Grow(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_grow_from_center(m.native_id())); }
inline Animation GrowFromPoint(const Mobject& m, Vec3 point) { m.validate(); return Animation(m.native_scene(), anim_anim_grow_from_point(m.native_id(), point)); }
inline Animation GrowArrow(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_grow_arrow(m.native_id())); }
inline Animation Shift(const Mobject& m, Vec3 delta) { m.validate(); return Animation(m.native_scene(), anim_anim_shift(m.native_id(), delta)); }
inline Animation MoveTo(const Mobject& m, Vec3 point) { m.validate(); return Animation(m.native_scene(), anim_anim_move_to(m.native_id(), point)); }
inline Animation Scale(const Mobject& m, float factor) { m.validate(); return Animation(m.native_scene(), anim_anim_scale(m.native_id(), factor)); }
inline Animation Rotate(const Mobject& m, float radians, Vec3 axis = v3(0, 0, 1)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_rotate(m.native_id(), radians, axis));
}
inline Animation Indicate(const Mobject& m, float factor = 1.15f, Color color = hex(0xFFFF00)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_indicate(m.native_id(), factor, color));
}
inline Animation Circumscribe(const Mobject& m, Color color = hex(0xFFFF00), float buffer = 0.1f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_circumscribe(m.native_id(), color, buffer));
}
inline Animation Wiggle(const Mobject& m, float scale = 1.1f, float angle = 0.12f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_wiggle(m.native_id(), scale, angle));
}
inline Animation ShowPassingFlash(const Mobject& m, float width = 0.2f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_show_passing_flash(m.native_id(), width));
}
inline Animation MoveArc(const Mobject& m, Vec3 destination, float height = 1.0f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_move_arc(m.native_id(), destination, height));
}
inline Animation FollowPath(const Mobject& m, const Mobject& path, bool rotate = false) {
    m.validate(); path.validate();
    if (m.native_scene() != path.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(m.native_scene(), anim_anim_follow_path(m.native_id(), path.native_id(), rotate));
}
inline Animation TransformFromCopy(const Mobject& from, const Mobject& to) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_transform_from_copy(from.native_id(), to.native_id()));
}
inline Animation ReplacementTransform(const Mobject& from, const Mobject& to) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_replacement_transform(from.native_id(), to.native_id()));
}
inline Animation MatchingTex(const Mobject& from, const Mobject& to) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_transform_matching_tex(from.native_id(), to.native_id()));
}
inline Animation MatchingShapes(const Mobject& from, const Mobject& to) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_transform_matching_shapes(from.native_id(), to.native_id()));
}
inline Animation SetColor(const Mobject& m, Color value) { m.validate(); return Animation(m.native_scene(), anim_anim_set_color(m.native_id(), value)); }
inline Animation SetOpacity(const Mobject& m, float value) { m.validate(); return Animation(m.native_scene(), anim_anim_set_opacity(m.native_id(), value)); }
inline Animation Unwrite(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_unwrite(m.native_id())); }
inline Animation GrowFromEdge(const Mobject& m, Vec3 edge) { m.validate(); return Animation(m.native_scene(), anim_anim_grow_from_edge(m.native_id(), edge)); }
inline Animation SpinIn(const Mobject& m, float angle = ANIM_TAU) { m.validate(); return Animation(m.native_scene(), anim_anim_spin_in_from_nothing(m.native_id(), angle)); }
inline Animation ShrinkToCenter(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_shrink_to_center(m.native_id())); }
inline Animation ApplyWave(const Mobject& m, Vec3 direction = v3(0, 1), float amplitude = 0.2f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_apply_wave(m.native_id(), direction, amplitude));
}
inline Animation SpiralIn(const Mobject& m, float angle = ANIM_TAU) { m.validate(); return Animation(m.native_scene(), anim_anim_spiral_in(m.native_id(), angle)); }
inline Animation ShowIncreasingSubsets(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_show_increasing_subsets(m.native_id())); }
inline Animation ShowSubmobjectsOneByOne(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_show_submobjects_one_by_one(m.native_id())); }
inline Animation AddTextLetterByLetter(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_add_text_letter_by_letter(m.native_id())); }
inline Animation RemoveTextLetterByLetter(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_remove_text_letter_by_letter(m.native_id())); }
inline Animation TypeWithCursor(const Mobject& m, Color color = hex(0xFFFFFF)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_type_with_cursor(m.native_id(), color));
}
inline Animation DashFlow(const Mobject& m, float delta_px) { m.validate(); return Animation(m.native_scene(), anim_anim_dash_flow(m.native_id(), delta_px)); }
inline Animation Flash(Vec3 point, Color color = hex(0xFFFFFF), float line_length = 0.3f,
                       uint32_t rays = 12, float radius = 0.5f) {
    return Animation(nullptr, anim_anim_flash(point, color, line_length, rays, radius));
}
inline Animation FocusOn(Vec3 point, Color color = hex(0xFFFFFF), float radius = 0.5f) {
    return Animation(nullptr, anim_anim_focus_on(point, color, radius));
}
inline Animation Broadcast(Vec3 point, Color color = hex(0xFFFFFF), uint32_t count = 3, float radius = 2.0f) {
    return Animation(nullptr, anim_anim_broadcast(point, color, count, radius));
}
inline Animation CameraOrbit(float azimuth, float elevation = 0.0f, float zoom = 1.0f) {
    return Animation(nullptr, anim_anim_camera_orbit(azimuth, elevation, zoom));
}
inline Animation ZoomInsetTo(bool enabled, AnimCamera camera, const std::array<float, 4>& rect) {
    return Animation(nullptr, anim_anim_zoom_inset_to(enabled, camera, rect.data()));
}
inline Animation ViewportTo(uint32_t index, bool active, AnimCamera camera, const std::array<float, 4>& rect) {
    return Animation(nullptr, anim_anim_viewport_to(index, active, camera, rect.data()));
}
inline Animation PhaseFlow(const Mobject& m, AnimFieldFn field, float virtual_time, void *user = nullptr) {
    m.validate(); return Animation(m.native_scene(), anim_anim_phase_flow(m.native_id(), field, virtual_time, user));
}
inline Animation Rotating(const Mobject& m, float angle, Vec3 axis = v3(0, 0, 1), Vec3 about = v3(0, 0, 0)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_rotating(m.native_id(), angle, axis, about));
}
inline Animation ApplyComplexFunction(const Mobject& m, AnimComplexFn fn, void *user = nullptr) {
    m.validate(); return Animation(m.native_scene(), anim_anim_apply_complex_fn(m.native_id(), fn, user));
}
inline Animation CameraTo(AnimCamera camera) { return Animation(nullptr, anim_anim_camera_to(camera)); }
inline Animation CameraFlyTo(AnimCamera camera, float arc_height = 1.0f) {
    return Animation(nullptr, anim_anim_camera_fly_to(camera, arc_height));
}
inline Animation CameraOrbitAxis(float angle, Vec3 axis, float zoom = 1.0f) {
    return Animation(nullptr, anim_anim_camera_orbit_axis(angle, axis, zoom));
}
inline Animation CameraDollyZoom(float fov) { return Animation(nullptr, anim_anim_camera_dolly_zoom(fov)); }
inline Animation CameraShake(float amplitude = 0.1f, float frequency = 8.0f) {
    return Animation(nullptr, anim_anim_camera_shake(amplitude, frequency));
}
inline Animation CameraTrack(const Mobject& target, Vec3 eye_offset, bool move_eye = true) {
    target.validate(); return Animation(target.native_scene(), anim_anim_camera_track(target.native_id(), eye_offset, move_eye));
}
inline Animation CameraPath(const Mobject& path, Vec3 target, bool look_ahead = true) {
    path.validate(); return Animation(path.native_scene(), anim_anim_camera_path(path.native_id(), target, look_ahead));
}
inline Animation Flip3D(const Mobject& m, Vec3 axis = v3(0, 1), float turns = 1.0f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_flip_3d(m.native_id(), axis, turns));
}
inline Animation FlipReplace3D(const Mobject& from, const Mobject& to, Vec3 axis = v3(0, 1)) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_flip_replace_3d(from.native_id(), to.native_id(), axis));
}
inline Animation TumbleIn(const Mobject& m, Vec3 offset, float spin = ANIM_TAU, Vec3 axis = v3(0, 1)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_tumble_in(m.native_id(), offset, spin, axis));
}
inline Animation TumbleOut(const Mobject& m, Vec3 offset, float spin = ANIM_TAU, Vec3 axis = v3(0, 1)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_tumble_out(m.native_id(), offset, spin, axis));
}
inline Animation Explode3D(const Mobject& m, float radius = 1.0f, float spin = ANIM_TAU) {
    m.validate(); return Animation(m.native_scene(), anim_anim_explode_3d(m.native_id(), radius, spin));
}
inline Animation Swirl3D(const Mobject& m, float twist = ANIM_TAU, Vec3 axis = v3(0, 0, 1)) {
    m.validate(); return Animation(m.native_scene(), anim_anim_swirl_3d(m.native_id(), twist, axis));
}
inline Animation RotateAround(const Mobject& m, Vec3 pivot, float angle, Vec3 axis = v3(0, 0, 1), bool spin_self = false) {
    m.validate(); return Animation(m.native_scene(), anim_anim_rotate_around(m.native_id(), pivot, angle, axis, spin_self));
}
inline Animation PulseGlow(const Mobject& m, float glow = 1.0f, float scale = 1.1f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_pulse_glow(m.native_id(), glow, scale));
}
inline Animation SpringMove(const Mobject& m, Vec3 destination, float damping = 0.6f, float frequency = 5.0f) {
    m.validate(); return Animation(m.native_scene(), anim_anim_spring_move(m.native_id(), destination, damping, frequency));
}
inline Animation Restore(const Mobject& m) { m.validate(); return Animation(m.native_scene(), anim_anim_restore(m.native_id())); }
inline Animation Blink(const Mobject& m, uint32_t count = 3) { m.validate(); return Animation(m.native_scene(), anim_anim_blink(m.native_id(), count)); }
inline Animation Swap(const Mobject& a, const Mobject& b, float arc = 0.5f) {
    a.validate(); b.validate();
    if (a.native_scene() != b.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(a.native_scene(), anim_anim_swap(a.native_id(), b.native_id(), arc));
}
inline Animation FadeTransform(const Mobject& from, const Mobject& to) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_fade_transform(from.native_id(), to.native_id()));
}
inline Animation CounterclockwiseTransform(const Mobject& from, const Mobject& to, float arc = ANIM_PI) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: objects belong to different scenes");
    return Animation(from.native_scene(), anim_anim_counterclockwise_transform(from.native_id(), to.native_id(), arc));
}
inline Animation ApplyMatrix(const Mobject& m, const std::array<float, 16>& matrix) {
    m.validate(); return Animation(m.native_scene(), anim_anim_apply_matrix(m.native_id(), matrix.data()));
}
inline Animation ApplyMatrix2D(const Mobject& m, const std::array<float, 9>& matrix) {
    m.validate(); return Animation(m.native_scene(), anim_anim_apply_matrix3(m.native_id(), matrix.data()));
}
inline Animation CustomAnimation(const Mobject& m, AnimCustomAnimFn fn, void *user = nullptr) {
    m.validate(); return Animation(m.native_scene(), anim_anim_custom(m.native_id(), fn, user));
}
inline Animation Homotopy(const Mobject& m, AnimHomotopyFn fn, void *user = nullptr) {
    m.validate(); return Animation(m.native_scene(), anim_anim_homotopy(m.native_id(), fn, user));
}
inline Animation ApplyWarp(const Mobject& m, AnimWarpFn fn, void *user = nullptr) {
    m.validate(); return Animation(m.native_scene(), anim_anim_apply_warp(m.native_id(), fn, user));
}
inline Animation Transform(const Mobject& from, const Mobject& to) {
    from.validate(); to.validate();
    if (from.native_scene() != to.native_scene()) throw std::logic_error("mu_anim: transform objects must belong to the same scene");
    return Animation(from.native_scene(), anim_anim_transform(from.native_id(), to.native_id()));
}

// Manim-like target animation syntax: scene.play(1, ball.animate().shift(...)).
class Animator {
public:
    explicit Animator(Mobject object) : object_(object) {}
    Animation shift(Vec3 delta) const { return Shift(object_, delta); }
    Animation move_to(Vec3 point) const { return MoveTo(object_, point); }
    Animation scale(float factor) const { return Scale(object_, factor); }
    Animation rotate(float radians, Vec3 axis = v3(0, 0, 1)) const { return Rotate(object_, radians, axis); }
    Animation set_color(Color color) const { return Animation(object_.scene_, anim_anim_set_color(object_.id_, color)); }
    Animation set_opacity(float value) const { return Animation(object_.scene_, anim_anim_set_opacity(object_.id_, value)); }
private:
    Mobject object_;
};

inline Animator Mobject::animate() const { require(); return Animator(*this); }

class Tracker {
public:
    float value() const { return anim_tracker_get(scene_, id_); }
    void set(float value) const { anim_tracker_set(scene_, id_, value); }
    AnimTrackerId native_id() const { return id_; }
    Animation animate_to(float value) const { return Animation::from_native(scene_, anim_anim_tracker_to(id_, value)); }
private:
    friend class Scene;
    Tracker(AnimScene *scene, AnimTrackerId id) : scene_(scene), id_(id) {}
    AnimScene *scene_;
    AnimTrackerId id_;
};

class Scene {
public:
    explicit Scene(uint32_t width = ANIM_FRAME_PX_W, uint32_t height = ANIM_FRAME_PX_H,
                   const char *title = "mu_anim", bool headless = true, bool validate = false)
        : context_(anim_context_create(width, height, title, headless, validate)),
          scene_(anim_scene_create()), timeline_(anim_timeline_create()),
          opts_(anim_render_opts_default(width, height)) {
        if (!context_ || !scene_ || !timeline_) {
            if (timeline_) anim_timeline_destroy(timeline_);
            if (scene_) anim_scene_destroy(scene_);
            if (context_) anim_context_destroy(context_);
            context_ = nullptr; scene_ = nullptr; timeline_ = nullptr;
            const char *error = anim_last_error();
            throw std::runtime_error(error && *error ? error : "mu_anim: failed to create scene/context");
        }
    }

    ~Scene() {
        if (timeline_) anim_timeline_destroy(timeline_);
        if (scene_) anim_scene_destroy(scene_);
        if (context_) anim_context_destroy(context_);
    }
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    Scene(Scene&&) = delete;
    Scene& operator=(Scene&&) = delete;

    Mobject circle(float radius = 1.0f) { return make(anim_circle(scene_, radius)); }
    Mobject square(float side = 2.0f) { return make(anim_square(scene_, side)); }
    Mobject rect(float width, float height) { return make(anim_rect(scene_, width, height)); }
    Mobject dot(Vec3 point = v3(0, 0), float radius = 0.08f) { return make(anim_dot(scene_, point, radius)); }
    Mobject line(Vec3 from, Vec3 to) { return make(anim_line(scene_, from, to)); }
    Mobject vmobject() { return make(anim_vmob_create(scene_)); }
    Mobject dashed_line(Vec3 from, Vec3 to, float dash, float gap) {
        return make(anim_dashed_line(scene_, from, to, dash, gap));
    }
    Mobject arrow(Vec3 from, Vec3 to, float tip = 0.18f, float width = 0.12f) {
        return make(anim_arrow(scene_, from, to, tip, width));
    }
    Mobject double_arrow(Vec3 from, Vec3 to, float tip = 0.18f, float width = 0.12f) {
        return make(anim_double_arrow(scene_, from, to, tip, width));
    }
    Mobject vector(Vec3 direction) { return make(anim_vector(scene_, direction)); }
    Mobject arc(float radius, float start, float angle) { return make(anim_arc(scene_, radius, start, angle)); }
    Mobject cubic_bezier(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3) {
        return make(anim_cubic_bezier(scene_, p0, p1, p2, p3));
    }
    Mobject arc_between(Vec3 a, Vec3 b, float angle) { return make(anim_arc_between_points(scene_, a, b, angle)); }
    Mobject annulus(float inner, float outer) { return make(anim_annulus(scene_, inner, outer)); }
    Mobject ellipse(float width, float height) { return make(anim_ellipse(scene_, width, height)); }
    Mobject rounded_rect(float width, float height, float radius) {
        return make(anim_rounded_rect(scene_, width, height, radius));
    }
    Mobject regular_polygon(uint32_t sides, float radius) { return make(anim_regular_polygon(scene_, sides, radius)); }
    Mobject star(uint32_t points, float outer, float inner) { return make(anim_star(scene_, points, outer, inner)); }
    Mobject polygon(const std::vector<Vec3>& points) {
        return make(anim_polygon(scene_, points.data(), static_cast<uint32_t>(points.size())));
    }
    Mobject rounded_polygon(const std::vector<Vec3>& points, float radius) {
        return make(anim_rounded_polygon(scene_, points.data(), static_cast<uint32_t>(points.size()), radius));
    }
    Mobject elbow(float width = 0.5f, float angle = ANIM_PI / 2.0f) { return make(anim_elbow(scene_, width, angle)); }
    Mobject curved_arrow(Vec3 start, Vec3 end, float angle, float tip = 0.18f) {
        return make(anim_curved_arrow(scene_, start, end, angle, tip));
    }
    Mobject curved_double_arrow(Vec3 start, Vec3 end, float angle, float tip = 0.18f) {
        return make(anim_curved_double_arrow(scene_, start, end, angle, tip));
    }
    Mobject labeled_dot(const char *label, float radius = 0.2f, Color bg = hex(0x1E293B), Color fg = hex(0xFFFFFF), const char *font = nullptr) {
        return make(anim_labeled_dot(scene_, label, font, radius, bg, fg));
    }
    Mobject callout(Vec3 target, Vec3 center, const char *label, Color accent = hex(0x38BDF8), const char *font = nullptr) {
        return make(anim_callout(scene_, target, center, label, font, accent));
    }
    Mobject dimension_line(Vec3 a, Vec3 b, float offset, const char *label, Color color = hex(0xFFFFFF), const char *font = nullptr) {
        return make(anim_dimension_line(scene_, a, b, offset, label, font, color));
    }
    Mobject cutout(const Mobject& outer, const std::vector<Mobject>& holes) {
        check(outer); std::vector<AnimId> ids; ids.reserve(holes.size());
        for (const auto& hole : holes) { check(hole); ids.push_back(hole.id_); }
        return make(anim_cutout(scene_, outer.id_, ids.data(), static_cast<uint32_t>(ids.size())));
    }
    Mobject dashed_vmobject(const Mobject& source, uint32_t dashes, float ratio = 0.5f) {
        check(source); return make(anim_dashed_vmobject(scene_, source.id_, dashes, ratio));
    }
    Mobject arc_polygon(const std::vector<Vec3>& points, const std::vector<float>& angles) {
        if (points.size() != angles.size()) throw std::invalid_argument("mu_anim: arc polygon angles must match points");
        return make(anim_arc_polygon(scene_, points.data(), angles.data(), static_cast<uint32_t>(points.size())));
    }
    Mobject brace(const Mobject& target, Vec3 direction, float buffer = 0.1f) {
        check(target); return make(anim_brace(scene_, target.id_, direction, buffer));
    }
    Mobject sector(float inner, float outer, float start, float angle) {
        return make(anim_sector(scene_, inner, outer, start, angle));
    }
    Mobject angle(Vec3 a, Vec3 vertex, Vec3 b, float radius = 0.35f) {
        return make(anim_angle(scene_, a, vertex, b, radius));
    }
    Mobject right_angle(Vec3 a, Vec3 vertex, Vec3 b, float length = 0.25f) {
        return make(anim_right_angle(scene_, a, vertex, b, length));
    }
    Mobject surrounding_rect(const Mobject& target, float buffer = 0.1f, float corner = 0.0f) {
        check(target); return make(anim_surrounding_rect(scene_, target.id_, buffer, corner));
    }
    Mobject background_rect(const Mobject& target, float buffer, Color color) {
        check(target); return make(anim_background_rect(scene_, target.id_, buffer, color));
    }
    Mobject underline(const Mobject& target, float buffer = 0.1f) {
        check(target); return make(anim_underline(scene_, target.id_, buffer));
    }
    Mobject cross(const Mobject& target, float stroke = 3.0f) {
        check(target); return make(anim_cross(scene_, target.id_, stroke));
    }
    Mobject traced_path(const Mobject& target, Color color, float stroke = 2.0f, uint32_t max_points = 512) {
        check(target); return make(anim_traced_path(scene_, target.id_, color, stroke, max_points));
    }
    Mobject boolean_op(const Mobject& a, const Mobject& b, AnimBoolOp op) {
        check(a); check(b); return make(anim_bool_op(scene_, a.id_, b.id_, op));
    }
    Mobject convex_hull(const std::vector<Vec3>& points) {
        return make(anim_convex_hull(scene_, points.data(), static_cast<uint32_t>(points.size())));
    }
    Mobject voronoi(const std::vector<Vec3>& sites, Vec3 low, Vec3 high,
                    const std::vector<Color>& colors = {}) {
        const AnimColor *palette = colors.empty() ? nullptr : colors.data();
        return make(anim_voronoi(scene_, sites.data(), static_cast<uint32_t>(sites.size()), low, high, palette));
    }
    Mobject number_line(float min, float max, float step = 1.0f, float length = 8.0f, bool ticks = true) {
        return make(anim_number_line(scene_, min, max, step, length, ticks));
    }
    Mobject axes(const AnimAxesDesc& desc) { return make(anim_axes(scene_, &desc)); }
    Mobject complex_plane(float re_min, float re_max, float re_step, float im_min, float im_max,
                          float im_step, float width = 8.0f, float height = 4.5f,
                          bool labels = true, const char *font = nullptr) {
        return make(anim_complex_plane(scene_, re_min, re_max, re_step, im_min, im_max, im_step, width, height, labels, font));
    }
    Vec3 complex_point(const Mobject& plane, float re, float im) const {
        check(plane); return anim_complex_c2p(scene_, plane.id_, re, im);
    }
    Mobject number_plane(float x_min, float x_max, float x_step, float y_min, float y_max,
                         float y_step, float width = 8.0f, float height = 4.5f, bool subgrid = true) {
        return make(anim_number_plane(scene_, x_min, x_max, x_step, y_min, y_max, y_step, width, height, subgrid));
    }
    Mobject polar_plane(float max_radius, float radius_step, uint32_t divisions, float size) {
        return make(anim_polar_plane(scene_, max_radius, radius_step, divisions, size));
    }
    Vec3 axes_point(const Mobject& axes, float x, float y) const {
        check(axes); return anim_axes_c2p(scene_, axes.id_, x, y);
    }
    Mobject plot(const Mobject& axes, AnimScalarFn fn, float x_min, float x_max,
                 uint32_t samples = 128, void *user = nullptr) {
        check(axes); return make(anim_plot(scene_, axes.id_, fn, x_min, x_max, samples, user));
    }
    Mobject implicit_plot(const Mobject& axes, AnimImplicitFn fn, float x_min, float x_max,
                          float y_min, float y_max, uint32_t nx = 96, uint32_t ny = 64, void *user = nullptr) {
        check(axes); return make(anim_implicit_plot(scene_, axes.id_, fn, x_min, x_max, y_min, y_max, nx, ny, user));
    }
    Mobject contour_plot(const Mobject& axes, AnimImplicitFn fn, float x_min, float x_max,
                         float y_min, float y_max, uint32_t nx, uint32_t ny,
                         const std::vector<float>& levels, Color low, Color high, void *user = nullptr) {
        check(axes); return make(anim_contour_plot(scene_, axes.id_, fn, x_min, x_max, y_min, y_max,
            nx, ny, levels.data(), static_cast<uint32_t>(levels.size()), low, high, user));
    }
    Mobject tangent_line(const Mobject& curve, float alpha, float length) {
        check(curve); return make(anim_tangent_line(scene_, curve.id_, alpha, length));
    }
    Mobject secant_slope(const Mobject& axes, AnimScalarFn fn, float x, float dx, float line_length,
                         Color secant, Color dx_color, Color dy_color, void *user = nullptr) {
        check(axes); return make(anim_secant_slope_group(scene_, axes.id_, fn, x, dx, line_length,
            user, secant, dx_color, dy_color));
    }
    Mobject area_under_curve(const Mobject& axes, AnimScalarFn fn, float x_min, float x_max,
                             uint32_t samples = 128, void *user = nullptr) {
        check(axes); return make(anim_area_under_curve(scene_, axes.id_, fn, x_min, x_max, samples, user));
    }
    Mobject riemann_rectangles(const Mobject& axes, AnimScalarFn fn, float x_min, float x_max,
                               float dx, Color left, Color right, void *user = nullptr) {
        check(axes); return make(anim_riemann_rectangles(scene_, axes.id_, fn, x_min, x_max, dx, user, left, right));
    }
    Mobject vector_field(const Mobject& axes, AnimFieldFn fn, float x_step = 0.5f, float y_step = 0.5f,
                         float max_arrow = 0.3f, void *user = nullptr) {
        check(axes); return make(anim_vector_field(scene_, axes.id_, fn, x_step, y_step, max_arrow, user));
    }
    Mobject stream_lines(const Mobject& axes, AnimFieldFn fn, float x_min, float x_max, float y_min, float y_max,
                         float x_step = 0.3f, float y_step = 0.3f, uint32_t max_steps = 256, void *user = nullptr) {
        check(axes); return make(anim_stream_lines(scene_, axes.id_, fn, x_min, x_max, y_min, y_max, x_step, y_step, max_steps, user));
    }
    Mobject animated_stream_lines(const Mobject& axes, AnimFieldFn fn, float x_min, float x_max,
                                  float y_min, float y_max, float x_step = 0.3f, float y_step = 0.3f,
                                  uint32_t max_steps = 256, float speed = 1.0f, void *user = nullptr) {
        check(axes); return make(anim_animated_stream_lines(scene_, axes.id_, fn, x_min, x_max, y_min, y_max,
            x_step, y_step, max_steps, speed, user));
    }
    Mobject polar_plot(const Mobject& plane, AnimScalarFn fn, float theta_min, float theta_max,
                       uint32_t samples = 128, void *user = nullptr) {
        check(plane); return make(anim_plot_polar(scene_, plane.id_, fn, theta_min, theta_max, samples, user));
    }
    Mobject scatter(const Mobject& axes, const std::vector<float>& xs, const std::vector<float>& ys,
                    const std::vector<float>& radii = {}, const std::vector<Color>& colors = {}, float radius = 0.06f) {
        check(axes);
        if (xs.size() != ys.size()) throw std::invalid_argument("mu_anim: scatter x/y counts must match");
        if (!radii.empty() && radii.size() != xs.size()) throw std::invalid_argument("mu_anim: scatter radii count must match points");
        if (!colors.empty() && colors.size() != xs.size()) throw std::invalid_argument("mu_anim: scatter colors count must match points");
        return make(anim_scatter_plot(scene_, axes.id_, xs.data(), ys.data(),
            radii.empty() ? nullptr : radii.data(), colors.empty() ? nullptr : colors.data(),
            static_cast<uint32_t>(xs.size()), radius));
    }
    Mobject bar_plot(const Mobject& axes, const std::vector<float>& values, uint32_t series = 1,
                     bool stacked = false, const std::vector<Color>& colors = {}, float group_width = 0.8f) {
        check(axes); return make(anim_bar_plot(scene_, axes.id_, values.data(),
            static_cast<uint32_t>(values.size()), series, stacked, colors.empty() ? nullptr : colors.data(), group_width));
    }
    Mobject heatmap(const Mobject& axes, const std::vector<float>& values, uint32_t cols, uint32_t rows,
                    float min, float max, Color low, Color mid, Color high) {
        check(axes);
        if (values.size() != static_cast<size_t>(cols) * rows) throw std::invalid_argument("mu_anim: heatmap data size must equal cols * rows");
        return make(anim_heatmap(scene_, axes.id_, values.data(), cols, rows, min, max, low, mid, high));
    }
    Mobject box_plot(const Mobject& axes, const std::vector<AnimBoxStats>& values, float width = 0.6f,
                     const std::vector<Color>& colors = {}) {
        check(axes); return make(anim_box_plot(scene_, axes.id_, values.data(), static_cast<uint32_t>(values.size()),
            width, colors.empty() ? nullptr : colors.data()));
    }
    Mobject matrix(const std::vector<float>& values, uint32_t rows, uint32_t cols,
                   uint32_t decimals = 2, float cell_height = 0.45f, const char *font = nullptr) {
        if (values.size() != static_cast<size_t>(rows) * cols) throw std::invalid_argument("mu_anim: matrix data size must equal rows * cols");
        return make(anim_matrix(scene_, values.data(), rows, cols, decimals, font, cell_height));
    }
    Mobject variable(const char *label, const Tracker& tracker, uint32_t decimals = 2,
                     float height = 0.4f, const char *font = nullptr) {
        return make(anim_variable(scene_, label, tracker.native_id(), decimals, font, height));
    }
    Mobject table_cell(const Mobject& table, uint32_t row, uint32_t col) const {
        check(table); return Mobject(scene_, anim_table_cell(scene_, table.id_, row, col));
    }
    Mobject graph_network(const std::vector<Vec3>& positions, const std::vector<const char *>& labels,
                          const std::vector<uint32_t>& from, const std::vector<uint32_t>& to,
                          bool directed = false, const char *font = nullptr) {
        if (positions.size() != labels.size() || from.size() != to.size())
            throw std::invalid_argument("mu_anim: graph node or edge arrays have mismatched sizes");
        return make(anim_graph_network(scene_, static_cast<uint32_t>(labels.size()), positions.data(), labels.data(),
            static_cast<uint32_t>(from.size()), from.data(), to.data(), directed, font));
    }
    Mobject graph_with_layout(const std::vector<const char *>& labels, const std::vector<uint32_t>& from,
                              const std::vector<uint32_t>& to, AnimGraphLayoutKind layout = ANIM_GRAPH_LAYOUT_CIRCULAR,
                              float width = 6.0f, float height = 4.0f, bool directed = false, const char *font = nullptr) {
        if (from.size() != to.size()) throw std::invalid_argument("mu_anim: graph edge arrays have mismatched sizes");
        return make(anim_graph_with_layout(scene_, static_cast<uint32_t>(labels.size()), labels.data(),
            static_cast<uint32_t>(from.size()), from.data(), to.data(), directed, layout, width, height, font));
    }
    Mobject table(const std::vector<const char *>& cells, uint32_t rows, uint32_t cols,
                  float cell_height = 0.35f, bool header = false, const char *font = nullptr) {
        if (cells.size() != static_cast<size_t>(rows) * cols) throw std::invalid_argument("mu_anim: table data size must equal rows * cols");
        return make(anim_table(scene_, cells.data(), rows, cols, font, cell_height, header));
    }
    Mobject code_highlight(const Mobject& code_block, uint32_t line, Color color) {
        check(code_block); return make(anim_code_highlight_line(scene_, code_block.id_, line, color));
    }
    Mobject graph_array(const std::vector<const char *>& labels, float cell_width = 0.7f, float cell_height = 0.6f,
                        bool indices = true) {
        return make(anim_cs_array(scene_, labels.data(), static_cast<uint32_t>(labels.size()), cell_width, cell_height, indices, nullptr, nullptr));
    }
    Mobject linked_list(const std::vector<const char *>& labels, float node_width = 0.9f, float node_height = 0.6f,
                        float spacing = 0.7f) {
        return make(anim_cs_linked_list(scene_, labels.data(), static_cast<uint32_t>(labels.size()), node_width, node_height, spacing, nullptr, nullptr));
    }
    Mobject stack_queue(const std::vector<const char *>& labels, bool queue = false,
                        float item_width = 0.8f, float item_height = 0.5f) {
        return make(anim_cs_stack_queue(scene_, labels.data(), static_cast<uint32_t>(labels.size()), queue, item_width, item_height, nullptr));
    }
    Mobject binary_tree(const std::vector<const char *>& labels, float level_gap = 1.0f,
                        float root_spread = 3.0f, float radius = 0.25f) {
        return make(anim_cs_binary_tree(scene_, labels.data(), static_cast<uint32_t>(labels.size()), level_gap, root_spread, radius, nullptr, nullptr));
    }
    Mobject finite_state_machine(const std::vector<Vec3>& positions, const std::vector<const char *>& labels,
                                 const std::vector<bool>& accepting, uint32_t start,
                                 const std::vector<uint32_t>& from, const std::vector<uint32_t>& to,
                                 const std::vector<const char *>& edge_labels = {}, float radius = 0.35f) {
        if (positions.size() != labels.size() || positions.size() != accepting.size() || from.size() != to.size() ||
            (!edge_labels.empty() && edge_labels.size() != from.size()))
            throw std::invalid_argument("mu_anim: FSM node and edge arrays have mismatched sizes");
        std::unique_ptr<bool[]> accept_data(new bool[accepting.size()]);
        for (size_t i = 0; i < accepting.size(); ++i) accept_data[i] = accepting[i];
        return make(anim_cs_fsm(scene_, static_cast<uint32_t>(positions.size()), positions.data(), labels.data(),
            accept_data.get(), start, static_cast<uint32_t>(from.size()), from.data(), to.data(),
            edge_labels.empty() ? nullptr : edge_labels.data(), radius, nullptr));
    }
    Mobject bit_register(uint64_t value, uint32_t bits, float bit_width = 0.45f, bool indices = true) {
        return make(anim_cs_bit_register(scene_, value, bits, bit_width, indices, nullptr, nullptr));
    }
    Mobject cs_bar_chart(const std::vector<float>& values, const std::vector<const char *>& labels = {},
                         float width = 7.0f, float height = 4.0f, Color low = hex(0x38BDF8), Color high = hex(0xF472B6)) {
        if (!labels.empty() && labels.size() != values.size()) throw std::invalid_argument("mu_anim: chart labels must match values");
        return make(anim_cs_bar_chart(scene_, values.data(), labels.empty() ? nullptr : labels.data(),
            static_cast<uint32_t>(values.size()), width, height, low, high, nullptr, nullptr));
    }
    Mobject image(const char *path, float height = 4.0f) { return make(anim_image(scene_, path, height)); }
    Mobject svg(const char *path, float height = 4.0f) { return make(anim_svg_from_file(scene_, path, height)); }
    Mobject text(const char *utf8, float height = 0.5f, const char *font = nullptr) {
        return make(anim_text(scene_, font, utf8, height));
    }
    Mobject tex(const char *expression, float height = 0.6f, AnimTexBackend backend = ANIM_TEX_AUTO) {
        return make(anim_tex(scene_, backend, expression, height));
    }
    Mobject markup(const char *utf8, float height = 0.5f, const char *font = nullptr) {
        return make(anim_markup(scene_, font, utf8, height));
    }
    Mobject paragraph(const char *utf8, float line_height = 0.4f, float spacing = 0.1f,
                      AnimAlign align = ANIM_ALIGN_LEFT, const char *font = nullptr) {
        return make(anim_paragraph(scene_, font, utf8, line_height, spacing, align));
    }
    Mobject code(const char *source, float height = 0.3f, bool line_numbers = true, const char *font = nullptr) {
        return make(anim_code(scene_, font, source, height, line_numbers));
    }
    Mobject integer(int value, float height = 0.5f, const char *font = nullptr) {
        return make(anim_integer(scene_, value, font, height));
    }
    Mobject decimal(float value, uint32_t places = 2, float height = 0.5f, const char *font = nullptr) {
        return make(anim_decimal_number(scene_, value, places, font, height));
    }
    Mobject axes3d(float x = 4.0f, float y = 4.0f, float z = 4.0f) {
        return make(anim_axes3d(scene_, x, y, z));
    }
    Mobject sphere(float radius = 1.0f, uint32_t u = 24, uint32_t v = 16) {
        return make(anim_sphere(scene_, radius, u, v));
    }
    Mobject parametric_curve(AnimParamFn fn, float t_min, float t_max, uint32_t samples = 128, void *user = nullptr) {
        return make(anim_parametric_curve(scene_, fn, t_min, t_max, samples, user));
    }
    Mobject surface(AnimSurfaceFn fn, float u_min, float u_max, float v_min, float v_max,
                    uint32_t u_steps = 32, uint32_t v_steps = 24, void *user = nullptr,
                    AnimSurfaceColorFn color_fn = nullptr) {
        return make(anim_surface3d(scene_, fn, color_fn, u_min, u_max, v_min, v_max, u_steps, v_steps, user));
    }
    Mobject surface_of_revolution(AnimParamFn profile, float t_min, float t_max, float theta_max = ANIM_TAU,
                                  uint32_t t_steps = 64, uint32_t theta_steps = 32, void *user = nullptr) {
        return make(anim_surface_of_revolution(scene_, profile, t_min, t_max, theta_max, t_steps, theta_steps, user));
    }
    Mobject extrude(const Mobject& profile, float depth, Color side = hex(0x64748B)) {
        check(profile); return make(anim_extrude_vmob(scene_, profile.id_, depth, side));
    }
    Mobject frustum(float fov, float aspect, float near_z, float far_z, Vec3 pos, Vec3 target) {
        return make(anim_frustum3d(scene_, fov, aspect, near_z, far_z, pos, target));
    }
    Mobject pixel_grid(uint32_t cols, uint32_t rows, float cell_size, bool centers = true) {
        return make(anim_pixel_grid(scene_, cols, rows, cell_size, centers, nullptr));
    }
    Mobject pixel_array(const uint8_t *rgba, uint32_t width, uint32_t height, float world_height) {
        return make(anim_pixel_array(scene_, rgba, width, height, world_height));
    }
    Mobject pixel_array_grid(const std::vector<Color>& pixels, uint32_t cols, uint32_t rows,
                             float cell_size = 0.1f, float gap = 0.0f) {
        if (pixels.size() != static_cast<size_t>(cols) * rows) throw std::invalid_argument("mu_anim: pixel data size must equal cols * rows");
        return make(anim_pixel_array_grid(scene_, pixels.data(), cols, rows, cell_size, gap));
    }
    Mobject vector_field3d(AnimFieldFn fn, Vec3 low, Vec3 high, uint32_t nx, uint32_t ny, uint32_t nz,
                           float max_length, Color c0, Color c1, void *user = nullptr) {
        return make(anim_vector_field3d(scene_, fn, low, high, nx, ny, nz, max_length, c0, c1, user));
    }
    Mobject stream_lines3d(AnimFieldFn fn, Vec3 low, Vec3 high, uint32_t nx, uint32_t ny, uint32_t nz,
                           float dt, uint32_t max_steps, Color c0, Color c1, void *user = nullptr) {
        return make(anim_stream_lines3d(scene_, fn, low, high, nx, ny, nz, dt, max_steps, c0, c1, user));
    }
    Mobject image_memory(const void *bytes, size_t length, float world_height) {
        return make(anim_image_from_memory(scene_, bytes, length, world_height));
    }
    Mobject svg_memory(const char *source, size_t length, float world_height) {
        return make(anim_svg_from_memory(scene_, source, length, world_height));
    }
    Mobject tex_parts(AnimTexBackend backend, const std::vector<const char *>& parts, float height = 0.6f) {
        return make(anim_tex_parts(scene_, backend, parts.data(), static_cast<uint32_t>(parts.size()), height));
    }
    Mobject tex_align(AnimTexBackend backend, const std::vector<const char *>& lines,
                      float line_height = 0.6f, float spacing = 0.2f) {
        return make(anim_tex_align(scene_, backend, lines.data(), static_cast<uint32_t>(lines.size()), line_height, spacing));
    }
    Mobject tex_diff(AnimTexBackend backend, const std::vector<const char *>& a,
                     const std::vector<const char *>& b, float height, Color removed, Color added) {
        AnimId eq_a{}, eq_b{};
        AnimId result = anim_tex_diff(scene_, backend, a.data(), static_cast<uint32_t>(a.size()),
            b.data(), static_cast<uint32_t>(b.size()), height, removed, added, &eq_a, &eq_b);
        return make(result);
    }
    void image_lit(const Mobject& image, bool lit = true, bool recursive = true) {
        check(image); anim_image_set_lit(scene_, image.id_, lit, recursive);
    }
    Mobject torus(float major = 1.2f, float minor = 0.35f, uint32_t u = 32, uint32_t v = 16) {
        return make(anim_torus(scene_, major, minor, u, v));
    }
    Mobject cube(float side = 2.0f) { return make(anim_cube(scene_, side)); }
    Mobject prism(Vec3 dimensions) { return make(anim_prism(scene_, dimensions)); }
    Mobject cylinder(float radius = 0.5f, float height = 2.0f, uint32_t slices = 24) {
        return make(anim_cylinder(scene_, radius, height, slices));
    }
    Mobject cone(float radius = 0.5f, float height = 2.0f, uint32_t slices = 24) {
        return make(anim_cone(scene_, radius, height, slices));
    }
    Mobject polyhedron(AnimPolyhedronKind kind, float radius = 1.0f) {
        return make(anim_polyhedron(scene_, kind, radius));
    }
    Mobject line3d(Vec3 from, Vec3 to, float radius = 0.02f, uint32_t slices = 8) {
        return make(anim_line3d(scene_, from, to, radius, slices));
    }
    Mobject arrow3d(Vec3 from, Vec3 to, float shaft = 0.02f, float tip = 0.06f,
                    float tip_length = 0.2f, uint32_t slices = 8) {
        return make(anim_arrow3d(scene_, from, to, shaft, tip, tip_length, slices));
    }
    Mobject dot3d(Vec3 point, float radius = 0.08f) { return make(anim_dot3d(scene_, point, radius)); }
    Mobject particle_system(uint32_t count, Vec3 origin, Vec3 vel_min, Vec3 vel_max, Vec3 gravity,
                            float lifetime, Color start, Color end, float radius = 0.05f) {
        return make(anim_particle_system(scene_, count, origin, vel_min, vel_max, gravity, lifetime, start, end, radius));
    }
    Mobject spring(Vec3 a, Vec3 b, uint32_t coils = 12, float width = 0.08f) {
        return make(anim_phys_spring(scene_, a, b, coils, width));
    }
    Mobject trajectory(const std::vector<float>& initial, float t0, float t1, uint32_t steps,
                       AnimOdeFn ode, AnimOdeProjFn project, void *user = nullptr) {
        return make(anim_phys_trajectory(scene_, initial.data(), static_cast<uint32_t>(initial.size()),
            t0, t1, steps, ode, project, user));
    }
    Mobject pendulum(Vec3 pivot, float length, float angle, float bob_radius = 0.12f) {
        return make(anim_phys_pendulum(scene_, pivot, length, angle, bob_radius));
    }
    Mobject wave(Vec3 a, Vec3 b, float amplitude, float cycles = 2.0f, float phase = 0.0f, uint32_t samples = 128) {
        return make(anim_phys_wave(scene_, a, b, amplitude, cycles, phase, samples));
    }
    Tracker tracker(float initial = 0.0f) { return Tracker(scene_, anim_tracker_create(scene_, initial)); }
    float tracker_value(const Tracker& value) const { return value.value(); }
    void fixed_step(float seconds) { anim_scene_set_fixed_step(scene_, seconds); }
    float fixed_step() const { return anim_scene_fixed_step(scene_); }
    void evaluate_updaters(float dt) { anim_eval_updaters(scene_, dt); }
    void step_updaters(float total, float max_substep = 1.0f / 60.0f) { anim_scene_step_updaters(scene_, total, max_substep); }
    void set_decimal(const Mobject& number, float value) { check(number); anim_decimal_number_set(scene_, number.id_, value); }
    void set_heatmap(const Mobject& map, const std::vector<float>& values, uint32_t cols, uint32_t rows,
                     float min, float max, Color low, Color mid, Color high) {
        check(map);
        if (values.size() != static_cast<size_t>(cols) * rows) throw std::invalid_argument("mu_anim: heatmap data size must equal cols * rows");
        anim_heatmap_set(scene_, map.id_, values.data(), cols, rows, min, max, low, mid, high);
    }
    void set_spring(const Mobject& item, Vec3 a, Vec3 b, uint32_t coils = 12, float width = 0.08f) {
        check(item); anim_phys_spring_set(scene_, item.id_, a, b, coils, width);
    }
    void set_pendulum(const Mobject& item, Vec3 pivot, float length, float angle) {
        check(item); anim_phys_pendulum_set(scene_, item.id_, pivot, length, angle);
    }
    void set_wave(const Mobject& item, Vec3 a, Vec3 b, float amplitude, float cycles, float phase, uint32_t samples) {
        check(item); anim_phys_wave_set(scene_, item.id_, a, b, amplitude, cycles, phase, samples);
    }
    Mobject charge(Vec3 pos, float radius = 0.2f, int sign = 1) {
        return make(anim_phys_charge(scene_, pos, radius, sign));
    }
    Mobject field_lines(const std::vector<Vec3>& positions, const std::vector<float>& strengths,
                        Vec3 low, Vec3 high, uint32_t lines_per_charge = 12) {
        if (positions.size() != strengths.size()) throw std::invalid_argument("mu_anim: charge position/strength counts must match");
        return make(anim_phys_field_lines(scene_, positions.data(), strengths.data(),
            static_cast<uint32_t>(positions.size()), low, high, lines_per_charge));
    }
    Mobject lens(Vec3 center, float height, float thickness, bool diverging = false) {
        return make(anim_phys_lens(scene_, center, height, thickness, diverging));
    }
    Mobject ray_bundle(Vec3 center, float focal_length, float lens_height, const std::vector<float>& offsets,
                       float x_start, float x_end) {
        return make(anim_phys_ray_bundle(scene_, center, focal_length, lens_height, offsets.data(),
            static_cast<uint32_t>(offsets.size()), x_start, x_end));
    }
    Mobject free_body(Vec3 center, float width, float height, const std::vector<Vec3>& forces,
                      const std::vector<const char *>& labels, const std::vector<Color>& colors = {}, const char *font = nullptr) {
        if (forces.size() != labels.size() || (!colors.empty() && colors.size() != forces.size()))
            throw std::invalid_argument("mu_anim: free-body data counts must match");
        return make(anim_phys_free_body(scene_, center, width, height, forces.data(), labels.data(),
            colors.empty() ? nullptr : colors.data(), static_cast<uint32_t>(forces.size()), font));
    }
    Mobject logic_gate(AnimLogicGateKind kind, Vec3 pos, float scale = 1.0f, const char *label = nullptr) {
        return make(anim_cs_logic_gate(scene_, kind, pos, scale, label, nullptr));
    }
    Mobject neural_net(const std::vector<uint32_t>& layers, float width, float height, float node_radius = 0.08f,
                       Color input = hex(0x38BDF8), Color output = hex(0xF472B6)) {
        return make(anim_cs_neural_net(scene_, layers.data(), static_cast<uint32_t>(layers.size()), width, height, node_radius, input, output));
    }
    Mobject group(std::initializer_list<Mobject> objects) {
        std::array<AnimId, 128> ids{};
        if (objects.size() > ids.size()) throw std::length_error("mu_anim: group supports at most 128 objects");
        uint32_t count = 0;
        for (const auto& object : objects) { check(object); ids[count++] = object.id_; }
        return make(anim_group(scene_, ids.data(), count));
    }

    void add(const Mobject& object) { check(object); anim_add(scene_, object.id_); }
    void background(Color top, Color bottom) { anim_scene_set_bg(scene_, top, bottom); }
    void background(Color color) { background(color, color); }
    void fps(uint32_t value) { opts_.fps = value; }
    void render_options(const AnimRenderOpts& value) { opts_ = value; }
    AnimRenderOpts& render_options() { return opts_; }
    const AnimRenderOpts& render_options() const { return opts_; }
    AnimScene *native_scene() { return scene_; }
    const AnimScene *native_scene() const { return scene_; }
    AnimTimeline *native_timeline() { return timeline_; }
    AnimRenderer *native_renderer() { return anim_context_renderer(context_); }
    AnimContext *native_context() { return context_; }
    void camera(AnimCamera value) { anim_scene_set_camera(scene_, value); }
    AnimCamera camera() const { return anim_scene_camera(scene_); }
    void save_camera() { anim_scene_camera_save(scene_); }
    void restore_camera() { anim_scene_camera_restore(scene_); }
    void camera_spherical(Vec3 target, float distance, float phi, float theta) {
        anim_scene_camera_set_spherical(scene_, target, distance, phi, theta);
    }
    Animation camera_frame(const Mobject& target, float padding = 0.5f, float aspect = 16.0f / 9.0f) {
        check(target); return Animation::from_native(scene_, anim_anim_camera_frame(scene_, target.id_, padding, aspect));
    }
    void viewport(uint32_t index, bool active, AnimCamera camera, const std::array<float, 4>& rect,
                  Color border = hex(0xFFFFFF), float border_width = 1.0f) {
        anim_scene_set_viewport(scene_, index, active, camera, rect.data(), border, border_width);
    }
    void clear_viewports() { anim_scene_clear_viewports(scene_); }
    void orbit_camera(float azimuth_per_second, float elevation_per_second = 0.0f) {
        anim_scene_begin_ambient_camera_rotation(scene_, azimuth_per_second, elevation_per_second);
    }
    void stop_camera_orbit() { anim_scene_stop_ambient_camera_rotation(scene_); }
    void zoom_inset(bool enabled, AnimCamera cam, const std::array<float, 4>& rect, Color border = hex(0xFFFFFF)) {
        anim_scene_set_zoom_inset(scene_, enabled, cam, rect.data(), border);
    }
    void add_light(AnimLightKind kind, Vec3 pos_or_dir, Color color, float intensity = 1.0f) {
        anim_scene_add_light(scene_, kind, pos_or_dir, color, intensity);
    }
    void ambient_light(Color color, float intensity = 0.2f) { anim_scene_set_ambient_light(scene_, color, intensity); }
    void fog(const AnimFogDesc& desc) { anim_scene_set_fog(scene_, &desc); }
    void reveal(const Mobject& object, const std::vector<AnimReveal>& layers) {
        check(object);
        if (layers.size() > ANIM_MAX_REVEAL_LAYERS) throw std::length_error("mu_anim: too many reveal layers");
        anim_set_reveal_layers(scene_, object.id_, layers.data(), static_cast<uint32_t>(layers.size()));
    }

    template <typename... Anims>
    void play(float seconds, const Anims&... animations) {
        static_assert(sizeof...(Anims) > 0, "play() needs at least one animation");
        std::array<AnimSpec, sizeof...(Anims)> specs{{animations.spec_...}};
        int valid[] = {0, (check(animations), 0)...};
        (void)valid;
        anim_play(timeline_, scene_, specs.data(), static_cast<uint32_t>(specs.size()), seconds, ANIM_RATE_SMOOTH);
    }

    template <typename... Anims>
    void play_at(float start, float seconds, const Anims&... animations) {
        static_assert(sizeof...(Anims) > 0, "play_at() needs at least one animation");
        std::array<AnimSpec, sizeof...(Anims)> specs{{animations.spec_...}};
        int valid[] = {0, (check(animations), 0)...}; (void)valid;
        anim_play_at(timeline_, scene_, start, specs.data(), static_cast<uint32_t>(specs.size()), seconds, ANIM_RATE_SMOOTH);
    }

    template <typename... Anims>
    void play_lagged(float total_seconds, float lag_ratio, const Anims&... animations) {
        static_assert(sizeof...(Anims) > 0, "play_lagged() needs at least one animation");
        std::array<AnimSpec, sizeof...(Anims)> specs{{animations.spec_...}};
        int valid[] = {0, (check(animations), 0)...}; (void)valid;
        anim_play_lagged(timeline_, scene_, specs.data(), static_cast<uint32_t>(specs.size()), total_seconds, lag_ratio, ANIM_RATE_SMOOTH);
    }

    void play_lagged(const std::vector<Animation>& animations, float total_seconds, float lag_ratio) {
        if (animations.empty()) return;
        std::vector<AnimSpec> specs; specs.reserve(animations.size());
        for (const auto& animation : animations) { check(animation); specs.push_back(animation.native_spec()); }
        anim_play_lagged(timeline_, scene_, specs.data(), static_cast<uint32_t>(specs.size()),
                         total_seconds, lag_ratio, ANIM_RATE_SMOOTH);
    }

    template <typename... Anims>
    void play_sequence(float step_seconds, const Anims&... animations) {
        static_assert(sizeof...(Anims) > 0, "play_sequence() needs at least one animation");
        std::array<AnimSpec, sizeof...(Anims)> specs{{animations.spec_...}};
        int valid[] = {0, (check(animations), 0)...}; (void)valid;
        anim_play_sequence(timeline_, scene_, specs.data(), static_cast<uint32_t>(specs.size()), step_seconds, ANIM_RATE_SMOOTH);
    }

    void wait(float seconds) { anim_wait(timeline_, scene_, seconds); }
    void next_section(const char *name, bool skip = false) { anim_timeline_next_section(timeline_, name, skip); }
    void fixed_timestep(float seconds) { anim_timeline_set_fixed_dt(timeline_, seconds); }
    float duration() const { return anim_timeline_duration(timeline_); }
    uint32_t section_count() const { return anim_timeline_section_count(timeline_); }
    bool section_info(uint32_t index, const char **name, float *start, float *end, bool *skip) const {
        return anim_timeline_section_info(timeline_, index, name, start, end, skip);
    }
    void seek(float seconds) { anim_seek(timeline_, scene_, seconds); }
    Animation animation(AnimSpec spec) { return Animation::from_native(scene_, spec); }
    void render_mp4(const char *path, const char *audio_wav = nullptr) {
        require_export(anim_export_video(anim_context_renderer(context_), timeline_, scene_, &opts_, path, audio_wav));
    }
    void render_gif(const char *path) {
        require_export(anim_export_gif(anim_context_renderer(context_), timeline_, scene_, &opts_, path));
    }
    void render_sections(const char *directory) {
        require_export(anim_export_sections(anim_context_renderer(context_), timeline_, scene_, &opts_, directory));
    }
    void render_png(const char *path, float time = 0.0f) {
        anim_seek(timeline_, scene_, time);
        require_export(anim_export_png(anim_context_renderer(context_), scene_, &opts_, path));
    }
    void preview() {
        anim_run_interactive(anim_context_platform(context_), anim_context_gpu(context_),
                             anim_context_renderer(context_), timeline_, scene_, opts_);
    }

private:
    friend class Mobject;
    Mobject make(AnimId id) { return Mobject(scene_, id); }
    void check(const Mobject& object) const {
        object.require();
        if (object.scene_ != scene_) throw std::logic_error("mu_anim: object belongs to a different scene");
    }
    void check(const Animation& animation) const {
        if (animation.scene_ && animation.scene_ != scene_)
            throw std::logic_error("mu_anim: animation belongs to a different scene");
    }
    static void require_export(bool ok) {
        if (!ok) {
            const char *error = anim_last_error();
            throw std::runtime_error(error && *error ? error : "mu_anim: export failed");
        }
    }
    AnimContext *context_;
    AnimScene *scene_;
    AnimTimeline *timeline_;
    AnimRenderOpts opts_;
};

} // namespace mu_anim

#endif // MU_ANIM_HPP
