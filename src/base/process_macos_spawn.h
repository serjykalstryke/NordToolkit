// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>
#include <vector>
#include <sys/types.h>

namespace nord::base::detail {

struct MacSpawnOptions
{
    std::string workingDirectory;
    std::vector<std::string> environment;
    int input = -1;
    int output = -1;
    int error = -1;
    int inherited = -1;
    bool newSession = false;
};

// Returns zero on success or a POSIX error number.
// A negative descriptor preserves the corresponding
// standard stream, or disables optional inheritance.
int spawnMacProcess(
    const std::string& program,
    const std::vector<std::string>& arguments,
    const MacSpawnOptions& options,
    pid_t& pid);

} // namespace nord::base::detail
