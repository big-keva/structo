# if !defined( __structo_enquote_quotations_hpp__ )
# define __structo_enquote_quotations_hpp__
# include "DeliriX/text-API.hpp"
# include "../fields.hpp"
# include "../queries.hpp"
# include "../context/text-image.hpp"
# include "../context/ranker-tag.hpp"
# include <functional>

namespace structo {
namespace enquote {

  using QuotesFunc = std::function<void( DeliriX::IText*,
    mtc::span<const context::TextToken>,
    mtc::span<const context::RankerTag>, const queries::Abstract& )>;

  class QuoteMachine
  {
    class common_settings;
    class quoter_function;

  public:
    QuoteMachine( const FieldHandler& );
    QuoteMachine( const QuoteMachine& ) = default;

  public:
    auto  SetLabels( const char* open, const char* close ) -> QuoteMachine&;
    auto  SetIndent( const FieldOptions::indentation& ) -> QuoteMachine&;

  public:
    auto  Structured() -> QuotesFunc;
    auto  TextSource() -> QuotesFunc;

  protected:
    std::shared_ptr<common_settings>  settings;

  };

}}

# endif   // !__structo_enquote_quotations_hpp__
