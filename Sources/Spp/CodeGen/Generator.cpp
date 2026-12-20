/**
 * @file Spp/CodeGen/Generator.cpp
 * Contains the implementation of class Spp::CodeGen::Generator.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "spp.h"

namespace Spp::CodeGen
{

//==============================================================================
// Initialization Functions

void Generator::initBindings()
{
  auto generation = ti_cast<Generation>(this);

  generation->generateModules = &Generator::_generateModules;
  generation->generateModule = &Generator::_generateModule;
  generation->generateModuleInit = &Generator::_generateModuleInit;
  generation->generateFunction = &Generator::_generateFunction;
  generation->generateFunctionDecl = &Generator::_generateFunctionDecl;
  generation->prepareNullaryProcedure = &Generator::_prepareNullaryProcedure;
  generation->finalizeNullaryProcedure = &Generator::_finalizeNullaryProcedure;
  generation->generateUserTypeBody = &Generator::_generateUserTypeBody;
  generation->generateVarDef = &Generator::_generateVarDef;
  generation->generateTempVar = &Generator::_generateTempVar;
  generation->generateVarInitialization = &Generator::_generateVarInitialization;
  generation->generateMemberVarInitialization = &Generator::_generateMemberVarInitialization;
  generation->generateVarDestruction = &Generator::_generateVarDestruction;
  generation->generateMemberVarDestruction = &Generator::_generateMemberVarDestruction;
  generation->registerDestructor = &Generator::_registerDestructor;
  generation->generateVarGroupDestruction = &Generator::_generateVarGroupDestruction;
  generation->generateStatementBlock = &Generator::_generateStatementBlock;
  generation->generateStatement = &Generator::_generateStatement;
  generation->generateExpression = &Generator::_generateExpression;
  generation->generateCast = &Generator::_generateCast;
  generation->generateFunctionCall = &Generator::_generateFunctionCall;
  generation->getGeneratedType = &Generator::_getGeneratedType;
  generation->getTypeAllocationSize = &Generator::_getTypeAllocationSize;
  generation->addThisDefinition = &Generator::_addThisDefinition;
  generation->buildDependencies = &Generator::_buildDependencies;
}


//==============================================================================
// Code Generation Functions

Bool Generator::_generateModules(TiObject *self, Core::Ast::Scope *root, Session *session)
{
  PREPARE_SELF(generation, Generation);

  Bool result = true;
  for (Int i = 0; i < root->getCount(); ++i) {
    auto def = ti_cast<Core::Ast::Definition>(root->getElement(i));
    if (def != 0) {
      auto module = def->getSubject().ti_cast_get<Spp::Ast::Module>();
      if (module != 0) {
        if (!generation->generateModule(module, session)) result = false;
      }
    }
  }

  return result;
}


Bool Generator::_generateModule(TiObject *self, Spp::Ast::Module *astModule, Session *session)
{
  PREPARE_SELF(generation, Generation);
  PREPARE_SELF(generator, Generator);
  Bool result = true;
  for (Int i = 0; i < astModule->getCount(); ++i) {
    auto obj = astModule->getElement(i);
    auto def = ti_cast<Core::Ast::Definition>(obj);
    if (def != 0) {
      auto target = def->getSubject().get();
      if (target->isDerivedFrom<Spp::Ast::Module>()) {
        if (!generation->generateModule(static_cast<Spp::Ast::Module*>(target), session)) result = false;
      } else if (target->isDerivedFrom<Spp::Ast::Function>()) {
        if (!generation->generateFunction(static_cast<Spp::Ast::Function*>(target), session)) result = false;
      } else if (target->isDerivedFrom<Spp::Ast::UserType>()) {
        if (!generation->generateUserTypeBody(static_cast<Spp::Ast::UserType*>(target), session)) result = false;
        // TODO: Generate member functions and sub-types.
      } else if (generator->getAstHelper()->isInMemVariable(target)) {
        // Generate global variable.
        if (!generation->generateVarDef(def, session)) {
          result = false;
        }
      }
    } else if (obj->isDerivedFrom<Core::Ast::Bridge>()) {
      if (!generator->astHelper->validateUseStatement(static_cast<Core::Ast::Bridge*>(obj))) result = false;
    }
  }
  return result;
}


Bool Generator::_generateModuleInit(TiObject *self, Spp::Ast::Module *astModule, Session *session)
{
  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);
  auto startIndex = session->getEda()->getInitStatementsGenIndex(astModule);
  Bool retVal = true;
  Int i;
  for (i = startIndex; i < astModule->getCount(); ++i) {
    auto obj = astModule->getElement(i);
    if (obj->isDerivedFrom<Core::Ast::Definition>()) {
      auto definition = static_cast<Core::Ast::Definition*>(obj);
      if (definition->getSubject().ti_cast_get<Spp::Ast::Module>() == 0) continue;
    }
    TerminalStatement terminal;
    if (!generation->generateStatement(obj, session, terminal)) retVal = false;
  }
  session->getEda()->setInitStatementsGenIndex(astModule, i);
  return retVal;
}


Bool Generator::_generateFunction(TiObject *self, Spp::Ast::Function *astFunc, Session *session)
{
  PREPARE_SELF(generator, Generator);
  auto generation = ti_cast<Generation>(generator);

  // Have we previously failed to build this function?
  if (session->getEda()->didCodeGenFail(astFunc)) return false;

  auto tgFunc = session->getEda()->tryGetCodeGenData<TiObject>(astFunc);
  if (tgFunc == 0) {
    if (!generation->generateFunctionDecl(astFunc, session)) return false;
    tgFunc = session->getEda()->getCodeGenData<TiObject>(astFunc);
  }

  auto astBlock = astFunc->getBody().get();
  if (astBlock != 0 && session->getEda()->tryGetCodeGenData<TiObject>(astBlock) == 0) {
    LOG(
      Spp::LogLevel::CODEGEN, S("Generating function body: ") << generator->astHelper->getFunctionName(astFunc)
    );

    SharedPtr<TiInt> buildId = newSObj<TiInt>(session->getBuildId());
    session->getEda()->setBuildId(astFunc, buildId);

    // Code built later still runs after build errors, so a function that fails to build is marked as failed to
    // prevent that code from calling it, and its partial body, which can be invalid, is abandoned rather than
    // finished. Offline builds are neither executed nor output when they fail, so they keep the partial body for
    // inspecting the partial IR.
    auto keepPartialBody = session->isOfflineExecution();
    auto markFailed = [=]()->Bool {
      if (!keepPartialBody) session->getEda()->setCodeGenFailed(astFunc, true);
      session->getEda()->removeBuildId(astFunc);
      return false;
    };
    auto abandonBody = [=]()->Bool {
      if (!keepPartialBody) session->getTg()->abandonFunctionBody(tgFunc);
      return markFailed();
    };

    if (generator->astProcessor != 0) {
      if (!generator->astProcessor->processFunctionBody(astFunc)) return abandonBody();
    }

    auto astFuncType = astFunc->getType().get();
    auto tgFuncType = session->getEda()->tryGetCodeGenData<TiObject>(astFuncType);
    ASSERT(tgFuncType != 0);

    auto astArgs = astFuncType->getArgTypes().get();
    auto astRetTypeRef = astFuncType->getRetType().get();
    Ast::Type *astRetType = astFuncType->traceRetType(generator->astHelper);

    // Prepare the function body.
    SharedList<TiObject> tgVars;
    TioSharedPtr tgContext;
    session->getTg()->setFunctionDebugInfo(tgFunc, generator->astHelper->getFunctionName(astFunc), astFunc);
    if (!session->getTg()->prepareFunctionBody(tgFunc, tgFuncType, &tgVars, tgContext)) return abandonBody();

    auto destructionStack = newSObj<DestructionStack>();
    auto dependencyInfo = newSObj<DependencyInfo>();
    Session childSession(session, tgContext.get(), tgContext.get(), destructionStack, dependencyInfo);

    // Store the generated ret value reference, if needed.
    if (astRetType->getInitializationMethod(generator->astHelper) != Ast::TypeInitMethod::NONE) {
      session->getEda()->setCodeGenData(astRetTypeRef, tgVars.get(0));
      tgVars.remove(0);
    }

    // Store the generated data.
    session->getEda()->setCodeGenData(astBlock, tgContext);
    for (Int i = 0; i < tgVars.getCount(); ++i) {
      auto argType = astArgs->getElement(i);
      if (argType->isDerivedFrom<Ast::ArgPack>()) {
        // If this is the var arg pack, then it should already be initialized for us.
        session->getEda()->setCodeGenData(argType, tgVars.get(i));
        Ast::setAstType(argType, generator->astHelper->getCharType());
        break;
      }
      auto argAstType = Ast::getAstType(argType);
      auto argTgType = session->getEda()->getCodeGenData<TiObject>(argAstType);
      TioSharedPtr argTgVar;
      if (!session->getTg()->generateLocalVariable(
        tgContext.get(), argTgType, astArgs->getElementKey(i), 0, argTgVar
      )) {
        return abandonBody();
      }
      session->getEda()->setCodeGenData(argType, argTgVar);
      session->getTg()->setVariableDebugInfo(
        tgContext.get(), argTgVar.get(), astArgs->getElementKey(i), argTgType, argType, i + 1
      );
      Ast::Type *argSourceAstType;
      if (argAstType->getInitializationMethod(generator->astHelper) != Ast::TypeInitMethod::NONE) {
        argSourceAstType = generator->astHelper->getReferenceTypeFor(argAstType, Ast::ReferenceMode::IMPLICIT);
      } else {
        argSourceAstType = argAstType;
      }
      SharedList<TiObject> initTgVals;
      PlainList<Spp::Ast::Type> initAstTypes;
      PlainList<Core::Ast::Node> initAstNodes;
      initTgVals.clear();
      initTgVals.add(tgVars.get(i));
      initAstTypes.clear();
      initAstTypes.add(argSourceAstType);
      initAstNodes.clear();
      initAstNodes.add(argType);
      TioSharedPtr argTgVarRef;
      if (!session->getTg()->generateVarReference(tgContext.get(), argTgType, argTgVar.get(), argTgVarRef)) {
        return abandonBody();
      }
      if (!generation->generateVarInitialization(
        argAstType, argTgVarRef.get(), argType,
        &initAstNodes, &initAstTypes, &initTgVals, &childSession
      )) {
        return abandonBody();
      }
      generation->registerDestructor(argType, argAstType, argTgVar, childSession.getDestructionStack().get());
    }

    // Inject `this` into the body of member functions so that members can be accessed without `this.`. The injected
    // definition gets a name of its own so that `this` itself still resolves to the arg.
    auto astBodyBlock = ti_cast<Ast::Block>(astBlock);
    if (
      astBodyBlock != 0 && astFuncType->isMember() && tgVars.getCount() > 0 &&
      !astArgs->getElement(0)->isDerivedFrom<Ast::ArgPack>()
    ) {
      auto thisRefType = ti_cast<Ast::ReferenceType>(Ast::getAstType(astArgs->getElement(0)));
      auto thisContentType = thisRefType == 0 ? 0 : thisRefType->getContentType(generator->astHelper);
      if (thisContentType != 0 && thisContentType->isDerivedFrom<Ast::UserType>()) {
        generation->addThisDefinition(
          astBodyBlock, S("__this__"),
          generator->astHelper->getReferenceTypeFor(thisContentType, Ast::ReferenceMode::EXPLICIT), false,
          tgVars.get(0), &childSession
        );
      }
    }

    // Generate the function's statements.
    TerminalStatement terminal;
    auto retVal = generation->generateStatementBlock(astBlock, &childSession, terminal);

    // Does this function need to return a value?
    if (!generator->astHelper->isVoid(astRetType) && terminal != TerminalStatement::YES) {
      // A block could have been terminated by a block or continue statement instead of a return, but that's fine
      // since top level breaks and returns will raise an error anyway.
      generator->rootManager->getNoticeStore()->add(
        newSObj<Spp::Notices::MissingReturnStatementNotice>(Core::Ast::findSourceLocation(astFunc))
      );
      retVal = false;
    }

    // If there wasn't a return statement then we should destruct the variables.
    auto abandon = !retVal && !keepPartialBody;
    if (!abandon && terminal != TerminalStatement::YES) {
      // Destruct function args first, then return.
      if (!generation->generateVarGroupDestruction(&childSession, 0)) retVal = false;
    }

    // Finalize the body.
    if (abandon) {
      session->getTg()->abandonFunctionBody(tgFunc);
    } else if (!session->getTg()->finishFunctionBody(tgFunc, tgFuncType, &tgVars, tgContext.get())) {
      retVal = false;
    }

    // Build dependencies, even if this function failed, to report their errors. If a dependency fails, this function
    // is marked as failed as well since it would call that dependency, but its body is still valid.
    if (!generation->buildDependencies(&childSession)) retVal = false;

    if (!retVal) return markFailed();
    session->getEda()->removeBuildId(astFunc);
    return true;
  }
  return true;
}


Bool Generator::_generateFunctionDecl(TiObject *self, Spp::Ast::Function *astFunc, Session *session)
{
  PREPARE_SELF(generator, Generator);

  if (session->isAstComputationOnly()) return true;

  // A function that failed to build can't be referenced, since code built later still runs after build errors. The
  // error was already reported when the function failed.
  if (session->getEda()->didCodeGenFail(astFunc)) return false;

  auto tgFunc = session->getEda()->tryGetCodeGenData<TiObject>(astFunc);
  if (tgFunc != 0) return true;

  // Generate function type.
  TiObject *tgFunctionType;
  if (!generator->typeGenerator->getGeneratedType(
    astFunc->getType().get(), ti_cast<Generation>(self), session, tgFunctionType, 0
  )) {
    return false;
  }

  // Generate the function object.
  Str name = generator->astHelper->getFunctionName(astFunc);
  TioSharedPtr tgFuncResult;
  if (!session->getTg()->generateFunctionDecl(name, tgFunctionType, tgFuncResult)) return false;
  if (astFunc->getInlined() && !session->getTg()->setFunctionInlined(tgFuncResult.get(), true)) return false;
  session->getEda()->setCodeGenData(astFunc, tgFuncResult);

  // TODO: Do we need these attributes?
  // if (astFunc->getBody() == 0) {
  //   llvmFunc->addFnAttr(llvm::Attribute::NoCapture);
  //   llvmFunc->addFnAttr(llvm::Attribute::NoUnwind);
  // }

  return true;
}


void Generator::_prepareNullaryProcedure(
  TiObject *self, Char const *funcName, Session *session, TioSharedPtr &tgFunc, TioSharedPtr &tgContext
) {
  auto tgFuncType = session->getTg()->getNullaryProcedureType();
  if (tgFuncType == 0) {
    throw EXCEPTION(GenericException, S("Failed to get nullary procedure type."));
  };
  if (!session->getTg()->generateFunctionDecl(funcName, tgFuncType, tgFunc)) {
    throw EXCEPTION(GenericException, S("Failed to generate function declaration for nullary procedure."));
  }
  // This function has no source code of its own, so debug info is based on the statements that end up in it.
  session->getTg()->setFunctionDebugInfo(tgFunc.get(), funcName, 0);
  SharedList<TiObject> args;
  if (!session->getTg()->prepareFunctionBody(tgFunc.get(), tgFuncType, &args, tgContext)) {
    throw EXCEPTION(GenericException, S("Failed to prepare function body for root scope execution."));
  }
}


void Generator::_finalizeNullaryProcedure(TiObject *self, Session *session, TiObject *tgFunc, TiObject *tgContext)
{
  auto tgFuncType = session->getTg()->getNullaryProcedureType();
  if (tgFuncType == 0) {
    throw EXCEPTION(GenericException, S("Failed to get nullary procedure type."));
  };
  SharedList<TiObject> args;
  if (!session->getTg()->finishFunctionBody(tgFunc, tgFuncType, &args, tgContext)) {
    throw EXCEPTION(GenericException, S("Failed to finalize function body for nullary procedure."));
  }
}


Bool Generator::_generateUserTypeBody(TiObject *self, Spp::Ast::UserType *astType, Session *session)
{
  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  TiObject *tgType;
  if (!generator->typeGenerator->getGeneratedType(astType, generation, session, tgType, 0)) return false;
  ASSERT(tgType != 0);

  // Prepare struct members.
  auto body = astType->getBody().get();
  if (body == 0) {
    throw EXCEPTION(GenericException, S("User type missing body block."));
  }

  // Generate member functions and sub types.
  Bool result = true;
  for (Int i = 0; i < body->getCount(); ++i) {
    auto obj = body->getElement(i);
    if (obj != 0) {
      if (obj->isDerivedFrom<Core::Ast::Bridge>()) {
        if (!generator->astHelper->validateUseStatement(static_cast<Core::Ast::Bridge*>(obj))) result = false;
        continue;
      }
      // TODO: Generate member functions.
      // TODO: Generate subtypes.
    }
  }
  if (!result) return false;

  return true;
}


Bool Generator::_generateVarDef(TiObject *self, Core::Ast::Definition *definition, Session *session)
{
  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  auto astVar = definition->getSubject().get();
  auto tgVar = session->getEda()->tryGetCodeGenData<TiObject>(astVar);

  // A global var that failed to initialize can't be used, since code built later still runs after build errors. The
  // error was already reported when the initialization failed.
  if (
    generator->getAstHelper()->getVariableDomain(definition) == Ast::DefinitionDomain::GLOBAL &&
    (generator->getGlobalVarState(session, definition) & GlobalVarState::INITIALIZATION_FAILED) != 0
  ) {
    return false;
  }

  if (tgVar == 0) {
    // Have we previously tried to build this var?
    if (session->getEda()->didCodeGenFail(astVar)) return false;

    // Get initialization params, if any.
    Core::Ast::Node *astTypeRef;
    Core::Ast::Node *astParams = generator->astHelper->getVarInitArgs(astVar, astTypeRef);
    auto initVarByCopy = generator->astHelper->isVarInitByCopy(astVar);

    // Generate the type of the variable.
    Ast::Type *astType;
    TiObject *tgType;
    if (!generator->typeGenerator->getGeneratedType(astTypeRef, generation, session, tgType, &astType)) {
      session->getEda()->setCodeGenFailed(astVar, true);
      return false;
    }
    if (!generator->astHelper->isValidValueType(astType)) {
      generator->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::InvalidValueTypeNotice>(Core::Ast::findSourceLocation(definition))
      );
      session->getEda()->setCodeGenFailed(astVar, true);
      return false;
    }

    // Also generate the reference type of this type.
    Ast::Type *astRefType = generator->astHelper->getPointerTypeFor(astType);
    if (astRefType == 0) {
      throw EXCEPTION(GenericException, S("Could not find reference type for the given var type."));
    }
    TiObject *tgRefType;
    if (!generator->typeGenerator->getGeneratedType(astRefType, generation, session, tgRefType, 0)) {
      throw EXCEPTION(GenericException, S("Failed to generate pointer type for the given var type."));
    }

    Ast::setAstType(astVar, astType);

    if (generator->getAstHelper()->getVariableDomain(definition) == Ast::DefinitionDomain::GLOBAL) {
      auto state = generator->getGlobalVarState(session, definition);
      if ((state & (GlobalVarState::INITIALIZING | GlobalVarState::TERMINATING)) != 0) {
        throw EXCEPTION(GenericException, S("Global var being initialized/terminated before being code generated."));
      }

      // Generate a global or a static variable.
      Str name = generator->getGlobalVarMangledName(definition);
      TioSharedPtr tgGlobalVar;

      // Generate the default value.
      TioSharedPtr tgDefaultValue;
      if (session->isOfflineExecution()) {
        if (!generator->typeGenerator->generateDefaultValue(astType, generation, session, tgDefaultValue)) {
          session->getEda()->setCodeGenFailed(astVar, true);
          return false;
        }
      }
      // Create the llvm global var.
      if (!session->getTg()->generateGlobalVariable(tgType, name, tgDefaultValue.get(), tgGlobalVar)) {
        session->getEda()->setCodeGenFailed(astVar, true);
        return false;
      }
      session->getEda()->setCodeGenData(astVar, tgGlobalVar);
      session->getTg()->setGlobalVariableDebugInfo(tgGlobalVar.get(), definition->getName().get(), tgType, definition);

      if (!session->isOfflineExecution()) {
        Int itemIndex = generator->globalItemRepo->findItem(name);
        if (itemIndex == -1) {
          // Add an entry for the variable in the repo.
          Word size;
          if (!generator->typeGenerator->getTypeAllocationSize(astType, generation, session, size)) {
            session->getEda()->setCodeGenFailed(astVar, true);
            return false;
          }
          generator->globalItemRepo->addItem(name, size);
        }
      }

      // Determine whether the variable initialization is high priority.
      // TODO: Switch to using an integer priority value instead of the boolean priority.
      auto highPriority = definition->getMetadata(S("priority")) != 0;;

      if (
        astParams != 0 ||
        astType->getInitializationMethod(generator->astHelper) != Ast::TypeInitMethod::NONE
      ) {
        if ((state & GlobalVarState::INITIALIZED) == 0) {
          session->getGlobalVarInitializationDeps()->add(astVar, highPriority);
        }
      }

      if (astType->getDestructionMethod(generator->astHelper) != Ast::TypeInitMethod::NONE) {
        if ((state & GlobalVarState::TERMINATED) == 0) {
          session->getGlobalVarDestructionDeps()->add(astVar, highPriority);
        }
      }
    } else {
      // Generate a local variable.

      // At this point we should already have a TG context.
      if (session->getTgAllocContext() == 0) {
        throw EXCEPTION(GenericException, S("Missing TG allocation context."));
      }

      // Create the target local var.
      TioSharedPtr tgLocalVar;
      if (!session->getTg()->generateLocalVariable(
        session->getTgAllocContext(), tgType, definition->getName().get(), 0, tgLocalVar)
      ) {
        session->getEda()->setCodeGenFailed(astVar, true);
        return false;
      }
      session->getEda()->setCodeGenData(astVar, tgLocalVar);
      session->getTg()->setVariableDebugInfo(
        session->getTgAllocContext(), tgLocalVar.get(), definition->getName().get(), tgType, definition, 0
      );

      // Initialize the variable.
      // TODO: Should we use default values with local variables?
      // TioSharedPtr tgDefaultValue;
      // if (!astType->isDerivedFrom<Ast::ArrayType>() && !astType->isDerivedFrom<Ast::UserType>()) {
      //   if (!generator->typeGenerator->generateDefaultValue(
      //     astType, generation, session, tgDefaultValue
      //   )) return false;
      // }
      TioSharedPtr tgLocalVarRef;
      if (!session->getTg()->generateVarReference(session->getTgContext(), tgType, tgLocalVar.get(), tgLocalVarRef)) {
        return false;
      }

      session->getDestructionStack()->pushScope();

      SharedList<TiObject> initTgVals;
      PlainList<Spp::Ast::Type> initAstTypes;
      PlainList<Core::Ast::Node> initAstNodes;
      if (astParams != 0) {
        if (!generator->expressionGenerator->generateParams(
          astParams, generation, session, &initAstNodes, &initAstTypes, &initTgVals
        )) {
          session->getDestructionStack()->popScope();
          return false;
        }
      }
      if (initVarByCopy && astParams != 0) {
        SharedList<TiObject> emptyTgVals;
        PlainList<Spp::Ast::Type> emptyAstTypes;
        PlainList<Core::Ast::Node> emptyAstNodes;
        if (!generation->generateVarInitialization(
          astType, tgLocalVarRef.get(), definition, &emptyAstNodes, &emptyAstTypes, &emptyTgVals, session
        )) {
          session->getDestructionStack()->popScope();
          return false;
        }
        GenResult result;
        if (!generator->expressionGenerator->generateVarAssignment(
          astVar, astType, tgLocalVarRef.get(),
          initAstNodes.get(0), initAstTypes.get(0), initTgVals.get(0).get(),
          generation, session, result
        )) {
          session->getDestructionStack()->popScope();
          return false;
        }
      } else {
        if (!generation->generateVarInitialization(
          astType, tgLocalVarRef.get(), definition, &initAstNodes, &initAstTypes, &initTgVals, session
        )) {
          session->getDestructionStack()->popScope();
          return false;
        }
      }

      if (!generation->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-1))) {
        session->getDestructionStack()->popScope();
        return false;
      }
      session->getDestructionStack()->popScope();

      generation->registerDestructor(astVar, astType, tgLocalVar, session->getDestructionStack().get());
    }
  } else {
    // Check against circular dependency of global var initialization or if we need to initialize
    // a global variable.
    if (generator->getAstHelper()->getVariableDomain(definition) == Ast::DefinitionDomain::GLOBAL) {
      auto state = generator->getGlobalVarState(session, definition);
      // Are we in a circular initialization? Using a var while its destructor is being built is fine since the var is
      // already initialized by then, e.g. a destructor of a class that accesses a global object of the same class.
      if ((state & GlobalVarState::INITIALIZING) != 0) {
        generator->astHelper->getNoticeStore()->add(
          newSObj<Spp::Notices::CircularGlobalVarInitNotice>(
            Core::Ast::findSourceLocation(definition)
          )
        );
        return false;
      }
      // Is the destructor of another var, which is being built inside the destructor of this var, using this var?
      // Destructors are built inside the destructors that need them, so this means this var's destructor and the other
      // var's destructor need each other. This can be a false alarm if there is a constructor in between, since a var
      // used by a constructor isn't needed during destruction, but it's not worth the extra complexity to detect that.
      if (
        (state & GlobalVarState::TERMINATING) != 0 &&
        generator->innermostGlobalVarBeingDestructed != 0 && generator->innermostGlobalVarBeingDestructed != astVar
      ) {
        generator->astHelper->getNoticeStore()->add(
          newSObj<Spp::Notices::CircularGlobalVarDestructionNotice>(
            Core::Ast::findSourceLocation(definition)
          )
        );
        return false;
      }
      // Do we need to initialize this variable?
      if ((state & GlobalVarState::INITIALIZED) == 0) {
        Core::Ast::Node *astTypeRef;
        auto astParams = generator->astHelper->getVarInitArgs(astVar, astTypeRef);
        auto astType = generator->astHelper->traceType(astVar);
        if (
          astParams != 0 ||
          astType->getInitializationMethod(generator->astHelper) != Ast::TypeInitMethod::NONE
        ) {
          // Determine whether the variable initialization is high priority.
          // TODO: Switch to using an integer priority value instead of the boolean priority.
          auto highPriority = definition->getMetadata(S("priority")) != 0;;
          session->getGlobalVarInitializationDeps()->add(static_cast<Core::Ast::Node*>(astVar), highPriority);
        }
      }
      // Do we need to build the destructor of this variable? If so then it needs to be built before the destructor of
      // the variable that is using it, if any, so that the used variable gets destructed after its user.
      if ((state & (GlobalVarState::TERMINATING | GlobalVarState::TERMINATED)) == 0) {
        auto astType = generator->astHelper->traceType(astVar);
        if (astType->getDestructionMethod(generator->astHelper) != Ast::TypeInitMethod::NONE) {
          auto highPriority = definition->getMetadata(S("priority")) != 0;
          session->getGlobalVarDestructionDeps()->add(static_cast<Core::Ast::Node*>(astVar), highPriority);
        }
      }
    }
  }

  return true;
}


Bool Generator::_generateTempVar(
  TiObject *self, Core::Ast::Node *astNode, Spp::Ast::Type *astType, Session *session, Bool initialize,
  TioSharedPtr &tgVar
) {
  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  // Generate the type of the variable.
  TiObject *tgType;
  if (!generator->typeGenerator->getGeneratedType(astType, generation, session, tgType, 0)) return false;

  // Also generate the reference type of this type.
  Ast::Type *astRefType = generator->astHelper->getPointerTypeFor(astType);
  if (astRefType == 0) {
    throw EXCEPTION(GenericException, S("Could not find reference type for the given var type."));
  }
  TiObject *tgRefType;
  if (!generator->typeGenerator->getGeneratedType(astRefType, generation, session, tgRefType, 0)) {
    throw EXCEPTION(GenericException, S("Failed to generate pointer type for the given var type."));
  }

  // Ast::setAstType(astNode, astType);

  Core::Ast::Definition tempDef;
  tempDef.setOwner(astNode->getOwner());

  // At this point we should already have a TG context.
  if (session->getTgAllocContext() == 0) {
    throw EXCEPTION(GenericException, S("Missing TG allocation context."));
  }

  // Create the llvm local var.
  Str name = generator->getTempVarName();
  if (!session->getTg()->generateLocalVariable(session->getTgAllocContext(), tgType, name, 0, tgVar)) {
    return false;
  }

  if (initialize) {
    // Initialize the variable.
    // TODO: Should we use default values with local variables?
    // TioSharedPtr tgDefaultValue;
    // if (!astType->isDerivedFrom<Ast::ArrayType>() && !astType->isDerivedFrom<Ast::UserType>()) {
    //   if (!generator->typeGenerator->generateDefaultValue(
    //     astType, generation, tg, tgContext, tgDefaultValue
    //   )) return false;
    // }
    TioSharedPtr tgVarRef;
    if (!session->getTg()->generateVarReference(session->getTgContext(), tgType, tgVar.get(), tgVarRef)) {
      return false;
    }
    SharedList<TiObject> initTgVals;
    PlainList<Spp::Ast::Type> initAstTypes;
    PlainList<Core::Ast::Node> initAstNodes;
    if (!generation->generateVarInitialization(
      astType, tgVar.get(), astNode, &initAstNodes, &initAstTypes, &initTgVals, session
    )) return false;

    generation->registerDestructor(astNode, astType, tgVar, session->getDestructionStack().get());
  }

  return true;
}


Bool Generator::_generateVarInitialization(
  TiObject *self, Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode,
  PlainList<Core::Ast::Node> *paramAstNodes, PlainList<Spp::Ast::Type> *paramAstTypes,
  SharedList<TiObject> *paramTgValues, Session *session
) {
  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  // Do we have custom initialization?
  if (varAstType->getInitializationMethod(generator->getAstHelper()) != Ast::TypeInitMethod::NONE) {
    TiObject *tgAutoCtor;
    if (!generator->typeGenerator->getGeneratedTypeAutoCtor(varAstType, generation, session, tgAutoCtor)) return false;
    // Call automatic constructors, if any.
    if (tgAutoCtor != 0) {
      PlainList<TiObject> autoTgValues({ tgVarRef });
      TioSharedPtr dummy;
      if (!session->getTg()->generateFunctionCall(session->getTgContext(), tgAutoCtor, &autoTgValues, dummy)) {
        return false;
      }
    }

    // Add `this` to parameter list.
    auto varPtrAstType = generator->getAstHelper()->getReferenceTypeFor(varAstType, Ast::ReferenceMode::IMPLICIT);

    // Do we have constructors matching the given vars?
    static Core::Ast::Identifier ref({{ S("value"), TiStr(S("~init")) }});
    Ast::CalleeLookupRequest lookupRequest;
    lookupRequest.astNode = astNode;
    lookupRequest.setObjectTarget(varAstType, varPtrAstType);
    lookupRequest.remainingInjectionLevels = 0;
    lookupRequest.ref = &ref;
    lookupRequest.argTypes = paramAstTypes;
    lookupRequest.op = S("~init");
    Ast::CalleeLookupResult lookupResult;
    generator->calleeTracer->lookupCallee(lookupRequest, lookupResult);
    if (lookupResult.isSuccessful() && lookupResult.stack.getLength() == 1) {
      auto callee = lookupResult.stack(lookupResult.stack.getLength() - 1);
      // Prepare the arguments to send.
      paramAstNodes->insertElement(0, astNode);
      paramAstTypes->insertElement(0, varPtrAstType);
      paramTgValues->insertElement(0, tgVarRef);
      if (!generator->getExpressionGenerator()->prepareFunctionParams(
        static_cast<Ast::Function*>(callee.obj)->getType().get(), generation, session,
        paramAstNodes, paramAstTypes, paramTgValues
      )) return false;
      // Call the found constructor.
      GenResult result;
      return generator->getExpressionGenerator()->generateFunctionCall(
        astNode, static_cast<Ast::Function*>(callee.obj), paramAstTypes, paramTgValues, generation, session, result
      );
    } else if (
      lookupResult.notice != 0 && lookupResult.notice->isDerivedFrom<Spp::Notices::MultipleCalleeMatchNotice>()
    ) {
      // More than one constructor matches equally well, which is more specific than a missing constructor. The
      // lookup request has no source location since we used a synthesized reference, so we use the node itself.
      lookupResult.notice->setSourceLocation(Core::Ast::findSourceLocation(astNode));
      generator->rootManager->getNoticeStore()->add(lookupResult.notice);
      return false;
    } else if (
      paramAstTypes->getCount() != 0 ||
      generator->getSeeker()->tryGet(&ref, varAstType, Core::Ast::Seeker::Flags::SKIP_OWNERS) != 0
    ) {
      // We have custom initialization but no constructors match the given params.
      generator->rootManager->getNoticeStore()->add(newSObj<Spp::Notices::TypeMissingMatchingInitOpNotice>(
        Core::Ast::findSourceLocation(astNode)
      ));
      return false;
    }
  } else {
    // Else do we have a single arg? If so, cast then copy.
    if (paramAstTypes->getCount() == 1) {
      // Cast the value to var type.
      auto paramAstType = generator->getAstHelper()->traceType(paramAstTypes->getElement(0));
      ASSERT(paramAstType);
      GenResult castedValue;
      if (!generation->generateCast(
        session, paramAstType, varAstType, paramAstNodes->getElement(0),
        paramTgValues->getElement(0), true, castedValue)
      ) {
        generator->rootManager->getNoticeStore()->add(newSObj<Spp::Notices::TypeMissingMatchingInitOpNotice>(
          Core::Ast::findSourceLocation(paramAstNodes->getElement(0))
        ));
        return false;
      }

      // Copy the value into the var.
      TiObject *varTgType;
      if (!generation->getGeneratedType(varAstType, session, varTgType, 0)) return false;
      TioSharedPtr assignTgRes;
      if (!session->getTg()->generateAssign(
        session->getTgContext(), varTgType, castedValue.targetData.get(), tgVarRef, assignTgRes
      )) {
        return false;
      }
    } else if (paramAstTypes->getCount() > 0) {
      generator->rootManager->getNoticeStore()->add(newSObj<Spp::Notices::TypeMissingMatchingInitOpNotice>(
        Core::Ast::findSourceLocation(astNode)
      ));
      return false;
    }
  }

  return true;
}


Bool Generator::_generateMemberVarInitialization(
  TiObject *self, Core::Ast::Node *astMemberNode, Session *session
) {
  if (session->getTgSelf() == 0 || session->getAstSelfType() == 0) {
    throw EXCEPTION(GenericException, S("Missing self while tring to initialize object member variables."));
  }

  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  // Get initialization params, if any.
  Core::Ast::Node *astTypeRef;
  auto astParams = generator->astHelper->getVarInitArgs(astMemberNode, astTypeRef);
  auto initVarByCopy = generator->astHelper->isVarInitByCopy(astMemberNode);

  // Get the member generated value and type.
  auto tgMemberVar = session->getEda()->tryGetCodeGenData<TiObject>(astMemberNode);
  if (tgMemberVar == 0) {
    // This situation will only happen if we have circular code generation.
    generator->astHelper->getNoticeStore()->add(newSObj<Spp::Notices::CircularUserTypeCodeGenNotice>(
      Core::Ast::findSourceLocation(astMemberNode)
    ));
    return false;
  }
  auto astMemberType = Ast::getAstType(astMemberNode);
  auto paramPass = ti_cast<Core::Ast::ParamPass>(astMemberNode);
  if ((!paramPass || paramPass->getType() != Core::Ast::BracketType::ROUND) && astParams == 0) {
    if (astMemberType->getInitializationMethod(generator->getAstHelper()) == Ast::TypeInitMethod::NONE) {
      return true;
    }
  }
  TiObject *tgMemberType;
  if (!generation->getGeneratedType(astMemberType, session, tgMemberType, 0)) return false;

  // Get the struct ptr TG type.
  Core::Ast::Node *astSelfPtrType = generator->astHelper->getPointerTypeFor(session->getAstSelfType());
  TiObject *tgStructType;
  if (!generation->getGeneratedType(astSelfPtrType, session, tgStructType, 0)) return false;

  // Generate member access.
  TioSharedPtr tgMemberVarRef;
  if (!session->getTg()->generateMemberVarReference(
    session->getTgContext(), tgStructType, tgMemberType, tgMemberVar, session->getTgSelf().get(), tgMemberVarRef
  )) {
    return false;
  }

  session->getDestructionStack()->pushScope();

  // Initialize the member variable.
  SharedList<TiObject> initTgVals;
  PlainList<Spp::Ast::Type> initAstTypes;
  PlainList<Core::Ast::Node> initAstNodes;
  if (astParams != 0) {
    if (!generator->expressionGenerator->generateParams(
      astParams, generation, session, &initAstNodes, &initAstTypes, &initTgVals
    )) {
      session->getDestructionStack()->popScope();
      return false;
    }
  }
  if (initVarByCopy && astParams != 0) {
    SharedList<TiObject> emptyTgVals;
    PlainList<Spp::Ast::Type> emptyAstTypes;
    PlainList<Core::Ast::Node> emptyAstNodes;
    if (!generation->generateVarInitialization(
      astMemberType, tgMemberVarRef.get(), astMemberNode,
      &emptyAstNodes, &emptyAstTypes, &emptyTgVals, session
    )) {
      session->getDestructionStack()->popScope();
      return false;
    }
    GenResult result;
    if (!generator->expressionGenerator->generateVarAssignment(
      astMemberNode, astMemberType, tgMemberVarRef.get(),
      initAstNodes.get(0), initAstTypes.get(0), initTgVals.get(0).get(),
      generation, session, result
    )) {
      session->getDestructionStack()->popScope();
      return false;
    }
  } else {
    if (!generation->generateVarInitialization(
      astMemberType, tgMemberVarRef.get(), astMemberNode,
      &initAstNodes, &initAstTypes, &initTgVals, session
    )) {
      session->getDestructionStack()->popScope();
      return false;
    }
  }

  if (!generation->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-1))) {
    session->getDestructionStack()->popScope();
    return false;
  }
  session->getDestructionStack()->popScope();

  return true;
}


Bool Generator::_generateVarDestruction(
  TiObject *self, Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode, Session *session
) {
  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  if (varAstType->getDestructionMethod(generator->getAstHelper()) == Ast::TypeInitMethod::NONE) {
    return true;
  }

  // Prepare param list.
  PlainList<TiObject> paramTgValues;
  PlainList<Spp::Ast::Type> paramAstTypes;
  auto ptrAstType = generator->getAstHelper()->getReferenceTypeFor(varAstType, Ast::ReferenceMode::IMPLICIT);

  // Find the destructor.
  static Core::Ast::Identifier ref({{ S("value"), TiStr(S("~terminate")) }});
  Ast::CalleeLookupRequest lookupRequest;
  lookupRequest.astNode = astNode;
  lookupRequest.setObjectTarget(varAstType, ptrAstType);
  lookupRequest.remainingInjectionLevels = 0;
  lookupRequest.ref = &ref;
  lookupRequest.argTypes = &paramAstTypes;
  lookupRequest.op = S("~terminate");
  Ast::CalleeLookupResult lookupResult;
  generator->calleeTracer->lookupCallee(lookupRequest, lookupResult);
  if (lookupResult.isSuccessful() && lookupResult.stack.getLength() == 1) {
    auto callee = static_cast<Ast::Function*>(lookupResult.stack(lookupResult.stack.getLength() - 1).obj);
    // Call the destructor.
    paramAstTypes.insertElement(0, ptrAstType);
    paramTgValues.insertElement(0, tgVarRef);
    GenResult result;
    if (!generator->getExpressionGenerator()->generateFunctionCall(
      astNode, callee, &paramAstTypes, &paramTgValues, generation, session, result
    )) return false;
  }

  // Call auto destructor, if any.
  TiObject *tgAutoDtor;
  if (!generator->typeGenerator->getGeneratedTypeAutoDtor(varAstType, generation, session, tgAutoDtor)) return false;
  if (tgAutoDtor != 0) {
    PlainList<TiObject> autoTgValues({ tgVarRef });
    TioSharedPtr dummy;
    if (!session->getTg()->generateFunctionCall(session->getTgContext(), tgAutoDtor, &autoTgValues, dummy)) return false;
  }

  return true;
}


Bool Generator::_generateMemberVarDestruction(
  TiObject *self, Core::Ast::Node *astMemberNode, Session *session
) {
  if (session->getTgSelf() == 0 || session->getAstSelfType() == 0) {
    throw EXCEPTION(GenericException, S("Missing self while tring to destruct object member variables."));
  }

  PREPARE_SELF(generator, Generator);
  PREPARE_SELF(generation, Generation);

  // Get the member generated value and type. The member can be missing its generated data if its type failed to
  // generate, in which case the error was already reported.
  auto astMemberType = Ast::getAstType(astMemberNode);
  if (astMemberType->getDestructionMethod(generator->getAstHelper()) == Ast::TypeInitMethod::NONE) {
    return true;
  }
  auto tgMemberVar = session->getEda()->tryGetCodeGenData<TiObject>(astMemberNode);
  if (tgMemberVar == 0) return false;
  TiObject *tgMemberType;
  if (!generation->getGeneratedType(astMemberType, session, tgMemberType, 0)) return false;

  // Get the struct ptr TG type.
  Core::Ast::Node *astSelfPtrType = generator->astHelper->getPointerTypeFor(session->getAstSelfType());
  TiObject *tgStructType;
  if (!generation->getGeneratedType(astSelfPtrType, session, tgStructType, 0)) return false;

  // Generate member access.
  TioSharedPtr tgMemberVarRef;
  if (!session->getTg()->generateMemberVarReference(
    session->getTgContext(), tgStructType, tgMemberType, tgMemberVar, session->getTgSelf().get(), tgMemberVarRef
  )) {
    return false;
  }

  // Destruct the member variable.
  SharedList<TiObject> initTgVals;
  PlainList<Core::Ast::Node> initAstTypes;
  if (!generation->generateVarDestruction(
    astMemberType, tgMemberVarRef.get(), astMemberNode, session
  )) {
    return false;
  }

  return true;
}


void Generator::_registerDestructor(
  TiObject *self, Core::Ast::Node *varAstNode, Ast::Type *astType, TioSharedPtr tgVar,
  DestructionStack *destructionStack
) {
  PREPARE_SELF(generator, Generator);

  // Skip if the type has no custom destructors.
  auto astUserType = ti_cast<Ast::UserType>(astType);
  if (
    astUserType == 0 || astUserType->getDestructionMethod(generator->getAstHelper()) == Ast::TypeInitMethod::NONE
  ) {
    return;
  }

  // Add the var node to the list.
  auto node = newSObj<DestructionNode>();
  node->astNode = varAstNode;
  node->astType = astType;
  node->tgVar = tgVar;
  destructionStack->pushItem(node);
}


Bool Generator::_generateVarGroupDestruction(
  TiObject *self, Session *session, Int index
) {
  PREPARE_SELF(generation, Generation);

  for (; index < session->getDestructionStack()->getItemCount(); ++index) {
    auto node = session->getDestructionStack()->getItem(index);

    TioSharedPtr tgVarRef;
    if (!session->getTg()->generateVarReference(session->getTgContext(), node->astType, node->tgVar.get(), tgVarRef)) {
      return false;
    }

    if (!generation->generateVarDestruction(node->astType, tgVarRef.get(), node->astNode, session)) return false;
  }

  return true;
}


Bool Generator::_generateStatementBlock(
  TiObject *self, Core::Ast::Node *astBlock, Session *session, TerminalStatement &terminal
) {
  PREPARE_SELF(generation, Generation);
  Bool result = true;
  terminal = TerminalStatement::UNKNOWN;
  session->getDestructionStack()->pushScope();
  if (!session->isAstComputationOnly()) session->getTg()->prepareDebugScope(session->getTgContext(), astBlock);
  if (astBlock->isDerivedFrom<Core::Ast::Scope>()) {
    for (Int i = 0; i < static_cast<Core::Ast::Scope*>(astBlock)->getCount(); ++i) {
      auto astNode = static_cast<Core::Ast::Scope*>(astBlock)->getElement(i);
      if (terminal == TerminalStatement::YES) {
        // Unreachable code.
        PREPARE_SELF(generator, Generator);
        generator->rootManager->getNoticeStore()->add(
          newSObj<Spp::Notices::UnreachableCodeNotice>(Core::Ast::findSourceLocation(astNode))
        );
        if (!session->isAstComputationOnly()) session->getTg()->finishDebugScope(session->getTgContext());
        return false;
      }
      if (astNode->isDerivedFrom<Spp::Ast::Block>()) {
        if (!generation->generateStatementBlock(astNode, session, terminal)) result = false;
      } else {
        if (!generation->generateStatement(astNode, session, terminal)) result = false;
      }
    }
  } else {
    if (!generation->generateStatement(astBlock, session, terminal)) result = false;
  }
  if (terminal != TerminalStatement::YES) {
    if (!generation->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-1))) {
      result = false;
    }
  }
  if (!session->isAstComputationOnly()) session->getTg()->finishDebugScope(session->getTgContext());
  session->getDestructionStack()->popScope();

  return result;
}


Bool Generator::_generateStatement(
  TiObject *self, Core::Ast::Node *astNode, Session *session, TerminalStatement &terminal
) {
  PREPARE_SELF(generator, Generator);
  auto generation = ti_cast<Generation>(generator);

  terminal = TerminalStatement::NO;
  Bool retVal = true;

  // Currently computation phase is only used for computing result type, which doesn't need
  // any of these statements, so we can simply skip them all if we are in computation
  // only mode.
  if (session->isAstComputationOnly()) return retVal;

  session->getTg()->setDebugLocation(session->getTgContext(), astNode);

  if (astNode->isDerivedFrom<Core::Ast::Definition>()) {
    auto def = static_cast<Core::Ast::Definition*>(astNode);
    auto target = def->getSubject().get();
    if (target == 0) {
      generator->rootManager->getNoticeStore()->add(
        newSObj<Core::Notices::InvalidDefCommandNotice>(Core::Ast::findSourceLocation(def))
      );
      retVal = false;
    } else if (target->isDerivedFrom<Spp::Ast::Module>()) {
      retVal = generation->generateModuleInit(static_cast<Spp::Ast::Module*>(target), session);
    // } else if (target->isDerivedFrom<Spp::Ast::Function>()) {
    //   // TODO: Generate function.
    //   generator->rootManager->getNoticeStore()->add(
    //     newSObj<Spp::Notices::UnsupportedOperationNotice>(Core::Ast::findSourceLocation(def))
    //   );
    //   retVal = false;
    // } else if (target->isDerivedFrom<Spp::Ast::UserType>()) {
    //   // TODO: Generate type.
    //   generator->rootManager->getNoticeStore()->add(
    //     newSObj<Spp::Notices::UnsupportedOperationNotice>(Core::Ast::findSourceLocation(def))
    //   );
    //   retVal = false;
    } else if (generator->getAstHelper()->isInMemVariable(target)) {
      // Generate local variable.
      retVal = generation->generateVarDef(def, session);
    } else {
      // TODO: Make sure the definition is a literal.
      retVal = true;
    }
  } else if (astNode->isDerivedFrom<Spp::Ast::IfStatement>()) {
    auto ifStatement = static_cast<Spp::Ast::IfStatement*>(astNode);
    retVal = generator->commandGenerator->generateIfStatement(ifStatement, generation, session, terminal);
  } else if (astNode->isDerivedFrom<Spp::Ast::WhileStatement>()) {
    auto whileStatement = static_cast<Spp::Ast::WhileStatement*>(astNode);
    retVal = generator->commandGenerator->generateWhileStatement(whileStatement, generation, session);
  } else if (astNode->isDerivedFrom<Spp::Ast::ForStatement>()) {
    auto forStatement = static_cast<Spp::Ast::ForStatement*>(astNode);
    retVal = generator->commandGenerator->generateForStatement(forStatement, generation, session);
  } else if (astNode->isDerivedFrom<Spp::Ast::ContinueStatement>()) {
    terminal = TerminalStatement::YES;
    auto continueStatement = static_cast<Spp::Ast::ContinueStatement*>(astNode);
    retVal = generator->commandGenerator->generateContinueStatement(continueStatement, generation, session);
  } else if (astNode->isDerivedFrom<Spp::Ast::BreakStatement>()) {
    terminal = TerminalStatement::YES;
    auto breakStatement = static_cast<Spp::Ast::BreakStatement*>(astNode);
    retVal = generator->commandGenerator->generateBreakStatement(breakStatement, generation, session);
  } else if (astNode->isDerivedFrom<Spp::Ast::ReturnStatement>()) {
    terminal = TerminalStatement::YES;
    auto returnStatement = static_cast<Spp::Ast::ReturnStatement*>(astNode);
    retVal = generator->commandGenerator->generateReturnStatement(returnStatement, generation, session);
  } else if (astNode->isDerivedFrom<Core::Ast::Bridge>()) {
    retVal = generator->astHelper->validateUseStatement(static_cast<Core::Ast::Bridge*>(astNode));
  } else if (astNode->isDerivedFrom<Core::Ast::Localization>()) {
    // Localizations are applied by their scopes, so there is nothing to generate.
    retVal = true;
  } else {
    session->getDestructionStack()->pushScope();

    GenResult result;
    retVal = generation->generateExpression(astNode, session, result, terminal);

    if (terminal != TerminalStatement::YES) {
      if (!generation->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-1))) {
        retVal = false;
      }
    }

    session->getDestructionStack()->popScope();
  }

  return retVal;
}


Bool Generator::_generateExpression(
  TiObject *self, Core::Ast::Node *astNode, Session *session, GenResult &result, TerminalStatement &terminal
) {
  PREPARE_SELF(generator, Generator);
  return generator->expressionGenerator->generate(astNode, ti_cast<Generation>(self), session, result, terminal);
}


Bool Generator::_generateCast(
  TiObject *self, Session *session, Spp::Ast::Type *srcType, Spp::Ast::Type *destType,
  Core::Ast::Node *astNode, TiObject *tgValue, Bool implicit, GenResult &castedResult
) {
  PREPARE_SELF(generator, Generator);
  return generator->typeGenerator->generateCast(
    ti_cast<Generation>(self), session, srcType, destType, astNode, tgValue, implicit, castedResult
  );
}


Bool Generator::_generateFunctionCall(
  TiObject *self, Core::Ast::Node *astNode, Spp::Ast::Function *callee,
  Containing<Spp::Ast::Type> *paramAstTypes, Containing<TiObject> *paramTgValues,
  Session *session, GenResult &result
) {
  PREPARE_SELF(generator, Generator);
  return generator->expressionGenerator->generateFunctionCall(
    astNode, callee, paramAstTypes, paramTgValues, ti_cast<Generation>(self), session, result
  );
}


Bool Generator::_getGeneratedType(
  TiObject *self, Core::Ast::Node *ref, Session *session, TiObject *&targetTypeResult, Ast::Type **astTypeResult
) {
  PREPARE_SELF(generator, Generator);
  return generator->typeGenerator->getGeneratedType(
    ref, ti_cast<Generation>(self), session, targetTypeResult, astTypeResult
  );
}


Bool Generator::_getTypeAllocationSize(TiObject *self, Spp::Ast::Type *astType, Session *session, Word &result)
{
  PREPARE_SELF(generator, Generator);
  return generator->typeGenerator->getTypeAllocationSize(astType, ti_cast<Generation>(self), session, result);
}


Int Generator::_addThisDefinition(
  TiObject *self, Ast::Block *body, Char const *thisName, Ast::Type *astThisType, Bool skipInjection,
  TioSharedPtr const &tgThis, Session *session
) {
  PREPARE_SELF(generator, Generator);
  Int i;
  auto var = generator->astHelper->addThisDefinition(body, thisName, astThisType, skipInjection, i);
  session->getEda()->setCodeGenData(var, tgThis);
  return i;
}


Bool Generator::_buildDependencies(TiObject *self, Session *session)
{
  PREPARE_SELF(generator, Generator);
  auto generation = ti_cast<Generation>(self);

  Bool result = true;

  // Build function dependencies.
  while (session->getFuncDeps()->getCount() > 0) {
    auto astFunc = static_cast<Ast::Function*>(session->getFuncDeps()->get(0));
    session->getFuncDeps()->remove(0);
    if (!generation->generateFunction(astFunc, session)) result = false;
  }

  // Build global var dependencies.
  // Each global var gets its own constructor. This way only the vars that are actually being initialized are marked as
  // such, so a var that depends on another var from the same list isn't mistaken for a circular dependency, and the
  // constructors of a var's dependencies are always registered, and hence executed, before the var's own constructor.
  while (session->getGlobalVarInitializationDeps()->getCount() > 0) {
    auto astVar = session->getGlobalVarInitializationDeps()->get(0);
    session->getGlobalVarInitializationDeps()->remove(0);
    if (!generator->buildGlobalVarConstructor(session, astVar)) {
      result = false;
      continue;
    }

    // Build the var's destructor now rather than leave it to the loop below. Otherwise, it can end up being built as a
    // dependency of the next constructor, causing a false circular dependency if it needs the var being constructed.
    // This allows the user to avoid that error by using this var ahead of the other one.
    auto index = session->getGlobalVarDestructionDeps()->find(astVar);
    if (index != -1) {
      session->getGlobalVarDestructionDeps()->remove(index);
      if (!generator->buildGlobalVarDestructor(session, astVar)) result = false;
    }
  }

  // Build the destructors of the remaining vars, which are the ones that need destruction but not initialization.
  // Global destructors are executed in the reverse of the order they are registered in. The destructors of the vars used
  // by a var's constructor or destructor are registered before the var's own destructor, so those vars get destructed
  // after it.
  // This can be happening while the constructor of another var is still being built. If a destructor needs that other
  // var, whether directly or through the constructor of a third var, it's reported as a circular dependency even though
  // a valid order may exist. Postponing the destructors would avoid that error, but it would also let some
  // dependencies go undetected, resulting in an incorrect order with no error.
  while (session->getGlobalVarDestructionDeps()->getCount() > 0) {
    auto astVar = session->getGlobalVarDestructionDeps()->get(0);
    session->getGlobalVarDestructionDeps()->remove(0);
    if (!generator->buildGlobalVarDestructor(session, astVar)) result = false;
  }

  return result;
}


Bool Generator::buildGlobalVarConstructor(Session *session, Core::Ast::Node *astVar)
{
  auto generation = ti_cast<Generation>(this);

  this->funcNameIndex++;

  StrStream ctorNameStream;
  ctorNameStream << S("__constructor__") << this->funcNameIndex;
  GlobalCtorDtorInfo ctorInfo;
  ctorInfo.name = ctorNameStream.str().c_str();
  if (!this->buildGlobalVarOpFunction(
    session, astVar, ctorInfo.name, false,
    [=,&ctorInfo](
      Spp::Ast::Type *varAstType, TiObject *varTgRef, Core::Ast::Node *varAstNode, Core::Ast::Node *astParams,
      Session *childSession
    )->Bool {
      childSession->getDestructionStack()->pushScope();

      SharedList<TiObject> initTgVals;
      PlainList<Spp::Ast::Type> initAstTypes;
      PlainList<Core::Ast::Node> initAstNodes;
      if (astParams != 0) {
        if (!this->expressionGenerator->generateParams(
          astParams, generation, childSession, &initAstNodes, &initAstTypes, &initTgVals
        )) {
          childSession->getDestructionStack()->popScope();
          return false;
        }
      }
      auto initVarByCopy = this->astHelper->isVarInitByCopy(varAstNode);
      if (initVarByCopy && astParams != 0) {
        SharedList<TiObject> emptyTgVals;
        PlainList<Spp::Ast::Type> emptyAstTypes;
        PlainList<Core::Ast::Node> emptyAstNodes;
        if (!generation->generateVarInitialization(
          varAstType, varTgRef, varAstNode, &emptyAstNodes, &emptyAstTypes, &emptyTgVals, childSession
        )) {
          childSession->getDestructionStack()->popScope();
          return false;
        };
        GenResult result;
        if (!this->expressionGenerator->generateVarAssignment(
          varAstNode, varAstType, varTgRef,
          initAstNodes.get(0), initAstTypes.get(0), initTgVals.get(0).get(),
          generation, childSession, result
        )) {
          childSession->getDestructionStack()->popScope();
          return false;
        }
      } else {
        if (!generation->generateVarInitialization(
          varAstType, varTgRef, varAstNode, &initAstNodes, &initAstTypes, &initTgVals, childSession
        )) {
          childSession->getDestructionStack()->popScope();
          return false;
        };
      }

      if (!generation->generateVarGroupDestruction(
        childSession, childSession->getDestructionStack()->getScopeStartIndex(-1)
      )) {
        childSession->getDestructionStack()->popScope();
        return false;
      }
      childSession->getDestructionStack()->popScope();

      // Add the name of this var to the ctor info.
      Str name = S("!");
      name += this->getAstHelper()->resolveNodePath(varAstNode->getOwner());
      ctorInfo.varNames.add(name);

      return true;
    }
  )) return false;

  // If the var was already initialized, we don't need to add the ctor.
  if (ctorInfo.varNames.getLength() > 0) {
    session->getGlobalCtors()->add(ctorInfo);
  }
  return true;
}


Bool Generator::buildGlobalVarDestructor(Session *session, Core::Ast::Node *astVar)
{
  auto generation = ti_cast<Generation>(this);

  // A var that failed to initialize won't be constructed, so it shouldn't be destructed either.
  if ((this->getGlobalVarState(session, astVar) & GlobalVarState::INITIALIZATION_FAILED) != 0) return true;

  this->funcNameIndex++;

  StrStream dtorNameStream;
  dtorNameStream << S("__destructor__") << this->funcNameIndex;
  GlobalCtorDtorInfo dtorInfo;
  dtorInfo.name = dtorNameStream.str().c_str();
  if (!this->buildGlobalVarOpFunction(
    session, astVar, dtorInfo.name, true,
    [=,&dtorInfo](
      Spp::Ast::Type *varAstType, TiObject *varTgRef, Core::Ast::Node *varAstNode, Core::Ast::Node *astParams,
      Session *childSession
    )->Bool {
      if (!generation->generateVarDestruction(varAstType, varTgRef, varAstNode, childSession)) return false;

      // Add the name of this var to the dtor info.
      Str name = S("!");
      name += this->getAstHelper()->resolveNodePath(varAstNode->getOwner());
      dtorInfo.varNames.add(name);

      return true;
    }
  )) return false;

  // If the var was already destructed, we don't need to add the dtor.
  if (dtorInfo.varNames.getLength() > 0) {
    session->getGlobalDtors()->add(dtorInfo);
  }
  return true;
}


Bool Generator::buildGlobalVarOpFunction(
  Session *session, Core::Ast::Node *astVar, Char const *funcName, Bool dtor,
  std::function<Bool(
    Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode,
    Core::Ast::Node *astParams, Session *session
  )> varOpCallback
) {
  auto generation = ti_cast<Generation>(this);

  // Mark the global var as being initialized/terminated.
  Int state = this->getGlobalVarState(session, astVar);
  if (dtor) {
    if ((state & GlobalVarState::TERMINATED) != 0) {
      // Already destructed. This happens if a previous dependency was dependent on this global var and generated the
      // termination code for it.
      return true;
    } else if ((state & GlobalVarState::TERMINATING) != 0) {
      // Already being destructed. This happens in case of circular dependencies, which is an error.
      this->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::CircularGlobalVarDestructionNotice>(Core::Ast::findSourceLocation(astVar))
      );
      return false;
    }
    this->setGlobalVarState(session, astVar, state | GlobalVarState::TERMINATING);
  } else {
    if ((state & GlobalVarState::INITIALIZED) != 0) {
      // Already initialized. This happens if a previous dependency was dependent on this global var and generated the
      // initialization code for it.
      return true;
    } else if ((state & GlobalVarState::INITIALIZING) != 0) {
      // Already being initialized. This happens in case of circular dependencies, which is an error.
      this->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::CircularGlobalVarInitNotice>(Core::Ast::findSourceLocation(astVar))
      );
      return false;
    }
    this->setGlobalVarState(session, astVar, state | GlobalVarState::INITIALIZING);
  }

  // Get the session where we want to run global constructors, if different from the given session.
  // Refer to BuildSession::globalCtorSession for more info about this.
  auto ctorSession = session->getGlobalCtorSession();
  if (ctorSession == 0) ctorSession = session;

  // Prepare the function.
  TioSharedPtr tgContext;
  TioSharedPtr tgFunc;
  generation->prepareNullaryProcedure(funcName, ctorSession, tgFunc, tgContext);
  SharedPtr<DestructionStack> destructionStack = newSObj<DestructionStack>();
  SharedPtr<DependencyInfo> dependencyInfo = newSObj<CodeGen::DependencyInfo>();
  Session childSession(ctorSession, tgContext.get(), tgContext.get(), destructionStack, dependencyInfo);

  // Use a unique build ID so that using a function whose generation started before this ctor/dtor and hasn't finished
  // yet is reported as a circular dependency. The global vars needed by such a function aren't all known yet, so we
  // can't guarantee the right order. IDs of build sessions are positive, so negative ones won't conflict with them.
  childSession.setBuildId(-this->funcNameIndex);

  auto prevInnermostGlobalVarBeingDestructed = this->innermostGlobalVarBeingDestructed;
  this->innermostGlobalVarBeingDestructed = dtor ? astVar : 0;

  Bool result = this->generateGlobalVarOp(astVar, tgContext.get(), &childSession, varOpCallback);

  // Finalize the function, or abandon it if it failed, since a partially generated body can be invalid. Offline builds
  // keep the partial body since they are neither executed nor output when they fail.
  if (result || session->isOfflineExecution()) {
    generation->finalizeNullaryProcedure(ctorSession, tgFunc.get(), tgContext.get());
  } else {
    ctorSession->getTg()->abandonFunctionBody(tgFunc.get());
  }

  // Build the dependencies.
  if (!generation->buildDependencies(&childSession)) result = false;

  this->innermostGlobalVarBeingDestructed = prevInnermostGlobalVarBeingDestructed;

  // Mark the global var as initialized/terminated. A failed ctor won't be executed, so the var doesn't get initialized
  // and we'll mark it as failed to prevent code built later from using it.
  state = this->getGlobalVarState(session, astVar);
  if (dtor) {
    this->setGlobalVarState(session, astVar, (state & ~GlobalVarState::TERMINATING) | GlobalVarState::TERMINATED);
  } else {
    state = (state & ~GlobalVarState::INITIALIZING) | GlobalVarState::INITIALIZED;
    if (!result && !session->isOfflineExecution()) state |= GlobalVarState::INITIALIZATION_FAILED;
    this->setGlobalVarState(session, astVar, state);
  }

  return result;
}


Bool Generator::generateGlobalVarOp(
  Core::Ast::Node *astVar, TiObject *tgContext, Session *session,
  std::function<Bool(
    Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode,
    Core::Ast::Node *astParams, Session *session
  )> const &varOpCallback
) {
  auto generation = ti_cast<Generation>(this);
  TiObject *tgVar = session->getEda()->tryGetCodeGenData<TiObject>(astVar);

  // Get initialization params, if any.
  Core::Ast::Node *astTypeRef;
  Core::Ast::Node *astParams = this->astHelper->getVarInitArgs(astVar, astTypeRef);

  // Get the type of the variable.
  TiObject *tgType;
  Ast::Type *astType;
  if (!generation->getGeneratedType(astTypeRef, session, tgType, &astType)) return false;

  if (tgVar == 0) {
    // Generate the global var if it's not generated yet. This can happen if we use a different
    // session for the global constructors than the current session. This is needed when generating
    // JIT code but still needing to run the constructors using the preprocess session in order to
    // avoid cases where a global var is scheduled for initialization by the jit session but gets
    // referenced by the preprocess session before that.
    TioSharedPtr tgGlobalVar;
    auto mangledName = this->getGlobalVarMangledName(astVar);
    if (!session->getTg()->generateGlobalVariable(tgType, mangledName, 0, tgGlobalVar)) {
      session->getEda()->setCodeGenFailed(astVar, true);
      return false;
    }
    session->getEda()->setCodeGenData(astVar, tgGlobalVar);
    tgVar = tgGlobalVar.get();
  }

  // Init the var
  TioSharedPtr tgVarRef;
  if (!session->getTg()->generateVarReference(tgContext, tgType, tgVar, tgVarRef)) return false;
  return varOpCallback(astType, tgVarRef.get(), astVar, astParams, session);
}


//==============================================================================
// Helper Functions

Str Generator::getTempVarName()
{
  return Str("#temp") + (LongInt)(this->tempVarIndex++);
}


void Generator::setGlobalVarState(Session *session, Core::Ast::Node* astVar, Int state)
{
  if (!astVar->isA<Core::Ast::Definition>()) astVar = astVar->getOwner();
  session->getEda()->setGlobalVarState<TiInt>(astVar, newSObj<TiInt>(state));
}


Int Generator::getGlobalVarState(Session *session, Core::Ast::Node* astVar)
{
  if (!astVar->isA<Core::Ast::Definition>()) astVar = astVar->getOwner();
  auto state = session->getEda()->tryGetGlobalVarState<TiInt>(astVar);
  return state == 0 ? 0 : state->get();
}


Str Generator::getGlobalVarMangledName(Core::Ast::Node *astVar)
{
  if (!astVar->isA<Core::Ast::Definition>()) astVar = astVar->getOwner();
  // We will prefix the name to make sure it doesn't conflict with names from imported C libs.
  auto name = getMangledName(astVar);
  if (name == "") {
    name = Str(S("!")) + this->astHelper->resolveNodePath(astVar);
    setMangledName(astVar, name);
  }
  return name;
}

} // namespace
