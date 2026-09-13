# if !defined( STRUCTO_SRC_INDEXER_PAUSE_HPP_ )
# define STRUCTO_SRC_INDEXER_PAUSE_HPP_

# if defined(__x86_64__) || defined(_M_X64)
#   include <immintrin.h>
#   define PLATFORM_PAUSE() _mm_pause()
# elif defined(__arm__) || defined(__aarch64__)
#   define PLATFORM_PAUSE() __asm__ __volatile__("yield" ::: "memory")
# else
#   define PLATFORM_PAUSE() std::this_thread::yield()
# endif

# endif // !STRUCTO_SRC_INDEXER_PAUSE_HPP_
