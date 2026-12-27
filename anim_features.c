/*
 * anim_features.c — Higher-level agent productivity features:
 *   - Camera choreography (frame_mobs, zoom_to, frame_all, pan_between, shots, follow)
 *   - Audio/beat cues (JSON loader, PCM WAV beat detector, snap/find)
 *   - SRT/VTT subtitle load/write + fixed-in-frame live caption overlay
 */
#include "anim_internal.h"
#include <ctype.h>

/* ----------------------------------------------------- camera choreography */

AnimCamera anim_camera_frame_mobs(const AnimScene *s, const AnimId *ids, uint32_t count, float padding, float aspect)
{
    AnimCamera cam = s ? s->camera : anim_camera_default();
    AnimVec3   mn  = ANIM_V3(1e30f, 1e30f, 1e30f);
    AnimVec3   mx  = ANIM_V3(-1e30f, -1e30f, -1e30f);
    uint32_t   i, valid = 0u;
    float      pad = padding >= 0.0f ? padding : 0.6f;
    float      asp = aspect > 0.1f ? aspect : anim_scene_aspect(s);
    float      dx, dy, dz, dl, half_fov, need_h, need_w, dist;
    AnimVec3   ctr, span, dir;

    if (!s || !ids || count == 0u)
        return cam;
    for (i = 0u; i < count; ++i)
    {
        AnimVec3 a, b;
        if (!anim__hot_const(s, ids[i]))
            continue;
        anim_bbox_world(s, ids[i], &a, &b);
        mn.x = MU_MIN(mn.x, a.x); mn.y = MU_MIN(mn.y, a.y); mn.z = MU_MIN(mn.z, a.z);
        mx.x = MU_MAX(mx.x, b.x); mx.y = MU_MAX(mx.y, b.y); mx.z = MU_MAX(mx.z, b.z);
        valid++;
    }
    if (valid == 0u)
        return cam;

    ctr  = ANIM_V3(0.5f * (mn.x + mx.x), 0.5f * (mn.y + mx.y), 0.5f * (mn.z + mx.z));
    span = ANIM_V3(MU_MAX(mx.x - mn.x, 0.1f) + 2.0f * pad,
                   MU_MAX(mx.y - mn.y, 0.1f) + 2.0f * pad,
                   MU_MAX(mx.z - mn.z, 0.0f));
    dx   = cam.pos.x - cam.target.x;
    dy   = cam.pos.y - cam.target.y;
    dz   = cam.pos.z - cam.target.z;
    dl   = sqrtf(dx * dx + dy * dy + dz * dz);
    dir  = dl > 1e-4f ? ANIM_V3(dx / dl, dy / dl, dz / dl) : ANIM_V3(0.0f, 0.0f, 1.0f);

    half_fov = 0.5f * cam.fov_deg * (ANIM_PI / 180.0f) / MU_MAX(cam.zoom, 0.05f);
    need_h   = 0.5f * span.y;
    need_w   = 0.5f * span.x / asp;
    dist     = MU_MAX(MU_MAX(need_h, need_w) / MU_MAX(tanf(half_fov), 1e-3f), 1.0f) + 0.5f * span.z;
    cam.target = ctr;
    cam.pos    = ANIM_V3(ctr.x + dir.x * dist, ctr.y + dir.y * dist, ctr.z + dir.z * dist);
    return cam;
}

void anim_scene_save_shot(AnimScene *s, const char *name, AnimCamera cam)
{
    uint32_t i;
    if (!s || !name || !name[0])
        return;
    for (i = 0u; i < s->shot_count; ++i)
    {
        if (strcmp(s->shots[i].name, name) == 0)
        {
            s->shots[i].cam = cam;
            return;
        }
    }
    if (s->shot_count < MU_ARRAY_COUNT(s->shots))
    {
        snprintf(s->shots[s->shot_count].name, sizeof s->shots[s->shot_count].name, "%s", name);
        s->shots[s->shot_count].cam = cam;
        s->shot_count++;
    }
    else
    {
        anim__set_error("anim_scene_save_shot: shot table full (%u)", (unsigned)MU_ARRAY_COUNT(s->shots));
    }
}

bool anim_scene_get_shot(const AnimScene *s, const char *name, AnimCamera *out_cam)
{
    uint32_t i;
    if (!s || !name || !name[0])
        return false;
    for (i = 0u; i < s->shot_count; ++i)
    {
        if (strcmp(s->shots[i].name, name) == 0)
        {
            if (out_cam)
                *out_cam = s->shots[i].cam;
            return true;
        }
    }
    return false;
}

void anim_scene_camera_follow(AnimScene *s, AnimId target, float zoom, float smooth)
{
    if (!s || !anim__hot_const(s, target))
        return;
    s->cam_follow_active = true;
    s->cam_follow_target = target;
    s->cam_follow_zoom   = zoom;
    s->cam_follow_smooth = smooth;
}

void anim_scene_camera_stop_follow(AnimScene *s)
{
    if (!s)
        return;
    s->cam_follow_active = false;
    s->cam_follow_target = ANIM_ID_NIL;
}

AnimSpec anim_anim_camera_zoom_to(const AnimScene *s, AnimId target, float padding)
{
    return anim_anim_camera_to(anim_camera_frame_mob(s, target, padding, anim_scene_aspect(s)));
}

AnimSpec anim_anim_camera_frame_all(const AnimScene *s, const AnimId *ids, uint32_t count, float padding)
{
    return anim_anim_camera_to(anim_camera_frame_mobs(s, ids, count, padding, anim_scene_aspect(s)));
}

AnimSpec anim_anim_camera_pan_between(const AnimScene *s, AnimId a, AnimId b, float padding)
{
    AnimId pair[2] = { a, b };
    return anim_anim_camera_to(anim_camera_frame_mobs(s, pair, 2u, padding, anim_scene_aspect(s)));
}

AnimSpec anim_anim_camera_to_shot(const AnimScene *s, const char *name)
{
    AnimCamera cam = s ? s->camera : anim_camera_default();
    if (!anim_scene_get_shot(s, name, &cam))
        anim__set_error("anim_anim_camera_to_shot: unknown shot '%s'", name ? name : "(null)");
    return anim_anim_camera_to(cam);
}

/* ----------------------------------------------------- cue sheet utilities */

static bool cues_push(AnimCueSheet *cs, const AnimCue *c)
{
    if (cs->count >= cs->cap)
    {
        uint32_t nc  = cs->cap ? cs->cap * 2u : 32u;
        AnimCue *arr = (AnimCue *)realloc(cs->cues, (size_t)nc * sizeof *arr);
        if (!arr)
            return false;
        cs->cues = arr;
        cs->cap  = nc;
    }
    cs->cues[cs->count++] = *c;
    return true;
}

void anim_cues_free(AnimCueSheet *cs)
{
    if (!cs)
        return;
    free(cs->cues);
    memset(cs, 0, sizeof *cs);
}

float anim_cues_find(const AnimCueSheet *cs, const char *name, float fallback)
{
    uint32_t i;
    if (!cs || !name || !name[0])
        return fallback;
    for (i = 0u; i < cs->count; ++i)
    {
        if (strcmp(cs->cues[i].name, name) == 0)
            return cs->cues[i].time_sec;
    }
    return fallback;
}

float anim_cues_snap(const AnimCueSheet *cs, float time_sec, float tolerance)
{
    float    best = time_sec;
    float    bd   = tolerance >= 0.0f ? tolerance : 0.15f;
    uint32_t i;
    if (!cs)
        return time_sec;
    for (i = 0u; i < cs->count; ++i)
    {
        float d = fabsf(cs->cues[i].time_sec - time_sec);
        if (d <= bd)
        {
            bd   = d;
            best = cs->cues[i].time_sec;
        }
    }
    return best;
}

static void skip_ws(const char **p)
{
    while (**p && isspace((unsigned char)**p))
        (*p)++;
}

static bool parse_json_str(const char **p, char *out, size_t cap)
{
    size_t n = 0u;
    skip_ws(p);
    if (**p != '"')
        return false;
    (*p)++;
    while (**p && **p != '"')
    {
        char ch = *(*p)++;
        if (ch == '\\' && **p)
        {
            char esc = *(*p)++;
            if (esc == 'n') ch = '\n';
            else if (esc == 't') ch = '\t';
            else if (esc == 'r') ch = '\r';
            else ch = esc;
        }
        if (n + 1u < cap)
            out[n++] = ch;
    }
    if (**p == '"')
        (*p)++;
    if (cap > 0u)
        out[n] = '\0';
    return true;
}

static bool parse_json_num(const char **p, float *out)
{
    char *end = NULL;
    double v;
    skip_ws(p);
    v = strtod(*p, &end);
    if (end == *p)
        return false;
    *p   = end;
    *out = (float)v;
    return true;
}

static void skip_json_val(const char **p)
{
    int depth = 0;
    skip_ws(p);
    if (**p == '"')
    {
        char tmp[16];
        parse_json_str(p, tmp, sizeof tmp);
        return;
    }
    if (**p == '{' || **p == '[')
    {
        char open = **p, close_c = (open == '{') ? '}' : ']';
        (*p)++;
        depth = 1;
        while (**p && depth > 0)
        {
            if (**p == '"')
            {
                char tmp[16];
                parse_json_str(p, tmp, sizeof tmp);
                continue;
            }
            if (**p == open) depth++;
            else if (**p == close_c) depth--;
            (*p)++;
        }
        return;
    }
    while (**p && **p != ',' && **p != '}' && **p != ']' && !isspace((unsigned char)**p))
        (*p)++;
}

static void parse_json_cue_array(const char **p, AnimCueSheet *out, const char *prefix)
{
    uint32_t idx = 0u;
    skip_ws(p);
    if (**p != '[')
        return;
    (*p)++;
    while (**p)
    {
        skip_ws(p);
        if (**p == ']') { (*p)++; break; }
        if (**p == ',') { (*p)++; continue; }
        if (**p == '{')
        {
            AnimCue c;
            memset(&c, 0, sizeof c);
            (*p)++;
            while (**p)
            {
                char key[64];
                skip_ws(p);
                if (**p == '}') { (*p)++; break; }
                if (**p == ',') { (*p)++; continue; }
                if (!parse_json_str(p, key, sizeof key)) break;
                skip_ws(p);
                if (**p == ':') (*p)++;
                skip_ws(p);
                if (strcmp(key, "time") == 0 || strcmp(key, "start") == 0 || strcmp(key, "t") == 0)
                    parse_json_num(p, &c.time_sec);
                else if (strcmp(key, "end") == 0)
                    parse_json_num(p, &c.end_sec);
                else if (strcmp(key, "name") == 0 || strcmp(key, "id") == 0)
                    parse_json_str(p, c.name, sizeof c.name);
                else if (strcmp(key, "text") == 0 || strcmp(key, "caption") == 0)
                    parse_json_str(p, c.text, sizeof c.text);
                else
                    skip_json_val(p);
            }
            if (!c.name[0])
                snprintf(c.name, sizeof c.name, "%s%u", prefix, idx);
            if (c.end_sec < c.time_sec)
                c.end_sec = c.time_sec;
            cues_push(out, &c);
            idx++;
        }
        else
        {
            float t = 0.0f;
            if (parse_json_num(p, &t))
            {
                AnimCue c;
                memset(&c, 0, sizeof c);
                snprintf(c.name, sizeof c.name, "%s%u", prefix, idx++);
                c.time_sec = t;
                c.end_sec  = t;
                cues_push(out, &c);
            }
            else
            {
                skip_json_val(p);
            }
        }
    }
}

bool anim_cues_load_json(AnimCueSheet *out, const char *path)
{
    void       *buf = NULL;
    size_t      sz  = 0u;
    const char *p;

    if (!out || !path)
        return false;
    memset(out, 0, sizeof *out);
    if (!mu_files_read_all(path, &buf, &sz))
    {
        anim__set_error("anim_cues_load_json: cannot read '%s'", path);
        return false;
    }
    p = (const char *)buf;
    skip_ws(&p);
    if (*p == '[')
    {
        parse_json_cue_array(&p, out, "cue_");
    }
    else if (*p == '{')
    {
        p++;
        while (*p)
        {
            char key[64];
            skip_ws(&p);
            if (*p == '}') break;
            if (*p == ',') { p++; continue; }
            if (!parse_json_str(&p, key, sizeof key)) break;
            skip_ws(&p);
            if (*p == ':') p++;
            if (strcmp(key, "beats") == 0)      parse_json_cue_array(&p, out, "beat_");
            else if (strcmp(key, "cues") == 0 || strcmp(key, "markers") == 0 || strcmp(key, "captions") == 0)
                                                 parse_json_cue_array(&p, out, "cue_");
            else                                 skip_json_val(&p);
        }
    }
    free(buf);
    return out->count > 0u;
}

static uint16_t rd_u16le(const uint8_t *b) { return (uint16_t)(b[0] | ((uint16_t)b[1] << 8)); }
static uint32_t rd_u32le(const uint8_t *b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24); }

bool anim_cues_detect_wav_beats(AnimCueSheet *out, const char *wav_path, float min_gap_sec, float threshold)
{
    void          *buf = NULL;
    size_t         sz  = 0u, pos = 12u;
    const uint8_t *b;
    uint16_t       fmt_tag = 0u, ch = 0u, bps = 0u;
    uint32_t       sr = 0u, data_sz = 0u;
    const uint8_t *pcm = NULL;
    uint32_t       frames, hop, i, f, beat_i = 0u;
    float         *env;
    uint32_t       hops;
    float          prev = 0.0f, mean = 0.0f, last_t = -10.0f;
    float          mgap = min_gap_sec > 0.02f ? min_gap_sec : 0.25f;
    float          thr  = threshold > 0.5f ? threshold : 1.5f;

    if (!out || !wav_path)
        return false;
    memset(out, 0, sizeof *out);
    if (!mu_files_read_all(wav_path, &buf, &sz) || sz < 44u)
    {
        free(buf);
        anim__set_error("anim_cues_detect_wav_beats: invalid WAV '%s'", wav_path);
        return false;
    }
    b = (const uint8_t *)buf;
    if (memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WAVE", 4) != 0)
    {
        free(buf);
        anim__set_error("anim_cues_detect_wav_beats: not RIFF/WAVE '%s'", wav_path);
        return false;
    }
    while (pos + 8u <= sz)
    {
        uint32_t csz = rd_u32le(b + pos + 4u);
        if (pos + 8u + csz > sz) break;
        if (memcmp(b + pos, "fmt ", 4) == 0 && csz >= 16u)
        {
            fmt_tag = rd_u16le(b + pos + 8u);
            ch      = rd_u16le(b + pos + 10u);
            sr      = rd_u32le(b + pos + 12u);
            bps     = rd_u16le(b + pos + 22u);
        }
        else if (memcmp(b + pos, "data", 4) == 0)
        {
            pcm     = b + pos + 8u;
            data_sz = csz;
        }
        pos += 8u + csz + (csz & 1u);
    }
    if (!pcm || sr == 0u || ch == 0u || (fmt_tag != 1u && fmt_tag != 3u) ||
        (bps != 16u && bps != 32u))
    {
        free(buf);
        anim__set_error("anim_cues_detect_wav_beats: unsupported WAV format (need PCM16 or float32)");
        return false;
    }

    frames = data_sz / (uint32_t)((bps / 8u) * ch);
    hop    = MU_MAX(sr / 100u, 64u); /* 10 ms hop */
    hops   = frames / hop;
    if (hops == 0u)
    {
        free(buf);
        return false;
    }
    env = (float *)calloc(hops, sizeof *env);
    if (!env)
    {
        free(buf);
        return false;
    }
    for (i = 0u; i < hops; ++i)
    {
        float sum = 0.0f;
        for (f = 0u; f < hop; ++f)
        {
            uint32_t fi = i * hop + f;
            float    s  = 0.0f;
            if (fmt_tag == 1u && bps == 16u)
            {
                const int16_t *p16 = (const int16_t *)(pcm + (size_t)fi * ch * 2u);
                s = (float)p16[0] / 32768.0f;
            }
            else if (fmt_tag == 3u && bps == 32u)
            {
                const float *pf = (const float *)(pcm + (size_t)fi * ch * 4u);
                s = pf[0];
            }
            sum += s * s;
        }
        {
            float rms  = sqrtf(sum / (float)hop);
            float flux = MU_MAX(rms - prev, 0.0f);
            env[i] = flux;
            mean  += flux;
            prev   = rms;
        }
    }
    mean /= (float)hops;
    for (i = 1u; i + 1u < hops; ++i)
    {
        float t = (float)(i * hop) / (float)sr;
        if (env[i] > mean * thr && env[i] >= env[i - 1u] && env[i] >= env[i + 1u] && t - last_t >= mgap)
        {
            AnimCue c;
            memset(&c, 0, sizeof c);
            snprintf(c.name, sizeof c.name, "beat_%u", beat_i++);
            c.time_sec = t;
            c.end_sec  = t;
            cues_push(out, &c);
            last_t = t;
        }
    }
    free(env);
    free(buf);
    return true;
}

static void fmt_ts(float sec, bool vtt, char *out, size_t cap)
{
    int   ms_total = (int)MU_MAX(sec * 1000.0f + 0.5f, 0.0f);
    int   ms       = ms_total % 1000;
    int   s_total  = ms_total / 1000;
    int   ss       = s_total % 60;
    int   mm       = (s_total / 60) % 60;
    int   hh       = s_total / 3600;
    snprintf(out, cap, "%02d:%02d:%02d%c%03d", hh, mm, ss, vtt ? '.' : ',', ms);
}

static bool write_subs(const AnimCueSheet *cs, const char *path, bool vtt)
{
    FILE    *f;
    uint32_t i, idx = 1u;
    if (!cs || !path)
        return false;
    f = fopen(path, "w");
    if (!f)
    {
        anim__set_error("anim_subtitles_write: cannot open '%s'", path);
        return false;
    }
    if (vtt)
        fprintf(f, "WEBVTT\n\n");
    for (i = 0u; i < cs->count; ++i)
    {
        char t0[32], t1[32];
        float e;
        if (!cs->cues[i].text[0])
            continue;
        e = cs->cues[i].end_sec > cs->cues[i].time_sec
            ? cs->cues[i].end_sec
            : (i + 1u < cs->count ? cs->cues[i + 1u].time_sec : cs->cues[i].time_sec + 2.0f);
        fmt_ts(cs->cues[i].time_sec, vtt, t0, sizeof t0);
        fmt_ts(e, vtt, t1, sizeof t1);
        if (!vtt)
            fprintf(f, "%u\n", idx++);
        fprintf(f, "%s --> %s\n%s\n\n", t0, t1, cs->cues[i].text);
    }
    fclose(f);
    return true;
}

bool anim_subtitles_write_srt(const AnimCueSheet *cs, const char *path) { return write_subs(cs, path, false); }
bool anim_subtitles_write_vtt(const AnimCueSheet *cs, const char *path) { return write_subs(cs, path, true); }

static bool parse_ts_line(const char *line, float *t0, float *t1)
{
    int h0, m0, s0, ms0, h1, m1, s1, ms1;
    char sep0, sep1;
    if (sscanf(line, "%d:%d:%d%c%d --> %d:%d:%d%c%d",
               &h0, &m0, &s0, &sep0, &ms0, &h1, &m1, &s1, &sep1, &ms1) == 10)
    {
        *t0 = (float)(h0 * 3600 + m0 * 60 + s0) + (float)ms0 * 0.001f;
        *t1 = (float)(h1 * 3600 + m1 * 60 + s1) + (float)ms1 * 0.001f;
        return true;
    }
    return false;
}

bool anim_subtitles_load(AnimCueSheet *out, const char *path)
{
    FILE    *f;
    char     line[512];
    AnimCue  cur;
    bool     in_cue = false;
    uint32_t idx    = 0u;

    if (!out || !path)
        return false;
    memset(out, 0, sizeof *out);
    memset(&cur, 0, sizeof cur);
    f = fopen(path, "r");
    if (!f)
        return false;
    while (fgets(line, sizeof line, f))
    {
        size_t len = strlen(line);
        while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r'))
            line[--len] = '\0';
        if (len == 0u)
        {
            if (in_cue && cur.text[0])
            {
                snprintf(cur.name, sizeof cur.name, "sub_%u", idx++);
                cues_push(out, &cur);
            }
            memset(&cur, 0, sizeof cur);
            in_cue = false;
            continue;
        }
        if (!in_cue && parse_ts_line(line, &cur.time_sec, &cur.end_sec))
        {
            in_cue = true;
            continue;
        }
        if (in_cue)
        {
            size_t cl = strlen(cur.text);
            if (cl > 0u && cl + 1u < sizeof cur.text)
                cur.text[cl++] = ' ';
            snprintf(cur.text + cl, sizeof cur.text - cl, "%s", line);
        }
    }
    if (in_cue && cur.text[0])
    {
        snprintf(cur.name, sizeof cur.name, "sub_%u", idx++);
        cues_push(out, &cur);
    }
    fclose(f);
    return out->count > 0u;
}

typedef struct SubtitleOverlayCtx {
    float   *starts;
    float   *ends;
    AnimId  *items;
    uint32_t count;
} SubtitleOverlayCtx;

static void destroy_sub_ctx(void *p)
{
    SubtitleOverlayCtx *ctx = (SubtitleOverlayCtx *)p;
    free(ctx->starts);
    free(ctx->ends);
    free(ctx->items);
    free(ctx);
}

static void upd_subtitle_overlay(AnimScene *s, AnimId target, float dt, void *user)
{
    const SubtitleOverlayCtx *ctx = (const SubtitleOverlayCtx *)user;
    float    t = s->sim_time;
    uint32_t i;
    (void)target;
    (void)dt;
    for (i = 0u; i < ctx->count; ++i)
    {
        bool on = (t >= ctx->starts[i] && t < ctx->ends[i]);
        anim_set_opacity(s, ctx->items[i], on ? 1.0f : 0.0f, true);
    }
}

AnimId anim_subtitle_overlay(AnimScene *s, const AnimCueSheet *cs, const char *font_path,
                             float font_height, float bottom_margin)
{
    SubtitleOverlayCtx *ctx;
    AnimId              grp;
    uint32_t            i, n = 0u;
    float               fh  = font_height > 0.05f ? font_height : 0.28f;
    float               bm  = bottom_margin >= 0.0f ? bottom_margin : 0.35f;
    AnimRect            fr  = anim_scene_frame_rect(s, 0.0f);
    float               y   = fr.y_min + bm + 0.5f * fh;

    if (!s || !cs || cs->count == 0u)
        return ANIM_ID_NIL;
    for (i = 0u; i < cs->count; ++i)
        if (cs->cues[i].text[0]) n++;
    if (n == 0u)
        return ANIM_ID_NIL;

    ctx = (SubtitleOverlayCtx *)calloc(1, sizeof *ctx);
    if (!ctx)
        return ANIM_ID_NIL;
    ctx->starts = (float *)calloc(n, sizeof *ctx->starts);
    ctx->ends   = (float *)calloc(n, sizeof *ctx->ends);
    ctx->items  = (AnimId *)calloc(n, sizeof *ctx->items);
    if (!ctx->starts || !ctx->ends || !ctx->items)
    {
        destroy_sub_ctx(ctx);
        return ANIM_ID_NIL;
    }

    grp = anim_group(s, NULL, 0u);
    anim_set_fixed_in_frame(s, grp, true, true);
    for (i = 0u; i < cs->count; ++i)
    {
        AnimId txt, card;
        float  e;
        if (!cs->cues[i].text[0])
            continue;
        e = cs->cues[i].end_sec > cs->cues[i].time_sec
            ? cs->cues[i].end_sec
            : (i + 1u < cs->count ? cs->cues[i + 1u].time_sec : cs->cues[i].time_sec + 2.0f);
        txt  = anim_text(s, font_path, cs->cues[i].text, fh);
        anim_move_to(s, txt, ANIM_V3(0.0f, y, 0.02f));
        anim_set_color(s, txt, ANIM_WHITE, true);
        card = anim_wrap_box(s, txt, 0.14f, 0.08f, anim_rgba(0.03f, 0.04f, 0.08f, 0.78f), anim_rgba(0.0f, 0.0f, 0.0f, 0.0f), 0.0f);
        anim_set_fixed_in_frame(s, card, true, true);
        anim_set_opacity(s, card, (0.0f >= cs->cues[i].time_sec && 0.0f < e) ? 1.0f : 0.0f, true);
        anim_add_child(s, grp, card);
        ctx->starts[ctx->count] = cs->cues[i].time_sec;
        ctx->ends[ctx->count]   = e;
        ctx->items[ctx->count]  = card;
        ctx->count++;
    }
    anim__own_resource(s, ctx, destroy_sub_ctx);
    anim_add_updater(s, grp, upd_subtitle_overlay, ctx, NULL, 0u, NULL, 0u);
    return grp;
}

/* ------------------------------------------- typography & code storytelling */

AnimId anim_code_highlight_token(AnimScene *s, AnimId code_id, uint32_t line_1based,
                                 uint32_t col_start, uint32_t col_end, AnimColor highlight_color)
{
    const VMobCold *c = anim__cold(s, code_id);
    AnimVec3        mn, mx;
    float           lh = (c && c->is_code) ? c->code_line_h : 0.35f;
    float           cw = lh * 0.56f;
    float           x0, x1, y;
    AnimId          bar;
    uint32_t        c0 = MU_MIN(col_start, col_end);
    uint32_t        c1 = MU_MAX(col_start, col_end);

    if (!s || !ANIM_ID_VALID(code_id))
        return ANIM_ID_NIL;
    if (c1 == c0)
        c1 = c0 + 1u;
    anim_bbox_world(s, code_id, &mn, &mx);
    y   = mx.y - 0.35f - 0.5f * lh - (float)(line_1based > 0u ? line_1based - 1u : 0u) * lh;
    x0  = mn.x + 0.35f + (float)c0 * cw;
    x1  = mn.x + 0.35f + (float)c1 * cw;
    bar = anim_rounded_rect(s, MU_MAX(x1 - x0, cw * 0.8f), lh * 0.88f, 0.05f);
    anim_move_to(s, bar, ANIM_V3(0.5f * (x0 + x1), y, 0.0f));
    anim_set_fill(s, bar, highlight_color, false);
    anim_set_stroke(s, bar, anim_rgba(highlight_color.r, highlight_color.g, highlight_color.b, 0.9f), 1.6f, false);
    anim_set_z_index(s, bar, -0.15f, false);
    return bar;
}

AnimId anim_table_highlight_cell(AnimScene *s, AnimId table_id, uint32_t row, uint32_t col, AnimColor color)
{
    AnimId cell = anim_table_cell(s, table_id, row, col);
    AnimId box;
    if (!ANIM_ID_VALID(cell))
        return ANIM_ID_NIL;
    box = anim_surrounding_rect(s, cell, 0.08f, 0.05f);
    anim_set_fill(s, box, anim_rgba(color.r, color.g, color.b, 0.18f), false);
    anim_set_stroke(s, box, color, 2.4f, false);
    anim_set_z_index(s, box, -0.1f, false);
    return box;
}

static uint32_t split_lines(const char *src, const char ***out_lines)
{
    const char **lines = NULL;
    uint32_t     n = 0u, cap = 0u;
    const char  *p = src ? src : "";

    while (1)
    {
        const char *eol = strchr(p, '\n');
        size_t      len = eol ? (size_t)(eol - p) : strlen(p);
        char       *cp  = (char *)malloc(len + 1u);
        if (!cp) break;
        memcpy(cp, p, len);
        cp[len] = '\0';
        if (n >= cap)
        {
            uint32_t     nc = cap ? cap * 2u : 16u;
            const char **na = (const char **)realloc(lines, (size_t)nc * sizeof *na);
            if (!na) { free(cp); break; }
            lines = na;
            cap   = nc;
        }
        lines[n++] = cp;
        if (!eol) break;
        p = eol + 1;
    }
    *out_lines = lines;
    return n;
}

AnimId anim_code_diff(AnimScene *s, const char *font_path, const char *old_code, const char *new_code, float font_height)
{
    const char **old_l = NULL, **new_l = NULL;
    uint32_t     on = split_lines(old_code, &old_l);
    uint32_t     nn = split_lines(new_code, &new_l);
    uint32_t    *dp = (uint32_t *)calloc((size_t)(on + 1u) * (nn + 1u), sizeof *dp);
    uint32_t     i, j;
    AnimId       grp = anim_group(s, NULL, 0u);
    float        fh  = font_height > 0.08f ? font_height : 0.24f;
    float        lh  = fh * 1.65f;
    float        max_w = 2.0f;
    uint32_t     row = 0u;
    typedef struct DiffRow { char kind; const char *txt; } DiffRow;
    DiffRow     *rows = (DiffRow *)calloc((size_t)(on + nn + 1u), sizeof *rows);
    uint32_t     rn = 0u, k;

    if (!dp || !rows)
    {
        free(dp); free(rows);
        for (i = 0u; i < on; ++i) free((void *)old_l[i]);
        for (j = 0u; j < nn; ++j) free((void *)new_l[j]);
        free(old_l); free(new_l);
        return grp;
    }

    for (i = on; i > 0u; --i)
    {
        for (j = nn; j > 0u; --j)
        {
            if (strcmp(old_l[i - 1u], new_l[j - 1u]) == 0)
                dp[(i - 1u) * (nn + 1u) + (j - 1u)] = dp[i * (nn + 1u) + j] + 1u;
            else
                dp[(i - 1u) * (nn + 1u) + (j - 1u)] = MU_MAX(dp[i * (nn + 1u) + (j - 1u)], dp[(i - 1u) * (nn + 1u) + j]);
        }
    }
    i = 0u; j = 0u;
    while (i < on && j < nn)
    {
        if (strcmp(old_l[i], new_l[j]) == 0)
        {
            rows[rn++] = (DiffRow){ ' ', old_l[i] };
            i++; j++;
        }
        else if (dp[(i + 1u) * (nn + 1u) + j] >= dp[i * (nn + 1u) + (j + 1u)])
        {
            rows[rn++] = (DiffRow){ '-', old_l[i++] };
        }
        else
        {
            rows[rn++] = (DiffRow){ '+', new_l[j++] };
        }
    }
    while (i < on) rows[rn++] = (DiffRow){ '-', old_l[i++] };
    while (j < nn) rows[rn++] = (DiffRow){ '+', new_l[j++] };

    for (k = 0u; k < rn; ++k)
    {
        float est = (float)(strlen(rows[k].txt) + 6u) * fh * 0.62f;
        max_w = MU_MAX(max_w, est);
    }

    {
        float total_h = MU_MAX((float)rn * lh + 0.4f, 0.8f);
        float bg_w    = max_w + 0.6f;
        AnimId bg     = anim_rounded_rect(s, bg_w, total_h, 0.12f);
        anim_set_fill(s, bg, anim_rgba(0.05f, 0.07f, 0.11f, 0.94f), false);
        anim_set_stroke(s, bg, anim_rgba(0.28f, 0.34f, 0.46f, 0.9f), 1.8f, false);
        anim_add_child(s, grp, bg);

        for (k = 0u; k < rn; ++k)
        {
            char      buf[512];
            float     y = 0.5f * total_h - 0.25f - ((float)row + 0.5f) * lh;
            AnimColor fg = anim_hex(0xD8DEE9);
            AnimId    txt;
            snprintf(buf, sizeof buf, "%c %s", rows[k].kind, rows[k].txt);
            if (rows[k].kind == '+' || rows[k].kind == '-')
            {
                AnimId    hl = anim_rect(s, bg_w - 0.14f, lh * 0.92f);
                AnimColor hc = (rows[k].kind == '+') ? anim_rgba(0.12f, 0.55f, 0.28f, 0.32f)
                                                     : anim_rgba(0.75f, 0.18f, 0.22f, 0.32f);
                fg = (rows[k].kind == '+') ? anim_hex(0x7EE787) : anim_hex(0xFF7B72);
                anim_move_to(s, hl, ANIM_V3(0.0f, y, 0.005f));
                anim_set_fill(s, hl, hc, false);
                anim_set_stroke(s, hl, anim_rgba(0, 0, 0, 0), 0.0f, false);
                anim_add_child(s, grp, hl);
            }
            txt = anim_text(s, font_path, buf, fh);
            anim_set_color(s, txt, fg, true);
            anim_place_anchor(s, txt, ANIM_ANCHOR_LEFT, bg, ANIM_ANCHOR_LEFT,
                              ANIM_V3(0.25f, y, 0.02f));
            anim_add_child(s, grp, txt);
            row++;
        }
    }

    free(dp); free(rows);
    for (i = 0u; i < on; ++i) free((void *)old_l[i]);
    for (j = 0u; j < nn; ++j) free((void *)new_l[j]);
    free(old_l); free(new_l);
    return grp;
}

/* ------------------------------------------- diagram / flow auto-layouts */

static void add_ortho_arrow(AnimScene *s, AnimId grp, AnimVec3 p0, AnimVec3 p1,
                            bool horizontal, float mid_coord, AnimColor col, const char *label, const char *font_path)
{
    AnimVec3 m0, m1, d;
    AnimId   ln = anim_vmob_create(s);
    AnimId   tip;
    float    len;

    if (horizontal)
    {
        m0 = ANIM_V3(mid_coord, p0.y, 0.0f);
        m1 = ANIM_V3(mid_coord, p1.y, 0.0f);
    }
    else
    {
        m0 = ANIM_V3(p0.x, mid_coord, 0.0f);
        m1 = ANIM_V3(p1.x, mid_coord, 0.0f);
    }
    anim_vmob_begin_subpath(s, ln, p0);
    anim_vmob_line_to(s, ln, m0);
    anim_vmob_line_to(s, ln, m1);
    anim_vmob_line_to(s, ln, p1);
    anim_set_fill(s, ln, anim_rgba(0, 0, 0, 0), false);
    anim_set_stroke(s, ln, col, 2.2f, false);
    anim_add_child(s, grp, ln);

    d   = ANIM_V3(p1.x - m1.x, p1.y - m1.y, 0.0f);
    len = sqrtf(d.x * d.x + d.y * d.y);
    if (len < 1e-4f)
        d = horizontal ? ANIM_RIGHT : ANIM_DOWN;
    else
        d = ANIM_V3(d.x / len, d.y / len, 0.0f);
    tip = anim_arrow(s, ANIM_V3(p1.x - d.x * 0.22f, p1.y - d.y * 0.22f, 0.0f), p1, 0.18f, 0.14f);
    anim_set_color(s, tip, col, true);
    anim_add_child(s, grp, tip);

    if (label && label[0])
    {
        AnimId lt = anim_text(s, font_path, label, 0.20f);
        anim_move_to(s, lt, ANIM_V3(0.5f * (m0.x + m1.x), 0.5f * (m0.y + m1.y) + 0.16f, 0.02f));
        anim_set_color(s, lt, col, true);
        anim_add_child(s, grp, lt);
    }
}

AnimId anim_flowchart(AnimScene *s, const AnimFlowNode *nodes, uint32_t node_count,
                      const AnimFlowEdge *edges, uint32_t edge_count,
                      bool horizontal, float h_gap, float v_gap, const char *font_path)
{
    AnimId    grp = anim_group(s, NULL, 0u);
    uint32_t *layer, *order, *lcnt, *lpos;
    float    *bw, *bh, *lx, *ly;
    AnimId   *nmobs;
    uint32_t  i, j, pass, max_layer = 0u;
    float     hg = h_gap > 0.05f ? h_gap : 0.7f;
    float     vg = v_gap > 0.05f ? v_gap : 0.65f;

    if (!s || !nodes || node_count == 0u)
        return grp;
    layer = (uint32_t *)calloc(node_count, sizeof *layer);
    order = (uint32_t *)calloc(node_count, sizeof *order);
    lcnt  = (uint32_t *)calloc(node_count + 1u, sizeof *lcnt);
    lpos  = (uint32_t *)calloc(node_count + 1u, sizeof *lpos);
    bw    = (float *)calloc(node_count, sizeof *bw);
    bh    = (float *)calloc(node_count, sizeof *bh);
    lx    = (float *)calloc(node_count, sizeof *lx);
    ly    = (float *)calloc(node_count, sizeof *ly);
    nmobs = (AnimId *)calloc(node_count, sizeof *nmobs);
    if (!layer || !order || !lcnt || !lpos || !bw || !bh || !lx || !ly || !nmobs)
    {
        free(layer); free(order); free(lcnt); free(lpos); free(bw); free(bh); free(lx); free(ly); free(nmobs);
        return grp;
    }

    /* Longest-path Sugiyama layering (bounded iterations to tolerate cycles). */
    for (pass = 0u; pass < node_count; ++pass)
    {
        bool changed = false;
        for (i = 0u; i < edge_count; ++i)
        {
            uint32_t u = edges[i].from, v = edges[i].to;
            if (u < node_count && v < node_count && u != v && layer[v] < layer[u] + 1u && layer[u] + 1u < node_count)
            {
                layer[v] = layer[u] + 1u;
                changed  = true;
            }
        }
        if (!changed) break;
    }
    for (i = 0u; i < node_count; ++i)
    {
        max_layer = MU_MAX(max_layer, layer[i]);
        lcnt[layer[i]]++;
        order[i] = i;
    }

    /* Barycenter crossing-reduction sweep (2 iterations). */
    for (pass = 0u; pass < 2u; ++pass)
    {
        for (i = 0u; i < node_count; ++i)
        {
            float sum = 0.0f; uint32_t cnt = 0u;
            for (j = 0u; j < edge_count; ++j)
            {
                if (edges[j].to == i && edges[j].from < node_count)
                { sum += (float)order[edges[j].from]; cnt++; }
            }
            if (cnt > 0u) order[i] = (uint32_t)(sum / (float)cnt + 0.5f);
        }
    }

    /* Build auto-sized node boxes. */
    for (i = 0u; i < node_count; ++i)
    {
        const char *lbl = (nodes[i].label && nodes[i].label[0]) ? nodes[i].label : "Node";
        AnimColor   fl  = nodes[i].fill.a > 0.0f ? nodes[i].fill : anim_rgba(0.10f, 0.14f, 0.22f, 0.94f);
        AnimColor   st  = nodes[i].stroke.a > 0.0f ? nodes[i].stroke : ANIM_BLUE_C;
        AnimId      t   = anim_text(s, font_path, lbl, 0.26f);
        AnimVec3    mn, mx;
        anim_set_color(s, t, ANIM_WHITE, true);
        nmobs[i] = anim_wrap_box(s, t, 0.24f, 0.12f, fl, st, 2.2f);
        anim_bbox_world(s, nmobs[i], &mn, &mx);
        bw[i] = mx.x - mn.x;
        bh[i] = mx.y - mn.y;
        anim_add_child(s, grp, nmobs[i]);
    }

    /* Compute per-layer coordinates (centered). */
    {
        uint32_t L;
        float    cursor = 0.0f;
        for (L = 0u; L <= max_layer; ++L)
        {
            float span = 0.0f, thick = 0.0f, pos_c;
            uint32_t c = 0u;
            for (i = 0u; i < node_count; ++i)
            {
                if (layer[i] != L) continue;
                span  += horizontal ? bh[i] : bw[i];
                thick  = MU_MAX(thick, horizontal ? bw[i] : bh[i]);
                c++;
            }
            if (c > 1u)
                span += (horizontal ? vg : hg) * (float)(c - 1u);
            pos_c = -0.5f * span;
            for (i = 0u; i < node_count; ++i)
            {
                if (layer[i] != L) continue;
                if (horizontal)
                {
                    lx[i] = cursor + 0.5f * thick;
                    ly[i] = pos_c + 0.5f * bh[i];
                    pos_c += bh[i] + vg;
                }
                else
                {
                    lx[i] = pos_c + 0.5f * bw[i];
                    ly[i] = -cursor - 0.5f * thick;
                    pos_c += bw[i] + hg;
                }
            }
            cursor += thick + (horizontal ? hg : vg);
        }
        /* Center the whole diagram around origin. */
        {
            float mn_x = 1e30f, mx_x = -1e30f, mn_y = 1e30f, mx_y = -1e30f;
            for (i = 0u; i < node_count; ++i)
            {
                mn_x = MU_MIN(mn_x, lx[i] - 0.5f * bw[i]); mx_x = MU_MAX(mx_x, lx[i] + 0.5f * bw[i]);
                mn_y = MU_MIN(mn_y, ly[i] - 0.5f * bh[i]); mx_y = MU_MAX(mx_y, ly[i] + 0.5f * bh[i]);
            }
            for (i = 0u; i < node_count; ++i)
            {
                lx[i] -= 0.5f * (mn_x + mx_x);
                ly[i] -= 0.5f * (mn_y + mx_y);
                anim_move_to(s, nmobs[i], ANIM_V3(lx[i], ly[i], 0.02f));
            }
        }
    }

    /* Route orthogonal/Manhattan arrows in inter-layer channels. */
    for (i = 0u; i < edge_count; ++i)
    {
        uint32_t u = edges[i].from, v = edges[i].to;
        if (u >= node_count || v >= node_count || u == v)
            continue;
        {
            AnimColor col = edges[i].color.a > 0.0f ? edges[i].color : anim_rgba(0.65f, 0.72f, 0.82f, 1.0f);
            AnimVec3  p0, p1;
            float     mid;
            if (horizontal)
            {
                p0  = ANIM_V3(lx[u] + 0.5f * bw[u], ly[u], 0.0f);
                p1  = ANIM_V3(lx[v] - 0.5f * bw[v], ly[v], 0.0f);
                mid = 0.5f * (p0.x + p1.x);
            }
            else
            {
                p0  = ANIM_V3(lx[u], ly[u] - 0.5f * bh[u], 0.0f);
                p1  = ANIM_V3(lx[v], ly[v] + 0.5f * bh[v], 0.0f);
                mid = 0.5f * (p0.y + p1.y);
            }
            add_ortho_arrow(s, grp, p0, p1, horizontal, mid, col, edges[i].label, font_path);
        }
    }

    free(layer); free(order); free(lcnt); free(lpos); free(bw); free(bh); free(lx); free(ly); free(nmobs);
    return grp;
}

AnimId anim_sequence_diagram(AnimScene *s, const char *const *participants, uint32_t p_count,
                             const AnimSeqMessage *msgs, uint32_t msg_count,
                             float height, const char *font_path)
{
    AnimId   grp = anim_group(s, NULL, 0u);
    float    h   = height > 1.5f ? height : 4.2f;
    float    gap = 2.4f;
    float    x0  = -0.5f * gap * (float)(p_count > 1u ? (p_count - 1u) : 0u);
    float    top_y = 0.5f * h;
    float    bot_y = -0.5f * h;
    uint32_t i;

    if (!s || !participants || p_count == 0u)
        return grp;
    for (i = 0u; i < p_count; ++i)
    {
        float  x   = x0 + (float)i * gap;
        AnimId lbl = anim_text(s, font_path, participants[i] ? participants[i] : "P", 0.25f);
        AnimId box, life;
        anim_set_color(s, lbl, ANIM_WHITE, true);
        box = anim_wrap_box(s, lbl, 0.20f, 0.08f, anim_rgba(0.10f, 0.14f, 0.24f, 0.94f), ANIM_BLUE_C, 2.0f);
        anim_move_to(s, box, ANIM_V3(x, top_y, 0.02f));
        anim_add_child(s, grp, box);
        life = anim_dashed_line(s, ANIM_V3(x, top_y - 0.42f, -0.01f), ANIM_V3(x, bot_y, -0.01f), 0.18f, 0.14f);
        anim_set_stroke(s, life, anim_rgba(0.45f, 0.52f, 0.65f, 0.7f), 1.6f, false);
        anim_add_child(s, grp, life);
    }
    for (i = 0u; i < msg_count; ++i)
    {
        uint32_t  u = msgs[i].from, v = msgs[i].to;
        float     y = (top_y - 0.9f) - ((float)i + 0.5f) * ((h - 1.2f) / (float)MU_MAX(msg_count, 1u));
        AnimColor col = msgs[i].color.a > 0.0f ? msgs[i].color : ANIM_YELLOW;
        float     xu, xv;
        if (u >= p_count || v >= p_count) continue;
        xu = x0 + (float)u * gap;
        xv = x0 + (float)v * gap;
        if (u == v)
        {
            AnimId lp = anim_vmob_create(s);
            anim_vmob_begin_subpath(s, lp, ANIM_V3(xu, y + 0.12f, 0.0f));
            anim_vmob_line_to(s, lp, ANIM_V3(xu + 0.65f, y + 0.12f, 0.0f));
            anim_vmob_line_to(s, lp, ANIM_V3(xu + 0.65f, y - 0.18f, 0.0f));
            anim_vmob_line_to(s, lp, ANIM_V3(xu, y - 0.18f, 0.0f));
            anim_set_fill(s, lp, anim_rgba(0, 0, 0, 0), false);
            anim_set_stroke(s, lp, col, 2.0f, false);
            anim_add_child(s, grp, lp);
        }
        else
        {
            AnimId ar = anim_arrow(s, ANIM_V3(xu, y, 0.01f), ANIM_V3(xv, y, 0.01f), 0.20f, 0.14f);
            anim_set_color(s, ar, col, true);
            anim_add_child(s, grp, ar);
        }
        if (msgs[i].label && msgs[i].label[0])
        {
            AnimId lt = anim_text(s, font_path, msgs[i].label, 0.20f);
            anim_move_to(s, lt, ANIM_V3(u == v ? (xu + 0.95f) : (0.5f * (xu + xv)), y + 0.22f, 0.02f));
            anim_set_color(s, lt, col, true);
            anim_add_child(s, grp, lt);
        }
    }
    return grp;
}

AnimId anim_timeline_axis(AnimScene *s, const AnimTimelineEvent *events, uint32_t count,
                          float width, AnimColor accent, const char *font_path)
{
    AnimId    grp = anim_group(s, NULL, 0u);
    float     w   = width > 1.0f ? width : 10.0f;
    AnimColor acc = accent.a > 0.0f ? accent : ANIM_TEAL;
    AnimId    ax;
    uint32_t  i;

    if (!s || !events || count == 0u)
        return grp;
    ax = anim_arrow(s, ANIM_V3(-0.5f * w, 0.0f, 0.0f), ANIM_V3(0.5f * w, 0.0f, 0.0f), 0.26f, 0.18f);
    anim_set_color(s, ax, acc, true);
    anim_add_child(s, grp, ax);

    for (i = 0u; i < count; ++i)
    {
        float     u   = count > 1u ? ((float)i / (float)(count - 1u)) : 0.5f;
        float     x   = -0.45f * w + u * 0.90f * w;
        float     dir = (i % 2u == 0u) ? 1.0f : -1.0f;
        AnimColor col = events[i].color.a > 0.0f ? events[i].color : acc;
        AnimId    dot = anim_dot(s, ANIM_V3(x, 0.0f, 0.02f), 0.09f);
        AnimId    stk = anim_line(s, ANIM_V3(x, 0.0f, 0.0f), ANIM_V3(x, dir * 0.65f, 0.0f));
        anim_set_fill(s, dot, col, false);
        anim_set_stroke(s, stk, col, 2.0f, false);
        anim_add_child(s, grp, dot);
        anim_add_child(s, grp, stk);
        if (events[i].date_label && events[i].date_label[0])
        {
            AnimId dt = anim_text(s, font_path, events[i].date_label, 0.22f);
            anim_move_to(s, dt, ANIM_V3(x, -dir * 0.30f, 0.02f));
            anim_set_color(s, dt, col, true);
            anim_add_child(s, grp, dt);
        }
        if (events[i].title && events[i].title[0])
        {
            AnimId tt = anim_text(s, font_path, events[i].title, 0.22f);
            anim_move_to(s, tt, ANIM_V3(x, dir * 0.92f, 0.02f));
            anim_set_color(s, tt, ANIM_WHITE, true);
            anim_add_child(s, grp, tt);
        }
    }
    return grp;
}

/* ---------------- Batch 3: shader BG, spotlight/lens, masks, trails, 3D & data-viz */

void anim_scene_set_bg_shader(AnimScene *s, AnimBgShaderMode mode, float intensity, float scale)
{
    if (!s) return;
    s->bg_shader_mode      = (uint8_t)mode;
    s->bg_shader_intensity = MU_CLAMP(intensity, 0.0f, 1.0f);
    s->bg_shader_scale     = scale > 0.05f ? scale : 1.0f;
}

void anim_scene_set_spotlight(AnimScene *s, bool enable, AnimVec3 center_world, float radius_world, float dim)
{
    if (!s) return;
    s->spotlight_enable     = enable;
    s->spotlight_magnify    = false;
    s->spotlight_center     = center_world;
    s->spotlight_radius     = radius_world;
    s->spotlight_dim_or_mag = MU_CLAMP(dim, 0.0f, 1.0f);
}

void anim_scene_set_lens_magnifier(AnimScene *s, bool enable, AnimVec3 center_world, float radius_world, float zoom)
{
    if (!s) return;
    s->spotlight_enable     = enable;
    s->spotlight_magnify    = true;
    s->spotlight_center     = center_world;
    s->spotlight_radius     = radius_world;
    s->spotlight_dim_or_mag = MU_MAX(zoom, 1.15f);
}

void anim_scene_set_clip_plane(AnimScene *s, bool enable, AnimVec3 normal, AnimVec3 point_on_plane)
{
    float nl;
    if (!s) return;
    s->clip_plane_enabled = enable;
    nl = sqrtf(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
    if (nl > 1e-5f)
    {
        s->clip_plane_normal = ANIM_V3(normal.x / nl, normal.y / nl, normal.z / nl);
        s->clip_plane_offset = -(s->clip_plane_normal.x * point_on_plane.x +
                                 s->clip_plane_normal.y * point_on_plane.y +
                                 s->clip_plane_normal.z * point_on_plane.z);
    }
    else
    {
        s->clip_plane_enabled = false;
    }
}

AnimId anim_mask_shape(AnimScene *s, AnimId target, AnimId mask_mob, bool inverted)
{
    if (!s || !ANIM_ID_VALID(target) || !ANIM_ID_VALID(mask_mob))
        return ANIM_ID_NIL;
    return anim_bool_op(s, target, mask_mob, inverted ? ANIM_BOOL_DIFFERENCE : ANIM_BOOL_INTERSECT);
}

typedef struct MotionTrailCtx {
    AnimId    target;
    AnimId   *ghosts;
    AnimVec3 *history;
    uint32_t  count;
    uint32_t  head;
    float     decay;
    bool      primed;
} MotionTrailCtx;

static void destroy_trail_ctx(void *p)
{
    MotionTrailCtx *ctx = (MotionTrailCtx *)p;
    free(ctx->ghosts);
    free(ctx->history);
    free(ctx);
}

static void upd_motion_trail(AnimScene *s, AnimId grp, float dt, void *user)
{
    MotionTrailCtx *ctx = (MotionTrailCtx *)user;
    AnimVec3 cur = anim_center(s, ctx->target);
    uint32_t i;
    (void)grp;
    (void)dt;
    if (!ctx->primed)
    {
        for (i = 0u; i < ctx->count; ++i)
            ctx->history[i] = cur;
        ctx->primed = true;
    }
    ctx->history[ctx->head] = cur;
    for (i = 0u; i < ctx->count; ++i)
    {
        uint32_t idx = (ctx->head + ctx->count - i) % ctx->count;
        float    op  = powf(ctx->decay, (float)(i + 1u));
        anim_move_to(s, ctx->ghosts[i], ctx->history[idx]);
        anim_set_opacity(s, ctx->ghosts[i], op, true);
    }
    ctx->head = (ctx->head + 1u) % ctx->count;
}

AnimId anim_motion_trail(AnimScene *s, AnimId target, uint32_t ghost_count, float opacity_decay, AnimColor tint)
{
    uint32_t        n   = MU_CLAMP(ghost_count, 1u, 32u);
    float           dec = MU_CLAMP(opacity_decay, 0.2f, 0.95f);
    AnimId          grp = anim_group(s, NULL, 0u);
    MotionTrailCtx *ctx = (MotionTrailCtx *)calloc(1, sizeof *ctx);
    uint32_t        i;
    if (!s || !ANIM_ID_VALID(target) || !ctx)
    {
        free(ctx);
        return grp;
    }
    ctx->ghosts  = (AnimId *)calloc(n, sizeof *ctx->ghosts);
    ctx->history = (AnimVec3 *)calloc(n, sizeof *ctx->history);
    ctx->target  = target;
    ctx->count   = n;
    ctx->decay   = dec;
    if (!ctx->ghosts || !ctx->history)
    {
        destroy_trail_ctx(ctx);
        return grp;
    }
    for (i = 0u; i < n; ++i)
    {
        AnimId g = anim_vmob_clone(s, target);
        if (tint.a > 0.0f)
            anim_set_color(s, g, tint, true);
        anim_set_opacity(s, g, powf(dec, (float)(i + 1u)), true);
        anim_set_z_index(s, g, -0.01f * (float)(i + 1u), true);
        anim_add_child(s, grp, g);
        ctx->ghosts[i] = g;
    }
    anim__own_resource(s, ctx, destroy_trail_ctx);
    anim_add_updater(s, grp, upd_motion_trail, ctx, &target, 1u, NULL, 0u);
    return grp;
}

AnimId anim_label3d(AnimScene *s, const char *text, const char *font_path, AnimVec3 world_pos, float height, AnimColor color)
{
    AnimId t = anim_text(s, font_path, text ? text : "", height > 0.05f ? height : 0.30f);
    anim_move_to(s, t, world_pos);
    anim_set_color(s, t, color.a > 0.0f ? color : ANIM_WHITE, true);
    anim_set_billboard(s, t, true, true);
    return t;
}

typedef struct SplineFlyCtx {
    AnimVec3 *eyes;
    AnimVec3 *targets;
    uint32_t  count;
    float     duration;
} SplineFlyCtx;

static void destroy_spline_fly_ctx(void *p)
{
    SplineFlyCtx *c = (SplineFlyCtx *)p;
    free(c->eyes);
    free(c->targets);
    free(c);
}

static AnimVec3 catmull_rom_v3(const AnimVec3 *pts, uint32_t n, float u)
{
    float    ft  = MU_CLAMP(u, 0.0f, 1.0f) * (float)(n - 1u);
    uint32_t i1  = (uint32_t)floorf(ft);
    uint32_t i0, i2, i3;
    float    t, t2, t3;
    AnimVec3 p0, p1, p2, p3;
    if (n == 1u) return pts[0];
    if (i1 >= n - 1u) i1 = n - 2u;
    i0 = (i1 > 0u) ? (i1 - 1u) : 0u;
    i2 = i1 + 1u;
    i3 = (i2 + 1u < n) ? (i2 + 1u) : (n - 1u);
    t  = ft - (float)i1;
    t2 = t * t;
    t3 = t2 * t;
    p0 = pts[i0]; p1 = pts[i1]; p2 = pts[i2]; p3 = pts[i3];
    return ANIM_V3(
        0.5f * ((2.0f * p1.x) + (-p0.x + p2.x) * t + (2.0f * p0.x - 5.0f * p1.x + 4.0f * p2.x - p3.x) * t2 + (-p0.x + 3.0f * p1.x - 3.0f * p2.x + p3.x) * t3),
        0.5f * ((2.0f * p1.y) + (-p0.y + p2.y) * t + (2.0f * p0.y - 5.0f * p1.y + 4.0f * p2.y - p3.y) * t2 + (-p0.y + 3.0f * p1.y - 3.0f * p2.y + p3.y) * t3),
        0.5f * ((2.0f * p1.z) + (-p0.z + p2.z) * t + (2.0f * p0.z - 5.0f * p1.z + 4.0f * p2.z - p3.z) * t2 + (-p0.z + 3.0f * p1.z - 3.0f * p2.z + p3.z) * t3));
}

static void upd_spline_fly(AnimScene *s, AnimId dummy, float dt, void *user)
{
    const SplineFlyCtx *c = (const SplineFlyCtx *)user;
    float u = c->duration > 1e-4f ? MU_CLAMP(s->sim_time / c->duration, 0.0f, 1.0f) : 1.0f;
    (void)dummy;
    (void)dt;
    s->camera.pos    = catmull_rom_v3(c->eyes, c->count, u);
    s->camera.target = catmull_rom_v3(c->targets, c->count, u);
}

void anim_camera_spline_fly(AnimScene *s, const AnimVec3 *eyes, const AnimVec3 *targets, uint32_t count, float duration)
{
    SplineFlyCtx *c;
    AnimId        anchor;
    if (!s || !eyes || !targets || count < 2u)
        return;
    c = (SplineFlyCtx *)calloc(1, sizeof *c);
    if (!c) return;
    c->eyes    = (AnimVec3 *)malloc((size_t)count * sizeof *c->eyes);
    c->targets = (AnimVec3 *)malloc((size_t)count * sizeof *c->targets);
    if (!c->eyes || !c->targets) { destroy_spline_fly_ctx(c); return; }
    memcpy(c->eyes, eyes, (size_t)count * sizeof *eyes);
    memcpy(c->targets, targets, (size_t)count * sizeof *targets);
    c->count    = count;
    c->duration = duration > 0.05f ? duration : 4.0f;
    anchor      = anim_group(s, NULL, 0u);
    anim__own_resource(s, c, destroy_spline_fly_ctx);
    anim_add_updater(s, anchor, upd_spline_fly, c, NULL, 0u, NULL, 0u);
}

/* ------------------------------------------- CSV chart race & matrix viz */

static char *dup_trimmed(const char *s, size_t len)
{
    char *out;
    while (len > 0u && isspace((unsigned char)*s)) { s++; len--; }
    while (len > 0u && isspace((unsigned char)s[len - 1u])) { len--; }
    out = (char *)malloc(len + 1u);
    if (out)
    {
        memcpy(out, s, len);
        out[len] = '\0';
    }
    return out;
}

bool anim_chart_load_csv(AnimChartData *out, const char *path)
{
    void       *buf = NULL;
    size_t      sz  = 0u;
    const char *p, *eol;
    uint32_t    cols = 0u, rows = 0u, r = 0u, c;

    if (!out || !path) return false;
    memset(out, 0, sizeof *out);
    if (!mu_files_read_all(path, &buf, &sz) || sz == 0u)
    {
        free(buf);
        anim__set_error("anim_chart_load_csv: cannot read '%s'", path);
        return false;
    }
    p = (const char *)buf;
    eol = strchr(p, '\n');
    if (!eol) eol = p + strlen(p);
    /* Parse header: time,series1,series2,... */
    {
        const char *q = p;
        uint32_t    idx = 0u;
        while (q <= eol)
        {
            const char *cm = (const char *)memchr(q, ',', (size_t)(eol - q));
            const char *end = cm ? cm : eol;
            if (idx > 0u)
            {
                char **ns = (char **)realloc(out->series, (size_t)(cols + 1u) * sizeof *ns);
                if (ns) { out->series = ns; out->series[cols++] = dup_trimmed(q, (size_t)(end - q)); }
            }
            if (!cm) break;
            q = cm + 1;
            idx++;
        }
    }
    if (cols == 0u) { free(buf); anim_chart_free(out); return false; }

    /* Count data rows */
    {
        const char *rp = *eol ? eol + 1 : eol;
        while (*rp)
        {
            const char *re = strchr(rp, '\n');
            if (!re) re = rp + strlen(rp);
            if (re > rp) rows++;
            rp = *re ? re + 1 : re;
        }
    }
    out->rows   = rows;
    out->cols   = cols;
    out->labels = (char **)calloc(MU_MAX(rows, 1u), sizeof *out->labels);
    out->values = (float *)calloc(MU_MAX(rows * cols, 1u), sizeof *out->values);

    p = *eol ? eol + 1 : eol;
    while (*p && r < rows)
    {
        const char *re = strchr(p, '\n');
        const char *q  = p;
        if (!re) re = p + strlen(p);
        if (re > p)
        {
            c = 0u;
            while (q <= re)
            {
                const char *cm = (const char *)memchr(q, ',', (size_t)(re - q));
                const char *end = cm ? cm : re;
                if (c == 0u)
                    out->labels[r] = dup_trimmed(q, (size_t)(end - q));
                else if (c - 1u < cols)
                    out->values[r * cols + (c - 1u)] = (float)atof(q);
                if (!cm) break;
                q = cm + 1;
                c++;
            }
            r++;
        }
        p = *re ? re + 1 : re;
    }
    free(buf);
    return out->rows > 0u && out->cols > 0u;
}

void anim_chart_free(AnimChartData *d)
{
    uint32_t i;
    if (!d) return;
    for (i = 0u; i < d->rows; ++i) free(d->labels[i]);
    for (i = 0u; i < d->cols; ++i) free(d->series[i]);
    free(d->labels);
    free(d->series);
    free(d->values);
    memset(d, 0, sizeof *d);
}

typedef struct ChartRaceCtx {
    float    *values;
    uint32_t  rows;
    uint32_t  cols;
    uint32_t  max_bars;
    float     duration;
    AnimRect  rect;
    AnimId   *bars;
    AnimId   *names;
} ChartRaceCtx;

static void destroy_chart_race_ctx(void *p)
{
    ChartRaceCtx *c = (ChartRaceCtx *)p;
    free(c->values);
    free(c->bars);
    free(c->names);
    free(c);
}

static void upd_chart_race(AnimScene *s, AnimId grp, float dt, void *user)
{
    const ChartRaceCtx *c = (const ChartRaceCtx *)user;
    float    u  = c->duration > 1e-4f ? MU_CLAMP(s->sim_time / c->duration, 0.0f, 1.0f) : 1.0f;
    float    fr = u * (float)(c->rows > 1u ? (c->rows - 1u) : 0u);
    uint32_t r0 = (uint32_t)floorf(fr);
    uint32_t r1 = MU_MIN(r0 + 1u, c->rows > 0u ? c->rows - 1u : 0u);
    float    a  = fr - (float)r0;
    float    mxv = 1e-3f;
    uint32_t i, j;
    uint32_t *ord = (uint32_t *)malloc((size_t)c->cols * sizeof *ord);
    float    *cur = (float *)malloc((size_t)c->cols * sizeof *cur);
    (void)grp;
    (void)dt;
    if (!ord || !cur) { free(ord); free(cur); return; }

    for (i = 0u; i < c->cols; ++i)
    {
        float v0 = c->values[r0 * c->cols + i];
        float v1 = c->values[r1 * c->cols + i];
        cur[i] = v0 + (v1 - v0) * a;
        mxv    = MU_MAX(mxv, cur[i]);
        ord[i] = i;
    }
    for (i = 0u; i < c->cols; ++i)
    {
        for (j = i + 1u; j < c->cols; ++j)
        {
            if (cur[ord[j]] > cur[ord[i]])
            { uint32_t tmp = ord[i]; ord[i] = ord[j]; ord[j] = tmp; }
        }
    }
    {
        float    w      = MU_MAX((c->rect.x_max - c->rect.x_min) - 1.8f, 1.0f);
        float    h      = MU_MAX(c->rect.y_max - c->rect.y_min, 1.0f);
        uint32_t nb     = MU_MIN(c->max_bars, c->cols);
        float    slot_h = h / (float)MU_MAX(nb, 1u);
        for (i = 0u; i < c->cols; ++i)
        {
            uint32_t si = ord[i];
            if (i < nb)
            {
                float frac = MU_CLAMP(cur[si] / mxv, 0.02f, 1.0f);
                float bw   = w * frac;
                float y    = c->rect.y_max - ((float)i + 0.5f) * slot_h;
                float x0   = c->rect.x_min + 1.5f;
                anim_set_opacity(s, c->bars[si], 1.0f, true);
                anim_set_opacity(s, c->names[si], 1.0f, true);
                anim_scale_vec(s, c->bars[si], ANIM_V3(bw, 1.0f, 1.0f));
                anim_move_to(s, c->bars[si], ANIM_V3(x0 + 0.5f * bw, y, 0.0f));
                anim_place_anchor(s, c->names[si], ANIM_ANCHOR_RIGHT, c->bars[si], ANIM_ANCHOR_LEFT, ANIM_V3(-0.18f, 0.0f, 0.01f));
            }
            else
            {
                anim_set_opacity(s, c->bars[si], 0.0f, true);
                anim_set_opacity(s, c->names[si], 0.0f, true);
            }
        }
    }
    free(ord);
    free(cur);
}

AnimId anim_bar_chart_race(AnimScene *s, const AnimChartData *data, const char *font_path,
                           AnimRect rect, uint32_t max_bars, float duration)
{
    static const uint32_t PAL[6] = { 0x38BDF8, 0xF59E0B, 0x10B981, 0xF43F5E, 0xA855F7, 0x22D3EE };
    AnimId        grp = anim_group(s, NULL, 0u);
    ChartRaceCtx *c;
    uint32_t      i;
    float         h, slot_h;
    if (!s || !data || data->rows == 0u || data->cols == 0u)
        return grp;
    c = (ChartRaceCtx *)calloc(1, sizeof *c);
    if (!c) return grp;
    c->values   = (float *)malloc((size_t)data->rows * data->cols * sizeof *c->values);
    c->bars     = (AnimId *)calloc(data->cols, sizeof *c->bars);
    c->names    = (AnimId *)calloc(data->cols, sizeof *c->names);
    if (!c->values || !c->bars || !c->names) { destroy_chart_race_ctx(c); return grp; }
    memcpy(c->values, data->values, (size_t)data->rows * data->cols * sizeof *c->values);
    c->rows     = data->rows;
    c->cols     = data->cols;
    c->max_bars = max_bars ? max_bars : MU_MIN(data->cols, 8u);
    c->duration = duration > 0.1f ? duration : 6.0f;
    c->rect     = rect;
    h           = MU_MAX(rect.y_max - rect.y_min, 1.0f);
    slot_h      = h / (float)MU_MAX(MU_MIN(c->max_bars, c->cols), 1u);
    for (i = 0u; i < data->cols; ++i)
    {
        AnimColor col = anim_hex(PAL[i % 6u]);
        AnimId    b   = anim_rect(s, 1.0f, slot_h * 0.65f);
        AnimId    nm  = anim_text(s, font_path, data->series[i] ? data->series[i] : "S", MU_MIN(slot_h * 0.42f, 0.28f));
        anim_set_fill(s, b, col, false);
        anim_set_stroke(s, b, anim_rgba(0, 0, 0, 0), 0.0f, false);
        anim_set_color(s, nm, ANIM_WHITE, true);
        anim_add_child(s, grp, b);
        anim_add_child(s, grp, nm);
        c->bars[i]  = b;
        c->names[i] = nm;
    }
    upd_chart_race(s, grp, 0.0f, c);
    anim__own_resource(s, c, destroy_chart_race_ctx);
    anim_add_updater(s, grp, upd_chart_race, c, NULL, 0u, NULL, 0u);
    return grp;
}

static AnimId build_mat_block(AnimScene *s, const float *M, uint32_t rows, uint32_t cols,
                              int hi_r, int hi_c, AnimColor hi_col, const char *font_path)
{
    AnimId   grp = anim_group(s, NULL, 0u);
    float    cw = 0.85f, ch = 0.56f;
    float    w = (float)cols * cw + 0.35f;
    float    h = (float)rows * ch + 0.30f;
    uint32_t r, c;
    AnimId   bg = anim_rounded_rect(s, w, h, 0.08f);
    anim_set_fill(s, bg, anim_rgba(0.08f, 0.11f, 0.18f, 0.88f), false);
    anim_set_stroke(s, bg, anim_rgba(0.45f, 0.58f, 0.78f, 0.9f), 2.0f, false);
    anim_add_child(s, grp, bg);
    for (r = 0u; r < rows; ++r)
    {
        for (c = 0u; c < cols; ++c)
        {
            char   buf[32];
            float  x = -0.5f * ((float)cols - 1.0f) * cw + (float)c * cw;
            float  y =  0.5f * ((float)rows - 1.0f) * ch - (float)r * ch;
            AnimId t;
            bool   hi = (hi_r >= 0 && (int)r == hi_r) || (hi_c >= 0 && (int)c == hi_c);
            if (hi)
            {
                AnimId hl = anim_rounded_rect(s, cw * 0.88f, ch * 0.80f, 0.05f);
                anim_move_to(s, hl, ANIM_V3(x, y, 0.005f));
                anim_set_fill(s, hl, anim_rgba(hi_col.r, hi_col.g, hi_col.b, 0.28f), false);
                anim_set_stroke(s, hl, hi_col, 1.5f, false);
                anim_add_child(s, grp, hl);
            }
            snprintf(buf, sizeof buf, "%.2g", (double)M[r * cols + c]);
            t = anim_text(s, font_path, buf, 0.24f);
            anim_move_to(s, t, ANIM_V3(x, y, 0.02f));
            anim_set_color(s, t, hi ? hi_col : ANIM_WHITE, true);
            anim_add_child(s, grp, t);
        }
    }
    return grp;
}

AnimId anim_matrix_mul_viz(AnimScene *s, const float *A, const float *B,
                           uint32_t rows_a, uint32_t cols_a, uint32_t cols_b,
                           int hi_row, int hi_col, const char *font_path)
{
    float *C = (float *)calloc((size_t)rows_a * cols_b, sizeof *C);
    uint32_t r, c, k;
    AnimId grp = anim_group(s, NULL, 0u);
    AnimId ma, mb, mc, mul_sym, eq_sym;
    AnimId kids[5];
    AnimLayoutOpts opts = { .gap = 0.28f, .align = ANIM_LAYOUT_ALIGN_CENTER, .justify = ANIM_JUSTIFY_CENTER };
    if (!s || !A || !B || rows_a == 0u || cols_a == 0u || cols_b == 0u || !C)
    {
        free(C);
        return grp;
    }
    for (r = 0u; r < rows_a; ++r)
        for (c = 0u; c < cols_b; ++c)
            for (k = 0u; k < cols_a; ++k)
                C[r * cols_b + c] += A[r * cols_a + k] * B[k * cols_b + c];

    ma      = build_mat_block(s, A, rows_a, cols_a, hi_row, -1, ANIM_BLUE_C, font_path);
    mul_sym = anim_text(s, font_path, "x", 0.34f);
    mb      = build_mat_block(s, B, cols_a, cols_b, -1, hi_col, ANIM_GOLD, font_path);
    eq_sym  = anim_text(s, font_path, "=", 0.34f);
    mc      = build_mat_block(s, C, rows_a, cols_b, hi_row, hi_col, ANIM_GREEN, font_path);
    free(C);
    anim_set_color(s, mul_sym, ANIM_WHITE, true);
    anim_set_color(s, eq_sym, ANIM_WHITE, true);
    kids[0] = ma; kids[1] = mul_sym; kids[2] = mb; kids[3] = eq_sym; kids[4] = mc;
    anim_layout_row(s, kids, 5u, &opts);
    for (k = 0u; k < 5u; ++k)
        anim_add_child(s, grp, kids[k]);
    return grp;
}
