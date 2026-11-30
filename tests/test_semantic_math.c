/* Integration test: requires Typst on PATH; no display or GPU required. */
#include "anim_internal.h"
#include "anim_script.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "FAIL: %s (%d)\n", msg, __LINE__); ++failures; } } while (0)
static int near(float a, float b) { return fabsf(a-b) < 0.03f; }
int main(void)
{
    AnimScene *s = anim_scene_create(); AnimTimeline *tl = anim_timeline_create();
    AnimScript *sc = anim_script_create();
    if (!anim_script_exec_file(sc,s,tl,"examples/semantic_math.anim",NULL)) {
        fprintf(stderr, "semantic math example: %s\n", anim_script_error(sc)); return 1;
    }
    AnimId before=anim_script_get_mobject(sc,"before"), after=anim_script_get_mobject(sc,"after");
    AnimId left=anim_find_by_tag(s,before,"left_term"), right=anim_find_by_tag(s,before,"right_term");
    AnimId left_to=anim_find_by_tag(s,after,"left_term"), right_to=anim_find_by_tag(s,after,"right_term");
    CHECK(ANIM_ID_VALID(left) && ANIM_ID_VALID(right) && left.index != right.index, "repeated text gets distinct IDs");
    CHECK(ANIM_ID_VALID(left_to) && ANIM_ID_VALID(right_to), "target identities are found");
    float to_left=anim_center(s,left_to).x, to_right=anim_center(s,right_to).x;
    anim_seek(tl,s,0); float from_left=anim_center(s,left).x, from_right=anim_center(s,right).x;
    CHECK(from_left < 0 && from_right > 0 && to_left > 0 && to_right < 0, "identities reorder across equations");
    anim_seek(tl,s,1.0f); float early_left=anim_center(s,left).x;
    anim_seek(tl,s,2.5f);
    CHECK(near(anim_center(s,left).x,to_left) && near(anim_center(s,right).x,to_right), "matching morph reaches identified targets");
    anim_seek(tl,s,1.0f); CHECK(near(anim_center(s,left).x,early_left), "matching morph reverse seek");
    anim_script_destroy(sc); anim_timeline_destroy(tl); anim_scene_destroy(s);
    {
        const char *invalid[] = {
            "a = math_parts([{id: \"x\", tex: \"x\"}, {id: \"x\", tex: \"y\"}])\n",
            "a = math_parts([{id: \"x\"}])\n",
            "a = math_parts([{id: \"x\", tex: \"x\"}], backend: \"invalid\")\n",
            "a = math_parts([{id: \"x\", tex: \" \"}], backend: \"typst\")\n",
            "a = math_parts([{id: \"x\", tex: \"x\"}], backend: \"typst\")\nmath_part(a, \"missing\")\n"
        };
        const char *expected[] = {"duplicate ID", "requires string id and tex", "unknown backend", "no identifiable glyphs", "no fragment with id"};
        for (unsigned i=0;i<sizeof invalid/sizeof invalid[0];++i) {
            s=anim_scene_create(); tl=anim_timeline_create(); sc=anim_script_create();
            CHECK(!anim_script_exec_string(sc,s,tl,invalid[i],"bad_math.anim",NULL), "invalid math input rejected");
            if (!strstr(anim_script_error(sc),expected[i])) {
                fprintf(stderr, "unexpected error for case %u: %s\n", i, anim_script_error(sc)); failures++;
            }
            anim_script_destroy(sc); anim_timeline_destroy(tl); anim_scene_destroy(s);
        }
    }
    {
        const char *src =
            "a = math_parts([{id: \"keep\", tex: \"x\"}, {id: \"old\", tex: \"+\"}], backend: \"typst\")\n"
            "b = math_parts([{id: \"keep\", tex: \"x\"}, {id: \"new\", tex: \"-\"}], backend: \"typst\")\n"
            "show(a)\nplay(1s, linear) { match_math(a,b) }\n";
        s=anim_scene_create(); tl=anim_timeline_create(); sc=anim_script_create();
        bool ok=anim_script_exec_string(sc,s,tl,src,"unmatched.anim",NULL);
        if (!ok) { fprintf(stderr, "unmatched test: %s\n",anim_script_error(sc)); failures++; }
        else {
            AnimId a=anim_script_get_mobject(sc,"a"), b=anim_script_get_mobject(sc,"b");
            AnimId old=anim_find_by_tag(s,a,"old"), fresh=anim_find_by_tag(s,b,"new");
            AnimId old_leaf=anim_child_at(s,old,0), new_leaf=anim_child_at(s,fresh,0);
            CHECK(ANIM_ID_VALID(old_leaf) && ANIM_ID_VALID(new_leaf), "unmatched fragments have glyphs");
            if (ANIM_ID_VALID(old_leaf) && ANIM_ID_VALID(new_leaf)) {
                anim_seek(tl,s,0.5f);
                CHECK(near(s->hot[old_leaf.index].opacity,0.5f) && near(s->hot[new_leaf.index].opacity,0.5f), "unmatched fragments crossfade");
            }
        }
        anim_script_destroy(sc); anim_timeline_destroy(tl); anim_scene_destroy(s);
    }
    if (failures) fprintf(stderr,"%d semantic math tests failed\n",failures);
    else puts("semantic math tests passed");
    return failures ? 1 : 0;
}
