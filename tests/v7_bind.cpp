#include "../src/core/V7_Bind.hpp"
#include <cassert>

int main()
{
    unsigned int Serial = 0;
    V7_Bind Toggle;
    assert(Toggle.Update('A', true, true, true, Serial));
    assert(Serial == 1 && Toggle.Stamp == 1);
    assert(!Toggle.Update('A', true, false, false, Serial));
    assert(Toggle.Update('A', true, true, true, Serial));
    assert(Serial == 1 && Toggle.Stamp == 1);
    assert(Toggle.Update('A', true, true, false, Serial));
    assert(!Toggle.Update('A', true, true, true, Serial));
    assert(Serial == 2 && Toggle.Stamp == 2);

    assert(!Toggle.Update('B', true, false, false, Serial));
    assert(!Toggle.Update('B', true, true, true, Serial));
    assert(!Toggle.Update('B', true, true, false, Serial));
    assert(Toggle.Update('B', true, true, true, Serial));
    assert(Serial == 3 && Toggle.Stamp == 3);

    V7_Bind Hold;
    assert(!Hold.Update('C', false, false, false, Serial));
    assert(Hold.Update('C', false, true, true, Serial));
    assert(Serial == 4 && Hold.Stamp == 4);
    assert(!Hold.Update('C', false, true, false, Serial));
    assert(Hold.Update('C', false, true, true, Serial));
    assert(Serial == 5 && Hold.Stamp == 5);
}
