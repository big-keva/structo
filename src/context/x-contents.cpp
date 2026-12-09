# include "../../context/x-contents.hpp"
# include "../../context/pack-format.hpp"
# include "../../compat.hpp"
# include <mtc/arbitrarymap.h>
# include <mtc/arena.hpp>
# include <fnmatch.h>

namespace structo {
namespace context {

  class StubFields: public FieldHandler
  {
    auto  Add( const std::string_view& ) ->             FieldOptions* override {  return nullptr;  }
    auto  Get( const std::string_view& ) const -> const FieldOptions* override {  return nullptr;  }
    auto  Get( unsigned                ) const -> const FieldOptions* override {  return nullptr;  }
  };

  static  StubFields stubFields;

  bool  KeyMatch( std::string_view pattern, std::string_view str );

  struct Contents::impl
  {
    std::vector<EntryView> entryViews;
  };

 /*
  * MiniImpl - просто факт присутствия лексемы в документе и его размерность.
  */
  struct MiniImpl: Contents::impl
  {
    mtc::arbitrarymap<size_t> keyMapping;
    char                      docSizeBuf[0x20];
  };

 /*
  * BM25Impl - количество появлений ключа в документе и размерность этого документа.
  */
  struct BM25Impl: public Contents::impl
  {
    struct CountRec
    {
      size_t  keypos;
      char    serial[8];
    };

    mtc::arbitrarymap<CountRec> keyMapping;
    char                        docSizeBuf[0x20];
  };

 /*
  * RichImpl - предельно подробная детализация вхождений, и форматирование вдогонку.
  */
  class RichImpl: public Contents::impl
  {
    friend  auto  GetRichContents(
      const mtc::span<const mtc::span<const Lexeme>>&,
      const mtc::span<const DeliriX::MarkupTag>&, FieldHandler& ) -> Contents;

    template <class Base, class T>
    using rebind = typename std::allocator_traits<Base>::template rebind_alloc<T>;

    struct EntryData;
    class  Positions;
    class  WordForms;

    struct LexemeRef
    {
      EntryData*        coord = nullptr;
      std::string_view  bm25f;
    };

    struct BM25Entry
    {
      LexemeRef*  entry;
      uint32_t    field;
    };

    using  KeyMapper = mtc::arbitrarymap<LexemeRef, mtc::Arena::allocator<char>>;

    const size_t bm25_limit;

  public:
    RichImpl( size_t max_bm25 ): bm25_limit( max_bm25 ),
      keyMapping( allocArena.Create<KeyMapper>() )  {}

    void  AddEntry( const Lexeme&, unsigned fmt, unsigned pos );
    void  SortBM25();

  protected:
    mtc::Arena  allocArena;
    KeyMapper*  keyMapping;
    BM25Entry*  bm25_items = nullptr;
    char*       bm25_store = nullptr;
    size_t      bm25_count = 0;

  };

 /*
  * RichContents::EntryData
  *
  * Абстрактное представление вхождений некоторого термина.
  */
  struct RichImpl::EntryData
  {
    virtual auto  Finish( std::string_view bm25 ) -> std::string_view = 0;
  };

 /*
  * RichContents::Positions
  *
  * Только позиции термина в документе.
  */
  class RichImpl::Positions: public EntryData
  {
    friend class RichImpl;

    struct EntryBlock
    {
      EntryBlock* next;
      char        buff[0x100 - 0x20];
      char*       pend = buff;

      size_t  GetSpace() const {  return std::end( buff ) - pend;  }
    };

    using allocator_type = rebind<mtc::Arena::allocator<char>, EntryBlock>;

    void  Insert( unsigned entry );
    auto  Finish( std::string_view bm25 ) -> std::string_view override;

  public:
    Positions( const mtc::Arena::allocator<char>& alloc ): allocEntries( alloc ) {}

  protected:
    allocator_type  allocEntries;
    EntryBlock*     entrySerials = nullptr;
    EntryBlock*     entryFilling = nullptr;
    unsigned        serialLength = 0;
    unsigned        lastPosition = 0;
  };

 /*
  * RichContents::WordForms
  *
  * Позиции термина и формы слова с возможной компрессией при сериализации.
  */
  class RichImpl::WordForms: public EntryData
  {
    friend class RichImpl;

    struct FormsEntry
    {
      unsigned  pos;
      uint8_t   fid;
    };
    enum: size_t
    {
      entry_size = sizeof(FormsEntry),
      block_size = 0x100,
      array_size = (block_size - 0x20) / entry_size
    };
    struct EntryBlock
    {
      EntryBlock* next;
      FormsEntry  buff[array_size];
      unsigned    size = 0;
    };

    using allocator_type = rebind<mtc::Arena::allocator<char>, EntryBlock>;

    auto  Finish( std::string_view bm25 ) -> std::string_view override;
    void  Insert( unsigned pos, uint8_t fid );

    template <size_t N, class Serialize>
    auto  ToBuff( FormsEntry (&)[N], char*, const EntryBlock*, const FormsEntry*, Serialize ) -> std::string_view;
    template <class Serialize>
    auto  ToBuff( mtc::span<char>,   char*, const EntryBlock*, const FormsEntry*, Serialize ) -> std::string_view;

  public:
    WordForms( const mtc::Arena::allocator<char>& alloc ): allocEntries( alloc ) {}

  protected:
    allocator_type  allocEntries;
    EntryBlock*     entrySerials = nullptr;
    EntryBlock*     entryFilling = nullptr;
    unsigned char   linearFormId = 0xff;
  };

  class ContentsView:
    public IContentsIndex,
    protected IContentsIndex::IContentsList
  {
    class Block final: public IEntities
    {
      implement_lifetime_stub

      const EntryView&  entryView;

    public:
      Block( const EntryView& view ):
        entryView( view ) {}
      auto  Copy( const structo::Bounds& = {} ) const -> mtc::api<IEntities>  {  return (IEntities*)this;  }
      auto  Find( uint32_t id ) -> Reference                                  {  return { id, entryView.val };  }
      auto  Last() const -> uint32_t                                          {  return 9;  }
      auto  Size() const -> uint32_t                                          {  return 10;  }
      auto  Type() const -> uint32_t                                          {  return entryView.bid;  }
    };

    implement_lifetime_stub

  public:
    ContentsView( const structo::context::Contents& cts ): contents( cts )
    {
      for ( auto& next: contents.get() )
        blockSet.emplace_back( next );
    }
    auto  GetEntity( EntityId ) const -> mtc::api<const IEntity> override {  throw std::logic_error( "not implemented" );  }
    auto  GetEntity( uint32_t ) const -> mtc::api<const IEntity> override {  throw std::logic_error( "not implemented" );  }
    bool  DelEntity( EntityId ) override                                  {  throw std::logic_error( "not implemented" );  }
    auto  SetEntity( EntityId, const mtc::span<const EntryView>&,
      const std::string_view&,
      const std::string_view& ) -> mtc::api<const IEntity> override       {  throw std::logic_error( "not implemented" );  }
    auto  SetExtras( EntityId,
      const std::string_view& ) -> mtc::api<const IEntity> override       {  throw std::logic_error( "not implemented" );  }
    auto  GetMaxIndex() const -> uint32_t override                        {  return 10;  }
    void  StashEntity( EntityId ) override                                {  throw std::logic_error( "not implemented" );  }
    auto  GetKeyBlock( const std::string_view& key ) const -> mtc::api<IEntities> override;
    auto  GetKeyStats( const std::string_view& key ) const -> BlockInfo override;
    auto  ListEntities( EntityId ) -> mtc::api<IEntitiesList> override    {  throw std::logic_error( "not implemented" );  }
    auto  ListEntities( uint32_t ) -> mtc::api<IEntitiesList> override    {  throw std::logic_error( "not implemented" );  }
    auto  ListContents( const std::string_view& templ ) -> mtc::api<IContentsIndex::IContentsList> override;
    auto  Commit() -> mtc::api<IStorage::ISerialized> override            {  throw std::logic_error( "not implemented" );  }
    auto  Reduce() -> mtc::api<IContentsIndex> override                   {  throw std::logic_error( "not implemented" );  }
    void  Remove() override                                               {  throw std::logic_error( "not implemented" );  }

  public:     // IContentsIndex::IContentsList overridables
    auto  Curr() -> std::string override;
    auto  Next() -> std::string override;

  protected:
    structo::context::Contents  contents;
    std::vector<Block>          blockSet;

  /* IContentsList implementation data
   * Так - можно, потому что этот ContentsView создаётся цитатром и не используется параллельно.
   * Более того, любые итераторы тоже реализуются один за другим и не пересекаются между собой
   * по времени жизни.
   */
    size_t                      blockPos = size_t(-1);
    std::string                 templStr;

  };

  static const char fmtKey[3] = { 'f', 'm', 't' };

  // Contents implementation

  auto  Contents::get() const -> mtc::span<const EntryView>
  {
    if ( contents != nullptr )
      return contents->entryViews;
    throw std::runtime_error( "uninitialized document contents" );
  }

  // helper functions

  bool  KeyMatch( std::string_view pattern, std::string_view str )
  {
    auto  patPtr = pattern.begin();
    auto  patEnd = pattern.end();
    auto  strPtr = str.begin();
    auto  strEnd = str.end();
    auto  patBck = (const char*)nullptr;
    auto  strBck = (const char*)nullptr;

    while ( strPtr < strEnd )
    {
      if ( patPtr < patEnd )
      {
        if ( *patPtr == '*' )
        {
          patBck = patPtr++;
          strBck = strPtr;
          continue;
        }

        if ( *patPtr == '?' )
        {
          for ( ++strPtr; strPtr < strEnd && (unsigned char)*strPtr >= 0x80 && (unsigned char)*strPtr <= 0xbf; ++strPtr )
            (void)NULL;
          ++patPtr;
            continue;
        }

        if ( *patPtr == *strPtr )
        {
          ++patPtr;
          ++strPtr;
          continue;
        }
      }

      if ( patBck != nullptr )
      {
        patPtr = patBck + 1;

        for ( ++strBck; strBck < strEnd && (unsigned char)*strBck >= 0x80 && (unsigned char)*strBck <= 0xbf; ++strBck )
          (void)NULL;

        strPtr = strBck;
      }
        else  // 4. Символы не совпали, и звезд до этого не было
      return false;
    }

  // Проверяем оставшиеся символы в шаблоне — они все обязаны быть звездами '*'
    while ( patPtr < patEnd && *patPtr == '*' )
      ++patPtr;

  // Если шаблон разобран полностью, значит соответствие найдено
    return patPtr == patEnd;
  }

  // GetMiniContents implementation

  auto  GetMiniContents(
    const mtc::span<const mtc::span<const Lexeme>>& lemm,
    const mtc::span<const DeliriX::MarkupTag>&, FieldHandler& ) -> Contents
  {
    auto  contents = Contents();
    auto  implMini = new MiniImpl();
    auto  foundKey = decltype(implMini->keyMapping)::iterator();

  // create contents object
    contents.contents = std::shared_ptr<Contents::impl>( implMini,
      []( Contents::impl* p ){  delete (MiniImpl*)p;  } );

  // list ll words
    for ( auto& next: lemm )
      for ( auto& term: next )
      {
        if ( (foundKey = implMini->keyMapping.find( term )) == implMini->keyMapping.end() )
        {
          foundKey = implMini->keyMapping.insert(
            { term, implMini->entryViews.size() } );
          implMini->entryViews.emplace_back(
            std::string_view( (const char*)foundKey->key.data(), foundKey->key.size() ),
            std::string_view(), 0 );
        }
      }

    // set doc stats
    implMini->entryViews.emplace_back(
      std::string_view( fmtKey, sizeof(fmtKey) ),
      std::string_view( implMini->docSizeBuf, ::Serialize( implMini->docSizeBuf,
        lemm.size() ) - implMini->docSizeBuf ), 99 );

    return contents;
  }

  // GetBM25Contents implementation

  auto  GetBM25Contents( const mtc::span<const mtc::span<const Lexeme>>& lemm,
    const mtc::span<const DeliriX::MarkupTag>&, FieldHandler& ) -> Contents
  {
    auto  contents = Contents();
    auto  implBM25 = new BM25Impl();
    auto  foundKey = decltype(implBM25->keyMapping)::iterator();

  // create contents object
    contents.contents = std::shared_ptr<Contents::impl>( implBM25,
      []( Contents::impl* p ){  delete (BM25Impl*)p;  } );

  // insert and count the lexemes
    for ( auto& next: lemm )
      for ( auto& term: next )
      {
        if ( (foundKey = implBM25->keyMapping.find( term )) == implBM25->keyMapping.end() )
        {
          foundKey = implBM25->keyMapping.insert( { term, { implBM25->entryViews.size(), {} } } );

          implBM25->entryViews.emplace_back(
            std::string_view( (const char*)foundKey->key.data(), foundKey->key.size() ),
            std::string_view( foundKey->value.serial ), 1 );
        }
          else
        ++implBM25->entryViews[foundKey->value.keypos].bid;
      }

  // serialize lexeme counters
    for ( auto& next: implBM25->entryViews )
    {
      auto  length = ::Serialize( (char*)next.val.data(), next.bid ) - next.val.data();

      next.val = std::string_view( next.val.data(), length );
      next.bid = 10;
    }

  // set doc stats
    implBM25->entryViews.emplace_back(
      std::string_view( fmtKey, sizeof(fmtKey) ),
      std::string_view( implBM25->docSizeBuf, ::Serialize( implBM25->docSizeBuf,
        lemm.size() ) - implBM25->docSizeBuf ), 99 );

    return contents;
  }

  // GetRichContents implementation

  auto  GetRichContents(
    const mtc::span<const mtc::span<const Lexeme>>& lemm,
    const mtc::span<const DeliriX::MarkupTag>&      mkup, FieldHandler& fman ) -> Contents
  {
    auto      contents = Contents();
    auto      tag_pack = formats::Pack( mkup, fman );
    auto      def_opts = fman.Get( "__default__" );
    auto      bmFormat = std::vector<uint32_t>();
    auto      iterator = RichImpl::KeyMapper::iterator();
    RichImpl* implRich;
    size_t    lexCount = 0;
    size_t    ccBuffer;

  // get lexeme count
    for ( auto& next: lemm )
      lexCount += next.size();

  // allocate RichImpl
    implRich = new RichImpl( lexCount );

  // create contents object
    contents.contents = std::shared_ptr<Contents::impl>( implRich,
      []( Contents::impl* p ){  delete (RichImpl*)p;  } );

  // set no_index && BM25 flags:
  //  -1 means 'no index'
  //   0 means 'positional field'
  //  !0 means bm25 field
  // if def_opts is defined, all the fields sre marked to be indexed as default field,
  // if not, than words are indexed as rich positional index
    if ( def_opts != nullptr )
    {
      if ( auto ixmode = def_opts->options & FieldOptions::ofIndexingMode; ixmode == 0 )
        bmFormat = std::vector<uint32_t>( lemm.size(), uint32_t(-1) );
      else
        bmFormat = std::vector<uint32_t>( lemm.size(), ixmode == FieldOptions::ofIndexingBM25 ? def_opts->id : 0 );
    }
      else
    bmFormat = std::vector<uint32_t>( lemm.size(), uint32_t(0) );

    for ( auto& next: mkup )
    {
      if ( auto pfinfo = fman.Get( next.tagKey ); pfinfo != nullptr )
      {
        switch ( pfinfo->options & FieldOptions::ofIndexingMode )
        {
          case 0:
            std::fill( bmFormat.begin() + next.uLower, bmFormat.begin() + next.uUpper + 1, uint32_t(-1) );
            break;
          case FieldOptions::ofIndexingBM25:
            std::fill( bmFormat.begin() + next.uLower, bmFormat.begin() + next.uUpper + 1, pfinfo->id );
            break;
          case FieldOptions::ofIndexingRich:
            std::fill( bmFormat.begin() + next.uLower, bmFormat.begin() + next.uUpper + 1, 0 );
            break;
          default:
            break;
        }
      }
    }

  // fill lemma elements with positions
    for ( unsigned i = 0; i != lemm.size(); ++i )
      if ( auto format = bmFormat.at( i ); format != uint32_t(-1) )
      {
        for ( auto& term: lemm[i] )
          implRich->AddEntry( term, format, i );
      }

  // check bm25 records if present
    implRich->SortBM25();

  // replace all the elements with their stored arrays
    for ( auto& next: implRich->entryViews )
    {
      auto& lexrec = *(RichImpl::LexemeRef*)next.val.data();
        next.val = lexrec.coord->Finish( lexrec.bm25f );
    }

  // store formats block
    iterator = implRich->keyMapping->insert( { Key( "fmt" ), { nullptr, {} } } );
    ccBuffer = tag_pack.size() + ::GetBufLen( lemm.size() );

    implRich->entryViews.emplace_back(
      std::string_view( (const char*)iterator->key.data(), iterator->key.size() ),
      std::string_view( (char*)implRich->allocArena.allocate( ccBuffer, 1 ), ccBuffer ), 99 );

    ::Serialize( ::Serialize( (char*)implRich->entryViews.back().val.data(),
      lemm.size() ), tag_pack.data(), tag_pack.size() );

    return contents;
  }

  auto  GetContentsView( Contents contents ) -> mtc::api<IContentsIndex>
  {
    return new ContentsView( contents );
  }

  void  RichImpl::AddEntry( const Lexeme& lex, unsigned fmt, unsigned pos )
  {
    auto  pfound = keyMapping->find( lex );

  // if the mapping is not found, create new mapping
    if ( pfound == keyMapping->end() )
    {
      pfound = keyMapping->insert( { lex, { nullptr, {} } } );

      entryViews.emplace_back(
        std::string_view( (const char*)pfound->key.data(), pfound->key.size() ),
        std::string_view( (const char*)&pfound->value, 0 ) );

      if ( lex.GetForms().empty() || lex.GetForms().front() == 0xff )
      {
        pfound->value.coord = allocArena.Create<Positions>();
          entryViews.back().bid = 20;
      }
        else
      {
        pfound->value.coord = allocArena.Create<WordForms>();
          entryViews.back().bid = 21;
      }
    }

  // check if positional or bm25f indexing; create bmBuffer and flush the next lexeme record
    if ( fmt != 0 )
    {
      if ( bm25_items == nullptr )
        bm25_items = allocArena.get_allocator<BM25Entry>().allocate( bm25_limit );
      bm25_items[bm25_count++] = { &pfound->value, fmt };
    }
      else
    if ( pfound->value.coord != nullptr )
    {
      if ( lex.GetForms().empty() || lex.GetForms().front() == 0xff )
        return ((Positions*)pfound->value.coord)->Insert( pos );
      else
        return void(((WordForms*)pfound->value.coord)->Insert( pos, lex.GetForms().front() ));
    }
      else
    throw std::logic_error( mtc::strprintf( "field '%u' already indexed as BM25f!", fmt ) );
  }

  void  RichImpl::SortBM25()
  {
    if ( bm25_items != nullptr && bm25_store == nullptr && bm25_count != 0 )
    {
      auto  entbeg = bm25_items;
      auto  entend = bm25_items + bm25_count;

    // resort entries by key, then by field
      std::sort( entbeg, entend, []( const BM25Entry& r1, const BM25Entry& r2 )
        {
          int   rc = uintptr_t(r1.entry) - uintptr_t(r2.entry);
                rc = rc != 0 ? rc : r1.field - r2.field;
          return rc < 0;
        } );

      auto  pentry = entbeg->entry;
      auto  cfield = entbeg->field;
      auto  origin = 4 + (char*)bm25_items;
      auto  ucount = 0U;
      auto  fcount = 1U;
      auto  output = ::Serialize( origin, cfield );    // 4 == max possible length of fcount + bflags

      for ( ++entbeg; entbeg != entend; ++entbeg )
      {
      // on change lexeme, save the last entry and register serialization limits
        if ( entbeg->entry != pentry )
        {
          origin = origin - ::GetBufLen( (fcount << 2) | 0x01 );
            ::Serialize( origin, (fcount << 2) | 0x01 );
          pentry->bm25f = { origin, size_t( ::Serialize( output, ucount ) - origin ) };
            pentry = entbeg->entry;
            cfield = entbeg->field;
            origin = 4 + (char*)entbeg;
            ucount = 0U;
            fcount = 1U;
          output = ::Serialize( origin, cfield );
        }
          else
      // on change field, save current count amd reset field
        if ( entbeg->field != cfield )
        {
          output = ::Serialize( ::Serialize( output, ucount ), entbeg->field - cfield - 1 );
            cfield = entbeg->field;
          ++fcount;
            ucount = 0U;
        }
          else
        ++ucount;
      }

      origin = origin - ::GetBufLen( (fcount << 2) | 0x01 );
        ::Serialize( origin, (fcount << 2) | 0x01 );
      pentry->bm25f = { origin, size_t( ::Serialize( output, ucount ) - origin ) };
    }
  }

  // RichImpl::Positions implementation

  auto  RichImpl::Positions::Finish( std::string_view bm25vu ) -> std::string_view
  {
  // если нет координат, сохранить просто bm25-данные как есть
    if ( entrySerials == nullptr )
      return bm25vu;

  // если bm25-данных нет - сохранить координаты
    if ( bm25vu.size() == 0 )
    {
      char* origin;
      char* output;

    // если все в одном блоке - просто вернуть их
      if ( entrySerials->next == nullptr )
        return { entrySerials->buff, size_t(entrySerials->pend - entrySerials->buff) };

    // check if is already serialized
      output =
      origin = rebind<allocator_type, char>( allocEntries ).allocate( serialLength );

      for ( auto p = entrySerials; p != nullptr; output += (p->pend - p->buff), p = p->next )
        memcpy( output, p->buff, p->pend - p->buff );

      return { origin, size_t(output - origin) };
    }
      else
  // есть и bm25, и позиции
    {
      char* origin = rebind<allocator_type, char>( allocEntries ).allocate( bm25vu.size() + serialLength - 1 );
      char* output = ::Serialize( origin, bm25vu.data(), bm25vu.size() );
      auto  source = entrySerials;
      auto  srcptr = entrySerials->buff + 1;

      for ( ; ; )
      {
        memcpy( output, srcptr, source->pend - srcptr );
          output += source->pend - srcptr;
        if ( (source = source->next) != nullptr ) srcptr = source->buff;
          else break;
      }

      return { origin, size_t(output - origin) };
    }
  }

  void  RichImpl::Positions::Insert( unsigned entry )
  {
    if ( entryFilling != nullptr )
    {
      auto  storePos = entry - lastPosition - 1;
      auto  diffSize = ::GetBufLen( storePos );

      if ( diffSize > entryFilling->GetSpace() )
        entryFilling = new( entryFilling->next = allocEntries.allocate( 1 ) ) EntryBlock();

      entryFilling->pend = ::Serialize( entryFilling->pend, storePos );
        serialLength += diffSize;
    }
      else
    {
      entryFilling = new (entrySerials = allocEntries.allocate( 1 )) EntryBlock();

      entryFilling->pend = ::Serialize( ::Serialize( entryFilling->buff, 0x00 ), lastPosition = entry );
        serialLength = entryFilling->pend - entryFilling->buff;
    }
  }

  // RichImpl::WordForms implementation

  template <size_t N, class Serialize>
  auto  RichImpl::WordForms::ToBuff(
    FormsEntry      (&aspace)[N],
    char*             output,
    const EntryBlock* source,
    const FormsEntry* pentry,
    Serialize         action ) -> std::string_view
  {
    return ToBuff( { (char*)aspace, sizeof(aspace) }, output, source, pentry, action );
  }

  template <class Serialize>
  auto  RichImpl::WordForms::ToBuff(
    mtc::span<char>   target,
    char*             output,
    const EntryBlock* source,
    const FormsEntry* pentry,
    Serialize         action ) -> std::string_view
  {
    auto  outgap = target.data() + target.size() - 8;

    while ( source != nullptr )
    {
    // сериализовать то, что есть в этой секции вхождений, пока не закончится секция или область
    // для сериализации
      for ( auto entend = source->buff + source->size; output < outgap && pentry != entend; )
        output = action( output, *pentry++ );

    // если закончилось пространство, зарезервировать новое, в три раза больше
      if ( output >= outgap )
      {
        auto  curlen = output - target.data();
        auto  newlen = size_t(((curlen + 0xff) & ~0xff) * 3);
        auto  newbuf = rebind<allocator_type, char>( allocEntries ).allocate( newlen );

        memcpy( newbuf, target.data(), output - target.data() );
          target = { newbuf, newlen };
          outgap = newbuf + newlen - 8;
          output = target.data() + curlen;
        continue;
      }
    // иначе перейти к следующей секции
      pentry = (source = source->next)->buff;
    }

    return { target.data(), size_t(output - target.data()) };
  }

 /*
  * Пишет блок следующего формата:
  *   - 0000 0000 0000 000+ - есть bm25f-блок
  *   - 0000 0000 0000 00+0 - есть общий идентификатор формы, выносимый за скобки
  * Если есть bm25-блок, то старшая часть числа далее - это количество вхождений форматов для bm25.
  * Если есть общий идентификатор формы, то он пишется после индекса первого вхождения.
  *
  * Если есть bm25f-блок, то далее пишется тело этого блока, которое начинается
  * с количества записей.
  *
  * Далее восстанавливаются собственно описания вхождений как приращения индексов слов,
  * если форма общая, или приращения индексов слов и идентифакаторы форм.
  *
  * Если вхождений нет, то обязательно должен быть bm25vu - по построению, и у bm25 в самом начале есть
  * префикс размером 1 байт, has_bm25 == 0x01, и количество bm25-записей далее в составе блока
  *
  * Если вхождения есть, а bm25-данных нет, тоже возможно короткое решение: серийные данные прямо по месту,
  * в том же массиве, где сейчас лежат смещения и формы слов.
  * Их следует предварить префиксом 0x02 с возможной вынесенной за скобки формой, один или два байта на круг
  */
  auto  RichImpl::WordForms::Finish( std::string_view bm25vu ) -> std::string_view
  {
    enum: unsigned
    {
      has_bm25 = 0x01,
      one_form = 0x02
    };

    if ( entrySerials == nullptr )
      return bm25vu;

    if ( bm25vu.size() == 0 )
    {
      auto  uflags = linearFormId != 0xff ? one_form + (unsigned(linearFormId) << 2) : 0;
      auto  begent = entrySerials->buff[0];

    // check if serialize positions or positions and form ids or pos-only
      if ( uflags & one_form )
      {
        auto  output = ::Serialize( ::Serialize( (char*)entrySerials->buff, uflags ), begent.pos );

        return ToBuff( entrySerials->buff, output, entrySerials, entrySerials->buff + 1, [&]( char* out, const FormsEntry& ent )
          {
            out = ::Serialize( out,
              ent.pos - begent.pos - 1 );
            return begent.pos = ent.pos, out;
          } );
      }
        else
      {
        auto  output = ::Serialize( ::Serialize( (char*)entrySerials->buff,
          begent.pos << 2 ), begent.fid );

        return ToBuff( entrySerials->buff, output, entrySerials, entrySerials->buff + 1, [&]( char* out, const FormsEntry& ent )
          {
            out = ::Serialize( ::Serialize( out,
              ent.pos - begent.pos - 1 ), ent.fid );
            return begent.pos = ent.pos, out;
          } );
      }
    }
      else
   /* Иначе есть и entrySerials, и bm25vu, и надо писать их последовательно в доступные области;
    * но bm25 обычно невелик, так что рассмотрим ещё и вариант с выкладыванием части данных из
    * entrySerials в локальный массив, закачку bm25 и дальнейшее копирование entrySerials
    */
    {
      auto  buflen = bm25vu.size() + (entrySerials->next != nullptr ? 3 : 1) * std::size(entrySerials->buff);
      auto  ualign = (buflen + 0xf) & ~0xf;
      auto  buffer = rebind<allocator_type, char>( allocEntries ).allocate( ualign );
      auto  begent = entrySerials->buff[0];
      auto  output = ::Serialize( ::Serialize( ::Serialize( buffer,
        bm25vu.data(), bm25vu.size() ), begent.pos ), begent.fid );

    // check if serialize positions or positions and form ids or pos-only
      if ( linearFormId != 0xff )
      {
      // add one-form-markup
        *buffer |= one_form;

        return ToBuff( { buffer, ualign }, output, entrySerials, entrySerials->buff + 1, [&]( char* out, const FormsEntry& ent )
          {
            out = ::Serialize( out,
              ent.pos - begent.pos - 1 );
            return begent.pos = ent.pos, out;
          } );
      }
        else
      {
        return ToBuff( { buffer, ualign }, output, entrySerials, entrySerials->buff + 1, [&]( char* out, const FormsEntry& ent )
          {
            out = ::Serialize( ::Serialize( out,
              ent.pos - begent.pos - 1 ), ent.fid );
            return begent.pos = ent.pos, out;
          } );
      }
    }
  }

 /*
  * Register entry in the chunked array of entries.
  */
  void  RichImpl::WordForms::Insert( unsigned pos, uint8_t fid )
  {
    if ( entrySerials == nullptr )
    {
      entryFilling =
      entrySerials = new ( allocEntries.allocate( 1 ) ) EntryBlock();
      linearFormId = fid;
    }

    if ( entryFilling->size == std::size(entryFilling->buff) )
      entryFilling = (entryFilling->next = new( allocEntries.allocate( 1 ) ) EntryBlock());

    if ( fid != linearFormId )
      linearFormId = 0xff;

    entryFilling->buff[entryFilling->size++] = { pos, fid };
  }

// ContentsView implementation

  auto  ContentsView::GetKeyBlock( const std::string_view& key ) const -> mtc::api<IEntities>
  {
    for ( size_t i = 0; i != contents.get().size(); ++i )
      if ( contents.get()[i].key == key )
        return const_cast<IEntities*>( static_cast<const IEntities*>( blockSet.data() + i ) );
    return nullptr;
  }

  auto  ContentsView::GetKeyStats( const std::string_view& key ) const -> BlockInfo
  {
    for ( auto& next: contents.get() )
      if ( next.key == key )
        return { next.bid, 1 };
    return { 0, 0 };
  }

  auto  ContentsView::ListContents( const std::string_view& templ ) -> mtc::api<IContentsIndex::IContentsList>
  {
    for ( size_t i = 0; i != blockSet.size(); ++i )
      if ( KeyMatch( templ, blockSet[i].entryView.key ) )
      {
        templStr = templ;
        blockPos = i;
        return this;
      }
    return nullptr;
  }

  auto  ContentsView::Curr() -> std::string
  {
    return blockPos != size_t(-1) ?
      std::string( blockSet[blockPos].entryView.key ) : std::string();
  }

  auto  ContentsView::Next() -> std::string
  {
    if ( blockPos != size_t(-1) )
      for ( ++blockPos; blockPos < blockSet.size(); ++blockPos )
        if ( KeyMatch( templStr, blockSet[blockPos].entryView.key ) )
          return std::string( blockSet[blockPos].entryView.key );

    return blockPos = size_t(-1), "";
  }

  auto  GetStubFields() -> FieldHandler&
  {
    return stubFields;
  }

}}
