#include "Patterns.cpp"
#include <cassert>

int main() {
    using Wings::Particles;
    Particles::Simulation sim;
    for(int i=0;i<49;++i) sim.step(0.02f);
    unsigned active=0;
    for(auto& p:sim.particles) active+=p.active;
    assert(active==0);
    sim.step(0.021f);
    active=0;
    for(auto& p:sim.particles) active+=p.active;
    assert(active==1);
    for(int i=0;i<30;++i) sim.spawn();
    active=0;
    for(auto& p:sim.particles) active+=p.active;
    assert(active==10);
    for(const auto& particle:sim.particles) {
        assert(particle.velocity*particle.acceleration>0);
        assert(std::abs(particle.acceleration)>=0.003f && std::abs(particle.acceleration)<=0.12f);
    }
    for(unsigned index=0;index<10;++index)
        assert((sim.particles[index].velocity>0)==(index%2==0));
    // A full pool does not advance the sequence; reuse arbitrary free slots.
    assert(sim.nextDirectionPositive);
    sim.particles[7].active=false;
    sim.spawn();
    assert(sim.particles[7].velocity>0 && !sim.nextDirectionPositive);
    sim.particles[2].active=false;
    sim.spawn();
    assert(sim.particles[2].velocity<0 && sim.nextDirectionPositive);
    // Continued acceleration can reach the new collision threshold.
    sim=Particles::Simulation{};
    sim.particles[0]={0.5f,0.28f,0.06f,true};
    for(int step=0;step<1500;++step) {
        sim.spawnTime=0; // Isolate acceleration from newly spawned particles.
        sim.step(0.02f);
    }
    assert(sim.particles[0].velocity>1.8f);
    sim.particles[0]={0.5f,-2.0f,-0.06f,true};
    sim.step(0.02f);
    assert(sim.particles[0].velocity<-2.0f);
    sim=Particles::Simulation{};
    sim.particles[0]={0.499f,1.8f,0,true};
    sim.particles[1]={0.501f,-1.8f,0,true};
    sim.step(0.02f);
    assert(!sim.particles[0].active && !sim.particles[1].active);
    assert(sim.explosions[0].age==0);
    assert(std::abs(sim.explosions[0].position-0.5f)<0.0001f);
    // A meeting across the loop seam must also collide.
    sim=Particles::Simulation{};
    sim.particles[0]={1.999f,1.8f,0,true};
    sim.particles[1]={0.001f,-1.8f,0,true};
    sim.step(0.02f);
    assert(!sim.particles[0].active && !sim.particles[1].active);
    for(float velocity: {0.89f,1.8f}) {
        sim=Particles::Simulation{};
        sim.particles[0]={0.499f,velocity,0,true};
        sim.particles[1]={0.501f,velocity==0.89f?-velocity:velocity,0,true};
        sim.step(0.02f);
        assert(sim.particles[0].active && sim.particles[1].active);
    }
    // A fast particle meeting a slow opposing particle uses closing speed.
    sim=Particles::Simulation{};
    sim.particles[0]={0.499f,1.7f,0,true};
    sim.particles[1]={0.501f,-0.2f,0,true};
    sim.step(0.02f);
    assert(!sim.particles[0].active && !sim.particles[1].active);
    // Uncapped particles can cross multiple loops in one integration step.
    sim=Particles::Simulation{};
    sim.particles[0]={0.1f,120,0,true};
    sim.particles[1]={1.6f,-120,0,true};
    sim.step(0.02f);
    assert(!sim.particles[0].active && !sim.particles[1].active);
    assert(std::abs(sim.explosions[0].position-0.85f)<0.0001f);
    sim=Particles::Simulation{};
    sim.random=Wings::hash(907);
    bool exploded=false;
    for(int frame=0;frame<18000 && !exploded;++frame) {
        sim.step(1.0f/60);
        for(const auto& explosion:sim.explosions) exploded|=explosion.age<0.1f;
    }
    assert(exploded);
    Particles effect;
    RGBWPixel pixels[144]; RGBWCanvas canvas(pixels,144);
    effect.render(canvas,0,0);
    auto& state=effect.simulation;
    assert(state.particles[0].active && state.spawnTime==0);
    unsigned initialLight=0;
    for(const auto& pixel:pixels) initialLight+=pixel.g;
    effect.render(canvas,0,1);
    for(const auto& pixel:pixels) initialLight+=pixel.g;
    assert(initialLight>0);
    assert(!state.particles[1].active); // Rendering both wings spawns only once.
    state.explosions[0]={0.5f,0};
    effect.render(canvas,0.01f,0);
    assert(pixels[72].r>230 && pixels[60].r>0 && pixels[0].r>0);
    assert(pixels[72].direct && pixels[72].w==0);
    assert(pixels[45].r>0);
    // Fourfold flash radius reaches well into the other wing.
    RGBWPixel flashPixels[144]; RGBWCanvas flashCanvas(flashPixels,144);
    effect.render(flashCanvas,0.01f,1);
    assert(flashPixels[100].r>10);
    unsigned peak=pixels[72].r;
    for(int i=2;i<=241;++i) effect.render(canvas,i*0.01f,0);
    assert(pixels[72].r==0 && peak>0);
    state=Particles::Simulation{};
    state.initialized=true;
    state.lastTime=3;
    state.particles[0]={0.5f,0,0,true};
    effect.render(canvas,3,0);
    assert(pixels[72].g==pixels[72].b && pixels[72].g>0 && pixels[72].r==0);
    assert(pixels[75].g>0); // Threefold particle radius.
    // The second wing renders the same simulation without advancing it again.
    RGBWPixel otherPixels[144]; RGBWCanvas other(otherPixels,144);
    state=Particles::Simulation{}; state.initialized=true; state.lastTime=4;
    state.particles[0]={0.999f,0.2f,0,true};
    effect.render(canvas,4.02f,0);
    float position=state.particles[0].position;
    effect.render(other,4.02f,1);
    assert(state.particles[0].position==position && position>1);
    assert(pixels[143].g>0 && otherPixels[143].g>0);
    // The upper-root seam joins pixel zero of each wing.
    state.particles[0]={1.999f,0,0,true};
    effect.render(canvas,4.02f,0); effect.render(other,4.02f,1);
    assert(pixels[0].g>0 && otherPixels[0].g>0);
    state.explosions[0]={1,0};
    effect.render(canvas,4.02f,0); effect.render(other,4.02f,1);
    assert(pixels[143].r>230 && otherPixels[143].r>230);
    // Restart clears old particles and flashes, and immediately spawns a dot.
    effect.render(canvas,0,0);
    assert(state.particles[0].active && state.spawnTime==0);
    for(unsigned index=1;index<10;++index) assert(!state.particles[index].active);
    for(const auto& explosion:state.explosions) assert(explosion.age>=2.4f);
    assert(Wings::pattern(Wings::PatternID::Particles).id==Wings::PatternID::Particles && Wings::catalogSize()<=512);
}
