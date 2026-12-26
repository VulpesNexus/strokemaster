// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
// In place of tools/topology_region.cpp where Boost 1.74 is not to be had (macOS). Only the research effect "closed region"
// uses that core, on one marked fixture, which it then refuses.
#include "../../tools/topology_region_core.h"
ise::topology::Result ise::topology::process(ise::topology::Request const&) noexcept {
    Result refused{};
    refused.status = Status::Refused;
    return refused;
}
