#pragma once
#include <mpv/client.h>
#include <mpv/render.h>
#include <mpv/stream_cb.h>

// Load libmpv locally. Its private Wayland, FFmpeg and font symbols must
// never participate in resolving SDL or desktop library dependencies.
#define MOI_MPV_FUNCTIONS(X) \
    X(mpv_create) \
    X(mpv_initialize) \
    X(mpv_terminate_destroy) \
    X(mpv_set_option_string) \
    X(mpv_set_property) \
    X(mpv_set_property_string) \
    X(mpv_get_property) \
    X(mpv_get_property_string) \
    X(mpv_free) \
    X(mpv_command) \
    X(mpv_command_async) \
    X(mpv_observe_property) \
    X(mpv_wait_event) \
    X(mpv_render_context_create) \
    X(mpv_render_context_update) \
    X(mpv_render_context_set_update_callback) \
    X(mpv_render_context_render) \
    X(mpv_render_context_free) \
    X(mpv_stream_cb_add_ro)

#define DECLARE(name) extern __typeof__(&name) moi_##name;
MOI_MPV_FUNCTIONS(DECLARE)
#undef DECLARE
bool moi_mpv_open(void);

#ifndef MOI_MPV_LOADER
#define mpv_create moi_mpv_create
#define mpv_initialize moi_mpv_initialize
#define mpv_terminate_destroy moi_mpv_terminate_destroy
#define mpv_set_option_string moi_mpv_set_option_string
#define mpv_set_property moi_mpv_set_property
#define mpv_set_property_string moi_mpv_set_property_string
#define mpv_get_property moi_mpv_get_property
#define mpv_get_property_string moi_mpv_get_property_string
#define mpv_free moi_mpv_free
#define mpv_command moi_mpv_command
#define mpv_command_async moi_mpv_command_async
#define mpv_observe_property moi_mpv_observe_property
#define mpv_wait_event moi_mpv_wait_event
#define mpv_render_context_create moi_mpv_render_context_create
#define mpv_render_context_update moi_mpv_render_context_update
#define mpv_render_context_set_update_callback moi_mpv_render_context_set_update_callback
#define mpv_render_context_render moi_mpv_render_context_render
#define mpv_render_context_free moi_mpv_render_context_free
#define mpv_stream_cb_add_ro moi_mpv_stream_cb_add_ro
#endif
