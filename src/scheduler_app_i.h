#pragma once

#include "scheduler_app.h"
#include "scenes/scheduler_scene.h"
#include "scheduler_custom_event.h"
#include "subghz_scheduler.h"
#include "views/scheduler_run_view.h"

#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/scene_manager.h>
#include <gui/modules/submenu.h>
#include <notification/notification_messages.h>
#include <gui/modules/variable_item_list.h>
#include <expansion/expansion.h>
#include <dialogs/dialogs.h>

#include "scenes/scheduler_scene_settings.h"
#include "../bgloader_api.h"

struct SchedulerApp {
    Expansion* expansion;
    Gui* gui;
    NotificationApp* notifications;
    ViewDispatcher* view_dispatcher;
    SceneManager* scene_manager;
    DialogsApp* dialogs;
    VariableItemList* var_item_list;
    FuriThread* thread;
    Scheduler* scheduler;
    FuriString* file_path;

    SchedulerRunView* run_view;

    volatile bool is_transmitting;
    uint8_t select_file_index;
    uint8_t start_index;

    // BGLoader support
    BGLoaderApp* bg_loader;
    bool is_background_mode;
    bool gui_attached;
    bool exit_requested;

    // Power management
    uint32_t last_activity_time;
    bool display_dimmed;
};

typedef enum {
    SchedulerAppViewVarItemList,
    SchedulerAppViewRunSchedule,
    SchedulerAppViewExitConfirm,
} SchedulerAppView;

