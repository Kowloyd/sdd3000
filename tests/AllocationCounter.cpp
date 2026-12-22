#include <atomic>
#include <cstdlib>
#include <new>

// Kept in its own file so the compiler sees matching replacements everywhere else.
std::atomic<long> allocations { 0 };

void* operator new (std::size_t n)
{
    ++allocations;
    if (void* p = std::malloc (n != 0 ? n : 1))
        return p;
    throw std::bad_alloc();
}

void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
