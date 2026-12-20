#include "session.h"

static void wait_or_idle(lume_session_t *s,uint64_t now)
{
    s->state=now<s->expires_ms?LUME_WAIT_NAME:LUME_IDLE;
    s->window_ms=0;
    if (s->state==LUME_IDLE) s->expires_ms=0;
}
void lume_session_init(lume_session_t *s,bool muted)
{
    *s=(lume_session_t){.state=muted?LUME_MUTED:LUME_IDLE};
}
void lume_session_start(lume_session_t *s,uint64_t now)
{
    if (s->state!=LUME_IDLE) return;
    s->state=LUME_WINDOW; s->expires_ms=now+LUME_IDLE_MS;
    s->window_ms=now+LUME_FOLLOWUP_MS;
}
void lume_session_wake(lume_session_t *s,uint64_t now)
{
    if (s->state!=LUME_WAIT_NAME) return;
    if (now>=s->expires_ms) { wait_or_idle(s,now); return; }
    s->state=LUME_WINDOW; s->window_ms=now+LUME_WAKE_WINDOW_MS;
}
void lume_session_speech(lume_session_t *s,uint64_t now)
{
    if (s->state==LUME_WINDOW && now<s->window_ms) s->state=LUME_RECORD;
}
void lume_session_record_done(lume_session_t *s,bool valid,uint64_t now)
{
    if (s->state!=LUME_RECORD) return;
    if (valid) s->state=LUME_REPLY;
    else wait_or_idle(s,now);
}
void lume_session_reply_done(lume_session_t *s,uint64_t now)
{
    if (s->state!=LUME_REPLY) return;
    s->state=LUME_WINDOW; s->expires_ms=now+LUME_IDLE_MS;
    s->window_ms=now+LUME_FOLLOWUP_MS;
}
void lume_session_cancel(lume_session_t *s,uint64_t now)
{
    if (s->state!=LUME_IDLE && s->state!=LUME_MUTED) wait_or_idle(s,now);
}
void lume_session_mute(lume_session_t *s,bool muted)
{
    *s=(lume_session_t){.state=muted?LUME_MUTED:LUME_IDLE};
}
void lume_session_tick(lume_session_t *s,uint64_t now)
{
    if (s->state==LUME_WINDOW && now>=s->window_ms) wait_or_idle(s,now);
    else if (s->state==LUME_WAIT_NAME && now>=s->expires_ms) wait_or_idle(s,now);
}
