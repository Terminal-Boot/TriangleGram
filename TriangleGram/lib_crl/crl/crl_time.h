#pragma once

#include <crl/common/crl_common_config.h>

#include <cstdint>


namespace crl {

using time = std::int64_t;
using profile_time = std::int64_t;

namespace details {

using inner_time_type = std::int64_t;
using inner_profile_type = std::int64_t;

void init();

inner_time_type current_value();
time convert(inner_time_type value);

inner_profile_type current_profile_value();
profile_time convert_profile(inner_profile_type);

}

time now();
profile_time profile();

bool adjust_time();

}
