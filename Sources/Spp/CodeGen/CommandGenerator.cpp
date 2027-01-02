/**
 * @file Spp/CodeGen/CommandGenerator.cpp
 * Contains the implementation of class Spp::CodeGen::CommandGenerator.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "spp.h"

namespace Spp { namespace CodeGen
{

//==============================================================================
// Initialization Functions

void CommandGenerator::initBindingCaches()
{
  Basic::initBindingCaches(this, {
    &this->generateReturnStatement,
    &this->generateIfStatement,
    &this->generateWhileStatement,
    &this->generateForStatement,
    &this->generateContinueStatement,
    &this->generateBreakStatement
  });
}


void CommandGenerator::initBindings()
{
  this->generateReturnStatement = &CommandGenerator::_generateReturnStatement;
  this->generateIfStatement = &CommandGenerator::_generateIfStatement;
  this->generateWhileStatement = &CommandGenerator::_generateWhileStatement;
  this->generateForStatement = &CommandGenerator::_generateForStatement;
  this->generateContinueStatement = &CommandGenerator::_generateContinueStatement;
  this->generateBreakStatement = &CommandGenerator::_generateBreakStatement;
}


//==============================================================================
// Code Generation Functions

Bool CommandGenerator::_generateReturnStatement(
  TiObject *self, Spp::Ast::ReturnStatement *astNode, Generation *g, Session *session
) {
  PREPARE_SELF(cmdGenerator, CommandGenerator);

  // Find this statement's function. Preprocess blocks are executed on their own rather than as part of the function
  // containing them, so they can't return from it.
  Core::Ast::Node *owner = astNode;
  while (owner != 0 && !owner->isDerivedFrom<Ast::Function>() && !owner->isDerivedFrom<Ast::PreprocessStatement>()) {
    owner = owner->getOwner();
  }
  auto function = ti_cast<Ast::Function>(owner);
  if (function == 0) {
    cmdGenerator->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::ReturnOutsideFunctionNotice>(Core::Ast::findSourceLocation(astNode))
    );
    return false;
  }

  // Get this function's return type.
  auto retTypeRef = function->getType()->getRetType().ti_cast_get<Core::Ast::Node>();
  Ast::Type *retType = function->getType()->traceRetType(cmdGenerator->astHelper);

  auto operand = astNode->getOperand().get();
  if (operand != 0) {
    // Generate the expression to return.
    TerminalStatement terminal;
    GenResult operandResult;
    if (!g->generateExpression(operand, session, operandResult, terminal)) return false;
    if (terminal == TerminalStatement::YES) {
      cmdGenerator->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::UnexpectedTerminalStatementNotice>(Core::Ast::findSourceLocation(operand))
      );
      return false;
    }
    // Generate the return statement.
    if (retType->getInitializationMethod(cmdGenerator->astHelper) != Ast::TypeInitMethod::NONE) {
      // Assign value to ret reference.
      TiObject *retTgType;
      if (!g->getGeneratedType(retType, session, retTgType, 0)) return false;

      SharedList<TiObject> initTgVals;
      PlainList<Spp::Ast::Type> initAstTypes;
      PlainList<Core::Ast::Node> initAstNodes;
      initTgVals.add(operandResult.targetData);
      initAstTypes.add(operandResult.astType);
      initAstNodes.add(operand);
      if (!g->generateVarInitialization(
        retType, session->getEda()->getCodeGenData<TiObject>(retTypeRef), astNode,
        &initAstNodes, &initAstTypes, &initTgVals, session
      )) {
        return false;
      }
      // Destruct variables.
      if (!g->generateVarGroupDestruction(session, 0)) return false;
      // Return
      session->getTg()->generateReturn(
        session->getTgContext(), session->getEda()->getCodeGenData<TiObject>(retType), 0
      );
    } else {
      // Return the value itself.

      // Cast the returned value, if needed.
      GenResult castedValue;
      if (!g->generateCast(
        session, operandResult.astType, retType, astNode, operandResult.targetData.get(), true, castedValue)
      ) {
        cmdGenerator->astHelper->getNoticeStore()->add(
          newSObj<Spp::Notices::InvalidReturnValueNotice>(Core::Ast::findSourceLocation(astNode))
        );
        return false;
      }
      // Destruct variables.
      if (!g->generateVarGroupDestruction(session, 0)) return false;
      // Return
      session->getTg()->generateReturn(
        session->getTgContext(), session->getEda()->getCodeGenData<TiObject>(retType), castedValue.targetData.get()
      );
    }
  } else {
    // Make sure return type is void.
    if (!retType->isA<Ast::VoidType>()) {
      cmdGenerator->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::InvalidReturnValueNotice>(Core::Ast::findSourceLocation(astNode))
      );
      return false;
    }
    // Destruct variables.
    if (!g->generateVarGroupDestruction(session, 0)) return false;
    // Generate a void return statement.
    session->getTg()->generateReturn(session->getTgContext(), session->getEda()->getCodeGenData<TiObject>(retType), 0);
  }

  return true;
}


Bool CommandGenerator::_generateIfStatement(
  TiObject *self, Spp::Ast::IfStatement *astNode, Generation *g, Session *session,
  TerminalStatement &terminal
) {
  PREPARE_SELF(cmdGenerator, CommandGenerator);

  auto ifBody = astNode->getIfBody().get();
  auto elseBody = astNode->getElseBody().get();

  terminal = TerminalStatement::UNKNOWN;

  SharedPtr<IfTgContext> ifTgContext;
  if (!session->getTg()->prepareIfStatement(session->getTgContext(), elseBody != 0, ifTgContext)) return false;
  session->getEda()->setCodeGenData(astNode, ifTgContext);

  // Generate condition.
  GenResult conditionResult;
  Session condSession(session, ifTgContext->getConditionContext(), session->getTgAllocContext());
  if (!cmdGenerator->generateCondition(astNode->getCondition().get(), g, &condSession, conditionResult)) return false;

  // Generate ifBody.
  TerminalStatement terminalBody = TerminalStatement::UNKNOWN;
  Session bodySession(session, ifTgContext->getBodyContext(), session->getTgAllocContext());
  if (ifBody->isDerivedFrom<Core::Ast::Scope>()) {
    session->getEda()->setCodeGenData(
      static_cast<Core::Ast::Scope*>(ifBody), getSharedPtr(ifTgContext->getBodyContext())
    );
  }
  if (!g->generateStatementBlock(ifBody, &bodySession, terminalBody)) return false;

  // Generate elseBody, if needed.
  TerminalStatement terminalElse = TerminalStatement::UNKNOWN;
  Session elseSession(session, ifTgContext->getElseContext(), session->getTgAllocContext());
  if (elseBody != 0) {
    if (elseBody->isDerivedFrom<Core::Ast::Scope>()) {
      session->getEda()->setCodeGenData(
        static_cast<Core::Ast::Scope*>(elseBody), getSharedPtr(ifTgContext->getElseContext())
      );
    }
    if (!g->generateStatementBlock(elseBody, &elseSession, terminalElse)) return false;
  }

  terminal = terminalBody == TerminalStatement::YES && terminalElse == TerminalStatement::YES ?
    TerminalStatement::YES :
    TerminalStatement::NO;

  return session->getTg()->finishIfStatement(
    session->getTgContext(), ifTgContext.get(), conditionResult.targetData.get()
  );
}


Bool CommandGenerator::_generateWhileStatement(
  TiObject *self, Spp::Ast::WhileStatement *astNode, Generation *g, Session *session
) {
  PREPARE_SELF(cmdGenerator, CommandGenerator);

  SharedPtr<LoopTgContext> loopTgContext;
  if (!session->getTg()->prepareWhileStatement(session->getTgContext(), loopTgContext)) return false;
  session->getEda()->setCodeGenData(astNode, loopTgContext);

  // Generate the condition.
  GenResult conditionResult;
  Session condSession(session, loopTgContext->getConditionContext(), session->getTgAllocContext());
  if (!cmdGenerator->generateCondition(astNode->getCondition().get(), g, &condSession, conditionResult)) return false;

  // Generate body.
  auto body = astNode->getBody().get();
  Session bodySession(session, loopTgContext->getBodyContext(), session->getTgAllocContext());
  if (body->isDerivedFrom<Core::Ast::Scope>()) {
    session->getEda()->setCodeGenData(
      static_cast<Core::Ast::Scope*>(body), getSharedPtr(loopTgContext->getBodyContext())
    );
  }
  TerminalStatement terminal;
  if (!g->generateStatementBlock(body, &bodySession, terminal)) return false;

  return session->getTg()->finishWhileStatement(
    session->getTgContext(), loopTgContext.get(), conditionResult.targetData.get()
  );
}


Bool CommandGenerator::_generateForStatement(
  TiObject *self, Spp::Ast::ForStatement *astNode, Generation *g, Session *session
) {
  PREPARE_SELF(cmdGenerator, CommandGenerator);

  if (astNode->getInitializer().get() != 0) {
    TerminalStatement terminal;
    if (!g->generateStatement(astNode->getInitializer().get(), session, terminal)) return false;
  }

  SharedPtr<LoopTgContext> loopTgContext;
  if (!session->getTg()->prepareForStatement(session->getTgContext(), loopTgContext)) return false;
  session->getEda()->setCodeGenData(astNode, loopTgContext);

  // Generate the condition.
  GenResult conditionResult;
  Session condSession(session, loopTgContext->getConditionContext(), session->getTgAllocContext());
  if (!cmdGenerator->generateCondition(astNode->getCondition().get(), g, &condSession, conditionResult)) return false;

  Bool result = true;

  // Generate the updater.
  session->getDestructionStack()->pushScope();
  GenResult updateResult;
  Session updaterSession(session, loopTgContext->getUpdaterContext(), session->getTgAllocContext());
  TerminalStatement terminal;
  if (!g->generateExpression(
    astNode->getUpdater().get(), &updaterSession, updateResult, terminal
  )) return false;
  if (terminal == TerminalStatement::YES) {
    cmdGenerator->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::UnexpectedTerminalStatementNotice>(
        Core::Ast::findSourceLocation(astNode->getUpdater().get())
      )
    );
    return false;
  }
  if (!g->generateVarGroupDestruction(
    &updaterSession, session->getDestructionStack()->getScopeStartIndex(-1)
  )) result = false;
  session->getDestructionStack()->popScope();
  if (!result) return false;

  // Generate body.
  auto body = astNode->getBody().get();
  Session bodySession(session, loopTgContext->getBodyContext(), session->getTgAllocContext());
  if (body->isDerivedFrom<Core::Ast::Scope>()) {
    session->getEda()->setCodeGenData(
      static_cast<Core::Ast::Scope*>(body), getSharedPtr(loopTgContext->getBodyContext())
    );
  }
  if (!g->generateStatementBlock(body, &bodySession, terminal)) return false;

  return session->getTg()->finishForStatement(
    session->getTgContext(), loopTgContext.get(), conditionResult.targetData.get()
  );
}


Bool CommandGenerator::_generateContinueStatement(
  TiObject *self, Spp::Ast::ContinueStatement *astNode, Generation *g, Session *session
) {
  PREPARE_SELF(cmdGenerator, CommandGenerator);

  // Get the steps.
  auto stepsNode = ti_cast<Core::Ast::IntegerLiteral>(astNode->getSteps().get());
  auto steps = stepsNode == 0 ? 1 : std::stoi(stepsNode->getValue().get());
  if (steps <= 0) {
    cmdGenerator->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::InvalidContinueStepsNotice>(Core::Ast::findSourceLocation(astNode))
    );
    return false;
  }

  // Find the loop statement.
  Int scopeCount = 0;
  Core::Ast::Node *loopNode = astNode;
  while (steps > 0) {
    // Statements outside of any function have no function to stop the search at, so we can run out of owners. Preprocess
    // blocks are executed on their own, so they can't affect the loops containing them.
    if (
      loopNode == 0 || loopNode->isDerivedFrom<Spp::Ast::Function>() ||
      loopNode->isDerivedFrom<Spp::Ast::PreprocessStatement>()
    ) {
      cmdGenerator->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::InvalidContinueStepsNotice>(Core::Ast::findSourceLocation(astNode))
      );
      return false;
    } else if (
      loopNode->isDerivedFrom<Spp::Ast::WhileStatement>() || loopNode->isDerivedFrom<Spp::Ast::ForStatement>()
    ) {
      if (--steps == 0) break;
    } else if (loopNode->isDerivedFrom<Core::Ast::Scope>()) {
      ++scopeCount;
    } else {
      // if it's a non-scope body of a control statement we still want to treat it as if it's a scope.
      if (
        ti_cast<Spp::Ast::WhileStatement>(loopNode->getOwner()) != 0 ||
        ti_cast<Spp::Ast::ForStatement>(loopNode->getOwner()) != 0 ||
        ti_cast<Spp::Ast::IfStatement>(loopNode->getOwner()) != 0
      ) {
        ++scopeCount;
      }
    }
    loopNode = loopNode->getOwner();
  }

  if (!g->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-scopeCount))) return false;

  auto loopTgContext = session->getEda()->getCodeGenData<LoopTgContext>(loopNode);
  return session->getTg()->generateContinue(session->getTgContext(), loopTgContext);
}


Bool CommandGenerator::_generateBreakStatement(
  TiObject *self, Spp::Ast::BreakStatement *astNode, Generation *g, Session *session
) {
  PREPARE_SELF(cmdGenerator, CommandGenerator);

  // Get the steps.
  auto stepsNode = ti_cast<Core::Ast::IntegerLiteral>(astNode->getSteps().get());
  auto steps = stepsNode == 0 ? 1 : std::stoi(stepsNode->getValue().get());
  if (steps <= 0) {
    cmdGenerator->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::InvalidBreakStepsNotice>(Core::Ast::findSourceLocation(astNode))
    );
    return false;
  }

  // Find the loop statement.
  Int scopeCount = 0;
  Core::Ast::Node *loopNode = astNode;
  while (steps > 0) {
    // Statements outside of any function have no function to stop the search at, so we can run out of owners. Preprocess
    // blocks are executed on their own, so they can't affect the loops containing them.
    if (
      loopNode == 0 || loopNode->isDerivedFrom<Spp::Ast::Function>() ||
      loopNode->isDerivedFrom<Spp::Ast::PreprocessStatement>()
    ) {
      cmdGenerator->astHelper->getNoticeStore()->add(
        newSObj<Spp::Notices::InvalidBreakStepsNotice>(Core::Ast::findSourceLocation(astNode))
      );
      return false;
    } else if (
      loopNode->isDerivedFrom<Spp::Ast::WhileStatement>() || loopNode->isDerivedFrom<Spp::Ast::ForStatement>()
    ) {
      if (--steps == 0) break;
    } else if (loopNode->isDerivedFrom<Core::Ast::Scope>()) {
      ++scopeCount;
    } else {
      // if it's a non-scope body of a control statement we still want to treat it as if it's a scope.
      if (
        ti_cast<Spp::Ast::WhileStatement>(loopNode->getOwner()) != 0 ||
        ti_cast<Spp::Ast::ForStatement>(loopNode->getOwner()) != 0 ||
        ti_cast<Spp::Ast::IfStatement>(loopNode->getOwner()) != 0
      ) {
        ++scopeCount;
      }
    }
    loopNode = loopNode->getOwner();
  }

  if (!g->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-scopeCount))) {
    return false;
  }

  auto loopTgContext = session->getEda()->getCodeGenData<LoopTgContext>(loopNode);
  return session->getTg()->generateBreak(session->getTgContext(), loopTgContext);
}


//==============================================================================
// Helper Functions

Bool CommandGenerator::generateCondition(Core::Ast::Node *astNode, Generation *g, Session *session, GenResult &result)
{
  Bool retVal = true;
  session->getDestructionStack()->pushScope();
  GenResult conditionResult;
  TerminalStatement terminal;
  if (!g->generateExpression(astNode, session, conditionResult, terminal)) retVal = false;
  if (terminal == TerminalStatement::YES) {
    this->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::UnexpectedTerminalStatementNotice>(Core::Ast::findSourceLocation(astNode))
    );
    return false;
  }
  if (retVal && conditionResult.astType == 0) {
    this->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::InvalidConditionValueNotice>(Core::Ast::findSourceLocation(astNode))
    );
    retVal = false;
  }
  if (retVal) {
    if (!this->castCondition(
      g, session, astNode, conditionResult.astType,conditionResult.targetData.get(), result.targetData
    )) retVal = false;
    result.astType = this->astHelper->getBoolType();
  }
  if (!g->generateVarGroupDestruction(session, session->getDestructionStack()->getScopeStartIndex(-1))) retVal = false;
  session->getDestructionStack()->popScope();
  return retVal;
}


Bool CommandGenerator::castCondition(
  Generation *g, Session *session, Core::Ast::Node *astNode, Spp::Ast::Type *astType,
  TiObject *tgValue, TioSharedPtr &result
) {
  auto boolType = this->astHelper->getBoolType();
  GenResult castedValue;
  if (!g->generateCast(session, astType, boolType, astNode, tgValue, true, castedValue)) {
    this->astHelper->getNoticeStore()->add(
      newSObj<Spp::Notices::InvalidConditionValueNotice>(Core::Ast::findSourceLocation(astNode))
    );
    return false;
  }
  result = castedValue.targetData;

  return true;
}

} } // namespace
