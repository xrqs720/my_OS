
#include "machine/clock.h"
#include <iostream>


int main(){
    OS::Clock clock;
    std::cout<<clock.get_ticks()<<std::endl;
}