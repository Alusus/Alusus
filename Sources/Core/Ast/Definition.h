/**
 * @file Core/Ast/Definition.h
 * Contains the header of class Core::Ast::Definition.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef CORE_AST_DEFINITION_H
#define CORE_AST_DEFINITION_H

namespace Core::Ast
{

// TODO: DOC

class Definition : public Node, public MapContaining<Node>
{
  //============================================================================
  // Type Info

  TYPE_INFO(Definition, Node, "Core.Ast", "Core", "alusus.org");
  IMPLEMENT_INTERFACES(Node, MapContaining<Node>);
  OBJECT_FACTORY(Definition);

  // The owning scope maintains the localized names.
  friend class Scope;


  //============================================================================
  // Types

  /**
   * @brief A name given to the definition by a Localization in the definition's scope.
   * Mirrored by `Core.Ast.NameLocalization` on Alusus side, which receives the array of these objects as is. Str has
   * no members of its own, so it has the same layout as `Srl.String`.
   */
  public: struct NameLocalization
  {
    Str name;
    Str lang;
  };


  //============================================================================
  // Member Variables

  private: TiStr name;
  private: SharedPtr<Node> subject;
  private: TiBool toMerge;

  /**
   * @brief Names given to this definition by localizations in its scope.
   * These are derived from the Localization objects in the owning scope, which maintains this list, so they aren't
   * part of the definition's data and aren't cloned with it.
   */
  private: Srl::Array<NameLocalization> localizedNames;


  //============================================================================
  // Implementations

  IMPLEMENT_BINDING(Node,
    (name, TiStr, VALUE, setName(value), &name),
    (toMerge, TiBool, VALUE, setToMerge(value), &toMerge)
  );

  IMPLEMENT_MAP_CONTAINING(MapContaining<Node>,
    (subject, Node, SHARED_REF, setSubject(value), subject.get())
  );


  //============================================================================
  // Constructors & Destructor

  IMPLEMENT_EMPTY_CONSTRUCTOR(Definition);

  IMPLEMENT_ATTR_CONSTRUCTOR(Definition);

  IMPLEMENT_ATTR_MAP_CONSTRUCTOR(Definition);

  public: virtual ~Definition()
  {
    DISOWN_SHAREDPTR(this->subject);
  }


  //============================================================================
  // Member Functions

  public: void setName(Char const *n);
  public: void setName(TiStr const *n)
  {
    this->setName(n == 0 ? "" : n->get());
  }

  public: TiStr const& getName() const
  {
    return this->name;
  }

  public: Srl::Array<NameLocalization> const& getNameLocalizations() const
  {
    return this->localizedNames;
  }

  /// Check whether the given name is the primary name or one of the localized names of this definition.
  public: Bool hasName(Char const *n) const;

  public: void setSubject(SharedPtr<Node> const &t)
  {
    UPDATE_OWNED_SHAREDPTR(this->subject, t);
  }
  private: void setSubject(Node *t)
  {
    this->setSubject(getSharedPtr(t));
  }

  public: SharedPtr<Node> const& getSubject() const
  {
    return this->subject;
  }

  public: void setToMerge(Bool tm)
  {
    this->toMerge = tm;
  }
  public: void setToMerge(TiBool const *tm)
  {
    this->toMerge = tm == 0 ? false : tm->get();
  }

  public: Bool isToMerge() const
  {
    return this->toMerge.get();
  }


  //============================================================================
  // Printing Functions

  public: virtual void print(OutStream &stream, Int indents=0) const;

}; // class

} // namespace

#endif
