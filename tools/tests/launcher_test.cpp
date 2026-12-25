// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
#include "gow2_launcher.h"
#include "gow2_recomplauncher.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

int g_checks = 0;
int g_failures = 0;
void Expect(bool ok, std::string_view what) {
  ++g_checks;
  if (ok) return;
  ++g_failures;
  std::printf("FAIL: %.*s\n", int(what.size()), what.data());
}

void SetEnv(const std::string& name, const std::string& value) {
#ifdef _WIN32
  _putenv_s(name.c_str(), value.c_str());
#else
  if (value.empty()) unsetenv(name.c_str());
  else setenv(name.c_str(), value.c_str(), 1);
#endif
}

void TestRecompLauncher() {
  namespace rl = rex::glue::recomplauncher;
  SetEnv("RECOMPLAUNCHER", "");
  SetEnv("RECOMPLAUNCHER_DATA", "");
  Expect(!rl::Active(), "no RECOMPLAUNCHER: not started by the launcher");
  Expect(rl::DataDir().empty(), "no RECOMPLAUNCHER_DATA: no data folder");
  SetEnv("RECOMPLAUNCHER", "0");
  Expect(!rl::Active(), "RECOMPLAUNCHER=0 is not the launcher");
  SetEnv("RECOMPLAUNCHER", "1");
  SetEnv("RECOMPLAUNCHER_DATA", "some folder/recompdata");
  Expect(rl::Active(), "RECOMPLAUNCHER=1 is the launcher");
  Expect(rl::DataDir() == std::filesystem::path("some folder/recompdata"), "the data folder is read");
}

int main() {
  using rex::glue::launcher::ShouldShowLauncher;
  static_assert(ShouldShowLauncher(true, 0));
  Expect(ShouldShowLauncher(true, 0), "a plain start shows the launcher");
  Expect(ShouldShowLauncher(true, -1), "a negative wait pid shows the launcher");
  Expect(!ShouldShowLauncher(true, 1234), "a relaunch goes straight into the game");
  Expect(!ShouldShowLauncher(false, 0), "gow2_launcher=false skips the launcher");
  TestRecompLauncher();
  std::printf("launcher_test: %d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
