#include "Patterns.h"
#include <cassert>
#include <cstring>
int main() {
    using namespace Wings;
    uint16_t current=static_cast<uint16_t>(PatternID::Align);
    assert(stepAlphabeticalPattern(current,-1)==static_cast<uint16_t>(PatternID::ZigZag));
    for(unsigned index=1;index<patternCount;++index) {
        const auto next=stepAlphabeticalPattern(current,1);
        assert(std::strcmp(pattern(current).name,pattern(next).name)<0);
        assert(stepAlphabeticalPattern(next,-1)==current);
        assert(stepAlphabeticalPattern(current,int(patternCount)+1)==next);
        current=next;
    }
    assert(current==static_cast<uint16_t>(PatternID::ZigZag));
    assert(stepAlphabeticalPattern(current,1)==static_cast<uint16_t>(PatternID::Align));
}
