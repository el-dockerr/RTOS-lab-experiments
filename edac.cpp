// Lab 6: Radiation vs. software - Hamming SECDED and Triple Modular Redundancy (TMR)
// Build: clang++ -std=c++20 -O2 -Wall edac.cpp -o edac
#include <bit>
#include <cstdint>
#include <cstdio>
#include <random>

// Hamming(7,4) + overall parity = SECDED(8,4):
// Single Error Correction, Double Error Detection. Real on-board memories use the same principle
// with wider words, e.g. 32 data bits + 7 check bits.
// Bit positions 1..7 (classic), bit 0 = overall parity. Data bits at positions 3,5,6,7.
std::uint8_t encode(std::uint8_t nibble) {
    const int d1 = (nibble >> 0) & 1, d2 = (nibble >> 1) & 1, d3 = (nibble >> 2) & 1, d4 = (nibble >> 3) & 1;
    const int p1 = d1 ^ d2 ^ d4;     // covers positions 1,3,5,7
    const int p2 = d1 ^ d3 ^ d4;     // covers positions 2,3,6,7
    const int p4 = d2 ^ d3 ^ d4;     // covers positions 4,5,6,7
    std::uint8_t cw = static_cast<std::uint8_t>((p1 << 1) | (p2 << 2) | (d1 << 3) | (p4 << 4) | (d2 << 5) | (d3 << 6) | (d4 << 7));
    const int overall = std::popcount(static_cast<unsigned>(cw)) & 1;
    return static_cast<std::uint8_t>(cw | overall);   // bit 0 makes the overall parity even
}

enum class Result { Clean, Corrected, DoubleError };

Result decode(std::uint8_t cw, std::uint8_t& nibble) {
    auto bit = [&](int pos) { return (cw >> pos) & 1; };
    const int s1 = bit(1) ^ bit(3) ^ bit(5) ^ bit(7);
    const int s2 = bit(2) ^ bit(3) ^ bit(6) ^ bit(7);
    const int s4 = bit(4) ^ bit(5) ^ bit(6) ^ bit(7);
    const int syndrome = s1 | (s2 << 1) | (s4 << 2);        // points to the corrupted position
    const int parityOk = (std::popcount(static_cast<unsigned>(cw)) & 1) == 0;
    Result r = Result::Clean;
    if (syndrome != 0 && parityOk) return Result::DoubleError;           // 2 bits corrupted: detect only
    if (syndrome != 0) { cw ^= static_cast<std::uint8_t>(1u << syndrome); r = Result::Corrected; }
    else if (!parityOk) { cw ^= 1u; r = Result::Corrected; }             // only the parity bit flipped
    nibble = static_cast<std::uint8_t>(((cw >> 3) & 1) | (((cw >> 5) & 1) << 1) | (((cw >> 6) & 1) << 2) | (((cw >> 7) & 1) << 3));
    return r;
}

// TMR: store three copies, bitwise majority vote
std::uint32_t vote(std::uint32_t a, std::uint32_t b, std::uint32_t c) { return (a & b) | (a & c) | (b & c); }

int main() {
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> nib(0, 15), pos(0, 7);
    int ok1 = 0, ok2 = 0;
    constexpr int kTrials = 100000;
    for (int i = 0; i < kTrials; ++i) {
        const auto d = static_cast<std::uint8_t>(nib(rng));
        std::uint8_t out = 0;
        // One bit flip -> must be corrected
        if (decode(encode(d) ^ static_cast<std::uint8_t>(1u << pos(rng)), out) == Result::Corrected && out == d) ++ok1;
        // Two different bit flips -> must be detected as a double error
        int a = pos(rng), b; do { b = pos(rng); } while (b == a);
        if (decode(encode(d) ^ static_cast<std::uint8_t>((1u << a) | (1u << b)), out) == Result::DoubleError) ++ok2;
    }
    std::printf("SECDED: single errors corrected:  %d / %d\n", ok1, kTrials);
    std::printf("SECDED: double errors detected:   %d / %d\n", ok2, kTrials);

    const std::uint32_t value = 0xCAFEBABE;
    std::uint32_t c1 = value, c2 = value ^ 0x00010000u, c3 = value;   // copy 2 was hit
    std::printf("TMR: copies %08X %08X %08X -> majority %08X (%s)\n", c1, c2, c3, vote(c1, c2, c3),
                vote(c1, c2, c3) == value ? "correct" : "wrong");
    return 0;
}
