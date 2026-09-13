# if !defined( STRUCTO_SRC_INDEXER_CONTENTS_LIST_HPP_ )
# define STRUCTO_SRC_INDEXER_CONTENTS_LIST_HPP_
# include "../../contents.hpp"
# include "dynamic-bitmap.hpp"

namespace structo {
namespace indexer {

  class ContentsList final: public IContentsIndex::IContentsList
  {
    implement_lifetime_control

    ContentsList( const std::vector<mtc::api<IContentsList>>&, const Iface* );

  public:
    auto  Curr() -> std::string override;
    auto  Next() -> std::string override;

  protected:
    struct Iterator: protected mtc::api<IContentsList>
    {
      using api::api;

      std::string contentsItem;

      Iterator( const api& list ): api( list ), contentsItem( list->Curr() )  {}

    public:
      auto  Curr() -> const std::string&  {  return contentsItem;  }
      auto  Next() -> const std::string&  {  return contentsItem = ptr()->Next();  }
    };

    mtc::api<const Iface> parentObject;
    std::vector<Iterator> contentsList;
    const std::string*    currentValue = nullptr;

  };

}}

# endif   // !STRUCTO_SRC_INDEXER_CONTENTS_LIST_HPP_
