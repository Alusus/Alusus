/**
 * @file Spp/LlvmCodeGen/LazyJitBuildTarget.cpp
 * Contains the implementation of class Spp::LlvmCodeGen::LazyJitBuildTarget.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "spp.h"

namespace Spp::LlvmCodeGen
{

void LazyJitBuildTarget::setupBuild()
{
  BuildTarget::setupBuild();

  this->llvmJitEngine.reset();

  LazyJitEngineBuilder engineBuilder;
  engineBuilder.setNumCompileThreads(this->compileThreadEnabled ? 1 : 0);
  engineBuilder.enableDebuggerSupport = this->isDebugInfoEnabled();
  // Optimizing the IR removes variables and merges statements, which defeats the purpose of debug info.
  engineBuilder.skipIrOptimization = this->isDebugInfoEnabled();
  this->llvmJitEngine = llvm::cantFail(engineBuilder.create(this->globalItemRepo));
  this->llvmDataLayout = const_cast<llvm::DataLayout*>(&this->llvmJitEngine->getDataLayout());

  this->debugInfo.reset();
  this->llvmModule.reset();

  this->llvmTsContext = std::make_unique<llvm::orc::ThreadSafeContext>(std::make_unique<llvm::LLVMContext>());
  this->llvmContext = this->llvmTsContext->getContext();

  #ifdef USE_LOGS
    if (Core::Basic::Logger::getFilter() & Spp::LogLevel::LLVMCODEGEN_DIAGNOSTIC) {
      this->llvmContext->setDiagnosticHandlerCallBack(&llvmDiagnosticCallback);
    }
  #endif
}


llvm::Module* LazyJitBuildTarget::getGlobalLlvmModule()
{
  if (this->llvmModule == 0) {
    this->llvmModule = std::make_unique<llvm::Module>("AlususProgram", *this->llvmContext);
    this->llvmModule->setDataLayout(*this->llvmDataLayout);
    if (this->isDebugInfoEnabled()) {
      this->debugInfo = std::make_unique<ModuleDebugInfo>(
        this->llvmModule.get(), this->getTargetTripleName().c_str(), this->isOptimized()
      );
    }
  }
  return this->llvmModule.get();
}


void LazyJitBuildTarget::addLlvmModule(std::unique_ptr<llvm::Module> module)
{
  #ifdef USE_LOGS
    if (Core::Basic::Logger::getFilter() & Spp::LogLevel::LLVMCODEGEN_IR) {
      // Dump the module to be compiled.
      outStream << S(">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>\n");
      llvm::raw_os_ostream ostream(outStream);
      llvm::createPrintModulePass(ostream)->runOnModule(*(module));
      outStream << S("<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<\n");
    }
  #endif

  // Compile the module.
  this->llvmJitEngine->addLazyIRModule(
    llvm::orc::ThreadSafeModule(std::move(module), *this->llvmTsContext)
  );
}


void LazyJitBuildTarget::execute(Char const *entry)
{
  typedef void (*FuncType)();
  auto funcPtr = (FuncType)this->getFunctionPointer(entry);
  funcPtr();
}


void* LazyJitBuildTarget::getFunctionPointer(Char const *entry)
{
  if (this->llvmModule != 0) {
    // The module is about to be handed over to the JIT, so its debug info is complete. The next global module gets a
    // new one.
    if (this->debugInfo != 0) {
      this->debugInfo->finalize();
      this->debugInfo.reset();
    }
    this->addLlvmModule(std::move(this->llvmModule));
  }

  auto llvmEntry = llvm::cantFail(this->llvmJitEngine->lookup(entry));
  return (void*)llvmEntry.getAddress();
}

} // namespace
