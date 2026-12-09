# if !defined( __structo_src_queries_decompressor_hpp__ )
# define __structo_src_queries_decompressor_hpp__
# include "../../queries.hpp"

namespace structo {
namespace queries {

  struct Limits
  {
    unsigned  uLower = 0;
    unsigned  uUpper = (unsigned)-1;
  };

  struct Pos final
  {
    struct Any
    {
      bool operator()( unsigned ) const {  return true;  }
    };

    struct Min
    {
      unsigned  min;

      bool operator()( unsigned pos ) const {  return pos >= min;  }
    };

    struct Max
    {
      unsigned  max;

      bool operator()( unsigned pos ) const {  return pos <= max;  }
    };
  };

  struct  BmStat
  {
    uint16_t  format;
    uint16_t  occurs;
  };

  struct PosFid
  {
    uint32_t    pos;   // position or unsigned(-1) for TF element
    union
    {
      uint8_t   fid;
      BmStat    bms;
    };
  };

 /*
  * Специализация ::FetchFrom( S*, T& )
  */
  inline const char* Fetch( const char* s, unsigned& t ) noexcept
  {
    auto  bvalue = uint8_t(*s++);
    auto  result = unsigned(bvalue & 0x7f);

    if ( (bvalue & 0x80) == 0 )
      return t = result, s;

    result |= unsigned((bvalue = uint8_t(*s++)) & 0x7f) << 7;

    if ( (bvalue & 0x80) == 0 )
      return t = result, s;

    result |= unsigned((bvalue = uint8_t(*s++)) & 0x7f) << 14;

    if ( (bvalue & 0x80) == 0 )
      return t = result, s;

    result |= unsigned((bvalue = uint8_t(*s++)) & 0x7f) << 21;

    if ( (bvalue & 0x80) == 0 )
      return t = result, s;

    result |= unsigned((bvalue = uint8_t(*s++)) & 0x7f) << 28;

    return t = result, s;
  }

  auto  UnpackTfArray( mtc::span<PosFid> output, std::string_view source ) -> std::pair<PosFid*, const char*>
  {
    unsigned  fcount;
    uint16_t  ftprev = 0;
    auto      srcptr = source.data();
    auto      outptr = output.data();
    auto      outend = output.size() + outptr;

    for ( srcptr = ::FetchFrom( srcptr, fcount ), fcount >>= 2; fcount > 0 && outptr < outend; ++outptr, --fcount )
    {
      srcptr = ::FetchFrom( ::FetchFrom( srcptr, outptr->bms.format ), outptr->bms.occurs );
        outptr->pos = unsigned(-1);
        outptr->bms.format = ftprev = outptr->bms.format + ftprev + 1;
        outptr->bms.occurs += 1;
    }
    return { outptr, srcptr };
  }

 /*
  * RerankTfArray( HitRange&... )
  *
  * Вычисляет BM25-фактор для термина исходя из последовательности полей и частот.
  *
  * Предполагается, что функция ranker() для каждой пары (field, count) возвращает
  * значение IDF * w(field) * count / doc_size == IDF * w(field) * TF.
  */
  template <class RankField>
  auto  RerankTfArray( Abstract::HitRange& output,
    const std::string_view& source, const RankField& ranker, unsigned id ) -> const char*
  {
    unsigned  fcount;
    uint16_t  ftprev = 0;
    auto      srcptr = source.data();
    auto      flfreq = double(0);

    for ( srcptr = ::FetchFrom( srcptr, fcount ), fcount >>= 2; fcount > 0; --fcount )
    {
      uint16_t format;
      uint16_t occurs;

      srcptr = ::FetchFrom( ::FetchFrom( srcptr,
        format ),
        occurs );
      flfreq += ranker( nullptr, ftprev = ftprev + format + 1, occurs + 1 );
    }

    return MakeEntrySet( output, { unsigned(-1), id }, flfreq ), srcptr;
  }

  template <class MinPos, class MaxPos>
  auto  UnpackWordPos( mtc::span<PosFid> output,
    const std::string_view& source, MinPos minpos, MaxPos maxpos ) -> size_t
  {
    auto  srcptr( source.data() );
    auto  srcend( source.data() + source.size() );
    auto  outptr = output.data();
    auto  outend = output.size() + outptr;
    auto  bflags = *srcptr;

  // check if has bm25 factors; extract stats
    if ( (bflags & 0x01) != 0 )
      std::tie( outptr, srcptr ) = UnpackTfArray( output, source );
    else ++srcptr;

  // decompress least fields if present
    for ( auto uEntry = 0U; srcptr < srcend && outptr != outend && maxpos( uEntry ); ++uEntry )
    {
      unsigned  uOrder;

      srcptr = Fetch( srcptr, uOrder );

      if ( minpos( (uEntry = (uOrder += uEntry) ) ) )
        *outptr++ = { uEntry, 0xff };
    }

    return outptr - output.data();
  }

  template <class MinPos, class MaxPos>
  auto  UnpackWordFid( mtc::span<PosFid>  output,
    const std::string_view& source, MinPos minpos, MaxPos maxpos ) -> unsigned
  {
    auto      srcptr( source.data() );
    auto      srcend( source.data() + source.size() );
    auto      outptr = output.data();
    auto      outend = output.size() + outptr;
    auto      bflags = *srcptr;
    uint32_t  uentry;
    uint32_t  uindex;
    uint8_t   getFid;

  // check if has bm25 factors; extract stats
    if ( (bflags & 0x01) != 0 )
      std::tie( outptr, srcptr ) = UnpackTfArray( output, source );

    if ( srcptr >= srcend )
      return outptr - output.data();

    if ( (bflags & 0x02) != 0 )
    {
      if ( (bflags & 0x01) == 0 )
      {
        srcptr = ::FetchFrom( ::FetchFrom( srcptr, getFid ), uentry );
          getFid >>= 2;
      } else srcptr = ::FetchFrom( ::FetchFrom( srcptr, uentry ), getFid );

      for ( ; srcptr < srcend && outptr != outend && maxpos( uentry ); uentry += 1 + uindex )
      {
        if ( minpos( uentry ) )
          *outptr++ = { uentry, getFid };
        srcptr = ::FetchFrom( srcptr, uindex );
      }
    }
      else
    {
      srcptr = ::FetchFrom( ::FetchFrom( srcptr, uentry ), getFid );

      for ( ; srcptr < srcend && outptr != outend && maxpos( uentry ); uentry += 1 + uindex )
      {
        if ( minpos( uentry ) )
          *outptr++ = { uentry, getFid };
        srcptr = ::FetchFrom( ::FetchFrom( srcptr, uindex ), getFid );
      }
    }

    return outptr - output.data();
  }

  template <class RankEntry, class MinPos, class MaxPos>
  auto  UnpackWordPos( mtc::span<Abstract::HitRange> output,
    const std::string_view& source, const RankEntry& ranker, MinPos minpos, MaxPos maxpos, unsigned id ) -> unsigned
  {
    auto  srcptr( source.data() );
    auto  srcend( source.size() + srcptr );
    auto  outptr = output.data();
    auto  outend = output.size() + outptr;
    auto  bflags = *srcptr;

  // check if has bm25 factors; extract stats
    if ( (bflags & 0x01) != 0 )
    {
      srcptr = RerankTfArray( *outptr, source, ranker, id );
        outptr += outptr->weight > 0.0 ? 1 : 0;
    } else ++srcptr;

  // decompress least entries
    for ( auto uentry = 0U; srcptr < srcend && outptr != outend && maxpos( uentry ); ++uentry )
    {
      unsigned  uindex;
      double    weight;

      srcptr = Fetch( srcptr, uindex );

      if ( minpos( uentry ) && (weight = ranker( uentry += uindex, 0xff )) > 0 )
        MakeEntrySet( *outptr++, { uentry, id }, weight );
    }

    return outptr - output.data();
  }

  template <class RankEntry, class MinPos, class MaxPos>
  auto  UnpackWordFid( mtc::span<Abstract::HitRange> output,
    const std::string_view& source, const RankEntry& ranker, MinPos minpos, MaxPos maxpos, unsigned id ) -> unsigned
  {
    auto      srcptr( source.data() );
    auto      srcend( source.size() + srcptr );
    auto      outptr = output.data();
    auto      outend = output.size() + outptr;
    auto      bflags = *srcptr;
    uint32_t  uentry;
    uint32_t  uindex;
    uint8_t   getFid;
    double    weight;

  // check if has bm25 factors; extract stats
    if ( (bflags & 0x01) != 0 )
    {
      srcptr = RerankTfArray( *outptr, source, ranker, id );
        outptr += outptr->weight > 0.0 ? 1 : 0;

      if ( srcptr >= srcend )
        return outptr - output.data();
    }

    if ( (bflags & 0x02) != 0 )
    {
      if ( (bflags & 0x01) == 0 )
      {
        srcptr = ::FetchFrom( ::FetchFrom( srcptr, getFid ), uentry );
          getFid >>= 2;
      } else srcptr = ::FetchFrom( ::FetchFrom( srcptr, uentry ), getFid );

      for ( ; outptr != outend && maxpos( uentry ); uentry += 1 + uindex )
      {
        if ( minpos( uentry ) && (weight = ranker( uentry, getFid )) > 0 )
          MakeEntrySet( *outptr++, { uentry, getFid }, weight );

        if ( srcptr < srcend )  srcptr = ::FetchFrom( srcptr, uindex );
          else break;
      }
    }
      else
    {
      srcptr = ::FetchFrom( ::FetchFrom( srcptr, uentry ), getFid );

      for ( ; outptr != outend && maxpos( uentry ); uentry += 1 + uindex )
      {
        if ( minpos( uentry ) && (weight = ranker( uentry, getFid )) > 0 )
          MakeEntrySet( *outptr++, { uentry, getFid }, weight );

        if ( srcptr < srcend )  srcptr = ::FetchFrom( ::FetchFrom( srcptr, uindex ), getFid );
          else break;
      }
    }

    return outptr - output.data();
  }

  template <size_t N>
  auto  UnpackWordPos(
    unsigned  (&output)[N], const std::string_view& source, const Limits& limits ) -> unsigned
  {
    if ( limits.uLower != 0 )
    {
      return limits.uUpper != (unsigned)-1 ?
        UnpackWordPos( output, N, source, Pos::Min{ limits.uLower }, Pos::Max{ limits.uUpper } ) :
        UnpackWordPos( output, N, source, Pos::Min{ limits.uLower }, Pos::Any{} );
    }
    return limits.uUpper != (unsigned)-1 ?
      UnpackWordPos( output, N, source, Pos::Any{}, Pos::Max{ limits.uUpper } ) :
      UnpackWordPos( output, N, source, Pos::Any{}, Pos::Any{} );
  }

  template <size_t N>
  auto  UnpackWordPos(
    PosFid  (&output)[N], const std::string_view& source, const Limits& limits ) -> unsigned
  {
    if ( limits.uLower != 0 )
    {
      return limits.uUpper != (unsigned)-1 ?
        UnpackWordPos( { output, N }, source, Pos::Min{ limits.uLower }, Pos::Max{ limits.uUpper } ) :
        UnpackWordPos( { output, N }, source, Pos::Min{ limits.uLower }, Pos::Any{} );
    }
    return limits.uUpper != (unsigned)-1 ?
      UnpackWordPos( { output, N }, source, Pos::Any{}, Pos::Max{ limits.uUpper } ) :
      UnpackWordPos( { output, N }, source, Pos::Any{}, Pos::Any{} );
  }

  template <size_t N, class RankEntry>
  auto  UnpackWordPos(
    Abstract::HitRange (&output)[N], const std::string_view& source, const RankEntry& ranker, const Limits& limits, unsigned id ) -> unsigned
  {
    if ( limits.uLower != 0 )
    {
      return limits.uUpper != (unsigned)-1 ?
        UnpackWordPos( { output, N }, source, ranker, Pos::Min{ limits.uLower }, Pos::Max{ limits.uUpper }, id ) :
        UnpackWordPos( { output, N }, source, ranker, Pos::Min{ limits.uLower }, Pos::Any{}, id );
    }
    return limits.uUpper != (unsigned)-1 ?
      UnpackWordPos( { output, N }, source, ranker, Pos::Any{}, Pos::Max{ limits.uUpper }, id ) :
      UnpackWordPos( { output, N }, source, ranker, Pos::Any{}, Pos::Any{}, id );
  }

  inline
  auto  UnpackWordFid( mtc::span<PosFid> output,
    const std::string_view& source, const Limits& limits ) -> unsigned
  {
    if ( limits.uLower != 0 )
    {
      return limits.uUpper != (unsigned)-1 ?
        UnpackWordFid( output, source, Pos::Min{ limits.uLower }, Pos::Max{ limits.uUpper } ) :
        UnpackWordFid( output, source, Pos::Min{ limits.uLower }, Pos::Any{} );
    }
    return limits.uUpper != (unsigned)-1 ?
      UnpackWordFid( output, source, Pos::Any{}, Pos::Max{ limits.uUpper } ) :
      UnpackWordFid( output, source, Pos::Any{}, Pos::Any{} );
  }

  template <size_t N>
  auto  UnpackWordFid(
    PosFid  (&output)[N], const std::string_view& source, const Limits& limits ) -> unsigned
  {
    return UnpackWordFid( { output, N }, source, limits );
  }

  template <class RankEntry>
  auto  UnpackWordFid( mtc::span<Abstract::HitRange> output,
    const std::string_view& source, const RankEntry& ranker, const Limits& limits, unsigned id ) -> unsigned
  {
    if ( limits.uLower != 0 )
    {
      return limits.uUpper != (unsigned)-1 ?
        UnpackWordFid( output, source, ranker, Pos::Min{ limits.uLower }, Pos::Max{ limits.uUpper }, id ) :
        UnpackWordFid( output, source, ranker, Pos::Min{ limits.uLower }, Pos::Any{}, id );
    }
    return limits.uUpper != (unsigned)-1 ?
      UnpackWordFid( output, source, ranker, Pos::Any{}, Pos::Max{ limits.uUpper }, id ) :
      UnpackWordFid( output, source, ranker, Pos::Any{}, Pos::Any{}, id );
  }

  template <size_t N, class RankEntry>
  auto  UnpackWordFid(
    Abstract::HitRange (&output)[N], const std::string_view& source, const RankEntry& ranker, const Limits& limits, unsigned id ) -> unsigned
  {
    return UnpackWordFid( { output, N }, source, ranker, limits, id );
  }

}}

# endif   // !__structo_src_queries_decompressor_hpp__
