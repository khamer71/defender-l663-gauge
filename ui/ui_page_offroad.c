#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

static const defender_metric_id_t kStressMetrics[4] = {
    METRIC_COOLANT_F, METRIC_TRANS_TEMP_F, METRIC_OIL_TEMP_F, METRIC_BATT_12V
};

/* =========================================================================
 * Page 1: Off Road Callbacks & Level Flash Timer
 * ========================================================================= */
static void zero_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.zero_flash_timer = NULL;
    g_ui.zero_flash = false;
    ui_refresh_offroad();
}

void ui_start_zero_flash(void) {
    ui_cancel_timer(&g_ui.zero_flash_timer);
    g_ui.zero_flash = true;
    g_ui.zero_flash_timer = lv_timer_create(zero_flash_timer_cb, 1400, NULL);
    if (g_ui.zero_flash_timer) lv_timer_set_repeat_count(g_ui.zero_flash_timer, 1);
}

static void zero_level_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.imu_valid) return;
    ui_open_level_modal();
}

/* =========================================================================
 * Page 1: Off Road Helpers
 * ========================================================================= */
static lv_obj_t *make_attitude_box(lv_obj_t *parent, const char *hdr_text,
                                   lv_obj_t **out_hdr, lv_obj_t **out_dir, lv_obj_t **out_val) {
    lv_obj_t *box = ui_make_card(parent, 0, 96, 12, 2);
    lv_obj_set_flex_grow(box, 10);
    lv_obj_set_style_pad_ver(box, 8, 0);
    lv_obj_set_style_pad_hor(box, 12, 0);

    lv_obj_t *hdr = ui_make_label(box, hdr_text, &lv_font_montserrat_14);
    lv_obj_align(hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_t *dir = ui_make_label(box, "LEVEL", &lv_font_montserrat_14);
    lv_obj_align(dir, LV_ALIGN_TOP_RIGHT, 0, 0);

    lv_obj_t *val = ui_make_label(box, "0\xC2\xB0", &lv_font_montserrat_46);
    lv_obj_align(val, LV_ALIGN_BOTTOM_LEFT, 0, 2);

    *out_hdr = hdr;
    *out_dir = dir;
    *out_val = val;
    return box;
}

static void refresh_attitude_box(lv_obj_t *box, lv_obj_t *hdr, lv_obj_t *dir_lbl, lv_obj_t *val_lbl,
                                 float angle, bool imu_ok, defender_alert_level_t st,
                                 const char *pos_dir, const char *neg_dir,
                                 const defender_palette_t *pal) {
    lv_obj_set_style_border_width(box, (st != ALERT_NORMAL) ? 2 : 1, 0);
    ui_style_surface(box, (st == ALERT_CRITICAL) ? pal->red_bg : pal->bg,
                     (st != ALERT_NORMAL) ? pal->red : pal->border);
    lv_obj_set_style_text_color(hdr, pal->muted, 0);
    lv_obj_set_style_text_color(dir_lbl, pal->muted, 0);
    lv_obj_set_style_text_color(val_lbl,
                                (st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                (st == ALERT_CAUTION)  ? pal->red : (imu_ok ? pal->text : pal->muted), 0);
    if (!imu_ok) {
        lv_label_set_text(dir_lbl, "NO IMU");
        lv_label_set_text(val_lbl, "--");
    } else {
        lv_label_set_text(dir_lbl, angle > 0.5f ? pos_dir : angle < -0.5f ? neg_dir : "LEVEL");
        char abuf[16];
        snprintf(abuf, sizeof(abuf), "%.0f\xC2\xB0", fabsf(angle));
        lv_label_set_text(val_lbl, abuf);
    }
}

/* =========================================================================
 * Page 1: Off Road Construction & Refresh
 * ========================================================================= */
void ui_build_page_offroad(void) {
    lv_obj_t *p = ui_make_page(g_ui.root, true);
    g_ui.pages[1] = p;

    /* Upper area: 1256 x 616 (Left 646px horizon panel, gap 12px, Right 598px) */
    g_ui.horizon_panel = ui_make_card(p, 646, 616, 14, 1);
    lv_obj_set_pos(g_ui.horizon_panel, 0, 0);
    lv_obj_set_style_pad_top(g_ui.horizon_panel, 8, 0);
    lv_obj_set_style_pad_bottom(g_ui.horizon_panel, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.horizon_panel, 14, 0);

    /* Artificial Horizon Container (488 x 488 centered at top) */
    g_ui.horizon_outer = ui_make_box(g_ui.horizon_panel, 488, 488);
    lv_obj_align(g_ui.horizon_outer, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_event_cb(g_ui.horizon_outer, ui_horizon_outer_main_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(g_ui.horizon_outer, ui_horizon_outer_draw_cb, LV_EVENT_DRAW_POST, NULL);

    /* Circular Clipped Inner Sky/Ground Sphere (348 x 348, r = 174) */
    g_ui.horizon_clip = ui_make_box(g_ui.horizon_outer, 348, 348);
    lv_obj_align(g_ui.horizon_clip, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(g_ui.horizon_clip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(g_ui.horizon_clip, true, 0);
    lv_obj_set_style_bg_opa(g_ui.horizon_clip, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(g_ui.horizon_clip, ui_horizon_clip_draw_cb, LV_EVENT_DRAW_POST, NULL);

    /* Bottom Attitude Readouts Row (PITCH | ROLL | SET LEVEL) */
    lv_obj_t *att_row = ui_make_box(g_ui.horizon_panel, 614, 96);
    lv_obj_align(att_row, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_layout(att_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(att_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(att_row, 10, 0);

    g_ui.pitch_box = make_attitude_box(att_row, "PITCH",
                                       &g_ui.pitch_hdr_lbl, &g_ui.pitch_dir_lbl, &g_ui.pitch_val_lbl);
    g_ui.roll_box  = make_attitude_box(att_row, "ROLL",
                                       &g_ui.roll_hdr_lbl, &g_ui.roll_dir_lbl, &g_ui.roll_val_lbl);

    /* SET LEVEL Button (opens Horizon Calibration modal) */
    g_ui.zero_btn = ui_make_btn(att_row, "SET LEVEL", &lv_font_montserrat_18,
                                zero_level_cb, NULL, &g_ui.zero_btn_lbl);
    lv_obj_set_height(g_ui.zero_btn, 96);
    lv_obj_set_flex_grow(g_ui.zero_btn, 7);
    lv_obj_set_style_radius(g_ui.zero_btn, 10, 0);
    lv_obj_set_style_border_width(g_ui.zero_btn, 1, 0);
    lv_obj_set_style_text_align(g_ui.zero_btn_lbl, LV_TEXT_ALIGN_CENTER, 0);

    /* Right Column (598 x 616): Top 346px Compass/GPS/Elev, gap 12, Bottom 258px Stress Markers */
    g_ui.compass_card = ui_make_card(p, 598, 346, 14, 1);
    lv_obj_set_pos(g_ui.compass_card, 658, 0);
    lv_obj_set_style_pad_ver(g_ui.compass_card, 12, 0);
    lv_obj_set_style_pad_hor(g_ui.compass_card, 16, 0);
    ui_set_flex(g_ui.compass_card, LV_FLEX_FLOW_COLUMN,
                LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    /* Row 1: COMPASS */
    g_ui.compass_row = ui_make_card(g_ui.compass_card, 562, 68, 10, 1);
    lv_obj_set_style_pad_hor(g_ui.compass_row, 14, 0);

    g_ui.compass_title_lbl = ui_make_label(g_ui.compass_row, "COMPASS\nMAGNETIC", &lv_font_montserrat_14);
    lv_obj_align(g_ui.compass_title_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.compass_val_lbl = ui_make_label(g_ui.compass_row, "NW 315\xC2\xB0", &lv_font_montserrat_42);
    lv_obj_align(g_ui.compass_val_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Row 2: Sliding Compass Tape (54 px) */
    g_ui.compass_tape = ui_make_card(g_ui.compass_card, 562, 54, 10, 1);
    lv_obj_set_style_clip_corner(g_ui.compass_tape, true, 0);
    lv_obj_add_event_cb(g_ui.compass_tape, ui_compass_tape_draw_cb, LV_EVENT_DRAW_POST, NULL);

    /* Row 3: GPS HEADING */
    g_ui.gps_hdg_row = ui_make_card(g_ui.compass_card, 562, 68, 10, 1);
    lv_obj_set_style_pad_hor(g_ui.gps_hdg_row, 14, 0);

    g_ui.gps_hdg_title_lbl = ui_make_label(g_ui.gps_hdg_row, "GPS HEADING", &lv_font_montserrat_16);
    lv_obj_align(g_ui.gps_hdg_title_lbl, LV_ALIGN_TOP_LEFT, 0, 12);

    g_ui.gps_hdg_sub_lbl = ui_make_label(g_ui.gps_hdg_row, "GPS COURSE", &lv_font_montserrat_12);
    lv_obj_align(g_ui.gps_hdg_sub_lbl, LV_ALIGN_BOTTOM_LEFT, 0, -12);

    g_ui.gps_hdg_val_lbl = ui_make_label(g_ui.gps_hdg_row, "NW 318\xC2\xB0", &lv_font_montserrat_42);
    lv_obj_align(g_ui.gps_hdg_val_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Row 4: ELEVATION */
    g_ui.elev_row = ui_make_card(g_ui.compass_card, 562, 68, 10, 1);
    lv_obj_set_style_pad_hor(g_ui.elev_row, 14, 0);

    g_ui.elev_title_lbl = ui_make_label(g_ui.elev_row, "ELEVATION\nGPS ALTITUDE", &lv_font_montserrat_14);
    lv_obj_align(g_ui.elev_title_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.elev_val_lbl = ui_make_label(g_ui.elev_row, "4,820 FT", &lv_font_montserrat_42);
    lv_obj_align(g_ui.elev_val_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Bottom Right Card: Trail Thermal & Stress Markers (598 x 258) */
    g_ui.stress_card = ui_make_card(p, 598, 258, 14, 1);
    lv_obj_set_pos(g_ui.stress_card, 658, 358);
    lv_obj_set_style_pad_ver(g_ui.stress_card, 12, 0);
    lv_obj_set_style_pad_hor(g_ui.stress_card, 16, 0);

    g_ui.stress_title_lbl = ui_make_label(g_ui.stress_card, "TRAIL THERMAL & STRESS MARKERS", &lv_font_montserrat_16);
    lv_obj_align(g_ui.stress_title_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    for (int i = 0; i < 4; i++) {
        int c = i % 2, r = i / 2;
        lv_obj_t *mt = ui_make_card(g_ui.stress_card, 277, 94, 10, 2);
        lv_obj_set_pos(mt, c * 285, 28 + r * 102);
        lv_obj_set_style_pad_ver(mt, 8, 0);
        lv_obj_set_style_pad_hor(mt, 14, 0);

        lv_obj_t *nl = ui_make_label(mt, defender_get_metric_meta(kStressMetrics[i])->short_label,
                                     &lv_font_montserrat_14);
        lv_obj_align(nl, LV_ALIGN_TOP_LEFT, 0, 0);

        lv_obj_t *vl = ui_make_label(mt, NULL, &lv_font_montserrat_36);
        lv_obj_align(vl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

        g_ui.stress_tiles[i]     = mt;
        g_ui.stress_name_lbls[i] = nl;
        g_ui.stress_val_lbls[i]  = vl;
    }

    /* Full-width bottom GPS footer bar (1256 x 46) */
    g_ui.gps_footer = ui_make_card(p, 1256, 46, 10, 1);
    lv_obj_set_pos(g_ui.gps_footer, 0, 626);
    lv_obj_set_style_pad_hor(g_ui.gps_footer, 20, 0);

    lv_obj_t *fix_grp = ui_make_box(g_ui.gps_footer, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(fix_grp, LV_ALIGN_LEFT_MID, 0, 0);
    ui_set_flex(fix_grp, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(fix_grp, 8, 0);

    g_ui.gps_fix_dot = ui_make_box(fix_grp, 10, 10);
    lv_obj_set_style_radius(g_ui.gps_fix_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(g_ui.gps_fix_dot, LV_OPA_COVER, 0);

    g_ui.gps_fix_lbl    = ui_make_label(fix_grp, NULL, &lv_font_montserrat_16);
    g_ui.gps_coords_lbl = ui_make_label(g_ui.gps_footer, NULL, &lv_font_montserrat_20);
    lv_obj_align(g_ui.gps_coords_lbl, LV_ALIGN_CENTER, 0, 0);

    g_ui.gps_speed_lbl = ui_make_label(g_ui.gps_footer, NULL, &lv_font_montserrat_16);
    lv_obj_align(g_ui.gps_speed_lbl, LV_ALIGN_RIGHT_MID, 0, 0);
}

void ui_refresh_offroad(void) {
    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    bool imu_ok = g_ui.telem.imu_valid;
    bool gps_ok = g_ui.telem.gps_fix_valid;

    float pitch = imu_ok ? (g_ui.telem.pitch_deg - g_ui.telem.pitch_zero_offset) : 0.0f;
    float roll  = imu_ok ? (g_ui.telem.roll_deg - g_ui.telem.roll_zero_offset) : 0.0f;
    defender_alert_level_t p_st = defender_eval_angle(fabsf(pitch), g_ui.thresholds.pitch_alert_deg, imu_ok);
    defender_alert_level_t r_st = defender_eval_angle(fabsf(roll),  g_ui.thresholds.roll_alert_deg,  imu_ok);
    defender_alert_level_t worst = (p_st == ALERT_CRITICAL || r_st == ALERT_CRITICAL) ? ALERT_CRITICAL :
                                   (p_st == ALERT_CAUTION  || r_st == ALERT_CAUTION)  ? ALERT_CAUTION  : ALERT_NORMAL;

    /* Horizon panel & inner sky */
    lv_obj_set_style_border_width(g_ui.horizon_panel, (worst != ALERT_NORMAL) ? 2 : 1, 0);
    ui_style_surface(g_ui.horizon_panel, pal.surface, (worst != ALERT_NORMAL) ? pal.red : pal.border);
    lv_obj_set_style_bg_color(g_ui.horizon_clip, pal.sky, 0);
    lv_obj_invalidate(g_ui.horizon_clip);
    lv_obj_invalidate(g_ui.horizon_outer);

    /* Pitch & Roll boxes (L663: outlined red dark box in Warn, red-tinted box + white text in Alert) */
    refresh_attitude_box(g_ui.pitch_box, g_ui.pitch_hdr_lbl, g_ui.pitch_dir_lbl, g_ui.pitch_val_lbl,
                         pitch, imu_ok, p_st, "NOSE UP", "NOSE DOWN", &pal);
    refresh_attitude_box(g_ui.roll_box, g_ui.roll_hdr_lbl, g_ui.roll_dir_lbl, g_ui.roll_val_lbl,
                         roll, imu_ok, r_st, "RIGHT", "LEFT", &pal);

    /* SET LEVEL button (1px neutral border + surface2 fill) */
    lv_obj_set_style_border_width(g_ui.zero_btn, 1, 0);
    ui_style_btn(g_ui.zero_btn, g_ui.zero_btn_lbl, pal.surface2, pal.border, imu_ok ? pal.text : pal.muted);
    if (imu_ok) lv_obj_remove_state(g_ui.zero_btn, LV_STATE_DISABLED);
    else        lv_obj_add_state(g_ui.zero_btn, LV_STATE_DISABLED);
    lv_label_set_text(g_ui.zero_btn_lbl, g_ui.zero_flash ? ("LEVEL SAVED " LV_SYMBOL_OK) : "SET LEVEL");
    if (g_ui.level_modal_open) {
        ui_refresh_level_modal();
    }

    /* Right Top Card: Compass / GPS Heading / Elevation */
    ui_style_surface(g_ui.compass_card, pal.surface, pal.border);
    lv_obj_set_style_text_color(g_ui.compass_title_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.gps_hdg_title_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.elev_title_lbl, pal.muted, 0);
    lv_obj_t *rows[4] = { g_ui.compass_row, g_ui.compass_tape, g_ui.gps_hdg_row, g_ui.elev_row };
    for (int i = 0; i < 4; i++) {
        ui_style_surface(rows[i], pal.bg, pal.border);
    }

    if (!imu_ok) {
        lv_label_set_text(g_ui.compass_title_lbl, "COMPASS\nNO IMU");
        lv_label_set_text(g_ui.compass_val_lbl, "---\xC2\xB0");
        lv_obj_set_style_text_color(g_ui.compass_val_lbl, pal.muted, 0);
    } else {
        lv_label_set_text(g_ui.compass_title_lbl, "COMPASS\nMAGNETIC");
        int h = defender_normalize_heading(g_ui.telem.heading_deg);
        char hbuf[24];
        snprintf(hbuf, sizeof(hbuf), "%s %03d\xC2\xB0", defender_heading_cardinal(g_ui.telem.heading_deg), h);
        lv_label_set_text(g_ui.compass_val_lbl, hbuf);
        lv_obj_set_style_text_color(g_ui.compass_val_lbl, pal.text, 0);
    }
    lv_obj_invalidate(g_ui.compass_tape);

    /* GPS Heading */
    float speed = g_ui.telem.metrics[METRIC_GPS_SPEED_MPH];
    float gps_hdg = g_ui.telem.metrics[METRIC_GPS_HEADING_DEG];
    lv_obj_set_style_text_color(g_ui.gps_hdg_sub_lbl, pal.muted, 0);
    if (!gps_ok) {
        lv_label_set_text(g_ui.gps_hdg_sub_lbl, "SEARCHING FOR SATELLITES");
        lv_label_set_text(g_ui.gps_hdg_val_lbl, "NO FIX");
        lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(g_ui.gps_hdg_val_lbl, pal.muted, 0);
    } else if (speed < 3.0f) {
        lv_label_set_text(g_ui.gps_hdg_sub_lbl, "MOVE >3 MPH FOR GPS COURSE");
        lv_label_set_text(g_ui.gps_hdg_val_lbl, "STOPPED");
        lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(g_ui.gps_hdg_val_lbl, pal.muted, 0);
    } else {
        int gh = defender_normalize_heading(gps_hdg);
        char gbuf[24];
        snprintf(gbuf, sizeof(gbuf), "%s %03d\xC2\xB0", defender_heading_cardinal(gps_hdg), gh);
        lv_label_set_text(g_ui.gps_hdg_sub_lbl, "GPS COURSE");
        lv_label_set_text(g_ui.gps_hdg_val_lbl, gbuf);
        lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_42, 0);
        lv_obj_set_style_text_color(g_ui.gps_hdg_val_lbl, pal.text, 0);
    }

    /* Elevation */
    char ebuf[24], efull[32];
    defender_format_elevation(g_ui.telem.elevation_ft, gps_ok, ebuf, sizeof(ebuf));
    snprintf(efull, sizeof(efull), "%s FT", ebuf);
    lv_label_set_text(g_ui.elev_val_lbl, efull);
    lv_obj_set_style_text_color(g_ui.elev_val_lbl, gps_ok ? pal.text : pal.muted, 0);

    /* Right Bottom Card: 2x2 Trail Thermal & Stress Markers */
    ui_style_surface(g_ui.stress_card, pal.surface, pal.border);
    lv_obj_set_style_text_color(g_ui.stress_title_lbl, pal.muted, 0);

    for (int i = 0; i < 4; i++) {
        defender_metric_id_t mid = kStressMetrics[i];
        const defender_metric_meta_t *m = defender_get_metric_meta(mid);
        bool valid = g_ui.telem.metric_valid[mid];
        float val  = g_ui.telem.metrics[mid];
        defender_alert_level_t st = defender_eval_metric(mid, val, valid, &g_ui.thresholds);

        lv_obj_set_style_border_width(g_ui.stress_tiles[i], (st != ALERT_NORMAL) ? 2 : 1, 0);
        ui_style_surface(g_ui.stress_tiles[i], (st == ALERT_CRITICAL) ? pal.red_bg : pal.bg,
                         (st != ALERT_NORMAL) ? pal.red : pal.border);
        lv_obj_set_style_text_color(g_ui.stress_name_lbls[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.stress_val_lbls[i],
                                    (st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                    (st == ALERT_CAUTION)  ? pal.red : (valid ? pal.text : pal.muted), 0);

        char vbuf[16], full[28];
        defender_format_metric_value(mid, val, valid, vbuf, sizeof(vbuf));
        snprintf(full, sizeof(full), "%s %s", vbuf, m->unit);
        lv_label_set_text(g_ui.stress_val_lbls[i], full);
    }

    /* GPS Footer Bar */
    lv_obj_set_style_border_width(g_ui.gps_footer, 1, 0);
    ui_style_surface(g_ui.gps_footer, pal.surface, pal.border);

    char fixbuf[40], cbuf[48], sbuf[32];
    if (gps_ok) {
        lv_obj_set_style_bg_color(g_ui.gps_fix_dot, pal.accent, 0);
        lv_obj_set_style_text_color(g_ui.gps_fix_lbl, pal.accent, 0);
        snprintf(fixbuf, sizeof(fixbuf), "GPS 3D FIX (%u SAT)", (unsigned)g_ui.telem.gps_satellites);
        snprintf(sbuf, sizeof(sbuf), "GPS SPEED  %.0f MPH", speed);
        lv_obj_set_style_text_color(g_ui.gps_coords_lbl, pal.text, 0);
        lv_obj_set_style_text_color(g_ui.gps_speed_lbl, pal.text, 0);
    } else {
        lv_obj_set_style_bg_color(g_ui.gps_fix_dot, pal.amber, 0);
        lv_obj_set_style_text_color(g_ui.gps_fix_lbl, pal.amber, 0);
        snprintf(fixbuf, sizeof(fixbuf), "GPS SEARCHING (%u SAT)", (unsigned)g_ui.telem.gps_satellites);
        snprintf(sbuf, sizeof(sbuf), "GPS SPEED  -- MPH");
        lv_obj_set_style_text_color(g_ui.gps_coords_lbl, pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.gps_speed_lbl, pal.muted, 0);
    }
    defender_format_coords(g_ui.telem.latitude_deg, g_ui.telem.longitude_deg, gps_ok, cbuf, sizeof(cbuf));
    lv_label_set_text(g_ui.gps_fix_lbl, fixbuf);
    lv_label_set_text(g_ui.gps_coords_lbl, cbuf);
    lv_label_set_text(g_ui.gps_speed_lbl, sbuf);
}
