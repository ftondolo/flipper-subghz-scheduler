#include <stdio.h>
#include <furi_hal.h>
#include <lib/subghz/devices/devices.h>
#include <lib/subghz/devices/cc1101_int/cc1101_int_interconnect.h>
#include <string.h>
#include <subghz_scheduler_icons.h>
#include <gui/elements.h>

#include "src/scheduler_run.h"
#include "src/scheduler_app_i.h"
#include "scheduler_run_view.h"

#define TAG "SubGHzSchedulerRunView"

#define GUI_DISPLAY_HEIGHT 64
#define GUI_DISPLAY_WIDTH  128
#define GUI_MARGIN         5
#define GUI_TEXT_GAP       10

#define GUI_TEXTBOX_HEIGHT 12
#define GUI_TABLE_ROW_A    13
#define GUI_TABLE_ROW_B    (GUI_TABLE_ROW_A + GUI_TEXTBOX_HEIGHT) - 1

#define MAX_FILENAME_WIDTH_PX 95

struct SchedulerRunView {
    View* view;
};

struct SchedulerUIRunState {
    SchedulerApp* app;
    FuriString* header;
    FuriString* mode;
    FuriString* interval;
    FuriString* tx_repeats;
    FuriString* file_type;
    FuriString* file_name;
    FuriString* tx_countdown;
    uint8_t tick_counter;
    uint8_t list_count;
};
SchedulerUIRunState* state;

static uint8_t get_text_width_px(Canvas* canvas, FuriString* text) {
    uint8_t pixels = 0;
    for(uint8_t i = 0; i < furi_string_size(text); i++) {
        pixels += canvas_glyph_width(canvas, furi_string_get_char(text, i));
    }
    return pixels;
}

static bool scheduler_run_view_input_callback(InputEvent* event, void* context) {
    UNUSED(context);

    if(event->type == InputTypePress && event->key == InputKeyOk) {
        // Only allow background transition if launched via BGLoader
        if(state && state->app && state->app->is_background_mode) {
            FURI_LOG_I("RunView", "Requesting background transition - OK pressed");
            view_dispatcher_send_custom_event(
                state->app->view_dispatcher, SchedulerCustomEventGoBackground);
            return true;
        } else {
            FURI_LOG_I("RunView", "OK pressed but not in background mode");
        }
    }

    return false;
}

static void scheduler_run_view_draw_callback(Canvas* canvas, void* context) {
    UNUSED(context);

    // Add null pointer protection
    if(!state) {
        canvas_clear(canvas);
        canvas_set_color(canvas, ColorBlack);
        canvas_draw_str_aligned(canvas, 64, 32, AlignCenter, AlignCenter, "Loading...");
        return;
    }

    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);

    /* ============= MAIN FRAME ============= */
    canvas_draw_rframe(canvas, 0, 0, GUI_DISPLAY_WIDTH, GUI_DISPLAY_HEIGHT, 5);

    /* ============= HEADER ============= */
    canvas_draw_frame(canvas, 0, GUI_TABLE_ROW_A, GUI_DISPLAY_WIDTH, 2);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(
        canvas,
        GUI_DISPLAY_WIDTH / 2,
        2,
        AlignCenter,
        AlignTop,
        furi_string_get_cstr(state->header));

    canvas_set_font(canvas, FontSecondary);

    /* ============= MODE ============= */
    canvas_draw_frame(canvas, 0, GUI_TABLE_ROW_A, 49, GUI_TEXTBOX_HEIGHT);
    canvas_draw_icon(canvas, GUI_MARGIN, (GUI_TEXT_GAP * 2) - 4, &I_mode_7px);
    canvas_draw_str_aligned(
        canvas,
        GUI_MARGIN + 10,
        (GUI_TEXT_GAP * 2),
        AlignLeft,
        AlignCenter,
        furi_string_get_cstr(state->mode));

    /* ============= INTERVAL ============= */
    canvas_draw_frame(canvas, 48, GUI_TABLE_ROW_A, 48, GUI_TEXTBOX_HEIGHT);
    canvas_draw_icon(canvas, GUI_MARGIN + 48, (GUI_TEXT_GAP * 2) - 4, &I_time_7px);
    canvas_draw_str_aligned(
        canvas,
        GUI_MARGIN + 58,
        (GUI_TEXT_GAP * 2),
        AlignLeft,
        AlignCenter,
        furi_string_get_cstr(state->interval));

    /* ============= TX REPEATS ============= */
    canvas_draw_frame(canvas, 95, GUI_TABLE_ROW_A, 33, GUI_TEXTBOX_HEIGHT);
    canvas_draw_icon(canvas, GUI_MARGIN + 96, (GUI_TEXT_GAP * 2) - 4, &I_rept_7px);
    canvas_draw_str_aligned(
        canvas,
        GUI_MARGIN + 106,
        (GUI_TEXT_GAP * 2),
        AlignLeft,
        AlignCenter,
        furi_string_get_cstr(state->tx_repeats));

    /* ============= FILE NAME ============= */
    uint8_t file_name_width_px = get_text_width_px(canvas, state->file_name);
    int8_t offset = 1;
    if(file_name_width_px > MAX_FILENAME_WIDTH_PX) {
        file_name_width_px = MAX_FILENAME_WIDTH_PX;
        offset = 0;
    }
    canvas_draw_str_aligned(
        canvas, GUI_MARGIN, (GUI_TEXT_GAP * 5) - 2, AlignLeft, AlignCenter, "File: ");
    elements_scrollable_text_line(
        canvas,
        GUI_DISPLAY_WIDTH - GUI_MARGIN - file_name_width_px + offset,
        (GUI_TEXT_GAP * 5) + 1,
        file_name_width_px,
        state->file_name,
        state->tick_counter,
        false);

    /* ============= NEXT TX COUNTDOWN ============= */
    // Show background option only if we're in background mode
    if(state->app && state->app->is_background_mode) {
        // Show countdown on top line
        canvas_draw_str_aligned(
            canvas,
            GUI_MARGIN,
            GUI_DISPLAY_HEIGHT - GUI_MARGIN - 12,
            AlignLeft,
            AlignCenter,
            "Next TX: ");
        canvas_draw_str_aligned(
            canvas,
            GUI_DISPLAY_WIDTH - GUI_MARGIN,
            GUI_DISPLAY_HEIGHT - GUI_MARGIN - 12,
            AlignRight,
            AlignCenter,
            furi_string_get_cstr(state->tx_countdown));

        // Background hint on bottom line
        canvas_draw_str_aligned(
            canvas,
            GUI_DISPLAY_WIDTH / 2,
            GUI_DISPLAY_HEIGHT - GUI_MARGIN - 1,
            AlignCenter,
            AlignCenter,
            "Press OK for Background");
    } else {
        // Normal single line display
        canvas_draw_str_aligned(
            canvas,
            GUI_MARGIN,
            GUI_DISPLAY_HEIGHT - GUI_MARGIN - 1,
            AlignLeft,
            AlignCenter,
            "Next TX: ");
        canvas_draw_str_aligned(
            canvas,
            GUI_DISPLAY_WIDTH - GUI_MARGIN,
            GUI_DISPLAY_HEIGHT - GUI_MARGIN - 1,
            AlignRight,
            AlignCenter,
            furi_string_get_cstr(state->tx_countdown));
    }
}

static void update_countdown(Scheduler* scheduler) {
    if(!state || !state->tx_countdown) return;

    char countdown[16];
    scheduler_get_countdown_fmt(scheduler, countdown, sizeof(countdown));
    furi_string_set(state->tx_countdown, countdown);
}

static void scheduler_ui_run_state_alloc(SchedulerApp* app) {
    state = malloc(sizeof(SchedulerUIRunState));
    state->header = furi_string_alloc_set("Schedule Running");
    state->mode = furi_string_alloc_set(mode_text[scheduler_get_mode(app->scheduler)]);

    // Always display custom interval format
    char custom_interval_text[20];
    uint8_t hours = scheduler_get_custom_interval_hours(app->scheduler);
    uint8_t minutes = scheduler_get_custom_interval_minutes(app->scheduler);
    if (hours > 0 && minutes > 0) {
        snprintf(custom_interval_text, sizeof(custom_interval_text), "%dh %dm", hours, minutes);
    } else if (hours > 0) {
        snprintf(custom_interval_text, sizeof(custom_interval_text), "%dh", hours);
    } else {
        snprintf(custom_interval_text, sizeof(custom_interval_text), "%dm", minutes);
    }
    state->interval = furi_string_alloc_set(custom_interval_text);

    state->tx_repeats =
        furi_string_alloc_set(tx_repeats_text[scheduler_get_tx_repeats(app->scheduler)]);
    state->file_type =
        furi_string_alloc_set(file_type_text[scheduler_get_file_type(app->scheduler)]);
    state->file_name = furi_string_alloc_set(scheduler_get_file_name(app->scheduler));
    state->tx_countdown = furi_string_alloc();
    state->list_count = scheduler_get_list_count(app->scheduler);
    state->app = app;

    FURI_LOG_I("RunView", "State allocated - background_mode: %s", app->is_background_mode ? "YES" : "NO");
}

static void scheduler_ui_run_state_free() {
    if(!state) return;

    furi_string_free(state->header);
    furi_string_free(state->mode);
    furi_string_free(state->interval);
    furi_string_free(state->tx_repeats);
    furi_string_free(state->file_type);
    furi_string_free(state->file_name);
    furi_string_free(state->tx_countdown);
    free(state);
    state = NULL;
}

void scheduler_scene_run_on_enter(void* context) {
    SchedulerApp* app = context;
    furi_hal_power_suppress_charge_enter();
    scheduler_reset(app->scheduler);
    scheduler_ui_run_state_alloc(app);
    subghz_devices_init();

    // Power down CC1101 initially - will be powered up during transmission
    const SubGhzDevice* device = subghz_devices_get_by_name(SUBGHZ_DEVICE_CC1101_INT_NAME);
    subghz_devices_sleep(device);

    view_dispatcher_switch_to_view(app->view_dispatcher, SchedulerSceneRunSchedule);
}

void scheduler_scene_run_on_exit(void* context) {
    SchedulerApp* app = context;
    if(app->thread != NULL) {
        furi_thread_join(app->thread);
    }
    scheduler_reset(app->scheduler);
    subghz_devices_deinit();
    scheduler_ui_run_state_free();
    furi_hal_power_suppress_charge_exit();
}

bool scheduler_scene_run_on_event(void* context, SceneManagerEvent event) {
    SchedulerApp* app = context;
    if(!app || !state) return false;

    bool consumed = false;
    bool update = (!app->is_transmitting | scheduler_get_timing_mode(app->scheduler)) &&
                  !(state->tick_counter % 2);

    if(event.type == SceneManagerEventTypeTick) {
        // Reset activity timer on any tick (user interaction implied)
        app->last_activity_time = furi_hal_rtc_get_timestamp();
        if(app->display_dimmed && !app->is_background_mode) {
            notification_message(app->notifications, &sequence_display_backlight_on);
            app->display_dimmed = false;
        }

        if(update) {
            update_countdown(app->scheduler);
            bool trig = scheduler_time_to_trigger(app->scheduler);

            if(trig) {
                scheduler_start_tx(app);
            } else {
                notification_message(app->notifications, &sequence_blink_red_10);
            }
        }

        // Enable CPU sleep between ticks for power saving
        if(!app->is_transmitting && !update) {
            furi_delay_tick(1); // Allow CPU to enter sleep state
        }

        view_dispatcher_switch_to_view(app->view_dispatcher, SchedulerSceneRunSchedule);
        state->tick_counter++;
        consumed = true;
    } else if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == SchedulerCustomEventGoBackground) {
            // Set flag to exit cleanly instead of calling stop directly
            app->exit_requested = true;
            consumed = true;
        }
    }

    return consumed;
}

SchedulerRunView* scheduler_run_view_alloc() {
    SchedulerRunView* run_view = malloc(sizeof(SchedulerRunView));
    run_view->view = view_alloc();
    view_set_context(run_view->view, run_view);
    view_set_draw_callback(run_view->view, scheduler_run_view_draw_callback);
    view_set_input_callback(run_view->view, scheduler_run_view_input_callback);
    return run_view;
}

void scheduler_run_view_free(SchedulerRunView* run_view) {
    furi_assert(run_view);
    view_free(run_view->view);
    free(run_view);
}

View* scheduler_run_view_get_view(SchedulerRunView* run_view) {
    furi_assert(run_view);
    return run_view->view;
}
