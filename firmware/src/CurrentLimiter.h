#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Battery discharge current: positive = discharge, negative = charging.
// One-second, time-weighted buckets; startup averages only observed time.
struct CurrentLimiter {
    struct Bucket { double left=0, right=0, seconds=0; };
    std::array<Bucket,301> history{};
    unsigned head=0, tail=0;
    double duration=0, leftIntegral=0, rightIntegral=0;
    float leftAverage=0, rightAverage=0;
    struct WingLimit {
        float scale=1.0f, limit=3.0f;
        bool throttling=false;
        void update(float current, float average, float seconds) {
            if(average>=2.5f) throttling=true;
            if(average<2.3f) throttling=false;
            limit=throttling ? std::max(1.8f,limit-seconds*0.1f)
                             : std::min(3.0f,limit+seconds*0.05f);
            if(current>limit) scale*=std::max(0.0f,limit-0.1f)/current;
            else if(current<limit-0.2f) scale=std::min(1.0f,scale+seconds/3.0f);
        }
    };
    WingLimit leftLimit, rightLimit;
    float scale=1.0f;
    bool valid=false;

    float update(float left, float right, float seconds) {
        if(!std::isfinite(left) || !std::isfinite(right) ||
           !std::isfinite(seconds) || seconds<=0) return scale;
        // Charging is a valid observation, but is not a discharge load.
        // Do not let reverse current throttle LEDs or cancel prior discharge.
        left=std::max(0.0f,left); right=std::max(0.0f,right); valid=true;
        // A missing measurement interval is not treated as zero current.
        seconds=std::min(seconds,1.0f);
        double remaining=seconds;
        while(remaining>1e-12) {
            auto& bucket=history[head];
            double dt=std::min(remaining,1.0-bucket.seconds);
            bucket.left+=left*dt; bucket.right+=right*dt; bucket.seconds+=dt;
            leftIntegral+=left*dt; rightIntegral+=right*dt; duration+=dt;
            remaining-=dt;
            while(duration>300.0f) {
                auto& oldest=history[tail];
                double removed=std::min(duration-300.0f,oldest.seconds);
                double fraction=removed/oldest.seconds;
                double l=oldest.left*fraction, r=oldest.right*fraction;
                leftIntegral-=l; rightIntegral-=r; duration-=removed;
                oldest.left-=l; oldest.right-=r; oldest.seconds-=removed;
                if(oldest.seconds<1e-12) { oldest={}; tail=(tail+1)%history.size(); }
            }
            if(bucket.seconds>=1.0-1e-12) { head=(head+1)%history.size(); history[head]={}; }
        }
        leftAverage=std::max(0.0,leftIntegral/duration);
        rightAverage=std::max(0.0,rightIntegral/duration);
        // Both measurements reflect the previously applied shared scale. Base
        // each candidate on that scale, so switching the limiting side cannot
        // restore brightness using an unrelated historical scale.
        leftLimit.scale=rightLimit.scale=scale;
        leftLimit.update(left,leftAverage,seconds);
        rightLimit.update(right,rightAverage,seconds);
        scale=std::min(leftLimit.scale,rightLimit.scale);
        return scale;
    }
};
