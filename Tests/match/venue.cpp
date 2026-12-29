#include "hosts.hpp"
#include "venue.hpp"

using namespace cm::engine::match::venue;

static_assert(domestic_target(1500, 1200) == 5000);
static_assert(domestic_target(17000, 23000) == 40000);
static_assert(domestic_target(17000, 23001) == 23001);
static_assert(domestic_target(0x7fffffff, 1) == 5000);
static_assert(eligible(0, true) && eligible(0, false));
static_assert(eligible(national_ground, true) && !eligible(national_ground, false));
static_assert(!eligible(exclude_national, true) && eligible(exclude_national, false));
static_assert(!eligible(national_ground | exclude_national, true));
static_assert(!eligible(national_ground | exclude_national, false));
static_assert(eligible(rotation | national_ground, false) && !eligible(rotation, true));
static_assert(!cohosts(crowd).retry && cohosts(crowd).mode == crowd);
static_assert(!cohosts(64 | 128).first_country && cohosts(64 | 128).mode == 64);
static_assert(retry_mode(64 | 128) == (64 | 128));
static_assert(retry_mode(crowd) == crowd && retry_mode(1024) == 1024);
static_assert([] {
    for (unsigned i = 0; i < 9; ++i) {
        const auto flag = 64u << i;
        const auto hosts = cohosts(flag);
        if (!hosts.retry || hosts.first_country != (i % 2 == 0)) return false;
        if (hosts.mode != (i ? 64u << ((i - 1) / 2) : national_ground)) return false;
        if (i && retry_mode(hosts.mode) != (hosts.mode << 4)) return false;
        if (!in_rotation(flag, i + 9) || in_rotation(flag, i + 1)) return false;
    }
    return true;
}());
namespace host = cm::engine::match::host;
static_assert(host::scheduled(0, 2006) && host::scheduled(2006, 2006) && !host::scheduled(2002, 2006));
static_assert(host::confirmed(-3) && host::confirmed(0) && host::confirmed(2));
static_assert(!host::confirmed(-2) && !host::confirmed(-1));
static_assert(host::visible(-1, false) && host::visible(-2, true) && !host::visible(-2, false));
static_assert(host::needs_draw(-2) && host::needs_draw(-1) && !host::needs_draw(-3) && !host::needs_draw(0));
static_assert(!host::expired(0, 2006) && !host::expired(2006, 2006) && host::expired(2002, 2006));
static_assert(2014 - host::bid_lead == 2006 && 2014 - host::decision_lead == 2009);
static_assert(host::spread(0) == -35 && host::spread(69) == 34 && host::spread(70) == -35);
int main() {}
