# include "../../queries.hpp"

namespace structo {
namespace queries {

  auto  GetPositions( const Abstract& abstr ) -> Abstract
  {
    auto  output = abstr;

    while ( output.pbeg != output.pend && output.pbeg->limits.uMin == unsigned(-1) )
      ++output.pbeg;

    return output;
  }

  auto  MakeAbstract( mtc::Arena& memory, const std::initializer_list<Abstract::HitRange>& entset ) -> Abstract
  {
    auto      entryBuf = memory.get_allocator<Abstract::HitRange>().allocate(entset.size() );
    Abstract  abstract{ entryBuf, entryBuf + entset.size() };

    for ( auto& next: entset )
      new( entryBuf++ ) Abstract::HitRange(next );

    return abstract;
  }

  auto  MakeEntrySet( mtc::Arena& memory, const std::initializer_list<Abstract::HitPoint>& posset, double weight ) -> Abstract::HitRange
  {
    auto  entryPtr = memory.get_allocator<Abstract::HitPoint>().allocate(posset.size() );
    auto  entrySet = Abstract::HitRange();

    entrySet.limits = { unsigned(-1), 0U };
    entrySet.weight = weight;
    entrySet.spread = { entryPtr, entryPtr + posset.size() };

    for ( auto& pos: posset )
    {
      entrySet.limits.uMin = std::min( entrySet.limits.uMin, pos.offset );
      entrySet.limits.uMax = std::max( entrySet.limits.uMax, pos.offset );
      *entryPtr++ = pos;
    }
    return entrySet;
  }

  auto  MakeEntrySet( mtc::Arena& memory, const std::initializer_list<unsigned>& posset, double weight ) -> Abstract::HitRange
  {
    auto  entryPtr = memory.get_allocator<Abstract::HitPoint>().allocate(posset.size() );
    auto  entrySet = Abstract::HitRange();

    entrySet.limits = { unsigned(-1), 0U };
    entrySet.weight = weight;
    entrySet.spread = { entryPtr, entryPtr + posset.size() };

    for ( auto& pos: posset )
    {
      entrySet.limits.uMin = std::min( entrySet.limits.uMin, pos );
      entrySet.limits.uMax = std::max( entrySet.limits.uMax, pos );
      *entryPtr++ = { pos, 0 };
    }
    return entrySet;
  }

}}
