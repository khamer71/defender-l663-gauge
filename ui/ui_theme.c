#include "ui_internal.h"

/* =========================================================================
 * L663 OEM Palettes (Day & Night Trail)
 * ========================================================================= */
defender_palette_t ui_get_palette(bool is_night) {
    defender_palette_t p;
    if (is_night) {
        p.bg           = lv_color_hex(0x070302);
        p.surface      = lv_color_hex(0x110805);
        p.surface2     = lv_color_hex(0x1a0c07);
        p.border       = lv_color_hex(0x3a1c12);
        p.text         = lv_color_hex(0xff9c59);
        p.muted        = lv_color_hex(0xa65d35);
        p.cold         = lv_color_hex(0xc27848);
        p.dial_rim     = lv_color_hex(0x6c3a20);
        p.dial_face_hi = lv_color_hex(0x200f08);
        p.dial_face_lo = lv_color_hex(0x0a0402);
        p.accent       = lv_color_hex(0xd97838);
        p.accent_dim   = lv_color_hex(0x2a160c);
        p.amber        = lv_color_hex(0xffd000);
        p.amber_bg     = lv_color_hex(0x332406);
        p.red          = lv_color_hex(0xff2a55);
        p.red_bg       = lv_color_hex(0x3d0d16);
        p.sky          = lv_color_hex(0x1a0b07);
        p.ground       = lv_color_hex(0x29120a);
        p.horizon_line = lv_color_hex(0xff9c59);
        return p;
    }
    /* Authentic Land Rover Defender L663 OEM Interactive Driver Display palette */
    p.bg           = lv_color_hex(0x06080a);
    p.surface      = lv_color_hex(0x0d1014);
    p.surface2     = lv_color_hex(0x14191f);
    p.border       = lv_color_hex(0x232a33);
    p.text         = lv_color_hex(0xf0f3f6);
    p.muted        = lv_color_hex(0x8b95a1);
    p.cold         = lv_color_hex(0x38b6d9);
    p.dial_rim     = lv_color_hex(0x6a737e);
    p.dial_face_hi = lv_color_hex(0x2c323a);
    p.dial_face_lo = lv_color_hex(0x0d1014);
    p.accent       = lv_color_hex(0x62d84e);
    p.accent_dim   = lv_color_hex(0x142614);
    p.amber        = lv_color_hex(0xf5a623);
    p.amber_bg     = lv_color_hex(0x2a1f0b);
    p.red          = lv_color_hex(0xe5222d);
    p.red_bg       = lv_color_hex(0x321015);
    p.sky          = lv_color_hex(0x16212c);
    p.ground       = lv_color_hex(0x241e17);
    p.horizon_line = lv_color_hex(0xe8edf2);
    return p;
}

/* =========================================================================
 * Reusable LVGL Widget & Style Helpers
 * ========================================================================= */
lv_obj_t *ui_make_box(lv_obj_t *parent, int32_t w, int32_t h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
    return o;
}

lv_obj_t *ui_make_card(lv_obj_t *parent, int32_t w, int32_t h, int32_t radius, int32_t border_w) {
    lv_obj_t *o = ui_make_box(parent, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_border_width(o, border_w, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

lv_obj_t *ui_make_page(lv_obj_t *parent, bool hidden) {
    lv_obj_t *p = ui_make_box(parent, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES - 108);
    lv_obj_set_pos(p, 0, 108);
    lv_obj_set_style_pad_ver(p, 10, 0);
    lv_obj_set_style_pad_hor(p, 12, 0);
    if (hidden) lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
    return p;
}

lv_obj_t *ui_make_label(lv_obj_t *parent, const char *text, const lv_font_t *font) {
    lv_obj_t *l = lv_label_create(parent);
    if (text) lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    return l;
}

lv_obj_t *ui_make_btn(lv_obj_t *parent, const char *text, const lv_font_t *font,
                      lv_event_cb_t cb, void *ud, lv_obj_t **out_lbl) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    ui_set_flex(b, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);

    lv_obj_t *l = ui_make_label(b, text, font);
    if (out_lbl) *out_lbl = l;
    return b;
}

lv_obj_t *ui_make_toggle_btn(lv_obj_t *parent, const char *text, lv_event_cb_t cb,
                             lv_obj_t **out_dot, lv_obj_t **out_lbl) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(b, 12, 0);
    lv_obj_set_style_pad_hor(b, 6, 0);
    lv_obj_set_style_pad_column(b, 7, 0);
    ui_set_flex(b, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_flex_grow(b, 1);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *dot = ui_make_box(b, 10, 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 2, 0);

    lv_obj_t *l = ui_make_label(b, text, &lv_font_montserrat_14);
    if (out_dot) *out_dot = dot;
    if (out_lbl) *out_lbl = l;
    return b;
}

void ui_set_flex(lv_obj_t *obj, lv_flex_flow_t flow,
                 lv_flex_align_t main_a, lv_flex_align_t cross_a, lv_flex_align_t track_a) {
    lv_obj_set_layout(obj, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(obj, flow);
    lv_obj_set_flex_align(obj, main_a, cross_a, track_a);
}

void ui_style_surface(lv_obj_t *obj, lv_color_t bg, lv_color_t border) {
    lv_obj_set_style_bg_color(obj, bg, 0);
    lv_obj_set_style_border_color(obj, border, 0);
}

void ui_style_btn(lv_obj_t *btn, lv_obj_t *lbl, lv_color_t bg, lv_color_t border, lv_color_t text_col) {
    ui_style_surface(btn, bg, border);
    lv_obj_set_style_text_color(lbl ? lbl : btn, text_col, 0);
}

void ui_style_toggle_button(lv_obj_t *btn, lv_obj_t *dot, lv_obj_t *lbl,
                            bool selected, bool amber_mode, const defender_palette_t *pal) {
    if (selected) {
        lv_color_t c  = amber_mode ? pal->amber    : pal->accent;
        lv_color_t bg = amber_mode ? pal->amber_bg : pal->accent_dim;
        ui_style_btn(btn, lbl, bg, c, pal->text);
        lv_obj_set_style_border_color(dot, c, 0);
        lv_obj_set_style_bg_color(dot, c, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    } else {
        ui_style_btn(btn, lbl, pal->bg, pal->border, pal->muted);
        lv_obj_set_style_border_color(dot, pal->muted, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_TRANSP, 0);
    }
}

/* =========================================================================
 * Global Theme Application (Day / Night + Backlight Sync)
 * ========================================================================= */
void ui_apply_theme_styles(void) {
    g_ui.is_night = defender_compute_is_night(g_ui.auto_dim_session, g_ui.night_manual,
                                              g_ui.telem.ambient_lux, g_ui.prefs.lux_night_threshold);
    uint8_t bright = defender_compute_brightness_pct(g_ui.auto_dim_session, g_ui.is_night,
                                                     g_ui.telem.ambient_lux);
    if (bright != g_ui.last_backlight_pct) {
        g_ui.last_backlight_pct = bright;
        if (g_ui.cb.on_set_backlight_pct) g_ui.cb.on_set_backlight_pct(bright);
    }

    if (g_ui.theme_applied && g_ui.is_night == g_ui.last_applied_night) {
        return;
    }
    g_ui.theme_applied = true;
    g_ui.last_applied_night = g_ui.is_night;

    defender_palette_t pal = ui_get_palette(g_ui.is_night);

    lv_obj_set_style_bg_color(g_ui.root, pal.bg, 0);
    ui_style_surface(g_ui.topbar, pal.bg, pal.border);
    lv_obj_set_style_text_color(g_ui.brand_label, pal.text, 0);
    ui_style_btn(g_ui.brand_pill, g_ui.brand_pill_lbl, pal.surface2, pal.border, pal.muted);

    ui_style_surface(g_ui.nav_box, pal.surface, pal.border);
    lv_obj_set_style_text_color(g_ui.clock_lbl, pal.text, 0);
    ui_style_surface(g_ui.obd_box, pal.surface, pal.border);
    ui_style_btn(g_ui.night_btn, g_ui.night_lbl, pal.surface, pal.border, pal.text);

    ui_style_btn(g_ui.save_layout_btn, g_ui.save_layout_lbl, pal.accent_dim, pal.accent, pal.text);
    ui_style_btn(g_ui.revert_layout_btn, g_ui.revert_layout_lbl, pal.surface2, pal.border, pal.muted);

    /* Modals base styling */
    ui_style_surface(g_ui.picker_card, pal.surface, pal.accent);
    lv_obj_set_style_text_color(g_ui.picker_heading, pal.text, 0);
    ui_style_btn(g_ui.picker_factory_btn, NULL, pal.surface2, pal.border, pal.text);
    ui_style_btn(g_ui.picker_close_btn, NULL, pal.surface2, pal.border, pal.text);
    for (int i = 0; i < METRIC_COUNT; i++) {
        lv_obj_set_style_text_color(g_ui.picker_item_names[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.picker_item_subs[i], pal.muted, 0);
    }

    ui_style_surface(g_ui.ota_card, pal.surface, pal.amber);
    lv_obj_set_style_text_color(g_ui.ota_title_lbl, pal.amber, 0);
    ui_style_btn(g_ui.ota_warn_box, g_ui.ota_warn_lbl, pal.amber_bg, pal.amber, pal.text);
    ui_style_btn(g_ui.ota_addr_box, g_ui.ota_addr_lbl, pal.bg, pal.border, pal.accent);
    ui_style_btn(g_ui.ota_dismiss_btn, NULL, pal.accent_dim, pal.accent, pal.text);
    ui_style_btn(g_ui.ota_off_btn, NULL, pal.red_bg, pal.red, pal.text);

    ui_style_surface(g_ui.cal_card, pal.surface, pal.accent);
    lv_obj_set_style_text_color(g_ui.cal_title_lbl, pal.accent, 0);
    ui_style_surface(g_ui.cal_body_box, pal.bg, pal.border);
    lv_obj_set_style_text_color(g_ui.cal_guide_lbl, pal.text, 0);
    lv_obj_set_style_text_color(g_ui.cal_quality_lbl, pal.accent, 0);
    ui_style_btn(g_ui.cal_save_btn, NULL, pal.accent_dim, pal.accent, pal.text);
    ui_style_btn(g_ui.cal_cancel_btn, NULL, pal.bg, pal.border, pal.muted);

    ui_style_surface(g_ui.level_card, pal.surface, pal.accent);
    lv_obj_set_style_text_color(g_ui.level_title_lbl, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.level_desc_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.level_sensor_lbl, pal.muted, 0);
    for (int i = 0; i < 2; i++) {
        ui_style_surface(g_ui.level_rows[i], pal.bg, pal.border);
        lv_obj_set_style_text_color(g_ui.level_key_lbls[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.level_val_lbls[i], pal.amber, 0);
        ui_style_btn(g_ui.level_minus_btns[i], NULL, pal.surface2, pal.border, pal.text);
        ui_style_btn(g_ui.level_plus_btns[i], NULL, pal.surface2, pal.border, pal.text);
    }
    ui_style_btn(g_ui.level_apply_btn, NULL, pal.accent_dim, pal.accent, pal.text);
    ui_style_btn(g_ui.level_clear_btn, NULL, pal.bg, pal.border, pal.text);
    ui_style_btn(g_ui.level_cancel_btn, NULL, pal.bg, pal.border, pal.muted);
}
