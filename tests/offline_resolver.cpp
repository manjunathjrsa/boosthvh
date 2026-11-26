#include "../src/aim/Offline_Resolver_Policy.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    const float angles[] = {-90.0f, 0.0f, 45.0f, 90.0f, 135.0f};
    assert(Offline_Resolver_Select("\071\111\040\104\145\141\144\111\156\163\151\144\145\040\061\060\060\060\055\067", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\071\111\040\104\145\141\144\111\156\163\151\144\145\040\061\060\060\060\055\067", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\071\111\040\104\145\141\144\111\156\163\151\144\145\040\061\060\060\060\055\067", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\102\131\040\111\156\163\157\155\156\151\141", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\102\131\040\111\156\163\157\155\156\151\141", angles, 5, 2) == 4);
    assert(Offline_Resolver_Select("\102\131\040\111\156\163\157\155\156\151\141", angles, 5, 3) == 4);
    assert(Offline_Resolver_Select("\103\141\167\157\153\040\107\141\155\151\156\147", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\103\141\167\157\153\040\107\141\155\151\156\147", angles, 5, 2) == 1);
    assert(Offline_Resolver_Select("\103\141\167\157\153\040\107\141\155\151\156\147", angles, 5, 3) == 1);
    assert(Offline_Resolver_Select("\116\111\107\110\124\061\067\061\067", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\116\111\107\110\124\061\067\061\067", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\116\111\107\110\124\061\067\061\067", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\133\124\055\102\135\040\107\141\155\145\162\040\103\123\123\040\166\063\064", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\133\124\055\102\135\040\107\141\155\145\162\040\103\123\123\040\166\063\064", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\133\124\055\102\135\040\107\141\155\145\162\040\103\123\123\040\166\063\064", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\146\151\162\145\163\150\157\167", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\146\151\162\145\163\150\157\167", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\146\151\162\145\163\150\157\167", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\154\141\165\156\172\157", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\154\141\165\156\172\157", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\154\141\165\156\172\157", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\154\145\167\141\151", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\154\145\167\141\151", angles, 5, 2) == 4);
    assert(Offline_Resolver_Select("\154\145\167\141\151", angles, 5, 3) == 4);
    assert(Offline_Resolver_Select("\155\157\154\154\171\040\155\171\040\155\145\141\154", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\155\157\154\154\171\040\155\171\040\155\145\141\154", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\155\157\154\154\171\040\155\171\040\155\145\141\154", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\156\145\166\145\162\137\163\145\145\156", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\156\145\166\145\162\137\163\145\145\156", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\156\145\166\145\162\137\163\145\145\156", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\160\141\151\156\150\165\142\056\143\162\171", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\160\141\151\156\150\165\142\056\143\162\171", angles, 5, 2) == 1);
    assert(Offline_Resolver_Select("\160\141\151\156\150\165\142\056\143\162\171", angles, 5, 3) == 1);
    assert(Offline_Resolver_Select("\163\166\141\147\141", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\163\166\141\147\141", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\163\166\141\147\141", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\164\157\155\040\160\145\162\154", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\164\157\155\040\160\145\162\154", angles, 5, 2) == 1);
    assert(Offline_Resolver_Select("\164\157\155\040\160\145\162\154", angles, 5, 3) == 1);
    assert(Offline_Resolver_Select("\167\063\063", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\167\063\063", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\167\063\063", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\167\145\145\142", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\167\145\145\142", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\167\145\145\142", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\320\224\320\243\320\237\320\220", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\320\224\320\243\320\237\320\220", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\320\224\320\243\320\237\320\220", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select("\321\201\320\265\320\263\321\200\320\270\320\263\320\265\320\271\321\210\320\270\320\272", angles, 5, 1) == 2);
    assert(Offline_Resolver_Select("\321\201\320\265\320\263\321\200\320\270\320\263\320\265\320\271\321\210\320\270\320\272", angles, 5, 2) == 2);
    assert(Offline_Resolver_Select("\321\201\320\265\320\263\321\200\320\270\320\263\320\265\320\271\321\210\320\270\320\272", angles, 5, 3) == 2);
    assert(Offline_Resolver_Select(nullptr, angles, 5, 1) == -1);
    assert(Offline_Resolver_Select("unknown", angles, 5, 0) == -1);
    const float unsupported[] = {12.f, 34.f, 56.f};
    assert(Offline_Resolver_Select("unknown", unsupported, 3, 3) == -1);
    std::puts("51 offline/runtime parity cases and input checks passed");
}
