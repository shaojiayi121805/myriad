// GJ-HAL x86-64 adapter: existing myriad limb primitives become the AVX2 layer.
// Include order: this file includes myriad.h first, then gj_hal.h.
// Note: myriad.h contains a large production header and a TU-local
// "#pragma GCC target(avx2,...)"; it is intentionally kept out of gj_hal.h.
#ifndef GJ_HAL_MYRIAD_H
#define GJ_HAL_MYRIAD_H

#if !defined(GJ_HAL_MYRIAD_PREINCLUDED)
#include "../myriad.h"
#endif
#include "gj_hal.h"

namespace gjhal {

inline Ops myriadAvx2Ops() {
    Ops o = {};
    o.add_n = &myriad::myriad_add_n_fast;
    o.sub_n = &myriad::myriad_sub_n_fast;
    o.cmp = &detail::scalar_cmp;
    o.mul_1 = &myriad::myriad_mul_1;
    o.addmul_1 = &myriad::myriad_addmul1u;
    o.submul_1 = &myriad::myriad_submul_ret;
    o.lehmer2_eq = &myriad::myriad_lehmer2_eq;
    o.lehmer2_add_eq = &myriad::myriad_lehmer2_add_eq;
    o.mul_1_52 = &detail::scalar_mul_1_52;
    o.addmul_1_52 = &detail::scalar_addmul_1_52;
    return o;
}

inline BoundHal selectHalMyriad(const char *requested = nullptr) {
    Ops ext = myriadAvx2Ops();
    return selectHal(requested, &ext);
}

} // namespace gjhal

#endif // GJ_HAL_MYRIAD_H
