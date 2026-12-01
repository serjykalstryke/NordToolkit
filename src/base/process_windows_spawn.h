// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <string>
#include <vector>

namespace nord::base::windows {

bool spawn(
    const std::string& program,
    const std::vector<std::string>& arguments,
    const std::string& workingDirectory,
    const std::vector<std::string>& environment,
    bool mergeEnvironment,
    DWORD flags,
    STARTUPINFOW& startup,
    bool inheritHandles,
    PROCESS_INFORMATION& result);

} // namespace nord::base::windows
