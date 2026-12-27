/*
 * tests/test_all_features.c — Tests for Batches 1, 2, and 3:
 *   #1 camera choreography & follow/shots
 *   #2 cue sheet JSON, SRT/VTT roundtrip, subtitle overlay
 *   #3 code diff, token highlight, table highlight
 *   #4 Sugiyama flowchart, sequence diagram, timeline axis
 *   #6 spotlight, lens magnifier, motion trail, shape mask
 *   #7 3D clip plane, 3D label, 3D vector field & streamlines, spline flythrough
 *   #8 CSV chart race, matrix mul viz, GPU bg shader state
 *   #9 CPU-only lint API
 */
#include "anim.h"
#include "anim_script.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool nearf(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static AnimVec3 swirl3d(AnimVec3 p, void *user)
{
    (void)user;
    return ANIM_V3(-p.y, p.x, 0.25f);
}

int main(void)
{
    /* #1 Camera choreography + follow + shots */
    {
        AnimScene *s = anim_scene_create();
        AnimId a = anim_square(s, 1.0f);
        AnimId b = anim_square(s, 1.0f);
        AnimCamera cam_out;
        anim_move_to(s, a, ANIM_V3(-2, 0, 0));
        anim_move_to(s, b, ANIM_V3(2, 0, 0));
        anim_scene_save_shot(s, "wide", anim_camera_frame_mobs(s, (AnimId[]){a, b}, 2u, 0.5f, anim_scene_aspect(s)));
        assert(anim_scene_get_shot(s, "wide", &cam_out));
        anim_scene_camera_follow(s, b, 1.5f, 0.0f);
        anim_eval_updaters(s, 0.016f);
        assert(nearf(anim_scene_camera(s).target.x, 2.0f, 1e-2f));
        anim_scene_camera_stop_follow(s);
        anim_scene_destroy(s);
    }

    /* #2 Cues JSON + SRT/VTT roundtrip + subtitle overlay */
    {
        const char *jpath = "/tmp/mu_test_cues.json";
        const char *spath = "/tmp/mu_test_subs.srt";
        const char *vpath = "/tmp/mu_test_subs.vtt";
        FILE *f = fopen(jpath, "w");
        AnimCueSheet cs, cs2;
        AnimScene *s;
        AnimId sub;
        assert(f);
        fputs("{\"cues\":[{\"name\":\"intro\",\"time\":0.0,\"end\":1.5,\"text\":\"Hello\"},{\"name\":\"next\",\"time\":1.5,\"end\":3.0,\"text\":\"World\"}]}", f);
        fclose(f);
        assert(anim_cues_load_json(&cs, jpath));
        assert(cs.count == 2u);
        assert(nearf(anim_cues_find(&cs, "next", -1.0f), 1.5f, 1e-3f));
        assert(nearf(anim_cues_snap(&cs, 1.55f, 0.1f), 1.5f, 1e-3f));
        assert(anim_subtitles_write_srt(&cs, spath));
        assert(anim_subtitles_write_vtt(&cs, vpath));
        assert(anim_subtitles_load(&cs2, spath) && cs2.count == 2u);
        s = anim_scene_create();
        sub = anim_subtitle_overlay(s, &cs, NULL, 0.28f, 0.35f);
        assert(ANIM_ID_VALID(sub));
        anim_eval_updaters(s, 0.2f);
        anim_scene_destroy(s);
        anim_cues_free(&cs);
        anim_cues_free(&cs2);
        remove(jpath); remove(spath); remove(vpath);
    }

    /* #3 & #4 Code diff, token highlight, flowchart, sequence, timeline */
    {
        AnimScene *s = anim_scene_create();
        AnimId code = anim_code(s, NULL, "int x = 1;\nreturn x;", 0.24f, true);
        AnimId tok  = anim_code_highlight_token(s, code, 1u, 4u, 5u, anim_rgba(1, 0.8f, 0.2f, 0.3f));
        AnimId diff = anim_code_diff(s, NULL, "a = 1\nb = 2", "a = 1\nb = 3\nc = 4", 0.24f);
        AnimFlowNode nodes[3] = {
            { "Start", {0,0,0,0}, {0,0,0,0} }, { "Process", {0,0,0,0}, {0,0,0,0} }, { "End", {0,0,0,0}, {0,0,0,0} }
        };
        AnimFlowEdge edges[2] = { { 0, 1, "go", {0,0,0,0} }, { 1, 2, "ok", {0,0,0,0} } };
        AnimId fc = anim_flowchart(s, nodes, 3u, edges, 2u, true, 0.7f, 0.6f, NULL);
        const char *ps[2] = { "Client", "Server" };
        AnimSeqMessage ms[2] = { { 0, 1, "REQ", {0,0,0,0} }, { 1, 0, "OK", {0,0,0,0} } };
        AnimId sd = anim_sequence_diagram(s, ps, 2u, ms, 2u, 4.0f, NULL);
        AnimTimelineEvent ev[2] = { { "2024", "v1", {0,0,0,0} }, { "2025", "v2", {0,0,0,0} } };
        AnimId tl = anim_timeline_axis(s, ev, 2u, 8.0f, ANIM_TEAL, NULL);
        assert(ANIM_ID_VALID(tok) && ANIM_ID_VALID(diff) && ANIM_ID_VALID(fc) && ANIM_ID_VALID(sd) && ANIM_ID_VALID(tl));
        anim_scene_destroy(s);
    }

    /* #6, #7, #8 Shader BG, spotlight, lens, mask, trail, 3D clip/field/stream/spline, CSV race, matrix */
    {
        const char *cpath = "/tmp/mu_test_race.csv";
        FILE *f = fopen(cpath, "w");
        AnimChartData cd;
        AnimScene *s = anim_scene_create();
        AnimId c = anim_circle(s, 0.6f);
        AnimId sq = anim_square(s, 0.9f);
        AnimId tr, mk, l3, vf, sl, race, mat;
        AnimVec3 eyes[3]  = { ANIM_V3(0, 0, 8), ANIM_V3(4, 2, 6), ANIM_V3(0, 3, 7) };
        AnimVec3 tgts[3]  = { ANIM_V3(0, 0, 0), ANIM_V3(0, 0, 0), ANIM_V3(0, 0, 0) };
        float A[4] = { 1, 2, 3, 4 };
        float B[4] = { 5, 6, 7, 8 };

        assert(f);
        fputs("t,Alpha,Beta\n0,10,5\n1,20,30\n", f);
        fclose(f);
        assert(anim_chart_load_csv(&cd, cpath) && cd.rows == 2u && cd.cols == 2u);

        anim_scene_set_bg_shader(s, ANIM_BG_AURORA, 0.8f, 1.5f);
        anim_scene_set_spotlight(s, true, ANIM_ORIGIN, 1.5f, 0.7f);
        anim_scene_set_lens_magnifier(s, true, ANIM_ORIGIN, 1.0f, 2.0f);
        anim_scene_set_clip_plane(s, true, ANIM_V3(0, 1, 0), ANIM_ORIGIN);
        tr = anim_motion_trail(s, c, 4u, 0.7f, ANIM_TEAL);
        mk = anim_mask_shape(s, c, sq, false);
        l3 = anim_label3d(s, "P", NULL, ANIM_V3(1, 2, 3), 0.3f, ANIM_YELLOW);
        vf = anim_vector_field3d(s, swirl3d, ANIM_V3(-1,-1,-1), ANIM_V3(1,1,1), 2u, 2u, 2u, 0.4f, ANIM_BLUE_C, ANIM_YELLOW, NULL);
        sl = anim_stream_lines3d(s, swirl3d, ANIM_V3(-1,-1,-1), ANIM_V3(1,1,1), 2u, 2u, 2u, 0.1f, 10u, ANIM_TEAL, ANIM_YELLOW, NULL);
        anim_camera_spline_fly(s, eyes, tgts, 3u, 2.0f);
        race = anim_bar_chart_race(s, &cd, NULL, anim_scene_frame_rect(s, 0.5f), 4u, 4.0f);
        mat  = anim_matrix_mul_viz(s, A, B, 2u, 2u, 2u, 0, 1, NULL);
        assert(ANIM_ID_VALID(tr) && ANIM_ID_VALID(mk) && ANIM_ID_VALID(l3) &&
               ANIM_ID_VALID(vf) && ANIM_ID_VALID(sl) && ANIM_ID_VALID(race) && ANIM_ID_VALID(mat));
        anim_eval_updaters(s, 0.5f);
        anim_chart_free(&cd);
        anim_scene_destroy(s);
        remove(cpath);
    }

    /* #9 Lint API */
    {
        const char *lpath = "/tmp/mu_test_lint.anim";
        FILE *f = fopen(lpath, "w");
        AnimLintReport rep;
        assert(f);
        fputs("a = circle(0.5)\nb = dot()\nb.pin(a, my: \"bottom\", at: \"top\")\n", f);
        fclose(f);
        assert(!anim_script_lint_file(lpath, 0.2f, &rep));
        assert(rep.error_count >= 1u);
        anim_lint_report_free(&rep);
        remove(lpath);
    }

    printf("all batch 1-3 feature tests passed\n");
    return 0;
}
