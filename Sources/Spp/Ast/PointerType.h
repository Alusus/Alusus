/**
 * @file Spp/Ast/PointerType.h
 * Contains the header of class Spp::Ast::PointerType.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SPP_AST_POINTERTYPE_H
#define SPP_AST_POINTERTYPE_H

namespace Spp::Ast
{

//============================================================================
// Other Defs

ti_s_enum(PointerMode, TiInt, "Spp.Ast", "Spp", "alusus.org", HEAP, LITERAL);


//============================================================================
// PointerType class

class PointerType : public DataType
{
  //============================================================================
  // Type Info

  TYPE_INFO(PointerType, DataType, "Spp.Ast", "Spp", "alusus.org");
  OBJECT_FACTORY(PointerType);


  //============================================================================
  // Member Variables

  private: PointerMode mode = PointerMode::HEAP;

  private: mutable OwnerKeyedCache<Type*> contentTypeCache;


  //============================================================================
  // Implementations

  IMPLEMENT_BINDING(DataType,
    (mode, PointerMode, VALUE, setMode(value), &this->mode)
  );


  //============================================================================
  // Constructors & Destructor

  IMPLEMENT_EMPTY_CONSTRUCTOR(PointerType);

  IMPLEMENT_ATTR_CONSTRUCTOR(PointerType);

  IMPLEMENT_ATTR_MAP_CONSTRUCTOR(PointerType);


  //============================================================================
  // Member Functions

  public: void setMode(PointerMode const &m)
  {
    this->mode = m;
  }
  public: void setMode(PointerMode const *m)
  {
    this->mode = m == 0 ? PointerMode::HEAP : m->get();
  }

  public: PointerMode const& getMode() const
  {
    return this->mode;
  }

  public: Bool isLiteral() const
  {
    return this->mode == PointerMode::LITERAL;
  }

  public: Type* getContentType(Helper *helper) const;

  private: TypeMatchStatus matchPointerContent(PointerType const *pointerType, Helper *helper) const;

  public: virtual TypeMatchStatus matchTargetType(
    Type const *type, Helper *helper, TypeMatchOptions opts = TypeMatchOptions::NONE
  ) const;

  public: virtual Bool isIdentical(Type const *type, Helper *helper) const;

}; // class

} // namespace

#endif
