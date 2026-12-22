// The copy of a chunk's vertices into the vertex ring (gx_gl.cpp), the largest single cost of the render thread on the
// Shield Tablet's K1: about 5 MB a picture at 1.1 GB/s with memcpy (port/docs/shield-k1/findings.md, sections 15, 22).
// A second thread takes pieces of the same copy: 0.69 instead of 0.55 GB/s in the heavy view of r11b at low clocks
// (a NEON loop with the source fetched ahead and whole 64-byte lines written: 0.56, no gain, removed).
// Run returns only when every byte is written: the GPU may read the vertices from the first draw on.
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>
#ifdef __ANDROID__
#include <pthread.h>
#endif

namespace re4gx {

class RingCopier {
public:
  static constexpr std::size_t kPiece = 64 << 10;

  RingCopier() = default;
  RingCopier(const RingCopier &) = delete;
  RingCopier &operator=(const RingCopier &) = delete;
  ~RingCopier() {
    if (!helper.joinable())
      return;
    {
      std::lock_guard<std::mutex> lock(m);
      quit = true;
    }
    wake.notify_one();
    helper.join();
  }

  void Run(void *to, const void *from, std::size_t n, bool shared) {
    dst = static_cast<std::uint8_t *>(to);
    src = static_cast<const std::uint8_t *>(from);
    size = n;
    if (!shared || n < 4 * kPiece) {
      Copy(0, n);
      return;
    }
    if (!helper.joinable())
      helper = std::thread([this] { Help(); });
    next.store(0, std::memory_order_relaxed);
    {
      std::lock_guard<std::mutex> lock(m);
      open = true;
    }
    wake.notify_one();
    Pieces();  // (a helper that wakes late finds less or nothing left: never slower than alone but for the wake-up)
    std::unique_lock<std::mutex> lock(m);
    open = false;
    done.wait(lock, [this] { return !busy; });
  }

private:
  void Copy(std::size_t at, std::size_t n) {
    std::memcpy(dst + at, src + at, n);
  }
  void Pieces() {
    for (std::size_t at; (at = next.fetch_add(kPiece, std::memory_order_relaxed)) < size;)
      Copy(at, std::min(kPiece, size - at));
  }
  void Help() {
#ifdef __ANDROID__
    pthread_setname_np(pthread_self(), "re4-gx-copy");
#endif
    std::unique_lock<std::mutex> lock(m);
    for (;;) {
      wake.wait(lock, [this] { return open || quit; });
      if (quit)
        return;
      open = false;  // (once a copy)
      busy = true;
      lock.unlock();
      Pieces();
#if defined(__arm__)
      __asm__ __volatile__("dsb" ::: "memory");  // this core's writes out before the render thread's draws
#elif defined(__aarch64__)
      __asm__ __volatile__("dsb sy" ::: "memory");
#endif
      lock.lock();
      busy = false;
      done.notify_one();
    }
  }

  std::uint8_t *dst = nullptr;
  const std::uint8_t *src = nullptr;
  std::size_t size = 0;
  std::atomic<std::size_t> next{0};
  std::mutex m;
  std::condition_variable wake, done;
  bool open = false, busy = false, quit = false;  // under m
  std::thread helper;
};

}  // namespace re4gx
