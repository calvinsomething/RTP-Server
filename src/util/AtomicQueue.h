#include <atomic>
#include <cmath>
#include <cstdlib>
#include <type_traits>

template <typename T, size_t N, typename Enable = void> struct Data;

template <typename T, size_t N> struct Data<T, N, std::enable_if_t<(sizeof(T) * N <= 64), void>>
{
    T mem[N];
};

template <typename T, size_t N> struct Data<T, N, std::enable_if_t<(sizeof(T) * N > 64), void>>
{
    Data()
    {
        mem = new T[N];
    }

    ~Data()
    {
        delete[] mem;
    }

    T *mem;
};

template <typename T, size_t N> class AtomicQueue
{
  public:
    T pop()
    {
        size_t current_index = i.load();
        T &t = data[current_index];

        i = (current_index + 1) % N;

        return t;
    }

    // push returns false if the buffer is already at capacity
    bool push(T t)
    {
        size_t current_length = len.load();

        if (current_length < N)
        {
            data[(i.load() + current_length) % N] = t;

            while (!len.compare_exchange_strong(current_length, current_length + 1) && current_length < N)
            {
            }

            return true;
        }

        return false;
    }

  private:
    std::atomic<size_t> i, len;

    Data<T, N> data;
};
