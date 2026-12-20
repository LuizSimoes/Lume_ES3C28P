#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { LUME_IDLE_MS=180000, LUME_FOLLOWUP_MS=12000, LUME_WAKE_WINDOW_MS=5000 };
typedef enum {
    LUME_IDLE, LUME_WINDOW, LUME_WAIT_NAME, LUME_RECORD, LUME_REPLY, LUME_MUTED
} lume_session_state_t;
typedef struct {
    lume_session_state_t state;
    uint64_t expires_ms, window_ms;
} lume_session_t;
void lume_session_init(lume_session_t *s,bool muted);
void lume_session_start(lume_session_t *s,uint64_t now);
void lume_session_wake(lume_session_t *s,uint64_t now);
void lume_session_speech(lume_session_t *s,uint64_t now);
void lume_session_record_done(lume_session_t *s,bool valid,uint64_t now);
void lume_session_reply_done(lume_session_t *s,uint64_t now);
void lume_session_cancel(lume_session_t *s,uint64_t now);
void lume_session_mute(lume_session_t *s,bool muted);
void lume_session_tick(lume_session_t *s,uint64_t now);
