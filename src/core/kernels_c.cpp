// SPDX-License-Identifier: GPL-3.0-only
#include "kernels_impl.hpp"

namespace bd {

const KernelTable& kernelsC() { return impl::table<impl::Scalar>(); }

}  // namespace bd
