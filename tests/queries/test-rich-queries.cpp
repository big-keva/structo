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

auto  CreateRichIndex( const context::Processor& lp, const std::initializer_list<DeliriX::Text>& docs ) -> mtc::api<IContentsIndex>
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

//    ucBody.Serialize( dump_as::Json( dump_as::MakeOutput( stdout ) ) );
    ct->SetEntity( mtc::strprintf( "doc-%u", id++ ),
      GetRichContents( ucBody.GetLemmas(), ucBody.GetMarkup(), fieldMan ) );
  }
  return ct;
}

TestItEasy::RegisterFunc  test_rich_queries( []()
{
  TEST_CASE( "queries/rich" )
  {
    auto  lp = context::Processor();
    auto  xx = CreateRichIndex( lp, {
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

    auto  BuildRichQuery = [&]( const char* query, const mtc::zmap& tstat = {} ) -> mtc::api<queries::IQuery>
      {
        return queries::BuildRichQuery( queries::ParseQuery( query ), tstat, xx, lp, fieldMan );
      };

    SECTION( "field sets arythmetics intersect and join fields" )
    {
      auto  f1 = queries::FieldSet{ 1, 3, 2, 5, 4 };
      auto  f2 = queries::FieldSet{ 5, 2, 7, 6, 8 };

      SECTION( "it may be intersected" )
      {
        REQUIRE( (f1 & f2) == queries::FieldSet{ 2, 5 } );
      }
      SECTION( "it may be joined" )
      {
        REQUIRE( (f1 | f2) == queries::FieldSet{ 1, 2, 3, 4, 5, 6, 7, 8 } );
      }
    }
    SECTION( "rich query may be created from it's structured representation" )
    {
      mtc::api<queries::IQuery> query;
      queries::Abstract         abstr;

      SECTION( "* invalid query causes std::invalid_argument" )
      {
        REQUIRE_EXCEPTION( query = queries::BuildRichQuery( {}, {}, xx, lp, fieldMan ), std::invalid_argument );
      }
      SECTION( "* for non-collection term the query is empty" )
      {
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "Платон" ) ) )
          REQUIRE( query == nullptr );
      }
      SECTION( "* existing term produces a query" )
      {
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "Городской" ) ) && REQUIRE( query != nullptr ) )
        {
          SECTION( "entities are found with positions" )
          {
            if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) )
            {
              abstr = query->GetTuples( 1 );

              if ( REQUIRE( abstr.size() == 1 ) && REQUIRE( abstr.front().spread.IsTF() == false ) )
              {
                if ( REQUIRE( abstr.front().limits.uMin == 10 )
                  && REQUIRE( abstr.front().limits.uMax == 10 ) )
                {
                  REQUIRE( abstr.front().spread.size() == 1U );
                  REQUIRE( abstr.front().spread.pbeg->offset == 10 );
                }
              }
            }
            if ( REQUIRE( query->SearchDoc( 2 ) == 3 ) )
            {
              abstr = query->GetTuples( 3 );

              if ( REQUIRE( abstr.size() == 1U ) && REQUIRE( abstr.front().spread.IsTF() == false ) )
              {
                if ( REQUIRE( abstr.front().limits.uMin == 0 )
                  && REQUIRE( abstr.front().limits.uMax == 0 ) )
                {
                  REQUIRE( abstr.front().spread.size() == 1U );
                  REQUIRE( abstr.front().spread.pbeg->offset == 0 );
                }
              }
            }
          }
        }
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "фонарь" ) ) && REQUIRE( query != nullptr ) )
        {
          SECTION( "entities are found with positions" )
          {
            if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 1 ) ) )
            {
              if ( REQUIRE( abstr.size() == 2U ) )
              {
                REQUIRE( abstr[0].limits.uMin == 12 );
                REQUIRE( abstr[1].limits.uMin == 15 );
              }
            }
            if ( REQUIRE( query->SearchDoc( 2 ) == 2 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 2 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
              {
                REQUIRE( abstr[0].limits.uMin == 2 );

                if ( REQUIRE( abstr[0].spread.size() == 1U ) )
                  REQUIRE( abstr[0].spread.pbeg->offset == 2 );
              }
            }
          }
        }
      }
      SECTION( "* && query finds entities with both words" )
      {
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "городской && фонарь" ) ) && REQUIRE( query != nullptr ) )
        {
          SECTION( "entities are found with positions" )
          {
            if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 1 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
              {
                if ( REQUIRE( abstr.front().limits.uMin == 10 ) )
                  REQUIRE( abstr.front().limits.uMax == 12 );
                if ( REQUIRE( abstr.front().spread.size() == 2U ) )
                {
                  REQUIRE( abstr.front().spread.pbeg[0].offset == 10 );
                  REQUIRE( abstr.front().spread.pbeg[1].offset == 12 );
                }
              }
            }
          }
        }
      }
      SECTION( "* || query finds entities with any word" )
      {
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "городской || фонарь" ) ) && REQUIRE( query != nullptr ) )
        {
          SECTION( "entities are found with positions" )
          {
            if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 1 ) ) )
            {
              if ( REQUIRE( abstr.size() == 3U ) )
              {
                REQUIRE( abstr[0].limits.uMin == 10 );
                REQUIRE( abstr[1].limits.uMin == 12 );
                REQUIRE( abstr[2].limits.uMin == 15 );
              }
            }
            if ( REQUIRE( query->SearchDoc( 2 ) == 2 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 2 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
                REQUIRE( abstr.front().limits.uMin == 2 );
            }
            if ( REQUIRE( query->SearchDoc( 3 ) == 3 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 3 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
                 REQUIRE( abstr.front().limits.uMin == 0 );
            }
          }
        }
      }
      SECTION( "* 'quote' query matches exact phrase" )
      {
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "\"старый фонарь\"" ) ) && REQUIRE( query != nullptr ) )
        {
          SECTION( "entities are found with positions" )
          {
            if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 1 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
              {
                REQUIRE( abstr.front().limits.uMin == 14 );
                REQUIRE( abstr.front().limits.uMax == 15 );
                REQUIRE( abstr.front().spread.size() == 2U );
              }
            }
            if ( REQUIRE( query->SearchDoc( 2 ) == 2 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 2 ) ) )
            {
              REQUIRE( abstr.empty() );
            }
          }
        }
      }
      SECTION( "* fuzzy query searches best entries using query quorum" )
      {
        if ( REQUIRE_NOTHROW( query = BuildRichQuery( "городской фонарь", MakeStats( {
          { "городской", 0.7 }, { "фонарь", 0.05 } } ) ) ) && REQUIRE( query != nullptr ) )
        {
          SECTION( "entities are found with positions" )
          {
            if ( REQUIRE( query->SearchDoc( 1 ) == 1 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 1 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
              {
                REQUIRE( abstr.front().limits.uMin == 10 );
                REQUIRE( abstr.front().limits.uMax == 12 );
                REQUIRE( abstr.front().spread.size() == 2U );
              }
            }
            if ( REQUIRE( query->SearchDoc( 2 ) == 3 ) && REQUIRE_NOTHROW( abstr = query->GetTuples( 3 ) ) )
            {
              if ( REQUIRE( abstr.size() == 1U ) )
              {
                REQUIRE( abstr.front().limits.uMin == 0 );
                REQUIRE( abstr.front().limits.uMax == 0 );
                REQUIRE( abstr.front().spread.size() == 1U );
              }
            }
          }
        }
      }
    }
  }
} );
