# include "../../queries/builder.hpp"
# include "../../context/processor.hpp"
# include "query-tools.hpp"
# include <mtc/bitset.h>

namespace structo {
namespace queries {

  using IEntities = IContentsIndex::IEntities;
  using Reference = IEntities::Reference;

 /*
  * MiniQueryBase обеспечивает синхронное продвижение по форматам вместе с координатами
  * и передаёт распакованные форматы альтернативному методу доступа ко вхождениям.
  */
  struct MiniQueryBase: IQuery
  {
    using HitRange = Abstract::HitRange;

    uint32_t  entityId = 0;                       // the found entity
    Abstract  abstract = {};
    HitRange  hitRange;

    class uninitialized_exception: public std::runtime_error
      {  using runtime_error::runtime_error;  };

    MiniQueryBase();
    MiniQueryBase( const MiniQueryBase& ) = delete;
    MiniQueryBase( const MiniQueryBase&, const Bounds& );

  // public overridables
    auto  Duplicate( const Bounds& bounds ) -> mtc::api<IQuery> override
      {  return BuildCopy( bounds ).ptr();  }
    auto  GetTuples( uint32_t udocid ) -> const Abstract& override
      {  return GetChunks( udocid );  }
  // local overridables
    virtual auto  BuildCopy( const Bounds& ) -> mtc::api<MiniQueryBase> = 0;
    virtual auto  GetChunks( uint32_t ) -> Abstract& = 0;
  };

 /*
  * MiniQueryTerm - самый простой термин с одним координатным блоком, реализующий
  * поиск и ранжирование слова с одной лексемой
  */
  class MiniQueryTerm final: public MiniQueryBase
  {
    MiniQueryTerm( const MiniQueryTerm&, const Bounds& );

  public:
    MiniQueryTerm( mtc::api<IEntities>, double );

  // overridables
    auto  BuildCopy( const Bounds& ) -> mtc::api<MiniQueryBase> override;
    auto  GetChunks( uint32_t ) -> Abstract& override;
    auto  LastIndex() -> uint32_t override;
    auto  SearchDoc( uint32_t ) -> uint32_t override;

    implement_lifetime_control

  protected:
    mtc::api<IEntities> entBlock;
    const unsigned      datatype;
    Reference           docRefer;

  };

 /*
  * MiniMultiTerm - коллекция их нескольких омонимов терминов, реализованная для
  * некоторой оптимизации вычислений - чтобы меньше было виртуальных вызовов и
  * больше использовался процессорный кэш
  */
  class MiniMultiTerm final: public MiniQueryBase
  {
    using MiniQueryBase::MiniQueryBase;

    struct KeyBlock
    {
      mtc::api<IEntities> entBlock;           // coordinates
      const unsigned      datatype;
      const double        idfValue;
      Reference           docRefer = { 0, { nullptr, 0 } };   // entity reference set

    // construction
      KeyBlock( const mtc::api<IEntities>& blk, double idf ):
        entBlock( blk ),
        datatype( blk->Type() ),
        idfValue( idf ){}
    };

    MiniMultiTerm( const MiniMultiTerm&, const Bounds& );

  public: // construction
    MiniMultiTerm( std::vector<std::pair<mtc::api<IEntities>, double>>& );

    // IQuery overridables

    auto  BuildCopy( const Bounds& ) -> mtc::api<MiniQueryBase> override;
    auto  GetChunks( uint32_t ) -> Abstract& override;
    auto  LastIndex() -> uint32_t override;
    auto  SearchDoc( uint32_t ) -> uint32_t override;

    implement_lifetime_control

  protected:
    std::vector<KeyBlock> blockSet;

  };

  class MiniQueryArgs: public MiniQueryBase
  {
    using MiniQueryBase::MiniQueryBase;

  protected:
    MiniQueryArgs( const MiniQueryArgs&, const Bounds&, bool exceptIfNULL );

  public:
    void   AddQueryNode( mtc::api<MiniQueryBase>, double );
    auto   StrictSearch( uint32_t ) -> uint32_t;

  protected:
    struct SubQuery
    {
      mtc::api<MiniQueryBase> subQuery;
      double                  keyRange;
      double                  leastSum = 0.0;
      unsigned                docFound = 0;
      Abstract                abstract = {};

    // methods
      auto  SearchDoc( uint32_t id ) -> uint32_t
      {
        if ( docFound >= id )
          return docFound;
        return abstract = {}, docFound = subQuery->SearchDoc( id );
      }
      auto  GetChunks( uint32_t id ) -> Abstract&
      {
        if ( abstract.empty() && docFound == id )
          abstract = subQuery->GetChunks( id );
        return abstract;
      }
    };

  protected:
    std::vector<SubQuery> querySet;

  };

  class MiniQueryAll final: public MiniQueryArgs
  {
    using MiniQueryArgs::MiniQueryArgs;

  public:
    MiniQueryAll( const MiniQueryAll&, const Bounds& );

    // overridables
    auto  LastIndex() -> uint32_t override;
    auto  SearchDoc( uint32_t id ) -> uint32_t override;
    auto  BuildCopy( const Bounds& ) -> mtc::api<MiniQueryBase> override;
    auto  GetChunks( uint32_t id ) -> Abstract& override;

    implement_lifetime_control

  };

  class MiniQueryFuzzy final: public MiniQueryArgs
  {
    using MiniQueryArgs::MiniQueryArgs;

  public:
  // construction
    MiniQueryFuzzy( double quo, double ttl );
    MiniQueryFuzzy( const MiniQueryFuzzy& );

  // overridables
    auto  BuildCopy( const Bounds& ) -> mtc::api<MiniQueryBase> override;
    auto  GetChunks( uint32_t ) -> Abstract& override;
    auto  LastIndex() -> uint32_t override;
    auto  SearchDoc( uint32_t ) -> uint32_t override;

    implement_lifetime_control

  protected:
    double  quorum;
    double  qtotal;

  };

  class MiniQueryAny final: public MiniQueryArgs
  {
    using MiniQueryArgs::MiniQueryArgs;

  public:
    MiniQueryAny( const MiniQueryAny& );

    // overridables
    auto  BuildCopy( const Bounds& ) -> mtc::api<MiniQueryBase> override;
    auto  GetChunks( uint32_t ) -> Abstract& override;
    auto  LastIndex() -> uint32_t override;
    auto  SearchDoc( uint32_t ) -> uint32_t override;

    implement_lifetime_control

  protected:
    std::vector<Abstract*>  selected;
  };

  // MiniQueryBase implementation

  MiniQueryBase::MiniQueryBase():
    hitRange{
      /* limits = */ { unsigned(-1), unsigned(-1) },
      /* weight = */ 0.0,
      /* spread = */ { &hitRange.hplace, 1 + &hitRange.hplace },
      /* hplace = */ { unsigned(-1), 0 } }
  {}

  MiniQueryBase::MiniQueryBase( const MiniQueryBase& rb, const Bounds& ):
    hitRange( rb.hitRange )
  {}

  // MiniQueryTerm implementation

  MiniQueryTerm::MiniQueryTerm( const MiniQueryTerm& rt, const Bounds& bounds ): MiniQueryBase( rt, bounds ),
    entBlock( rt.entBlock->Copy( bounds ) ),
    datatype( rt.datatype )
  {}

  MiniQueryTerm::MiniQueryTerm( mtc::api<IEntities> blk, double idf ): MiniQueryBase(),
    entBlock( blk ),
    datatype( blk->Type() )
  {
    hitRange.weight = idf;
  }

  auto  MiniQueryTerm::BuildCopy( const Bounds& bounds ) -> mtc::api<MiniQueryBase>
  {
    try
      {  return new MiniQueryTerm( *this, bounds );  }
    catch ( const uninitialized_exception& )
      {  return nullptr;  }
  }

 /*
  * For changed document id, unpack && return the entries and entry sets for given
  * format set
  */
  auto  MiniQueryTerm::GetChunks( uint32_t tofind ) -> Abstract&
  {
    if ( docRefer.uEntity == tofind && abstract.empty() )
      abstract = { &hitRange, 1 + &hitRange };
    return abstract;
  }

  uint32_t  MiniQueryTerm::LastIndex()
  {
    return entBlock->Last();
  }

 /*
  * Search next document in the list of entities
  */
  uint32_t  MiniQueryTerm::SearchDoc( uint32_t tofind )
  {
    if ( (tofind = std::max( std::max( entityId, tofind ), 1U )) == uint32_t(-1) )
      return entityId = uint32_t(-1);

    if ( entityId >= tofind )
      return entityId;

    return abstract = {}, entityId = (docRefer = entBlock->Find( tofind )).uEntity;
  }

  // MiniMultiTerm implementation

  MiniMultiTerm::MiniMultiTerm( const MiniMultiTerm& multi, const Bounds& bounds ): MiniQueryBase( multi, bounds )
  {
    for ( auto& next: multi.blockSet )
    {
      auto  blcopy = next.entBlock->Copy( bounds );

      if ( blcopy != nullptr )
        blockSet.emplace_back( blcopy, next.idfValue );
    }
    if ( blockSet.empty() )
      throw uninitialized_exception( "MiniMultiTerm::blockSet is empty @" __FILE__ LINE_STRING );
  }

  MiniMultiTerm::MiniMultiTerm( std::vector<std::pair<mtc::api<IEntities>, double>>& terms ): MiniQueryBase()
  {
    for ( auto& next: terms )
      blockSet.emplace_back( next.first, next.second );
  }

  auto  MiniMultiTerm::BuildCopy( const Bounds& bounds ) -> mtc::api<MiniQueryBase>
  {
    try
      {  return new MiniMultiTerm( *this, bounds );  }
    catch ( const uninitialized_exception& )
      {  return nullptr;  }
  }

  auto  MiniMultiTerm::GetChunks( uint32_t getdoc ) -> Abstract&
  {
    if ( abstract.empty() && getdoc == entityId )
    {
      hitRange.weight = 0.0;

      for ( auto& next: blockSet )
        if ( next.docRefer.uEntity == getdoc )
          hitRange.weight = std::max( hitRange.weight, next.idfValue );

      if ( hitRange.weight > 0 )  abstract = { &hitRange, 1 + &hitRange };
        else abstract = {};
    }
    return abstract;
  }

  uint32_t  MiniMultiTerm::LastIndex()
  {
    auto  lastId = uint32_t(0);

    for ( auto block: blockSet )
      lastId = std::max( lastId, block.entBlock->Last() );

    return lastId;
  }

  uint32_t  MiniMultiTerm::SearchDoc( uint32_t tofind )
  {
    uint32_t  uFound = uint32_t(-1);;

    if ( (tofind = std::max( std::max( 1U, tofind ), entityId )) == uint32_t(-1) )
      return entityId = uint32_t(-1);

    if ( entityId >= tofind )
      return entityId;

    for ( auto& next: blockSet )
    {
      if ( next.docRefer.uEntity < tofind )
        next.docRefer = next.entBlock->Find( tofind );
      uFound = std::min( uFound, next.docRefer.uEntity );
    }

    return abstract = {}, entityId = uFound;
  }

  // MiniQueryArgs implementation

  MiniQueryArgs::MiniQueryArgs( const MiniQueryArgs& source, const Bounds& bounds, bool exceptIfNULL ):
    MiniQueryBase( source, bounds )
  {
    for ( auto& next: source.querySet )
    {
      auto  newOne = next;

      if ( (newOne.subQuery = next.subQuery->BuildCopy( bounds )) == nullptr )
      {
        if ( exceptIfNULL )
          throw uninitialized_exception( "empty query @" __FILE__ LINE_STRING );
      }
        else
      querySet.emplace_back( newOne );
    }
    if ( querySet.empty() )
      throw uninitialized_exception( "empty query @" __FILE__ LINE_STRING );
  }

  void  MiniQueryArgs::AddQueryNode( mtc::api<MiniQueryBase> query, double range )
  {
    double  rgsumm = 0.0;

    querySet.push_back( { query, range } );

    std::sort( querySet.begin(), querySet.end(), []( const SubQuery& s1, const SubQuery& s2 )
      {  return s1.keyRange > s2.keyRange; } );

    for ( auto& next : querySet )
      rgsumm += next.keyRange;

    for ( auto& next : querySet )
      next.leastSum = (rgsumm -= next.keyRange);
  }

  uint32_t  MiniQueryArgs::StrictSearch( uint32_t tofind )
  {
    if ( (tofind = std::max( tofind, entityId )) == uint32_t(-1) )
      return entityId = uint32_t(-1);

    if ( entityId != tofind )
      abstract = {};

    for ( size_t nstart = 0; ; )
    {
      auto  nfound = querySet[nstart].SearchDoc( tofind );

      if ( nfound == uint32_t(-1) )
        return entityId = uint32_t(-1);

      if ( nfound == tofind )
      {
        if ( ++nstart >= querySet.size() )
          return entityId = tofind;
      } else nstart = (nstart == 0) ? 1 : 0;

      tofind = nfound;
    }
  }

  // MiniQueryAll implementation

  uint32_t  MiniQueryAll::LastIndex()
  {
    auto  uindex = uint32_t(-1);

    for ( auto& next: querySet )
      uindex = std::min( uindex, next.subQuery->LastIndex() );

    return uindex;
  }

  auto  MiniQueryAll::SearchDoc( uint32_t id ) -> uint32_t
  {
    return StrictSearch( id );
  }

  auto  MiniQueryAll::BuildCopy( const Bounds& bounds ) -> mtc::api<MiniQueryBase>
  {
    try
      {  return new MiniQueryAll( *this, bounds, true );  }
    catch ( const uninitialized_exception& )
      {  return nullptr;  }
  }

  /*
  * MiniQueryAll::GetChunks( ... )
  *
  * Fill abstract with term idf's for all the terms meet in subqueries
  */
  auto  MiniQueryAll::GetChunks( uint32_t udocid ) -> Abstract&
  {
    if ( abstract.empty() )
    {
      hitRange.weight = 1.0;

      for ( auto& next: querySet )
        if ( next.GetChunks( udocid ).size() != 0 ) hitRange.weight = std::min( hitRange.weight, next.keyRange );
          else return abstract = {};

      abstract = { &hitRange, 1 + &hitRange };
    }
    return abstract;
  }

  // MiniQueryFuzzy implementation

  MiniQueryFuzzy::MiniQueryFuzzy( double quo, double ttl ): MiniQueryArgs(),
    quorum( quo ),
    qtotal( ttl )
  {}

  auto  MiniQueryFuzzy::BuildCopy( const Bounds& bounds) -> mtc::api<MiniQueryBase>
  {
    try
      {  return new MiniQueryFuzzy( *this, bounds );  }
    catch ( const uninitialized_exception& )
      {  return nullptr;  }
  }

  auto  MiniQueryFuzzy::GetChunks( uint32_t udocid ) -> Abstract&
  {
    if ( abstract.empty() )
    {
      auto  loaded = size_t(0);
      auto  quo_fl = double(0);
      auto  lambda = double(0);
      auto  qUpper = unsigned(0);   // верхний предел для кворумных элементов

    // для начала загрузить потенциально дающие кворум подзапросы, чтобы избежать
    // распаковки потенциально ненужных
      for ( ; loaded != querySet.size() && quo_fl < quorum; ++loaded )
        if ( !querySet[loaded].GetChunks( udocid ).empty() )
        {
          if ( querySet[loaded].abstract.front().limits.uMin == unsigned(-1) )
            lambda += (querySet[loaded].abstract.pbeg++)->weight;

          if ( auto uMax = querySet[loaded].abstract.back().limits.uMax; uMax != (unsigned)-1 )
            qUpper = std::max( qUpper, uMax + 100 );

          quo_fl += querySet[loaded].keyRange;
        }

    // check if has statistical quorum
      if ( quo_fl >= quorum && lambda > 0.0 )
      {
        hitRange.weight = lambda * quo_fl / qtotal;
        abstract = { &hitRange, 1 + &hitRange };
      }
    }
    return abstract;
  }

  uint32_t  MiniQueryFuzzy::LastIndex()
  {
    auto  lastId = uint32_t(0);

    for ( auto& next: querySet )
      lastId = std::max( lastId, next.subQuery->LastIndex() );

    return lastId;
  }

  uint32_t  MiniQueryFuzzy::SearchDoc( uint32_t tofind )
  {
    if ( (tofind = std::max( std::max( tofind, entityId ), 1U )) == uint32_t(-1) )
      return uint32_t(-1);

    for ( abstract = {}; ; )
    {
      double    weight = 0.0;
      uint32_t  ufound = uint32_t(-1);

      for ( size_t nstart = 0; nstart != querySet.size(); )
      {
        auto&    rquery = querySet[nstart];
        uint32_t nextId = rquery.SearchDoc( tofind );

        if ( nextId < ufound )
        {
          ufound = nextId;
          weight = 0;
        }

        if ( (weight += rquery.keyRange) + rquery.leastSum < quorum )
        {
          tofind = ufound + 1;
          ufound = uint32_t(-1);
          nstart = 0;
          weight = 0;
        } else ++nstart;
      }

    // check if is found or not
      if ( ufound == uint32_t(-1) || weight >= quorum )
        return entityId = ufound;
      tofind = ufound + 1;
    }
  }

  // MiniQueryAny implementation

  auto  MiniQueryAny::BuildCopy( const Bounds& bounds ) -> mtc::api<MiniQueryBase>
  {
    try
      {  return new MiniQueryAny( *this, bounds, false );  }
    catch ( const uninitialized_exception& )
      {  return nullptr;  }
  }

  auto  MiniQueryAny::GetChunks( uint32_t udocid ) -> Abstract&
  {
    if ( abstract.empty() )
    {
      hitRange.weight = 0.0;

      for ( auto& next: querySet )
        if ( next.GetChunks( udocid ).size() != 0 )
          hitRange.weight = std::max( hitRange.weight, next.keyRange );

      if ( hitRange.weight > 0 )
        abstract = { &hitRange, 1 + &hitRange };
    }
    return abstract;
  }

  uint32_t  MiniQueryAny::LastIndex()
  {
    auto  uindex = uint32_t(0);

    for ( auto& next: querySet )
      uindex = std::max( uindex, next.subQuery->LastIndex() );

    return uindex;
  }

  uint32_t  MiniQueryAny::SearchDoc( uint32_t tofind )
  {
    uint32_t  uFound;

    if ( (tofind = std::max( tofind, entityId )) == uint32_t(-1) )
      return entityId = uint32_t(-1);

    if ( entityId != tofind )
      abstract = {};

    uFound = uint32_t(-1);

    for ( auto& next: querySet )
      uFound = std::min( uFound, next.SearchDoc( tofind ) );

    return entityId = uFound;
  }

  // Query creation entry

  class MiniBuilder
  {
    const mtc::api<IContentsIndex>& index;
    const context::Processor&       lproc;
    const mtc::zmap&                terms;
    const uint32_t                  total;
    const mtc::zmap                 zstat;
    mtc::api<IEntities>             mkups;

  protected:
    struct SubQuery
    {
      mtc::api<MiniQueryBase> query;
      double                  range;
    };

  public:
    MiniBuilder( const mtc::api<IContentsIndex>& dx, const context::Processor& lp, const mtc::zmap& tm ):
      index( dx ),
      lproc( lp ),
      terms( tm ),
      total( std::max( terms.get_word32( "collection-size", 0 ), index->GetMaxIndex() ) ),
      zstat( tm.get_zmap( "terms-range-map", {} ) ),
      mkups( index->GetKeyBlock( "dsr" ) )  {}

    auto  BuildQuery( const mtc::zval& ) const -> SubQuery;

  template <bool Forced, class Output>
    auto  CreateArgs( mtc::api<Output>, const mtc::array_zval& ) const -> SubQuery;
    auto  CreateWord( const mtc::zmap& ) const -> SubQuery;
    auto  AsWildcard( const mtc::zmap& ) const -> SubQuery;
    auto  GetTermIdf( const mtc::widestr& ) const -> double;
    auto  GetTermIdf( const context::Key& ) const -> double;
  };

  auto  MiniBuilder::BuildQuery( const mtc::zval& query ) const -> SubQuery
  {
    auto  op = GetOperator( query );

    if ( op == "word" )
      return CreateWord( op.GetStruct() );
    if ( op == "wildcard" )
      return AsWildcard( op.GetStruct() );
    if ( op == "&&" || op == "quote" || op == "order" )
      return CreateArgs<true> ( mtc::api( new MiniQueryAll() ), op.GetVector() );
    if ( op == "||" )
      return CreateArgs<false>( mtc::api( new MiniQueryAny() ), op.GetVector() );
    if ( op == "fuzzy" )
    {
      auto  subset = std::vector<SubQuery>{};
      auto  quorum = 0.0;
      auto  addone = SubQuery{};
      auto  pquery = mtc::api<MiniQueryFuzzy>();

    // create subquery list
      for ( auto& next: op.GetVector() )
        if ( (addone = BuildQuery( next )).query != nullptr )
        {
          subset.push_back( addone );
          quorum += addone.range;
        }

    // create and fill the query
      pquery = new MiniQueryFuzzy( 0.7 * quorum, quorum );

      for ( auto& next: subset )
        pquery->AddQueryNode( next.query, next.range );

      return { pquery.ptr(), 0.7 * quorum };
    }
    if ( op == "cover" || op == "match" )
    {
      auto  pquery = op.GetStruct().get( "query" );
      auto  squery = SubQuery();

      if ( pquery != nullptr )  squery = BuildQuery( *pquery );
        else throw std::invalid_argument( "missing 'query' as limited object" );

      return squery;
    }

    throw std::logic_error( "operator not supported" );
  }

  template <bool Forced, class Output>
  auto  MiniBuilder::CreateArgs( mtc::api<Output> to, const mtc::array_zval& args ) const -> SubQuery
  {
    std::vector<SubQuery> queries;
    SubQuery              created;
    double                fWeight;

    if ( Forced )
    {
      fWeight = 0.0;

      for ( auto& next: args )
        if ( (created = BuildQuery( next )).query != nullptr )
        {
          fWeight = std::max( fWeight, created.range );
          queries.push_back( std::move( created ) );
        } else return { nullptr, 0.0 };
    }
      else
    {
      fWeight = 1.0;

      for ( auto& next: args )
        if ( (created = BuildQuery( next )).query != nullptr )
        {
          fWeight = std::min( fWeight, created.range );
          queries.push_back( std::move( created ) );
        }
    }

    if ( queries.empty() )
      return { nullptr, 0.0 };

    if ( queries.size() == 1 )
      return queries.front();

    for ( auto& next: queries )
      to->AddQueryNode( next.query, next.range );

    return { to.ptr(), fWeight };
  }

  auto  MiniBuilder::CreateWord( const mtc::zmap& word ) const -> SubQuery
  {
    auto  wordstr = GetWordText( word );
    auto  lexemes = lproc.Lemmatize( wordstr );
    auto  ablocks = std::vector<std::pair<mtc::api<IEntities>, double>>();
    auto  fWeight = GetTermIdf( wordstr );
    auto  pkblock = mtc::api<IEntities>();

  // check for statistics is present
    if ( fWeight <= 0.0 )
      return { nullptr, 0.0 };

  // request terms for the word
    for ( auto& lexeme: lexemes )
      if ( (pkblock = index->GetKeyBlock( { lexeme.data(), lexeme.size() } )) != nullptr )
        ablocks.emplace_back( pkblock, GetTermIdf( lexeme ) );

  // if nothing found, return nullptr
    if ( ablocks.size() == 0 )
      return { nullptr, 0.0 };

    if ( ablocks.size() == 1 )
      return { new MiniQueryTerm( ablocks.front().first, fWeight ), fWeight };

    return { new MiniMultiTerm( ablocks ), fWeight };
  }

  auto  MiniBuilder::AsWildcard( const mtc::zmap& wild ) const -> SubQuery
  {
    auto  wildStr = GetWordText( wild );
    auto  lexemes = lproc.Lemmatize( wildStr, context::Processor::as_wildcard );
    auto  ablocks = std::vector<std::pair<mtc::api<IEntities>, double>>();
    auto  fWeight = GetTermIdf( widechar('{') + wildStr + widechar('}') );
    auto  pkblock = mtc::api<IEntities>();
    auto  wildKey = context::Key( 0xff, codepages::strtolower( wildStr ) );
    auto  keyList = index->ListContents( { wildKey.data(), wildKey.size() } );

    // check for statistics is present
    if ( fWeight <= 0.01 )    // check if placeholder
      return { nullptr, 0.0 };

    // create cooblocks
    for ( auto& next: lexemes )
      if ( (pkblock = index->GetKeyBlock( { next.data(), next.size() } )) != nullptr )
        ablocks.emplace_back( pkblock, GetTermIdf( next ) );

    // enrich lexemes with index terms
    if ( keyList != nullptr )
    {
      for ( auto next = keyList->Curr(); next.size() != 0; next = keyList->Next() )
        if ( (pkblock = index->GetKeyBlock( next )) != nullptr )
          ablocks.emplace_back( pkblock, GetTermIdf( next ) );
    }

    // if nothing found, return nullptr
    if ( ablocks.size() == 0 )
      return { nullptr, 0.0 };

    if ( ablocks.size() == 1 )
      return { new MiniQueryTerm( ablocks.front().first, fWeight ), fWeight };

    return { new MiniMultiTerm( ablocks ), fWeight };
  }

  auto  MiniBuilder::GetTermIdf( const mtc::widestr& str ) const -> double
  {
    auto  pstats = zstat.get_zmap( str );
    auto  prange = pstats != nullptr ? pstats->get_double( "range" ) : nullptr;

    if ( prange != nullptr )
      return *prange;

    if ( pstats == nullptr )
      return -1.0;

    throw std::invalid_argument( total == 0 ?
      "terms do not have 'total' index document count" : "invalid 'terms' format" );
  }

  auto  MiniBuilder::GetTermIdf( const context::Key& key ) const -> double
  {
    auto  kstats = index->GetKeyStats( { key.data(), key.size() } );

    if ( kstats.nCount == 0 || kstats.nCount > total )
      return -1.0;

    return log( (1.0 + total) / kstats.nCount ) / log(1.0 + total);
  }

  auto  BuildMiniQuery(
    const mtc::api<IContentsIndex>& index,
    const context::Processor&       lproc,
    const mtc::zval&                query,
    const mtc::zmap&                terms ) -> mtc::api<IQuery>
  {
    auto  zterms( terms );

    if ( zterms.empty() )
      zterms = RankQueryTerms( LoadQueryTerms( query ), index, lproc );

    return MiniBuilder( index, lproc, zterms )
      .BuildQuery( query ).query.ptr();
  }

}}
