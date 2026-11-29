/**
 * @file Spp/LlvmCodeGen/LazyJitBuildTarget.h
 * Contains the header of class Spp::LlvmCodeGen::LazyJitBuildTarget.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SPP_LLVMCODEGEN_LAZYJITBUILDTARGET_H
#define SPP_LLVMCODEGEN_LAZYJITBUILDTARGET_H

namespace Spp::LlvmCodeGen
{

class LazyJitBuildTarget : public BuildTarget
{
  //============================================================================
  // Type Info

  TYPE_INFO(LazyJitBuildTarget, BuildTarget, "Spp.LlvmCodeGen", "Spp", "alusus.org");


  //============================================================================
  // Member Variables

  private: std::unique_ptr<LazyJitEngine> llvmJitEngine;
  private: std::unique_ptr<llvm::orc::ThreadSafeContext> llvmTsContext;
  private: llvm::LLVMContext *llvmContext = 0;
  private: llvm::DataLayout *llvmDataLayout = 0;
  private: std::unique_ptr<llvm::Module> llvmModule;
  // Declared after llvmModule so that it's destroyed first. This belongs to the global module, which only holds global
  // variables since this target builds every function in a module of its own.
  private: std::unique_ptr<ModuleDebugInfo> debugInfo;

  private: CodeGen::GlobalItemRepo *globalItemRepo = 0;

  private: Bool compileThreadEnabled = true;


  //============================================================================
  // Constructors & Destructor

  public: LazyJitBuildTarget(CodeGen::GlobalItemRepo *gir) : globalItemRepo(gir)
  {
  }

  public: virtual ~LazyJitBuildTarget()
  {
    this->llvmJitEngine.reset();
    this->debugInfo.reset();
    this->llvmModule.reset();
    this->llvmTsContext.reset();
  }


  //============================================================================
  // Member Functions

  /// Whether lazy compilation happens on a dedicated compile thread. The dedicated thread serializes compilation,
  /// which makes it safe for multiple threads of the program to trigger lazy compilation (e.g. when using global
  /// variables). Without it, compilation happens on the thread that triggered it, which is needed by processes that
  /// fork, since the compile thread doesn't survive in the forked process. Takes effect on the next `setupBuild`.
  public: void setCompileThreadEnabled(Bool e)
  {
    this->compileThreadEnabled = e;
  }

  public: Bool isCompileThreadEnabled() const
  {
    return this->compileThreadEnabled;
  }

  public: virtual void setupBuild();

  public: virtual llvm::DataLayout* getLlvmDataLayout()
  {
    return this->llvmDataLayout;
  }

  public: virtual llvm::LLVMContext* getLlvmContext()
  {
    return this->llvmContext;
  }

  public: virtual llvm::Module* getGlobalLlvmModule();

  public: virtual ModuleDebugInfo* getDebugInfo()
  {
    this->getGlobalLlvmModule();
    return this->debugInfo.get();
  }

  public: Word getPointerBitCount()
  {
    return this->llvmDataLayout->getPointerSizeInBits();
  }

  public: virtual void addLlvmModule(std::unique_ptr<llvm::Module> module);

  public: void execute(Char const *entry);

  /// Resolves the JIT address of the given (already built) symbol without calling it.
  public: void* getFunctionPointer(Char const *entry);

}; // class

} // namespace

#endif
