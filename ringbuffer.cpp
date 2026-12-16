// Lab 4: Lock-free SPSC ring buffer (Single Producer, Single Consumer)
// Build:  clang++ -std=c++20 -O2 -pthread ringbuffer.cpp -o ringbuffer   (macOS)
//         g++     -std=c++20 -O2 -pthread ringbuffer.cpp -o ringbuffer   (Linux)
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <thread>

template <typename T, std::size_t N>
class SpscRing {
    static_assert(N >= 2 && (N & (N - 1)) == 0, "N must be a power of two");
public:
    // Called ONLY by the producer. Returns false if full.
    bool push(const T& v) noexcept {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        if (head - tail == N) return false;              // full
        buf_[head & (N - 1)] = v;                        // 1. write the data
        head_.store(head + 1, std::memory_order_release); // 2. only then publish it
        return true;
    }
    // Called ONLY by the consumer.
    std::optional<T> pop() noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t head = head_.load(std::memory_order_acquire);
        if (head == tail) return std::nullopt;            // empty
        T v = buf_[tail & (N - 1)];
        tail_.store(tail + 1, std::memory_order_release);
        return v;
    }
private:
    std::array<T, N> buf_{};
    alignas(64) std::atomic<std::size_t> head_{0};  // own cache line: no false sharing
    alignas(64) std::atomic<std::size_t> tail_{0};
};

int main() {
    constexpr std::uint32_t kCount = 5'000'000;
    SpscRing<std::uint32_t, 1024> ring;
    std::uint64_t sum = 0, fullCount = 0;
    bool orderOk = true;

    std::thread producer([&] {
        for (std::uint32_t i = 1; i <= kCount; ++i)
            while (!ring.push(i)) { ++fullCount; }   // busy-wait if full
    });
    std::thread consumer([&] {
        std::uint32_t expected = 1;
        while (expected <= kCount) {
            if (auto v = ring.pop()) {
                if (*v != expected) orderOk = false;
                sum += *v; ++expected;
            }
        }
    });
    producer.join(); consumer.join();

    const std::uint64_t want = std::uint64_t(kCount) * (kCount + 1) / 2;
    std::printf("Sum %s (%llu), order %s, producer had to wait %llu times\n",
                sum == want ? "OK" : "WRONG", (unsigned long long)sum,
                orderOk ? "OK" : "WRONG", (unsigned long long)fullCount);
    return (sum == want && orderOk) ? 0 : 1;
}
