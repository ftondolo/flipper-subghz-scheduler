#pragma once

#include <furi.h>
#include <flipper_application/flipper_application.h>

#ifdef __cplusplus
extern "C" {
#endif

#define APP_BASE_ARGS "run_in_background"

typedef enum {
    BGLoaderMessageType_AppReattached,
    BGLoaderMessageType_LoaderBackground,
    BGLoaderMessageType_LoaderExit,
} BGLoaderMessageType;

typedef struct {
    BGLoaderMessageType type;
} BGLoaderMessage;

typedef struct BGLoaderApp {
    FlipperApplication* fap;
    FuriThread* thread;
    FuriMessageQueue* to_app;
    FuriMessageQueue* to_loader;
} BGLoaderApp;

#ifdef __cplusplus
}
#endif