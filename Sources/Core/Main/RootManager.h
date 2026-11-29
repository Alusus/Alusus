/**
 * @file Core/Main/RootManager.h
 * Contains the header of class Core::Main::RootManager.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef CORE_MAIN_ROOTMANAGER_H
#define CORE_MAIN_ROOTMANAGER_H

namespace Core::Main
{

// TODO: DOC

class RootManager : public TiObject, public DynamicBinding, public DynamicInterfacing
{
  //============================================================================
  // Type Info

  TYPE_INFO(RootManager, TiObject, "Core.Main", "Core", "alusus.org", (
    INHERITANCE_INTERFACES(DynamicBinding, DynamicInterfacing),
    OBJECT_INTERFACE_LIST(interfaceList)
  ));


  //============================================================================
  // Implementations

  IMPLEMENT_DYNAMIC_BINDINGS(bindingMap);
  IMPLEMENT_DYNAMIC_INTERFACING(interfaceList);


  //============================================================================
  // Member Variables

  private: SharedPtr<Ast::Scope> rootScope;
  private: SharedPtr<Ast::Scope> exprRootScope;
  private: SharedPtr<Grammar::Module> grammarRoot;
  private: SharedPtr<Grammar::Module> exprGrammarRoot;

  private: RootScopeHandler rootScopeHandler;
  private: LibraryManager libraryManager;

  private: SharedMap<TiObject> processedFiles;

  private: std::vector<Str> searchPaths;
  private: std::vector<Int> searchPathCounts;

  private: Ast::Seeker seeker;

  private: Notices::Store noticeStore;

  private: Int minNoticeSeverityEncountered = -1;

  private: Bool interactive;
  private: Int processArgCount;
  private: Char const *const *processArgs;
  private: Int processOptionCount;
  private: Char const *const *processOptions;
  private: Str language;
  private: Str coreBinPath;


  //============================================================================
  // Signals

  /// Emitted when a build msg (error or warning) is generated.
  private: Signal<void, SharedPtr<Notices::Notice> const&> inerNoticeSignal;

  /// Emitted when a build msg (error or warning) is generated.
  public: SignalRelay<void, SharedPtr<Notices::Notice> const&> noticeSignal;

  private: Slot<void, SharedPtr<Notices::Notice> const&> noticeSlot = {
    [=](SharedPtr<Notices::Notice> const &notice)->void
    {
      if (this->minNoticeSeverityEncountered == -1 || notice->getSeverity() < this->minNoticeSeverityEncountered) {
        this->minNoticeSeverityEncountered = notice->getSeverity();
      }
    }
  };


  //============================================================================
  // Constructors / Destructor

  public: RootManager();

  public: virtual ~RootManager()
  {
    this->libraryManager.unloadAll();
  }


  //============================================================================
  // Member Functions

  public: SharedPtr<Ast::Scope> const& getRootScope()
  {
    return this->rootScope;
  }

  public: SharedPtr<Ast::Scope> const& getExprRootScope()
  {
    return this->exprRootScope;
  }

  public: SharedPtr<Grammar::Module> const& getGrammarRoot()
  {
    return this->grammarRoot;
  }

  public: SharedPtr<Grammar::Module> const& getExprGrammarRoot()
  {
    return this->exprGrammarRoot;
  }

  public: RootScopeHandler* getRootScopeHandler()
  {
    return &this->rootScopeHandler;
  }

  public: LibraryManager* getLibraryManager()
  {
    return &this->libraryManager;
  }

  public: Ast::Seeker* getSeeker()
  {
    return &this->seeker;
  }

  public: Notices::Store* getNoticeStore()
  {
    return &this->noticeStore;
  }

  public: void flushNotices();

  public: virtual SharedPtr<Ast::Node> parseExpression(Char const *str);

  public: virtual SharedPtr<Ast::Node> processString(Char const *str, Char const *name);

  public: virtual SharedPtr<Ast::Node> processFile(Char const *filename, Bool allowReprocess = false);

  private: virtual SharedPtr<Ast::Node> _processFile(Char const *fullPath, Bool allowReprocess = false);

  public: virtual SharedPtr<Ast::Node> processStream(Processing::CharInStreaming *is, Char const *streamName);

  public: virtual Bool tryImportFile(Char const *filename, Str &errorDetails);

  /// Returns the full paths of the source files processed so far, including the ones currently being processed. Files
  /// are ordered by when their processing started, so a file comes before the files it imports.
  public: Array<Str> getProcessedFiles() const
  {
    return this->processedFiles.getKeys();
  }

  public: virtual void pushSearchPath(Char const *path);

  public: virtual void popSearchPath(Char const *path);

  private: virtual Bool findFile(Char const *filename, std::array<Char,PATH_MAX> &resultFilename);

  private: virtual Bool tryFileName(Char const *path, std::array<Char,PATH_MAX> &resultFilename);

  private: virtual Bool doesFileExist(Char const *filename);

  public: void resetMinNoticeSeverityEncountered()
  {
    this->minNoticeSeverityEncountered = -1;
  }

  public: Int getMinNoticeSeverityEncountered() const
  {
    return this->minNoticeSeverityEncountered;
  }

  public: void setInteractive(Bool i)
  {
    this->interactive = i;
  }

  public: Bool isInteractive() const
  {
    return this->interactive;
  }

  public: void setProcessArgInfo(Int count, Char const *const *args)
  {
    this->processArgCount = count;
    this->processArgs = args;
  }

  public: Int getProcessArgCount() const
  {
    return this->processArgCount;
  }

  public: Char const* const* getProcessArgs() const
  {
    return this->processArgs;
  }

  public: void setProcessOptionInfo(Int count, Char const *const *options)
  {
    this->processOptionCount = count;
    this->processOptions = options;
  }

  public: Int getProcessOptionCount() const
  {
    return this->processOptionCount;
  }

  public: Char const* const* getProcessOptions() const
  {
    return this->processOptions;
  }

  public: void setLanguage(Char const *lang)
  {
    this->language = lang;
  }

  public: Str const& getLanguage() const
  {
    return this->language;
  }

  public: Str const& getCoreBinPath() const
  {
    return this->coreBinPath;
  }

}; // class

} // namespace

#endif
