#include "src/scheduler_app_i.h"
#include <furi_hal_power.h>
#include <furi_hal_usb.h>
#include <furi_hal.h>
#include <dolphin/dolphin.h>
#include "scheduler_scene_loadfile.h"

#include <string.h>

#define TAG "Sub-GHzSchedulerSceneStart"

static void scheduler_scene_start_var_list_enter_callback(void* context, uint32_t index) {
    furi_assert(context);
    SchedulerApp* app = context;

    if(index == app->start_index) {
        view_dispatcher_send_custom_event(app->view_dispatcher, SchedulerStartRunEvent);
    } else if(index == app->select_file_index) {
        view_dispatcher_send_custom_event(app->view_dispatcher, SchedulerStartEventSelectFile);
    }
}


static void scheduler_scene_start_set_custom_hours(VariableItem* item) {
    SchedulerApp* app = variable_item_get_context(item);
    uint8_t hours = variable_item_get_current_value_index(item);
    uint8_t minutes = scheduler_get_custom_interval_minutes(app->scheduler);

    // Ensure at least one is non-zero
    if (hours == 0 && minutes == 0) {
        minutes = 1;
    }

    char buffer[4];
    snprintf(buffer, sizeof(buffer), "%d", hours);
    variable_item_set_current_value_text(item, buffer);
    scheduler_set_custom_interval(app->scheduler, hours, minutes);
}

static void scheduler_scene_start_set_custom_minutes(VariableItem* item) {
    SchedulerApp* app = variable_item_get_context(item);
    uint8_t minutes = variable_item_get_current_value_index(item);
    uint8_t hours = scheduler_get_custom_interval_hours(app->scheduler);

    // Ensure at least one is non-zero
    if (hours == 0 && minutes == 0) {
        minutes = 1;
        variable_item_set_current_value_index(item, minutes);
    }

    char buffer[4];
    snprintf(buffer, sizeof(buffer), "%d", minutes);
    variable_item_set_current_value_text(item, buffer);
    scheduler_set_custom_interval(app->scheduler, hours, minutes);
}

static void scheduler_scene_start_set_timing(VariableItem* item) {
    SchedulerApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, timing_mode_text[index]);
    scheduler_set_timing_mode(app->scheduler, index);
}

static void scheduler_scene_start_set_repeats(VariableItem* item) {
    SchedulerApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, tx_repeats_text[index]);
    scheduler_set_tx_repeats(app->scheduler, index);
}

static void scheduler_scene_start_set_mode(VariableItem* item) {
    SchedulerApp* app = variable_item_get_context(item);
    SchedulerTxMode index = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, mode_text[index]);
    scheduler_set_mode(app->scheduler, index);
}

static void scheduler_scene_start_set_tx_delay(VariableItem* item) {
    SchedulerApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, tx_delay_text[index]);
    scheduler_set_tx_delay(app->scheduler, index);
}

void scheduler_scene_start_on_enter(void* context) {
    SchedulerApp* app = context;
    VariableItemList* var_item_list = app->var_item_list;
    VariableItem* item;
    uint16_t value_index;
    char buffer[20];
    uint8_t item_index = 0;  // Track current item index

    scheduler_reset(app->scheduler);

    variable_item_list_set_enter_callback(
        var_item_list, scheduler_scene_start_var_list_enter_callback, app);

    // Always show custom interval fields (removed interval selector)
    item = variable_item_list_add(
        var_item_list, "Hours:", 100, scheduler_scene_start_set_custom_hours, app);
    uint8_t hours = scheduler_get_custom_interval_hours(app->scheduler);
    variable_item_set_current_value_index(item, hours);
    snprintf(buffer, sizeof(buffer), "%d", hours);
    variable_item_set_current_value_text(item, buffer);
    item_index++;

    item = variable_item_list_add(
        var_item_list, "Minutes:", 60, scheduler_scene_start_set_custom_minutes, app);
    uint8_t minutes = scheduler_get_custom_interval_minutes(app->scheduler);
    variable_item_set_current_value_index(item, minutes);
    snprintf(buffer, sizeof(buffer), "%d", minutes);
    variable_item_set_current_value_text(item, buffer);
    item_index++;

    item = variable_item_list_add(
        var_item_list, "Timing:", TIMING_MODE_COUNT, scheduler_scene_start_set_timing, app);
    value_index = scheduler_get_timing_mode(app->scheduler);
    variable_item_set_current_value_index(item, value_index);
    variable_item_set_current_value_text(item, timing_mode_text[value_index]);
    item_index++;

    item = variable_item_list_add(
        var_item_list, "Repeats:", REPEATS_COUNT, scheduler_scene_start_set_repeats, app);
    value_index = scheduler_get_tx_repeats(app->scheduler);
    variable_item_set_current_value_index(item, value_index);
    variable_item_set_current_value_text(item, tx_repeats_text[value_index]);
    scheduler_set_tx_repeats(app->scheduler, value_index);
    item_index++;

    item = variable_item_list_add(
        var_item_list, "Mode:", SchedulerTxModeSettingsNum, scheduler_scene_start_set_mode, app);
    value_index = scheduler_get_mode(app->scheduler);
    variable_item_set_current_value_index(item, value_index);
    variable_item_set_current_value_text(item, mode_text[value_index]);
    scheduler_set_mode(app->scheduler, value_index);
    item_index++;

    item = variable_item_list_add(
        var_item_list, "TX Delay:", TX_DELAY_COUNT, scheduler_scene_start_set_tx_delay, app);
    value_index = scheduler_get_tx_delay_index(app->scheduler);
    variable_item_set_current_value_index(item, value_index);
    variable_item_set_current_value_text(item, tx_delay_text[value_index]);
    scheduler_set_tx_delay(app->scheduler, value_index);
    uint8_t select_file_index = ++item_index;  // Store Select File index

    item = variable_item_list_add(var_item_list, "Select File", 0, NULL, app);
    uint8_t start_index = ++item_index;  // Store Start index

    if(check_file_extension(furi_string_get_cstr(app->file_path))) {
        scene_manager_set_scene_state(
            app->scene_manager, SchedulerSceneStart, start_index);
        if(scheduler_get_file_type(app->scheduler) == SchedulerFileTypeSingle) {
            variable_item_set_current_value_text(item, "[Single]");
        } else if(scheduler_get_file_type(app->scheduler) == SchedulerFileTypePlaylist) {
            snprintf(
                buffer,
                sizeof(buffer),
                "[Playlist of %d]",
                scheduler_get_list_count(app->scheduler));
            variable_item_set_current_value_text(item, buffer);
        }
    }
    variable_item_list_add(var_item_list, "Start", 0, NULL, app);

    // Store indices in app context for callback use
    app->select_file_index = select_file_index;
    app->start_index = start_index;

    variable_item_list_set_selected_item(
        var_item_list, scene_manager_get_scene_state(app->scene_manager, SchedulerSceneStart));

    view_dispatcher_switch_to_view(app->view_dispatcher, SchedulerAppViewVarItemList);
}

bool scheduler_scene_start_on_event(void* context, SceneManagerEvent event) {
    SchedulerApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == SchedulerStartRunEvent) {
            if(!check_file_extension(furi_string_get_cstr(app->file_path))) {
                dialog_message_show_storage_error(
                    app->dialogs, "Please select\nplaylist (*.txt) or\n *.sub file!");
            } else {
                // Route to background scene if BGLoader is available and functioning, otherwise to run scene
                if(app->bg_loader && app->is_background_mode) {
                    FURI_LOG_I("SceneStart", "Routing to background scene");
                    scene_manager_next_scene(app->scene_manager, SchedulerSceneBackgroundRun);
                } else {
                    FURI_LOG_I("SceneStart", "Routing to normal run scene");
                    scene_manager_next_scene(app->scene_manager, SchedulerSceneRunSchedule);
                }
            }
        } else if(event.event == SchedulerStartEventSelectFile) {
            scene_manager_next_scene(app->scene_manager, SchedulerSceneLoadFile);
        }
        consumed = true;
    }
    return consumed;
}

void scheduler_scene_start_on_exit(void* context) {
    SchedulerApp* app = context;
    variable_item_list_reset(app->var_item_list);
}
