/**
 * @file Spp/BuildManager.cpp
 * Contains the implementation of class Spp::BuildManager.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "spp.h"

namespace Spp
{

BuildManager::~BuildManager()
{
  // Reset all build data to avoid possible segmentation faults caused by destructing LLVM objects in the wrong order.
  this->resetBuild(this->jitBuildSession.get());
  this->resetBuild(this->preprocessBuildSession.get());
}


//==============================================================================
// Initialization Functions

void BuildManager::initBindingCaches()
{
  Basic::initBindingCaches(this, {
    &this->prepareBuild,
    &this->prepareExecutionEntry,
    &this->finalizeExecutionEntry,
    &this->addElementToBuild,
    &this->addElementToExecutionEntry,
    &this->execute,
    &this->prepareToExecuteFunction,
    &this->dumpLlvmIrForElement,
    &this->buildObjectFileForElement,
    &this->checkElements,
    &this->resetBuild,
    &this->resetBuildData,
    &this->computeResultType
  });
}


void BuildManager::initBindings()
{
  auto executing = ti_cast<Executing>(this);
  executing->prepareBuild = &BuildManager::_prepareBuild;
  executing->prepareExecutionEntry = &BuildManager::_prepareExecutionEntry;
  executing->finalizeExecutionEntry = &BuildManager::_finalizeExecutionEntry;
  executing->addElementToBuild = &BuildManager::_addElementToBuild;
  executing->addElementToExecutionEntry = &BuildManager::_addElementToExecutionEntry;
  executing->execute = &BuildManager::_execute;
  executing->prepareToExecuteFunction = &BuildManager::_prepareToExecuteFunction;

  auto expressionComputation = ti_cast<ExpressionComputation>(this);
  expressionComputation->computeResultType = &BuildManager::_computeResultType;

  this->prepareBuild = &BuildManager::_prepareBuild;
  this->prepareExecutionEntry = &BuildManager::_prepareExecutionEntry;
  this->finalizeExecutionEntry = &BuildManager::_finalizeExecutionEntry;
  this->addElementToBuild = &BuildManager::_addElementToBuild;
  this->addElementToExecutionEntry = &BuildManager::_addElementToExecutionEntry;
  this->execute = &BuildManager::_execute;
  this->prepareToExecuteFunction = &BuildManager::_prepareToExecuteFunction;
  this->dumpLlvmIrForElement = &BuildManager::_dumpLlvmIrForElement;
  this->buildObjectFileForElement = &BuildManager::_buildObjectFileForElement;
  this->checkElements = &BuildManager::_checkElements;
  this->resetBuild = &BuildManager::_resetBuild;
  this->resetBuildData = &BuildManager::_resetBuildData;
  this->computeResultType = &BuildManager::_computeResultType;
}


/// Returns the value of the `optimize=<0|1>` command line option if given, otherwise the given default.
Bool BuildManager::getOptimizeOverride(Bool defaultValue) const
{
  auto options = this->rootManager->getProcessOptions();
  Bool result = defaultValue;
  for (Int i = 0; i < this->rootManager->getProcessOptionCount(); ++i) {
    if (strcmp(options[i], S("optimize=0")) == 0 || strcmp(options[i], S("تحسين=0")) == 0) {
      result = false;
      break;
    } else if (strcmp(options[i], S("optimize=1")) == 0 || strcmp(options[i], S("تحسين=1")) == 0) {
      result = true;
      break;
    }
  }
  return result;
}


/// Returns whether debug info generation is requested through the `debug=1` command line option. It is off by default.
Bool BuildManager::getDebugInfoOption() const
{
  auto options = this->rootManager->getProcessOptions();
  Bool result = false;
  for (Int i = 0; i < this->rootManager->getProcessOptionCount(); ++i) {
    if (strcmp(options[i], S("debug=0")) == 0 || strcmp(options[i], S("تنقيح=0")) == 0) {
      result = false;
      break;
    } else if (strcmp(options[i], S("debug=1")) == 0 || strcmp(options[i], S("تنقيح=1")) == 0) {
      result = true;
      break;
    }
  }
  return result;
}


/// Returns whether the lazy JIT, which builds preprocess code and global constructors, compiles on a dedicated thread.
/// It's on by default and can be turned off with the `jitCompileThread=0` command line option, which processes that
/// fork need since the thread doesn't survive in the child process.
Bool BuildManager::getJitCompileThreadOption() const
{
  auto options = this->rootManager->getProcessOptions();
  Bool result = true;
  for (Int i = 0; i < this->rootManager->getProcessOptionCount(); ++i) {
    if (strcmp(options[i], S("jitCompileThread=0")) == 0 || strcmp(options[i], S("مسلك_ترجمة_فورية=0")) == 0) {
      result = false;
      break;
    } else if (strcmp(options[i], S("jitCompileThread=1")) == 0 || strcmp(options[i], S("مسلك_ترجمة_فورية=1")) == 0) {
      result = true;
      break;
    }
  }
  return result;
}


void BuildManager::initNonOfflineBuildSessions()
{
  // Prepare build targets and target generators.

  auto jitBuildTarget = newSObj<LlvmCodeGen::JitBuildTarget>(this->globalItemRepo);
  jitBuildTarget->setOptimize(this->getOptimizeOverride(false));
  jitBuildTarget->setDebugInfo(this->getDebugInfoOption());
  auto jitTargetGenerator = newSObj<LlvmCodeGen::TargetGenerator>(
    this->rootManager, jitBuildTarget.get(), false
  );
  jitTargetGenerator->setupBuild();

  auto preprocessBuildTarget = newSObj<LlvmCodeGen::LazyJitBuildTarget>(this->globalItemRepo);
  preprocessBuildTarget->setDebugInfo(this->getDebugInfoOption());
  preprocessBuildTarget->setCompileThreadEnabled(this->getJitCompileThreadOption());
  auto preprocessTargetGenerator = newSObj<LlvmCodeGen::TargetGenerator>(
    jitTargetGenerator.get(), preprocessBuildTarget.get(), true
  );
  preprocessTargetGenerator->setupBuild();

  // Prepare sessions.

  this->preprocessBuildSession = newSObj<BuildSession>(
    ++this->buildIdCounter, BuildManager::BuildType::PREPROCESS, false,
    preprocessTargetGenerator, preprocessBuildTarget,
    newSObj<Array<CodeGen::GlobalCtorDtorInfo>>(), newSObj<Array<CodeGen::GlobalCtorDtorInfo>>(),
    (BuildSession*)0
  );
  this->preprocessBuildSession->getExtraDataAccessor()->setIdPrefix("preprc", "jit");

  this->jitBuildSession = newSObj<BuildSession>(
    ++this->buildIdCounter, BuildManager::BuildType::JIT, false, jitTargetGenerator, jitBuildTarget,
    this->preprocessBuildSession->getGlobalCtors(),
    this->preprocessBuildSession->getGlobalDtors(),
    this->preprocessBuildSession.get()
  );
  this->jitBuildSession->getExtraDataAccessor()->setIdPrefix("jit");
}


SharedPtr<BuildSession> BuildManager::createOfflineBuildSession(Char const *targetTriple)
{
  static LongInt idPrefixCounter(0);
  ++idPrefixCounter;
  auto buildTarget = newSObj<LlvmCodeGen::OfflineBuildTarget>();
  buildTarget->setTargetTriple(targetTriple);
  buildTarget->setDebugInfo(this->getDebugInfoOption());
  auto targetGenerator = newSObj<LlvmCodeGen::TargetGenerator>(
    this->jitBuildSession->getTargetGenerator().get(), buildTarget.get(), false
  );
  targetGenerator->setupBuild();
  auto buildSession = newSObj<BuildSession>(
    ++this->buildIdCounter, BuildManager::BuildType::OFFLINE, true, targetGenerator, buildTarget,
    newSObj<Array<CodeGen::GlobalCtorDtorInfo>>(), newSObj<Array<CodeGen::GlobalCtorDtorInfo>>(),
    (BuildSession*)0
  );
  buildSession->getExtraDataAccessor()->setIdPrefix(Str("ofln") + idPrefixCounter);
  return buildSession;
}


//==============================================================================
// Build Functions

SharedPtr<BuildSession> BuildManager::_prepareBuild(TiObject *self, Int buildType, Char const *targetTriple)
{
  PREPARE_SELF(buildMgr, BuildManager);

  // Create the session.
  SharedPtr<BuildSession> buildSession;
  if (buildType == BuildManager::BuildType::JIT) {
    buildSession = newSObj<BuildSession>(++buildMgr->buildIdCounter, buildMgr->jitBuildSession.get());
  } else if (buildType == BuildManager::BuildType::PREPROCESS) {
    buildSession = newSObj<BuildSession>(++buildMgr->buildIdCounter, buildMgr->preprocessBuildSession.get());
  } else if (buildType == BuildManager::BuildType::OFFLINE) {
    buildSession = buildMgr->createOfflineBuildSession(targetTriple);
  } else {
    throw EXCEPTION(InvalidArgumentException, S("buildType"), S("Invalid build type"), buildType);
  }

  if (buildSession->getBuildType() != BuildManager::BuildType::OFFLINE && buildMgr->rootManager->isInteractive()) {
    // If we are running in an interactive mode and we faced previous errors, we'll try to clear the errors and start
    // fresh to give the user a chance to correct the errors if possible.
    auto minSeverity = buildMgr->rootManager->getMinNoticeSeverityEncountered();
    auto thisMinSeverity = buildMgr->rootManager->getNoticeStore()->getMinEncounteredSeverity();
    if ((minSeverity >= 0 && minSeverity <= 1) || (thisMinSeverity >= 0 && thisMinSeverity <= 1)) {
      buildMgr->rootManager->resetMinNoticeSeverityEncountered();
      buildMgr->rootManager->getNoticeStore()->resetMinEncounteredSeverity();
      buildMgr->resetBuild(buildSession.get());
    }
  }

  buildMgr->rootManager->getNoticeStore()->clearPrefixSourceLocationStack();
  buildMgr->astHelper->prepare();

  return buildSession;
}


void BuildManager::_prepareExecutionEntry(TiObject *self, BuildSession *buildSession)
{
  PREPARE_SELF(buildMgr, BuildManager);
  auto generation = ti_cast<CodeGen::Generation>(buildMgr->generator);

  buildMgr->funcNameIndex++;
  StrStream executionEntryName;
  executionEntryName << S("__entry__") << buildMgr->funcNameIndex;

  TioSharedPtr tgContext;
  TioSharedPtr tgFunc;
  generation->prepareNullaryProcedure(
    executionEntryName.str().c_str(), buildSession->getCodeGenSession(), tgFunc, tgContext
  );

  buildSession->setExecutionEntryName(executionEntryName.str().c_str());
  buildSession->setExecutionEntryTgFunc(tgFunc);
  buildSession->setExecutionEntryFailed(false);
  buildSession->setExecutionEntryTgContext(tgContext);
}


Bool BuildManager::_finalizeExecutionEntry(TiObject *self, BuildSession *buildSession)
{
  if (buildSession->getExecutionEntryTgFunc() == 0 || buildSession->getExecutionEntryTgContext() == 0) {
    throw EXCEPTION(
      GenericException,
      S("BuildManager::finalizeExecutionEntry called without BuildManager::prepareExecutionEntry.")
    );
  }

  PREPARE_SELF(buildMgr, BuildManager);
  auto generation = ti_cast<CodeGen::Generation>(buildMgr->generator);

  // An entry that failed to build won't be executed, but it'll still be compiled along with code that will, so we'll
  // abandon its partial body, which can be invalid. Offline builds keep the partial body since they are neither
  // executed nor output when they fail.
  Bool result = !buildSession->isExecutionEntryFailed();
  Bool abandon = !result && buildSession->getBuildType() != BuildType::OFFLINE;
  if (!abandon && !generation->generateVarGroupDestruction(buildSession->getCodeGenSession(), 0)) result = false;

  if (!abandon) {
    generation->finalizeNullaryProcedure(
      buildSession->getCodeGenSession(),
      buildSession->getExecutionEntryTgFunc().get(),
      buildSession->getExecutionEntryTgContext().get()
    );
  } else {
    buildSession->getCodeGenSession()->getTg()->abandonFunctionBody(buildSession->getExecutionEntryTgFunc().get());
  }

  if (!generation->buildDependencies(buildSession->getCodeGenSession())) result = false;
  
  buildMgr->rootManager->flushNotices();

  return result;
}


Bool BuildManager::_addElementToBuild(TiObject *self, Core::Ast::Node *element, BuildSession *buildSession)
{
  PREPARE_SELF(buildMgr, BuildManager);

  auto generation = ti_cast<CodeGen::Generation>(buildMgr->generator);

  // Generate the statement.
  CodeGen::TerminalStatement terminal;
  Bool result = true;
  if (element->isDerivedFrom<Ast::Module>()) {
    result = generation->generateModule(static_cast<Ast::Module*>(element), buildSession->getCodeGenSession());
  } else if (element->isDerivedFrom<Ast::Function>()) {
    result = generation->generateFunction(static_cast<Ast::Function*>(element), buildSession->getCodeGenSession());
  } else {
    throw EXCEPTION(InvalidArgumentException, S("element"), S("Invalid element type."));
  }

  buildMgr->rootManager->flushNotices();
  return result;
}


Bool BuildManager::_addElementToExecutionEntry(TiObject *self, Core::Ast::Node *element, BuildSession *buildSession)
{
  PREPARE_SELF(buildMgr, BuildManager);
  auto generation = ti_cast<CodeGen::Generation>(buildMgr->generator);

  CodeGen::TerminalStatement terminal;
  Bool result = true;
  if (element->isDerivedFrom<Ast::Function>()) {
    throw EXCEPTION(InvalidArgumentException, S("element"), S("Invalid element type."));
  } else if (element->isDerivedFrom<Ast::Module>()) {
    result = generation->generateModuleInit(static_cast<Ast::Module*>(element), buildSession->getCodeGenSession());
  } else {
    result = generation->generateStatement(element, buildSession->getCodeGenSession(), terminal);
  }
  if (!result) buildSession->setExecutionEntryFailed(true);
  
  buildMgr->rootManager->flushNotices();
  return result;
}


void BuildManager::executeGlobalConstructors(BuildSession *buildSession)
{
  // Get the session in which global constructors were generated, if different from the given session.
  // Refer to BuildSession::globalCtorSession for more info about this.
  auto ctorBuildSession = buildSession->getGlobalCtorSession();
  if (ctorBuildSession == 0) ctorBuildSession = buildSession;

  if (ctorBuildSession->getBuildType() == BuildType::JIT) {
    for (Int index = 0; index < buildSession->getGlobalCtors()->getLength(); ++index) {
      ctorBuildSession->getBuildTarget().s_cast<LlvmCodeGen::JitBuildTarget>()->execute(
        buildSession->getGlobalCtors()->at(index).name
      );
    }
    buildSession->getGlobalCtors()->clear();
  } else if (ctorBuildSession->getBuildType() == BuildType::PREPROCESS) {
    for (Int index = 0; index < buildSession->getGlobalCtors()->getLength(); ++index) {
      ctorBuildSession->getBuildTarget().s_cast<LlvmCodeGen::LazyJitBuildTarget>()->execute(
        buildSession->getGlobalCtors()->at(index).name
      );
    }
    buildSession->getGlobalCtors()->clear();
  } else {
    throw EXCEPTION(InvalidArgumentException, S("buildSession"), S("Unexpected build type."));
  }
}


void BuildManager::executeGlobalDestructors()
{
  // Both JIT and preprocess builds generate their ctors and dtors in the preprocess session.
  auto ctors = this->preprocessBuildSession->getGlobalCtors().get();
  auto dtors = this->preprocessBuildSession->getGlobalDtors().get();
  auto buildTarget = this->preprocessBuildSession->getBuildTarget().s_cast<LlvmCodeGen::LazyJitBuildTarget>();

  for (Int i = dtors->getLength() - 1; i >= 0; --i) {
    // If the var name is found in any constructor that's still waiting in the execution queue
    // it means it needed construction but never got to it, so we should skip the destructor
    // as well.
    Bool skippedConstruction = false;
    for (Int j = 0; j < ctors->getLength(); ++j) {
      if (ctors->at(j).varNames.at(0) == dtors->at(i).varNames.at(0)) skippedConstruction = true;
    }
    if (!skippedConstruction) buildTarget->execute(dtors->at(i).name);
  }
  dtors->clear();
}


Bool BuildManager::_execute(TiObject *self, BuildSession *buildSession)
{
  PREPARE_SELF(buildMgr, BuildManager);

  buildMgr->executeGlobalConstructors(buildSession);

  // Execute the main function.
  if (buildSession->getBuildType() == BuildType::JIT) {
    buildSession->getBuildTarget().s_cast<LlvmCodeGen::JitBuildTarget>()->execute(
      buildSession->getExecutionEntryName()
    );
  } else if (buildSession->getBuildType() == BuildType::PREPROCESS) {
    buildSession->getBuildTarget().s_cast<LlvmCodeGen::LazyJitBuildTarget>()->execute(
      buildSession->getExecutionEntryName()
    );
  } else {
    throw EXCEPTION(InvalidArgumentException, S("buildSession"), S("Unexpected build type."));
  }
  return true;
}


void* BuildManager::_prepareToExecuteFunction(TiObject *self, Core::Ast::Node *element, BuildSession *buildSession)
{
  PREPARE_SELF(buildMgr, BuildManager);

  buildMgr->executeGlobalConstructors(buildSession);

  auto func = ti_cast<Ast::Function>(element);
  if (func == 0) {
    throw EXCEPTION(InvalidArgumentException, S("element"), S("Invalid element type."));
  }
  Str const &name = buildMgr->astHelper->getFunctionName(func);

  if (buildSession->getBuildType() == BuildType::JIT) {
    return buildSession->getBuildTarget().s_cast<LlvmCodeGen::JitBuildTarget>()->getFunctionPointer(name.getBuf());
  } else if (buildSession->getBuildType() == BuildType::PREPROCESS) {
    return buildSession->getBuildTarget().s_cast<LlvmCodeGen::LazyJitBuildTarget>()->getFunctionPointer(
      name.getBuf()
    );
  } else {
    throw EXCEPTION(InvalidArgumentException, S("buildSession"), S("Unexpected build type."));
  }
}


void BuildManager::_dumpLlvmIrForElement(TiObject *self, Core::Ast::Node *element, Bool debugInfo)
{
  VALIDATE_NOT_NULL(element);
  PREPARE_SELF(buildMgr, BuildManager);

  SharedPtr<BuildSession> buildSession = buildMgr->prepareBuild(BuildManager::BuildType::OFFLINE, 0);
  // Asking for debug info explicitly adds to the `debug` command line option rather than overrides it, so the option
  // still works for the callers that don't ask.
  if (debugInfo) buildSession->getBuildTarget().s_cast<LlvmCodeGen::OfflineBuildTarget>()->setDebugInfo(true);
  Bool result = true;
  if (element->isDerivedFrom<Ast::Module>()) {
    buildMgr->prepareExecutionEntry(buildSession.get());
    if (!buildMgr->addElementToExecutionEntry(element, buildSession.get())) result = false;
    if (!buildMgr->finalizeExecutionEntry(buildSession.get())) result = false;
    buildSession->getGlobalCtors()->add(CodeGen::GlobalCtorDtorInfo(buildSession->getExecutionEntryName()));
  }
  if (!buildMgr->addElementToBuild(element, buildSession.get())) result = false;

  Array<Str> globalCtorNames = BuildManager::getGlobalCtorNames(buildSession.get());
  Array<Str> globalDtorNames = BuildManager::getGlobalDtorNames(buildSession.get());

  // Dump the IR code.
  Str ir = buildSession->getBuildTarget().s_cast<LlvmCodeGen::OfflineBuildTarget>()->generateLlvmIr(
    &globalCtorNames, &globalDtorNames
  );
  if (result) {
    outStream << S("-------------------- Generated LLVM IR ---------------------\n");
    outStream << ir;
    outStream << S("------------------------------------------------------------\n");
  } else {
    outStream << S("Build Failed...\n");
    outStream << S("--------------------- Partial LLVM IR ----------------------\n");
    outStream << ir;
    outStream << S("------------------------------------------------------------\n");
  }

  buildMgr->resetBuild(buildSession.get());
}


Bool BuildManager::_buildObjectFileForElement(
  TiObject *self, Core::Ast::Node *element, Char const *objectFilename, Char const *targetTriple,
  Bool optimize
) {
  VALIDATE_NOT_NULL(element);
  PREPARE_SELF(buildMgr, BuildManager);

  SharedPtr<BuildSession> buildSession = buildMgr->prepareBuild(BuildManager::BuildType::OFFLINE, targetTriple);
  Bool result = true;
  buildSession->getBuildTarget().s_cast<LlvmCodeGen::OfflineBuildTarget>()->setOptimize(
    buildMgr->getOptimizeOverride(optimize)
  );
  if (element->isDerivedFrom<Ast::Module>()) {
    buildMgr->prepareExecutionEntry(buildSession.get());
    if (!buildMgr->addElementToExecutionEntry(element, buildSession.get())) result = false;
    if (!buildMgr->finalizeExecutionEntry(buildSession.get())) result = false;
    buildSession->getGlobalCtors()->add(CodeGen::GlobalCtorDtorInfo(buildSession->getExecutionEntryName()));
  }
  if (!buildMgr->addElementToBuild(element, buildSession.get())) result = false;

  if (result) {
    Array<Str> globalCtorNames = BuildManager::getGlobalCtorNames(buildSession.get());
    Array<Str> globalDtorNames = BuildManager::getGlobalDtorNames(buildSession.get());
    buildSession->getBuildTarget().s_cast<LlvmCodeGen::OfflineBuildTarget>()->generateObjectFile(
      objectFilename, &globalCtorNames, &globalDtorNames
    );
  }

  buildMgr->resetBuild(buildSession.get());

  return result;
}


Bool BuildManager::_checkElements(TiObject *self, Array<Core::Ast::Node*> const &elements)
{
  PREPARE_SELF(buildMgr, BuildManager);

  // Everything is built in a single offline session so shared dependencies are built once. Functions are built as
  // they are, modules get their definitions built along with their initialization statements, and any other element
  // is built as a statement. Module initializations and statements go into a single execution entry, which is only
  // created if needed, and which never gets executed.
  SharedPtr<BuildSession> buildSession = buildMgr->prepareBuild(BuildManager::BuildType::OFFLINE, 0);
  Bool result = true;
  Bool entryPrepared = false;
  for (Int i = 0; i < elements.getLength(); ++i) {
    auto element = elements(i);
    if (element == 0) continue;
    // Root elements, like the ones a root execution filter receives, wrap modules and functions in definitions.
    if (element->isDerivedFrom<Core::Ast::Definition>()) {
      auto subject = static_cast<Core::Ast::Definition*>(element)->getSubject().get();
      if (subject != 0 && (subject->isDerivedFrom<Ast::Module>() || subject->isDerivedFrom<Ast::Function>())) {
        element = subject;
      }
    }
    if (element->isDerivedFrom<Ast::Function>()) {
      if (!buildMgr->addElementToBuild(element, buildSession.get())) result = false;
      continue;
    }
    if (!entryPrepared) {
      buildMgr->prepareExecutionEntry(buildSession.get());
      entryPrepared = true;
    }
    if (element->isDerivedFrom<Ast::Module>()) {
      if (!buildMgr->addElementToBuild(element, buildSession.get())) result = false;
    }
    if (!buildMgr->addElementToExecutionEntry(element, buildSession.get())) result = false;
  }
  if (entryPrepared && !buildMgr->finalizeExecutionEntry(buildSession.get())) result = false;
  buildMgr->resetBuild(buildSession.get());
  // Elements outside the root scope, like statements built through the AST and not added to it, aren't reached by
  // resetBuild, so we'll clear their build data explicitly.
  for (Int i = 0; i < elements.getLength(); ++i) {
    buildMgr->resetBuildData(elements(i), buildSession->getExtraDataAccessor().get());
  }

  return result;
}


void BuildManager::_resetBuild(TiObject *self, BuildSession *buildSession)
{
  PREPARE_SELF(buildMgr, BuildManager);

  auto root = buildMgr->rootManager->getRootScope().get();
  buildMgr->resetBuildData(root, buildSession->getExtraDataAccessor().get());
  buildSession->getTargetGenerator()->setupBuild();
  buildSession->setExecutionEntryName(0);
  buildSession->setExecutionEntryTgFunc(TioSharedPtr::null);
  buildSession->setExecutionEntryTgContext(TioSharedPtr::null);
  buildSession->setExecutionEntryFailed(false);

  // The functions of the pending global ctors and dtors are gone if they were generated in this session.
  if (buildSession->getGlobalCtorSession() == 0) {
    buildSession->getGlobalCtors()->clear();
    buildSession->getGlobalDtors()->clear();
  }
}


void BuildManager::_resetBuildData(TiObject *self, Core::Ast::Node *node, CodeGen::CustomDataAccessor *cda)
{
  if (node == 0) return;

  PREPARE_SELF(buildMgr, BuildManager);

  cda->removeCodeGenData(node);
  cda->removeAutoCtor(node);
  cda->removeAutoCtorType(node);
  cda->removeAutoDtor(node);
  cda->removeAutoDtorType(node);
  cda->resetCodeGenFailed(node);
  cda->resetInitStatementsGenIndex(node);

  if (node->isDerivedFrom<Core::Ast::Passage>()) return;

  auto container = ti_cast<Core::Basic::Containing<Core::Ast::Node>>(node);
  if (container != 0) {
    for (Int i = 0; i < container->getElementCount(); ++i) {
      // Only owned elements are part of this tree. Others, like the cached type of a var, can be anywhere in the
      // tree, including this node's ancestors.
      if (container->getElementHoldMode(i) == HoldMode::SHARED_REF) {
        buildMgr->resetBuildData(container->getElement(i), cda);
      }
    }
  }

  auto binding = ti_cast<Core::Basic::Binding>(node);
  if (binding != 0) {
    for (Int i = 0; i < binding->getMemberCount(); ++i) {
      auto member = ti_cast<Core::Ast::Node>(binding->getMember(i));
      if (member != 0) buildMgr->resetBuildData(member, cda);
    }
  }

  auto tpl = ti_cast<Ast::Template>(node);
  if (tpl != 0) {
    for (Int i = 0; i < tpl->getInstanceCount(); ++i) {
      buildMgr->resetBuildData(tpl->getInstance(i).get(), cda);
    }
  }
}


Bool BuildManager::_computeResultType(
  TiObject *self, Core::Ast::Node *astNode, Core::Ast::Node *&result, Bool &resultIsValue
) {
  PREPARE_SELF(buildMgr, BuildManager);

  // This function can be called in the middle of other builds (during preprocessing for example), so it must not
  // touch the target nor reset any build state. An AST computation only session guarantees the former.
  CodeGen::Session session(
    buildMgr->preprocessBuildSession->getCodeGenSession(), 0, 0,
    newSObj<CodeGen::DestructionStack>(), newSObj<CodeGen::DependencyInfo>()
  );
  session.setAstComputationOnly(true);

  CodeGen::GenResult genResult;

  CodeGen::TerminalStatement terminal;
  auto generation = ti_cast<CodeGen::Generation>(buildMgr->generator);
  if (!generation->generateExpression(astNode, &session, genResult, terminal)) {
    buildMgr->rootManager->flushNotices();
    return false;
  }

  if (genResult.astType != 0) {
    result = genResult.astType;
    resultIsValue = true;
  } else {
    result = genResult.astNode;
    resultIsValue = false;
  }

  return true;
}


//==============================================================================
// Helper Functions

Array<Str> BuildManager::getGlobalCtorNames(BuildSession *buildSession)
{
  Array<Str> globalCtorNames;
  for (Int i = 0; i < buildSession->getGlobalCtors()->getLength(); ++i) {
    globalCtorNames.add(buildSession->getGlobalCtors()->at(i).name);
  }
  return globalCtorNames;
}


Array<Str> BuildManager::getGlobalDtorNames(BuildSession *buildSession)
{
  Array<Str> globalDtorNames;
  for (Int i = 0; i < buildSession->getGlobalDtors()->getLength(); ++i) {
    globalDtorNames.add(buildSession->getGlobalDtors()->at(i).name);
  }
  return globalDtorNames;
}

} // namespace
