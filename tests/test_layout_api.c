/*
 * tests/test_layout_api.c — Tests for zero-math layout, anchors, containers,
 * connectors, live pinning, aspect-aware frame bounds, and CPU layout checker.
 */
#include "anim.h"
#include "anim_script.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static void test_frame_and_aspect(void)
{
    AnimScene *s = anim_scene_create();
    AnimRect   f16, f9;
    AnimId     box;

    assert(nearf(anim_scene_aspect(s), ANIM_WORLD_W_16_9 / ANIM_WORLD_H, 1e-3f));
    f16 = anim_scene_frame_rect(s, 0.5f);
    assert(f16.x_max > f16.y_max);

    anim_scene_set_aspect(s, 9.0f / 16.0f);
    f9 = anim_scene_frame_rect(s, 0.5f);
    assert(f9.y_max > f9.x_max);

    box = anim_rect(s, 1.0f, 1.0f);
    anim_to_edge(s, box, ANIM_RIGHT, 0.5f);
    assert(nearf(anim_anchor(s, box, ANIM_ANCHOR_RIGHT).x, f9.x_max, 1e-3f));

    anim_fit_in_rect(s, box, anim_scene_region(s, "header", 0.2f), 0.1f, false);
    assert(anim_anchor(s, box, ANIM_ANCHOR_TOP).y <= anim_scene_region(s, "header", 0.2f).y_max + 1e-3f);

    anim_scene_destroy(s);
}

static void test_anchors_and_live_pin(void)
{
    AnimScene *s = anim_scene_create();
    AnimId     a = anim_rect(s, 2.0f, 1.0f);
    AnimId     b = anim_rect(s, 1.0f, 0.5f);
    AnimVec3   bt, bb;

    anim_move_to(s, a, ANIM_V3(-1.0f, 0.5f, 0.0f));
    anim_pin_anchor(s, b, ANIM_ANCHOR_BOTTOM, a, ANIM_ANCHOR_TOP, ANIM_V3(0.0f, 0.25f, 0.0f));
    bt = anim_anchor(s, a, ANIM_ANCHOR_TOP);
    bb = anim_anchor(s, b, ANIM_ANCHOR_BOTTOM);
    assert(nearf(bb.x, bt.x, 1e-3f));
    assert(nearf(bb.y, bt.y + 0.25f, 1e-3f));

    anim_move_to(s, a, ANIM_V3(2.0f, -1.0f, 0.0f));
    anim_scale(s, a, 1.5f);
    anim_eval_updaters(s, 0.016f);
    bt = anim_anchor(s, a, ANIM_ANCHOR_TOP);
    bb = anim_anchor(s, b, ANIM_ANCHOR_BOTTOM);
    assert(nearf(bb.x, bt.x, 1e-3f));
    assert(nearf(bb.y, bt.y + 0.25f, 1e-3f));

    anim_scene_destroy(s);
}

static void test_containers_and_connectors(void)
{
    AnimScene     *s = anim_scene_create();
    AnimId         items[3];
    AnimLayoutOpts opts = { .gap = 0.5f, .align = ANIM_LAYOUT_ALIGN_CENTER, .justify = ANIM_JUSTIFY_CENTER };
    AnimId         arr, ln, co;
    AnimVec3       p0, p1;
    AnimLayoutReport rep;

    items[0] = anim_square(s, 1.0f);
    items[1] = anim_square(s, 1.0f);
    items[2] = anim_square(s, 1.0f);
    anim_layout_row(s, items, 3u, &opts);
    assert(nearf(anim_center(s, items[1]).x - anim_center(s, items[0]).x, 1.5f, 1e-3f));
    assert(nearf(anim_center(s, items[2]).x - anim_center(s, items[1]).x, 1.5f, 1e-3f));

    arr = anim_arrow_between(s, items[0], items[1], 0.05f, 0.2f, 0.14f, true);
    ln  = anim_line_between(s, items[1], items[2], 0.05f, true);
    co  = anim_callout_on(s, items[0], ANIM_ANCHOR_TOP, 0.7f, "A", NULL, ANIM_GOLD, true);
    assert(ANIM_ID_VALID(arr) && ANIM_ID_VALID(ln) && ANIM_ID_VALID(co));

    anim_add(s, items[0]);
    anim_add(s, items[1]);
    anim_add(s, items[2]);
    assert(anim_layout_check(s, 0.2f, &rep));
    assert(rep.overlap_count == 0u && rep.out_of_frame_count == 0u);
    anim_layout_report_free(&rep);

    /* Move items[0] into items[1] -> checker must catch overlap; live arrow must follow */
    anim_move_to(s, items[0], ANIM_V3(0.0f, 0.0f, 0.0f));
    anim_eval_updaters(s, 0.016f);
    assert(!anim_layout_check(s, 0.2f, &rep));
    assert(rep.overlap_count >= 1u);
    anim_layout_report_free(&rep);

    anim_move_to(s, items[0], ANIM_V3(-3.0f, 1.0f, 0.0f));
    anim_eval_updaters(s, 0.016f);
    anim_bbox_world(s, ln, &p0, &p1);
    assert(p1.x > p0.x);

    anim_scene_destroy(s);
}

static void test_dsl_layout_and_check(void)
{
    const char *src =
        "scene { width: 720, height: 1280 }\n"
        "a = rect(1.6, 0.9).fill(BLUE)\n"
        "b = rect(1.6, 0.9).fill(TEAL)\n"
        "lbl = text(\"top\", 0.3)\n"
        "lbl.pin(a, my: \"bottom\", to: \"top\", gap: 0.2)\n"
        "r = row([a, b], gap: 0.3, fit: \"frame\")\n"
        "ar = arrow_between(a, b, buff: 0.06)\n"
        "show(a, b, lbl, ar)\n";
    AnimScene       *s  = anim_scene_create();
    AnimTimeline    *tl = anim_timeline_create();
    AnimScript      *sc = anim_script_create();
    AnimScriptOpts   opts;
    AnimLayoutReport rep;

    assert(anim_script_exec_string(sc, s, tl, src, "test_layout.anim", &opts));
    assert(nearf(anim_scene_aspect(s), 720.0f / 1280.0f, 1e-3f));
    anim_eval_updaters(s, 0.016f);
    assert(anim_layout_check(s, 0.1f, &rep));
    anim_layout_report_free(&rep);

    anim_script_destroy(sc);
    anim_timeline_destroy(tl);
    anim_scene_destroy(s);
}

int main(void)
{
    test_frame_and_aspect();
    test_anchors_and_live_pin();
    test_containers_and_connectors();
    test_dsl_layout_and_check();
    printf("layout api tests passed\n");
    return 0;
}
