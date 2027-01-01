#include "ui_internal.h"

#include <string.h>

/* =========================================================================
 * Page 0: On Road Callbacks & Layout Save Flash Timer
 * ========================================================================= */
static void layout_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.layout_flash_timer = NULL;
    g_ui.layout_saved_flash = false;
    ui_refresh_topbar();
}

static void start_layout_flash(void) {
    ui_cancel_timer(&g_ui.layout_flash_timer);
    g_ui.layout_saved_flash = true;
    if (g_ui.cb.on_save_layout) g_ui.cb.on_save_layout(&g_ui.saved_layout);
    g_ui.layout_flash_timer = lv_timer_create(layout_flash_timer_cb, 1400, NULL);
    if (g_ui.layout_flash_timer) lv_timer_set_repeat_count(g_ui.layout_flash_timer, 1);
}

void ui_save_layout_cb(lv_event_t *e) {
    (void)e;
    if (g_ui.layout_saved_flash) return; /* Disabled during 1400ms flash */
    g_ui.saved_layout = g_ui.layout;
    start_layout_flash();
    ui_refresh_all();
}

void ui_revert_layout_cb(lv_event_t *e) {
    (void)e;
    ui_cancel_timer(&g_ui.layout_flash_timer);
    g_ui.layout = g_ui.saved_layout;
    g_ui.layout_saved_flash = false;
    ui_refresh_all();
}

void ui_picker_factory_cb(lv_event_t *e) {
    (void)e;
    g_ui.layout = defender_default_layout();
    g_ui.saved_layout = g_ui.layout;
    ui_close_picker();
    start_layout_flash();
    ui_refresh_all();
}

static void gauge_tile_cb(lv_event_t *e) {
    if (g_ui.swipe_consumed || g_ui.active_page != 0) {
        g_ui.swipe_consumed = false;
        return;
    }
    int slot_idx = (int)(intptr_t)lv_event_get_user_data(e);
    ui_open_picker(slot_idx);
}

/* =========================================================================
 * Page 0: On Road Construction & Refresh
 * ========================================================================= */
void ui_build_page_onroad(void) {
    lv_obj_t *p = ui_make_page(g_ui.root, false);
    g_ui.pages[0] = p;

    /* 3x2 grid: 1256 x 672 inner -> tile 412 x 331, gap 10 */
    const int32_t tw = 412, th = 331, gap = 10;
    for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
        int col = i % 3;
        int row = i / 3;
        lv_obj_t *tile = ui_make_card(p, tw, th, 14, 1);
        lv_obj_set_pos(tile, col * (tw + gap), row * (th + gap));
        lv_obj_set_style_pad_top(tile, 8, 0);
        lv_obj_set_style_pad_bottom(tile, 6, 0);
        lv_obj_set_style_pad_hor(tile, 12, 0);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(tile, gauge_tile_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        g_ui.gauge_tiles[i] = tile;

        /* Top-right unsaved dirty dot */
        lv_obj_t *dot = ui_make_box(tile, 9, 9);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_align(dot, LV_ALIGN_TOP_RIGHT, 2, 2);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_IGNORE_LAYOUT);
        g_ui.gauge_dirty_dots[i] = dot;

        /* Centered Title */
        lv_obj_t *title = ui_make_label(tile, NULL, &lv_font_montserrat_24);
        lv_obj_set_style_text_letter_space(title, 1, 0);
        lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);
        g_ui.gauge_titles[i] = title;

        /* Analog Dial Vector Surface (246 x 246) */
        lv_obj_t *dial = ui_make_box(tile, 246, 246);
        lv_obj_align(dial, LV_ALIGN_CENTER, 0, -2);
        lv_obj_remove_flag(dial, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(dial, ui_dial_draw_post_cb, LV_EVENT_DRAW_POST, (void *)(intptr_t)i);
        g_ui.gauge_dials[i] = dial;

        /* Bottom Status Row */
        lv_obj_t *ftr = ui_make_box(tile, tw - 28, 30);
        lv_obj_align(ftr, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_border_side(ftr, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_width(ftr, 1, 0);
        lv_obj_set_style_pad_top(ftr, 4, 0);
        ui_set_flex(ftr, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        g_ui.gauge_footers[i] = ftr;

        lv_obj_t *badge = ui_make_box(ftr, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_radius(badge, 5, 0);
        lv_obj_set_style_border_width(badge, 0, 0);
        lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
        lv_obj_set_style_pad_ver(badge, 3, 0);
        lv_obj_set_style_pad_hor(badge, 9, 0);
        g_ui.gauge_badges[i] = badge;
        g_ui.gauge_badge_lbls[i] = ui_make_label(badge, NULL, &lv_font_montserrat_14);

        lv_obj_t *src = ui_make_box(ftr, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_radius(src, 4, 0);
        lv_obj_set_style_border_width(src, 1, 0);
        lv_obj_set_style_bg_opa(src, LV_OPA_TRANSP, 0);
        lv_obj_set_style_pad_ver(src, 3, 0);
        lv_obj_set_style_pad_hor(src, 7, 0);
        g_ui.gauge_srcs[i] = src;
        g_ui.gauge_src_lbls[i] = ui_make_label(src, NULL, &lv_font_montserrat_12);
    }
}

void ui_refresh_onroad(void) {
    defender_palette_t pal = ui_get_palette(g_ui.is_night);

    for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
        defender_metric_id_t mid = g_ui.layout.slots[i];
        const defender_metric_meta_t *m = defender_get_metric_meta(mid);
        bool valid = g_ui.telem.metric_valid[mid];
        float val  = g_ui.telem.metrics[mid];
        defender_alert_level_t st = defender_eval_metric(mid, val, valid, &g_ui.thresholds);
        bool slot_dirty = (g_ui.layout.slots[i] != g_ui.saved_layout.slots[i]);

        /* L663 Tile escalation: 1px normal; outlined red (dark interior) Caution; solid crimson wash Alert */
        lv_color_t border_c = (st != ALERT_NORMAL) ? pal.red : pal.border;
        lv_color_t bg_c     = (st == ALERT_CRITICAL) ? pal.red_bg : pal.surface;
        lv_obj_set_style_border_width(g_ui.gauge_tiles[i], (st != ALERT_NORMAL) ? 2 : 1, 0);
        ui_style_surface(g_ui.gauge_tiles[i], bg_c, border_c);
        lv_obj_set_style_border_color(g_ui.gauge_footers[i], pal.border, 0);

        /* Uppercase short title */
        char up[24];
        size_t n = strlen(m->name);
        if (n >= sizeof(up)) n = sizeof(up) - 1;
        for (size_t k = 0; k < n; k++) {
            char ch = m->name[k];
            up[k] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
        }
        up[n] = '\0';
        lv_label_set_text(g_ui.gauge_titles[i], up);
        lv_obj_set_style_text_color(g_ui.gauge_titles[i], pal.text, 0);

        /* Dirty indicator dot */
        lv_obj_set_style_bg_color(g_ui.gauge_dirty_dots[i], pal.accent, 0);
        if (slot_dirty) lv_obj_remove_flag(g_ui.gauge_dirty_dots[i], LV_OBJ_FLAG_HIDDEN);
        else            lv_obj_add_flag(g_ui.gauge_dirty_dots[i], LV_OBJ_FLAG_HIDDEN);

        /* L663 Warning Pill: hollow outlined red CAUTION vs. solid crimson-filled ALERT with white text */
        if (st == ALERT_CRITICAL) {
            lv_obj_set_style_bg_opa(g_ui.gauge_badges[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(g_ui.gauge_badges[i], 2, 0);
            ui_style_btn(g_ui.gauge_badges[i], g_ui.gauge_badge_lbls[i], pal.red, pal.red, lv_color_hex(0xffffff));
            lv_label_set_text(g_ui.gauge_badge_lbls[i], LV_SYMBOL_WARNING " ALERT");
        } else if (st == ALERT_CAUTION) {
            lv_obj_set_style_bg_opa(g_ui.gauge_badges[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(g_ui.gauge_badges[i], 2, 0);
            lv_obj_set_style_border_color(g_ui.gauge_badges[i], pal.red, 0);
            lv_obj_set_style_text_color(g_ui.gauge_badge_lbls[i], pal.red, 0);
            lv_label_set_text(g_ui.gauge_badge_lbls[i], LV_SYMBOL_UP " CAUTION");
        } else {
            lv_obj_set_style_bg_opa(g_ui.gauge_badges[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(g_ui.gauge_badges[i], 0, 0);
            lv_label_set_text(g_ui.gauge_badge_lbls[i], "");
        }

        /* Source badge */
        ui_style_btn(g_ui.gauge_srcs[i], g_ui.gauge_src_lbls[i], pal.bg, pal.border, pal.muted);
        lv_label_set_text(g_ui.gauge_src_lbls[i], m->src);

        lv_obj_invalidate(g_ui.gauge_dials[i]);
    }
}
