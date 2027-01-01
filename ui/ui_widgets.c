#include "ui_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Vector Drawing Helpers (LVGL v9 native draw descriptors)
 * ========================================================================= */
static void polar_xy(float cx, float cy, float r, float deg_from_12, float *ox, float *oy) {
    float rad = (deg_from_12 - 90.0f) * (float)(M_PI / 180.0);
    *ox = cx + r * cosf(rad);
    *oy = cy + r * sinf(rad);
}

static float to_lv_angle(float deg_from_12) {
    if (!isfinite(deg_from_12)) return 0.0f;
    float a = fmodf(deg_from_12 + 270.0f, 360.0f);
    if (a < 0.0f) a += 360.0f;
    /* Round to nearest degree before LVGL's (int32_t) cast in lv_draw_sw_arc so
       values like 206.99999f (12.2V) never truncate down to 206 deg. */
    a = roundf(a);
    if (a >= 360.0f) a -= 360.0f;
    return a;
}

static float snap_angle_12(float deg_from_12) {
    return isfinite(deg_from_12) ? roundf(deg_from_12) : 0.0f;
}

static void draw_arc_segment(lv_layer_t *layer, int32_t cx, int32_t cy, uint16_t radius,
                             float start_12, float end_12, lv_color_t color,
                             int32_t width, lv_opa_t opa) {
    if (end_12 <= start_12 + 0.25f) return;
    lv_draw_arc_dsc_t dsc;
    lv_draw_arc_dsc_init(&dsc);
    dsc.center.x = cx;
    dsc.center.y = cy;
    dsc.radius   = radius;
    dsc.color    = color;
    dsc.width    = width;
    dsc.opa      = opa;
    dsc.rounded  = 0;
    dsc.start_angle = to_lv_angle(start_12);
    dsc.end_angle   = to_lv_angle(end_12);
    lv_draw_arc(layer, &dsc);
}

static void draw_centered_text(lv_layer_t *layer, float cx, float cy, const char *txt,
                               const lv_font_t *font, lv_color_t color, lv_opa_t opa) {
    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.color      = color;
    ld.font       = font;
    ld.opa        = opa;
    ld.align      = LV_TEXT_ALIGN_CENTER;
    ld.text       = txt;
    ld.text_local = 1;

    lv_area_t area;
    int32_t hw = 48;
    int32_t hh = (int32_t)(font->line_height / 2) + 2;
    area.x1 = (int32_t)lroundf(cx) - hw;
    area.x2 = (int32_t)lroundf(cx) + hw;
    area.y1 = (int32_t)lroundf(cy) - hh;
    area.y2 = (int32_t)lroundf(cy) + hh;
    lv_draw_label(layer, &ld, &area);
}

static void draw_circle_filled(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t r,
                               lv_color_t bg, lv_opa_t bg_opa,
                               lv_color_t border, int32_t border_w, lv_opa_t border_opa) {
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.radius       = LV_RADIUS_CIRCLE;
    rd.bg_color     = bg;
    rd.bg_opa       = bg_opa;
    rd.border_color = border;
    rd.border_width = border_w;
    rd.border_opa   = border_opa;

    lv_area_t a = { cx - r, cy - r, cx + r, cy + r };
    lv_draw_rect(layer, &rd, &a);
}

static void draw_circle_grad(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t r,
                             lv_color_t top_col, lv_color_t bot_col) {
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.radius       = LV_RADIUS_CIRCLE;
    rd.bg_color     = top_col;
    rd.bg_opa       = LV_OPA_COVER;
    rd.bg_grad.dir  = LV_GRAD_DIR_VER;
    rd.bg_grad.stops_count = 2;
    rd.bg_grad.stops[0].color = top_col;
    rd.bg_grad.stops[0].opa   = LV_OPA_COVER;
    rd.bg_grad.stops[0].frac  = 0;
    rd.bg_grad.stops[1].color = bot_col;
    rd.bg_grad.stops[1].opa   = LV_OPA_COVER;
    rd.bg_grad.stops[1].frac  = 255;

    lv_area_t a = { cx - r, cy - r, cx + r, cy + r };
    lv_draw_rect(layer, &rd, &a);
}

/* Solid annular ring sector covering exact radii [r_in, r_out] from start_12 to end_12 */
static void draw_ring_sector_solid(lv_layer_t *layer, float cx, float cy,
                                   float r_in, float r_out,
                                   float start_12, float end_12,
                                   lv_color_t col, lv_opa_t opa) {
    float s12 = snap_angle_12(start_12);
    float e12 = snap_angle_12(end_12);
    if (e12 <= s12 + 0.35f || r_out <= r_in + 0.5f) return;
    int32_t w = (int32_t)lroundf(r_out - r_in);
    if (w < 1) w = 1;
    draw_arc_segment(layer, (int32_t)lroundf(cx), (int32_t)lroundf(cy),
                     (uint16_t)lroundf(r_out), s12, e12,
                     col, w, opa);
}

/* Hollow outlined annular ring sector whose outer & inner stroke edges align strictly to [r_in, r_out].
   Uses native LVGL anti-aliased circular arc masks snapped to the exact same integer degrees as
   draw_ring_sector_solid so curves are razor-smooth and solid transitions directly into outlined red.
   When touch_start/touch_end is true (adjoining a solid sector), that radial end cap is omitted. */
static void draw_ring_sector_outlined(lv_layer_t *layer, float cx, float cy,
                                      float r_in, float r_out,
                                      float start_12, float end_12,
                                      lv_color_t col, int32_t sw, lv_opa_t opa,
                                      bool touch_start, bool touch_end) {
    float s12 = snap_angle_12(start_12);
    float e12 = snap_angle_12(end_12);
    if (e12 <= s12 + 0.35f || r_out <= r_in + (float)(sw * 2)) return;

    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);
    int32_t ir_out = (int32_t)lroundf(r_out);
    int32_t ir_in  = (int32_t)lroundf(r_in);

    /* Outer smooth anti-aliased arc covers [ir_out - sw, ir_out];
       inner smooth anti-aliased arc covers [ir_in, ir_in + sw]. */
    draw_arc_segment(layer, icx, icy, (uint16_t)ir_out, s12, e12, col, sw, opa);
    draw_arc_segment(layer, icx, icy, (uint16_t)(ir_in + sw), s12, e12, col, sw, opa);

    /* Radial end caps only on free ends not directly adjoining a solid sector.
       Inset tangentially by sw/2 into the sector so the outer edge sits flush with the arc cut
       with zero corner overhang. */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = col;
    ld.width = sw;
    ld.opa   = opa;
    ld.round_start = 0;
    ld.round_end   = 0;

    float fcx = (float)icx;
    float fcy = (float)icy;
    float r0 = (float)ir_in + (float)sw * 0.5f;
    float r1 = (float)ir_out - (float)sw * 0.5f;
    float half_sw = (float)sw * 0.5f;

    const float cap_angs[2] = { s12, e12 };
    const bool  cap_draw[2] = { !touch_start, !touch_end };
    const float cap_dir[2]  = { +1.0f, -1.0f }; /* inward tangent direction */
    for (int k = 0; k < 2; k++) {
        if (!cap_draw[k]) continue;
        float rad = (cap_angs[k] - 90.0f) * (float)(M_PI / 180.0);
        float rx_dir = cosf(rad), ry_dir = sinf(rad);
        float tx_off = (-ry_dir) * half_sw * cap_dir[k];
        float ty_off = ( rx_dir) * half_sw * cap_dir[k];
        ld.p1.x = fcx + r0 * rx_dir + tx_off;
        ld.p1.y = fcy + r0 * ry_dir + ty_off;
        ld.p2.x = fcx + r1 * rx_dir + tx_off;
        ld.p2.y = fcy + r1 * ry_dir + ty_off;
        lv_draw_line(layer, &ld);
    }
}

/* Signature L663 Open-Ended Half-Oval Major Tick:
   flat open outer edge merged into bezel (NO closing outer line), rounded inward nose, black center, U-outline. */
static void draw_half_oval_tick(lv_layer_t *layer, float cx, float cy,
                                float r_outer_edge, float r_mid, float hw, float ry,
                                float ang_12, lv_color_t bg_col, lv_color_t stroke_col, int32_t sw) {
    float rad = (ang_12 - 90.0f) * (float)(M_PI / 180.0);
    float rx_dir = cosf(rad), ry_dir = sinf(rad);   /* outward radial unit vector */
    float tx_dir = -ry_dir,   ty_dir = rx_dir;      /* tangential unit vector */

    /* Black interior fill along tick axis */
    lv_draw_line_dsc_t fld;
    lv_draw_line_dsc_init(&fld);
    fld.color = bg_col;
    fld.width = (int32_t)fmaxf(2.0f, roundf(hw * 2.0f));
    fld.opa   = LV_OPA_COVER;
    fld.round_start = 0;
    fld.round_end   = 1;
    fld.p1.x = cx + r_outer_edge * rx_dir;
    fld.p1.y = cy + r_outer_edge * ry_dir;
    fld.p2.x = cx + r_mid * rx_dir;
    fld.p2.y = cy + r_mid * ry_dir;
    lv_draw_line(layer, &fld);

    /* Open U-shaped outline (two straight sides + 6-segment inward rounded half-oval nose; NO outer cap) */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = stroke_col;
    ld.width = sw;
    ld.opa   = LV_OPA_COVER;
    ld.round_start = 0;
    ld.round_end   = 1;

    /* Straight left & right sides from r_outer_edge inward to r_mid */
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float off = (float)sgn * hw;
        ld.p1.x = cx + r_outer_edge * rx_dir + off * tx_dir;
        ld.p1.y = cy + r_outer_edge * ry_dir + off * ty_dir;
        ld.p2.x = cx + r_mid * rx_dir + off * tx_dir;
        ld.p2.y = cy + r_mid * ry_dir + off * ty_dir;
        lv_draw_line(layer, &ld);
    }

    /* Rounded half-oval nose bulging inward (from +hw through r_mid - ry to -hw) */
    ld.round_start = 1;
    ld.round_end   = 1;
    const int segs = 6;
    float prev_x = cx + r_mid * rx_dir + hw * tx_dir;
    float prev_y = cy + r_mid * ry_dir + hw * ty_dir;
    for (int i = 1; i <= segs; i++) {
        float th = ((float)i / (float)segs) * (float)M_PI;
        float t_off = cosf(th) * hw;
        float r_cur = r_mid - sinf(th) * ry;
        float nx = cx + r_cur * rx_dir + t_off * tx_dir;
        float ny = cy + r_cur * ry_dir + t_off * ty_dir;
        ld.p1.x = prev_x; ld.p1.y = prev_y;
        ld.p2.x = nx;     ld.p2.y = ny;
        lv_draw_line(layer, &ld);
        prev_x = nx; prev_y = ny;
    }
}

/* Signature L663 Open-Center Floating Rim-Only Pointer (NO center hub!):
   extends from r_outer_tip inward to dock on r_inner_base.
   Solid white (normal), cyan (cold), hollow red-outlined (warn), solid crimson (danger). */
static void draw_floating_pointer(lv_layer_t *layer, float cx, float cy,
                                  float r_outer_tip, float r_inner_base, float scale,
                                  float angle_12, lv_color_t col, lv_color_t bg_col,
                                  bool hollow_outlined, bool strong_glow, lv_opa_t opa) {
    float rad = (angle_12 - 90.0f) * (float)(M_PI / 180.0);
    float rx_dir = cosf(rad), ry_dir = sinf(rad);
    float tx_dir = -ry_dir,   ty_dir = rx_dir;

    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);

    if (hollow_outlined) {
        /* Dark interior blade + crisp red perimeter outline */
        float hw_base = 3.0f * scale;
        float hw_tip  = 1.2f * scale;
        ld.color = bg_col;
        ld.width = (int32_t)fmaxf(3.0f, roundf(5.0f * scale));
        ld.opa   = opa;
        ld.round_start = 1;
        ld.round_end   = 1;
        ld.p1.x = cx + r_outer_tip * rx_dir;
        ld.p1.y = cy + r_outer_tip * ry_dir;
        ld.p2.x = cx + r_inner_base * rx_dir;
        ld.p2.y = cy + r_inner_base * ry_dir;
        lv_draw_line(layer, &ld);

        ld.color = col;
        ld.width = (int32_t)fmaxf(2.0f, roundf(2.0f * scale));
        float ox_l = cx + r_outer_tip * rx_dir - hw_tip * tx_dir;
        float oy_l = cy + r_outer_tip * ry_dir - hw_tip * ty_dir;
        float ox_r = cx + r_outer_tip * rx_dir + hw_tip * tx_dir;
        float oy_r = cy + r_outer_tip * ry_dir + hw_tip * ty_dir;
        float ix_l = cx + r_inner_base * rx_dir - hw_base * tx_dir;
        float iy_l = cy + r_inner_base * ry_dir - hw_base * ty_dir;
        float ix_r = cx + r_inner_base * rx_dir + hw_base * tx_dir;
        float iy_r = cy + r_inner_base * ry_dir + hw_base * ty_dir;

        ld.p1.x = ox_l; ld.p1.y = oy_l; ld.p2.x = ix_l; ld.p2.y = iy_l; lv_draw_line(layer, &ld);
        ld.p1.x = ox_r; ld.p1.y = oy_r; ld.p2.x = ix_r; ld.p2.y = iy_r; lv_draw_line(layer, &ld);
        ld.p1.x = ix_l; ld.p1.y = iy_l; ld.p2.x = ix_r; ld.p2.y = iy_r; lv_draw_line(layer, &ld);
        ld.p1.x = ox_l; ld.p1.y = oy_l; ld.p2.x = ox_r; ld.p2.y = oy_r; lv_draw_line(layer, &ld);
        return;
    }

    /* Soft glow behind solid floating blade */
    ld.color = col;
    ld.width = (int32_t)fmaxf(4.0f, roundf(6.0f * scale));
    ld.opa   = (opa < LV_OPA_50) ? LV_OPA_10 : (strong_glow ? LV_OPA_30 : LV_OPA_20);
    ld.round_start = 1;
    ld.round_end   = 1;
    ld.p1.x = cx + r_outer_tip * rx_dir;
    ld.p1.y = cy + r_outer_tip * ry_dir;
    ld.p2.x = cx + r_inner_base * rx_dir;
    ld.p2.y = cy + r_inner_base * ry_dir;
    lv_draw_line(layer, &ld);

    /* Tapered 2-segment crisp blade (wider at inner circle, razor-sharp at outer tick ring) */
    float r_mid = (r_outer_tip + r_inner_base) * 0.5f;
    ld.opa = opa;
    ld.width = (int32_t)fmaxf(3.0f, roundf(4.8f * scale));
    ld.p1.x = cx + r_inner_base * rx_dir;
    ld.p1.y = cy + r_inner_base * ry_dir;
    ld.p2.x = cx + r_mid * rx_dir;
    ld.p2.y = cy + r_mid * ry_dir;
    lv_draw_line(layer, &ld);

    ld.width = (int32_t)fmaxf(2.0f, roundf(2.8f * scale));
    ld.p1.x = cx + r_mid * rx_dir;
    ld.p1.y = cy + r_mid * ry_dir;
    ld.p2.x = cx + r_outer_tip * rx_dir;
    ld.p2.y = cy + r_outer_tip * ry_dir;
    lv_draw_line(layer, &ld);
}

/* =========================================================================
 * Custom Draw Callback: Page 0 On Road L663 OEM Analog Dial
 * ========================================================================= */
void ui_dial_draw_post_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    int slot_idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (slot_idx < 0 || slot_idx >= DEFENDER_ONROAD_SLOT_COUNT) return;

    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    int32_t w = lv_area_get_width(&coords);
    int32_t h = lv_area_get_height(&coords);
    float cx = coords.x1 + w * 0.5f;
    float cy = coords.y1 + h * 0.5f;
    float scale = (float)(w < h ? w : h) / 292.0f;

    float r_outer    = 140.0f * scale;
    float r_face     = 119.0f * scale;
    float r_arc      = 132.0f * scale;
    float r_zone_in  =  83.0f * scale;
    float r_zone_out = 117.0f * scale;
    float r_inner    =  74.0f * scale;

    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    defender_metric_id_t mid = g_ui.layout.slots[slot_idx];
    const defender_metric_meta_t *m = defender_get_metric_meta(mid);
    bool valid = g_ui.telem.metric_valid[mid];
    float val  = g_ui.telem.metrics[mid];
    defender_alert_level_t st = defender_eval_metric(mid, val, valid, &g_ui.thresholds);
    bool is_cold = defender_metric_is_cold(mid, val, valid);

    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);

    /* 1. Pure flat-black outer tick ring (zero shading) + brushed metallic bezel + shaded inner face */
    draw_circle_filled(layer, icx, icy, (int32_t)lroundf(r_outer),
                       pal.bg, LV_OPA_COVER, pal.dial_rim, 2, LV_OPA_COVER);
    draw_circle_grad(layer, icx, icy, (int32_t)lroundf(r_face),
                     pal.dial_face_hi, pal.dial_face_lo);

    if (m->is_compass_dial) {
        /* 360-degree L663 Open-Center Compass Dial for GPS Heading */
        draw_ring_sector_solid(layer, cx, cy, r_zone_in, r_zone_out, -14.0f, 14.0f, pal.red, LV_OPA_90);

        /* Thin inner circle + partial horizontal framing line (wide gap for centered digital heading) */
        draw_circle_filled(layer, icx, icy, (int32_t)lroundf(r_inner),
                           pal.bg, LV_OPA_TRANSP, pal.text, 1, LV_OPA_20);
        lv_draw_line_dsc_t hld;
        lv_draw_line_dsc_init(&hld);
        hld.color = pal.text; hld.width = 1; hld.opa = LV_OPA_20;
        hld.p1.x = cx - r_inner + 3.0f * scale; hld.p1.y = cy;
        hld.p2.x = cx - 44.0f * scale;          hld.p2.y = cy;
        lv_draw_line(layer, &hld);
        hld.p1.x = cx + 44.0f * scale;          hld.p1.y = cy;
        hld.p2.x = cx + r_inner - 3.0f * scale; hld.p2.y = cy;
        lv_draw_line(layer, &hld);

        /* All-white tick ring (open-ended half-ovals at N/E/S/W, medium at 45 deg, minor at 15/5 deg) */
        lv_draw_line_dsc_t tld;
        lv_draw_line_dsc_init(&tld);
        tld.color = pal.text;
        for (int a = 0; a < 360; a += 5) {
            bool is_maj = (a % 90 == 0);
            bool is_med = (!is_maj && a % 45 == 0);
            bool is_sub = (!is_maj && !is_med && a % 15 == 0);
            if (is_maj) {
                draw_half_oval_tick(layer, cx, cy, r_outer - 1.0f * scale, r_arc - 4.0f * scale,
                                    3.2f * scale, 4.2f * scale, (float)a, pal.bg, pal.text,
                                    (int32_t)fmaxf(2.0f, roundf(1.8f * scale)));
            } else {
                float x1, y1, x2, y2;
                polar_xy(cx, cy, r_arc + (is_med ? 4.0f : 2.5f) * scale, (float)a, &x1, &y1);
                polar_xy(cx, cy, r_arc - (is_med ? 6.5f : (is_sub ? 3.5f : 1.8f)) * scale, (float)a, &x2, &y2);
                tld.p1.x = x1; tld.p1.y = y1; tld.p2.x = x2; tld.p2.y = y2;
                tld.width = is_med ? 2 : 1;
                tld.opa   = is_med ? LV_OPA_90 : (is_sub ? LV_OPA_50 : LV_OPA_30);
                lv_draw_line(layer, &tld);
            }
        }

        static const char *kDirs[8] = {"N","NE","E","SE","S","SW","W","NW"};
        for (int i = 0; i < 8; i++) {
            float a = (float)(i * 45);
            bool card = (i % 2 == 0);
            float tx, ty;
            polar_xy(cx, cy, 100.0f * scale, a, &tx, &ty);
            draw_centered_text(layer, tx, ty, kDirs[i],
                               card ? &lv_font_montserrat_16 : &lv_font_montserrat_12,
                               pal.text, card ? LV_OPA_COVER : LV_OPA_70);
        }

        if (valid) {
            char hdg_buf[12];
            snprintf(hdg_buf, sizeof(hdg_buf), "%03d\xC2\xB0", defender_normalize_heading(val));
            draw_centered_text(layer, cx, cy - 6.0f * scale, hdg_buf,
                               &lv_font_montserrat_36, pal.text, LV_OPA_COVER);
            draw_centered_text(layer, cx, cy + 28.0f * scale, defender_heading_cardinal(val),
                               &lv_font_montserrat_14, pal.accent, LV_OPA_COVER);
        } else {
            draw_centered_text(layer, cx, cy - 10.0f * scale, "--",
                               &lv_font_montserrat_28, pal.muted, LV_OPA_COVER);
            draw_centered_text(layer, cx, cy + 24.0f * scale, m->unit,
                               &lv_font_montserrat_14, pal.muted, LV_OPA_90);
        }

        float needle_deg = valid ? val : 0.0f;
        draw_floating_pointer(layer, cx, cy, r_arc + 4.0f * scale, r_inner, scale,
                              needle_deg, pal.text, pal.bg, false, false,
                              valid ? LV_OPA_COVER : LV_OPA_30);
        return;
    }

    /* 2. Colored Zones strictly BEHIND the Number Ring [r_zone_in .. r_zone_out] (zero radial overhang) */
    float mn = m->min_val, mx = m->max_val;
    int32_t zone_sw = (int32_t)fmaxf(2.0f, roundf(2.0f * scale));

    if (m->has_cold_zone && m->cold_max > mn) {
        float ca1 = defender_metric_to_dial_angle(m, mn);
        float ca2 = defender_metric_to_dial_angle(m, m->cold_max);
        draw_ring_sector_solid(layer, cx, cy, r_zone_in, r_zone_out, ca1, ca2, pal.cold, LV_OPA_70);
    }

    typedef struct { float from, to; bool is_alert; bool touch_start; bool touch_end; } zone_t;
    zone_t zones[4];
    int zc = 0;

    if (m->has_dynamic_warn) {
        float lim = defender_get_thresh_value(&g_ui.thresholds, m->thresh_id);
        if (m->low_warn) {
            float alert_hi = fmaxf(mn, lim);
            float caut_hi  = fminf(mx, lim + m->caution_offset);
            bool has_low_solid = (alert_hi > mn + 1e-3f);
            zones[zc++] = (zone_t){ mn, alert_hi, true, false, false };
            zones[zc++] = (zone_t){ alert_hi, caut_hi, false, has_low_solid, false };
            if (m->high_alert > 0.0f) {
                float hi_al   = fminf(mx, m->high_alert);
                float norm_hi = (m->high_caution > 0.0f) ? fminf(mx, m->high_caution) : fminf(mx, m->high_alert - 0.2f);
                bool has_hi_solid = (mx > hi_al + 1e-3f);
                zones[zc++] = (zone_t){ norm_hi, hi_al, false, false, has_hi_solid };
                zones[zc++] = (zone_t){ hi_al, mx, true, false, false };
            }
        } else {
            float caut_lo  = fmaxf(mn, lim + m->caution_offset);
            float alert_lo = fmaxf(caut_lo, fminf(mx, lim));
            bool has_hi_solid = (mx > alert_lo + 1e-3f);
            zones[zc++] = (zone_t){ caut_lo, alert_lo, false, false, has_hi_solid };
            zones[zc++] = (zone_t){ alert_lo, mx, true, false, false };
        }
    } else if (m->has_static_warn) {
        if (m->low_warn) {
            bool has_low_solid = (m->static_alert > mn + 1e-3f);
            zones[zc++] = (zone_t){ mn, m->static_alert, true, false, false };
            zones[zc++] = (zone_t){ m->static_alert, m->static_caution, false, has_low_solid, false };
        } else {
            bool has_hi_solid = (mx > m->static_alert + 1e-3f);
            zones[zc++] = (zone_t){ m->static_caution, m->static_alert, false, false, has_hi_solid };
            zones[zc++] = (zone_t){ m->static_alert, mx, true, false, false };
        }
    }

    /* Draw outlined caution zones FIRST, then solid alert zones SECOND so solid flows directly
       into outlined with zero gap and zero double-blended seam. */
    for (int pass = 0; pass < 2; pass++) {
        bool want_alert = (pass == 1);
        for (int i = 0; i < zc; i++) {
            if (zones[i].is_alert != want_alert) continue;
            float a1 = defender_metric_to_dial_angle(m, zones[i].from);
            float a2 = defender_metric_to_dial_angle(m, zones[i].to);
            if (want_alert) {
                draw_ring_sector_solid(layer, cx, cy, r_zone_in, r_zone_out, a1, a2, pal.red, LV_OPA_90);
            } else {
                draw_ring_sector_outlined(layer, cx, cy, r_zone_in, r_zone_out, a1, a2,
                                          pal.red, zone_sw, LV_OPA_90,
                                          zones[i].touch_start, zones[i].touch_end);
            }
        }
    }

    /* 3. Thin inner circle & partial horizontal framing lines (NO vertical crosshair; empty 6 o'clock cutout) */
    draw_circle_filled(layer, icx, icy, (int32_t)lroundf(r_inner),
                       pal.bg, LV_OPA_TRANSP, pal.text, 1, LV_OPA_20);
    lv_draw_line_dsc_t hld;
    lv_draw_line_dsc_init(&hld);
    hld.color = pal.text; hld.width = 1; hld.opa = LV_OPA_20;
    hld.p1.x = cx - r_inner + 3.0f * scale; hld.p1.y = cy;
    hld.p2.x = cx - 44.0f * scale;          hld.p2.y = cy;
    lv_draw_line(layer, &hld);
    hld.p1.x = cx + 44.0f * scale;          hld.p1.y = cy;
    hld.p2.x = cx + r_inner - 3.0f * scale; hld.p2.y = cy;
    lv_draw_line(layer, &hld);

    /* 4. All-White L663 Major / Medium / Minor tick ring (r = 124..139) */
    float anchors[DEFENDER_MAX_MAJOR_TICKS + 2];
    int ac = 0;
    if (m->major_tick_count == 0 || m->major_ticks[0] > mn + 1e-4f) anchors[ac++] = mn;
    for (uint8_t i = 0; i < m->major_tick_count; i++) anchors[ac++] = m->major_ticks[i];
    if (anchors[ac - 1] < mx - 1e-4f) anchors[ac++] = mx;

    lv_draw_line_dsc_t tld;
    lv_draw_line_dsc_init(&tld);
    tld.color = pal.text;
    for (int seg = 0; seg < ac - 1; seg++) {
        float v0 = anchors[seg], v1 = anchors[seg + 1];
        float span_ratio = (v1 - v0) / (mx - mn);
        int sub_steps = (span_ratio < 0.08f) ? 2 : (m->is_oem_speed ? 4 : 6);
        for (int k = 1; k < sub_steps; k++) {
            float tv = v0 + ((float)k / (float)sub_steps) * (v1 - v0);
            float ang = defender_metric_to_dial_angle(m, tv);
            bool is_med = (sub_steps >= 4 && k == sub_steps / 2);
            float x1, y1, x2, y2;
            polar_xy(cx, cy, r_arc + (is_med ? 4.2f : 2.8f) * scale, ang, &x1, &y1);
            polar_xy(cx, cy, r_arc - (is_med ? 6.5f : 2.6f) * scale, ang, &x2, &y2);
            tld.p1.x = x1; tld.p1.y = y1; tld.p2.x = x2; tld.p2.y = y2;
            tld.width = is_med ? 2 : 1;
            tld.opa   = is_med ? LV_OPA_90 : LV_OPA_40;
            lv_draw_line(layer, &tld);
        }
    }
    /* End-of-scale medium white ticks when min or max is not a numbered major tick (e.g. 0 on GPS Speed) */
    const float ends[2] = { mn, mx };
    for (int e_i = 0; e_i < 2; e_i++) {
        bool in_maj = false;
        for (uint8_t j = 0; j < m->major_tick_count; j++) {
            if (fabsf(m->major_ticks[j] - ends[e_i]) < 1e-3f) { in_maj = true; break; }
        }
        if (!in_maj) {
            float ang = defender_metric_to_dial_angle(m, ends[e_i]);
            float x1, y1, x2, y2;
            polar_xy(cx, cy, r_arc + 4.2f * scale, ang, &x1, &y1);
            polar_xy(cx, cy, r_arc - 7.0f * scale, ang, &x2, &y2);
            tld.p1.x = x1; tld.p1.y = y1; tld.p2.x = x2; tld.p2.y = y2;
            tld.width = 2;
            tld.opa   = LV_OPA_90;
            lv_draw_line(layer, &tld);
        }
    }

    /* Major numbered open-ended half-oval ticks (white; crimson at 30 & 70 on GPS Speed) + crisp WHITE numerals */
    for (uint8_t i = 0; i < m->major_tick_count; i++) {
        float tv = m->major_ticks[i];
        float ang = defender_metric_to_dial_angle(m, tv);
        lv_color_t tick_col = defender_metric_is_red_tick(m, tv) ? pal.red : pal.text;
        draw_half_oval_tick(layer, cx, cy, r_outer - 1.0f * scale, r_arc - 4.0f * scale,
                            3.2f * scale, 4.2f * scale, ang, pal.bg, tick_col,
                            (int32_t)fmaxf(2.0f, roundf(1.8f * scale)));

        float tx, ty;
        polar_xy(cx, cy, 100.0f * scale, ang, &tx, &ty);
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%.0f", tv);
        draw_centered_text(layer, tx, ty, tbuf, &lv_font_montserrat_14, pal.text, LV_OPA_COVER);
    }

    /* 5. Open Center Digital Readout + Unit Label (6-Gauge + Small Digits) */
    if (!valid) {
        draw_centered_text(layer, cx, cy - 10.0f * scale, "--",
                           &lv_font_montserrat_28, pal.muted, LV_OPA_COVER);
        draw_centered_text(layer, cx, cy + 24.0f * scale, m->unit,
                           &lv_font_montserrat_14, pal.muted, LV_OPA_90);
    } else {
        char vbuf[16];
        defender_format_metric_value(mid, val, valid, vbuf, sizeof(vbuf));
        lv_color_t val_col = (st != ALERT_NORMAL) ? pal.red : is_cold ? pal.cold : pal.text;
        const lv_font_t *val_font = (strlen(vbuf) >= 4u) ? &lv_font_montserrat_28 : &lv_font_montserrat_36;
        draw_centered_text(layer, cx, cy - 6.0f * scale, vbuf,
                           val_font, val_col, LV_OPA_COVER);
        draw_centered_text(layer, cx, cy + 28.0f * scale, m->unit,
                           &lv_font_montserrat_14, pal.muted, LV_OPA_90);
    }

    /* 6. L663 Open-Center Floating Rim-Only Pointer */
    float needle_angle = valid ? defender_metric_to_dial_angle(m, val) : -135.0f;
    bool hollow_warn = (valid && st == ALERT_CAUTION);
    lv_color_t ptr_col = (st == ALERT_CRITICAL || hollow_warn) ? pal.red :
                         is_cold ? pal.cold : pal.text;
    draw_floating_pointer(layer, cx, cy, r_arc + 4.0f * scale, r_inner, scale,
                          needle_angle, ptr_col, pal.bg, hollow_warn,
                          (st == ALERT_CRITICAL), valid ? LV_OPA_COVER : LV_OPA_30);
}

/* =========================================================================
 * Custom Draw Callbacks: Page 1 Off Road L663 Artificial Horizon & Compass Tape
 * ========================================================================= */
void ui_horizon_clip_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;
    const float R = 173.0f;

    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    bool valid = g_ui.telem.imu_valid;
    float pitch = valid ? (g_ui.telem.pitch_deg - g_ui.telem.pitch_zero_offset) : 0.0f;
    float roll  = valid ? (g_ui.telem.roll_deg - g_ui.telem.roll_zero_offset) : 0.0f;
    float roll_rad = roll * (float)(M_PI / 180.0);
    float sr = sinf(roll_rad), cr = cosf(roll_rad);
    const float px_per_deg = 3.5f;
    float dy_pitch = pitch * px_per_deg;

    /* Ground half-plane clipped exactly to circle R */
    lv_draw_line_dsc_t gld;
    lv_draw_line_dsc_init(&gld);
    gld.color = pal.ground;
    gld.width = 2;
    gld.opa   = valid ? LV_OPA_COVER : LV_OPA_50;

    for (int iy = -(int)R; iy <= (int)R; iy += 2) {
        float y_rel = (float)iy;
        float rem = R * R - y_rel * y_rel;
        if (rem <= 0.0f) continue;
        float half_c = sqrtf(rem);
        float x0 = -half_c, x1 = half_c;
        float rhs = dy_pitch - y_rel * cr;

        if (fabsf(sr) < 1e-4f) {
            if (rhs > 0.0f) continue;
        } else if (sr > 0.0f) {
            float x_cut = rhs / sr;
            if (x_cut > x1) continue;
            if (x_cut > x0) x0 = x_cut;
        } else {
            float x_cut = rhs / sr;
            if (x_cut < x0) continue;
            if (x_cut < x1) x1 = x_cut;
        }

        if (x1 > x0 + 0.5f) {
            gld.p1.x = cx + x0; gld.p1.y = cy + y_rel;
            gld.p2.x = cx + x1; gld.p2.y = cy + y_rel;
            lv_draw_line(layer, &gld);
        }
    }

    /* Helper macro to map local horizon point (lx, ly) into rotated/pitched screen coords */
    float rad = -roll_rad;
    float c = cosf(rad), s = sinf(rad);
    #define HMAP(LX, LY, OX, OY) do { \
        float _x = (LX); \
        float _y = (LY) + dy_pitch; \
        (OX) = cx + (_x * c - _y * s); \
        (OY) = cy + (_x * s + _y * c); \
    } while (0)

    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);

    /* Clipped horizon line */
    if (fabsf(dy_pitch) < R - 2.0f) {
        float h_chord = sqrtf(R * R - dy_pitch * dy_pitch);
        float hx1, hy1, hx2, hy2;
        HMAP(-h_chord, 0.0f, hx1, hy1);
        HMAP( h_chord, 0.0f, hx2, hy2);
        ld.p1.x = hx1; ld.p1.y = hy1;
        ld.p2.x = hx2; ld.p2.y = hy2;
        ld.color = pal.horizon_line;
        ld.width = 2;
        ld.opa   = valid ? LV_OPA_COVER : LV_OPA_40;
        lv_draw_line(layer, &ld);
    }

    /* 1. Colored Pitch Zones BEHIND crisp white pitch bars & numerals:
          Hollow outlined red Warn band (+-caut..+-lim) & Solid crimson Danger band (+-lim..+-45 deg) */
    float p_lim = g_ui.thresholds.pitch_alert_deg;
    if (p_lim < 8.0f) p_lim = 8.0f;
    if (p_lim > 45.0f) p_lim = 45.0f;
    float p_caut = fmaxf(0.0f, p_lim - 6.0f);
    const float band_hw = 94.0f;

    for (int sgn = -1; sgn <= 1; sgn += 2) {
        /* Solid crimson Danger band (lim..45) clipped to circle R (1px step, 3px width for smooth gap-free fill at any roll) */
        if (p_lim < 45.0f) {
            float ly_lo = fminf(-(float)sgn * p_lim * px_per_deg, -(float)sgn * 45.0f * px_per_deg);
            float ly_hi = fmaxf(-(float)sgn * p_lim * px_per_deg, -(float)sgn * 45.0f * px_per_deg);
            ld.color = pal.red;
            ld.width = 3;
            ld.opa   = valid ? LV_OPA_80 : LV_OPA_20;
            for (float ly = ly_lo; ly <= ly_hi; ly += 1.0f) {
                float eff_y = ly + dy_pitch;
                if (fabsf(eff_y) >= R - 3.0f) continue;
                float max_x = sqrtf((R - 3.0f) * (R - 3.0f) - eff_y * eff_y);
                float hw = fminf(band_hw, max_x - 2.0f);
                if (hw <= 4.0f) continue;
                float x1, y1, x2, y2;
                HMAP(-hw, ly, x1, y1);
                HMAP( hw, ly, x2, y2);
                ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
                lv_draw_line(layer, &ld);
            }
        }

        /* Hollow outlined red Warn band (caut..lim), inset by 1px to match exact outer width */
        if (p_lim > p_caut && p_caut >= 1.0f) {
            float ly_lo = fminf(-(float)sgn * p_caut * px_per_deg, -(float)sgn * p_lim * px_per_deg) + 1.0f;
            float ly_hi = fmaxf(-(float)sgn * p_caut * px_per_deg, -(float)sgn * p_lim * px_per_deg) - 1.0f;
            if (ly_hi > ly_lo + 1.0f) {
                float hw_in = band_hw - 1.0f;
                ld.color = pal.red;
                ld.width = 2;
                ld.opa   = valid ? LV_OPA_90 : LV_OPA_20;
                /* Top & bottom horizontal edges clipped to circle R */
                const float ys[2] = { ly_lo, ly_hi };
                float eff_hws[2] = { 0.0f, 0.0f };
                for (int k = 0; k < 2; k++) {
                    float eff_y = ys[k] + dy_pitch;
                    if (fabsf(eff_y) < R - 3.0f) {
                        float max_x = sqrtf((R - 3.0f) * (R - 3.0f) - eff_y * eff_y);
                        float hw = fminf(hw_in, max_x - 2.0f);
                        eff_hws[k] = hw;
                        if (hw > 4.0f) {
                            float x1, y1, x2, y2;
                            HMAP(-hw, ys[k], x1, y1);
                            HMAP( hw, ys[k], x2, y2);
                            ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
                            lv_draw_line(layer, &ld);
                        }
                    }
                }
                /* Side vertical edges if both endpoints inside circle */
                float side_hw = fminf(eff_hws[0], eff_hws[1]);
                if (side_hw >= hw_in - 1.0f) {
                    for (int xs = -1; xs <= 1; xs += 2) {
                        float x1, y1, x2, y2;
                        HMAP((float)xs * hw_in, ly_lo, x1, y1);
                        HMAP((float)xs * hw_in, ly_hi, x2, y2);
                        ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
                        lv_draw_line(layer, &ld);
                    }
                }
            }
        }
    }

    /* 2. All-WHITE pitch ladder ticks & crisp white numerals on top of colored zones */
    for (int deg = -45; deg <= 45; deg += 5) {
        if (deg == 0) continue;
        int adeg = abs(deg);
        bool is_major = (adeg % 10 == 0 || adeg == 45);
        float ly = -(float)deg * px_per_deg;
        float eff_y = ly + dy_pitch;
        if (fabsf(eff_y) >= R - 6.0f) continue;

        float max_x = sqrtf((R - 6.0f) * (R - 6.0f) - eff_y * eff_y);
        float hw = fminf(is_major ? 52.0f : 24.0f, max_x - 4.0f);
        if (hw > 8.0f) {
            float x1, y1, x2, y2;
            HMAP(-hw, ly, x1, y1);
            HMAP( hw, ly, x2, y2);
            ld.p1.x = x1; ld.p1.y = y1;
            ld.p2.x = x2; ld.p2.y = y2;
            ld.color = pal.text;
            ld.width = is_major ? 2 : 1;
            ld.opa = valid ? (is_major ? LV_OPA_90 : LV_OPA_60) : LV_OPA_30;
            lv_draw_line(layer, &ld);
        }

        if (is_major) {
            float lbl_x = 74.0f;
            if (lbl_x < max_x - 8.0f) {
                char lbuf[8];
                snprintf(lbuf, sizeof(lbuf), "%d", adeg);
                float lx1, ly1, lx2, ly2;
                HMAP(-lbl_x, ly, lx1, ly1);
                HMAP( lbl_x, ly, lx2, ly2);
                draw_centered_text(layer, lx1, ly1, lbuf, &lv_font_montserrat_14,
                                   pal.text, valid ? LV_OPA_COVER : LV_OPA_30);
                draw_centered_text(layer, lx2, ly2, lbuf, &lv_font_montserrat_14,
                                   pal.text, valid ? LV_OPA_COVER : LV_OPA_30);
            }
        }
    }
    #undef HMAP
}

/* Draws the outer pure flat-black roll tick ring, shaded number ring, roll zones, and ticks BEFORE horizon_clip */
void ui_horizon_outer_main_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;
    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);

    defender_palette_t pal = ui_get_palette(g_ui.is_night);

    /* Pure flat-black outer roll tick ring (r = 208..234, zero shading) + brushed bezel + shaded number ring (r = 208) */
    draw_circle_filled(layer, icx, icy, 234, pal.bg, LV_OPA_COVER, pal.dial_rim, 2, LV_OPA_COVER);
    draw_circle_grad(layer, icx, icy, 208, pal.dial_face_hi, pal.dial_face_lo);

    /* Dynamic Roll Warning Sectors strictly BEHIND Roll Number Ring (r = 176..205) */
    float lim = g_ui.thresholds.roll_alert_deg;
    if (lim < 8.0f) lim = 8.0f;
    if (lim > 45.0f) lim = 45.0f;
    float caut = fmaxf(0.0f, lim - 6.0f);

    bool has_roll_solid = (lim < 44.5f);
    draw_ring_sector_outlined(layer, cx, cy, 176.0f, 205.0f, -lim, -caut, pal.red, 2, LV_OPA_90, has_roll_solid, false);
    draw_ring_sector_outlined(layer, cx, cy, 176.0f, 205.0f,  caut, lim,  pal.red, 2, LV_OPA_90, false, has_roll_solid);
    draw_ring_sector_solid(layer, cx, cy, 176.0f, 205.0f, -45.0f, -lim, pal.red, LV_OPA_90);
    draw_ring_sector_solid(layer, cx, cy, 176.0f, 205.0f,  lim,  45.0f, pal.red, LV_OPA_90);

    /* Roll Ticks (-45..+45 in 2.5 deg steps): open-ended half-oval majors (0 deg RED!), medium 5 deg, minor 2.5 deg */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = pal.text;
    for (int step = -18; step <= 18; step++) {
        float a = (float)step * 2.5f;
        bool is_maj = (step % 6 == 0);
        bool is_med = (!is_maj && step % 2 == 0);
        if (is_maj) {
            lv_color_t tcol = (step == 0) ? pal.red : pal.text;
            draw_half_oval_tick(layer, cx, cy, 232.8f, 219.0f, 4.2f, 5.4f, a, pal.bg, tcol, 2);
            float lx, ly;
            polar_xy(cx, cy, 191.0f, a, &lx, &ly);
            char lbuf[16];
            int deg_int = abs((step / 6) * 15);
            snprintf(lbuf, sizeof(lbuf), "%d\xC2\xB0", deg_int);
            draw_centered_text(layer, lx, ly, lbuf, &lv_font_montserrat_16, pal.text, LV_OPA_COVER);
        } else {
            float x1, y1, x2, y2;
            polar_xy(cx, cy, is_med ? 231.0f : 229.0f, a, &x1, &y1);
            polar_xy(cx, cy, is_med ? 217.0f : 222.0f, a, &x2, &y2);
            ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
            ld.width = is_med ? 2 : 1;
            ld.opa   = is_med ? LV_OPA_90 : LV_OPA_40;
            lv_draw_line(layer, &ld);
        }
    }
}

/* Draws the inner sphere rim, L663 floating roll pointer, thin inner circle & partial horizontal reticle ON TOP of horizon_clip */
void ui_horizon_outer_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;
    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);

    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    bool valid = g_ui.telem.imu_valid;
    float pitch = valid ? (g_ui.telem.pitch_deg - g_ui.telem.pitch_zero_offset) : 0.0f;
    float roll  = valid ? (g_ui.telem.roll_deg - g_ui.telem.roll_zero_offset) : 0.0f;

    defender_alert_level_t p_st = defender_eval_angle(fabsf(pitch), g_ui.thresholds.pitch_alert_deg, valid);
    defender_alert_level_t r_st = defender_eval_angle(fabsf(roll),  g_ui.thresholds.roll_alert_deg,  valid);
    defender_alert_level_t worst = (p_st == ALERT_CRITICAL || r_st == ALERT_CRITICAL) ? ALERT_CRITICAL :
                                   (p_st == ALERT_CAUTION  || r_st == ALERT_CAUTION)  ? ALERT_CAUTION  : ALERT_NORMAL;

    /* Inner horizon sphere border ring (r = 174) */
    lv_color_t bcol = (worst != ALERT_NORMAL) ? pal.red : pal.dial_rim;
    draw_circle_filled(layer, icx, icy, 174, pal.bg, LV_OPA_TRANSP, bcol, 2, LV_OPA_COVER);

    /* L663 Floating Roll Pointer extending from outer tick ring (r = 229) to inner sphere border (r = 174) */
    float clamped_roll = valid ? roll : 0.0f;
    if (clamped_roll < -45.0f) clamped_roll = -45.0f;
    if (clamped_roll >  45.0f) clamped_roll =  45.0f;
    bool hollow_warn = (valid && r_st == ALERT_CAUTION);
    lv_color_t ptr_col = (r_st == ALERT_CRITICAL || hollow_warn) ? pal.red : pal.text;
    draw_floating_pointer(layer, cx, cy, 229.0f, 174.0f, 1.25f,
                          clamped_roll, ptr_col, pal.bg, hollow_warn,
                          (r_st == ALERT_CRITICAL), valid ? LV_OPA_COVER : LV_OPA_30);

    /* Fixed Center Vehicle Reticle: thin inner circle (r = 64) + partial horizontal wings + open center ring */
    draw_circle_filled(layer, icx, icy, 64, pal.bg, LV_OPA_TRANSP, pal.text, 1, LV_OPA_20);

    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = pal.text;
    ld.width = 3;
    ld.opa   = LV_OPA_COVER;
    ld.round_start = 1;
    ld.round_end   = 1;
    ld.p1.x = cx - 80.0f; ld.p1.y = cy; ld.p2.x = cx - 18.0f; ld.p2.y = cy;
    lv_draw_line(layer, &ld);
    ld.p1.x = cx + 18.0f; ld.p1.y = cy; ld.p2.x = cx + 80.0f; ld.p2.y = cy;
    lv_draw_line(layer, &ld);
    draw_circle_filled(layer, icx, icy, 5, pal.bg, LV_OPA_COVER, pal.text, 2, LV_OPA_COVER);
}

void ui_compass_tape_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;

    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    bool valid = g_ui.telem.imu_valid;
    float hdg = (valid && isfinite(g_ui.telem.heading_deg)) ? fmodf(g_ui.telem.heading_deg, 360.0f) : 0.0f;
    if (hdg < 0.0f) hdg += 360.0f;

    /* 46 px per 15 deg tick -> 3.0667 px/deg */
    const float px_per_deg = 46.0f / 15.0f;
    int center_tick = (int)floorf(hdg / 15.0f) * 15;
    static const char *kCards[8] = {"N","NE","E","SE","S","SW","W","NW"};

    lv_draw_line_dsc_t tld;
    lv_draw_line_dsc_init(&tld);
    tld.color = pal.muted;
    tld.width = 2;
    tld.opa   = valid ? LV_OPA_70 : LV_OPA_30;

    for (int step = -8; step <= 8; step++) {
        int raw_deg = center_tick + step * 15;
        float x = cx + ((float)raw_deg - hdg) * px_per_deg;
        if (x < coords.x1 + 22 || x > coords.x2 - 22) continue;
        int norm = ((raw_deg % 360) + 360) % 360;
        bool is_card = (norm % 45 == 0);
        char buf[12];
        if (is_card) {
            snprintf(buf, sizeof(buf), "%s", kCards[(norm / 45) % 8]);
            draw_centered_text(layer, x, cy, buf, &lv_font_montserrat_22,
                               pal.text, valid ? LV_OPA_COVER : LV_OPA_40);
        } else if (norm % 30 == 0) {
            snprintf(buf, sizeof(buf), "%d", norm);
            draw_centered_text(layer, x, cy, buf, &lv_font_montserrat_16,
                               pal.muted, valid ? LV_OPA_COVER : LV_OPA_40);
        } else {
            tld.p1.x = x; tld.p1.y = cy - 6.0f;
            tld.p2.x = x; tld.p2.y = cy + 6.0f;
            lv_draw_line(layer, &tld);
        }
    }

    /* Fixed center vertical indicator line + top downward pointer triangle */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.p1.x = cx; ld.p1.y = (float)coords.y1;
    ld.p2.x = cx; ld.p2.y = (float)coords.y2;
    ld.color = pal.accent;
    ld.width = 3;
    ld.opa   = LV_OPA_COVER;
    lv_draw_line(layer, &ld);

    lv_draw_triangle_dsc_t td;
    lv_draw_triangle_dsc_init(&td);
    td.bg_color = pal.accent;
    td.bg_opa   = LV_OPA_COVER;
    td.p[0].x = cx - 7.0f; td.p[0].y = (float)coords.y1;
    td.p[1].x = cx + 7.0f; td.p[1].y = (float)coords.y1;
    td.p[2].x = cx;        td.p[2].y = (float)(coords.y1 + 9);
    lv_draw_triangle(layer, &td);
}

/* =========================================================================
 * Custom Draw Callback: Page 2 Chassis Connector Lines & 4-Corner Tire Halos
 * ========================================================================= */
void ui_chassis_diagram_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t c;
    lv_obj_get_coords(obj, &c);
    int32_t cx = (c.x1 + c.x2) / 2;
    int32_t front_y = c.y1 + 124;
    int32_t rear_y  = c.y1 + 382;

    defender_palette_t pal = ui_get_palette(g_ui.is_night);

    draw_centered_text(layer, (float)cx, (float)(c.y1 + 12), "FRONT",
                       &lv_font_montserrat_12, pal.muted, LV_OPA_90);

    /* Subtle horizontal leader lines from corner cards to the 4 wheel arches + alert status bars */
    const int32_t ys[4] = { front_y, front_y, rear_y, rear_y };
    const bool is_left[4] = { true, false, true, false };
    for (int i = 0; i < 4; i++) {
        defender_alert_level_t st = defender_eval_tire_psi(g_ui.telem.tire_psi[i], g_ui.telem.tire_psi_valid[i]);
        lv_color_t col = (st == ALERT_CRITICAL) ? pal.red :
                         (st == ALERT_CAUTION)  ? pal.amber : pal.border;
        lv_draw_line_dsc_t ld;
        lv_draw_line_dsc_init(&ld);
        ld.color = col;
        ld.width = (st != ALERT_NORMAL) ? 3 : 2;
        ld.opa = (st != ALERT_NORMAL) ? LV_OPA_COVER : LV_OPA_70;
        if (is_left[i]) {
            ld.p1.x = (float)(c.x1 + 2);
            ld.p2.x = (float)(c.x1 + 24);
        } else {
            ld.p1.x = (float)(c.x2 - 24);
            ld.p2.x = (float)(c.x2 - 2);
        }
        ld.p1.y = (float)ys[i];
        ld.p2.y = (float)ys[i];
        lv_draw_line(layer, &ld);

        /* Subtle vertical wheel-arch accent bar beside each tire */
        lv_draw_rect_dsc_t wd;
        lv_draw_rect_dsc_init(&wd);
        wd.radius = 3;
        wd.bg_color = (st == ALERT_CRITICAL) ? pal.red :
                      (st == ALERT_CAUTION)  ? pal.amber : pal.accent;
        wd.bg_opa = (st != ALERT_NORMAL) ? LV_OPA_COVER : LV_OPA_50;
        int32_t bx = is_left[i] ? (c.x1 + 12) : (c.x2 - 18);
        lv_area_t ba = { bx, ys[i] - 28, bx + 6, ys[i] + 28 };
        lv_draw_rect(layer, &wd, &ba);
    }
}
