/**
 * @file Spp/CodeGen/Generator.h
 * Contains the header of class Spp::CodeGen::Generator.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SPP_CODEGEN_GENERATOR_H
#define SPP_CODEGEN_GENERATOR_H

namespace Spp::CodeGen
{

class Generator : public TiObject, public DynamicBinding, public DynamicInterfacing
{
  //============================================================================
  // Type Info

  TYPE_INFO(Generator, TiObject, "Spp.CodeGen", "Spp", "alusus.org", (
    INHERITANCE_INTERFACES(DynamicBinding, DynamicInterfacing),
    OBJECT_INTERFACE_LIST(interfaceList)
  ));


  //============================================================================
  // Implementations

  IMPLEMENT_DYNAMIC_BINDINGS(bindingMap);
  IMPLEMENT_DYNAMIC_INTERFACING(interfaceList);


  //============================================================================
  // Member Variables

  private: Core::Main::RootManager *rootManager;
  private: Ast::Helper *astHelper;
  private: Ast::CalleeTracer *calleeTracer;
  private: GlobalItemRepo *globalItemRepo;
  private: TypeGenerator *typeGenerator;
  private: CommandGenerator *commandGenerator;
  private: ExpressionGenerator *expressionGenerator;

  private: AstProcessor *astProcessor = 0;
  private: Int tempVarIndex = 0;
  private: Int funcNameIndex = 0;

  // The global var whose destructor is being built, or null if none is, or if a constructor is being built inside it.
  private: Core::Ast::Node *innermostGlobalVarBeingDestructed = 0;


  //============================================================================
  // Constructors & Destructor

  public: Generator(
    Core::Main::RootManager *manager,
    Ast::Helper *ah,
    Ast::CalleeTracer *cTracer,
    GlobalItemRepo *vr,
    TypeGenerator *tg,
    CommandGenerator *cg,
    ExpressionGenerator *eg
  ) :
    rootManager(manager),
    astHelper(ah),
    calleeTracer(cTracer),
    globalItemRepo(vr),
    typeGenerator(tg),
    commandGenerator(cg),
    expressionGenerator(eg)
  {
    this->addDynamicInterface(newSObj<Generation>(this));
    this->initBindings();
  }

  public: Generator(Generator *parent)
  {
    this->inheritBindings(parent);
    this->inheritInterfaces(parent);
    this->rootManager = parent->getRootManager();
    this->astHelper = parent->getAstHelper();
    this->calleeTracer = parent->getCalleeTracer();
    this->globalItemRepo = parent->getGlobalItemRepo();
    this->typeGenerator = parent->getTypeGenerator();
    this->commandGenerator = parent->getCommandGenerator();
    this->expressionGenerator = parent->getExpressionGenerator();
  }

  public: virtual ~Generator()
  {
  }


  //============================================================================
  // Member Functions

  /// @name Initialization Functions
  /// @{

  private: void initBindings();

  /// @}

  /// @name Property Getters
  /// @{

  public: Core::Main::RootManager* getRootManager() const
  {
    return this->rootManager;
  }

  public: Core::Ast::Seeker* getSeeker() const
  {
    return this->rootManager->getSeeker();
  }

  public: Ast::Helper* getAstHelper() const
  {
    return this->astHelper;
  }

  public: Ast::CalleeTracer* getCalleeTracer() const
  {
    return this->calleeTracer;
  }

  public: GlobalItemRepo* getGlobalItemRepo() const
  {
    return this->globalItemRepo;
  }

  public: TypeGenerator* getTypeGenerator() const
  {
    return this->typeGenerator;
  }

  public: CommandGenerator* getCommandGenerator() const
  {
    return this->commandGenerator;
  }

  public: ExpressionGenerator* getExpressionGenerator() const
  {
    return this->expressionGenerator;
  }

  public: void setAstProcessor(AstProcessor *ap)
  {
    this->astProcessor = ap;
  }

  public: AstProcessor* getAstProcessor() const
  {
    return this->astProcessor;
  }

  /// @}

  /// @name Code Generation Functions
  /// @{

  private: static Bool _generateModules(TiObject *self, Core::Ast::Scope *root, Session *session);

  private: static Bool _generateModule(TiObject *self, Spp::Ast::Module *astModule, Session *session);

  private: static Bool _generateModuleInit(TiObject *self, Spp::Ast::Module *astModule, Session *session);

  private: static Bool _generateFunction(TiObject *self, Spp::Ast::Function *astFunc, Session *session);

  private: static Bool _generateFunctionDecl(TiObject *self, Spp::Ast::Function *astFunc, Session *session);

  private: static void _prepareNullaryProcedure(
    TiObject *self, Char const *funcName, Session *session, TioSharedPtr &tgFunc, TioSharedPtr &tgContext
  );

  private: static void _finalizeNullaryProcedure(
    TiObject *self, Session *session, TiObject *tgFunc, TiObject *tgContext
  );

  private: static Bool _generateUserTypeBody(TiObject *self, Spp::Ast::UserType *astType, Session *session);

  private: static Bool _generateVarDef(
    TiObject *self, Core::Ast::Definition *definition, Session *session
  );

  private: static Bool _generateTempVar(
    TiObject *self, Core::Ast::Node *astNode, Spp::Ast::Type *astType, Session *session, Bool initialize,
    TioSharedPtr &tgVar
  );

  private: static Bool _generateVarInitialization(
    TiObject *self, Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode,
    PlainList<Core::Ast::Node>* paramsAstNode, PlainList<Spp::Ast::Type> *paramAstTypes,
    SharedList<TiObject> *paramTgValues, Session *session
  );

  private: static Bool _generateMemberVarInitialization(
    TiObject *self, Core::Ast::Node *astMemberNode, Session *session
  );

  private: static Bool _generateVarDestruction(
    TiObject *self, Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode, Session *session
  );

  private: static Bool _generateMemberVarDestruction(
    TiObject *self, Core::Ast::Node *astMemberNode, Session *session
  );

  private: static void _registerDestructor(
    TiObject *self, Core::Ast::Node *varAstNode, Ast::Type *astType, TioSharedPtr tgVar,
    DestructionStack *destructionStack
  );

  private: static Bool _generateVarGroupDestruction(
    TiObject *self, Session *session, Int index
  );

  private: static Bool _generateStatementBlock(
    TiObject *self, Core::Ast::Node *astBlock, Session *session,
    TerminalStatement &terminal
  );

  private: static Bool _generateStatement(
    TiObject *self, Core::Ast::Node *astNode, Session *session, TerminalStatement &terminal
  );

  private: static Bool _generateExpression(
    TiObject *self, Core::Ast::Node *astNode, Session *session, GenResult &result, TerminalStatement &terminal
  );

  private: static Bool _generateCast(
    TiObject *self, Session *session, Spp::Ast::Type *srcType, Spp::Ast::Type *destType,
    Core::Ast::Node *astNode, TiObject *tgValue, Bool implicit, GenResult &castedResult
  );

  private: static Bool _generateFunctionCall(
    TiObject *self, Core::Ast::Node *astNode, Spp::Ast::Function *callee,
    Containing<Spp::Ast::Type> *paramAstTypes, Containing<TiObject> *paramTgValues,
    Session *session, GenResult &result
  );

  private: static Bool _getGeneratedType(
    TiObject *self, Core::Ast::Node *ref, Session *session, TiObject *&targetTypeResult, Ast::Type **astTypeResult
  );

  private: static Bool _getTypeAllocationSize(
    TiObject *self, Spp::Ast::Type *astType, Session *session, Word &result
  );

  private: static Int _addThisDefinition(
    TiObject *self, Ast::Block *body, Char const *thisName, Ast::Type *astThisType, Bool skipInjection,
    TioSharedPtr const &tgThis, Session *session
  );

  private: static Bool _buildDependencies(TiObject *self, Session *session);

  private: Bool buildGlobalVarConstructor(Session *session, Core::Ast::Node *astVar);

  private: Bool buildGlobalVarDestructor(Session *session, Core::Ast::Node *astVar);

  /// Builds a function that applies the operation generated by varOpCallback to the given global var. This is the
  /// common part of building global constructors and destructors.
  private: Bool buildGlobalVarOpFunction(
    Session *session, Core::Ast::Node *astVar, Char const *funcName, Bool dtor,
    std::function<Bool(
      Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode,
      Core::Ast::Node *astParams, Session *session
    )> varOpCallback
  );

  /// Generates the body of the function built by buildGlobalVarOpFunction.
  private: Bool generateGlobalVarOp(
    Core::Ast::Node *astVar, TiObject *tgContext, Session *session,
    std::function<Bool(
      Spp::Ast::Type *varAstType, TiObject *tgVarRef, Core::Ast::Node *astNode,
      Core::Ast::Node *astParams, Session *session
    )> const &varOpCallback
  );

  /// @}

  /// @name Helper Functions
  /// @{

  private: Str getTempVarName();

  private: void setGlobalVarState(Session *session, Core::Ast::Node* astVar, Int state);

  private: Int getGlobalVarState(Session *session, Core::Ast::Node* astVar);

  private: Str getGlobalVarMangledName(Core::Ast::Node *astVar);

  /// @}

}; // class

} // namespace

#endif
