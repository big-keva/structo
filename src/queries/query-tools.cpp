# include "query-tools.hpp"
# include <moonycode/codes.h>
# include <stdexcept>

namespace structo {
namespace queries {

  // Operator implementation

  Operator::Operator( const mtc::zmap::key& cmd, const mtc::zval& var ):
    command( cmd ),
    zparams( var )  {}

  auto  Operator::GetCmdStr() const -> const char*
  {
    return command.c_str();
  }

  auto  Operator::GetStruct() const -> const mtc::zmap&
  {
    if ( zparams.get_type() != mtc::zval::z_zmap )
      throw std::invalid_argument( "operator value has to point to structure" );
    return *zparams.get_zmap();
  }

  auto  Operator::GetVector() const -> const mtc::array_zval&
  {
    if ( zparams.get_type() != mtc::zval::z_array_zval )
      throw std::invalid_argument( "operator value has to point to array" );
    return *zparams.get_array_zval();
  }

  bool  Operator::operator == ( const char* str ) const
  {
    return command == str;
  }

  //

  auto  GetOperator( const mtc::zval& query ) -> Operator
  {
    switch ( query.get_type() )
    {
      case mtc::zval::z_charstr:
      case mtc::zval::z_widestr:
        return { "word", query };
      case mtc::zval::z_zmap:
      {
        auto& zmap = *query.get_zmap();
        auto  pbeg = zmap.begin();
        auto  xend = zmap.begin();

        if ( pbeg == zmap.end() )
          throw std::invalid_argument( "invalid (empty) query passed" );
        if ( ++xend != zmap.end() )
          throw std::invalid_argument( "query has more than one root entry" );
        if ( !pbeg->first.is_charstr() )
          throw std::invalid_argument( "query operator key has to be string" );
        return { pbeg->first.to_charstr(), pbeg->second };
      }
      default:
        throw std::invalid_argument( "invalid query type" );
    }
  }

  auto  GetWordText( const mtc::zmap& word ) -> mtc::widestr
  {
    auto  pvalue = word.get( "text" );

    if ( pvalue == nullptr )
      throw std::invalid_argument( "invalid word/wildcard query format" );
    switch ( pvalue->get_type() )
    {
      case mtc::zval::z_charstr:
        return codepages::mbcstowide( codepages::codepage_utf8, *pvalue->get_charstr() );
      case mtc::zval::z_widestr:
        return *pvalue->get_widestr();
      default:
        throw std::invalid_argument( "unexpected word/wilcard 'text' field type" );
    }
  }

  auto  GetArgOrder( const mtc::zmap& word ) -> unsigned
  {
    auto  pvalue = word.get( "term" );

    if ( pvalue == nullptr )
      throw std::invalid_argument( "invalid word/wildcard query format" );
    return pvalue->cast_to_word32( 0 );
  }

}}