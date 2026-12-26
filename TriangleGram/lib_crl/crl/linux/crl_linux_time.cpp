#include <crl/crl_time.h>

#ifdef CRL_USE_LINUX_TIME

#include <time.h>

namespace crl::details {

void init() {
}

inner_time_type current_value() {
	timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	const auto seconds = inner_time_type(ts.tv_sec);
	const auto milliseconds = inner_time_type(ts.tv_nsec) / 1000000;
	return seconds * 1000 + milliseconds;
}

time convert(inner_time_type value) {
	return time(value);
}

inner_profile_type current_profile_value() {
	timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	const auto seconds = inner_profile_type(ts.tv_sec);
	const auto milliseconds = inner_profile_type(ts.tv_nsec) / 1000;
	return seconds * 1000000 + milliseconds;
}

profile_time convert_profile(inner_profile_type value) {
	return profile_time(value);
}

}

#endif
