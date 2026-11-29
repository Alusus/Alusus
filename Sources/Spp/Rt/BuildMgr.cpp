/**
 * @file Spp/Rt/BuildMgr.cpp
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#include "spp.h"

namespace Spp::Rt
{

//==============================================================================
// Initialization Functions

void BuildMgr::initBindingCaches()
{
  Basic::initBindingCaches(this, {
    &this->dumpLlvmIrForElement,
    &this->buildObjectFileForElement,
    &this->checkElements,
    &this->raiseBuildNotice
  });
}


void BuildMgr::initBindings()
{
  this->dumpLlvmIrForElement = &BuildMgr::_dumpLlvmIrForElement;
  this->buildObjectFileForElement = &BuildMgr::_buildObjectFileForElement;
  this->checkElements = &BuildMgr::_checkElements;
  this->raiseBuildNotice = &BuildMgr::_raiseBuildNotice;
}


void BuildMgr::initializeRuntimePointers(CodeGen::GlobalItemRepo *globalItemRepo, BuildMgr *buildMgr)
{
  globalItemRepo->addItem(S("!Spp.buildMgr"), sizeof(void*), &buildMgr);
  globalItemRepo->addItem(S("Spp_BuildMgr_dumpLlvmIrForElement"), (void*)&BuildMgr::_dumpLlvmIrForElement);
  globalItemRepo->addItem(S("Spp_BuildMgr_buildObjectFileForElement"), (void*)&BuildMgr::_buildObjectFileForElement);
  globalItemRepo->addItem(S("Spp_BuildMgr_checkElements"), (void*)&BuildMgr::_checkElements);
  globalItemRepo->addItem(S("Spp_BuildMgr_raiseBuildNotice"), (void*)&BuildMgr::_raiseBuildNotice);
}


//==============================================================================
// Operations

void BuildMgr::_dumpLlvmIrForElement(TiObject *self, Core::Ast::Node *element, Bool debugInfo)
{
  PREPARE_SELF(buildMgr, BuildMgr);
  buildMgr->buildManager->dumpLlvmIrForElement(element, debugInfo);
}


Bool BuildMgr::_buildObjectFileForElement(
  TiObject *self, Core::Ast::Node *element, Char const *objectFilename, Char const *targetTriple,
  Bool optimize
) {
  PREPARE_SELF(buildMgr, BuildMgr);
  return buildMgr->buildManager->buildObjectFileForElement(
    element, objectFilename, targetTriple, optimize
  );
}


Bool BuildMgr::_checkElements(TiObject *self, Array<Core::Ast::Node*> const &elements)
{
  PREPARE_SELF(buildMgr, BuildMgr);
  return buildMgr->buildManager->checkElements(elements);
}


void BuildMgr::_raiseBuildNotice(
  TiObject *self, Char const *code, Int severity, Core::Ast::Node *astNode
) {
  PREPARE_SELF(buildMgr, BuildMgr);
  buildMgr->rootManager->getNoticeStore()->add(newSrdObj<Core::Notices::GenericNotice>(
    code, severity, Core::Ast::findSourceLocation(astNode)
  ));
  buildMgr->rootManager->flushNotices();
}

} // namespace
