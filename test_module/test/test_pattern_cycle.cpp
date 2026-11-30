#include "../../firmware/src/WingsState.h"
#include <cassert>
#include <iostream>
#include <vector>
using namespace Wings;

std::vector<uint8_t> configuration(bool active,uint16_t seconds,std::initializer_list<uint16_t> marked) {
    std::vector<uint8_t> bytes(61,100);
    bytes[0]=5; bytes[1]=0; bytes[2]=8; bytes[3]=0;
    bytes[4]=active; bytes[5]=uint8_t(seconds); bytes[6]=uint8_t(seconds>>8);
    std::fill(bytes.begin()+7,bytes.begin()+13,0);
    for(auto id:marked) bytes[7+id/8] |= 1u<<(id%8);
    return bytes;
}
void configure(State& state,bool active,uint16_t seconds,std::initializer_list<uint16_t> marked) {
    auto bytes=configuration(active,seconds,marked);
    assert(state.apply(bytes.data(),bytes.size())==0);
}
int main() {
    State state;
    const auto boot=state.bootPatternID;
    state.brightness=87;
    auto bytes=configuration(true,30,{0,12,30,4,7});
    bytes[13+4]=150; bytes[13+7]=65;
    assert(state.apply(bytes.data(),bytes.size())==0);
    assert(state.advanceCycle(1000000) && state.patternID==4 && state.speed==150);
    assert(state.brightness==87 && state.bootPatternID==boot);
    // No phone commands, connection, or app timer participates in these transitions.
    assert(!state.advanceCycle(30999999));
    assert(state.advanceCycle(31000000) && state.patternID==7 && state.speed==65);
    assert(state.advanceCycle(61000000) && state.patternID==30);
    assert(state.advanceCycle(91000000) && state.patternID==12);
    assert(state.advanceCycle(121000000) && state.patternID==0);
    assert(state.advanceCycle(151000000) && state.patternID==4 && state.speed==150);
    assert(state.brightness==87 && state.bootPatternID==boot);
    auto wire=state.bytes();
    assert(wire.size()==38 && wire[29]==3 && wire[30]==30 && wire[31]==0);
    assert(wire[32]==(1|16|128) && wire[33]==16 && wire[35]==64);
    // Updating the dwell preserves the current pattern and elapsed real time.
    configure(state,true,180,{4,7});
    assert(!state.advanceCycle(181000000));
    assert(state.advanceCycle(331000000) && state.patternID==7);
    // Speed affects animation, not the real-time playlist dwell.
    const uint8_t speed[]={5,0,3,0,200,0};
    assert(state.apply(speed,sizeof(speed))==0);
    assert(!state.advanceCycle(510999999));
    assert(state.advanceCycle(511000000) && state.patternID==4);
    assert(state.advanceCycle(691000000) && state.patternID==7 && state.speed==200);
    // A single selection isn't restarted at every dwell boundary.
    configure(state,true,30,{7});
    state.advanceCycle(700000000);
    const auto restart=state.restart;
    assert(!state.advanceCycle(800000000) && state.restart==restart);
    // Unmark the active pattern: advance at the next frame in list order.
    configure(state,true,30,{4});
    assert(state.advanceCycle(801000000) && state.patternID==4);
    configure(state,false,30,{});
    assert(!state.advanceCycle(900000000) && !state.cycling);
    // Starting near the microsecond clock wrap still gives a full dwell.
    configure(state,true,30,{4,7});
    const uint32_t start=UINT32_MAX-1000000;
    assert(state.advanceCycle(start) && state.patternID==4);
    assert(!state.advanceCycle(start+29999999u));
    assert(state.advanceCycle(start+30000000u) && state.patternID==7);
    const uint8_t select[]={5,0,1,0,4,0};
    assert(state.apply(select,sizeof(select))==0 && !state.cycling && state.bootPatternID==4);
    assert(!state.advanceCycle(1000000000));
    configure(state,true,30,{4,7}); state.advanceCycle(0);
    const uint8_t adjust[]={5,0,5,0,1,0,0,0};
    assert(state.apply(adjust,sizeof(adjust))==0 && !state.cycling && state.adjusting);
    configure(state,true,30,{4,7}); state.advanceCycle(1);
    assert(!state.adjusting && state.cycling);
    auto reject=[&](std::vector<uint8_t> bad,uint8_t error) {
        const auto before=state.bytes(); const auto speeds=state.cycleSpeeds;
        const auto restartBefore=state.restart;
        assert(state.apply(bad.data(),bad.size())==error);
        assert(state.bytes()==before && state.cycleSpeeds==speeds && state.restart==restartBefore);
    };
    reject(configuration(true,29,{4}),5);
    reject(configuration(true,181,{4}),5);
    reject(configuration(true,30,{}),5);
    reject(configuration(true,30,{2}),6);
    for(uint16_t retired : {10,14,19,24,26,29,31}) reject(configuration(true,30,{retired}),6);
    bytes=configuration(true,30,{4}); bytes[13+47]=201; reject(bytes,5);
    bytes=configuration(true,30,{4}); bytes[4]=2; reject(bytes,5);
    bytes=configuration(true,30,{4}); bytes[3]=1; reject(bytes,4);
    bytes=configuration(true,30,{4}); bytes[0]=4; reject(bytes,1);
    bytes=configuration(true,30,{4}); bytes.pop_back(); reject(bytes,3);
    bytes=configuration(true,30,{4}); bytes.push_back(0); reject(bytes,3);
    // App changes postpone a due transition without restarting the full dwell.
    State delayed;
    configure(delayed,true,30,{4,7});
    assert(delayed.advanceCycle(1000000));
    delayed.noteCycleChange(2,29000000,true);
    assert(!delayed.advanceCycle(31000000));
    delayed.noteCycleChange(3,35000000,true);
    assert(!delayed.advanceCycle(44999999));
    assert(delayed.advanceCycle(45000000) && delayed.patternID==7);
    // Removing the current mark also waits, and the deadline survives clock wrap.
    configure(delayed,true,30,{4});
    delayed.noteCycleChange(8,UINT32_MAX-5000000u,true);
    assert(!delayed.advanceCycle(uint32_t(UINT32_MAX-5000000u+9999999u)));
    assert(delayed.advanceCycle(uint32_t(UINT32_MAX-5000000u+10000000u)) && delayed.patternID==4);
    // A change early in the dwell does not extend the normal interval.
    delayed.noteCycleChange(6,7000000,true);
    assert(!delayed.advanceCycle(24000000));
    std::cout << "Firmware autonomous cycle tests passed\n";
}
