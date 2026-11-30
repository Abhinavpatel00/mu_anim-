/* CPU-only regression tests for the authoring features. */
#include "anim_internal.h"
#include "anim_script.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "FAIL: %s (%d)\n", msg, __LINE__); ++failures; } } while (0)
static bool near(float a, float b) { return fabsf(a - b) < 0.02f; }
typedef struct Fixture { AnimScene *s; AnimTimeline *t; AnimScript *sc; } Fixture;
static Fixture create(const char *src, bool expected)
{
    Fixture f = {anim_scene_create(), anim_timeline_create(), anim_script_create()};
    bool ok = anim_script_exec_string(f.sc, f.s, f.t, src, "test.anim", NULL);
    if (ok != expected) { fprintf(stderr, "unexpected parse result: %s\n", anim_script_error(f.sc)); failures++; }
    return f;
}
static void dispose(Fixture f)
{
    anim_script_destroy(f.sc); anim_timeline_destroy(f.t); anim_scene_destroy(f.s);
}
static AnimId obj(Fixture f, const char *name) { return anim_script_get_mobject(f.sc, name); }
static void test_keyframes_and_binding(void)
{
    const char *src =
        "leader = dot(r: 0.1)\n"
        "follower = dot(r: 0.1)\n"
        "follower.pos := leader.center + (0, 1)\n"
        "show(leader, follower)\n"
        "cue start\n"
        "keyframes(leader, rate: linear) {\n"
        "  at(0s) { pos: (-2, 0), opacity: 1, color: RED }\n"
        "  at(1s) { pos: (0, 0), opacity: 0.5 }\n"
        "  at(2s) { pos: (2, 0), color: BLUE }\n"
        "}\n"
        "cue after\n";
    Fixture f = create(src, true); AnimId a = obj(f,"leader"), b = obj(f,"follower");
    CHECK(ANIM_ID_VALID(a) && ANIM_ID_VALID(b), "objects created");
    CHECK(near(anim_timeline_duration(f.t), 2), "keyframe duration");
    anim_seek(f.t, f.s, 0.5f);
    CHECK(near(anim_center(f.s,a).x, -1), "keyframe first interval");
    CHECK(near(anim_center(f.s,b).x, -1) && near(anim_center(f.s,b).y, 1), "object property follows");
    CHECK(near(f.s->hot[a.index].opacity, .75f), "keyframe opacity");
    anim_seek(f.t, f.s, 1.5f);
    CHECK(near(anim_center(f.s,a).x, 1), "keyframe second interval");
    CHECK(near(anim_center(f.s,b).x, 1), "follower second interval");
    anim_seek(f.t, f.s, .5f);
    CHECK(near(anim_center(f.s,a).x, -1) && near(anim_center(f.s,b).x, -1), "reverse seek deterministic");
    dispose(f);
}
static void test_component(void)
{
    const char *src =
        "angle := 0.0\n"
        "d = square(1).pos(5, 0)\n"
        "component Orbit(radius) {\n"
        "  p := (radius * cos(angle), radius * sin(angle))\n"
        "  d = dot(pos: p, r: 0.1)\n"
        "  return group(d)\n"
        "}\n"
        "one = Orbit(1)\n"
        "two = Orbit(2)\n"
        "show(one, two, d)\n"
        "play(1s, rate: linear) { angle -> PI / 2 }\n";
    Fixture f = create(src, true); AnimId g1=obj(f,"one"), g2=obj(f,"two"), global=obj(f,"d");
    AnimId a=anim_child_at(f.s,g1,0), b=anim_child_at(f.s,g2,0);
    anim_seek(f.t, f.s, 1.0f);
    AnimVec3 p1=anim_center(f.s,a), p2=anim_center(f.s,b);
    CHECK(near(p1.x,0) && near(p1.y,1), "component instance 1 captured parameter");
    CHECK(near(p2.x,0) && near(p2.y,2), "component instance 2 captured parameter");
    CHECK(near(anim_center(f.s,global).x,5), "component locals do not overwrite global");
    anim_seek(f.t, f.s, 0.0f);
    CHECK(near(anim_center(f.s,a).x,1) && near(anim_center(f.s,b).x,2), "component reverse seek");
    dispose(f);
}
static void test_component_arguments(void)
{
    const char *src =
        "x := 0\n"
        "component Marker(radius, offset = radius * 2, pos = (offset, 0)) {\n"
        " d = dot(r: radius).pos(pos)\n"
        " return group(d)\n}\n"
        "a = Marker(0.5)\n"
        "b = Marker(pos: (4,0), radius: 0.25)\n"
        "c = Marker(0.1, pos: (x, 1))\n"
        "show(a,b,c)\nplay(1s, linear) { x -> 2 }\n";
    Fixture f=create(src,true); AnimId a=obj(f,"a"), b=obj(f,"b"), c=obj(f,"c");
    CHECK(near(anim_center(f.s,a).x,1), "component default references earlier parameter");
    CHECK(near(anim_center(f.s,b).x,4), "component named arguments out of order");
    anim_seek(f.t,f.s,1);
    CHECK(near(anim_center(f.s,c).x,0) && near(anim_center(f.s,c).y,1), "evaluated tuple argument is a value, not a tracker reference");
    dispose(f);
    src = "x := 0\ncomponent One(v = x) { d = dot().pos(v, 0); return d }\na = One()\nshow(a)\nplay(1s, linear) { x -> 2 }\n";
    f=create(src,true); a=obj(f,"a"); anim_seek(f.t,f.s,0.5f);
    CHECK(near(anim_center(f.s,a).x,1), "default passes direct tracker as live reference"); dispose(f);
}
static void test_tracker_property_and_cue(void)
{
    const char *src =
        "x := 0.0\n"
        "a = circle(1).pos(x, 0)\n"
        "b = dot(r: 0.1)\n"
        "auto = circle(0.2).fill(RED, x / 2).opacity(x / 2)\n"
        "b.opacity := x / 2\n"
        "b.fill := lerp_color(RED, BLUE, x / 2)\n"
        "show(a,b)\n"
        "cue begin\n"
        "play(2s, rate: linear) { x -> 2 }\n"
        "cue finish\n"
        "at(begin + 0.5s, 0.5s) { indicate(a) }\n";
    Fixture f = create(src,true); AnimId a=obj(f,"a"), b=obj(f,"b"), c=obj(f,"auto");
    anim_seek(f.t,f.s,1.0f);
    CHECK(near(anim_center(f.s,a).x,1), "scalar pos args reactive");
    CHECK(near(f.s->hot[b.index].opacity,0.5f), "opacity binding reactive");
    CHECK(near(f.s->hot[c.index].opacity,0.5f) && near(f.s->hot[c.index].fill_color.a,0.5f), "fluent fill and opacity reactive");
    CHECK(f.s->hot[b.index].fill_color.r > 0 && f.s->hot[b.index].fill_color.b > 0, "fill binding reactive");
    dispose(f);
}
static void test_cues_and_compatibility(void)
{
    const char *src =
        "fn keyframes(x) { return x }\n"
        "keyframes(1)\n"
        "a = dot()\nshow(a)\n"
        "play(2s, rate: linear) { a.pos -> (1,0) }\n"
        "cue finish\n"
        "at(finish + 0.5s, 1s, rate: linear) { a.pos -> (3,0) }\n";
    Fixture f = create(src, true);
    CHECK(near(anim_timeline_duration(f.t), 3.5f), "cue captures current timeline duration");
    dispose(f);
}
static void test_short_play_collections_style(void)
{
    const char *src =
        "a = circle(0.3).pos(-1, 0)\n"
        "b = circle(0.3).pos(1, 0)\n"
        "items = [a, b]\n"
        "style(items, fill: BLUE, stroke: GOLD, stroke_width: 4, opacity: 0.6)\n"
        "play(1s, linear) create(items)\n";
    Fixture f = create(src, true);
    AnimId a = obj(f,"a"), b = obj(f,"b");
    CHECK(near(anim_timeline_duration(f.t), 1), "single statement play and list create duration");
    anim_seek(f.t, f.s, 0.5f);
    CHECK(f.s->hot[a.index].in_scene && f.s->hot[b.index].in_scene, "create list includes all objects");
    CHECK(near(f.s->hot[a.index].stroke_width, 4) && near(f.s->hot[b.index].stroke_width, 4), "style stroke width on both");
    CHECK(near(f.s->hot[a.index].opacity, 0.6f) && near(f.s->hot[b.index].opacity, 0.6f), "style opacity on both");
    anim_seek(f.t, f.s, 1); anim_seek(f.t, f.s, 0.5f);
    CHECK(f.s->hot[a.index].in_scene && f.s->hot[b.index].in_scene, "list play reverse seek");
    dispose(f);
}
static void test_limits(void)
{
    char src[8192];
    strcpy(src, "a = circle(1)\nplay(1s) {\n");
    for (unsigned i = 0; i < 257; ++i) strcat(src, "create(a)\n");
    strcat(src, "}\n");
    Fixture f = create(src, false);
    CHECK(strstr(anim_script_error(f.sc), "256") != NULL, "play overflow diagnostic"); dispose(f);
    strcpy(src, "a = circle(");
    for (unsigned i = 0; i < 65; ++i) strcat(src, i ? ",1" : "1");
    strcat(src, ")\n");
    f = create(src, false); CHECK(strstr(anim_script_error(f.sc), "arguments") != NULL, "argument overflow diagnostic"); dispose(f);
    strcpy(src, "a = circle(1)\nb = a.pos(");
    for (unsigned i = 0; i < 64; ++i) strcat(src, i ? ",1" : "1");
    strcat(src, ")\n");
    f = create(src, false); CHECK(strstr(anim_script_error(f.sc), "method call") != NULL, "method argument overflow diagnostic"); dispose(f);
    strcpy(src, "");
    for (unsigned i = 0; i < 9; ++i) { char part[24]; snprintf(part, sizeof part, "x%u := 1\n", i); strcat(src, part); }
    strcat(src, "a = dot()\na.opacity := x0+x1+x2+x3+x4+x5+x6+x7+x8\n");
    f = create(src, false); CHECK(strstr(anim_script_error(f.sc), "dependencies") != NULL, "dependency overflow diagnostic"); dispose(f);
    strcpy(src, "x := 1\na = dot()\na.opacity := x");
    for (unsigned i = 0; i < 70; ++i) strcat(src, "+1");
    strcat(src, "\n");
    f = create(src, false); CHECK(strstr(anim_script_error(f.sc), "64 levels") != NULL, "dependency depth diagnostic"); dispose(f);
}
static void test_modifier_rates(void)
{
    const char *src = "a = square(1)\nshow(a)\nplay(1s, linear) { a.shift(RIGHT, rate: smooth) }\n";
    Fixture f=create(src,true); AnimId a=obj(f,"a");
    anim_seek(f.t,f.s,0.25f); CHECK(near(anim_center(f.s,a).x,0.1035f), "shift respects per-animation rate");
    dispose(f);
    src = "a = square(1)\nshow(a)\nplay(1s, linear) { a.scale(2, rate: smooth) }\n";
    f=create(src,true); a=obj(f,"a");
    anim_seek(f.t,f.s,0.25f); CHECK(near(anim_width(f.s,a),1.1035f), "scale respects named rate without being treated as vector scaling");
    dispose(f);
}
static void test_per_key_easing(void)
{
    const char *src =
        "a = dot()\nshow(a)\n"
        "keyframes(a, rate: linear) {\n"
        "  at(0s) { pos: (0,0) }\n"
        "  at(1s) { pos: (1,0) }\n"
        "  at(2s, rate: smooth) { pos: (2,0) }\n"
        "}\n";
    Fixture f = create(src, true); AnimId a=obj(f,"a");
    anim_seek(f.t, f.s, 0.25f); CHECK(near(anim_center(f.s,a).x,0.25f), "first key interval uses default linear rate");
    anim_seek(f.t, f.s, 1.25f); CHECK(near(anim_center(f.s,a).x,1.1035f), "destination key easing applies to incoming interval");
    anim_seek(f.t, f.s, 0.25f); CHECK(near(anim_center(f.s,a).x,0.25f), "per-key easing survives reverse seek");
    dispose(f);
}
static void test_rebind_unbind_and_bags(void)
{
    const char *src =
        "x := 0\n"
        "a = dot()\n"
        "b = dot()\n"
        "a.pos := (x, 0)\n"
        "b.pos := {v: a.center}.v\n"
        "show(a,b)\n"
        "play(1s, linear) { x -> 2 }\n"
        "a.pos := (0, x)\n"
        "play(1s, linear) { x -> 4 }\n"
        "unbind(a, \"pos\")\n"
        "play(1s, linear) { x -> 6 }\n";
    Fixture f = create(src, true); AnimId a = obj(f,"a"), b = obj(f,"b");
    anim_seek(f.t,f.s,0.5f);
    CHECK(near(anim_center(f.s,a).x,1) && near(anim_center(f.s,a).y,0), "pre-rebind state retained by timeline snapshot");
    CHECK(near(anim_center(f.s,b).x,1), "reactivity through bag field");
    anim_seek(f.t,f.s,1.5f);
    CHECK(near(anim_center(f.s,a).x,0) && near(anim_center(f.s,a).y,3), "rebind replaces previous position updater");
    CHECK(near(anim_center(f.s,b).y,3), "bag follower after rebind");
    anim_seek(f.t,f.s,2.5f);
    CHECK(near(anim_center(f.s,a).x,0) && near(anim_center(f.s,a).y,4), "unbind freezes last evaluated position");
    anim_seek(f.t,f.s,0.5f);
    CHECK(near(anim_center(f.s,a).x,1) && near(anim_center(f.s,b).x,1), "rebind and unbind reverse seeking");
    dispose(f);
    const char *fixed = "x := 0\na = dot().pos(x,0)\na.pos := [3,4]\nshow(a)\nplay(1s) { x -> 2 }\n";
    f = create(fixed, true); a=obj(f,"a"); anim_seek(f.t,f.s,1);
    CHECK(near(anim_center(f.s,a).x,3) && near(anim_center(f.s,a).y,4), "constant property assignment replaces old updater");
    dispose(f);
    f = create("x := 0\na = dot()\na.pos := [x, 2]\nshow(a)\nplay(1s, linear) { x -> 1 }\n", true);
    a=obj(f,"a"); anim_seek(f.t,f.s,0.5f);
    CHECK(near(anim_center(f.s,a).x,0.5f) && near(anim_center(f.s,a).y,2), "reactive vector-like list is converted correctly");
    dispose(f);
}
static void external_updater(AnimScene *s, AnimId id, float dt, void *user)
{
    (void)s; (void)id; (void)dt;
    (*(int *)user)++;
}
static void test_unbind_keeps_external_updaters(void)
{
    Fixture f=create("x := 0\na = dot().pos(x,0)\n", true);
    AnimId a=obj(f,"a"); int calls=0;
    anim_add_updater(f.s,a,external_updater,&calls,NULL,0,NULL,0);
    CHECK(anim_script_exec_string(f.sc,f.s,f.t,"unbind(a, \"pos\")\n", "unbind.anim", NULL), "unbind script accepts existing object");
    anim_eval_updaters(f.s,0);
    CHECK(calls==1, "unbind preserves unrelated C updater");
    dispose(f);
}
static void test_many_rebindings(void)
{
    char src[32768]; strcpy(src, "x := 1\na = dot()\n");
    for (unsigned i = 0; i < 520; ++i) strcat(src, "a.opacity := x\n");
    strcat(src, "show(a)\nplay(1s, linear) { x -> 0.5 }\n");
    Fixture f = create(src,true); AnimId a = obj(f,"a");
    if (ANIM_ID_VALID(a)) { anim_seek(f.t,f.s,1); CHECK(near(f.s->hot[a.index].opacity,0.5f), "inactive binding slots reused at capacity"); }
    dispose(f);
}
static void test_solid_named_arguments(void)
{
    const char *src =
        "s = sphere(v_steps: 8, radius: 2, u_steps: 12)\n"
        "t = torus(minor_radius: 0.3, major_radius: 1, v_steps: 6, u_steps: 8)\n"
        "c = cube(size: 2)\n"
        "y = cylinder(height: 3, slices: 8, radius: 0.5)\n"
        "n = cone(0.5, height: 2, slices: 8)\n";
    Fixture f=create(src,true); AnimId sphere=obj(f,"s"), torus=obj(f,"t"), cube=obj(f,"c"), cyl=obj(f,"y"), cone=obj(f,"n");
    CHECK(ANIM_ID_VALID(sphere) && ANIM_ID_VALID(torus) && ANIM_ID_VALID(cube) && ANIM_ID_VALID(cyl) && ANIM_ID_VALID(cone), "named 3D solids constructed");
    CHECK(f.s->hot[sphere.index].surf_vert_count == 13u*9u, "sphere named mesh resolution");
    CHECK(f.s->hot[torus.index].surf_vert_count == 9u*7u, "torus named mesh resolution");
    CHECK(near(anim_width(f.s,cube),2), "cube named size");
    CHECK(near(anim_height(f.s,cyl),3), "cylinder named height");
    dispose(f);
}
static void test_existing_advanced_seek(void)
{
    const char *src =
        "p = particle_system(count: 4, origin: (0,0,0), vel_min: (0,1,0), vel_max: (1,2,0), gravity: (0,-2,0), life: 2)\n"
        "show(p)\n~1\n~1\n";
    Fixture f = create(src, true); AnimId p = obj(f, "p");
    AnimId first = anim_child_at(f.s, p, 0);
    anim_seek(f.t, f.s, 1.4f); AnimVec3 p1 = anim_center(f.s, first); float a1 = f.s->hot[first.index].fill_color.a;
    anim_seek(f.t, f.s, 0.2f); anim_seek(f.t, f.s, 1.4f);
    AnimVec3 p2 = anim_center(f.s, first); float a2 = f.s->hot[first.index].fill_color.a;
    CHECK(near(p1.x, p2.x) && near(p1.y, p2.y) && near(a1, a2), "particle child state deterministic across steps and reverse seek");
    anim_scene_clear(f.s);
    anim_seek(f.t, f.s, 1.4f);
    p2 = anim_center(f.s, first);
    CHECK(near(p1.x, p2.x) && near(p1.y, p2.y), "snapshot updater data survives scene clear until scene destruction");
    dispose(f);
}
static void test_errors(void)
{
    const char *invalid[] = {
        "a = circle(1)\na.pos := a.pos + UP\n",
        "a = circle(1)\nb = circle(1)\na.pos := b.pos\nb.pos := a.pos\n",
        "a = circle(1)\nkeyframes(a) { at(0s) { pos: (0,0) } at(0s) { pos: (1,0) } }\n",
        "a = circle(1)\nkeyframes(a) { at(0s) { scale: 1 } at(1s) { scale: 2 } }\n",
        "cue x\ncue x\n",
        "a = sphere(u_steps: 2)\n",
        "a = sphere(radius: -1)\n",
        "a = torus(major_radius: 1, major_radius: 2)\n",
        "a = cube(sidez: 2)\n",
        "a = cylinder(1, radius: 2)\n",
        "a = cone(slices: 100)\n",
        "a = dot()\nplay(1s) { a.scale(2,3) }\n",
        "a = dot()\nkeyframes(a) { at(0s, rate: linear) { pos: (0,0) } at(1s) { pos: (1,0) } }\n",
        "a = dot()\nkeyframes(a) { at(0s) { pos: (0,0) } at(1s, easing: linear) { pos: (1,0) } }\n",
        "a = dot()\nkeyframes(a, rate: \"linear\") { at(0s) { pos: (0,0) } at(1s) { pos: (1,0) } }\n",
        "a = dot()\nplay(1s, rate: 999) { create(a) }\n",
        "a = dot()\na.pos := {v: a.pos}.v\n",
        "a = dot()\na.pos := [1, 2, 3, 4]\n",
        "a = dot()\nkeyframes(a) { at(0s) { pos: [1, \"bad\"] } at(1s) { pos: (2, 0) } }\n",
        "x = 1\nx := {v: x}.v\n",
        "a = dot()\nunbind(a, \"radius\")\n",
        "a = dot()\nplay(1s) { unbind(a, \"pos\") }\n",
        "p = particle_system(257)\n",
        "p = particle_system(1.5)\n",
        "p = particle_system(count: 4, life: -1)\n",
        "p = particle_system(4, count: 5)\n",
        "p = particle_system(4, velocity: (0,1))\n",
        "a = dot(r: 1, r: 2)\n",
        "a = dot()\nplay(1s) { play(1s) { create(a) } }\n",
        "a = dot()\nplay(1s, typo: linear) { create(a) }\n",
        "a = dot()\nlagged(1s, typo: 0.5) { create(a) }\n",
        "a = dot()\nplay(1s) { create([a, 4]) }\n",
        "a = dot()\nstyle(a, colour: RED)\n",
        "x := 0\na = dot()\nstyle(a, opacity: x)\n",
        "x = 0\nx := x + 1\n",
        "x = 1\ny := x + 1\nx := y + 1\n",
        "x = 1\nfn indirect() { return x }\nx := indirect()\ny = x\n",
        "fn recurse() { return recurse() }\nx = recurse()\n",
        "component Loop(x = Loop()) { return dot() }\na = Loop()\n",
        "component One(x) { return circle(x) }\na = One(y: 1)\n",
        "component One(x) { return circle(x) }\na = One(1, x: 2)\n",
        "component Two(x, y) { return circle(x) }\na = Two(y: 2, 1)\n",
        "component One(x, x) { return circle(x) }\na = One(1,2)\n",
        "component One(x = 1, y) { return circle(x) }\na = One()\n",
        "component One(x) { return circle(x) }\na = One()\n",
        "component Bad() { return 5 }\na = Bad()\n",

        "component Bad() { play(1s) { create(circle(1)) }; return circle(1) }\na = Bad()\n",
    };
    for (unsigned i=0; i<sizeof invalid/sizeof invalid[0]; ++i) {
        Fixture f=create(invalid[i],false); CHECK(strlen(anim_script_error(f.sc))>0, "diagnostic present"); dispose(f);
    }
}
int main(void)
{
    test_keyframes_and_binding(); test_component(); test_component_arguments(); test_tracker_property_and_cue(); test_cues_and_compatibility(); test_short_play_collections_style(); test_limits(); test_modifier_rates(); test_per_key_easing(); test_rebind_unbind_and_bags(); test_unbind_keeps_external_updaters(); test_many_rebindings(); test_solid_named_arguments(); test_existing_advanced_seek(); test_errors();
    if (failures) fprintf(stderr, "%d test(s) failed\n", failures);
    else puts("authoring tests passed");
    return failures ? 1 : 0;
}
