# include "contents-list.hpp"
# include "override-entities.hpp"

namespace structo {
namespace indexer {

  // ContentsList implementation

  ContentsList::ContentsList( const std::vector<mtc::api<IContentsList>>& list, const Iface* parent ):
    parentObject( parent )
  {
    for ( auto& next: list )
      contentsList.push_back( next );

    for ( auto& next: contentsList )
      if ( next.Curr().size() != 0 )
        if ( currentValue == nullptr || next.Curr() < *currentValue )
          currentValue = &next.Curr();
  }

  auto  ContentsList::Curr() -> std::string
  {
    return currentValue != nullptr ? *currentValue : std::string();
  }

  auto  ContentsList::Next() -> std::string
  {
    if ( currentValue != nullptr )
    {
      const std::string*  minValue = nullptr;

      for ( auto& next: contentsList )
      {
        if ( currentValue == &next.Curr() || *currentValue == next.Curr() )
          next.Next();
        if ( next.Curr().size() != 0 )
          if ( minValue == nullptr || next.Curr() < *minValue )
            minValue = &next.Curr();
      }
      currentValue = minValue;
    }
    return currentValue != nullptr ? *currentValue : std::string();
  }

}}
