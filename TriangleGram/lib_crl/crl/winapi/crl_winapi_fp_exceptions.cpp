#include <crl/crl_time.h>

#ifdef CRL_USE_WINAPI_TIME

#ifdef CRL_THROW_FP_EXCEPTIONS

#include <float.h>
#pragma fenv_access (on)

namespace crl {

void toggle_fp_exceptions(bool throwing) {
	auto state = (unsigned int)0;

    const auto bits = (throwing ? 0 : (_EM_ZERODIVIDE | _EM_INVALID))
        | _EM_DENORMAL | _EM_INEXACT | _EM_UNDERFLOW | _EM_OVERFLOW;
	_controlfp_s(&state, bits, _MCW_EM);
}

}

#else

namespace crl {

void toggle_fp_exceptions(bool throwing) {
}

}

#endif

#endif
