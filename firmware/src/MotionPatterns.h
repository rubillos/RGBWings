// Included beside the shared strip geometry and color helpers in Patterns.cpp.
struct MotionEffect : Pattern {
    MotionEffect(PatternID id,const char* name,bool mirrors=false)
        : Pattern(id,name,mirrors,true) {}

    struct Pulse {
        float age=10, strength=0;
    };
    struct State {
        MotionInput input;
        float position=0, velocity=0, twist=0, energy=0, ribbonTime=0;
        float red[2]{};
        float upwardVelocity=0;
        float lineOffset=0, lineVelocity=0, lineStrength=0;
        Pulse pulses[4];
        unsigned nextPulse=0;
        float sinceImpact=1;
        bool impactArmed=true;
        float trailStrength[2]{}, trailCenter[2]{};
    };
    mutable State state;

    static float response(float value,float threshold,float full) {
        return std::clamp((value-threshold)/(full-threshold),0.0f,1.0f);
    }
    static float accelerationOutsideDeadband(float acceleration) {
        constexpr float deadbandG=0.035f;
        return std::copysign(std::max(0.0f,std::abs(acceleration)-deadbandG),acceleration);
    }
    void updateMotion(const MotionInput& input,float realDelta,float dt,bool reset) const override {
        if(reset) state=State{};
        state.input=input;
        const float turnRight=-input.rightWingForwardRate;
        switch(id) {
        case PatternID::WingtipTrails:
            for(unsigned wing=0;wing<2;++wing) {
                const float turn=response((wing?-1:1)*turnRight,0.22f,2.8f);
                state.trailStrength[wing]=std::max(turn,state.trailStrength[wing]*std::exp(-3.5f*dt));
                const float target=turn>0 ? 0.15f+0.85f*turn : state.trailCenter[wing];
                state.trailCenter[wing]+=(target-state.trailCenter[wing])*std::min(1.0f,8*dt);
                if(state.trailStrength[wing]<0.01f) state.trailCenter[wing]=0;
            }
            break;
        case PatternID::FootfallRipples:
            for(auto& pulse:state.pulses) pulse.age+=dt;
            state.sinceImpact+=realDelta;
            if(input.impact<0.11f) state.impactArmed=true;
            if(state.impactArmed && state.sinceImpact>=0.18f && input.impact>0.19f) {
                state.pulses[state.nextPulse]={0,0.28f+0.72f*response(input.impact,0.19f,0.95f)};
                state.nextPulse=(state.nextPulse+1)%std::size(state.pulses);
                state.impactArmed=false;
                state.sinceImpact=0;
            }
            break;
        case PatternID::LiquidLight:
            state.velocity+=(32*(-input.rightWingRise-state.position)-5*state.velocity)*dt;
            state.position+=state.velocity*dt;
            break;
        case PatternID::FeatherFan:
            state.twist=std::clamp(state.twist*std::exp(-0.33f*realDelta)
                + std::copysign(std::max(0.0f,std::abs(turnRight)-0.10f),turnRight)*realDelta,-1.1f,1.1f);
            break;
        case PatternID::Wake: {
            const float activity=std::max({std::abs(turnRight)*0.4f,std::abs(input.rollRate)*0.5f,input.movement});
            state.energy=std::max(response(activity,0.10f,0.85f),state.energy*std::exp(-1.2f*dt));
            state.ribbonTime+=dt*(0.15f+state.energy);
            if(state.ribbonTime>=62.831853f) state.ribbonTime-=62.831853f;
            break;
        }
        case PatternID::PendulumKick:
            state.velocity+=(-12*state.position-1.8f*state.velocity
                + 7*std::clamp(input.rollRate,-2.5f,2.5f))*dt;
            state.position+=state.velocity*dt;
            if(std::abs(state.position)>1) {
                state.position=std::copysign(1.0f,state.position);
                state.velocity=0;
            }
            break;
        case PatternID::Motion: {
            for(unsigned wing=0;wing<2;++wing) {
                const float forward=response((wing?1:-1)*input.rightWingForwardRate,0.18f,2.1f);
                state.red[wing]=std::max(forward,state.red[wing]*std::exp(-4.5f*dt));
            }
            // Integrate gravity-corrected acceleration in real time. Leakage
            // limits drift from residual gravity and sensor bias.
            constexpr float velocityTimeConstant=5.0f;
            constexpr float metersPerSecondSquaredPerG=9.80665f;
            const float velocityDecay=std::exp(-realDelta/velocityTimeConstant);
            const float accelerationWeight=metersPerSecondSquaredPerG*velocityTimeConstant*(1-velocityDecay);
            state.upwardVelocity=state.upwardVelocity*velocityDecay
                +accelerationOutsideDeadband(input.upwardAcceleration)*accelerationWeight;

            const float vertical=response(std::abs(state.upwardVelocity),0.075f,0.55f);
            const float throwForce=std::copysign(18*vertical,state.upwardVelocity);
            state.lineVelocity+=(throwForce-34*state.lineOffset-11*state.lineVelocity)*dt;
            state.lineOffset+=state.lineVelocity*dt;
            if(std::abs(state.lineOffset)>0.43f) {
                state.lineOffset=std::copysign(0.43f,state.lineOffset);
                state.lineVelocity=0;
            }
            state.lineStrength=std::max(vertical,state.lineStrength*std::exp(-3.2f*dt));
            break;
        }
        default: break;
        }
    }

    void render(RGBWCanvas& canvas,float seconds,unsigned wing) const override {
        const auto& pixels=geometry(canvas.count);
        const float side=wing?1:-1;
        const float rise=side*state.input.rightWingRise;
        const float blueGlow=response(rise,0.055f,0.58f);
        const float whiteGlow=response(-rise,0.055f,0.58f);
        const float fanOpening=response(-side*state.twist,0.06f,0.85f)*featherCount;
        const auto pendulumColor=id==PatternID::PendulumKick ? pendulumPalette(seconds/16) : colorBlack;
        const float lineHeight=0.5f+state.lineOffset;
        size_t segment=0;
        for(size_t index=0;index<canvas.count;++index) {
            const auto& pixel=pixels[index];
            const float height=pixel.tideHeight;
            const float across=side*pixel.span;
            RGBWPixel color=colorBlack;
            switch(id) {
            case PatternID::WingtipTrails: {
                const float distance=state.trailCenter[wing]-pixel.span;
                const float shape=softSpot(distance,distance>0?0.32f:0.055f);
                color=scaled(colorCyan,state.trailStrength[wing]*square(shape));
                color.w=uint8_t(100*state.trailStrength[wing]*softSpot(distance,0.035f));
                break;
            }
            case PatternID::FootfallRipples: {
                float crest=0;
                float glow=0;
                for(const auto& pulse:state.pulses) {
                    if(pulse.age>=1.2f) continue;
                    const float front=pulse.age*(0.5f+0.55f*pulse.strength);
                    const float fade=1-pulse.age/1.2f;
                    const float wave=softSpot(pixel.span-front,0.15f);
                    glow+=wave*fade*pulse.strength;
                    crest+=square(wave)*fade*response(pulse.strength,0.6f,1);
                }
                color=scaled(colorCyan,glow);
                color.w=scaled(colorWhiteW,crest).w;
                break;
            }
            case PatternID::LiquidLight: {
                const float depth=0.30f+0.55f*across*state.position-height
                    + 0.022f*std::sin(seconds*2.8f+across*4);
                const float level=response(depth,-0.055f,0.12f);
                color=RGBWPixel::fromHSV(193+22*across+18*std::sin(seconds*0.45f),0.92f,0.72f*level);
                color.w=uint8_t(55*softSpot(depth,0.035f));
                break;
            }
            case PatternID::FeatherFan:
                while(segment+1<stripSegmentCount && index>=stripBoundary(segment+1,canvas.count)) ++segment;
                if(segment>0) {
                    const float level=response(fanOpening-float(featherCount-segment),0,1);
                    color=RGBWPixel::fromHSV(265+5*segment,0.9f,level);
                }
                break;
            case PatternID::Wake: {
                const float ribbon=softSpot(std::sin(8*height+3*across-2*state.ribbonTime),0.45f);
                const bool star=hash(uint32_t(index)+wing*271)%23==0;
                color=RGBWPixel::fromHSV(172+34*height+16*std::sin(1.3f*seconds+across),
                    0.9f,0.85f*state.energy*square(ribbon));
                if(star) color.w=uint8_t(55*(1-state.energy)*(0.65f+0.35f*std::sin(seconds+index)));
                break;
            }
            case PatternID::PendulumKick: {
                const float swing=std::abs(state.position)+0.29f*std::abs(state.velocity);
                color=scaled(pendulumColor,
                    response(swing,0.02f,0.6f)*square(softSpot(across-state.position,0.36f)));
                break;
            }
            case PatternID::Motion: {
                const float inward=1-pixel.span;
                const float wave=0.5f+0.5f*std::cos(12*inward-2.3f*seconds);
                const float red=state.red[wing];
                const float blue=blueGlow*square(1-height);
                // Let the LEDs immediately around the tip reach full white.
                const float white=whiteGlow*square(std::min(height/0.96f,1.0f));
                const float overlay=std::max({red,blue,white});
                color=RGBWPixel::fromHSV(unit(seconds/17-inward*0.35f)*360,0.82f,
                    (0.15f+0.34f*square(wave))*(1-overlay));
                color.r=std::max(color.r,uint8_t(255*red));
                color.b=std::max(color.b,uint8_t(255*blue));
                const float line=state.lineStrength*softSpot(height-lineHeight,0.075f);
                color.w=std::max(color.w,scaled(colorWhiteW,line).w);
                const auto directWhite=scaled(colorWhiteW,white).w;
                if(directWhite>0) {
                    color=color.corrected(canvas.gamma);
                    color.w=std::max(color.w,directWhite);
                }
                break;
            }
            default: break;
            }
            canvas.setPixel(color,index);
        }
    }
};
