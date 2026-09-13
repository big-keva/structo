# if !defined( __structo_src_indexer_dynamic_chains_ringbuffer_hxx__ )
# define __structo_src_indexer_dynamic_chains_ringbuffer_hxx__
# include "pause.hpp"
# include <mtc/ptr.h>
# include <cstddef>
# include <atomic>
# include <thread>

namespace structo {
namespace indexer {
namespace dynamic {

  template <class T, size_t N>
  class RingBuffer
  {
    static_assert( (N & (N - 1)) == 0, "RingBuffer size has to be power of two!" );

    struct alignas(64) AtomicValue
    {
      T                   value;
      std::atomic<size_t> steps;
    };

    using AtomicPlace = std::atomic<size_t>;

    alignas(64) AtomicValue   buffer[N];
    alignas(64) AtomicPlace   putPos{0};
    alignas(64) AtomicPlace   getPos{0};

  public:
    RingBuffer()
    {
      for ( size_t i = 0; i != N; ++i )
        buffer[i].steps.store( i, std::memory_order_relaxed );
    }
    void  Put( T t )
    {
      size_t  putIdx;

    // захватить слот
      for ( int nloops = 0; ; nloops = Pause( nloops ) )
      {
      // если есть место...
        if ( (putIdx = putPos.load( std::memory_order_acquire )) - getPos.load( std::memory_order_acquire ) >= N )
          continue;
        if ( putPos.compare_exchange_weak( putIdx, putIdx + 1, std::memory_order_release, std::memory_order_relaxed ) )
          break;
      }

      auto& toCell = buffer[putIdx & (N - 1)];

      for ( int nloops = 0; toCell.steps.load( std::memory_order_acquire ) != putIdx; nloops = Pause( nloops ) )
        (void)NULL;

      toCell.value = std::move( t );
      toCell.steps.store( putIdx + 1, std::memory_order_release );
    }
    bool  Get( T& tvalue )
    {
      auto  getIdx = getPos.load( std::memory_order_acquire );
      auto& atCell = buffer[getIdx & (N - 1)];

    // check if has any data
      if ( getIdx == putPos.load( std::memory_order_acquire ) )
        return false;

    // check if has filled data
      if ( atCell.steps.load( std::memory_order_acquire ) != getIdx + 1 )
        return false;

      tvalue = std::move( atCell.value );
        atCell.steps.store( getIdx + N, std::memory_order_release );

      return getPos.store( getIdx + 1, std::memory_order_release ), true;
    }
  protected:
    int   Pause( int nloops )
    {
      if ( nloops < 64 )
      {
        PLATFORM_PAUSE();
        return nloops + 1;
      }

      if ( nloops < 512 )
      {
        for ( int i = 0; i < (nloops >> 1); ++i )
          PLATFORM_PAUSE();
        return nloops + 1;
      }

      std::this_thread::sleep_for( std::chrono::microseconds(1) );
      return 64;
    }
  };

}}}

# endif   // !__structo_src_indexer_dynamic_chains_ringbuffer_hxx__
