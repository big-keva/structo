# if !defined( __structo_src_queries_query_tools_hpp__ )
# define __structo_src_queries_query_tools_hpp__
# include <mtc/zmap.h>

namespace structo {
namespace queries {

  class Operator
  {
    std::string       command;
    const mtc::zval&  zparams;

  public:
    Operator( const mtc::zmap::key&, const mtc::zval& );
    Operator( const Operator& ) = default;

    auto  GetCmdStr() const -> const char*;
    auto  GetStruct() const -> const mtc::zmap&;
    auto  GetVector() const -> const mtc::array_zval&;

  template <class T>
    bool  operator != ( T t ) const {  return !(*this == t);  }
    bool  operator == ( const char* ) const;
  };

  auto  GetOperator( const mtc::zval& ) -> Operator;
  auto  GetWordText( const mtc::zmap& ) -> mtc::widestr;
  auto  GetArgOrder( const mtc::zmap& ) -> unsigned;

}}

# endif   // !__structo_src_queries_query_tools_hpp__
