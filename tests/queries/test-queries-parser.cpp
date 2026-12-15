# include "../../queries/parser.hpp"
# include <mtc/test-it-easy.hpp>
# include <mtc/json.h>

using namespace structo;

template <> inline
std::string*  Serialize( std::string* out, const void* p, size_t l )
{
  return out->append( { (const char*)p, l } ), out;
}

auto  AsJson( const mtc::zval& zv ) -> std::string
{
  std::string out;

  return std::move( *mtc::json::Print( &out, zv ) );
}

TestItEasy::RegisterFunc  test_parser( []()
{
  TEST_CASE( "context/queries/parser" )
  {
    SECTION( "simple word produces simple word" )
    {
      REQUIRE( AsJson( queries::ParseQuery( "a" ) ) == R"({"word":{"term":0,"text":"a"}})" );
    }
    SECTION( "query parser is stable to multiple braces" )
    {
      REQUIRE( queries::ParseQuery( "((abc))" ) == queries::ParseQuery( "abc" ) );

      SECTION( "... and causes exception on non-closed braces" )
      {  REQUIRE_EXCEPTION( queries::ParseQuery( "((abc)" ), queries::ParseError );  }
    }
    SECTION( "it breaks sequences to subsequences with operators" )
    {
      REQUIRE( AsJson( queries::ParseQuery( "a && b & c" ) ) ==
        R"({"&&":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"b"}},{"word":{"term":2,"text":"c"}}]})" );

      SECTION( "operators priority is used" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "a & b | c !d" ) ) ==
          R"({"!":[{"||":[{"&&":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"b"}}]},{"word":{"term":2,"text":"c"}}]},{"word":{"term":3,"text":"d"}}]})" );
      }
    }
    SECTION( "sequences are treated as 'find nearest match'" )
    {
      REQUIRE( AsJson( queries::ParseQuery( "a b c" ) ) ==
        R"({"fuzzy":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"b"}},{"word":{"term":2,"text":"c"}}]})" );
      REQUIRE( AsJson( queries::ParseQuery( "a (b & c) d" ) ) ==
        R"({"fuzzy":[{"word":{"term":0,"text":"a"}},{"&&":[{"word":{"term":1,"text":"b"}},{"word":{"term":2,"text":"c"}}]},{"word":{"term":3,"text":"d"}}]})" );
    }
    SECTION( "quoted phrases are treated as phrases" )
    {
      SECTION( "double quote means exact match" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "\"a b\"" ) ) ==
          R"({"quote":[{"word":{"term":0,"text":"a"}},{"word":{"term":0,"text":"b"}}]})" );
      }
      SECTION( "single quote means exact sequence" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "'a b'" ) ) ==
          R"({"order":[{"word":{"term":0,"text":"a"}},{"word":{"term":0,"text":"b"}}]})" );
      }
    }
    SECTION( "functions add limitations" )
    {
      SECTION( "functions have NAME(PARAMS) format" )
      {
        REQUIRE_EXCEPTION( queries::ParseQuery( "ctx(5, a" ), queries::ParseError );
      }
      SECTION( "context may be limited" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "ctx(5, a b c)" ) ) ==
          R"({"limit":{"context":5,"query":{"fuzzy":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"b"}},{"word":{"term":2,"text":"c"}}]}}})" );
        REQUIRE( AsJson( queries::ParseQuery( "ctx(5, a)" ) ) ==
          R"({"limit":{"context":5,"query":{"word":{"term":0,"text":"a"}}}})" );

        SECTION( "any value except unsigned integer causes exception" )
        {
          REQUIRE_EXCEPTION( queries::ParseQuery( "ctx(me)" ), queries::ParseError );
          REQUIRE_EXCEPTION( queries::ParseQuery( "ctx(5m)" ), queries::ParseError );
        }
        SECTION( "context limitation has to have comma and expression" )
        {
          REQUIRE_EXCEPTION( queries::ParseQuery( "ctx(5 a b c)" ), queries::ParseError );
        }
      }
      SECTION( "fields may be limited to value or set of values" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "cover(title, a b)" ) ) ==
          R"({"cover":{"field":"title","query":{"fuzzy":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"b"}}]}}})" );
        REQUIRE( AsJson( queries::ParseQuery( "match(title+body, a b)" ) ) ==
          R"({"match":{"field":["body","title"],"query":{"fuzzy":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"b"}}]}}})" );
      }
    }
    SECTION( "wildcard operations" )
    {
      SECTION( "* and ? are treated as wildcards" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "a*" ) ) ==
          R"({"wildcard":{"term":0,"text":"a*"}})" );
        REQUIRE( AsJson( queries::ParseQuery( "a* ?*b" ) ) ==
          R"({"fuzzy":[{"wildcard":{"term":0,"text":"a*"}},{"wildcard":{"term":1,"text":"?*b"}}]})" );
      }
      SECTION( "* and ? escaped by \\ are treated as regular characters" )
      {
        REQUIRE( AsJson( queries::ParseQuery( "a\\*" ) ) ==
          R"({"fuzzy":[{"word":{"term":0,"text":"a"}},{"word":{"term":1,"text":"*"}}]})" );
        REQUIRE( AsJson( queries::ParseQuery( "a* \\?*b" ) ) ==
          R"({"fuzzy":[{"wildcard":{"term":0,"text":"a*"}},{"word":{"term":1,"text":"?"}},{"wildcard":{"term":2,"text":"*b"}}]})" );
      }
    }
  }
} );
