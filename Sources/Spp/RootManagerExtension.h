/**
 * @file Spp/RootManagerExtension.h
 * Contains the header of class Spp::RootManagerExtension.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SPP_ROOTMANAGEREXTENSION_H
#define SPP_ROOTMANAGEREXTENSION_H

namespace Spp
{

class RootManagerExtension : public ObjTiInterface
{
  //============================================================================
  // Type Info

  OBJ_INTERFACE_INFO(RootManagerExtension, ObjTiInterface, "Spp", "Spp", "alusus.org");


  //============================================================================
  // Types

  /// Decides whether a root element gets executed. See `setRootExecutionFilter`.
  public: typedef Bool (*RootExecutionFilter)(Core::Ast::Node *element);

  /// Receives the notices (errors, warnings, etc.) emitted by the root manager. See `addNoticeListener`.
  public: typedef void (*NoticeListener)(Core::Notices::Notice *notice);


  //============================================================================
  // Member Variables

  private: TiObject *owner;

  private: RootExecutionFilter rootExecutionFilter = 0;

  private: std::vector<NoticeListener> noticeListeners;

  private: Slot<void, SharedPtr<Core::Notices::Notice> const&> noticeSlot = {
    [=](SharedPtr<Core::Notices::Notice> const &notice)->void
    {
      // Iterate over a copy in case a listener adds or removes listeners.
      auto listeners = this->noticeListeners;
      for (auto listener : listeners) listener(notice.get());
    }
  };


  //============================================================================
  // Constructor

  public: RootManagerExtension(TiObject *o) : owner(o)
  {
    Basic::initBindingCaches(this->owner, {
      &this->buildManager,
      &this->astProcessor,
      &this->rtGrammarMgr,
      &this->rtAstMgr,
      &this->rtBuildMgr
    });
    this->importFile.init(this->owner, &RootManagerExtension::_importFile);
    this->prefixAlususTemplateClassFuncExpNames.init(
      this->owner, &RootManagerExtension::_prefixAlususTemplateClassFuncExpNames
    );
    this->insertClassPadding.init(this->owner, &RootManagerExtension::_insertClassPadding);
  }


  //============================================================================
  // Member Properties

  public: BINDING_CACHE(buildManager, BuildManager);
  public: BINDING_CACHE(astProcessor, CodeGen::AstProcessor);
  public: BINDING_CACHE(rtGrammarMgr, Rt::GrammarMgr);
  public: BINDING_CACHE(rtAstMgr, Rt::AstMgr);
  public: BINDING_CACHE(rtBuildMgr, Rt::BuildMgr);


  //============================================================================
  // Member Functions

  /// @name ObjTiInterface Implementation
  /// @{

  public: virtual TiObject* getTiObject()
  {
    return this->owner;
  }

  public: virtual TiObject const* getTiObject() const
  {
    return this->owner;
  }

  /// @}

  /// @name Setup Functions
  /// @{

  public: static void extend(
    Core::Main::RootManager *rootManager,
    SharedPtr<BuildManager> const &buildManager,
    SharedPtr<CodeGen::AstProcessor> const &astProcessor,
    SharedPtr<Rt::GrammarMgr> const &grammarM,
    SharedPtr<Rt::AstMgr> const &astM,
    SharedPtr<Rt::BuildMgr> const &buildM
  );
  public: static void unextend(Core::Main::RootManager *rootManager);

  /// @}

  /// @name Main Functions
  /// @{

  public: METHOD_BINDING_CACHE(importFile, void, (Char const*));
  public: static void _importFile(TiObject *self, Char const *filename);

  public: METHOD_BINDING_CACHE(prefixAlususTemplateClassFuncExpNames,
    void, (Core::Ast::Node* /* classAst */, Core::Ast::Node* /* argAst */)
  );
  public: static void _prefixAlususTemplateClassFuncExpNames(
    TiObject *self, Core::Ast::Node *classAst, Core::Ast::Node *argAst
  );

  /**
   * @brief Insert a padding array at the current preprocess position of a class.
   *
   * Classes defined on Alusus side to mirror C++ classes don't always define every member that exists on the C++
   * side. This function inserts a byte array member that fills the difference between the given size, which is the
   * size of the members defined on Alusus side, and the size of the C++ class.
   */
  public: METHOD_BINDING_CACHE(insertClassPadding, void, (ArchInt /* definedSize */, Char const* /* classUniqueName */));
  public: static void _insertClassPadding(TiObject *self, ArchInt definedSize, Char const *classUniqueName);

  /**
   * @brief Set a filter that decides which root elements get executed.
   *
   * Without a filter, every new root statement is executed after initializing the modules defined before it. With a
   * filter, each of those elements (the definitions of the modules to initialize, and the new statements) is passed
   * to the filter first, and only the ones it accepts get executed. A rejected statement is never executed, while a
   * rejected module can still be initialized with a later statement if the filter accepts it then. Nothing is
   * executed if the filter rejects all of the new statements. Preprocessing isn't affected by the filter.
   *
   * This is used by tools, like the language server, that need to load a project and run its preprocessing without
   * running the project itself. Passing null removes the filter.
   */
  public: static void _setRootExecutionFilter(TiObject *self, RootExecutionFilter filter);

  public: RootExecutionFilter getRootExecutionFilter() const
  {
    return this->rootExecutionFilter;
  }

  /// Adds a listener that receives every notice the root manager emits, after the listeners already added. The notice
  /// is only valid during the call.
  public: static void _addNoticeListener(TiObject *self, NoticeListener listener);

  public: static void _removeNoticeListener(TiObject *self, NoticeListener listener);

  /// Returns the full paths of the source files imported so far, in the order their processing started.
  public: static Array<Str> _getImportedFiles(TiObject *self);

  /// @}

}; // class

} // namespace

#endif
