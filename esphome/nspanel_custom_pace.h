#pragma once
// How much is on its way to the display. No ESPHome in here: tools/test_pace.cpp runs it on a computer.

#include <cstddef>
#include <cstdint>
#include <deque>

namespace nspanel_custom {

// The display keeps commands it has not carried out in a buffer of 1024 bytes, and loses all of them when that
// overflows. It answers every finished command, so what is unanswered is what may still be in there.
class SendWindow {
 public:
  static constexpr size_t LIMIT = 768;         // the rest is for commands that ESPHome sends itself
  static constexpr size_t OTHER_COMMAND = 32;  // size taken for a command we did not measure

  // May a command of `size` bytes go now? `unanswered`: commands sent and not answered.
  bool fits(size_t size, size_t unanswered) {
    if (unanswered < this->lost_) this->lost_ = unanswered;  // ESPHome gave up on them
    unanswered -= this->lost_;
    if (unanswered == 0) return true;
    size_t bytes = size;
    for (size_t i = 0; i < unanswered; i++) {
      bytes += i < this->sizes_.size() ? this->sizes_[i] : OTHER_COMMAND;
      if (bytes > LIMIT) return false;
    }
    return true;
  }
  void sent(size_t size) {
    this->sizes_.push_front(size);
    if (this->sizes_.size() > LIMIT / 8) this->sizes_.pop_back();
  }
  // No answer for a long time (display restarted, buffer overflowed): stop waiting for these.
  void give_up(size_t unanswered) { this->lost_ = unanswered; }

 protected:
  std::deque<uint16_t> sizes_;  // of the last commands, newest first
  size_t lost_{0};
};

}  // namespace nspanel_custom
