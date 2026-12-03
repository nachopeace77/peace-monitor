// Peace Monitor - Peace Audio inc.
// Lock-free single-producer / single-consumer stereo sample FIFO
// (audio thread -> GUI thread) for the spectrum analyzer, tonal balance and vectorscope.
#pragma once

#include <atomic>
#include <vector>

namespace pm
{
class StereoSampleFifo
{
public:
    explicit StereoSampleFifo (int capacityPow2 = 1 << 15)
        : capacity (capacityPow2), mask ((unsigned) (capacityPow2 - 1)),
          left ((size_t) capacityPow2), right ((size_t) capacityPow2) {}

    /** Audio thread. Drops samples if the GUI is not reading (editor closed). */
    void push (const float* l, const float* r, int n) noexcept
    {
        const auto w = writeIndex.load (std::memory_order_relaxed);
        const auto rd = readIndex.load (std::memory_order_acquire);
        const int free = capacity - (int) (w - rd);
        if (n > free) n = free;
        for (int i = 0; i < n; ++i)
        {
            const auto idx = (size_t) ((w + (unsigned) i) & mask);
            left[idx] = l[i];
            right[idx] = r[i];
        }
        writeIndex.store (w + (unsigned) n, std::memory_order_release);
    }

    /** GUI thread. Returns the number of frames read. */
    int pop (float* l, float* r, int maxFrames) noexcept
    {
        const auto rd = readIndex.load (std::memory_order_relaxed);
        const auto w = writeIndex.load (std::memory_order_acquire);
        int n = (int) (w - rd);
        if (n > maxFrames) n = maxFrames;
        for (int i = 0; i < n; ++i)
        {
            const auto idx = (size_t) ((rd + (unsigned) i) & mask);
            l[i] = left[idx];
            r[i] = right[idx];
        }
        readIndex.store (rd + (unsigned) n, std::memory_order_release);
        return n;
    }

private:
    const int capacity;
    const unsigned mask;
    std::vector<float> left, right;
    std::atomic<unsigned> writeIndex { 0 }, readIndex { 0 };
};
} // namespace pm
