#include "../src/scheduler_app_i.h"
#include "../src/scheduler_run.h"
#include <furi_hal_power.h>
#include <dolphin/dolphin.h>
#include <lib/subghz/devices/devices.h>

#define TAG "Sub-GHzSchedulerSceneBackground"

void scheduler_scene_backgroundrun_on_enter(void* context) {
    SchedulerApp* app = context;
    scene_manager_next_scene(app->scene_manager, SchedulerSceneRunSchedule);
}

void scheduler_scene_backgroundrun_on_exit(void* context) {
    UNUSED(context);
}

bool scheduler_scene_backgroundrun_on_event(void* context, SceneManagerEvent event) {
    UNUSED(context);
    UNUSED(event);
    return false;
}