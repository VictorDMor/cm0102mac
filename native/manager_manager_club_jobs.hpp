#pragma once

#include "engine/management/club_jobs.hpp"
#include "guest_abi.hpp"
#include <cstdint>
#include <fstream>
#include <optional>

namespace cm::aot::manager_manager {

bool corrected_club_job(const guest::Cpu&, std::uint32_t club);

// One search, application or board assessment. Only the manager under review
// is exempt from the new hire's adjustment for experience in the country.
class ClubHiring {
public:
    ClubHiring(const guest::Cpu&, std::uint32_t club, std::uint32_t incumbent = 0);
    bool can_invite(std::uint32_t person) const;
    int reputation(std::uint32_t person) const;
    int adjust(std::uint32_t person, int score);

private:
    const guest::Cpu& c;
    std::uint32_t club, country, incumbent;
    int today;
    std::optional<std::ifstream> history;

    bool native_to_country(std::uint32_t person) const;
    bool load_history(std::uint32_t person, engine::management::Career&);
};

}  // namespace cm::aot::manager_manager
