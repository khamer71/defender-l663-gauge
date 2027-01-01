#include "ui_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Page 3: Diagnostics Timers & Event Callbacks
 * ========================================================================= */
static void thresh_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.thresh_flash_timer = NULL;
    g_ui.thresh_saved_flash = false;
    ui_refresh_diagnostics();
}

static void ble_repair_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.ble_repair_flash_timer = NULL;
    g_ui.ble_repair_flash = false;
    ui_refresh_topbar();
    ui_refresh_diagnostics();
}

static void commit_thresholds_flash(void) {
    ui_cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.saved_thresholds = g_ui.thresholds;
    g_ui.thresh_saved_flash = true;
    if (g_ui.cb.on_save_thresholds) g_ui.cb.on_save_thresholds(&g_ui.saved_thresholds);
    g_ui.thresh_flash_timer = lv_timer_create(thresh_flash_timer_cb, 1600, NULL);
    if (g_ui.thresh_flash_timer) lv_timer_set_repeat_count(g_ui.thresh_flash_timer, 1);
    ui_refresh_all();
}

static void dtc_scan_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.obd_connected) {
        g_ui.dtc_disconnected_msg = true;
        ui_refresh_diagnostics();
        return;
    }
    g_ui.dtc_disconnected_msg = false;
    g_ui.telem.dtc_scan_in_progress = true;
    if (g_ui.cb.on_scan_dtcs) g_ui.cb.on_scan_dtcs();
    ui_refresh_diagnostics();
}

static void dtc_clear_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.obd_connected) {
        g_ui.dtc_disconnected_msg = true;
        ui_refresh_diagnostics();
        return;
    }
    g_ui.dtc_disconnected_msg = false;
    g_ui.telem.dtc_count = 0;
    g_ui.telem.dtc_scan_in_progress = false;
    if (g_ui.cb.on_clear_dtcs) g_ui.cb.on_clear_dtcs();
    ui_refresh_diagnostics();
}

static void thresh_step_cb(lv_event_t *e) {
    int packed = (int)(intptr_t)lv_event_get_user_data(e);
    defender_thresh_id_t id = (defender_thresh_id_t)(packed & 0xFF);
    int dir = (packed & 0x100) ? 1 : -1;
    ui_cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.thresh_saved_flash = false;
    defender_step_thresh_value(&g_ui.thresholds, id, dir);
    ui_refresh_all();
}

static void thresh_save_cb(lv_event_t *e) {
    (void)e;
    if (g_ui.thresh_saved_flash) return;
    commit_thresholds_flash();
}

static void thresh_revert_cb(lv_event_t *e) {
    (void)e;
    ui_cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.thresholds = g_ui.saved_thresholds;
    g_ui.thresh_saved_flash = false;
    ui_refresh_all();
}

static void thresh_factory_cb(lv_event_t *e) {
    (void)e;
    g_ui.thresholds = defender_default_thresholds();
    commit_thresholds_flash();
}

static void autodim_toggle_cb(lv_event_t *e) {
    (void)e;
    g_ui.auto_dim_session = !g_ui.auto_dim_session;
    g_ui.prefs.auto_dim_enabled = g_ui.auto_dim_session;
    if (g_ui.cb.on_save_display_prefs) g_ui.cb.on_save_display_prefs(&g_ui.prefs);
    ui_refresh_all();
}

static void clock24_toggle_cb(lv_event_t *e) {
    (void)e;
    g_ui.prefs.clock_24h = !g_ui.prefs.clock_24h;
    if (g_ui.cb.on_save_display_prefs) g_ui.cb.on_save_display_prefs(&g_ui.prefs);
    ui_refresh_all();
}

static void compcal_open_cb(lv_event_t *e) {
    (void)e;
    ui_open_cal_modal();
}

static void ota_toggle_cb(lv_event_t *e) {
    (void)e;
    g_ui.ota_enabled = !g_ui.ota_enabled;
    ui_set_ota_modal_open(g_ui.ota_enabled);
    if (g_ui.cb.on_set_wifi_ota) g_ui.cb.on_set_wifi_ota(g_ui.ota_enabled);
    ui_refresh_diagnostics();
}

static void ble_repair_cb(lv_event_t *e) {
    (void)e;
    ui_cancel_timer(&g_ui.ble_repair_flash_timer);
    g_ui.ble_repair_flash = true;
    g_ui.telem.obd_connected = false;
    g_ui.telem.dtc_scan_in_progress = false;
    if (g_ui.cb.on_forget_ble_bonds) g_ui.cb.on_forget_ble_bonds();
    g_ui.ble_repair_flash_timer = lv_timer_create(ble_repair_flash_timer_cb, 2000, NULL);
    if (g_ui.ble_repair_flash_timer) lv_timer_set_repeat_count(g_ui.ble_repair_flash_timer, 1);
    ui_refresh_topbar();
    ui_refresh_diagnostics();
}

/* =========================================================================
 * Page 3: Diagnostics Construction & Refresh
 * ========================================================================= */
void ui_build_page_diagnostics(void) {
    lv_obj_t *p = ui_make_page(g_ui.root, true);
    g_ui.pages[3] = p;

    /* 3 columns (0.95fr, 1.25fr, 1.05fr) -> 360, 474, 390 + 2*16 = 1256 */
    const int32_t col_w[3] = { 360, 474, 390 };
    const int32_t col_x[3] = { 0, 376, 866 };
    static const char *kHdrs[3] = {
        "OBD-II TROUBLE CODES",
        "WARNING THRESHOLDS (ALERT)",
        "DISPLAY, SENSORS & OTA"
    };

    for (int i = 0; i < 3; i++) {
        lv_obj_t *c = ui_make_card(p, col_w[i], 672, 14, 1);
        lv_obj_set_pos(c, col_x[i], 0);
        lv_obj_set_style_pad_all(c, 18, 0);
        lv_obj_set_style_pad_row(c, 12, 0);
        lv_obj_set_layout(c, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        g_ui.diag_cards[i] = c;

        lv_obj_t *h = ui_make_label(c, kHdrs[i], &lv_font_montserrat_20);
        lv_obj_set_width(h, LV_PCT(100));
        lv_obj_set_style_border_side(h, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(h, 1, 0);
        lv_obj_set_style_pad_bottom(h, 10, 0);
        g_ui.diag_hdrs[i] = h;
    }

    /* Column 1: OBD-II Trouble Codes (vertically scrollable for up to DEFENDER_MAX_DTCS) */
    g_ui.dtc_list_box = ui_make_card(g_ui.diag_cards[0], LV_PCT(100), 100, 10, 1);
    lv_obj_set_flex_grow(g_ui.dtc_list_box, 1);
    lv_obj_add_flag(g_ui.dtc_list_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(g_ui.dtc_list_box, LV_DIR_VER);
    lv_obj_set_style_pad_all(g_ui.dtc_list_box, 14, 0);
    lv_obj_set_layout(g_ui.dtc_list_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.dtc_list_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_ui.dtc_list_box, 10, 0);

    g_ui.dtc_status_lbl = ui_make_label(g_ui.dtc_list_box, NULL, &lv_font_montserrat_20);
    lv_obj_set_width(g_ui.dtc_status_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.dtc_status_lbl, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *dtc_btns = ui_make_box(g_ui.diag_cards[0], LV_PCT(100), 50);
    lv_obj_set_layout(dtc_btns, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(dtc_btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(dtc_btns, 8, 0);

    g_ui.dtc_scan_btn = ui_make_btn(dtc_btns, "SCAN DTCs", &lv_font_montserrat_16, dtc_scan_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.dtc_scan_btn, 1);
    lv_obj_set_height(g_ui.dtc_scan_btn, 48);

    g_ui.dtc_clear_btn = ui_make_btn(dtc_btns, "CLEAR DTCs", &lv_font_montserrat_16, dtc_clear_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.dtc_clear_btn, 1);
    lv_obj_set_height(g_ui.dtc_clear_btn, 48);

    /* Column 2: 6 Threshold Steppers */
    lv_obj_t *tlist = ui_make_box(g_ui.diag_cards[1], LV_PCT(100), 100);
    lv_obj_set_flex_grow(tlist, 1);
    lv_obj_set_layout(tlist, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(tlist, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(tlist, 8, 0);

    for (int i = 0; i < THRESH_COUNT; i++) {
        const defender_thresh_meta_t *tm = defender_get_thresh_meta((defender_thresh_id_t)i);
        lv_obj_t *row = ui_make_card(tlist, LV_PCT(100), 62, 10, 1);
        lv_obj_set_style_pad_hor(row, 12, 0);
        ui_set_flex(row, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *nl = ui_make_label(row, tm->label, &lv_font_montserrat_18);

        lv_obj_t *ctrl = ui_make_box(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        ui_set_flex(ctrl, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(ctrl, 10, 0);

        lv_obj_t *mbtn = ui_make_btn(ctrl, "-", &lv_font_montserrat_24,
                                     thresh_step_cb, (void *)(intptr_t)(i), NULL);
        lv_obj_set_size(mbtn, 44, 42);
        lv_obj_set_style_radius(mbtn, 8, 0);
        lv_obj_set_style_border_width(mbtn, 1, 0);

        lv_obj_t *vl = ui_make_label(ctrl, NULL, &lv_font_montserrat_22);
        lv_obj_set_width(vl, 88);
        lv_obj_set_style_text_align(vl, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t *pbtn = ui_make_btn(ctrl, "+", &lv_font_montserrat_24,
                                     thresh_step_cb, (void *)(intptr_t)(0x100 | i), NULL);
        lv_obj_set_size(pbtn, 44, 42);
        lv_obj_set_style_radius(pbtn, 8, 0);
        lv_obj_set_style_border_width(pbtn, 1, 0);

        g_ui.thresh_rows[i]       = row;
        g_ui.thresh_name_lbls[i]  = nl;
        g_ui.thresh_minus_btns[i] = mbtn;
        g_ui.thresh_val_lbls[i]   = vl;
        g_ui.thresh_plus_btns[i]  = pbtn;
    }

    lv_obj_t *tact = ui_make_box(g_ui.diag_cards[1], LV_PCT(100), 50);
    lv_obj_set_layout(tact, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(tact, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(tact, 8, 0);

    g_ui.thresh_save_btn = ui_make_btn(tact, "MAKE DEFAULT", &lv_font_montserrat_16,
                                       thresh_save_cb, NULL, &g_ui.thresh_save_lbl);
    lv_obj_set_flex_grow(g_ui.thresh_save_btn, 1);
    lv_obj_set_height(g_ui.thresh_save_btn, 48);

    g_ui.thresh_revert_btn = ui_make_btn(tact, "REVERT", &lv_font_montserrat_16,
                                         thresh_revert_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.thresh_revert_btn, 1);
    lv_obj_set_height(g_ui.thresh_revert_btn, 48);

    g_ui.thresh_factory_btn = ui_make_btn(tact, "RESTORE FACTORY DEFAULTS", &lv_font_montserrat_16,
                                          thresh_factory_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.thresh_factory_btn, 1);
    lv_obj_set_height(g_ui.thresh_factory_btn, 48);

    /* Column 3: Display, Sensors & OTA (7 status rows incl. 48V MHEV Health & Version + 2x2 toggles) */
    lv_obj_t *slist = ui_make_box(g_ui.diag_cards[2], LV_PCT(100), 100);
    lv_obj_set_flex_grow(slist, 1);
    lv_obj_set_layout(slist, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(slist, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(slist, 5, 0);

    static const char *kSysKeys[7] = {
        "Auto-Dim", "Clock Format",
        "GPS", "Compass Cal", "48V MHEV", "Wi-Fi OTA", "Version"
    };
    for (int i = 0; i < 7; i++) {
        lv_obj_t *r = ui_make_card(slist, LV_PCT(100), 37, 9, 1);
        lv_obj_set_style_pad_hor(r, 12, 0);
        ui_set_flex(r, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        g_ui.sys_rows[i]     = r;
        g_ui.sys_key_lbls[i] = ui_make_label(r, kSysKeys[i], &lv_font_montserrat_14);
        g_ui.sys_val_lbls[i] = ui_make_label(r, NULL, &lv_font_montserrat_14);
    }

    lv_obj_t *row1 = ui_make_box(g_ui.diag_cards[2], LV_PCT(100), 48);
    lv_obj_set_layout(row1, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(row1, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row1, 8, 0);
    g_ui.btn_autodim = ui_make_toggle_btn(row1, "AUTO-DIM", autodim_toggle_cb, &g_ui.btn_autodim_dot, &g_ui.btn_autodim_lbl);
    g_ui.btn_clock24 = ui_make_toggle_btn(row1, "24H",      clock24_toggle_cb, &g_ui.btn_clock24_dot, &g_ui.btn_clock24_lbl);

    lv_obj_t *row2 = ui_make_box(g_ui.diag_cards[2], LV_PCT(100), 48);
    lv_obj_set_layout(row2, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(row2, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row2, 8, 0);
    g_ui.btn_compcal = ui_make_toggle_btn(row2, "COMPASS CAL", compcal_open_cb, &g_ui.btn_compcal_dot, &g_ui.btn_compcal_lbl);
    g_ui.btn_ota     = ui_make_toggle_btn(row2, "OTA",         ota_toggle_cb,   &g_ui.btn_ota_dot,     &g_ui.btn_ota_lbl);

    g_ui.btn_repair_ble = ui_make_btn(g_ui.diag_cards[2], "RE-PAIR / FORGET BLE", &lv_font_montserrat_14,
                                      ble_repair_cb, NULL, &g_ui.btn_repair_ble_lbl);
    lv_obj_set_size(g_ui.btn_repair_ble, LV_PCT(100), 46);
    lv_obj_set_style_border_width(g_ui.btn_repair_ble, 1, 0);
}

void ui_refresh_diagnostics(void) {
    defender_palette_t pal = ui_get_palette(g_ui.is_night);

    for (int i = 0; i < 3; i++) {
        ui_style_surface(g_ui.diag_cards[i], pal.surface, pal.border);
        lv_obj_set_style_text_color(g_ui.diag_hdrs[i], pal.muted, 0);
        lv_obj_set_style_border_color(g_ui.diag_hdrs[i], pal.border, 0);
    }

    /* Column 1: DTCs */
    ui_style_surface(g_ui.dtc_list_box, pal.bg, pal.border);
    ui_style_btn(g_ui.dtc_scan_btn, NULL, pal.accent_dim, pal.accent, pal.text);
    ui_style_btn(g_ui.dtc_clear_btn, NULL, pal.red_bg, pal.red, pal.text);

    if (g_ui.dtc_disconnected_msg && !g_ui.telem.obd_connected) {
        lv_label_set_text(g_ui.dtc_status_lbl, "OBD-II NOT CONNECTED");
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.amber, 0);
    } else if (g_ui.telem.dtc_scan_in_progress) {
        lv_label_set_text(g_ui.dtc_status_lbl, "SCANNING ECU VIA OBD-II...");
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.muted, 0);
    } else if (g_ui.telem.dtc_count == 0) {
        lv_label_set_text(g_ui.dtc_status_lbl, "NO ACTIVE FAULT CODES\nOBD-II Mode 03 Clean");
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.accent, 0);
    } else {
        char dbuf[700];
        dbuf[0] = '\0';
        size_t pos = 0;
        uint8_t cnt = g_ui.telem.dtc_count;
        if (cnt > DEFENDER_MAX_DTCS) cnt = DEFENDER_MAX_DTCS;
        for (uint8_t i = 0; i < cnt && pos < sizeof(dbuf) - 1; i++) {
            size_t rem = sizeof(dbuf) - pos;
            int w = snprintf(dbuf + pos, rem, "%s%s: %s",
                             i > 0 ? "\n\n" : "",
                             g_ui.telem.dtc_codes[i],
                             g_ui.telem.dtc_descs[i][0] ? g_ui.telem.dtc_descs[i] : "Active Fault");
            if (w > 0) {
                pos += ((size_t)w < rem) ? (size_t)w : (rem - 1);
            }
        }
        lv_label_set_text(g_ui.dtc_status_lbl, dbuf);
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.red, 0);
    }

    /* Column 2: Warning Thresholds */
    bool any_dirty = false;
    defender_thresholds_t fac = defender_default_thresholds();
    bool differs_factory = !defender_thresholds_equal(&g_ui.saved_thresholds, &fac);

    for (int i = 0; i < THRESH_COUNT; i++) {
        const defender_thresh_meta_t *tm = defender_get_thresh_meta((defender_thresh_id_t)i);
        float cur = defender_get_thresh_value(&g_ui.thresholds, (defender_thresh_id_t)i);
        float sav = defender_get_thresh_value(&g_ui.saved_thresholds, (defender_thresh_id_t)i);
        bool dirty = fabsf(cur - sav) > 0.01f;
        if (dirty) any_dirty = true;

        ui_style_surface(g_ui.thresh_rows[i], dirty ? pal.accent_dim : pal.bg, dirty ? pal.accent : pal.border);
        lv_obj_set_style_text_color(g_ui.thresh_name_lbls[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.thresh_val_lbls[i], pal.amber, 0);

        ui_style_btn(g_ui.thresh_minus_btns[i], NULL, pal.surface2, pal.border, pal.text);
        ui_style_btn(g_ui.thresh_plus_btns[i], NULL, pal.surface2, pal.border, pal.text);

        char nbuf[40], vbuf[20];
        snprintf(nbuf, sizeof(nbuf), "%s%s", tm->label, dirty ? " *" : "");
        lv_label_set_text(g_ui.thresh_name_lbls[i], nbuf);
        if (tm->decimals == 1) snprintf(vbuf, sizeof(vbuf), "%.1f%s", cur, tm->unit);
        else                   snprintf(vbuf, sizeof(vbuf), "%.0f%s", cur, tm->unit);
        lv_label_set_text(g_ui.thresh_val_lbls[i], vbuf);
    }

    /* 4 mutually exclusive states for threshold action bar */
    ui_style_btn(g_ui.thresh_save_btn, g_ui.thresh_save_lbl, pal.accent_dim, pal.accent, pal.text);
    ui_style_btn(g_ui.thresh_revert_btn, NULL, pal.bg, pal.border, pal.muted);
    ui_style_btn(g_ui.thresh_factory_btn, NULL, pal.bg, pal.border, pal.muted);

    if (any_dirty) {
        lv_label_set_text(g_ui.thresh_save_lbl, "MAKE DEFAULT");
        lv_obj_remove_state(g_ui.thresh_save_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(g_ui.thresh_save_btn, LV_OPA_COVER, 0);
        lv_obj_remove_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    } else if (g_ui.thresh_saved_flash) {
        lv_label_set_text(g_ui.thresh_save_lbl, "SAVED AS DEFAULT " LV_SYMBOL_OK);
        lv_obj_add_state(g_ui.thresh_save_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(g_ui.thresh_save_btn, LV_OPA_90, 0);
        lv_obj_remove_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    } else if (differs_factory) {
        lv_obj_add_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    }

    /* Column 3: System status rows (7 rows incl. 48V MHEV Health & Version) */
    for (int i = 0; i < 7; i++) {
        ui_style_surface(g_ui.sys_rows[i], pal.bg, pal.border);
        lv_obj_set_style_text_color(g_ui.sys_key_lbls[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[i], pal.text, 0);
    }

    lv_label_set_text(g_ui.sys_val_lbls[0], g_ui.auto_dim_session ? "ON" : "OFF");
    lv_label_set_text(g_ui.sys_val_lbls[1], g_ui.prefs.clock_24h ? "24-Hour" : "12-Hour");

    char gbuf[36];
    if (g_ui.telem.gps_fix_valid) {
        snprintf(gbuf, sizeof(gbuf), "3D Fix \xE2\x80\xA2 %u Sat", (unsigned)g_ui.telem.gps_satellites);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[2], pal.accent, 0);
    } else {
        snprintf(gbuf, sizeof(gbuf), "Searching \xE2\x80\xA2 %u Sat", (unsigned)g_ui.telem.gps_satellites);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[2], pal.amber, 0);
    }
    lv_label_set_text(g_ui.sys_val_lbls[2], gbuf);

    char calbuf[32], calqbuf[64];
    if (g_ui.telem.mag_cal_accuracy >= 3) snprintf(calbuf, sizeof(calbuf), "Calibrated (3/3)");
    else snprintf(calbuf, sizeof(calbuf), "In Progress (%u/3)", (unsigned)g_ui.telem.mag_cal_accuracy);
    lv_label_set_text(g_ui.sys_val_lbls[3], calbuf);
    lv_obj_set_style_text_color(g_ui.sys_val_lbls[3], pal.accent, 0);

    /* Row 4: 48V MHEV Health summary */
    if (g_ui.telem.mhev_pack_v_valid) {
        defender_alert_level_t mh = defender_eval_mhev_health(
            g_ui.telem.mhev_pack_v, g_ui.telem.mhev_pack_v_valid,
            g_ui.telem.mhev_cell_max_mv, g_ui.telem.mhev_cell_min_mv, g_ui.telem.mhev_cells_valid,
            g_ui.telem.mhev_temp_max_f, g_ui.telem.mhev_temp_valid);
        char mhbuf[48];
        if (g_ui.telem.mhev_cells_valid && g_ui.telem.mhev_cell_max_mv >= g_ui.telem.mhev_cell_min_mv) {
            unsigned dmv = (unsigned)(g_ui.telem.mhev_cell_max_mv - g_ui.telem.mhev_cell_min_mv);
            if (g_ui.telem.mhev_temp_valid && isfinite(g_ui.telem.mhev_temp_max_f)) {
                snprintf(mhbuf, sizeof(mhbuf), "%.1fV \xE2\x80\xA2 d%umV \xE2\x80\xA2 %.0f\xC2\xB0" "F",
                         g_ui.telem.mhev_pack_v, dmv, g_ui.telem.mhev_temp_max_f);
            } else {
                snprintf(mhbuf, sizeof(mhbuf), "%.1fV \xE2\x80\xA2 d%umV",
                         g_ui.telem.mhev_pack_v, dmv);
            }
        } else {
            snprintf(mhbuf, sizeof(mhbuf), "%.1fV", g_ui.telem.mhev_pack_v);
        }
        lv_label_set_text(g_ui.sys_val_lbls[4], mhbuf);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[4],
                                    (mh == ALERT_CRITICAL) ? pal.red :
                                    (mh == ALERT_CAUTION)  ? pal.amber : pal.accent, 0);
    } else {
        lv_label_set_text(g_ui.sys_val_lbls[4], "--");
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[4], pal.muted, 0);
    }

    snprintf(calqbuf, sizeof(calqbuf), "MAGNETOMETER ACCURACY: %u / 3 (TURN 360\xC2\xB0)",
             (unsigned)g_ui.telem.mag_cal_accuracy);
    lv_label_set_text(g_ui.cal_quality_lbl, calqbuf);

    const char *ssid = g_ui.telem.ota_ssid[0] ? g_ui.telem.ota_ssid : "Defender-L663-OTA";
    const char *url  = g_ui.telem.ota_url[0]  ? g_ui.telem.ota_url  : "http://192.168.4.1/ota";
    bool ota_err = (!g_ui.telem.ota_active && strstr(g_ui.telem.ota_url, "Error") != NULL);
    char ota_addr[112];
    if (ota_err) {
        snprintf(ota_addr, sizeof(ota_addr), "Hotspot Error\n%s", g_ui.telem.ota_url);
    } else {
        snprintf(ota_addr, sizeof(ota_addr), "SSID: %s\nURL: %s", ssid, url);
    }
    lv_label_set_text(g_ui.ota_addr_lbl, ota_addr);

    if (g_ui.ota_enabled) {
        if (ota_err) {
            lv_label_set_text(g_ui.sys_val_lbls[5], "ERROR - Wi-Fi Init");
            lv_obj_set_style_text_color(g_ui.sys_val_lbls[5], pal.red, 0);
        } else {
            /* Parse dynamic host segment from ota_url (between "://" and "/" or end) */
            const char *host_start = strstr(url, "://");
            host_start = host_start ? (host_start + 3) : url;
            const char *host_end = strchr(host_start, '/');
            size_t host_len = host_end ? (size_t)(host_end - host_start) : strlen(host_start);
            char host_buf[32];
            if (host_len == 0) {
                snprintf(host_buf, sizeof(host_buf), "192.168.4.1");
            } else {
                if (host_len >= sizeof(host_buf)) host_len = sizeof(host_buf) - 1;
                memcpy(host_buf, host_start, host_len);
                host_buf[host_len] = '\0';
            }
            char ota_status[48];
            snprintf(ota_status, sizeof(ota_status), "ON - %s", host_buf);
            lv_label_set_text(g_ui.sys_val_lbls[5], ota_status);
            lv_obj_set_style_text_color(g_ui.sys_val_lbls[5], pal.amber, 0);
        }
    } else {
        lv_label_set_text(g_ui.sys_val_lbls[5], "OFF");
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[5], pal.muted, 0);
    }

    lv_label_set_text(g_ui.sys_val_lbls[6], "v" DEFENDER_APP_VERSION);
    lv_obj_set_style_text_color(g_ui.sys_val_lbls[6], pal.text, 0);

    ui_style_toggle_button(g_ui.btn_autodim, g_ui.btn_autodim_dot, g_ui.btn_autodim_lbl, g_ui.auto_dim_session, false, &pal);
    ui_style_toggle_button(g_ui.btn_clock24, g_ui.btn_clock24_dot, g_ui.btn_clock24_lbl, g_ui.prefs.clock_24h, false, &pal);
    ui_style_toggle_button(g_ui.btn_compcal, g_ui.btn_compcal_dot, g_ui.btn_compcal_lbl, false, false, &pal);
    ui_style_toggle_button(g_ui.btn_ota,     g_ui.btn_ota_dot,     g_ui.btn_ota_lbl,     g_ui.ota_enabled, true, &pal);

    if (g_ui.ble_repair_flash) {
        lv_label_set_text(g_ui.btn_repair_ble_lbl, "FORGOT BONDS - SCANNING...");
        ui_style_btn(g_ui.btn_repair_ble, g_ui.btn_repair_ble_lbl, pal.amber_bg, pal.amber, pal.amber);
    } else {
        lv_label_set_text(g_ui.btn_repair_ble_lbl, "RE-PAIR / FORGET BLE");
        ui_style_btn(g_ui.btn_repair_ble, g_ui.btn_repair_ble_lbl, pal.bg, pal.border, pal.muted);
    }
}
