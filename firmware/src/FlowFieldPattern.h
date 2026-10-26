// Adapted from FastLED examples/FlowField and fl/fx/2d/flowfield.cpp.hpp.
// Concept: Stefan Petrick; original: 4wheeljive; FastLED adaptation: Zach Vorhies.
// MIT license: ../licenses/FastLED.txt. Included inside Patterns.cpp's namespace.
struct FlowField : Pattern {
    static constexpr unsigned width=32,height=24,cells=width*height;
    struct Color { float red=0,green=0,blue=0; };
    mutable std::array<Color,cells> field{},temporary{};
    mutable float lastTime=0,simulationTime=0;
    mutable bool initialized=false;
    FlowField():Pattern(PatternID::FlowField,"FlowField",false,true) {}
    static Color blend(const Color& first,const Color& second,float amount) {
        return {first.red+(second.red-first.red)*amount,
                first.green+(second.green-first.green)*amount,
                first.blue+(second.blue-first.blue)*amount};
    }
    static float wrap(float position,unsigned size) {
        return position-size*std::floor(position/size);
    }
    static Color sample(const std::array<Color,cells>& source,float horizontal,float vertical) {
        horizontal=wrap(horizontal,width); vertical=wrap(vertical,height);
        const unsigned column=unsigned(horizontal),row=unsigned(vertical);
        const unsigned nextColumn=(column+1)%width,nextRow=(row+1)%height;
        return blend(blend(source[row*width+column],source[row*width+nextColumn],horizontal-column),
                     blend(source[nextRow*width+column],source[nextRow*width+nextColumn],horizontal-column),vertical-row);
    }
    void emit(float seconds) const {
        const float motion=seconds*0.8f;
        const float centerX=(width-1)*0.5f,centerY=(height-1)*0.5f;
        const float startX=centerX+centerX*0.742f*std::sin(motion*1.13f+0.20f);
        const float startY=centerY+centerY*0.677f*std::sin(motion*1.71f+1.30f);
        const float endX=centerX+centerX*0.774f*std::sin(motion*1.89f+2.20f);
        const float endY=centerY+centerY*0.710f*std::sin(motion*1.37f+0.70f);
        const float deltaX=endX-startX,deltaY=endY-startY;
        const float lengthSquared=deltaX*deltaX+deltaY*deltaY;
        // A soft subpixel line, wide enough to remain visible on perimeter LEDs.
        for(unsigned row=0;row<height;++row) for(unsigned column=0;column<width;++column) {
            const float along=lengthSquared>0?std::clamp(((column-startX)*deltaX+(row-startY)*deltaY)/lengthSquared,0.0f,1.0f):0;
            const float offsetX=column-(startX+along*deltaX),offsetY=row-(startY+along*deltaY);
            const float coverage=std::max(0.0f,1-(offsetX*offsetX+offsetY*offsetY)/4.0f);
            if(coverage<=0) continue;
            const auto color=RGBWPixel::fromHSV((seconds*0.04f+along*0.5f)*360,1,1);
            auto& pixel=field[row*width+column];
            pixel=blend(pixel,{float(color.r),float(color.g),float(color.b)},coverage);
        }
    }
    void step(float seconds) const {
        float horizontalProfile[height],verticalProfile[width];
        for(unsigned row=0;row<height;++row)
            horizontalProfile[row]=1.8f*perlin(row*0.23f*0.32f+seconds*0.1f,7.3f,1.1f);
        for(unsigned column=0;column<width;++column)
            verticalProfile[column]=1.8f*perlin(column*0.23f*0.33f+seconds*0.1f,2.7f,9.1f);
        emit(seconds);
        // Separable bilinear advection, matching the example's two passes.
        for(unsigned row=0;row<height;++row) for(unsigned column=0;column<width;++column)
            temporary[row*width+column]=sample(field,column-horizontalProfile[row],float(row));
        constexpr float fade=0.986657f; // Half-life 0.86 simulation seconds at 60 Hz.
        for(unsigned row=0;row<height;++row) for(unsigned column=0;column<width;++column) {
            auto color=sample(temporary,float(column),row-verticalProfile[column]);
            field[row*width+column]={color.red*fade,color.green*fade,color.blue*fade};
        }
    }
    void render(RGBWCanvas& canvas,float seconds,unsigned wing) const override {
        if(!initialized || seconds<lastTime) {
            field.fill(Color{}); temporary.fill(Color{});
            simulationTime=seconds; initialized=true;
            emit(seconds);
        }
        // One shared simulation for both wings, with bounded catch-up work.
        unsigned steps=0;
        while(seconds-simulationTime>=1.0f/60 && steps<8) {
            simulationTime+=1.0f/60; step(simulationTime); ++steps;
        }
        if(seconds-simulationTime>=1.0f/60) simulationTime=seconds;
        lastTime=seconds;
        const auto& coordinates=geometry(canvas.count);
        for(size_t index=0;index<canvas.count;++index) {
            const auto& coordinate=coordinates[index];
            const float horizontal=(0.5f+(wing?1:-1)*coordinate.noiseX/1.64f)*(width-1);
            const float vertical=(1-coordinate.tideHeight)*(height-1);
            const auto color=sample(field,horizontal,vertical);
            canvas.setPixel(FastLEDEffects::rgbw(color.red,color.green,color.blue),index);
        }
    }
};
