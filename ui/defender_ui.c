#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ui_ctx_t g_ui;

/* =========================================================================
 * Shared Timer, Modal Guard & Navigation Helpers
 * ========================================================================= */
void ui_cancel_timer(lv_timer_t **t) {
    if (t && *t) {
        lv_timer_delete(*t);
        *t = NULL;
    }
}

static bool any_modal_open(void) {
    return g_ui.picker_open || g_ui.ota_modal_open || g_ui.cal_modal_open || g_ui.level_modal_open;
}

static bool handle_swipe_delta(int32_t dx, int32_t dy) {
    if (any_modal_open()) return false;
    if (abs(dx) > 90 && abs(dx) > abs(dy)) {
        int next = (g_ui.active_page + (dx < 0 ? 1 : -1) + 4) % 4;
        ui_show_page(next);
        return true;
    }
    return false;
}

static void root_pointer_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);

    if (code == LV_EVENT_PRESSED) {
        g_ui.swipe_consumed = false;
        if (any_modal_open()) {
            g_ui.swipe_tracking = false;
            return;
        }
        g_ui.swipe_tracking = true;
        g_ui.swipe_start = pt;
    } else if (code == LV_EVENT_RELEASED) {
        if (!g_ui.swipe_tracking) return;
        g_ui.swipe_tracking = false;
        if (handle_swipe_delta(pt.x - g_ui.swipe_start.x, pt.y - g_ui.swipe_start.y)) {
            g_ui.swipe_consumed = true;
        }
    }
}

static void nav_tab_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    ui_show_page(idx);
}

static void night_btn_cb(lv_event_t *e) {
    (void)e;
    defender_toggle_night_single_tap(&g_ui.auto_dim_session, &g_ui.night_manual,
                                     g_ui.telem.ambient_lux, g_ui.prefs.lux_night_threshold);
    ui_refresh_all();
}

/* =========================================================================
 * Topbar Construction & Refresh
 * ========================================================================= */
static void build_topbar(void) {
    g_ui.topbar = ui_make_box(g_ui.root, DEFENDER_DISP_HOR_RES, 108);
    lv_obj_set_pos(g_ui.topbar, 0, 0);
    lv_obj_set_style_bg_opa(g_ui.topbar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(g_ui.topbar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(g_ui.topbar, 1, 0);
    lv_obj_set_style_pad_hor(g_ui.topbar, 16, 0);
    ui_set_flex(g_ui.topbar, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    /* Left: Brand */
    lv_obj_t *brand = ui_make_box(g_ui.topbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    ui_set_flex(brand, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(brand, 10, 0);

    g_ui.brand_label = ui_make_label(brand, "DEFENDER", &lv_font_montserrat_22);
    lv_obj_set_style_text_letter_space(g_ui.brand_label, 2, 0);

    g_ui.brand_pill = ui_make_card(brand, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 5, 1);
    lv_obj_set_style_pad_ver(g_ui.brand_pill, 4, 0);
    lv_obj_set_style_pad_hor(g_ui.brand_pill, 9, 0);
    g_ui.brand_pill_lbl = ui_make_label(g_ui.brand_pill, "P400", &lv_font_montserrat_14);

    /* Center: 4 Nav Tabs */
    g_ui.nav_box = ui_make_card(g_ui.topbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 12, 1);
    lv_obj_set_style_pad_all(g_ui.nav_box, 6, 0);
    lv_obj_set_style_pad_column(g_ui.nav_box, 4, 0);
    lv_obj_set_layout(g_ui.nav_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.nav_box, LV_FLEX_FLOW_ROW);

    static const char *kTabNames[4] = {"ON ROAD", "OFF ROAD", "CHASSIS", "DIAGNOSTICS"};
    for (int i = 0; i < 4; i++) {
        g_ui.nav_tabs[i] = ui_make_btn(g_ui.nav_box, kTabNames[i], &lv_font_montserrat_16,
                                       nav_tab_cb, (void *)(intptr_t)i, &g_ui.nav_tab_lbls[i]);
        lv_obj_set_style_radius(g_ui.nav_tabs[i], 9, 0);
        lv_obj_set_style_border_width(g_ui.nav_tabs[i], 0, 0);
        lv_obj_set_style_pad_ver(g_ui.nav_tabs[i], 19, 0);
        lv_obj_set_style_pad_hor(g_ui.nav_tabs[i], 13, 0);
    }

    /* Right: Clock + Contextual Save Bar OR (OBDLink + Day/Night) */
    lv_obj_t *right = ui_make_box(g_ui.topbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    ui_set_flex(right, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 10, 0);

    g_ui.clock_box = ui_make_box(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.clock_box, 8, 0);
    lv_obj_set_style_border_width(g_ui.clock_box, 0, 0);
    lv_obj_set_style_bg_opa(g_ui.clock_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_ver(g_ui.clock_box, 15, 0);
    lv_obj_set_style_pad_hor(g_ui.clock_box, 14, 0);
    g_ui.clock_lbl = ui_make_label(g_ui.clock_box, "--:--", &lv_font_montserrat_20);

    /* Contextual Save Group (hidden by default) */
    g_ui.save_layout_group = ui_make_box(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_layout(g_ui.save_layout_group, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.save_layout_group, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(g_ui.save_layout_group, 8, 0);
    lv_obj_add_flag(g_ui.save_layout_group, LV_OBJ_FLAG_HIDDEN);

    g_ui.save_layout_btn = ui_make_btn(g_ui.save_layout_group, "SAVE DEFAULT", &lv_font_montserrat_16,
                                       ui_save_layout_cb, NULL, &g_ui.save_layout_lbl);
    lv_obj_set_style_pad_ver(g_ui.save_layout_btn, 15, 0);
    lv_obj_set_style_pad_hor(g_ui.save_layout_btn, 15, 0);

    g_ui.revert_layout_btn = ui_make_btn(g_ui.save_layout_group, "REVERT", &lv_font_montserrat_16,
                                         ui_revert_layout_cb, NULL, &g_ui.revert_layout_lbl);
    lv_obj_set_style_pad_ver(g_ui.revert_layout_btn, 15, 0);
    lv_obj_set_style_pad_hor(g_ui.revert_layout_btn, 15, 0);

    /* Normal BLE Status Pill */
    g_ui.obd_box = ui_make_card(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 10, 1);
    lv_obj_set_style_pad_ver(g_ui.obd_box, 17, 0);
    lv_obj_set_style_pad_hor(g_ui.obd_box, 12, 0);
    lv_obj_set_style_pad_column(g_ui.obd_box, 7, 0);
    ui_set_flex(g_ui.obd_box, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    g_ui.obd_dot = ui_make_box(g_ui.obd_box, 10, 10);
    lv_obj_set_style_radius(g_ui.obd_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(g_ui.obd_dot, LV_OPA_COVER, 0);

    g_ui.obd_lbl = ui_make_label(g_ui.obd_box, "OBD-II", &lv_font_montserrat_16);

    /* Day/Night Button */
    g_ui.night_btn = ui_make_btn(right, "DAY", &lv_font_montserrat_16,
                                 night_btn_cb, NULL, &g_ui.night_lbl);
    lv_obj_set_style_border_width(g_ui.night_btn, 1, 0);
    lv_obj_set_style_pad_ver(g_ui.night_btn, 18, 0);
    lv_obj_set_style_pad_hor(g_ui.night_btn, 16, 0);
}

void ui_refresh_topbar(void) {
    defender_palette_t pal = ui_get_palette(g_ui.is_night);

    for (int i = 0; i < 4; i++) {
        bool act = (i == g_ui.active_page);
        ui_style_surface(g_ui.nav_tabs[i], act ? pal.surface2 : pal.bg, pal.text);
        lv_obj_set_style_bg_opa(g_ui.nav_tabs[i], act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_side(g_ui.nav_tabs[i], LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(g_ui.nav_tabs[i], act ? 2 : 0, 0);
        lv_obj_set_style_text_color(g_ui.nav_tab_lbls[i], act ? pal.text : pal.muted, 0);
    }

    char cbuf[16];
    defender_format_clock(g_ui.telem.local_hour, g_ui.telem.local_minute,
                          g_ui.telem.time_valid, g_ui.prefs.clock_24h, cbuf, sizeof(cbuf));
    lv_label_set_text(g_ui.clock_lbl, cbuf);

    /* OBD-II status pill */
    if (g_ui.telem.obd_connected) {
        lv_obj_set_style_bg_color(g_ui.obd_dot, pal.accent, 0);
        lv_label_set_text(g_ui.obd_lbl, "OBD-II");
        lv_obj_set_style_text_color(g_ui.obd_lbl, pal.text, 0);
    } else if (g_ui.ble_repair_flash) {
        lv_obj_set_style_bg_color(g_ui.obd_dot, pal.amber, 0);
        lv_label_set_text(g_ui.obd_lbl, "SCANNING...");
        lv_obj_set_style_text_color(g_ui.obd_lbl, pal.amber, 0);
    } else {
        lv_obj_set_style_bg_color(g_ui.obd_dot, pal.amber, 0);
        lv_label_set_text(g_ui.obd_lbl, "NO OBD");
        lv_obj_set_style_text_color(g_ui.obd_lbl, pal.muted, 0);
    }

    /* Day/Night label */
    char nbuf[20];
    snprintf(nbuf, sizeof(nbuf), "%s%s",
             g_ui.is_night ? "NIGHT" : "DAY",
             g_ui.auto_dim_session ? " \xE2\x80\xA2 A" : "");
    lv_label_set_text(g_ui.night_lbl, nbuf);

    /* Contextual Layout Save Bar */
    bool dirty = !defender_layouts_equal(&g_ui.layout, &g_ui.saved_layout);
    if (dirty || g_ui.layout_saved_flash) {
        lv_obj_remove_flag(g_ui.save_layout_group, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.obd_box, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.night_btn, LV_OBJ_FLAG_HIDDEN);

        if (g_ui.layout_saved_flash) {
            lv_label_set_text(g_ui.save_layout_lbl, "SAVED " LV_SYMBOL_OK);
            lv_obj_add_state(g_ui.save_layout_btn, LV_STATE_DISABLED);
            lv_obj_set_style_opa(g_ui.save_layout_btn, LV_OPA_90, 0);
            lv_obj_add_flag(g_ui.revert_layout_btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(g_ui.save_layout_lbl, "SAVE DEFAULT");
            lv_obj_remove_state(g_ui.save_layout_btn, LV_STATE_DISABLED);
            lv_obj_set_style_opa(g_ui.save_layout_btn, LV_OPA_COVER, 0);
            lv_obj_remove_flag(g_ui.revert_layout_btn, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        lv_obj_add_flag(g_ui.save_layout_group, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_state(g_ui.save_layout_btn, LV_STATE_DISABLED);
        lv_obj_remove_flag(g_ui.obd_box, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g_ui.night_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

void ui_show_page(int idx) {
    if (idx < 0 || idx > 3) return;
    g_ui.active_page = idx;
    for (int i = 0; i < 4; i++) {
        if (i == idx) lv_obj_remove_flag(g_ui.pages[i], LV_OBJ_FLAG_HIDDEN);
        else          lv_obj_add_flag(g_ui.pages[i], LV_OBJ_FLAG_HIDDEN);
    }
    ui_refresh_topbar();
    if (idx == 0) ui_refresh_onroad();
    if (idx == 1) ui_refresh_offroad();
    if (idx == 2) ui_refresh_chassis();
    if (idx == 3) ui_refresh_diagnostics();
}

void ui_refresh_all(void) {
    if (!g_ui.initialized) return;
    ui_apply_theme_styles();
    ui_refresh_topbar();
    ui_refresh_onroad();
    ui_refresh_offroad();
    ui_refresh_chassis();
    ui_refresh_diagnostics();
}

/* =========================================================================
 * Public API (defender_ui.h)
 * ========================================================================= */
void defender_ui_init(const defender_thresholds_t *initial_thresholds,
                      const defender_display_prefs_t *initial_prefs,
                      const defender_layout_config_t *initial_layout,
                      const defender_ui_callbacks_t *callbacks) {
    if (g_ui.initialized) defender_ui_deinit();
    memset(&g_ui, 0, sizeof(g_ui));

    g_ui.saved_thresholds = initial_thresholds ? *initial_thresholds : defender_default_thresholds();
    g_ui.thresholds       = g_ui.saved_thresholds;
    g_ui.prefs            = initial_prefs ? *initial_prefs : defender_default_display_prefs();
    g_ui.auto_dim_session = g_ui.prefs.auto_dim_enabled;
    g_ui.saved_layout     = initial_layout ? *initial_layout : defender_default_layout();
    g_ui.layout           = g_ui.saved_layout;
    if (callbacks) g_ui.cb = *callbacks;

    /* Always boot safe defaults */
    g_ui.ota_enabled  = false;
    g_ui.night_manual = false;
    g_ui.active_page  = 0;
    g_ui.last_backlight_pct = 255;

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_remove_style_all(scr);
    lv_obj_set_size(scr, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    g_ui.root = ui_make_box(scr, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_style_bg_opa(g_ui.root, LV_OPA_COVER, 0);
    lv_obj_add_flag(g_ui.root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_ui.root, root_pointer_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(g_ui.root, root_pointer_cb, LV_EVENT_RELEASED, NULL);

    g_ui.topdown_buf = defender_topdown_decode_argb8888();
    if (g_ui.topdown_buf != NULL) {
        g_ui.topdown_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
        g_ui.topdown_dsc.header.cf     = LV_COLOR_FORMAT_ARGB8888;
        g_ui.topdown_dsc.header.flags  = 0;
        g_ui.topdown_dsc.header.w      = DEFENDER_TOPDOWN_W;
        g_ui.topdown_dsc.header.h      = DEFENDER_TOPDOWN_H;
        g_ui.topdown_dsc.header.stride = DEFENDER_TOPDOWN_W * 4u;
        g_ui.topdown_dsc.data_size     = (uint32_t)(DEFENDER_TOPDOWN_W * DEFENDER_TOPDOWN_H * 4u);
        g_ui.topdown_dsc.data          = g_ui.topdown_buf;
    }

    build_topbar();
    ui_build_page_onroad();
    ui_build_page_offroad();
    ui_build_page_chassis();
    ui_build_page_diagnostics();
    ui_build_modals();

    g_ui.initialized = true;
    ui_show_page(0);
    ui_refresh_all();
}

void defender_ui_update(const defender_telemetry_t *telemetry) {
    if (!g_ui.initialized || !telemetry) return;
    g_ui.telem = *telemetry;
    if (g_ui.telem.obd_connected) {
        g_ui.dtc_disconnected_msg = false;
        if (g_ui.ble_repair_flash) {
            ui_cancel_timer(&g_ui.ble_repair_flash_timer);
            g_ui.ble_repair_flash = false;
        }
    }
    ui_refresh_all();
}

void defender_ui_deinit(void) {
    if (!g_ui.initialized) return;
    ui_cancel_timer(&g_ui.layout_flash_timer);
    ui_cancel_timer(&g_ui.thresh_flash_timer);
    ui_cancel_timer(&g_ui.zero_flash_timer);
    ui_cancel_timer(&g_ui.ble_repair_flash_timer);
    if (g_ui.root) {
        lv_obj_delete(g_ui.root);
        g_ui.root = NULL;
    }
    if (g_ui.topdown_buf) {
        free(g_ui.topdown_buf);
        g_ui.topdown_buf = NULL;
    }
    memset(&g_ui, 0, sizeof(g_ui));
}

/* =========================================================================
 * Test Inspection & Synthetic Input Hooks (defender_ui_test.h)
 * ========================================================================= */
void defender_ui_test_get_snapshot(defender_ui_snapshot_t *out) {
    if (!out) return;
    out->active_page            = g_ui.active_page;
    out->picker_open            = g_ui.picker_open;
    out->ota_modal_open         = g_ui.ota_modal_open;
    out->cal_modal_open         = g_ui.cal_modal_open;
    out->level_modal_open       = g_ui.level_modal_open;
    out->ota_enabled            = g_ui.ota_enabled;
    out->is_night               = g_ui.is_night;
    out->auto_dim_session       = g_ui.auto_dim_session;
    out->clock_24h              = g_ui.prefs.clock_24h;
    out->layout_dirty           = !defender_layouts_equal(&g_ui.layout, &g_ui.saved_layout);
    out->layout_saved_flash     = g_ui.layout_saved_flash;
    out->thresholds_dirty       = !defender_thresholds_equal(&g_ui.thresholds, &g_ui.saved_thresholds);
    out->thresholds_saved_flash = g_ui.thresh_saved_flash;
    out->ble_repair_flash       = g_ui.ble_repair_flash;
    out->last_backlight_pct     = g_ui.last_backlight_pct;
    out->active_layout          = g_ui.layout;
    out->saved_layout           = g_ui.saved_layout;
    out->active_thresholds      = g_ui.thresholds;
    out->saved_thresholds       = g_ui.saved_thresholds;
}

void defender_ui_test_simulate_swipe(int32_t start_x, int32_t start_y, int32_t end_x, int32_t end_y) {
    handle_swipe_delta(end_x - start_x, end_y - start_y);
}

lv_obj_t *defender_ui_test_get_nav_tab(int page_idx) { return (page_idx >= 0 && page_idx < 4) ? g_ui.nav_tabs[page_idx] : NULL; }
lv_obj_t *defender_ui_test_get_clock_label(void) { return g_ui.clock_lbl; }
lv_obj_t *defender_ui_test_get_obd_label(void) { return g_ui.obd_lbl; }
lv_obj_t *defender_ui_test_get_night_btn(void) { return g_ui.night_btn; }
lv_obj_t *defender_ui_test_get_night_label(void) { return g_ui.night_lbl; }
lv_obj_t *defender_ui_test_get_save_layout_btn(void) { return g_ui.save_layout_btn; }
lv_obj_t *defender_ui_test_get_save_layout_label(void) { return g_ui.save_layout_lbl; }
lv_obj_t *defender_ui_test_get_revert_layout_btn(void) { return g_ui.revert_layout_btn; }

lv_obj_t *defender_ui_test_get_gauge_tile(int slot_idx) { return (slot_idx >= 0 && slot_idx < 6) ? g_ui.gauge_tiles[slot_idx] : NULL; }
lv_obj_t *defender_ui_test_get_gauge_badge_label(int slot_idx) { return (slot_idx >= 0 && slot_idx < 6) ? g_ui.gauge_badge_lbls[slot_idx] : NULL; }
lv_obj_t *defender_ui_test_get_gauge_dirty_dot(int slot_idx) { return (slot_idx >= 0 && slot_idx < 6) ? g_ui.gauge_dirty_dots[slot_idx] : NULL; }
lv_obj_t *defender_ui_test_get_picker_backdrop(void) { return g_ui.picker_backdrop; }
lv_obj_t *defender_ui_test_get_picker_item(defender_metric_id_t m) { return (m >= 0 && m < METRIC_COUNT) ? g_ui.picker_items[m] : NULL; }
lv_obj_t *defender_ui_test_get_picker_factory_btn(void) { return g_ui.picker_factory_btn; }
lv_obj_t *defender_ui_test_get_picker_close_btn(void) { return g_ui.picker_close_btn; }

lv_obj_t *defender_ui_test_get_pitch_val_label(void) { return g_ui.pitch_val_lbl; }
lv_obj_t *defender_ui_test_get_pitch_dir_label(void) { return g_ui.pitch_dir_lbl; }
lv_obj_t *defender_ui_test_get_roll_val_label(void) { return g_ui.roll_val_lbl; }
lv_obj_t *defender_ui_test_get_roll_dir_label(void) { return g_ui.roll_dir_lbl; }
lv_obj_t *defender_ui_test_get_zero_btn(void) { return g_ui.zero_btn; }
lv_obj_t *defender_ui_test_get_zero_btn_label(void) { return g_ui.zero_btn_lbl; }
lv_obj_t *defender_ui_test_get_compass_title_label(void) { return g_ui.compass_title_lbl; }
lv_obj_t *defender_ui_test_get_compass_val_label(void) { return g_ui.compass_val_lbl; }
lv_obj_t *defender_ui_test_get_gps_hdg_val_label(void) { return g_ui.gps_hdg_val_lbl; }
lv_obj_t *defender_ui_test_get_gps_hdg_sub_label(void) { return g_ui.gps_hdg_sub_lbl; }
lv_obj_t *defender_ui_test_get_elev_val_label(void) { return g_ui.elev_val_lbl; }
lv_obj_t *defender_ui_test_get_gps_fix_label(void) { return g_ui.gps_fix_lbl; }
lv_obj_t *defender_ui_test_get_gps_coords_label(void) { return g_ui.gps_coords_lbl; }
lv_obj_t *defender_ui_test_get_gps_speed_label(void) { return g_ui.gps_speed_lbl; }
lv_obj_t *defender_ui_test_get_stress_val_label(int idx) { return (idx >= 0 && idx < 4) ? g_ui.stress_val_lbls[idx] : NULL; }

lv_obj_t *defender_ui_test_get_chassis_tire_psi_label(int corner) { return (corner >= 0 && corner < 4) ? g_ui.chassis_tire_psi_lbls[corner] : NULL; }
lv_obj_t *defender_ui_test_get_chassis_air_label(int corner) { return (corner >= 0 && corner < 4) ? g_ui.chassis_air_lbls[corner] : NULL; }
lv_obj_t *defender_ui_test_get_chassis_height_label(void) { return g_ui.chassis_height_val; }
lv_obj_t *defender_ui_test_get_chassis_terrain_label(void) { return g_ui.chassis_terrain_val; }
lv_obj_t *defender_ui_test_get_chassis_gear_label(void) { return g_ui.chassis_gear_val; }
lv_obj_t *defender_ui_test_get_chassis_tcase_label(void) { return g_ui.chassis_tcase_val; }
lv_obj_t *defender_ui_test_get_chassis_torque_label(void) { return g_ui.chassis_torque_val; }
lv_obj_t *defender_ui_test_get_chassis_mhev_v_label(void) { return g_ui.chassis_mhev_vals[1]; }
lv_obj_t *defender_ui_test_get_chassis_mhev_delta_label(void) { return g_ui.chassis_mhev_vals[2]; }

lv_obj_t *defender_ui_test_get_dtc_status_label(void) { return g_ui.dtc_status_lbl; }
lv_obj_t *defender_ui_test_get_dtc_scan_btn(void) { return g_ui.dtc_scan_btn; }
lv_obj_t *defender_ui_test_get_dtc_clear_btn(void) { return g_ui.dtc_clear_btn; }
lv_obj_t *defender_ui_test_get_thresh_minus_btn(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_minus_btns[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_plus_btn(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_plus_btns[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_name_label(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_name_lbls[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_val_label(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_val_lbls[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_save_btn(void) { return g_ui.thresh_save_btn; }
lv_obj_t *defender_ui_test_get_thresh_revert_btn(void) { return g_ui.thresh_revert_btn; }
lv_obj_t *defender_ui_test_get_thresh_factory_btn(void) { return g_ui.thresh_factory_btn; }
lv_obj_t *defender_ui_test_get_sys_autodim_label(void) { return g_ui.sys_val_lbls[0]; }
lv_obj_t *defender_ui_test_get_sys_clock_label(void) { return g_ui.sys_val_lbls[1]; }
lv_obj_t *defender_ui_test_get_sys_gps_label(void) { return g_ui.sys_val_lbls[2]; }
lv_obj_t *defender_ui_test_get_sys_cal_label(void) { return g_ui.sys_val_lbls[3]; }
lv_obj_t *defender_ui_test_get_sys_mhev_label(void) { return g_ui.sys_val_lbls[4]; }
lv_obj_t *defender_ui_test_get_sys_ota_label(void) { return g_ui.sys_val_lbls[5]; }
lv_obj_t *defender_ui_test_get_sys_version_label(void) { return g_ui.sys_val_lbls[6]; }
lv_obj_t *defender_ui_test_get_btn_autodim(void) { return g_ui.btn_autodim; }
lv_obj_t *defender_ui_test_get_btn_clock24(void) { return g_ui.btn_clock24; }
lv_obj_t *defender_ui_test_get_btn_compcal(void) { return g_ui.btn_compcal; }
lv_obj_t *defender_ui_test_get_btn_ota(void) { return g_ui.btn_ota; }
lv_obj_t *defender_ui_test_get_btn_repair_ble(void) { return g_ui.btn_repair_ble; }
lv_obj_t *defender_ui_test_get_btn_repair_ble_label(void) { return g_ui.btn_repair_ble_lbl; }
lv_obj_t *defender_ui_test_get_ota_backdrop(void) { return g_ui.ota_backdrop; }
lv_obj_t *defender_ui_test_get_ota_addr_label(void) { return g_ui.ota_addr_lbl; }
lv_obj_t *defender_ui_test_get_ota_dismiss_btn(void) { return g_ui.ota_dismiss_btn; }
lv_obj_t *defender_ui_test_get_ota_off_btn(void) { return g_ui.ota_off_btn; }
lv_obj_t *defender_ui_test_get_cal_backdrop(void) { return g_ui.cal_backdrop; }
lv_obj_t *defender_ui_test_get_cal_save_btn(void) { return g_ui.cal_save_btn; }
lv_obj_t *defender_ui_test_get_cal_cancel_btn(void) { return g_ui.cal_cancel_btn; }
lv_obj_t *defender_ui_test_get_cal_quality_label(void) { return g_ui.cal_quality_lbl; }
lv_obj_t *defender_ui_test_get_level_backdrop(void) { return g_ui.level_backdrop; }
lv_obj_t *defender_ui_test_get_level_minus_btn(int axis) { return (axis >= 0 && axis < 2) ? g_ui.level_minus_btns[axis] : NULL; }
lv_obj_t *defender_ui_test_get_level_plus_btn(int axis) { return (axis >= 0 && axis < 2) ? g_ui.level_plus_btns[axis] : NULL; }
lv_obj_t *defender_ui_test_get_level_val_label(int axis) { return (axis >= 0 && axis < 2) ? g_ui.level_val_lbls[axis] : NULL; }
lv_obj_t *defender_ui_test_get_level_apply_btn(void) { return g_ui.level_apply_btn; }
lv_obj_t *defender_ui_test_get_level_clear_btn(void) { return g_ui.level_clear_btn; }
lv_obj_t *defender_ui_test_get_level_cancel_btn(void) { return g_ui.level_cancel_btn; }
