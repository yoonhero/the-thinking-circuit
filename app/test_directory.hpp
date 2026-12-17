#pragma once
#include <filesystem>
#include <unistd.h>

// Create atomically so parallel runs never share a player's settings or each other's snapshots.
inline std::filesystem::path test_directory() {
  static int seq = 0;
  for (;;) {
    auto path = std::filesystem::temp_directory_path() /
                ("nnc-test-" + std::to_string(getpid()) + "-" + std::to_string(++seq));
    if (std::filesystem::create_directory(path)) return path;
  }
}
