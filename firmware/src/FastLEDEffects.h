// Adapted from FastLED fl/fx/1d/{pacifica,twinklefox,particles}.
// Pacifica and TwinkleFOX by Mark Kriegsman. MIT license: ../licenses/FastLED.txt.
// Included inside the renderer's anonymous namespace. No FastLED output driver needed.
namespace FastLEDEffects {
constexpr float tau=6.283185307f;
float sine(float turns) { return 0.5f+0.5f*std::sin(turns*tau); }
// FastLED effects calculate linear LED drive levels. Encode those levels into
// canvas space so the output gamma restores them, while still applying the
// requested brightness and the controller's current limiting normally.
uint8_t canvasLevel(float linear) {
    static const auto encoded=[] {
        std::array<uint8_t,256> table{};
        for(unsigned level=0;level<256;++level)
            table[level]=uint8_t(std::round(255*std::pow(level/255.0f,1/gammaLED)));
        return table;
    }();
    return encoded[unsigned(std::clamp(std::round(linear),0.0f,255.0f))];
}
RGBWPixel rgbw(float red,float green,float blue) {
    const float white=std::min({red,green,blue});
    return RGBWPixel(canvasLevel(red-white),canvasLevel(green-white),
                     canvasLevel(blue-white),canvasLevel(white));
}
struct Pacifica : Pattern {
    Pacifica():Pattern(PatternID::Pacifica,"Pacifica",true,true) {}
    void render(RGBWCanvas& canvas,float seconds,unsigned) const override {
        static constexpr uint32_t palettes[3][16]={
            {0x000507,0x000409,0x00030B,0x00030D,0x000210,0x000212,0x000114,0x000117,0x000019,0x00001C,0x000026,0x000031,0x00003B,0x000046,0x14554B,0x28AA50},
            {0x000507,0x000409,0x00030B,0x00030D,0x000210,0x000212,0x000114,0x000117,0x000019,0x00001C,0x000026,0x000031,0x00003B,0x000046,0x0C5F52,0x19BE5F},
            {0x000208,0x00030E,0x000514,0x00061A,0x000820,0x000927,0x000B2D,0x000C33,0x000E39,0x001040,0x001450,0x001860,0x001C70,0x002080,0x1040BF,0x2060FF}};
        // Integrate the four palette phases using simulation time rather than millis().
        const float elapsed=std::max(0.0f,seconds-lastTime);
        if(seconds<lastTime) phases={};
        const float speed1=(179+90*sine(seconds/20))/256;
        const float speed2=(179+90*sine(seconds/15))/256;
        const float rates[]={speed1*(10+3*sine(seconds*1011/15360)),
            -(speed1+speed2)*0.5f*(8+3*sine(seconds*777/15360)),
            -speed1*(5+2*sine(seconds*501/15360)),-speed2*(4+2*sine(seconds*257/15360))};
        for(unsigned layer=0;layer<4;++layer) phases[layer]=std::fmod(phases[layer]+elapsed*1000*rates[layer]/65536,1.0f);
        lastTime=seconds;
        float indices[4]; std::copy(phases.begin(),phases.end(),indices);
        const float scales[]={11+3*sine(seconds/20),6+3*sine(seconds/15),6,5};
        const float brightness[]={70+60*sine(seconds/6),40+40*sine(seconds*17/60),10+28*sine(seconds*9/60),10+18*sine(seconds*8/60)};
        // FastLED beat16 values >= 256 are Q8.8 BPM, not integer BPM.
        // Missing the /256 made these slow ocean phases run 256x too fast.
        const float offsets[]={-seconds*301/15360,seconds*401/15360,
                               -seconds*503/15360,seconds*601/15360};
        for(size_t index=0;index<canvas.count;++index) {
            float channels[]={2,6,10};
            for(unsigned layer=0;layer<4;++layer) {
                const float halfScale=(scales[layer]*128+20)/65536;
                indices[layer]+=halfScale*(1+sine(offsets[layer]+float(index+1)*250/65536));
                const float lookup=sine(indices[layer])*240/16;
                const unsigned first=unsigned(lookup);
                const float fraction=lookup-first;
                const auto* palette=palettes[std::min(layer,2u)];
                for(unsigned channel=0;channel<3;++channel) {
                    const unsigned shift=16-channel*8;
                    channels[channel]+=(((palette[first]>>shift)&255)*(1-fraction)+
                        ((palette[(first+1)%16]>>shift)&255)*fraction)*brightness[layer]/255;
                }
            }
            const float threshold=55+10*sine(seconds*9/60)+20*sine(seconds*7/60+float(index)*7/256);
            const float excess=std::max(0.0f,(channels[0]+channels[1]+channels[2])/3-threshold);
            channels[0]=std::min(255.0f,channels[0]+excess);
            channels[1]=std::max(5.0f,std::min(255.0f,channels[1]+2*excess)*200/255);
            channels[2]=std::max(7.0f,std::min(255.0f,channels[2]+4*excess)*145/255);
            // Lift the dark ocean colors by up to 3x, tapering the gain as
            // highlights approach full output. A shared gain preserves hue and
            // keeps wave/whitecap detail instead of clipping individual channels.
            const float peak=std::max({channels[0],channels[1],channels[2]});
            const float gain=3.0f/(1.0f+2.0f*peak/255.0f);
            canvas.setPixel(rgbw(channels[0]*gain,channels[1]*gain,channels[2]*gain),index);
        }
    }
    mutable float lastTime=0;
    mutable std::array<float,4> phases{};
};
struct TwinkleFox : Pattern {
    static constexpr float paletteSeconds=30;
    TwinkleFox():Pattern(PatternID::TwinkleFox,"TwinkleFox",false,true,4*paletteSeconds) {}
    void render(RGBWCanvas& canvas,float seconds,unsigned wing) const override {
        // Stable PRNG recreates per-pixel clock offsets without per-pixel state.
        uint16_t randomState=uint16_t(11337+wing*7919);
        static constexpr uint32_t palettes[][16]={
            {0xB80400,0x902C02,0xB80400,0x902C02,0x902C02,0xB80400,0x902C02,0xB80400,0x046002,0x046002,0x046002,0x046002,0x070758,0x070758,0x070758,0x606820},
            {0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x0000ff,0x808080,0x808080,0x808080},
            {0xff0000,0xff0000,0xff0000,0xff0000,0xff0000,0xff0000,0xff0000,0xff0000,0xff0000,0xff0000,0x808080,0x808080,0x008000,0x008000,0x008000,0x008000},
            {0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0x304048,0xE0F0FF}};
        const unsigned paletteNumber=unsigned(seconds/paletteSeconds)%4;
        const float paletteBlend=seconds<paletteSeconds ? 1.0f : std::min(1.0f,std::fmod(seconds,paletteSeconds)/3);
        for(size_t index=0;index<canvas.count;++index) {
            randomState=uint16_t(randomState*2053+1384); const uint16_t offset=randomState;
            randomState=uint16_t(randomState*2053+1384);
            const unsigned multiplier=((((randomState&255)>>4)+(randomState&15))&15)+8;
            const uint32_t clock=uint32_t(double(seconds)*1000*multiplier/8)+offset;
            const uint16_t ticks=uint16_t(clock>>4);
            const uint8_t phase=uint8_t(ticks),salt=uint8_t(randomState>>8);
            uint16_t slow=uint16_t((ticks>>8)+salt);
            slow=uint16_t(slow+uint8_t(255*sine(float(slow)/256)));
            slow=uint16_t(slow*2053+1384);
            const uint8_t cycle=uint8_t((slow&255)+(slow>>8));
            const unsigned decay=unsigned(phase)-86;
            const float level=((cycle&14)/2)<5 ? (phase<86 ? phase*3 : 255-(decay+decay/2))/255.0f : 0;
            const unsigned entry=uint8_t(cycle-salt)>>4;
            float channels[3];
            for(unsigned channel=0;channel<3;++channel) {
                const unsigned shift=16-channel*8;
                // Keep each palette color at comparable peak intensity. Dark
                // source entries otherwise make entire palette intervals fade away.
                auto normalized=[&](unsigned palette) {
                    const uint32_t color=palettes[palette][entry];
                    const unsigned peak=std::max({(color>>16)&255,(color>>8)&255,color&255});
                    return float((color>>shift)&255)*255/peak;
                };
                channels[channel]=(normalized((paletteNumber+3)%4)*(1-paletteBlend)+
                    normalized(paletteNumber)*paletteBlend)*level;
                if(phase>=128 && channel>0) channels[channel]=std::max(0.0f,channels[channel]-((phase-128)>>4)*float(channel));
            }
            canvas.setPixel(rgbw(channels[0],channels[1],channels[2]),index);
        }
    }
};
struct Particles : Pattern {
    Particles():Pattern(PatternID::Lines,"Lines",false,true) {}
    void render(RGBWCanvas& canvas,float seconds,unsigned wing) const override {
        if(!canvas.count) return;
        // Blend in linear light before encoding, preserving overlapping heads
        // and trails rather than replacing bright samples with dimmer samples.
        auto& light=buffers[wing%2];
        light.resize(canvas.count);
        std::fill(light.begin(),light.end(),std::array<float,3>{});
        // Pre-roll six spawns so selection immediately shows a populated strip.
        const float clock=seconds+2.4f;
        const int newest=int(clock/0.4f);
        for(int spawn=std::max(0,newest-9);spawn<=newest;++spawn) {
            const uint32_t seed=hash(unsigned(spawn)+wing*104729+0xfa571edu);
            const float lifetime=2+4*float(seed&65535)/65535;
            const float age=clock-spawn*0.4f;
            if(age>=lifetime) continue;
            const float power=1-age/lifetime;
            const float origin=float(hash(seed)&65535)/65536;
            const float velocity=(0.02f+0.13f*float((seed>>16)&32767)/32767)*1200/canvas.count*((seed&0x80000000)?1:-1);
            const float saturation=float(hash(seed+1)&255)/255;
            const float value=(200+hash(seed+2)%56)/255.0f;
            for(unsigned trail=0;trail<24;++trail) {
                const float sampleAge=age-trail*0.02f;
                if(sampleAge<0) continue;
                float position=origin+velocity*(sampleAge-sampleAge*sampleAge/(2*lifetime));
                position-=std::floor(position);
                const auto color=RGBWPixel::fromHSV(float(seed%360),saturation+(1-power)*(1-saturation),value*power);
                const float strength=std::exp(-float(trail)*0.10f);
                const float center=position*canvas.count;
                constexpr float radius=2.5f;
                for(int pixel=int(std::floor(center-radius));pixel<=int(std::ceil(center+radius));++pixel) {
                    const float weight=std::max(0.0f,1-std::abs((pixel+0.5f)-center)/radius)*strength;
                    const size_t wrapped=size_t((pixel%int(canvas.count)+int(canvas.count))%int(canvas.count));
                    for(unsigned channel=0;channel<3;++channel)
                        light[wrapped][channel]+=color.col[channel]*weight;
                }
            }
        }
        for(size_t index=0;index<canvas.count;++index)
            canvas.setPixel(rgbw(std::min(255.0f,light[index][0]),
                std::min(255.0f,light[index][1]),std::min(255.0f,light[index][2])),index);
    }
    mutable std::vector<std::array<float,3>> buffers[2];
};
}
