# include "../../context/x-contents.hpp"
# include "../../context/processor.hpp"
# include "../../queries/builder.hpp"
# include "../../queries/parser.hpp"
# include "../../src/queries/field-set.hpp"
# include "../../indexer/dynamic-contents.hpp"
# include <DeliriX/DOM-dump.hpp>
# include <mtc/test-it-easy.hpp>

using namespace structo;

static  auto  _W( const char* s ) -> mtc::widestr
  {  return codepages::mbcstowide( codepages::codepage_utf8, s );  }

static  auto  MakeStats( const std::initializer_list<std::pair<const char*, double>>& init ) -> mtc::zmap
{
  auto  ts = mtc::zmap();

  for ( auto& term: init )
    ts.set_zmap( _W( term.first ), { { "range", term.second } } );
  return { { "terms-range-map", ts } };
}

static  context::FieldManager fieldMan;

auto  CreateMiniIndex( const context::Processor& lp, const std::initializer_list<DeliriX::Text>& docs ) -> mtc::api<IContentsIndex>
{
  auto  ct = indexer::dynamic::Index().Create();
  auto  id = 0;

  for ( auto& doc: docs )
  {
    auto  ucText = DeliriX::Text();
      CopyUtf16( &ucText, doc );
    auto  ucBody = context::Image();

    lp.SetMarkup(
    lp.Lemmatize(
    lp.WordBreak( ucBody, ucText ) ), ucText );

    ct->SetEntity( mtc::strprintf( "doc-%u", id++ ),
      GetMiniContents( ucBody.GetLemmas(), ucBody.GetMarkup(), fieldMan ) );
  }
  return ct;
}

TestItEasy::RegisterFunc  test_mini_queries( []()
{
  TEST_CASE( "queries/mini" )
  {
    auto  lp = context::Processor();
    auto  xx = CreateMiniIndex( lp, {
      { { "title", {
            "Сказ про радугу",
            "/",
            "Rainbow tales" } },
        { "body", {
            "Как однажды Жак Звонарь",
            "Городской сломал фонарь" } },
        "Очень старый фонарь" },

      { { "title", { "старый добрый Фонарь Диогена" } } },

      { "городской сумасшедший" } } );

    SECTION( "mini query may be created from it's structured representation" )
    {
      mtc::api<queries::IQuery> query;
      queries::Abstract         abstr;

      SECTION( "* invalid query causes std::invalid_argument" )
      {
        REQUIRE_EXCEPTION( query = queries::BuildMiniQuery( xx, lp, {} ), std::invalid_argument );
      }
      SECTION( "* for non-collection term the query is empty" )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "Платон" ) ) ) )
          REQUIRE( query == nullptr );
      }
      SECTION( "* existing term produces a query" )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "Городской" ) ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 )
            && REQUIRE( (abstr = query->GetTuples( 1 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );

          if ( REQUIRE( query->SearchDoc( 2 ) == 3 )
            && REQUIRE( (abstr = query->GetTuples( 3 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );
        }
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "фонарь" ), {} ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 )
            && REQUIRE( (abstr = query->GetTuples( 1 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );

          if ( REQUIRE( query->SearchDoc( 2 ) == 2 )
            && REQUIRE( (abstr = query->GetTuples( 2 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );
        }
      }
      SECTION( "* wildcard produces a complex query " )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "с*й" ), {} ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 )
            && REQUIRE( (abstr = query->GetTuples( 1 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );
          if ( REQUIRE( query->SearchDoc( 2 ) == 2 )
            && REQUIRE( (abstr = query->GetTuples( 2 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );
          if ( REQUIRE( query->SearchDoc( 3 ) == 3 )
            && REQUIRE( (abstr = query->GetTuples( 3 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );
        }
      }
      SECTION( "* && query finds entities with both words" )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "городской && фонарь" ), {} ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 )
            && REQUIRE( (abstr = query->GetTuples( 1 )).size() == 1 ) )
               REQUIRE( abstr.front().spread.IsTF() );
        }
      }
      SECTION( "* || query finds entities with any word" )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "городской || фонарь" ), {} ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) )
            REQUIRE( query->GetTuples( 1 ).size() == 1 );

          if ( REQUIRE( query->SearchDoc( 2 ) == 2 ) )
            REQUIRE( query->GetTuples( 2 ).size() == 1 );

          if ( REQUIRE( query->SearchDoc( 3 ) == 3 ) )
            REQUIRE( query->GetTuples( 3 ).size() == 1 );
        }
      }
      SECTION( "* 'quote' query produces same result as strict '&&' query" )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "\"старый фонарь\"" ), {} ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) )
           REQUIRE( query->GetTuples( 1 ).size() == 1 );

          if ( REQUIRE( query->SearchDoc( 2 ) == 2 ) )
           REQUIRE( query->GetTuples( 2 ).size() == 1 );
        }
      }
      SECTION( "* fuzzy query searches best entries using query quorum" )
      {
        if ( REQUIRE_NOTHROW( query = queries::BuildMiniQuery( xx, lp, queries::ParseQuery( "городской фонарь" ), MakeStats( { { "городской", 0.7 }, { "фонарь", 0.05 } } ) ) )
          && REQUIRE( query != nullptr ) )
        {
          if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) )
            REQUIRE( query->GetTuples( 1 ).size() == 1 );
          if ( REQUIRE( query->SearchDoc( 2 ) == 3 ) )
            REQUIRE( query->GetTuples( 3 ).size() == 1 );
        }
      }
    }
  }
} );
