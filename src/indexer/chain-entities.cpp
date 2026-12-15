# include "chain-entities.hpp"
# include "override-entities.hpp"

namespace structo {
namespace indexer {

  // ChainEntities implementation

  ChainEntities::ChainEntities( const Iface* pix ): holder( pix ), pblock( blocks.begin() )
  {
  }

  void  ChainEntities::AddBlock( const BlockEntry& block, const to_head_t& )
  {
    if ( blocks.empty() )
      bktype = block.entSet->Type();

    blocks.insert( blocks.begin(), block );
      pblock = blocks.begin();
    ncount += block.entSet->Size();
  }

  void  ChainEntities::AddBlock( const BlockEntry& block, const to_tail_t& )
  {
    if ( blocks.empty() )
      bktype = block.entSet->Type();

    blocks.emplace_back( block );
      pblock = blocks.begin();
    ncount += block.entSet->Size();
  }

  auto  ChainEntities::Find( uint32_t ix ) -> Reference
  {
    for ( auto  getRef = Reference(); pblock != blocks.end(); ++pblock )
    {
      if ( ix < pblock->uLower )
        ix = pblock->uLower;

      while ( pblock != blocks.end() && pblock->uUpper < ix )
        ++pblock;

      if ( pblock == blocks.end() )
        break;

      if ( (getRef = pblock->entSet->Find( ix - pblock->uLower + 1 )).uEntity != (uint32_t)-1 )
        return getRef.uEntity += pblock->uLower - 1, getRef;
    }
    return { uint32_t(-1), {} };
  }

  auto  ChainEntities::Last() const -> uint32_t
  {
    return blocks.size() != 0 ? blocks.back().uLower + blocks.back().entSet->Last() : 0;
  }

  auto  ChainEntities::Copy( const Bounds& bounds ) const -> mtc::api<IEntities>
  {
    auto  newent = mtc::api( new ChainEntities( holder ) );

    newent->bktype = bktype;

  // add blocks with non-empty Entities after copying
    for ( auto& block: blocks )
      if ( block.uLower <= bounds.uUpper
        && block.uUpper >= bounds.uLower )
      {
        auto  blcopy = BlockEntry{
          block.uLower,
          block.uUpper,
          block.entSet->Copy( { bounds.uLower - block.uLower + 1, bounds.uUpper - block.uLower + 1 } ) };

        if ( blcopy.entSet != nullptr )
          newent->AddBlock( blcopy, to_tail );
    }

    return newent->blocks.size() != 0 ? newent.ptr() : nullptr;
  }

}}
