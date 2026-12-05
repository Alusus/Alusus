/**
 * @file Core/Ast/Scope.cpp
 * Contains the implementation of class Core::Ast::Scope.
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
// Inherited Functions

void Scope::onAdded(Int index)
{
  this->bridgesIndex.onAdded(index, ti_cast<Bridge>(this->getElement(index)) != 0);
  this->addToIndexesAndLocalizations(index);
  List::onAdded(index);
}

void Scope::onWillUpdate(Int index)
{
  this->removeFromIndexesAndLocalizations(index);
  List::onWillUpdate(index);
}

void Scope::onUpdated(Int index)
{
  this->bridgesIndex.onUpdated(index, ti_cast<Bridge>(this->getElement(index)) != 0);
  this->addToIndexesAndLocalizations(index);
  List::onUpdated(index);
}

void Scope::onWillRemove(Int index)
{
  this->removeFromIndexesAndLocalizations(index);
  List::onWillRemove(index);
}

void Scope::onRemoved(Int index)
{
  this->bridgesIndex.onRemoved(index);
  List::onRemoved(index);
}


//==============================================================================
// Definition Retrieval Functions

Int Scope::findDefinitionIndex(Definition const *def) const
{
  for (Int i = 0; i < this->getCount(); ++i) {
    if (this->getElement(i) == def) return i;
  }
  return -1;
}


void Scope::onDefinitionRenamed(Definition *def, Str const &oldName)
{
  this->removeDefIndexAndLocalizations(def, oldName);
  auto index = this->findDefinitionIndex(def);
  if (index != -1) this->addDefIndexAndLocalizations(def, index);
}


void Scope::onLocalizationWillChange(Localization *localization)
{
  this->removeLocalizationToIndexAndDefs(localization);
}


void Scope::onLocalizationChanged(Localization *localization)
{
  if (this->findElementIndex(localization) != -1) this->addLocalizationToIndexAndDefs(localization);
}


void Scope::addToIndexesAndLocalizations(Int index)
{
  auto element = this->getElement(index);
  if (element == 0) return;
  if (element->isDerivedFrom<Definition>()) {
    this->addDefIndexAndLocalizations(static_cast<Definition*>(element), index);
  } else if (element->isDerivedFrom<Localization>()) {
    this->addLocalizationToIndexAndDefs(static_cast<Localization*>(element));
  }
}


void Scope::removeFromIndexesAndLocalizations(Int index)
{
  auto element = this->getElement(index);
  if (element == 0) return;
  if (element->isDerivedFrom<Definition>()) {
    auto def = static_cast<Definition*>(element);
    this->removeDefIndexAndLocalizations(def, def->getName().getStr());
  } else if (element->isDerivedFrom<Localization>()) {
    this->removeLocalizationToIndexAndDefs(static_cast<Localization*>(element));
  }
}


void Scope::addDefIndexAndLocalizations(Definition *def, Int index)
{
  this->indexDefinitionName(def, def->getName().getStr(), index);
  this->refreshLocalizedNames(def, index);
}


void Scope::removeDefIndexAndLocalizations(Definition *def, Str const &name)
{
  this->clearLocalizedNames(def);
  this->unindexDefinitionName(def, name);
}


void Scope::addLocalizationToIndexAndDefs(Localization *localization)
{
  auto &localizations = this->localizationsIndex[localization->getTarget().getStr()];
  if (std::find(localizations.begin(), localizations.end(), localization) != localizations.end()) return;
  localizations.push_back(localization);
  auto defs = this->findDefinitions(localization->getTarget().getStr());
  if (defs == 0) return;
  // Refreshing a definition modifies the index, so we iterate over a copy. Only definitions whose primary name is the
  // target get localized names, since localizations don't chain.
  auto defsCopy = *defs;
  for (auto def : defsCopy) {
    if (def->getName() == localization->getTarget()) this->refreshLocalizedNames(def, -1);
  }
}


void Scope::removeLocalizationToIndexAndDefs(Localization *localization)
{
  auto iter = this->localizationsIndex.find(localization->getTarget().getStr());
  if (iter == this->localizationsIndex.end()) return;
  auto &localizations = iter->second;
  auto pos = std::find(localizations.begin(), localizations.end(), localization);
  if (pos == localizations.end()) return;
  localizations.erase(pos);
  auto defs = this->findDefinitions(localization->getTarget().getStr());
  if (defs == 0) return;
  // Refresh rather than just detach the name, since another localization might be giving the same name.
  auto defsCopy = *defs;
  for (auto def : defsCopy) {
    if (def->getName() == localization->getTarget()) this->refreshLocalizedNames(def, -1);
  }
}


void Scope::refreshLocalizedNames(Definition *def, Int index)
{
  this->clearLocalizedNames(def);
  auto iter = this->localizationsIndex.find(def->getName().getStr());
  if (iter == this->localizationsIndex.end() || iter->second.empty()) return;
  if (index == -1) index = this->findDefinitionIndex(def);
  if (index == -1) return;
  for (auto localization : iter->second) {
    auto const &name = localization->getName();
    auto const &lang = localization->getLang();
    if (name == S("")) continue;
    // Duplicate localizations are ignored.
    Bool duplicate = false;
    for (Int i = 0; i < def->localizedNames.getLength() && !duplicate; ++i) {
      auto const &localizedName = def->localizedNames(i);
      if (localizedName.name == name.get() && localizedName.lang == lang.get()) duplicate = true;
    }
    if (duplicate) continue;
    // The same name can be given in more than one language, or match the primary name, in which case the definition
    // is already indexed under it.
    Bool indexed = def->hasName(name.get());
    def->localizedNames.add({ name.getStr(), lang.getStr() });
    if (!indexed) this->indexDefinitionName(def, name.getStr(), index);
  }
}


void Scope::clearLocalizedNames(Definition *def)
{
  auto &localizedNames = def->localizedNames;
  for (Int i = 0; i < localizedNames.getLength(); ++i) {
    auto const &name = localizedNames(i).name;
    // Names matching the primary name aren't indexed separately, and a name given in more than one language is
    // indexed only once.
    if (def->getName() == name) continue;
    Bool unindexed = false;
    for (Int j = 0; j < i && !unindexed; ++j) {
      if (localizedNames(j).name == name.getBuf()) unindexed = true;
    }
    if (!unindexed) this->unindexDefinitionName(def, name);
  }
  localizedNames.clear();
}


void Scope::indexDefinitionName(Definition *def, Str const &name, Int index)
{
  auto &defs = this->definitionsIndex[name];
  if (index == static_cast<Int>(this->getCount()) - 1) {
    // Appending is the common case, in which the definition comes after all other definitions of the same name.
    defs.push_back(def);
  } else {
    // Count the definitions of the same name that precede this one to keep the list in scope order.
    Word pos = 0;
    for (Int i = 0; i < index && pos < defs.size(); ++i) {
      if (this->getElement(i) == defs[pos]) ++pos;
    }
    defs.insert(defs.begin() + pos, def);
  }
}


void Scope::unindexDefinitionName(Definition *def, Str const &name)
{
  auto iter = this->definitionsIndex.find(name);
  if (iter == this->definitionsIndex.end()) return;
  auto &defs = iter->second;
  auto pos = std::find(defs.begin(), defs.end(), def);
  if (pos != defs.end()) defs.erase(pos);
}


//==============================================================================
// Bridge Retrieval Functions

Bridge* Scope::getBridge(Int index) const
{
  if (index < 0 || index >= this->bridgesIndex.getSize()) {
    throw EXCEPTION(InvalidArgumentException, S("index"), S("Out of range."), index);
  }
  return static_cast<Bridge*>(this->getElement(this->bridgesIndex.get(index)));
}


//==============================================================================
// Mergeable Implementation

Bool Scope::merge(Node *src, Seeker *seeker, Notices::Store *noticeStore)
{
  VALIDATE_NOT_NULL(src, noticeStore);
  if (src->isDerivedFrom<Scope>()) {
    return addPossiblyMergeableElements(static_cast<Scope*>(src), this, seeker, noticeStore);
  }
  noticeStore->add(newSrdObj<Notices::IncompatibleDefMergeNotice>(findSourceLocation(src)));
  return false;
}

} // namespace
