# if !defined( __structo_queries_hpp__ )
# define __structo_queries_hpp__
# include "bounds.hpp"
# include <mtc/interfaces.h>
# include <initializer_list>
# include <mtc/arena.hpp>
# include <memory>

namespace structo {
namespace queries {

  struct Abstract
  {
    struct HitPoint
    {
      unsigned  offset;
      unsigned  termID;
    };

    struct HitRange
    {
      struct Spread
      {
        const HitPoint* pbeg;
        const HitPoint* pend;

        auto    begin() const -> const HitPoint*  {  return pbeg;  }
        auto    end() const -> const HitPoint*  {  return pend;  }
        bool    empty() const {  return pbeg == pend;  }
        size_t  size() const {  return pend - pbeg;  }
        bool    IsTF() const { return pend == pbeg + 1 && pbeg->offset == unsigned(-1);  }
      };

      struct { unsigned  uMin; unsigned  uMax; }
                limits;
      double    weight;
      Spread    spread;
      HitPoint  hplace = { 0, 0 };
    };

    auto    begin() const -> const HitRange*  {  return pbeg;  }
    auto    end() const -> const HitRange*  {  return pend;  }
    bool    empty() const {  return pbeg == pend;  }
    size_t  size() const  {  return pend - pbeg;  }
    auto    back() const -> const HitRange&  {  return pend[-1];  }
    auto    front() const -> const HitRange&  {  return *pbeg;  }

    auto    at( size_t pos ) const -> const HitRange&
    {
      if ( pbeg + pos >= pend )
        throw std::range_error( "index out of range" );
      return pbeg[pos];
    }
    auto    operator[]( size_t pos ) const -> const HitRange& {  return pbeg[pos];  }

    const HitRange*  pbeg = nullptr;
    const HitRange*  pend = nullptr;

  };

  /*
  * IQuery
  *
  * Представление вычислителя поисковых запросов.
  *
  * Находит идентификаторы документов и возвращает структуры данных, годные для ранжирования.
  *
  * Временем жизни этих структур управляет вычислитель запросов, так что после перехода
  * к следующему документу данные структуры окажутся некорректными.
  */
  struct IQuery: mtc::Iface
  {
    virtual uint32_t          LastIndex() = 0;
    virtual uint32_t          SearchDoc( uint32_t ) = 0;
    virtual const Abstract&   GetTuples( uint32_t ) = 0;
    virtual mtc::api<IQuery>  Duplicate( const Bounds& = {} ) = 0;
  };

  auto  GetPositions( const Abstract& ) -> Abstract;
  auto  MakeAbstract( mtc::Arena&, const std::initializer_list<Abstract::HitRange>& ) -> Abstract;
  auto  MakeEntrySet( mtc::Arena&, const std::initializer_list<Abstract::HitPoint>&, double = 0.1 ) -> Abstract::HitRange;
  auto  MakeEntrySet( mtc::Arena&, const std::initializer_list<unsigned>&, double = 0.1 ) -> Abstract::HitRange;

  inline
  auto  MakeEntrySet( Abstract::HitRange& ent, const Abstract::HitPoint& pos, double wht = 0.0 ) -> Abstract::HitRange&
  {
    ent.limits.uMin = ent.limits.uMax = (ent.hplace = pos).offset;
    ent.weight = wht;
    ent.spread = { &ent.hplace, 1 + &ent.hplace };
    return ent;
  }

}}

# endif   // !__structo_queries_hpp__
