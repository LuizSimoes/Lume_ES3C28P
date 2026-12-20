#include <assert.h>
#include <stdio.h>
#include "../main/battery_math.h"

int main(void)
{
    assert(lume_battery_percent(-1)==-1);
    assert(lume_battery_percent(2500)==0);
    assert(lume_battery_percent(3700)==20);
    assert(lume_battery_percent(3850)==50);
    assert(lume_battery_percent(4180)==100);
    assert(lume_battery_percent(4501)==-1);
    lume_battery_estimate_t state={0};
    assert(!lume_battery_estimate_update(&state,4190,0));
    for (int i=0;i<5;++i) assert(!lume_battery_estimate_update(&state,4190,10));
    assert(lume_battery_estimate_update(&state,4190,10));
    state.pending=false;
    assert(!lume_battery_estimate_update(&state,4150,10));
    assert(!lume_battery_estimate_update(&state,4190,60));
    assert(!lume_battery_estimate_update(&state,4099,10));
    assert(!lume_battery_estimate_update(&state,4190,0));
    assert(lume_battery_estimate_update(&state,4190,60));
    state=(lume_battery_estimate_t){0};
    assert(!lume_battery_estimate_update(&state,4190,0));
    assert(!lume_battery_estimate_update(&state,-1,60));
    assert(!lume_battery_estimate_update(&state,4190,60));
    assert(lume_battery_estimate_update(&state,4190,60));
    puts("Testes de bateria: OK");
    return 0;
}
