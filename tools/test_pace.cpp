// Simulates a page full of commands to a display that carries them out slower than they arrive.
// g++ -std=c++17 -o /tmp/test_pace tools/test_pace.cpp && /tmp/test_pace
#include "../esphome/nspanel_custom_pace.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

using nspanel_custom::SendWindow;

#define CHECK(x) \
  if (!(x)) { \
    printf("failed: %s (line %d)\n", #x, __LINE__); \
    exit(1); \
  }

struct Display {
  std::deque<size_t> buffer;
  size_t bytes{0}, most{0}, unanswered{0};
  double work_ms{0};
  const double command_ms;
  explicit Display(double ms) : command_ms(ms) {}
  void receive(size_t size) {
    buffer.push_back(size);
    bytes += size;
    unanswered++;
    most = std::max(most, bytes);
  }
  void tick() {
    for (work_ms += 1; !buffer.empty() && work_ms >= command_ms; work_ms -= command_ms) {
      bytes -= buffer.front();
      buffer.pop_front();
      unanswered--;
    }
    if (buffer.empty()) work_ms = 0;
  }
};

// `max_wait_ms` 5 and a limit of 12 commands: how 0.11.0 did it
static size_t most_bytes(double command_ms, const std::vector<size_t> &commands, bool old) {
  Display d(command_ms);
  SendWindow w;
  for (size_t size : commands) {
    if (old) {
      for (int i = 0; i < 5 && d.unanswered > 12; i++) d.tick();
    } else {
      int waited = 0;
      for (; !w.fits(size, d.unanswered); waited++) d.tick();
      CHECK(waited < 500);
      w.sent(size);
    }
    d.receive(size);
  }
  return d.most;
}

int main() {
  std::vector<size_t> page;
  for (int i = 0; i < 200; i++) page.push_back(i % 5 == 0 ? 110 : 26);  // long texts among colours and shapes
  CHECK(most_bytes(8, page, true) > 1024);  // the overflow on the test panel
  for (double ms : {0.2, 1.0, 5.0, 8.0, 30.0}) CHECK(most_bytes(ms, page, false) <= SendWindow::LIMIT);

  SendWindow w;
  for (int i = 0; i < 40; i++) w.sent(30);
  CHECK(!w.fits(30, 40));
  w.give_up(40);         // answers lost: do not wait for them again
  CHECK(w.fits(30, 40));
  for (int i = 0; i < 30; i++) w.sent(30);
  CHECK(!w.fits(30, 70));  // new ones still count
  CHECK(w.fits(30, 0));    // ESPHome dropped the old ones
  CHECK(!w.fits(30, 40));  // and from then on everything counts again
  CHECK(w.fits(2000, 0));  // a command that never fits still goes when nothing is waiting
  puts("ok");
}
