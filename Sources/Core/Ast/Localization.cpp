/**
 * @file Core/Ast/Localization.cpp
 * Contains the implementation of class Core::Ast::Localization.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "core.h"

namespace Core::Ast
{

//==============================================================================
// Member Functions

void Localization::setLang(Char const *l)
{
  this->updateMember(this->lang, l);
}


void Localization::setName(Char const *n)
{
  this->updateMember(this->name, n);
}


void Localization::setTarget(Char const *t)
{
  this->updateMember(this->target, t);
}


void Localization::updateMember(TiStr &member, Char const *value)
{
  if (member == value) return;
  // The owning scope gives the name to the matching definitions, so it needs to drop the old name and apply the new
  // one.
  auto scope = ti_cast<Scope>(this->getOwner());
  if (scope != 0) scope->onLocalizationWillChange(this);
  member = value;
  if (scope != 0) scope->onLocalizationChanged(this);
}


//==============================================================================
// Printing Functions

void Localization::print(OutStream &stream, Int indents) const
{
  stream << S("Localization");
  Word id = this->getProdId();
  if (id != UNKNOWN_ID) {
    stream << S(" [") << ID_GENERATOR->getDesc(id) << S("]");
  }
  stream << S(" ") << this->lang << S(" ") << this->name << S(": ") << this->target;
  Node::printModifiers(stream, indents);
  Node::printMetadata(stream, indents);
}

} // namespace
