/**
 * @file Spp/LibraryGateway.cpp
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

using namespace Core;
using namespace Core::Processing;
using namespace Core::Processing::Handlers;

//==============================================================================
// Overloaded Abstract Functions

void LibraryGateway::initialize(Main::RootManager *manager)
{
  // Initialize type info for types that aren't initialized at the C++ side prior to being used on Alusus side.
  TiPtr::getTypeInfo();
  Ast::PreGenTransformStatement::getTypeInfo();
  Ast::ArgPack::getTypeInfo();
  Ast::TemplateVarDef::getTypeInfo();
  Core::Ast::GenericCommand::getTypeInfo();
  Ast::ReferenceMode::getTypeInfo();
  Ast::PointerMode::getTypeInfo();
  Ast::TemplateVarType::getTypeInfo();
  Ast::VarInitMode::getTypeInfo();

  // Create AST helpers.
  this->nodePathResolver = newSObj<Ast::NodePathResolver>();
  this->astHelper = newSObj<Ast::Helper>(manager, this->nodePathResolver.get());
  this->calleeTracer = newSObj<Ast::CalleeTracer>(this->astHelper.get());

  // Create global repos.
  this->astNodeRepo = newSObj<SharedList<Core::Ast::Node>>();
  this->globalItemRepo = newSObj<CodeGen::GlobalItemRepo>();

  // Create the generator.
  this->typeGenerator = newSObj<CodeGen::TypeGenerator>(this->astHelper.get());
  this->expressionGenerator = newSObj<CodeGen::ExpressionGenerator>(
    this->astHelper.get(),
    this->calleeTracer.get(),
    this->astNodeRepo.get()
  );
  this->commandGenerator = newSObj<CodeGen::CommandGenerator>(this->astHelper.get());
  this->generator = newSObj<CodeGen::Generator>(
    manager,
    this->astHelper.get(),
    this->calleeTracer.get(),
    this->globalItemRepo.get(),
    this->typeGenerator.get(),
    this->commandGenerator.get(),
    this->expressionGenerator.get()
  );

  // Initialize LLVM.
  llvm::InitializeAllTargets();
  llvm::InitializeAllTargetMCs();
  llvm::InitializeAllAsmPrinters();
  llvm::InitializeAllAsmParsers();

  this->buildManager = newSObj<BuildManager>(
    manager,
    this->astHelper.get(),
    this->generator.get(),
    this->globalItemRepo.get()
  );

  this->astHelper->setExpressionComputation(this->buildManager.ti_cast_get<ExpressionComputation>());

  this->astProcessor = newSObj<CodeGen::AstProcessor>(
    this->astHelper.get(),
    this->calleeTracer.get(),
    this->buildManager.ti_cast_get<Executing>(),
    this->buildManager.ti_cast_get<ExpressionComputation>(),
    this->astNodeRepo.get()
  );
  this->generator->setAstProcessor(this->astProcessor.get());
  this->typeGenerator->setAstProcessor(this->astProcessor.get());

  // Add the grammar.
  this->grammarFactory = newSObj<Grammar::SppFactory>();
  this->grammarFactory->setRootManager(manager);
  this->grammarFactory->createGrammar();

  // Prepare run-time objects.
  this->rtGrammarMgr = newSObj<Rt::GrammarMgr>(manager, this->grammarFactory.get());
  this->rtAstMgr = newSObj<Rt::AstMgr>();
  this->rtAstMgr->setAstHelper(this->astHelper.get());
  this->rtAstMgr->setExpressionComputation(this->buildManager.ti_cast_get<ExpressionComputation>());
  this->rtAstMgr->setRootManager(manager);
  this->rtAstMgr->setAstProcessor(this->astProcessor.get());
  this->rtBuildMgr = newSObj<Rt::BuildMgr>(manager, this->buildManager.get());

  // Extend Core singletons.
  SeekerExtension::extend(manager->getSeeker(), this->astHelper);
  RootScopeHandlerExtension::extend(manager->getRootScopeHandler(), manager);
  RootManagerExtension::extend(
    manager, this->buildManager, this->astProcessor, this->rtGrammarMgr, this->rtAstMgr, this->rtBuildMgr
  );

  this->createBuiltInTypes(manager);
  this->createGlobalDefs(manager);
  this->initializeGlobalItemRepo(manager);
}


void LibraryGateway::uninitialize(Main::RootManager *manager)
{
  // Destruct the program's global vars while everything they might need is still available.
  this->buildManager->executeGlobalDestructors();

  // Unextend Seeker.
  SeekerExtension::unextend(manager->getSeeker());
  RootScopeHandlerExtension::unextend(manager->getRootScopeHandler());
  RootManagerExtension::unextend(manager);

  // Reset run-time objects.
  this->rtGrammarMgr.reset();
  this->rtAstMgr.reset();
  this->rtBuildMgr.reset();

  // Reset generators.
  this->buildManager.reset();
  this->astProcessor.reset();
  this->generator.reset();
  this->commandGenerator.reset();
  this->expressionGenerator.reset();
  this->typeGenerator.reset();
  this->globalItemRepo.reset();
  this->nodePathResolver.reset();
  this->astHelper.reset();

  this->grammarFactory->cleanGrammar();

  this->removeGlobalDefs(manager);
  this->removeBuiltInTypes(manager);
}


void LibraryGateway::createBuiltInTypes(Core::Main::RootManager *manager)
{
  Core::Ast::Identifier identifier;
  auto root = manager->getRootScope().get();
  SharedPtr<Ast::Template> tmplt;

  // Void
  identifier.setValue(S("void"));
  manager->getSeeker()->doSet(&identifier, root, Ast::VoidType::create().get());

  // Null
  identifier.setValue(S("null_type")); // named null_type so that it doesn't conflict with `null` value.
  manager->getSeeker()->doSet(
    &identifier, root,
    Ast::IntegerType::create({
      { S("withSign"), TiBool(false) },
      { S("nullLiteral"), TiBool(true) }
    }).get()
  );

  // Int
  auto defaultIntBitCount = Core::Ast::IntegerLiteral::create({{ S("value"), TiStr(S("32")) }});
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("bitCount"), Ast::TemplateVarType::INTEGER, defaultIntBitCount)
  }));
  tmplt->setBody(Ast::IntegerType::create({ { S("withSign"), TiBool(true) } }));
  identifier.setValue(S("int"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // Word
  auto defaultWordBitCount = Core::Ast::IntegerLiteral::create({{ S("value"), TiStr(S("32")) }});
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("bitCount"), Ast::TemplateVarType::INTEGER, defaultWordBitCount)
  }));
  tmplt->setBody(Ast::IntegerType::create({ { S("withSign"), TiBool(false) } }));
  identifier.setValue(S("word"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // Float
  auto defaultFloatBitCount = Core::Ast::IntegerLiteral::create({{ S("value"), TiStr(S("32")) }});
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("bitCount"), Ast::TemplateVarType::INTEGER, defaultFloatBitCount)
  }));
  tmplt->setBody(Ast::FloatType::create());
  identifier.setValue(S("float"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // ptr
  tmplt = Ast::Template::create();
  auto defaultPtrType = Core::Ast::Identifier::create({{ S("value"), TiStr(S("Void")) }});
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE, defaultPtrType)
  }));
  tmplt->setBody(Ast::PointerType::create());
  identifier.setValue(S("ptr"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // lptr
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE, defaultPtrType)
  }));
  tmplt->setBody(Ast::PointerType::create({ { S("mode"), Ast::PointerMode(Ast::PointerMode::LITERAL) } }));
  identifier.setValue(S("lptr"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // ref
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE)
  }));
  tmplt->setBody(Ast::ReferenceType::create({ { S("mode"), Ast::ReferenceMode(Ast::ReferenceMode::EXPLICIT) } }));
  identifier.setValue(S("ref"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // temp_ref
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE)
  }));
  tmplt->setBody(Ast::ReferenceType::create({ { S("mode"), Ast::ReferenceMode(Ast::ReferenceMode::TEMP_EXPLICIT) } }));
  identifier.setValue(S("temp_ref"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // iref
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE)
  }));
  tmplt->setBody(Ast::ReferenceType::create({ { S("mode"), Ast::ReferenceMode(Ast::ReferenceMode::IMPLICIT) } }));
  identifier.setValue(S("iref"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // ndref
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE)
  }));
  tmplt->setBody(Ast::ReferenceType::create({ { S("mode"), Ast::ReferenceMode(Ast::ReferenceMode::NO_DEREF) } }));
  identifier.setValue(S("ndref"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());

  // array
  auto defaultArraySize = Core::Ast::IntegerLiteral::create({{ S("value"), TiStr(S("1")) }});
  tmplt = Ast::Template::create();
  tmplt->setVarDefs(Core::Ast::List::create({}, {
    newSObj<Ast::TemplateVarDef>(S("type"), Ast::TemplateVarType::TYPE),
    newSObj<Ast::TemplateVarDef>(S("size"), Ast::TemplateVarType::INTEGER, defaultArraySize)
  }));
  tmplt->setBody(Ast::ArrayType::create());
  identifier.setValue(S("array"));
  manager->getSeeker()->doSet(&identifier, root, tmplt.get());
}


void LibraryGateway::removeBuiltInTypes(Core::Main::RootManager *manager)
{
  Core::Ast::Identifier identifier;
  auto root = manager->getRootScope().get();

  identifier.setValue(S("void"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("null_type"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("int"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("word"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("float"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("ptr"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("lptr"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("ref"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("temp_ref"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("iref"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("ndref"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("array"));
  manager->getSeeker()->tryRemove(&identifier, root);
}


void LibraryGateway::createGlobalDefs(Core::Main::RootManager *manager)
{
  auto language = manager->getLanguage().getBuf();
  auto coreBinPath = manager->getCoreBinPath().getBuf();
  Char const *platform;
  #ifdef WINDOWS
    platform = "windows";
  #elif __APPLE__
    platform = "macos";
  #else
    platform = "linux";
  #endif

  Str src = S(R"SRC(
    module Process {
      def argCount: int;
      def args: lptr[array[lptr[array[word[8]]]]];
      def optionCount: int;
      def options: lptr[array[lptr[array[word[8]]]]];
      def language: ")SRC");
  src += language;
  src += S(R"SRC(";
      def coreBinPath: ")SRC");
  src += coreBinPath;
  src += S(R"SRC(";
      def platform: ")SRC");
  src += platform;
  src += S(R"SRC(";
    };
    ترجمة ar الـعملية: Process؛
    @دمج عرف Process: وحدة
    {
      ترجمة ar عدد_المعطيات: argCount؛
      ترجمة ar المعطيات: args؛
      ترجمة ar عدد_الخيارات: optionCount؛
      ترجمة ar الخيارات: options؛
      ترجمة ar اللغة: language؛
      ترجمة ar مسار_القلب_التنفيذي: coreBinPath؛
      ترجمة ar النظام: platform؛
    }؛
  )SRC");
  manager->processString(src.getBuf(), S("spp"));
}


void LibraryGateway::removeGlobalDefs(Core::Main::RootManager *manager)
{
  Core::Ast::Identifier identifier;
  auto root = manager->getRootScope().get();

  identifier.setValue(S("Process"));
  manager->getSeeker()->tryRemove(&identifier, root);

  identifier.setValue(S("الـعملية"));
  manager->getSeeker()->tryRemove(&identifier, root);
}


void LibraryGateway::initializeGlobalItemRepo(Core::Main::RootManager *manager)
{
  auto argCount = manager->getProcessArgCount();
  auto args = manager->getProcessArgs();
  auto optionCount = manager->getProcessOptionCount();
  auto options = manager->getProcessOptions();

  this->globalItemRepo->addItem(S("!Process.argCount"), sizeof(argCount), &argCount);
  this->globalItemRepo->addItem(S("!Process.args"), sizeof(args), &args);
  this->globalItemRepo->addItem(S("!Process.optionCount"), sizeof(optionCount), &optionCount);
  this->globalItemRepo->addItem(S("!Process.options"), sizeof(options), &options);
  this->globalItemRepo->addItem(S("!Core.rootManager"), sizeof(void*), &manager);
  this->globalItemRepo->addItem(
    S("RootManager_importFile"), (void*)&RootManagerExtension::_importFile
  );
  this->globalItemRepo->addItem(
    S("RootManager_prefixAlususTemplateClassFuncExpNames"),
    (void*)&RootManagerExtension::_prefixAlususTemplateClassFuncExpNames
  );
  this->globalItemRepo->addItem(
    S("RootManager_insertClassPadding"), (void*)&RootManagerExtension::_insertClassPadding
  );
  this->globalItemRepo->addItem(
    S("RootManager_setRootExecutionFilter"), (void*)&RootManagerExtension::_setRootExecutionFilter
  );
  this->globalItemRepo->addItem(
    S("RootManager_addNoticeListener"), (void*)&RootManagerExtension::_addNoticeListener
  );
  this->globalItemRepo->addItem(
    S("RootManager_removeNoticeListener"), (void*)&RootManagerExtension::_removeNoticeListener
  );
  this->globalItemRepo->addItem(
    S("RootManager_getImportedFiles"), (void*)&RootManagerExtension::_getImportedFiles
  );
  Rt::GrammarMgr::initializeRuntimePointers(this->globalItemRepo.get(), this->rtGrammarMgr.get());
  Rt::AstMgr::initializeRuntimePointers(this->globalItemRepo.get(), this->rtAstMgr.get());
  Rt::BuildMgr::initializeRuntimePointers(this->globalItemRepo.get(), this->rtBuildMgr.get());
}

} // namespace
