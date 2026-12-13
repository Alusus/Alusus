/**
 * @file Spp/Ast/ast.h
 * Contains the definitions and include statements of all types in the Ast
 * namespace.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SPP_AST_AST_H
#define SPP_AST_AST_H

namespace Spp::Ast
{

/**
 * @defgroup spp_ast Ast
 * @ingroup spp
 * @brief Classes related to the SPP's AST.
 */

//==============================================================================
// Forward Class Declarations

class NodePathResolver;
class Helper;
class Type;


//==============================================================================
// Types

/// @ingroup spp_ast
s_enum(TypeMatchOptions,
  NONE = 0,
  SKIP_DEREF = 1
);

/// @ingroup spp_ast
class TypeMatchStatus : public TiObject
{
  TYPE_INFO(TypeMatchStatus, TiObject, "Spp.Ast", "Spp", "alusus.org");
  public:
  enum Status {
    NONE = 0,
    AGGREGATION = 1,
    EXPLICIT_CAST = 2,
    CUSTOM_CASTER = 3,
    IMPLICIT_CAST = 4,
    PROMOTION = 5,
    REF_AGGREGATION = 6,
    EXACT = 7
  };
  Int value;
  Int derefs;
  Int rank;
  TypeMatchStatus() : value(0), derefs(0) {
    this->rank = 0;
  }
  TypeMatchStatus(Status v, Int d = 0) : value(v), derefs(d) {
    this->rank = 100000000 * this->value;
  }
  TypeMatchStatus(TypeMatchStatus const &prevValue, Status v, Int d = 0) : value(v), derefs(d) {
    this->rank = 100000000 * this->value + prevValue.rank / 10;
  }
  TypeMatchStatus const& operator=(Status v) {
    this->value = v;
    this->rank = 100000000 * value;
    return *this;
  }
  TypeMatchStatus const& operator=(TypeMatchStatus const &v) {
    this->value = v.value;
    this->derefs = v.derefs;
    this->rank = v.rank;
    return *this;
  }
  bool operator ==(TypeMatchStatus const &v) const { return this->rank == v.rank && this->derefs == v.derefs; }
  bool operator !=(TypeMatchStatus const &v) const { return this->rank != v.rank || this->derefs != v.derefs; }
  bool operator ==(Status v) const { return this->value == v; }
  bool operator !=(Status v) const { return this->value != v; }
  bool operator >(TypeMatchStatus const &v) const { return this->rank > v.rank; }
  bool operator >=(TypeMatchStatus const &v) const { return this->rank >= v.rank; }
  bool operator >(Status v) const { return this->value > v; }
  bool operator >=(Status v) const { return this->value >= v; }
  bool operator <(TypeMatchStatus const &v) const { return this->rank < v.rank; }
  bool operator <=(TypeMatchStatus const &v) const { return this->rank <= v.rank; }
  bool operator <(Status v) const { return this->value < v; }
  bool operator <=(Status v) const { return this->value <= v; }
};

/// @ingroup spp_ast
ti_s_enum(DefinitionDomain,
  TiInt, "Spp.Ast", "Spp", "alusus.org",
  FUNCTION = 0, OBJECT = 1, GLOBAL = 2
);

/// @ingroup spp_ast
s_enum(TypeInitMethod,
  NONE = 0,
  AUTO = 1,
  USER = 2,
  BOTH = 3
);

/// @ingroup spp_ast
/// How a var's init args are used to initialize it.
/// BIND: The init args are passed to the constructor, which binds references.
/// COPY: The var is constructed empty, then the init args are assigned to it.
/// UNRESOLVED: The init args are either the var's type or its initial value, as in `var expression`, which is decided
///             during type deduction, after which it's set to BIND and, if it's a type, moved into the type ref.
ti_s_enum(VarInitMode,
  TiInt, "Spp.Ast", "Spp", "alusus.org",
  BIND = 0, COPY = 1, UNRESOLVED = 2
);

/// @ingroup spp_ast
s_enum(VarTypeDeductionState,
  NONE = 0,
  DEDUCING = 1,
  FAILED = 2
);


//==============================================================================
// Forward Class Declarations

class Function;


//==============================================================================
// Functions

Char const* findOperationModifier(Core::Ast::Definition const *def);

Bool isInjection(Core::Ast::Definition *def);

/// Marks the definition as an injection, limited to the given number of levels (0 means unlimited).
void setInjection(Core::Ast::Definition *def, Int levelLimit = 0);

/// Whether the definition is excluded from lookups that go through injections (the `not_injected` modifier).
Bool isNotInjectedDef(Core::Ast::Definition const *def);

/// Checks whether the definition is a read property (i.e. defined with `handler this.prop: T`, whether as a function
/// or as a function pointer using as_ptr).
Bool isReadPropertyDef(Core::Ast::Definition const *def);

Function* getDummyBuiltInOpFunction();

} // namespace


//==============================================================================
// Includes

#include "callee_lookup_defs.h"
#include "OwnerKeyedCache.h"

//// AST Classes
#include "Block.h"
// Types
#include "Type.h"
#include "DataType.h"
#include "VoidType.h"
#include "IntegerType.h"
#include "FloatType.h"
#include "PointerType.h"
#include "ReferenceType.h"
#include "ArrayType.h"
#include "UserType.h"
#include "FunctionType.h"
#include "Macro.h"
// Containers & Definitions
#include "Module.h"
#include "TemplateVarDef.h"
#include "Template.h"
#include "Function.h"
#include "Variable.h"
// Control Statements
#include "ForStatement.h"
#include "IfStatement.h"
#include "WhileStatement.h"
#include "ContinueStatement.h"
#include "BreakStatement.h"
#include "ReturnStatement.h"
#include "PreprocessStatement.h"
#include "PreGenTransformStatement.h"
// Operators
#include "PointerOp.h"
#include "ContentOp.h"
#include "DerefOp.h"
#include "NoDerefOp.h"
#include "CastOp.h"
#include "PickOp.h"
#include "SizeOp.h"
#include "TypeOp.h"
#include "AstRefOp.h"
#include "InitOp.h"
#include "TerminateOp.h"
#include "NextArgOp.h"
#include "UseInOp.h"
// Misc
#include "ArgPack.h"
#include "ThisTypeRef.h"
#include "AstLiteralCommand.h"

// Helpers
#include "Helper.h"
#include "CalleeTracer.h"
#include "NodePathResolver.h"
#include "custom_data_helpers.h"

#endif
