#include "src/scheduler_app_i.h"

#include <furi.h>
#include <furi_hal.h>
#include <lib/subghz/devices/devices.h>
#include <types.h>

#define TAG "Sub-GHzSchedulerApp"

// BGLoader helper functions following the official pattern
static const char* get_bgloader_app_path(const char* args) {
    size_t base_args_len = strlen(APP_BASE_ARGS);
    return (args + base_args_len + 1);
}

static bool run_with_bgloader(const char* args) {
    size_t base_args_len = strlen(APP_BASE_ARGS);

    if(args == NULL) {
        return false;
    }

    if(strncmp(args, APP_BASE_ARGS, base_args_len) != 0) {
        return false;
    }

    if(strlen(args) < base_args_len + 2) {
        return false;
    }

    if(args[base_args_len] != ':') {
        return false;
    }

    const char* app_path = get_bgloader_app_path(args);
    return furi_record_exists(app_path);
}

static void detach_from_gui(SchedulerApp* app) {
    view_dispatcher_stop(app->view_dispatcher);
    app->gui_attached = false;
}

static void attach_to_gui(SchedulerApp* app) {
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);
    app->gui_attached = true;
}

void scheduler_app_signal_background_ready(SchedulerApp* app) {
    if(!app || !app->bg_loader) {
        FURI_LOG_E(TAG, "Cannot signal background ready: invalid app or bg_loader");
        return;
    }

    if(!app->bg_loader->to_loader) {
        FURI_LOG_E(TAG, "Cannot signal background ready: to_loader queue is null");
        return;
    }

    // Use immediate timeout to avoid any blocking that could cause thread issues
    BGLoaderMessage message = {.type = BGLoaderMessageType_LoaderBackground};
    FuriStatus status = furi_message_queue_put(app->bg_loader->to_loader, &message, 0);

    if(status == FuriStatusOk) {
        FURI_LOG_I(TAG, "Signaled background ready to loader");
    } else {
        FURI_LOG_W(TAG, "BGLoader queue full or unavailable, status: %d", status);
        // Don't treat this as an error - BGLoader might not be ready
    }
}

bool scheduler_app_check_reattach_message(SchedulerApp* app) {
    if(!app || !app->bg_loader) return false;

    if(!app->bg_loader->to_app) {
        FURI_LOG_E(TAG, "to_app queue is null");
        return false;
    }

    BGLoaderMessage message;
    FuriStatus status = furi_message_queue_get(app->bg_loader->to_app, &message, 0);

    if(status == FuriStatusOk && message.type == BGLoaderMessageType_AppReattached) {
        FURI_LOG_I(TAG, "Received reattach message from loader");
        return true;
    }
    return false;
}


static bool scheduler_app_custom_event_callback(void* context, uint32_t event) {
    furi_assert(context);
    SchedulerApp* app = context;
    return scene_manager_handle_custom_event(app->scene_manager, event);
}

static bool scheduler_app_back_event_callback(void* context) {
    furi_assert(context);
    SchedulerApp* app = context;

    // Reset activity timer and restore display on user input
    app->last_activity_time = furi_hal_rtc_get_timestamp();
    if(app->display_dimmed) {
        notification_message(app->notifications, &sequence_display_backlight_on);
        app->display_dimmed = false;
    }

    return scene_manager_handle_back_event(app->scene_manager);
}

static void scheduler_app_tick_event_callback(void* context) {
    furi_assert(context);
    SchedulerApp* app = context;

    // Check for display dimming after 30 seconds of inactivity
    uint32_t current_time = furi_hal_rtc_get_timestamp();
    if(current_time - app->last_activity_time > 30 && !app->display_dimmed && !app->is_transmitting) {
        // Dim display by reducing backlight
        notification_message(app->notifications, &sequence_display_backlight_off);
        app->display_dimmed = true;
    }

    scene_manager_handle_tick_event(app->scene_manager);
}

SchedulerApp* scheduler_app_alloc(void) {
    SchedulerApp* app = malloc(sizeof(SchedulerApp));

    app->expansion = furi_record_open(RECORD_EXPANSION);
    expansion_disable(app->expansion);

    app->file_path = furi_string_alloc();

    app->gui = furi_record_open(RECORD_GUI);
    app->dialogs = furi_record_open(RECORD_DIALOGS);
    app->notifications = furi_record_open(RECORD_NOTIFICATION);

    app->view_dispatcher = view_dispatcher_alloc();
    app->scene_manager = scene_manager_alloc(&scheduler_scene_handlers, app);
    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_custom_event_callback(
        app->view_dispatcher, scheduler_app_custom_event_callback);
    view_dispatcher_set_navigation_event_callback(
        app->view_dispatcher, scheduler_app_back_event_callback);
    view_dispatcher_set_tick_event_callback(
        app->view_dispatcher, scheduler_app_tick_event_callback, 500);
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    app->var_item_list = variable_item_list_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher,
        SchedulerAppViewVarItemList,
        variable_item_list_get_view(app->var_item_list));

    app->run_view = scheduler_run_view_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher,
        SchedulerAppViewRunSchedule,
        scheduler_run_view_get_view(app->run_view));

    app->scheduler = scheduler_alloc();

    // Initialize BGLoader support
    app->bg_loader = NULL;
    app->is_background_mode = false;
    app->gui_attached = true;
    app->exit_requested = false;

    // Initialize power management
    app->last_activity_time = furi_hal_rtc_get_timestamp();
    app->display_dimmed = false;

    scene_manager_next_scene(app->scene_manager, SchedulerSceneStart);

    return app;
}

void scheduler_app_free(SchedulerApp* app) {
    furi_assert(app);
    scheduler_free(app->scheduler);

    variable_item_list_free(app->var_item_list);

    view_dispatcher_remove_view(app->view_dispatcher, SchedulerAppViewVarItemList);
    view_dispatcher_remove_view(app->view_dispatcher, SchedulerAppViewRunSchedule);

    scene_manager_free(app->scene_manager);
    view_dispatcher_free(app->view_dispatcher);

    // Clean up BGLoader resources
    // Records are closed in bgloader_loop

    furi_record_close(RECORD_NOTIFICATION);
    furi_record_close(RECORD_DIALOGS);
    furi_record_close(RECORD_GUI);
    furi_string_free(app->file_path);
    expansion_enable(app->expansion);
    furi_record_close(RECORD_EXPANSION);

    free(app);
}

// Forward declaration for BGLoader tests
void run_bgloader_tests(const char* args);

static void bgloader_loop(SchedulerApp* app, const char* bg_app_path) {
    while(true) {
        // Reset exit flag before running
        app->exit_requested = false;

        view_dispatcher_run(app->view_dispatcher);

        // Check if user requested to go to background
        if(!app->exit_requested) {
            // Normal app exit, break the loop
            break;
        }

        BGLoaderApp* bg_app = (BGLoaderApp*)furi_record_open(bg_app_path);

        // Signal loader that we're ready to go to background
        BGLoaderMessage msg;
        msg.type = BGLoaderMessageType_LoaderBackground;
        furi_check(furi_message_queue_put(bg_app->to_loader, &msg, FuriWaitForever) == FuriStatusOk);

        detach_from_gui(app);

        // Power optimization: force display off in background mode
        notification_message(app->notifications, &sequence_display_backlight_off);
        app->display_dimmed = true;

        // Wait for loader to wake us up again
        furi_check(furi_message_queue_get(bg_app->to_app, &msg, FuriWaitForever) == FuriStatusOk);

        switch(msg.type) {
        case BGLoaderMessageType_AppReattached:
            break;
        default:
            furi_check(0);
        }

        furi_record_close(bg_app_path);

        // Restore display when reattaching
        if(app->display_dimmed) {
            notification_message(app->notifications, &sequence_display_backlight_on);
            app->display_dimmed = false;
        }
        app->last_activity_time = furi_hal_rtc_get_timestamp();

        attach_to_gui(app);
    }
}

int32_t scheduler_app(void* p) {
    const char* args = (const char*)p;

    FURI_LOG_I(TAG, "App starting with args: %s", args ? args : "NULL");

    SchedulerApp* scheduler_app = scheduler_app_alloc();
    if(!scheduler_app) {
        return -1;
    }

    bool run_with_bgl = run_with_bgloader(args);

    FURI_LOG_I(TAG, "BGLoader detected: %s", run_with_bgl ? "YES" : "NO");

    if(run_with_bgl) {
        const char* bg_app_path = get_bgloader_app_path(args);
        FURI_LOG_I(TAG, "BGLoader path: %s", bg_app_path);
        scheduler_app->is_background_mode = true;

        // Initialize BGLoader reference
        scheduler_app->bg_loader = (BGLoaderApp*)furi_record_open(bg_app_path);
        if(!scheduler_app->bg_loader) {
            FURI_LOG_E(TAG, "Failed to open BGLoader record");
            scheduler_app->is_background_mode = false;
            view_dispatcher_run(scheduler_app->view_dispatcher);
        } else {
            FURI_LOG_I(TAG, "BGLoader initialized successfully");
            furi_record_close(bg_app_path); // Close immediately, will reopen in loop
            scheduler_app->bg_loader = NULL; // Clear reference
            bgloader_loop(scheduler_app, bg_app_path);
        }
    } else {
        FURI_LOG_I(TAG, "Running in normal mode");
        view_dispatcher_run(scheduler_app->view_dispatcher);
    }

    scheduler_app_free(scheduler_app);
    return 0;
}
