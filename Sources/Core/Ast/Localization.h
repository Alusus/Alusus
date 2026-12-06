/**
 * @file Core/Ast/Localization.h
 * Contains the header of class Core::Ast::Localization.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef CORE_AST_LOCALIZATION_H
#define CORE_AST_LOCALIZATION_H

namespace Core::Ast
{

/**
 * @brief Gives the definitions of a given name another name in a given language.
 *
 * The localization stays in its scope as a statement, and the scope gives its name to every definition in that scope
 * whose primary name matches the localization's target, whether that definition was added before or after the
 * localization. This means a single localization covers all overloads of a function. Only primary names are matched,
 * so localizations don't chain.
 */
class Localization : public Node
{
  //============================================================================
  // Type Info

  TYPE_INFO(Localization, Node, "Core.Ast", "Core", "alusus.org");
  OBJECT_FACTORY(Localization);


  //============================================================================
  // Member Variables

  private: TiStr lang;
  private: TiStr name;
  private: TiStr target;


  //============================================================================
  // Implementations

  IMPLEMENT_BINDING(Node,
    (lang, TiStr, VALUE, setLang(value), &lang),
    (name, TiStr, VALUE, setName(value), &name),
    (target, TiStr, VALUE, setTarget(value), &target)
  );


  //============================================================================
  // Constructors & Destructor

  IMPLEMENT_EMPTY_CONSTRUCTOR(Localization);

  IMPLEMENT_ATTR_CONSTRUCTOR(Localization);


  //============================================================================
  // Member Functions

  public: void setLang(Char const *l);
  public: void setLang(TiStr const *l)
  {
    this->setLang(l == 0 ? "" : l->get());
  }

  public: TiStr const& getLang() const
  {
    return this->lang;
  }

  /// Set the new name given to the target definitions.
  public: void setName(Char const *n);
  public: void setName(TiStr const *n)
  {
    this->setName(n == 0 ? "" : n->get());
  }

  public: TiStr const& getName() const
  {
    return this->name;
  }

  /// Set the primary name of the definitions receiving the new name.
  public: void setTarget(Char const *t);
  public: void setTarget(TiStr const *t)
  {
    this->setTarget(t == 0 ? "" : t->get());
  }

  public: TiStr const& getTarget() const
  {
    return this->target;
  }

  /// Change one of the members while keeping the owning scope's indexes up to date.
  private: void updateMember(TiStr &member, Char const *value);


  //============================================================================
  // Printing Functions

  public: virtual void print(OutStream &stream, Int indents=0) const;

}; // class

} // namespace

#endif
