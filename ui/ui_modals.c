#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

/* =========================================================================
 * Metric Picker Modal
 * ========================================================================= */
void ui_close_picker(void) {
    g_ui.picker_open = false;
    lv_obj_add_flag(g_ui.picker_backdrop, LV_OBJ_FLAG_HIDDEN);
}

void ui_open_picker(int slot_idx) {
    g_ui.picker_slot = slot_idx;
    g_ui.picker_open = true;

    char hbuf[40];
    snprintf(hbuf, sizeof(hbuf), "SELECT GAUGE FOR SLOT %d", slot_idx + 1);
    lv_label_set_text(g_ui.picker_heading, hbuf);

    defender_layout_config_t fac = defender_default_layout();
    bool differs = !defender_layouts_equal(&g_ui.layout, &fac) ||
                   !defender_layouts_equal(&g_ui.saved_layout, &fac);
    if (differs) lv_obj_remove_flag(g_ui.picker_factory_btn, LV_OBJ_FLAG_HIDDEN);
    else         lv_obj_add_flag(g_ui.picker_factory_btn, LV_OBJ_FLAG_HIDDEN);

    defender_palette_t pal = ui_get_palette(g_ui.is_night);
    for (int i = 0; i < METRIC_COUNT; i++) {
        bool sel = (g_ui.layout.slots[slot_idx] == (defender_metric_id_t)i);
        ui_style_surface(g_ui.picker_items[i], sel ? pal.accent_dim : pal.surface2, sel ? pal.accent : pal.border);
    }
    lv_obj_remove_flag(g_ui.picker_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void picker_backdrop_cb(lv_event_t *e) {
    if (lv_event_get_target(e) == g_ui.picker_backdrop) {
        ui_close_picker();
    }
}

static void picker_close_cb(lv_event_t *e) {
    (void)e;
    ui_close_picker();
}

static void picker_item_cb(lv_event_t *e) {
    int mid = (int)(intptr_t)lv_event_get_user_data(e);
    if (g_ui.picker_slot >= 0 && g_ui.picker_slot < DEFENDER_ONROAD_SLOT_COUNT) {
        ui_cancel_timer(&g_ui.layout_flash_timer);
        g_ui.layout.slots[g_ui.picker_slot] = (defender_metric_id_t)mid;
        g_ui.layout_saved_flash = false;
    }
    ui_close_picker();
    ui_refresh_all();
}

/* =========================================================================
 * Artificial Horizon Calibration Modal
 * ========================================================================= */
void ui_refresh_level_modal(void) {
    char pbuf[24], rbuf[24], sbuf[64];
    float p = g_ui.level_target_pitch;
    float r = g_ui.level_target_roll;
    if (fabsf(p) < 0.05f)      snprintf(pbuf, sizeof(pbuf), "0.0\xC2\xB0 LEVEL");
    else if (p > 0.0f)         snprintf(pbuf, sizeof(pbuf), "+%.1f\xC2\xB0 UP", p);
    else                       snprintf(pbuf, sizeof(pbuf), "-%.1f\xC2\xB0 DN", fabsf(p));

    if (fabsf(r) < 0.05f)      snprintf(rbuf, sizeof(rbuf), "0.0\xC2\xB0 LEVEL");
    else if (r > 0.0f)         snprintf(rbuf, sizeof(rbuf), "+%.1f\xC2\xB0 R", r);
    else                       snprintf(rbuf, sizeof(rbuf), "-%.1f\xC2\xB0 L", fabsf(r));

    lv_label_set_text(g_ui.level_val_lbls[0], pbuf);
    lv_label_set_text(g_ui.level_val_lbls[1], rbuf);

    if (g_ui.telem.imu_valid) {
        snprintf(sbuf, sizeof(sbuf), "Live sensor: %+.1f\xC2\xB0 P  /  %+.1f\xC2\xB0 R",
                 g_ui.telem.pitch_deg, g_ui.telem.roll_deg);
    } else {
        snprintf(sbuf, sizeof(sbuf), "Live sensor: NO IMU");
    }
    lv_label_set_text(g_ui.level_sensor_lbl, sbuf);
}

void ui_open_level_modal(void) {
    g_ui.level_target_pitch = 0.0f;
    g_ui.level_target_roll  = 0.0f;
    g_ui.level_modal_open   = true;
    ui_refresh_level_modal();
    lv_obj_remove_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void level_step_cb(lv_event_t *e) {
    int packed = (int)(intptr_t)lv_event_get_user_data(e);
    int axis = packed & 0x01; /* 0 = pitch, 1 = roll */
    float delta = (packed & 0x100) ? 0.5f : -0.5f;
    float *target = (axis == 0) ? &g_ui.level_target_pitch : &g_ui.level_target_roll;
    float next = roundf((*target + delta) * 2.0f) / 2.0f;
    if (next < -30.0f) next = -30.0f;
    if (next >  30.0f) next =  30.0f;
    if (fabsf(next) < 0.05f) next = 0.0f;
    *target = next;
    ui_refresh_level_modal();
}

static void level_commit_offsets(float pitch_off, float roll_off) {
    g_ui.telem.pitch_zero_offset = pitch_off;
    g_ui.telem.roll_zero_offset  = roll_off;
    g_ui.level_modal_open = false;
    lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_zero_level) {
        g_ui.cb.on_zero_level(pitch_off, roll_off);
    }
    ui_start_zero_flash();
    ui_refresh_offroad();
}

static void level_apply_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.imu_valid) return;
    level_commit_offsets(g_ui.telem.pitch_deg - g_ui.level_target_pitch,
                         g_ui.telem.roll_deg  - g_ui.level_target_roll);
}

static void level_clear_cb(lv_event_t *e) {
    (void)e;
    level_commit_offsets(0.0f, 0.0f);
}

static void level_cancel_cb(lv_event_t *e) {
    (void)e;
    g_ui.level_modal_open = false;
    lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void level_backdrop_cb(lv_event_t *e) {
    if (lv_event_get_target(e) == g_ui.level_backdrop) {
        g_ui.level_modal_open = false;
        lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
    }
}

/* =========================================================================
 * BNO085 Compass Calibration Modal
 * ========================================================================= */
void ui_open_cal_modal(void) {
    g_ui.telem.mag_cal_accuracy = 1;
    g_ui.cal_modal_open = true;
    lv_obj_remove_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_start_compass_cal) g_ui.cb.on_start_compass_cal();
    ui_refresh_diagnostics();
}

static void compcal_save_cb(lv_event_t *e) {
    (void)e;
    g_ui.telem.mag_cal_accuracy = 3;
    g_ui.cal_modal_open = false;
    lv_obj_add_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_save_compass_cal) g_ui.cb.on_save_compass_cal();
    ui_refresh_diagnostics();
}

static void compcal_cancel_cb(lv_event_t *e) {
    (void)e;
    g_ui.cal_modal_open = false;
    lv_obj_add_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);
    ui_refresh_diagnostics();
}

/* =========================================================================
 * Wi-Fi 6 OTA Safety Modal
 * ========================================================================= */
void ui_set_ota_modal_open(bool open) {
    g_ui.ota_modal_open = open;
    if (open) lv_obj_remove_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);
    else      lv_obj_add_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void ota_dismiss_cb(lv_event_t *e) {
    (void)e;
    ui_set_ota_modal_open(false);
}

static void ota_off_cb(lv_event_t *e) {
    (void)e;
    g_ui.ota_enabled = false;
    ui_set_ota_modal_open(false);
    if (g_ui.cb.on_set_wifi_ota) g_ui.cb.on_set_wifi_ota(false);
    ui_refresh_diagnostics();
}

/* =========================================================================
 * Shared Modal Builder Helpers & Construction
 * ========================================================================= */
static lv_obj_t *make_modal_backdrop(lv_event_cb_t dismiss_cb) {
    lv_obj_t *bd = ui_make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_pos(bd, 0, 0);
    lv_obj_set_style_bg_color(bd, lv_color_hex(0x06090c), 0);
    lv_obj_set_style_bg_opa(bd, LV_OPA_80, 0);
    lv_obj_add_flag(bd, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(bd, LV_OBJ_FLAG_HIDDEN);
    if (dismiss_cb) lv_obj_add_event_cb(bd, dismiss_cb, LV_EVENT_CLICKED, NULL);
    return bd;
}

static lv_obj_t *make_modal_card(lv_obj_t *backdrop, int32_t w, int32_t pad_v, int32_t pad_h, int32_t pad_row) {
    lv_obj_t *card = ui_make_card(backdrop, w, LV_SIZE_CONTENT, 18, 3);
    lv_obj_center(card);
    lv_obj_set_style_pad_ver(card, pad_v, 0);
    lv_obj_set_style_pad_hor(card, pad_h, 0);
    lv_obj_set_style_pad_row(card, pad_row, 0);
    lv_obj_set_layout(card, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    return card;
}

static lv_obj_t *make_centered_label(lv_obj_t *parent, const char *text, const lv_font_t *font) {
    lv_obj_t *l = ui_make_label(parent, text, font);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

void ui_build_modals(void) {
    /* 1. Gauge Picker Modal (backdrop click dismisses) */
    g_ui.picker_backdrop = make_modal_backdrop(picker_backdrop_cb);

    g_ui.picker_card = ui_make_card(g_ui.picker_backdrop, 930, 386, 16, 2);
    lv_obj_center(g_ui.picker_card);
    lv_obj_set_style_pad_ver(g_ui.picker_card, 22, 0);
    lv_obj_set_style_pad_hor(g_ui.picker_card, 26, 0);
    lv_obj_add_flag(g_ui.picker_card, LV_OBJ_FLAG_CLICKABLE);

    g_ui.picker_heading = ui_make_label(g_ui.picker_card, "SELECT GAUGE FOR SLOT 1", &lv_font_montserrat_22);
    lv_obj_align(g_ui.picker_heading, LV_ALIGN_TOP_LEFT, 0, 4);

    lv_obj_t *ph_btns = ui_make_box(g_ui.picker_card, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(ph_btns, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_layout(ph_btns, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ph_btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(ph_btns, 10, 0);

    g_ui.picker_factory_btn = ui_make_btn(ph_btns, "FACTORY 6", &lv_font_montserrat_14, ui_picker_factory_cb, NULL, NULL);
    lv_obj_set_style_pad_ver(g_ui.picker_factory_btn, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.picker_factory_btn, 14, 0);
    g_ui.picker_close_btn = ui_make_btn(ph_btns, "CLOSE", &lv_font_montserrat_14, picker_close_cb, NULL, NULL);
    lv_obj_set_style_pad_ver(g_ui.picker_close_btn, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.picker_close_btn, 14, 0);

    /* 4x3 Picker Grid (12 metrics) */
    const int32_t pw = 212, ph = 84, pgap = 10;
    for (int i = 0; i < METRIC_COUNT; i++) {
        int col = i % 4, row = i / 4;
        const defender_metric_meta_t *m = defender_get_metric_meta((defender_metric_id_t)i);
        lv_obj_t *item = ui_make_card(g_ui.picker_card, pw, ph, 12, 2);
        lv_obj_set_pos(item, col * (pw + pgap), 56 + row * (ph + pgap));
        lv_obj_set_style_pad_ver(item, 14, 0);
        lv_obj_set_style_pad_hor(item, 12, 0);
        lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(item, picker_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *nm = ui_make_label(item, m->name, &lv_font_montserrat_18);
        lv_obj_align(nm, LV_ALIGN_TOP_LEFT, 0, 0);

        char sbuf[32];
        snprintf(sbuf, sizeof(sbuf), "%s \xE2\x80\xA2 %s", m->src, m->unit);
        lv_obj_t *sb = ui_make_label(item, sbuf, &lv_font_montserrat_14);
        lv_obj_align(sb, LV_ALIGN_BOTTOM_LEFT, 0, 0);

        g_ui.picker_items[i]      = item;
        g_ui.picker_item_names[i] = nm;
        g_ui.picker_item_subs[i]  = sb;
    }

    /* 2. Centered Wi-Fi 6 OTA Safety Modal (~30% screen, NO backdrop dismiss) */
    g_ui.ota_backdrop = make_modal_backdrop(NULL);
    g_ui.ota_card     = make_modal_card(g_ui.ota_backdrop, 540, 26, 28, 16);

    g_ui.ota_title_lbl = make_centered_label(g_ui.ota_card, LV_SYMBOL_WARNING " WI-FI OTA ACTIVE",
                                             &lv_font_montserrat_24);

    g_ui.ota_warn_box = ui_make_card(g_ui.ota_card, LV_PCT(100), LV_SIZE_CONTENT, 10, 1);
    lv_obj_set_style_pad_ver(g_ui.ota_warn_box, 14, 0);
    lv_obj_set_style_pad_hor(g_ui.ota_warn_box, 16, 0);
    g_ui.ota_warn_lbl = make_centered_label(g_ui.ota_warn_box,
                                            "DO NOT FLASH WHILE DRIVING.\n"
                                            "Ensure the Defender is safely parked before uploading firmware.",
                                            &lv_font_montserrat_18);

    g_ui.ota_addr_box = ui_make_card(g_ui.ota_card, LV_PCT(100), LV_SIZE_CONTENT, 8, 1);
    lv_obj_set_style_pad_ver(g_ui.ota_addr_box, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.ota_addr_box, 14, 0);
    g_ui.ota_addr_lbl = make_centered_label(g_ui.ota_addr_box, NULL, &lv_font_montserrat_16);

    lv_obj_t *ob_row = ui_make_box(g_ui.ota_card, LV_PCT(100), 48);
    lv_obj_set_layout(ob_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ob_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(ob_row, 10, 0);
    g_ui.ota_dismiss_btn = ui_make_btn(ob_row, "DISMISS", &lv_font_montserrat_16, ota_dismiss_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.ota_dismiss_btn, 1);
    lv_obj_set_height(g_ui.ota_dismiss_btn, 48);
    g_ui.ota_off_btn = ui_make_btn(ob_row, "TURN OTA OFF", &lv_font_montserrat_16, ota_off_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.ota_off_btn, 1);
    lv_obj_set_height(g_ui.ota_off_btn, 48);

    /* 3. Centered BNO085 Compass Calibration Modal (NO backdrop dismiss) */
    g_ui.cal_backdrop = make_modal_backdrop(NULL);
    g_ui.cal_card     = make_modal_card(g_ui.cal_backdrop, 540, 26, 28, 16);

    g_ui.cal_title_lbl = make_centered_label(g_ui.cal_card, "COMPASS CALIBRATION", &lv_font_montserrat_24);

    g_ui.cal_body_box = ui_make_card(g_ui.cal_card, LV_PCT(100), LV_SIZE_CONTENT, 10, 1);
    lv_obj_set_style_pad_ver(g_ui.cal_body_box, 14, 0);
    lv_obj_set_style_pad_hor(g_ui.cal_body_box, 16, 0);
    lv_obj_set_style_pad_row(g_ui.cal_body_box, 14, 0);
    lv_obj_set_layout(g_ui.cal_body_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.cal_body_box, LV_FLEX_FLOW_COLUMN);

    g_ui.cal_guide_lbl = make_centered_label(g_ui.cal_body_box,
                                             "Drive one slow 360\xC2\xB0 circle in an open lot away from steel structures "
                                             "to compensate for Defender dash iron.",
                                             &lv_font_montserrat_16);
    g_ui.cal_quality_lbl = make_centered_label(g_ui.cal_body_box, NULL, &lv_font_montserrat_20);

    lv_obj_t *cb_row = ui_make_box(g_ui.cal_card, LV_PCT(100), 48);
    lv_obj_set_layout(cb_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cb_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(cb_row, 10, 0);
    g_ui.cal_save_btn = ui_make_btn(cb_row, "SAVE CALIBRATION (3/3)", &lv_font_montserrat_16, compcal_save_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.cal_save_btn, 1);
    lv_obj_set_height(g_ui.cal_save_btn, 48);
    g_ui.cal_cancel_btn = ui_make_btn(cb_row, "CANCEL", &lv_font_montserrat_16, compcal_cancel_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.cal_cancel_btn, 1);
    lv_obj_set_height(g_ui.cal_cancel_btn, 48);

    /* 4. Centered Artificial Horizon Calibration Modal (Pitch & Roll target, defaults 0/0) */
    g_ui.level_backdrop = make_modal_backdrop(level_backdrop_cb);
    g_ui.level_card     = make_modal_card(g_ui.level_backdrop, 560, 24, 26, 14);
    lv_obj_add_flag(g_ui.level_card, LV_OBJ_FLAG_CLICKABLE);

    g_ui.level_title_lbl = make_centered_label(g_ui.level_card, "CALIBRATE HORIZON", &lv_font_montserrat_24);
    g_ui.level_desc_lbl  = make_centered_label(g_ui.level_card,
                                               "Set the actual pitch & roll where parked (0\xC2\xB0 / 0\xC2\xB0 if flat), then tap APPLY.",
                                               &lv_font_montserrat_16);

    static const char *kLevelAxes[2] = { "Ground Pitch", "Ground Roll" };
    for (int i = 0; i < 2; i++) {
        lv_obj_t *row = ui_make_card(g_ui.level_card, LV_PCT(100), 62, 10, 1);
        lv_obj_set_style_pad_hor(row, 14, 0);
        ui_set_flex(row, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *kl = ui_make_label(row, kLevelAxes[i], &lv_font_montserrat_18);

        lv_obj_t *ctrl = ui_make_box(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        ui_set_flex(ctrl, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(ctrl, 10, 0);

        lv_obj_t *mbtn = ui_make_btn(ctrl, "-", &lv_font_montserrat_24,
                                     level_step_cb, (void *)(intptr_t)(i), NULL);
        lv_obj_set_size(mbtn, 48, 44);
        lv_obj_set_style_radius(mbtn, 8, 0);
        lv_obj_set_style_border_width(mbtn, 1, 0);

        lv_obj_t *vl = ui_make_label(ctrl, NULL, &lv_font_montserrat_20);
        lv_obj_set_width(vl, 144);
        lv_obj_set_style_text_align(vl, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t *pbtn = ui_make_btn(ctrl, "+", &lv_font_montserrat_24,
                                     level_step_cb, (void *)(intptr_t)(0x100 | i), NULL);
        lv_obj_set_size(pbtn, 48, 44);
        lv_obj_set_style_radius(pbtn, 8, 0);
        lv_obj_set_style_border_width(pbtn, 1, 0);

        g_ui.level_rows[i]       = row;
        g_ui.level_key_lbls[i]   = kl;
        g_ui.level_minus_btns[i] = mbtn;
        g_ui.level_val_lbls[i]   = vl;
        g_ui.level_plus_btns[i]  = pbtn;
    }

    g_ui.level_sensor_lbl = make_centered_label(g_ui.level_card, NULL, &lv_font_montserrat_14);

    lv_obj_t *lb_row = ui_make_box(g_ui.level_card, LV_PCT(100), 48);
    lv_obj_set_layout(lb_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(lb_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(lb_row, 10, 0);

    g_ui.level_apply_btn = ui_make_btn(lb_row, "APPLY", &lv_font_montserrat_16, level_apply_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.level_apply_btn, 1);
    lv_obj_set_height(g_ui.level_apply_btn, 48);

    g_ui.level_clear_btn = ui_make_btn(lb_row, "CLEAR", &lv_font_montserrat_16, level_clear_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.level_clear_btn, 1);
    lv_obj_set_height(g_ui.level_clear_btn, 48);

    g_ui.level_cancel_btn = ui_make_btn(lb_row, "CANCEL", &lv_font_montserrat_16, level_cancel_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.level_cancel_btn, 1);
    lv_obj_set_height(g_ui.level_cancel_btn, 48);
}
