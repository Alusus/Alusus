/**
 * @file Spp/Ast/UserType.cpp
 * Contains the implementation of class Spp::Ast::UserType.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "spp.h"

namespace Spp::Ast
{

TypeMatchStatus UserType::matchTargetType(Type const *type, Helper *helper, TypeMatchOptions opts) const
{
  if (this == type) {
    return TypeMatchStatus::EXACT;
  } else {
    // Check if this is an aggregation, which means the first element is identical to the requested type.
    auto body = this->getBody().get();
    if (body != 0) {
      for (Int i = 0; i < body->getElementCount(); ++i) {
        auto def = ti_cast<Core::Ast::Definition>(body->getElement(i));
        if (def != 0 && !helper->isSharedDef(def)) {
          auto obj = def->getSubject().get();
          if (obj != 0 && helper->isInMemVariable(obj)) {
            // Injected read properties (as_ptr) aren't embedded objects, so they don't count as aggregation.
            if (!isInjection(def) || isReadPropertyDef(def)) break;
            auto memberType = helper->traceType(obj);
            auto memberMatchStatus = memberType != 0 ?
              memberType->matchTargetType(type, helper, opts | TypeMatchOptions::SKIP_DEREF) :
              TypeMatchStatus::NONE;
            if (
              memberMatchStatus == TypeMatchStatus::EXACT || memberMatchStatus == TypeMatchStatus::AGGREGATION ||
              memberMatchStatus == TypeMatchStatus::REF_AGGREGATION
            ) {
              return TypeMatchStatus::AGGREGATION;
            }
            break;
          }
        }
      }
    }
    return TypeMatchStatus::NONE;
  }
}


Bool UserType::merge(Core::Ast::Node *src, Core::Ast::Seeker *seeker, Core::Notices::Store *noticeStore)
{
  VALIDATE_NOT_NULL(src, noticeStore);
  if (src->isA<Block>()) {
    auto scope = static_cast<Core::Ast::Scope*>(src);
    return Core::Ast::addPossiblyMergeableElements(scope, this->getBody().get(), seeker, noticeStore);
  } else if (src->isDerivedFrom<UserType>()) {
    auto scope = static_cast<UserType*>(src)->getBody().get();
    return Core::Ast::addPossiblyMergeableElements(scope, this->getBody().get(), seeker, noticeStore);
  } else {
    noticeStore->add(
      newSObj<Core::Notices::IncompatibleDefMergeNotice>(Core::Ast::findSourceLocation(src))
    );
  }
  return false;
}


TypeInitMethod UserType::getInitializationMethod(Helper *helper) const
{
  TypeInitMethod method = TypeInitMethod::NONE;
  auto body = this->getBody().get();
  if (body != 0) {
    for (Int i = 0; i < body->getCount(); ++i) {
      auto statement = body->getElement(i);
      auto def = ti_cast<Core::Ast::Definition>(statement);
      if (def != 0) {
        if (def->getSubject() != 0) {
          if (def->getSubject().ti_cast_get<Ast::Function>() != 0) {
            if (def->getName() == S("~init")) {
              method |= TypeInitMethod::USER;
              if (method == TypeInitMethod::BOTH) break;
            }
          } else if (helper->isInMemVariable(def->getSubject().get()) && !helper->isSharedDef(def)) {
            Core::Ast::Node *astTypeRef;
            if (helper->getVarInitArgs(def->getSubject().get(), astTypeRef) != 0) {
              // If there are args passed to the definition, or an initial value assigned to it, then it's an AUTO
              // init method even if the object type is a primary data type.
              method |= TypeInitMethod::AUTO;
              if (method == TypeInitMethod::BOTH) break;
            } else {
              auto type = helper->traceType(def->getSubject().get());
              if (type != 0 && type->getInitializationMethod(helper) != TypeInitMethod::NONE) {
                method |= TypeInitMethod::AUTO;
                if (method == TypeInitMethod::BOTH) break;
              }
            }
          }
        }
      } else if (statement != 0 && !statement->isDerivedFrom<Core::Ast::Localization>()) {
        // If we have any non-definition non-localization statement then it must be initialization code.
        method |= TypeInitMethod::AUTO;
        if (method == TypeInitMethod::BOTH) break;
      }
    }
  }
  return method;
}


TypeInitMethod UserType::getDestructionMethod(Helper *helper) const
{
  TypeInitMethod method = TypeInitMethod::NONE;
  auto body = this->getBody().get();
  if (body != 0) {
    for (Int i = 0; i < body->getCount(); ++i) {
      auto statement = body->getElement(i);
      auto def = ti_cast<Core::Ast::Definition>(statement);
      if (def != 0) {
        if (def->getSubject() != 0) {
          if (def->getSubject().ti_cast_get<Ast::Function>() != 0) {
            if (def->getName() == S("~terminate")) {
              method |= TypeInitMethod::USER;
              if (method == TypeInitMethod::BOTH) break;
            }
          } else if (helper->isInMemVariable(def->getSubject().get()) && !helper->isSharedDef(def)) {
            auto type = helper->traceType(def->getSubject().get());
            if (type != 0 && type->getDestructionMethod(helper) != TypeInitMethod::NONE) {
              method |= TypeInitMethod::AUTO;
              if (method == TypeInitMethod::BOTH) break;
            }
          }
        }
      }
    }
  }
  return method;
}

} // namespace
