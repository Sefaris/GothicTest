#include "LocalGeometry.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
void require(bool valid) {
    if (!valid) throw std::runtime_error("Local geometry contract failed");
}
}

int main() {
    using namespace gothicTest::localGeometry;
    require(withinReach(350,0));
    require(withinReach(300,-160));
    require(!withinReach(350,5));
    require(!withinReach(0,161));
    require(!withinReach(-1,0));
    require(!withinReach(std::numeric_limits<float>::quiet_NaN(),0));
    require(!surface(nullptr,false));
    using namespace std::literals;
    for (auto hidden : {"npc","item","private","occupied-vob","sector","door","unknown"})
        require(surface(hidden,false)=="solid"sv);
    for (auto ground : {"step","cliff","slope"}) {
        require(surface(ground,false)==std::string_view(ground));
        require(surface(ground,true)=="solid"sv);
    }
    for (int sign : {-1,1}) {
        int calls = 0;
        require(!arcClear(0,sign*501,[&](float){ ++calls; return true; }));
        require(calls==0);
        require(arcClear(0,sign*500,[&](float a){
            require(std::abs(a - sign*.1f*calls)<.0001f);
            ++calls;
            return true;
        }));
        require(calls==7);
        for (int obstacle=0; obstacle<=arcSteps; ++obstacle) {
            calls=0;
            require(!arcClear(.5f,sign*260,[&](float){return calls++!=obstacle;}));
            require(calls==obstacle+1);
        }
    }
    std::cout << "Local join range, disclosure and both turn arcs passed\n";
}
