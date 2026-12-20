#include <assert.h>
#include <stdio.h>
#include "session.h"
#include "vad.h"

int main(void)
{
    lume_session_t s;
    lume_session_init(&s,false);
    assert(s.state==LUME_IDLE);
    lume_session_start(&s,1000);
    assert(s.state==LUME_WINDOW && s.expires_ms==181000);
    lume_session_tick(&s,12999); assert(s.state==LUME_WINDOW);
    lume_session_tick(&s,13000); assert(s.state==LUME_WAIT_NAME);
    lume_session_wake(&s,14000); assert(s.state==LUME_WINDOW && s.window_ms==19000);
    lume_session_tick(&s,19000); assert(s.state==LUME_WAIT_NAME);
    assert(s.expires_ms==181000); // Uma chamada sem pergunta nao renova a sessao.
    lume_session_wake(&s,180000);
    lume_session_speech(&s,180100); assert(s.state==LUME_RECORD);
    lume_session_tick(&s,190000); assert(s.state==LUME_RECORD);
    lume_session_record_done(&s,true,190001); assert(s.state==LUME_REPLY);
    lume_session_reply_done(&s,200000);
    assert(s.state==LUME_WINDOW && s.expires_ms==380000 && s.window_ms==212000);
    lume_session_tick(&s,212000); assert(s.state==LUME_WAIT_NAME);
    lume_session_tick(&s,380000); assert(s.state==LUME_IDLE);
    lume_session_mute(&s,true); lume_session_start(&s,400000);
    assert(s.state==LUME_MUTED);
    lume_session_mute(&s,false); assert(s.state==LUME_IDLE);
    lume_session_start(&s,410000); assert(s.state==LUME_WINDOW);
    lume_session_mute(&s,false);
    lume_session_start(&s,500000); lume_session_cancel(&s,500100);
    assert(s.state==LUME_WAIT_NAME && s.expires_ms==680000);
    lume_session_tick(&s,680000); assert(s.state==LUME_IDLE);

    lume_vad_t v; lume_vad_init(&v);
    for (int i=0;i<10;++i) assert(lume_vad_step(&v,64,16)==VAD_NONE);
    for (int i=0;i<3;++i) assert(lume_vad_step(&v,400,16)==VAD_NONE);
    assert(lume_vad_step(&v,400,16)==VAD_START);
    for (int i=0;i<15;++i) assert(lume_vad_step(&v,400,16)==VAD_NONE);
    for (int i=0;i<46;++i) assert(lume_vad_step(&v,64,16)==VAD_NONE);
    assert(lume_vad_step(&v,64,16)==VAD_END_VALID);
    lume_vad_init(&v);
    for (int i=0;i<3;++i) lume_vad_step(&v,500,16);
    assert(lume_vad_step(&v,500,16)==VAD_START);
    for (int i=0;i<46;++i) lume_vad_step(&v,64,16);
    assert(lume_vad_step(&v,64,16)==VAD_END_SHORT);
    puts("Sessao e VAD OK");
    return 0;
}
