/**
 * @file Core/Ast/Scope.h
 * Contains the header of class Core::Ast::Scope.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef CORE_AST_SCOPE_H
#define CORE_AST_SCOPE_H

namespace Core::Ast
{

class Scope : public List, public Mergeable
{
  //============================================================================
  // Type Info

  TYPE_INFO(Scope, List, "Core.Ast", "Core", "alusus.org", (
    INHERITANCE_INTERFACES(Mergeable)
  ));
  OBJECT_FACTORY(Scope);


  //============================================================================
  // Memver Variables

  private: SubsetIndex bridgesIndex;

  /**
   * @brief An index of the definitions in this scope, grouped by name.
   * Each list holds the definitions of a single name in the order in which
   * they appear in the scope, since multiple definitions can share the same
   * name (like overloaded functions). A definition is listed under its primary
   * name as well as under each of its localized names. Emptied lists are kept
   * so that pointers to them remain valid while the scope gets modified.
   */
  private: std::unordered_map<Str, std::vector<Definition*>> definitionsIndex;

  /**
   * @brief An index of the localizations in this scope, grouped by target name.
   * Each list holds the localizations in the order in which they were added.
   */
  private: std::unordered_map<Str, std::vector<Localization*>> localizationsIndex;


  //============================================================================
  // Constructor / Destructor

  IMPLEMENT_EMPTY_CONSTRUCTOR(Scope);

  IMPLEMENT_ATTR_CONSTRUCTOR(Scope);

  IMPLEMENT_ATTR_LIST_CONSTRUCTOR(Scope);


  //============================================================================
  // Member Functions

  /// @name Inheritted Functions
  /// @{

  protected: virtual void onAdded(Int index);

  protected: virtual void onWillUpdate(Int index);

  protected: virtual void onUpdated(Int index);

  protected: virtual void onWillRemove(Int index);

  protected: virtual void onRemoved(Int index);

  /// @}

  /// @name Definition Retrieval Functions
  /// @{

  /**
   * @brief Get the definitions of the given name, in the order in which they appear in the scope.
   * @return A pointer to the list of definitions, or null if the scope has
   *         never had a definition of that name. The list can be empty if all
   *         definitions of that name were removed.
   */
  public: std::vector<Definition*> const* findDefinitions(Str const &name) const
  {
    auto iter = this->definitionsIndex.find(name);
    return iter == this->definitionsIndex.end() ? 0 : &iter->second;
  }

  /// Get the index of the given definition within the scope, or -1 if it's not in this scope.
  public: Int findDefinitionIndex(Definition const *def) const;

  /// Inform the scope that one of its definitions has been renamed.
  public: void onDefinitionRenamed(Definition *def, Str const &oldName);

  /// Inform the scope that one of its localizations is about to change.
  public: void onLocalizationWillChange(Localization *localization);

  /// Inform the scope that one of its localizations has changed.
  public: void onLocalizationChanged(Localization *localization);

  private: void addToIndexesAndLocalizations(Int index);

  private: void removeFromIndexesAndLocalizations(Int index);

  private: void addDefIndexAndLocalizations(Definition *def, Int index);

  private: void removeDefIndexAndLocalizations(Definition *def, Str const &name);

  private: void addLocalizationToIndexAndDefs(Localization *localization);

  private: void removeLocalizationToIndexAndDefs(Localization *localization);

  /**
   * @brief Recompute the localized names of a definition from the localizations targeting its primary name.
   * @param index The index of the definition within the scope, or -1 to look it up.
   */
  private: void refreshLocalizedNames(Definition *def, Int index);

  /// Detach all localized names from a definition and remove it from the index of each of those names.
  private: void clearLocalizedNames(Definition *def);

  /// Add a definition to the index of the given name, keeping the scope order of that name's list.
  private: void indexDefinitionName(Definition *def, Str const &name, Int index);

  private: void unindexDefinitionName(Definition *def, Str const &name);

  /// @}

  /// @name Bridge Retrieval Functions
  /// @{

  public: Word getBridgeCount() const
  {
    return this->bridgesIndex.getSize();
  }

  public: Bridge* getBridge(Int index) const;

  /// @}


  //============================================================================
  // Mergeable Implementation

  /// Add the elements of the given scope to this scope, merging the definitions marked to be merged.
  public: virtual Bool merge(Node *src, Seeker *seeker, Notices::Store *noticeStore);

}; // class

} // namespace

#endif
