# include "../../context/processor.hpp"

namespace structo {
namespace context {

  using ITextView = DeliriX::ITextView;

  auto  Processor::WordBreak( const ITextView& input, const FieldHandler* fdset ) const -> Image
  {
    Image   image;

    return std::move( WordBreak( image, input, fdset ) );
  }

  auto  Processor::MakeImage( const ITextView& input, const FieldHandler* fdset ) const -> Image
  {
    Image   image;

    return std::move( MakeImage( image, input, fdset ) );
  }

  auto  Processor::Lemmatize( const mtc::widestr& str ) const -> std::vector<Lexeme>
  {
    std::vector<Lexeme> lexbuf;

    return std::move( Lemmatize( lexbuf, str ) );
  }

  auto  Processor::Lemmatize( const mtc::widestr& str, const as_wildcard_t& ) const -> std::vector<Lexeme>
  {
    auto  lexbuf = std::vector<Lexeme>();

    // get wildcards with language modules in dictionary mode
    for ( auto& lang: languages )
      lang.module->Wildcards( InsertTerms( lexbuf, lang.langId ).ptr(), 0, str );

    return lexbuf;
  }

  auto  Processor::Wildcards( wide_string_view str ) const -> std::vector<mtc::widestr>
  {
    return { mtc::widestr( str ) + u'*' };
  }

  auto  Processor::AddModule( unsigned langId, const mtc::api<ILemmatizer>& module ) -> Processor&
  {
    languages.push_back( { langId, module } );
    return *this;
  }

  auto  Processor::Initialize( const mtc::span<const std::pair<unsigned, const mtc::api<ILemmatizer>>>& init ) ->Processor&
  {
    for ( auto& next: init )
      languages.push_back( { next.first, next.second } );
    return *this;
  }

  void  Processor::MapMarkup( mtc::span<MarkupTag> markup, const mtc::span<const TextToken>&  tokens ) const
  {
    auto  fwdFmt = std::vector<MarkupTag*>();
    auto  bckFmt = std::vector<MarkupTag*>();

    // create formats indices
    for ( auto beg = markup.begin(); beg != markup.end(); ++beg )
    {
      fwdFmt.push_back( beg );
      bckFmt.push_back( beg );
    }
    std::sort( bckFmt.begin(), bckFmt.end(), []( MarkupTag* a, MarkupTag* b )
      {  return a->uUpper < b->uUpper;  } );

    // open and close the items
    auto  fwdtop = fwdFmt.begin();
    auto  bcktop = bckFmt.begin();

    for ( uint32_t windex = 0; windex != uint32_t(tokens.size()); ++windex )
    {
      auto& rfword = tokens[windex];
      auto  uLower = rfword.offset;
      auto  uUpper = windex < tokens.size() - 1 ? tokens[windex + 1].offset : rfword.offset + rfword.length;

      while ( fwdtop != fwdFmt.end() && (*fwdtop)->uLower <= uLower ) (*fwdtop++)->uLower = windex;
      while ( bcktop != bckFmt.end() && (*bcktop)->uUpper <  uUpper ) (*bcktop++)->uUpper = windex;
    }
    while ( fwdtop != fwdFmt.end() )
      (*fwdtop++)->uLower = uint32_t(tokens.size()) - 1;
    while ( bcktop != bckFmt.end() )
      (*bcktop++)->uUpper = uint32_t(tokens.size()) - 1;
  }

  auto  Processor::Normalize( DeliriX::Text& wtext, const DeliriX::ITextView& input ) const -> const DeliriX::ITextView*
  {
    auto    texts = input.GetBlocks();
    bool    useCp = false;

    // check if image is utf16
    for ( auto it = texts.begin(); !useCp && it != texts.end(); ++it )
      useCp = it->GetWideStr().data() == nullptr;

    // if need normalization, create alternate document text
    if ( !useCp )
      return &input;

    return CopyUtf16( &wtext, input ), &wtext;
  }

}}
