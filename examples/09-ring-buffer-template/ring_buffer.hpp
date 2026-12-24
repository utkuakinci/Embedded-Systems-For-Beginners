// A fixed-size ring buffer for any element type and any power-of-two size.
//
//   RingBuffer<uint8_t, 64>   64 bytes, for example received UART characters
//   RingBuffer<uint16_t, 16>  16 ADC readings
//
// The size is a template parameter, so the array is part of the object: no heap,
// and the compiler checks the size at compile time.
//
// One side may push and the other side pop at the same time, for example an
// interrupt handler and the main loop: each index is written by only one side.

#ifndef RING_BUFFER_HPP
#define RING_BUFFER_HPP

#include <stddef.h>

template <typename T, size_t N>
class RingBuffer
{
    static_assert(N >= 2U, "RingBuffer needs room for at least 2 elements");
    static_assert((N & (N - 1U)) == 0U, "RingBuffer size must be a power of two");

public:
    // Adds a value. Returns false if the buffer is full.
    bool push(const T& value)
    {
        const size_t head = head_;
        const size_t next = (head + 1U) & mask;
        if (next == tail_)
        {
            return false;
        }
        buffer_[head] = value;
        __asm volatile ("" ::: "memory");      // store the value before the index says it's there
        head_ = next;
        return true;
    }

    // Takes the oldest value out. Returns false if the buffer is empty.
    bool pop(T& value)
    {
        const size_t tail = tail_;
        if (tail == head_)
        {
            return false;
        }
        value = buffer_[tail];
        __asm volatile ("" ::: "memory");      // read the value before the slot is given back
        tail_ = (tail + 1U) & mask;
        return true;
    }

    bool   isEmpty() const { return head_ == tail_; }
    size_t size()    const { return (head_ - tail_) & mask; }

    // One slot always stays free, so that "full" and "empty" look different.
    static constexpr size_t capacity() { return N - 1U; }

private:
    static constexpr size_t mask = N - 1U;     // "& mask" is "% N" for a power of two

    T               buffer_[N];                // not cleared: a slot is always written before it is read
    volatile size_t head_ = 0U;                // written only by push()
    volatile size_t tail_ = 0U;                // written only by pop()
};

#endif
