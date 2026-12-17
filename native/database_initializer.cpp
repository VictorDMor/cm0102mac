// DATABASE.CPP's static initializer (database.hpp).
#include "engine_initialization.hpp"
#include "database.hpp"

namespace cm::aot::database {
// 0x100de3b0 publishes 31 August 2001 (zero-based month 7).
void initialize_season_date(Cpu& c) {
    engine_initialization::initialize_database_season_date(c.s);
}
}
