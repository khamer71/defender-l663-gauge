#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

/* =========================================================================
 * Page 2: Chassis Helpers
 * ========================================================================= */
static lv_obj_t *make_kv_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                             const char *key_text, const char *val_text, const lv_font_t *val_font,
                             int32_t val_x_ofs, lv_obj_t **out_key, lv_obj_t **out_val) {
    lv_obj_t *box = ui_make_card(parent, w, h, 10, 1);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_style_pad_hor(box, 14, 0);

    lv_obj_t *kl = ui_make_label(box, key_text, &lv_font_montserrat_14);
    lv_obj_align(kl, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *vl = ui_make_label(box, val_text, val_font);
    lv_obj_align(vl, LV_ALIGN_RIGHT_MID, val_x_ofs, 0);

    *out_key = kl;
    *out_val = vl;
    return box;
}

/* =========================================================================
 * Page 2: Chassis Construction & Refresh
 * ========================================================================= */
void ui_build_page_chassis(void) {
    lv_obj_t *p = ui_make_page(g_ui.root, true);
    g_ui.pages[2] = p;

    /* Left Card: 4-Corner TPMS + Air Springs + Top-Down Defender Wireframe (764 x 672) */
    g_ui.chassis_veh_card = ui_make_card(p, 764, 672, 14, 1);
    lv_obj_set_pos(g_ui.chassis_veh_card, 0, 0);
    lv_obj_set_style_pad_all(g_ui.chassis_veh_card, 16, 0);

    g_ui.chassis_veh_hdr = ui_make_label(g_ui.chassis_veh_card,
                                         "4-CORNER TPMS, AIR SPRINGS & WHEEL SPEEDS", &lv_font_montserrat_16);
    lv_obj_align(g_ui.chassis_veh_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.chassis_veh_sub = ui_make_label(g_ui.chassis_veh_card, "JLR M22 LIVE", &lv_font_montserrat_12);
    lv_obj_align(g_ui.chassis_veh_sub, LV_ALIGN_TOP_RIGHT, 0, 3);

    /* Center Top-Down Tasman Blue + Fuji White Roof L663 Defender 110 (252 x 510 canvas centered inside 732 x 640) */
    g_ui.chassis_diagram = ui_make_box(g_ui.chassis_veh_card, 252, 510);
    lv_obj_set_pos(g_ui.chassis_diagram, 240, 74);
    lv_obj_add_event_cb(g_ui.chassis_diagram, ui_chassis_diagram_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    g_ui.chassis_veh_img = lv_image_create(g_ui.chassis_diagram);
    if (g_ui.topdown_buf != NULL) {
        lv_image_set_src(g_ui.chassis_veh_img, &g_ui.topdown_dsc);
    }
    lv_obj_align(g_ui.chassis_veh_img, LV_ALIGN_CENTER, 0, 12);

    static const char *kCornerNames[4] = { "FRONT LEFT", "FRONT RIGHT", "REAR LEFT", "REAR RIGHT" };
    const int32_t cx_pos[4] = { 0, 492, 0, 492 };
    const int32_t cy_pos[4] = { 76, 76, 354, 354 };
    for (int i = 0; i < 4; i++) {
        lv_obj_t *cc = ui_make_card(g_ui.chassis_veh_card, 240, 232, 12, 1);
        lv_obj_set_pos(cc, cx_pos[i], cy_pos[i]);
        lv_obj_set_style_pad_all(cc, 14, 0);
        g_ui.chassis_corner_cards[i] = cc;

        lv_obj_t *ct = ui_make_label(cc, kCornerNames[i], &lv_font_montserrat_14);
        lv_obj_align(ct, LV_ALIGN_TOP_LEFT, 0, 0);
        g_ui.chassis_corner_titles[i] = ct;

        lv_obj_t *ws = ui_make_label(cc, "-- MPH", &lv_font_montserrat_14);
        lv_obj_align(ws, LV_ALIGN_TOP_RIGHT, 0, 0);
        g_ui.chassis_wheel_spd_lbls[i] = ws;

        lv_obj_t *psi = ui_make_label(cc, "-- PSI", &lv_font_montserrat_36);
        lv_obj_align(psi, LV_ALIGN_TOP_LEFT, 0, 38);
        g_ui.chassis_tire_psi_lbls[i] = psi;

        lv_obj_t *div = ui_make_box(cc, 212, 1);
        lv_obj_set_pos(div, 0, 102);
        lv_obj_set_style_bg_opa(div, LV_OPA_COVER, 0);
        g_ui.chassis_tire_dividers[i] = div;

        lv_obj_t *tk = ui_make_label(cc, "TIRE TEMP", &lv_font_montserrat_14);
        lv_obj_align(tk, LV_ALIGN_TOP_LEFT, 0, 122);
        g_ui.chassis_tire_tmp_keys[i] = tk;

        lv_obj_t *tv = ui_make_label(cc, "--", &lv_font_montserrat_20);
        lv_obj_align(tv, LV_ALIGN_TOP_RIGHT, 0, 118);
        g_ui.chassis_tire_tmp_lbls[i] = tv;

        lv_obj_t *ak = ui_make_label(cc, "AIR SPRING", &lv_font_montserrat_14);
        lv_obj_align(ak, LV_ALIGN_BOTTOM_LEFT, 0, -6);
        g_ui.chassis_air_keys[i] = ak;

        lv_obj_t *av = ui_make_label(cc, "-- PSI", &lv_font_montserrat_20);
        lv_obj_align(av, LV_ALIGN_BOTTOM_RIGHT, 0, -2);
        g_ui.chassis_air_lbls[i] = av;
    }

    /* Right Card 1: Air Suspension & Terrain Response (480 x 204) */
    g_ui.chassis_susp_card = ui_make_card(p, 480, 204, 14, 1);
    lv_obj_set_pos(g_ui.chassis_susp_card, 776, 0);
    lv_obj_set_style_pad_all(g_ui.chassis_susp_card, 16, 0);

    g_ui.chassis_susp_hdr = ui_make_label(g_ui.chassis_susp_card, "AIR SUSPENSION & TERRAIN", &lv_font_montserrat_16);
    lv_obj_align(g_ui.chassis_susp_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.chassis_height_box = make_kv_box(g_ui.chassis_susp_card, 0, 32, 448, 66,
                                          "RIDE HEIGHT", "--", &lv_font_montserrat_24, -44,
                                          &g_ui.chassis_height_key, &g_ui.chassis_height_val);
    for (int b = 0; b < 3; b++) {
        lv_obj_t *bar = ui_make_box(g_ui.chassis_height_box, 26, 8);
        lv_obj_set_style_radius(bar, 3, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        /* b=0 bottom (Access), b=1 middle (Normal), b=2 top (Off-Road) */
        lv_obj_align(bar, LV_ALIGN_RIGHT_MID, 0, 14 - b * 14);
        g_ui.chassis_height_bars[b] = bar;
    }

    g_ui.chassis_terrain_box = make_kv_box(g_ui.chassis_susp_card, 0, 108, 448, 62,
                                           "TERRAIN RESPONSE", "--", &lv_font_montserrat_22, 0,
                                           &g_ui.chassis_terrain_key, &g_ui.chassis_terrain_val);

    /* Right Card 2: Drivetrain & Engine Torque (480 x 204) */
    g_ui.chassis_drive_card = ui_make_card(p, 480, 204, 14, 1);
    lv_obj_set_pos(g_ui.chassis_drive_card, 776, 216);
    lv_obj_set_style_pad_all(g_ui.chassis_drive_card, 16, 0);

    g_ui.chassis_drive_hdr = ui_make_label(g_ui.chassis_drive_card, "DRIVETRAIN & TORQUE", &lv_font_montserrat_16);
    lv_obj_align(g_ui.chassis_drive_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.chassis_gear_box = make_kv_box(g_ui.chassis_drive_card, 0, 32, 218, 66,
                                        "GEAR", "--", &lv_font_montserrat_36, 0,
                                        &g_ui.chassis_gear_key, &g_ui.chassis_gear_val);

    g_ui.chassis_tcase_box = make_kv_box(g_ui.chassis_drive_card, 230, 32, 218, 66,
                                         "RANGE", "--", &lv_font_montserrat_24, 0,
                                         &g_ui.chassis_tcase_key, &g_ui.chassis_tcase_val);

    g_ui.chassis_torque_box = make_kv_box(g_ui.chassis_drive_card, 0, 108, 448, 62,
                                          "ENGINE TORQUE", "-- LB-FT", &lv_font_montserrat_24, 0,
                                          &g_ui.chassis_torque_key, &g_ui.chassis_torque_val);

    /* Right Card 3: 48V MHEV Battery Health (480 x 240) */
    g_ui.chassis_mhev_card = ui_make_card(p, 480, 240, 14, 1);
    lv_obj_set_pos(g_ui.chassis_mhev_card, 776, 432);
    lv_obj_set_style_pad_all(g_ui.chassis_mhev_card, 16, 0);

    g_ui.chassis_mhev_hdr = ui_make_label(g_ui.chassis_mhev_card, "48V MHEV BATTERY HEALTH", &lv_font_montserrat_16);
    lv_obj_align(g_ui.chassis_mhev_hdr, LV_ALIGN_TOP_LEFT, 0, 2);

    g_ui.chassis_mhev_badge = ui_make_card(g_ui.chassis_mhev_card, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 5, 1);
    lv_obj_align(g_ui.chassis_mhev_badge, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_pad_ver(g_ui.chassis_mhev_badge, 3, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_mhev_badge, 8, 0);
    g_ui.chassis_mhev_badge_lbl = ui_make_label(g_ui.chassis_mhev_badge, "OK", &lv_font_montserrat_12);

    static const char *kMhevKeys[4] = { "PACK SOC", "PACK VOLTAGE", "CELL BALANCE", "PACK TEMP" };
    for (int i = 0; i < 4; i++) {
        int col = i % 2, row = i / 2;
        lv_obj_t *mb = ui_make_card(g_ui.chassis_mhev_card, 218, 82, 10, 1);
        lv_obj_set_pos(mb, col * 230, 34 + row * 92);
        lv_obj_set_style_pad_ver(mb, 8, 0);
        lv_obj_set_style_pad_hor(mb, 12, 0);

        lv_obj_t *mk = ui_make_label(mb, kMhevKeys[i], &lv_font_montserrat_12);
        lv_obj_align(mk, LV_ALIGN_TOP_LEFT, 0, 0);

        lv_obj_t *mv = ui_make_label(mb, "--", (i == 2) ? &lv_font_montserrat_20 : &lv_font_montserrat_24);
        lv_obj_align(mv, (i == 2) ? LV_ALIGN_LEFT_MID : LV_ALIGN_BOTTOM_LEFT, 0, (i == 2) ? 2 : 0);

        g_ui.chassis_mhev_boxes[i] = mb;
        g_ui.chassis_mhev_keys[i]  = mk;
        g_ui.chassis_mhev_vals[i]  = mv;
    }

    g_ui.chassis_mhev_cell_sub = ui_make_label(g_ui.chassis_mhev_boxes[2], "-- mV", &lv_font_montserrat_12);
    lv_obj_align(g_ui.chassis_mhev_cell_sub, LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

void ui_refresh_chassis(void) {
    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    const defender_telemetry_t *t = &g_ui.telem;

    /* Left vehicle panel */
    ui_style_surface(g_ui.chassis_veh_card, pal.surface, pal.border);
    lv_obj_set_style_text_color(g_ui.chassis_veh_hdr, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.chassis_veh_sub, pal.muted, 0);
    lv_obj_set_style_image_recolor(g_ui.chassis_veh_img, lv_color_hex(0xff7838), 0);
    lv_obj_set_style_image_recolor_opa(g_ui.chassis_veh_img, g_ui.is_night ? LV_OPA_50 : LV_OPA_TRANSP, 0);
    lv_obj_invalidate(g_ui.chassis_diagram);

    for (int i = 0; i < 4; i++) {
        bool psi_ok = t->tire_psi_valid[i] && isfinite(t->tire_psi[i]);
        defender_alert_level_t st = defender_eval_tire_psi(t->tire_psi[i], psi_ok);
        lv_obj_set_style_border_width(g_ui.chassis_corner_cards[i], (st != ALERT_NORMAL) ? 2 : 1, 0);
        ui_style_surface(g_ui.chassis_corner_cards[i],
                         (st == ALERT_CRITICAL) ? pal.red_bg : pal.bg,
                         (st == ALERT_CRITICAL) ? pal.red :
                         (st == ALERT_CAUTION)  ? pal.amber : pal.border);
        lv_obj_set_style_text_color(g_ui.chassis_corner_titles[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_wheel_spd_lbls[i], t->wheel_speed_valid ? pal.text : pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_tire_psi_lbls[i],
                                    (st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                    (st == ALERT_CAUTION)  ? pal.amber : (psi_ok ? pal.text : pal.muted), 0);
        lv_obj_set_style_bg_color(g_ui.chassis_tire_dividers[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.chassis_tire_tmp_keys[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_tire_tmp_lbls[i], t->tire_temp_valid[i] ? pal.text : pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_air_keys[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_air_lbls[i], t->air_spring_valid[i] ? pal.text : pal.muted, 0);

        char buf[32];
        if (psi_ok) snprintf(buf, sizeof(buf), "%.1f PSI", t->tire_psi[i]);
        else        snprintf(buf, sizeof(buf), "-- PSI");
        lv_label_set_text(g_ui.chassis_tire_psi_lbls[i], buf);

        if (t->tire_temp_valid[i] && isfinite(t->tire_temp_f[i]))
            snprintf(buf, sizeof(buf), "%.0f\xC2\xB0" "F", t->tire_temp_f[i]);
        else
            snprintf(buf, sizeof(buf), "--");
        lv_label_set_text(g_ui.chassis_tire_tmp_lbls[i], buf);

        if (t->air_spring_valid[i] && isfinite(t->air_spring_psi[i]))
            snprintf(buf, sizeof(buf), "%.1f PSI", t->air_spring_psi[i]);
        else
            snprintf(buf, sizeof(buf), "-- PSI");
        lv_label_set_text(g_ui.chassis_air_lbls[i], buf);

        if (t->wheel_speed_valid && isfinite(t->wheel_speed_mph[i]))
            snprintf(buf, sizeof(buf), "%.0f MPH", t->wheel_speed_mph[i]);
        else
            snprintf(buf, sizeof(buf), "-- MPH");
        lv_label_set_text(g_ui.chassis_wheel_spd_lbls[i], buf);
    }

    /* Right Card 1: Air Suspension & Terrain */
    ui_style_surface(g_ui.chassis_susp_card, pal.surface, pal.border);
    lv_obj_set_style_text_color(g_ui.chassis_susp_hdr, pal.muted, 0);
    ui_style_surface(g_ui.chassis_height_box, pal.bg, pal.border);
    lv_obj_set_style_text_color(g_ui.chassis_height_key, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.chassis_height_val, t->susp_height_valid ? pal.text : pal.muted, 0);
    ui_style_surface(g_ui.chassis_terrain_box, pal.bg, pal.border);
    lv_obj_set_style_text_color(g_ui.chassis_terrain_key, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.chassis_terrain_val, t->terrain_mode_valid ? pal.text : pal.muted, 0);

    char hbuf[24], tbuf[24];
    defender_format_susp_height(t->susp_height_raw, t->susp_height_valid, hbuf, sizeof(hbuf));
    defender_format_terrain_mode(t->terrain_mode_raw, t->terrain_mode_valid, tbuf, sizeof(tbuf));
    lv_label_set_text(g_ui.chassis_height_val, hbuf);
    lv_label_set_text(g_ui.chassis_terrain_val, tbuf);

    int h_lvl = defender_susp_height_level(t->susp_height_raw, t->susp_height_valid);
    for (int b = 0; b < 3; b++) {
        lv_obj_set_style_bg_color(g_ui.chassis_height_bars[b],
                                  (h_lvl >= 0 && b <= h_lvl) ? pal.accent : pal.surface2, 0);
    }

    /* Right Card 2: Drivetrain & Torque */
    ui_style_surface(g_ui.chassis_drive_card, pal.surface, pal.border);
    lv_obj_set_style_text_color(g_ui.chassis_drive_hdr, pal.muted, 0);
    lv_obj_t *dboxes[3] = { g_ui.chassis_gear_box, g_ui.chassis_tcase_box, g_ui.chassis_torque_box };
    lv_obj_t *dkeys[3]  = { g_ui.chassis_gear_key, g_ui.chassis_tcase_key, g_ui.chassis_torque_key };
    for (int i = 0; i < 3; i++) {
        ui_style_surface(dboxes[i], pal.bg, pal.border);
        lv_obj_set_style_text_color(dkeys[i], pal.muted, 0);
    }
    char gbuf[16];
    defender_format_gear(t->gear_raw, t->gear_valid, gbuf, sizeof(gbuf));
    lv_label_set_text(g_ui.chassis_gear_val, gbuf);
    lv_obj_set_style_text_color(g_ui.chassis_gear_val, t->gear_valid ? pal.text : pal.muted, 0);

    if (t->tcase_valid) {
        lv_label_set_text(g_ui.chassis_tcase_val, t->tcase_high_range ? "4-HI" : "4-LO");
        lv_obj_set_style_text_color(g_ui.chassis_tcase_val, t->tcase_high_range ? pal.accent : pal.amber, 0);
    } else {
        lv_label_set_text(g_ui.chassis_tcase_val, "--");
        lv_obj_set_style_text_color(g_ui.chassis_tcase_val, pal.muted, 0);
    }

    if (t->engine_torque_valid && isfinite(t->engine_torque_lbft)) {
        char qbuf[24];
        snprintf(qbuf, sizeof(qbuf), "%.0f LB-FT", t->engine_torque_lbft);
        lv_label_set_text(g_ui.chassis_torque_val, qbuf);
        lv_obj_set_style_text_color(g_ui.chassis_torque_val, pal.text, 0);
    } else {
        lv_label_set_text(g_ui.chassis_torque_val, "-- LB-FT");
        lv_obj_set_style_text_color(g_ui.chassis_torque_val, pal.muted, 0);
    }

    /* Right Card 3: 48V MHEV Battery Health */
    defender_alert_level_t mh_st = defender_eval_mhev_health(
        t->mhev_pack_v, t->mhev_pack_v_valid,
        t->mhev_cell_max_mv, t->mhev_cell_min_mv, t->mhev_cells_valid,
        t->mhev_temp_max_f, t->mhev_temp_valid);

    ui_style_surface(g_ui.chassis_mhev_card, pal.surface,
                     (mh_st == ALERT_CRITICAL) ? pal.red :
                     (mh_st == ALERT_CAUTION)  ? pal.amber : pal.border);
    lv_obj_set_style_text_color(g_ui.chassis_mhev_hdr, pal.muted, 0);

    bool any_mhev = t->metric_valid[METRIC_MHEV_SOC_PCT] || t->mhev_pack_v_valid ||
                    t->mhev_cells_valid || t->mhev_temp_valid;
    if (!any_mhev) {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "NO DATA");
        ui_style_btn(g_ui.chassis_mhev_badge, g_ui.chassis_mhev_badge_lbl, pal.bg, pal.border, pal.muted);
    } else if (mh_st == ALERT_CRITICAL) {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "ALERT");
        ui_style_btn(g_ui.chassis_mhev_badge, g_ui.chassis_mhev_badge_lbl, pal.red_bg, pal.red, pal.red);
    } else if (mh_st == ALERT_CAUTION) {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "WATCH");
        ui_style_btn(g_ui.chassis_mhev_badge, g_ui.chassis_mhev_badge_lbl, pal.amber_bg, pal.amber, pal.amber);
    } else {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "HEALTHY");
        ui_style_btn(g_ui.chassis_mhev_badge, g_ui.chassis_mhev_badge_lbl, pal.accent_dim, pal.accent, pal.accent);
    }

    for (int i = 0; i < 4; i++) {
        ui_style_surface(g_ui.chassis_mhev_boxes[i], pal.bg, pal.border);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_keys[i], pal.muted, 0);
    }

    char mbuf[32];
    if (t->metric_valid[METRIC_MHEV_SOC_PCT]) {
        snprintf(mbuf, sizeof(mbuf), "%.0f%%", t->metrics[METRIC_MHEV_SOC_PCT]);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[0], pal.text, 0);
    } else {
        snprintf(mbuf, sizeof(mbuf), "--");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[0], pal.muted, 0);
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[0], mbuf);

    if (t->mhev_pack_v_valid && isfinite(t->mhev_pack_v)) {
        snprintf(mbuf, sizeof(mbuf), "%.2f V", t->mhev_pack_v);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[1], pal.text, 0);
    } else {
        snprintf(mbuf, sizeof(mbuf), "-- V");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[1], pal.muted, 0);
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[1], mbuf);

    if (t->mhev_cells_valid && t->mhev_cell_max_mv >= t->mhev_cell_min_mv) {
        unsigned dmv = (unsigned)(t->mhev_cell_max_mv - t->mhev_cell_min_mv);
        snprintf(mbuf, sizeof(mbuf), "d%u mV", dmv);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[2],
                                    dmv >= 100u ? pal.red : dmv >= 50u ? pal.amber : pal.accent, 0);
        char csub[32];
        snprintf(csub, sizeof(csub), "%u-%u mV", (unsigned)t->mhev_cell_min_mv, (unsigned)t->mhev_cell_max_mv);
        lv_label_set_text(g_ui.chassis_mhev_cell_sub, csub);
    } else {
        snprintf(mbuf, sizeof(mbuf), "-- mV");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[2], pal.muted, 0);
        lv_label_set_text(g_ui.chassis_mhev_cell_sub, "--");
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[2], mbuf);
    lv_obj_set_style_text_color(g_ui.chassis_mhev_cell_sub, pal.muted, 0);

    if (t->mhev_temp_valid && isfinite(t->mhev_temp_max_f) && isfinite(t->mhev_temp_min_f)) {
        snprintf(mbuf, sizeof(mbuf), "%.0f-%.0f\xC2\xB0" "F", t->mhev_temp_min_f, t->mhev_temp_max_f);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[3], pal.text, 0);
    } else {
        snprintf(mbuf, sizeof(mbuf), "--\xC2\xB0" "F");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[3], pal.muted, 0);
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[3], mbuf);
}
