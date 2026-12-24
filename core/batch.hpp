#pragma once
#include "judge.hpp"
#include <functional>
#include <memory>
#include <span>

namespace nnc {
// One serial evaluator per session. Copies and restored sessions start cold.
// The sink borrows its trace for the duration of the call.
class BatchJudge {
 public:
  enum class Path { Judge, Prepared, Reused };
  static bool eligible(std::size_t count) { return count >= 4; }
  BatchJudge();
  ~BatchJudge();
  BatchJudge(const BatchJudge&);
  BatchJudge& operator=(const BatchJudge&);
  BatchJudge(BatchJudge&&) noexcept;
  BatchJudge& operator=(BatchJudge&&) noexcept;
  Path run(const Graph&, std::span<const Case>, bool full,
           const std::function<void(const Trace&)>& emit);
 private:
  class Program;
  std::unique_ptr<Program> program;
};
}  // namespace nnc
