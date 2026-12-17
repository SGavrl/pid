#pragma once
#include "ui.hpp"
namespace pid {
struct Receiver {
  static constexpr const char *identity = "PID1|DEVICE|pid-43b|24|snapshot,heartbeat\n";
  World staging{};
  char data[241]{};
  unsigned pos{}, expected{};
  uint32_t seq{}, last{};
  uint64_t seen{};
  bool linked{}, dropping{}, pending{};
  void feed(App &, char, uint64_t, void (*send)(const char *));
  void poll(App &, uint64_t);

private:
  bool parse(App &, uint64_t, void (*send)(const char *));
};
} // namespace pid
