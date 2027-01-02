# Alusus Changelog

## Version 1.0.0 (2026-xx-xx)

### Compiler Updates

* Optimized parser and lexer performance.
  - Sped up parser route decision caching.
  - Sped up looking up definitions by name by indexing the definitions of each scope, which makes lookups in
    scopes with many definitions faster.
  - Sped up finding existing template instances by indexing the instances of each template, which makes
    templates with many instances, like `ref` and `ptr`, faster.
  - Sped up JIT compilation:
    - Code that isn't optimized, including all preprocessing code, is now compiled with LLVM's fastest code
      generation level.
    - Preprocessing code now reuses a single LLVM target machine instead of creating one for each function.
  - Misc other optimizations.
* Refactored the Core's dynamic function and method bindings:
  - Method bindings now call plain function pointers instead of `std::function`, which improves performance
    and keeps call stacks clean while debugging.
  - Overrides set through a binding cache are now removed automatically when the cache is destroyed, and can
    call the function they override through `callSuper`.
* The `~size` operator now always returns an `ArchWord` instead of the smallest signed integer type that can
  hold the size.
* Added the `within` command, which adds statements to an existing scope:
  `within MyScope def num: 123;` or `within A.B { ... }`. Within a class, it adds to the body of the class.
  The command is represented by the new `Core.Ast.Within` class, which replaces `Core.Ast.MergeList`, and the
  `Seeker` has a new `add` operation that extensions can override to support more kinds of targets.
* Added the `var` command for defining variables, which can deduce the variable type from its initial value:
  - `var x = value` and `var x: T = value` construct the variable without args, then assign the value to it.
  - `var x := value` and `var x: T(args)` pass the value or args to the constructor.
  - Multiple variables can be defined in a single command, as in `var i = 0, j: Int = 1`.
  - Global variables get their initial values assigned in the global constructors, which means the assignment
    is included in offline builds.
  - `var` is now a keyword, so it can no longer be used as identifier at the start of a
    statement.
 * The `def` command no longer accepts an `=` operator, so you can no longer do `def x: Int = value`. For
   initializing a variable's value in the definition the `var` command must be used instead.
* Added support for defining counter variables in for loops, as in `for i: Int = 0, i < 10, ++i` or
  `for (i: Int = 0, j: Int = 1), ...`, or using the `var` command, as in `for (var i = 0), ...`. These variables
  are scoped to the loop.
* Added the `:=` operator as a shortcut for assigning with `~no_deref`, i.e. `r := i` is equivalent to
  `r~no_deref = i`. This operator can't be overloaded.
* Function pointers defined in a parent class can now be overridden through the member variable holding the parent,
  as in `handler this.parent.func() set_ptr { ... }`, instead of `handler (this:Parent).func() set_ptr { ... }`.
  Nested members are supported as well for multi-level inheritance, as in `handler this.child.parent.func() set_ptr`.
* The `~type` operator now accepts any expression, including member access chains like `a.b~type`, and can reference
  class members directly inside the class body.
* Added the literal pointer type `lptr`, which is a pointer type that can be implicitly
  cast to `ptr` but can only be cast from `ptr` explicitly. String literals are now of type
  `lptr[array[Word[8]]]` instead of `ptr[array[Word[8]]]`.
* The qualifier of the `within` command can now be a template instance like `lptr[array[Word[8]]]`, which allows
  defining custom casters and operators for built-in types.
* Custom casters of an injected first member are now found when casting, so with
  `class B { @injection var a: A; }` a `B` can be cast to whatever `A`'s casters produce. Only an injection that is
  the first member is considered. Chains of casters that go in both directions between two types no longer cause an
  infinite recursion in the compiler.
* The `~type` operator now accepts functions, giving their function type, as in `ptr[myFunc~type]`.
* A call on a type, like `MyType(...)`, now considers constructors, `()` operators on the type itself (`this_type`) and
  `()` operators on an object (`this`) together and picks the best match. If a `()` operator and a constructor match
  equally well the `()` operator is chosen. Previously the first `()` operator found won even if a constructor
  matched better.
* Added support for debugging with debuggers such as gdb. Passing `--opt debug=1` makes the compiler generate debug
  info for generated executables and for code that Alusus runs directly, including `preprocess` blocks, which allows
  setting breakpoints on source lines and inspecting the call stack and the values of variables, arguments and
  global variables. Code produced by macros is shown along with the line where the macro was used. Debug builds are
  compiled without optimization unless `optimize=1` is passed as well. Debugging code that Alusus runs directly is
  currently supported on Linux only.
* Added the `@unshared_instances` modifier for class and function templates.
  Every use of such a template creates a new instance, even if the template args match an existing instance, which is useful for templates whose
  instances are modified after creation.
* Renamed `Core.Ast.Definition`'s `target` property to `subject`.
* Made `Process.platform`, `Process.language`, and `Process.coreBinPath` constants instead of variables.
* Fixed the type info registration of `GenericCommand`, `ArgPack`, and `TemplateVarDef`, and the namespace and package
  of the type infos of `TemplateVarDef` and `ArgPack`.
* The `@no_bind` modifier now also applies when its member is accessed explicitly rather than only
  through injection, so with `@no_bind var vtable: ref[VTable]`, `t.vtable.getVal()` calls `getVal` with `t` as `this`
  instead of `t.vtable`.
* Added support for the `@no_bind` modifier on read handlers (`handler this.prop: T`) and method handlers
  (`handler this.method(...)`), including `as_ptr` ones. Members of the value returned by such a handler bind to the
  object the handler was called on, which allows, for example, a child class to define a `vtable` handler that casts
  the parent's vtable to the child's vtable type. Using `@no_bind` with other handlers or with `set_ptr` is an error.
* Added support for the `@injection` modifier on read handlers (`handler this.prop: T`), including `as_ptr` ones,
  which makes the members of the value returned by the handler available in the enclosing type. The handler can
  return by reference or by value, and can be combined with `@no_bind`.
* The `@no_bind` and `@injection` modifiers can now be applied directly to member functions defined with `func`, as in
  `@no_bind @injection @member @operation[""] func prop(this: ref[this_type]): T`, making everything doable with
  `handler` also doable with `func`.
* Shared variables can now be injected (`@shared @injection var config: Config`), as can non-member read properties
  (`@injection @operation[""] func settings(): ref[Settings]`). Similar to shared variables, their members are accessed
  without an object, either through the type or from within the type's own functions. Injecting a shared definition
  was previously an error (SPPG1028). Local variables, including shared ones, can also be injected as read properties
  (`@injection @operation[""] def prop: ptr[func (): ref[Inner]]`).
* Added controls over injection to help resolve conflicts caused by it:
  - The `@injection` modifier now accepts an optional limit on the number of levels reachable through the injection.
    With `@injection[1] var parent: Parent` the members of `parent` are reachable, but not the members of definitions
    injected into `parent`.
  - Added the `@not_injected` modifier, which makes a variable, function, or handler
    unreachable through injections, including the implicit `this` of methods, so it needs to be accessed explicitly
    (e.g. `this.var`). If the definition is itself an injection then the members injected through it are skipped too.
* Added the `@inline` modifier for functions and handlers, which makes the compiler inline calls to
  them, including in unoptimized builds.
* Members of the object can now be accessed from within methods without the `this.` prefix (e.g. `x` instead of
  `this.x`), as `this` is now implicitly injected into the body of every method. Local variables and the method's
  arguments take precedence over members with the same name.
* Changed the precedence rules of name lookup:
  - Injections within a function's body no longer hide the function's arguments or its local definitions, even if the
    injected member is a better match.
  - A name found through an injection, a `use` command, or a scope outside the current function no longer hides
    definitions with the same name further out if it doesn't match the given arguments. The mismatch is only reported
    if nothing else matches the name. Ambiguous matches, and accessing local variables of other functions, are still
    reported right away.
* Added the `~pick` operator, which picks the element matching a given type among multiple
  elements with the same name, as in `print~pick[func (Int)]~ptr` to get a pointer to a specific overload of a
  function, or `count~pick[Int]` to pick between variables with the same name. Elements are picked by an exact match
  of their type.
* The functions of named `as_ptr` and `set_ptr` handlers are now defined as methods named after the handler with an
  underscore prefix, and the pointers are set to those methods. For example, `handler this.f() as_ptr { ... }` now
  defines the method `_f` and sets `f` to it. This allows calling the implementation directly even after the pointer
  is overridden, as in calling the parent's implementation from a child's implementation using `base._f()`.
  Overriding pointers with the same name and type from two different members of the same class, as in multiple
  inheritance, is now an error since both would define the same method. In this case, the pointers need to be set
  manually to methods with distinct names.
* The result of the `~type` operator can now be used like the name of the type, so it can be used with other
  operators, as in `x~type~size`, or to access the shared members of the type, as in `x~type.count`.
* The `alusus` executable now exits with a failure code if any error was reported while building the program, even
  if the parts of the program that were built successfully were executed.
* The compiler no longer stops executing code after encountering a build error. Statements, including preprocess
  statements, are still built and executed after build errors as long as they and what they depend on were built
  successfully. Previously, a build error in one part of the program prevented all subsequent preprocess statements
  from running, which broke code that depends on them, like the generated accessors of AST types. Functions, global
  variables, and types that fail to build are never executed, nor is any code that depends on them.
* Added the `jitCompileThread` command line option. Passing `--opt jitCompileThread=0` makes the JIT that builds
  preprocess code compile on the thread that needs the code instead of a dedicated thread, which programs that call
  `fork` after preprocessing has started need, since the compile thread doesn't exist in the child process.
* Added the `localization` command, which gives the definitions of a given name an additional name in a given
  language, as in `localization fr ajouter: add;`. A single localization applies to every definition of that name in the
  same scope, including overloads defined after it or merged into the scope later. Unlike aliases, localizations add
  names to the existing definitions instead of creating new ones, so tools can find all the names of a definition.
  The command is represented by the new `Core.Ast.Localization` class. `localization` is now a keyword.
* Plain blocks, like the ones used for defining enums (`def MyEnum: { def A: 0; ... }`), can now be merged into
  with `@merge`, just like modules. `Core.Ast.Scope` now implements the `Mergeable` interface instead of
  `Spp.Ast.Module`.
* Renamed the built-in types `Int`, `Word`, `Float`, and `Void` to `int`, `word`, `float`, and `void`, for
  consistency with the other built-in types and keywords, which are all lower case. The built-in `Null` type was
  renamed to `null_type` to avoid conflicting with the `null` value. The upper case names are now aliases defined
  in `Srl` (see below), and they remain the names to use in code. Names generated from types, like the names of
  functions and types in LLVM IR and debug info, now use the lower case names.

### Compiler Fixes

* Fixed a bug where replacing an element at the end of a scope with a `use` statement or an injection, for
  example during preprocessing, caused the new element to be ignored.
* Fixed a bug where enclosing the entire header of a for loop in brackets, as in `for (i = 0, i < 10, ++i)`,
  resulted in an invalid for statement error.
* Fixed a bug where accessing a literal definition of a type through an object, as in `this.label` where `label` is
  defined as `def label: "..."`, resulted in a misleading circular code generation error instead of an invalid
  access to global definition error.
* Fixed a hang when using a type that isn't a data type, like a function type obtained through `~type`, as the
  type of a variable (`def f: MyType.method~type`), an array element, or a function arg. These, and using `Void`
  in any of them, now raise a new SPPG1045 error. Function return types can't be such types either, though they
  can still be `Void`.
* Fixed `~type` failing on the pointer of an `as_ptr` handler when accessed through the type, as in
  `MyType.method~type`, which now gives the type of the pointer.
* Fixed errors in AST nodes that have no source location, like nodes created during preprocessing with
  `newSObj`, being reported without a location. They are now reported at the location of the closest element
  enclosing them.
* Fixed implicit casting through a chain of custom casters failing when the source is a value rather than a
  variable, like a string literal or a function's return value. For example, with casters from `A` to `B` and from
  `B` to `C`, passing the result of a function that returns `A` to a parameter of type `C` failed with an args
  mismatch error, while passing a variable of type `A` worked.
* Fixed a false circular initialization error, or a compiler crash, when a statement or a function uses a global
  variable along with another global variable whose initialization depends on it.
* Fixed the order in which global variables are destructed in executables. They are now destructed in the reverse of
  the order they are initialized in, except that a variable used by another variable's destructor is destructed after
  it.
* Global variables are now also destructed at the end of programs executed directly by the compiler. Previously they
  were only destructed in executables.
* The compiler now reports an error, instead of silently using a wrong order, when the destructors of two global
  variables use each other's variable, or when the constructor or destructor of a global variable calls a function that
  leads to the use of that same variable.
* Fixed the compiler hanging when calling a function that has neither a body nor an `@expname` modifier. It now reports
  an error.
* Fixed `return`, `break`, and `continue` statements outside of functions crashing the compiler or stopping it with an
  internal exception. They are now reported as errors at their location in the source code.
* Fixed debuggers showing all `Bool` values as false.

### Standard Libraries Updates

* String literals are now automatically cast to `String`, so `String` parameters, return values, variables and
  assignments accept literals directly. Literals are cast using the skip-copying constructor, so no memory is
  allocated and nothing is copied, while `CharsPtr` is cast using the regular constructor, which allocates and
  copies the string.
* `String` and `null` are now automatically cast to `Nullable[String]`, so `Nullable[String]` parameters accept
  `String` values, `CharsPtr`, string literals, and `null` directly. The `NullableString` alias, which was used to add a `CharsPtr`
  constructor and assignment operator to `Nullable[String]`, was removed.
* Added the `CharsLptr` alias for `lptr[array[Word[8]]]`.
* `Spp.buildMgr.dumpLlvmIrForElement` now accepts an optional second argument to include debug info in the output.
* Added property accessors to the AST classes in `Core.Ast` and `Spp.Ast`. Each member of an AST class, whether
  stored by value or a child node, can now be read and set as a property, as in `link.first = node` or
  `def.name.value`, instead of going through the `Binding` and `MapContaining` interfaces. The accessors are
  generated from the members of the C++ classes, and the members shared by all nodes (`modifiers` and
  `metadata`) are defined once on `Node`. The members of each class are listed in the Core and Spp references.
* Added the AST enums `Core.Ast.BracketType`, `Spp.Ast.ReferenceMode`, `Spp.Ast.PointerMode`,
  `Spp.Ast.TemplateVarType`, and `Spp.Ast.VarInitMode`, which are `TiInt` based types with their values available as
  static members.
* Added `Core.Ast.Node.getSourceLocations` to return the source locations of an AST node, as objects of the new
  `Core.Ast.SourceLocationInfo` class.
* Added `Spp.astMgr.preprocessFunctionBody` to preprocess a function's body.
* Added full Arabic localization of the AST classes, including their names and members.
* Added the `compiler` module, which imports everything related to interacting with the compiler
  in a single import.
* Added a variant of the `alignThis` macro that receives the type containing the member, for cases where `this_type`
  doesn't refer to that type, like in the functions of a vtable class.
* Added the `Oop` library, which adds support for inheritance and polymorphism through macros that
  generate and connect vtables:
  - `Oop.defVtable` defines a vtable in a base class, to which virtual functions are added with
    `within VTable handler ... as_ptr`.
  - `Oop.inheritClass` inherits a base class, optionally along with its vtable, in which case overrides are defined with
    `within VTable handler this.base.f() set_ptr`.
  - `Oop.inheritVTable` inherits one of the vtables of a base separately, for multi-level and multiple inheritance.
  - Functions of vtables get the object of the class owning the vtable as `this`.
* Added functions for tools that load a program to analyze it without running it, like language servers:
  - `Core.setRootExecutionFilter` sets a filter that decides which root statements and module initializations get
    executed. Preprocessing isn't affected by the filter.
  - `Core.addNoticeListener` and `Core.removeNoticeListener` add and remove functions that receive every notice the
    compiler emits, as objects of the new `Core.Notices.Notice` class, which gives the notice's code, severity,
    description, and source locations.
  - `Core.getImportedFiles` returns the full paths of the source files imported so far.
  - `Spp.buildMgr.checkElements` builds the given modules and functions to report their errors, without outputting
    or executing anything.
* Added `Core.Ast.Definition.getNameLocalizations` to return the names given to a definition by localizations, as
  objects of the new `Core.Ast.NameLocalization` class.
* The Arabic names of the standard libraries are now defined using the `localization` command instead of aliases,
  except for names that refer to definitions in other scopes or to type expressions, which remain aliases.
* The Arabic names of enum values, like the ones of `Spp.SeekerFlags` and `Net.CurlOpt`, are now localizations added
  to the original enum, instead of aliases in a separate Arabic enum. This also fixes the Arabic names of three
  `CurlOpt` values that pointed to misspelled targets.
* Removed the duplicate Arabic names that were misspelled without hamza, leaving only the correctly spelled ones, and
  fixed the spelling of the Arabic names of `Net.CurlOpt.POST`, `Net.CurlOpt.POSTFIELDS`, `Net.CurlOpt.POSTFIELDSIZE`,
  and `Net.CurlOpt.HTTPPOST`.
* Removed the duplicate Arabic names of `Array.assign`, `String.assign`, `Array.clear`, and `Map.clear` that were
  written with shadda, leaving only the variants without it.
* Renamed `Core.addLocalization` to `Core.addStringLocalization` to avoid confusion with the `localization` command.
* `Int`, `Word`, `Float`, `Void`, and `Null` are now aliases defined in `Srl` for the built-in types, replacing
  the `int`, `word`, `float`, and `void` aliases, which are now the names of the built-in types themselves. Code
  that doesn't import `Srl` needs to define these aliases itself. The `bool` and `char` aliases were removed in
  favor of `Bool` and `Char`.
* Renamed the smart reference types `SrdRef`, `WkRef`, and `UnqRef` to `SRef`, `WRef`, and `URef` respectively,
  to make type names shorter and more readable, and renamed the macros `newSrdObj`, `castSrdRef`, and
  `dynCastSrdRef` to `newSObj`, `castSRef`, and `dynCastSRef` to match. On the C++ side, `Srl::SrdRef`,
  `Srl::WkRef`, and `newSrdObj` were renamed to `Srl::SRef`, `Srl::WRef`, and `newSObj` as well.

### Standard Libraries Fixes

* Fixed `getInterface`, `dynCastRef`, and `isDerivedFrom` macros resolving the given object to a different
  element when its name matched a member of the result, like `vtable` and `node`, or the name `self`, which led to
  wrong results or crashes.
* Fixed a crash at exit when inserting objects created by `newSObj` or the `create` functions of AST and basic
  `Ti` classes, like `Identifier.create`, into the AST. These objects are now created through their C++ object
  factories, so they no longer depend on JIT code to be destroyed.
* Fixed `newSObj`, `castSRef`, `allocObj`, `freeObj`, and `freeObjPtr` failing in code that doesn't have
  `use Srl`, since they referred to definitions of `Srl` without qualifying them.
* Fixed a crash in `Spp.astMgr.getSourceFullPathForElement` and `getSourceDirectoryForElement` when the given element
  has no source location, like elements created during preprocessing. They now return an empty string.
* Fixed a crash when a closure captures a variable whose type is
  invalid. It now reports errors instead.


## Version 0.16.0 (2026-10-09)

### Updates to the Compiler

* Refactored the Core to clean up data class hierarchies:
  - Moved `Core::Data::Ast` to `Core::Ast`.
  - Moved `Core::Data::Grammar` to `Core::Grammar`.
  - Removed the `Core::Data` namespace.
  - Inherited all AST node classes from `Core::Ast::Node`.
  - Inherited all grammar node classes from `Core::Grammar::Node`.
  - Embedded the `MetaHaving` and `Printable` interfaces into the `Node` class and removed the interfaces.
  - Moved the modifiers array from `Definition` and `GenericCommand` into `Node`.
* Enabled turning optimization pass on or off in LLVM for both offline builds as well as JIT through command
  line options.
* Replaced the modifier translations in the grammar with modifier actions, which provides more standard
  operations than just translations.
* Added metadata to `Node` to hold various metadata for the Node, while the modifiers array is kept for
  unprocessed modifiers.
* Made the statement's parsing handler capture any unprocessed modifier and store it on the Node.
* Enable defining functions for handling custom modifiers during preprocessing, allowing users to define
  their own modifiers that preprocess the elements on which the modifiers are applied.
* Modifiers that aren't built-in and don't have a matching function now cause an error during preprocessing.

### Fixes to the Compiler

* Errors raised while preprocessing the root scope's modifiers are now reported instead of silently
  stopping the program.
* Fixed passing and returning structs of up to 16 bytes by value to make it compatible with C ABI,
  which allows users to use any C library directly without the need to reinterpret small structures.
* Fixed a bug with member macros when passing multiple arguments to it.

### Updates to the Standard Libraries

* Added the method `Spp.AstMgr.preprocessTypeBody`.
* Treat Array, Map, and String like basic types in closures' auto capture mode, i.e. capture them by value.
* Added `getMetadata`, `setMetadata`, and `removeMetadata` methods to `Core.Ast.Node`.
* Added the `metadata == "..."` search criterion to the seeker (used through `Spp.astMgr.findElements`), to
  find elements that have a given metadata name set regardless of its value.
* Added `Core.Basic.Containing.findElementIndex` method, which finds the index of a given element within a
  container.
* Added `Spp.AstMgr.addPossiblyMergeableElement` method, which lets user code insert or merge an AST element
  into a container the same way the compiler merges elements coming from `preprocess` blocks and macros.
* Renamed `Srl.Time.getDetailedTime` to `Srl.Time.getDetailedLocalTime`.
* Added `Srl.Time.getDetailedUTCTime`.
* Fixed some Arabic localizations.
* Added `Spp.AstMgr.getStringFromStringParams`.
* Renamed the `format` modifier used by `StringBuilder` to `stringFormater`.
* Added an optional fourth argument, `optimize`, to `Spp.BuildMgr.buildObjectFileForElement`.
* Added an `optimize` member to `Build.Exe` and `Build.Wasm` to request optimized code.

### Bug Fixes in the Standard Libraries

* Fixed a bug in basic TI types on Alusus side that can cause double memory freeing in some cases.
* Fixed `Core.Ast.Node`'s metadata methods depending on the user having `use Srl`.


## Version 0.15.3 (2026-08-28)
<details>

* Add new helper macros to Srl:
  - allocObj
  - newObj
  - freeObj
  - freeObjPtr
* Fixed a bug in `Build` module causing buffer overflow.
* Fixed a bug in `Array.setLength`.
* Fixed a bug in `AstMtr.getModifierStringParams`.
* Replaced HTML documentation with a markdown version.
* Restructured the SRT documentation.
</details>


## Version 0.15.2 (2026-07-10)
<details>

* Fixed a bug in `Srl.Map.setAt`.
</details>


## Version 0.15.1 (2026-06-14)
<details>

* Fixed infinite loop issue in the compiler when facing circular injections (`@injection`).
* Fixed an issue in `Regex.Matcher` when dealing with parenthesis for creating regex groups.
</details>


## Version 0.15.0 (2026-05-16)
<details>

### Updates to the Compiler

* Switch the code generator to use LLVM 18 instead of LLVM 10.
* Added a command line flag for specifying arbitrary options to be used by the
  compiler or the libraries.

### Updates to the Standard Libraries

* Updates to APM:
  - Renamed `Apm.importFile` to `Apm.importPackage`.
  - Made the version required when specifying a package to import.
  - Enabled specifying a version range, enabling APM to match the latest available
    version matching that major or major-minor range.
  - Added an option to trigger package updates.
  - Added an option to force re-importing the packages.
  - Added `apm info` cli command to show available versions for a specific package.
* Added `Array.setLength` method.
* Fixed some issues with the `Array` class.
* Fixed incorrect signature for `System.sleep`.
</details>


## Version 0.14.2 (2026-01-11)
<details>

* Fixed issues with C ABI compatibility when passing and returning struct type data to/from
  functions.
</details>


## Version 0.14.1 (2025-11-15)
<details>

* Fixed a bug in `Spp.astMgr.findModifierForElement`.
* Fixed a bug in type `StringBuilder`.
</details>


## Version 0.14.0 (2025-11-11)
<details>

* Update the algorithm for building dependencies to avoid circular dead locks when those deadlocks
  aren't caused by the user's code itself.
* Added `Fs.isDir` function.
* Added `alignThis` macro to help with multiple inheritance.
* Fixed typo in the Arabic localized name of `Time.getDetailedTime`.
</details>


## Version 0.13.1 (2025-02-08)
<details>

* Fixed an issue with using `Passage` with template arguments.
* Fixed an issue causing the compiler to hang when an instance of `Passage` causes a closed cycle.
</details>


## Version 0.13.0 (2024-11-12)
<details>

### Updates to the Compiler

* Enabled using pointers to refer to callees when generating code during preprocess operations
  without the need to use qualifiers that refer to the callee by their source code name.
* Changed casting between pointer and integer types only allowed when casting with `ArchInt` type
  and not with other `Int` types, even if the bit count matches. This makes dealing with AST
  indepedent from the execution environment.
* Made casting between `ArchInt` and other integer types assume the bit count of `ArchInt` not
  to be determined and accordingly prevents implicit casting if there is a possibility of data
  loss regardless of current architecture. Previously it used to determine the bit count of
  `ArchInt` based on current architecture and determines castability accodingly, which makes
  the AST dependent on the architecture.

### Updates to the Standard Libraries

* Added the following methods to `Spp.astMgr`:
  * `getClassVars`
  * `getClassVarNames`
  * `getClassFuncs`
  * `getClassFuncNames`
  * `getModifierParams`
  * `insertCopyHandlers`
  * `matchTemplateInstance`
  * `isCastableTo`

### Compiler Fixes

* Fixed issue with `Definition` AST class not properly setting ownership its modifiers.

### Standard Libraries Fixes

* Fixed an issue with `create` function of basic AST types.
* Fixed bugs in the following `Spp.astMgr` functions:
  * `findElements`
  * `getClassVarNames`
  * `insertCopyHandlers`
</details>


## Version 0.12.1 (2024-07-05)
<details>

Fixed a bug in `StringBuilder`.
</details>


## Version 0.12.0 (2024-07-05)
<details>

### Updates to the Compiler

* Added `@priority` modifier to allow the user to give priority to certain global var
  initializations.

### Updates to the Standard Libraries

* Added support for mixins through the `Spp.astMgr.insertMixin` method.
* Added the following methods to `Spp.astMgr`:
  * `getDefinitionName`
  * `getFuncArgTypes`
  * `getFuncArgType`
* Enable updating the linker's filename as well as the target triple in `Build` module.
* Enable overriding memory allocation functions in `Memory` module.
* Added `StringBuilder` class to enable high performance string building.

### Compiler Fixes

* Fixed a compiler issue causing global vars within modules to be compiled and included in the
  generated unit even if those vars aren't referenced by any code being compiled.
* Fixed an issue with the order of executing global constructors.

### Standard Libraries Fixes

* Fix in `Possible` to prevent unintentional casting to `value` without going through the custom caster.
* Fixed some issues in `String` class.
</details>


## Version 0.11.3 (2023-09-11)
<details>

### Updates to the Compiler

* Enable implicit deep custom casting. This allows implicit casting in situations where the target
  type is only reachable through multiple layers of custom casting. Previously, it was allowing only
  a single level.

### Compiler Fixes

* Fixed the error detefction when passing a function as a boolean value in conditional statements.
* Fixed an issue in prioritizing local callees over injected ones. This solves an issue around
  overriding functions in child classes.

### Standard Libraries Fixes

* Fixes to assignment and casting handlers of `Nullable` class.
</details>


## Version 0.11.2 (2023-08-22)
<details>

### Compiler Fixes

* Fixed the detection of terminal statements inside command packs (~use_in operator).
</details>


## Version 0.11.1 (2023-08-15)
<details>

### Compiler Fixes

* Fixed an issue with nested compilation (compilation that is triggered during the preprocessing of another
  compilation).
</details>


## Version 0.11.0 (2023-07-26)
<details>

### Compiler Fixes

* Fixed an issue with >> operator causing unsigned integer to be converted to signed.

### Updates to the Standard Libraries

* Added `String.parseHexDigit`.
* Added `Net.uriEncode`.
* Added `Net.uriDecode`.
* Changed the type of `Error.getCode()` from Int to String.
</details>


## Version 0.10.0 (2023-07-08)
<details>

### Updates to the Compiler

* Added support for member macros.
* Casting of pointers and references from a user type to the type of the first member variable of that user type is no
  longer implicit unless if that member var is defined as an injection. In other words, casting is only implicit in
  cases of inheritance.
* Added two new template argument types: module and ast_ref.
* Improved build notice reporting.
* Fixed an issue in compiling logical oeprators when the second operand uses temporary variables.
* Enabled using the `~cast` operator to cast ref types to other ref types.

### Updates to the Standard Libraries

* Added function for computing result type of an expression AST.
* Enabled importing multiple files at once from a package using a single call to Apm.importFile. This is useful for
  avoiding unnecessary network requests that would result from multiple calls to Apm.importFile on the same package.
* Added `String.realloc` method.
* Added `Core.addLocalization` function.
* Added `isNull` to SrdRef, WkRef, and UnqRef.
* Added `isNull` to closures.
* Enable auto casting of `SrdRef` and `WkRef` to refs of parent classes.
* Added `Regex.Matcher` type to allow initializing a regular expression once and useing it with multiple match
  operations instead of re-initializing the regex with every match operation.
* Added `initialize` and `release` methods to class `Srl.Regex.Matcher`.
* Added `slice` method to class `Srl.Array`.
* Updated `Build` module to allow adding multiple string dependencies in one call.
* Updated `Build` module to allow linking against non-system shared objects. The build class will automatically
  copy non-system shared objects to the target directory after the build.
* Added `getThisSourceDirectory` macro for getting the directory where the current source file resides.
* Added a version of `Array.add` to add an entire array to the current array.
* Added the function `getBuildDependencies` to `Net` module.
* Added the classes: `Error`, `GenericError`, `Possible`, and `Nullable`.

### Compiler Fixes

* Fixed an issue with imports when symbolic links are involved causing multiple imports of the same file to appear to
  the compiler as imports of different files resulting in duplicate code.
* Fixed a bug with global variable initialization when the same var is used in jit as well as preprocess during the
  execution of the same root statement, resulting in the variable being used before initialization.
* Fixed `not` operator issue causing the operator not to accept classes having Bool casting handlers.
* Fixed an issue with callee lookup of assign operators where indirect casting operators are given equal rank as
  direct casting operators resulting in multiple-match error.
* Fixed an issue with callee lookup of assign operators where multiple-match errors are not reported correctly.
* Fixed an issue with temp var definitions when the var needs to be casted using a custom caster before it can be
  assigned to the target var.
* Fixed an issue with the compiler when defining a class inside the init handler of another class, causing the
  initialization of the inner class to fail.
* Fixed an issue with `handler` command when using the `set_ptr` option multiple times in the same class on the same
  function to override the previous implementation.
* Fixed a bug with `~no_deref` operator causing an exception in certain cases.
* Fixed a bug with handling multiple callee match errors resulting in compiler crash.
* Fixed an issue with nested preprocess statements causing AST trees to be inserted in the wrong location in some
  cases.
* Fixed a segfault during compilation of some cases of circular references.

### Standard Libraries Fixes

* Fixed an issue in closure pointer initialization.
* Fixed an issue with closures causing conflict with closure payload variables named `d`.
* Fixed the signature of `Srl.Net.CurlEasy.getInfo`.
* Fixed issues in Arabic localizatoin of `Srl.Net` module.
* Fixed a bug in `castSrdRef`.

### Other Updates and Fixes

* Modernize Alusus build scripts and make it depend on vcpkg to manage dependencies in addition to other various
  improvements to the build scripts.
* Build wasm-ld and include it with Alusus to avoid potential conflict between the version of LLVM used by
  Alusus and the version LLVM used by the wasm-ld provided by the OS.
* Fixed an issue in `apm link` command when dealing with spaces in folder names.
</details>


## Version 0.9.0 (2022-06-20)
<details>

### Updates to the Compiler

* Added support for function and handler templates.
* Added support for creating custom grammars, like custom expressions.
* Added ~use_in operator which can be used to write command packs with the ability to specify the name of the target
  variable instead of always defaulting to `this`.
* Implemented PreGenTransformStatement class which allows preprocess statements to insert code translation that
  would be performed right before generation instead of being performed during preprocessing.
* Detect circular class code generation that can be triggered in some cases of nested preprocess statements.
* Make callee tracing smarter about using or skipping the auto defined `this`.
* Minor refactoring for better source readability and maintainability.

### Updates to the Standard Libraries

* Added support for closure payload capture modes.
* Added comparison operator to closures.

### Breaking Changes

* Fixed a typo in the Arabic name of the String.slice function.

### Compiler Fixes

* Fixed a bug in handling auto created this, where an auto created `this` (for class constructors) is incorrectly
  picked up during callee lookup in some cases.
* Fixed a bug in handling missing template arguments.
* Fixed a bug in handling invalid member variables.
* Fixed a bug in handling parsing errors in handler operation.
* Fixed a bug causing exceptions during preprocessing when handling parenthesis in some cases.
* Fixed a bug in handler command when specifying a different type for `this`.
* Fixed various issues in build notices:
  - Reduce unnecessary build notice duplicates in some cases.
  - Prevent loss of source location stack when a preprocess is triggered.
  - Fixed missing build notice location stack in the ~size operator.
* Other minor fixes.

### Standard Libraries Fixes

* Reduced build notice duplicates in closures.
* Fixed an issue when closures try to access `this` in command packs or in class bodies outside of functions or
  handlers.
* Fixed an issue with String._release.
* Fixed a bug where a closure cannot use `this` of a containing member function due to conflict with the closure's
  own `this` variable.
* Other minor bug fixes.

### Other Updates

* Fix the build on arm64 architecture.
* Documentation updates and typo fixes.
* Updated the logo in the documentation.
* Various updates to GTK syntax highlighting.
</details>


## Version 0.8.1 (2021-09-27)
<details>

* Fixed a bug in closures when declared inside a template and using a template argument as the type of a closure
  argument.
* Fixed a bug in using user types as arguments to variadic functions.
* Fixed a bug in comparing variadic function pointers.
* Updated the error message for type-mismatched assign operations when the assignee is a function pointer.
</details>


## Version 0.8.0 (2021-09-06)
<details>

### Updates to the Compiler

* Added support for command packs, which are sets of statements applied on an object using the `.{}` operator. This
  enables applying those statements on the object without repeating that object name in every statement.
* Added support for anonymous functions, which are functions defined inside expressions without a name.
* Enable the `handler` command to define member functions in a syntactically cleaner way.
* Added support for object properties which can be defined by applying `@operation` modifier on functions.
* Enable the `handler` command to define class properties in a syntactically cleaner way.
* Enable the `handler` command to define class methods and properties as function pointers rather than regular
  functions. This is useful for polymorphism.
* Added the `@no_preprocess` modifier to `ast` command to prevent preprocessing on the body of the command. This feature
  enables the user to postpone preprocessing on `ast` bodies until that body is inserted into the target location.
* Added a new type of template arguments, which is `ast` type. This type enables the user to pass a code as an argument
  to templates.
* Enable the `()` operator to be customized on classes (rather than objects). By default, applying the `()` op
  on types results in a temp variable of that type on the stack. By customizing this operator the user can override
  this behavior; for example, by creating an object on the heap instead of a temp variable on the stack.
* Enable putting statement in nested blocks, i.e. enable writing a code block inside another code block without the
  inner block being the body of some command (like if statements for example). This feature is useful in controlling
  the lifecycle of local variables by defining them alongside the statements that use them inside a block, so it can
  be automatically destructed once control goes out of the block.
* Improve performance of type lookup by keeping temporary copies of lookup results to speed up future lookups.
* Some internal refactoring and clean ups.

### Updates to the Standard Libraries

* Added a library to enable closures.
* Enable the user to define custom commands by adding new entries to the grammar dynamically.
* Added `astMgr.getVariableDomain` function for enquiring about the domain in which a variable is defined.
* Enable raising build messages programmatically.
* Enable programmatically enquiring about the current location of AST insertion point.
* Enable instantiating AST objects from within Alusus programs.

### Breaking Changes

* Replace the `type` keyword with `class` for defining new user types.
* Removed support for `@shared` and `@no_bind` modifiers from function definitions and instead added support for
  `@member` modifier for marking functions as member functions. Defining functions within class bodies no
  longer automatically make them member functions; the user will now need to add the `@member` modifier to make
  them member functions. Also, defining member functions now require manually adding `this` argument to the
  function definition. The aim for these changes is to simplify function definitions and remove the confusion
  caused by these modifiers and by the preprocessing that updates function definitions behind the scenes.

### Compiler Fixes

* Fixed an issue with the `use` command that causes following the `use` target that are deeper than one level.
* Fixed an issue in the grammar of function definitions.
* Fixed an issue with type lookup when the type name is mentioned in parenthesis.
* Fixed an issue with `~ast` operator.
* Fixed an issue in the `preprocess` command where dependencies of the preprocessing code cause the re-compilation
  of the same `preprocess` statement, which results in a segmentation fault.
* Fixed an issue causing global constructors to be called more than once during the same program execution.
* Fixed an issue with `dump_ast` command causing exceptions when the command target is not found.
* Fixed an issue in reporting errors in member variable definitions causing exceptions instead of regular build errors.
* Fixed an issue in calling function pointers when the return type has custom initializations (user defined
  constructors).
* Fixed some minor bugs in callee lookup.

### Standard Libraries Fixes

* Fixed an issue with memory handling in `Array.insert` and `Array.remove` functions.
* Fixed an issue with memory handling in the `String` type.
</details>


## Version 0.7.0 (2021-02-22)
<details>

### Updates to the Compiler

  * Updates to improve object oriented programming:
    - Added definition injection feature using the `@injection` modifier. This will enable type inheritance.
    - Added pointer to member functions which can be used to enable polymorphism.
    - Added support for constructors with arguments.
  * Programming the compiler:
    - Added `preprocess` command to enable execution during compilation.
    - Added `ast` command to allow passing AST (source code trees) as data to compiler functions.
    - Added functions to dynamically generate and insert source code during the `preprocess` execution.
    - Added interoperability between Alusus code and the compiler's C++ code. This allows the programmer access to the
      compiler and its data structures.
    - Added functions for scanning and querying the source code.
  * Enable preprocessing in the root.
  * Preprocessing now happens on demand rather than up-front.
  * Enabled pointer arithmetic.
  * Enabled generating web assembly output.
  * Added `ArchInt` and `ArchWord` types as integer types with bit count equal to the bitcount of pointers on the
    current architecture.
  * Added `temp_ref` type to enable automatic conversion of values to variables during function calls, when the function
    expects a reference rather than a value.
  * Added support for variadic functions.
  * Using the curly brackets in variadic function calls saves the user from having to provide the number of arguments.
  * Template types improvements:
    - Added `~no_deref` operator to force operations to be applied to the reference rather than the referenced object.
      This enables supporting reference in template types.
    - Enabled extending a specific template instance.
    - Enabled default values for template arguments.
  * Added the global var `Process.platform` to detect the current operating system.
  * Enabled detecting the name of the file being compiled.
  * Enabled the `or` (`||`) operator in import statements.
  * Enabled importing source files without specifying file extension.
  * Enabled omitting file extension when specifying the filename in the command line.
  * Upgrade LLVM to version 10.
  * Added support for macOS.

### Updates to the Standard Libraries

  * Added smart references to simplify memory garbage collection.
  * Added the type `Map`.
  * Added a version of `Array.add` that receives a group of elements to be added at once.
  * Additions for `String`:
    - `findLast`
    - `format`
    - `parseInt`
    - `parseFloat`
  * Additions for `Build` module:
    - Support for generating wasm files.
    - Enabled setting custom build flags.

### Breaking Changes

  * Defining a function pointer inside a type makes that a member function pointer instead of a global function pointer.
    To define a global function pointer inside a type the `@shared` modifier has to be used.
  * Removed the `globals.alusus` file and moved its definitions to `Srl/srl.alusus`.
  * Removed the `Build.Exe.new` function in favor of depending on type initialization handlers. Users should now define
    a variable of type `Build.Exe` instead of using `new`.

### Compiler Fixes

  * Few bug fixes related to callee lookup.
  * Fixed a bug in generating type auto constructors.
  * Fixed a bug in casting references.
  * Fixed a bug in casting user types.
  * Fixed a bug in initializing temporary variables of template types.
  * Fixed a bug in destructing temporary variables.
  * Fixed a bug in arithmetic assign operators.
  * Fixed few bugs in constructing and destructing variables.
  * Fixed a bug in differentiating between user defined references and implicit (compiler generated) references.
  * Fixed a bug in generating global constructors.
  * Fixed a bug with dealing with wrong types in variable definitions.
  * Fixed a bug in the `~ast` operator.
  * Fixed a bug in macros when the macro contains a definition with `@merge` modifier.
  * Fixed a bug in `use` command.
  * Few bug fixes related to dealing with user errors.
  * A lot of other minor fixes.

### Libraries Fixes

  * Fixed `String.append`.
  * Fixed a bug in `Array` type.
  * Fixed a bug in defining dependencies in `Build` module.
  * Improved error messages in `Build` module.
</details>


## Version 0.6.1 (2020-02-18)
<details>

### Fixes

  * Fixed a bug in the code generator resulting in destructors not being called on function arguments.
  * Fixed a bug in the code generator causing a crash when chaining assignment operators (like: x = y = 0).
  * Fixed a bug in function `String.trim`.

### Additions and Changes

  * Added `System.exit` function to SRL.
  * Made the enlargement of Array buffer exponential rather than linear.

### Breaking Changes

  * Unified all definitions of plain strings to `ptr[array[Char]]` instead of `ptr[Char]`.
</details>


## Version 0.6.0 (2020-01-24)
<details>

### What's New

  * Added the type `ref` to simplify dealing with pointers.
  * Initial support for object-oriented programming:
    - Added support to member functions.
    - Enabled customizing type initialization & destruction.
    - Objects with custom initialization are automatically passed by reference.
    - Added the tilde command `~init` to enable initializing dynamically allocated objects.
    - Added the tilde command `~terminate` to enable destroying dynamically allocated objects.
    - Added the command `handler` to enable operator overloading.
  * Added support for template types.
  * Additions to the Standard Runtime Library:
    - `String` type to simplify working with dynamic strings.
    - `Array` type to simplify working with dynamic arrays.
  * Code in module scope or type scope is now being executed.
  * Support for building executables.
  * Made the grammar more tolerant to missing semicolons.
  * Enabled passing multiple arguments to modifiers.
  * User can now read values passed to modifiers.
  * Improvements to Alusus Package Manager (APM):
    - Enabled installing multiple packages with the same name at the same time if they belong to different authors.
    - Enabled installing multiple versions of the same package at the same time.
    - Added the commands `link` and `unlink` to simplify testing packages locally before pushing the changes upstream.
    - Improvements to notifications.
  * Big improvement to tokenizing and parsing performance.

### Breaking Changes

  * Moved regular expressions functions to a separate module (Regex).
  * Moved the function `dumpLlvmIrForElement` to `Spp` module.
  * Renamed the type `Time` to `DetailedTime` in `Time` module.

### Fixes

  * Fixed an issue when executing code at root scope.
  * Fixed an issue with `Regex.match` function.
  * Fixed few issues in APM.
  * Fixed a performance issue with templates.
  * Fixed an issue preventing macros from being used at root scope.
  * Fixed an issue with parsing synchronization after syntax errors are encountered.
  * Fixed an issue with parsing `"["` and `'['`.

### Internal Changes

  * Removed state branching from the parser. This feature wasn't being used and was affecting performance.
  * Simplified the code of the parser and the lexer.
  * Renamed MacroProcessor to AstProcessor.
</details>


## Version 0.5.0 (2019-05-20)
<details>

### What's New

  * Enable execution of code in the root scope outside of modules and functions.
  * Enabled `use` command in the root scope.
  * Enabled assigning values in variable definition statements.
  * Added a simple package manager.
  * Enabled shorter syntax for functions, modules, types, and macros. You can now define functions using the `function`
    keyword directly without the need for `def`. The same applies to modules, types, and macros.
  * Enabled multi-line comments.
  * Enabled \u, \U, \x, and \f escape sequences in strings.
  * Added a library for sending network requests.
  * Added a library for extracting zip files.
  * Added regular expression functions.
  * Added `Process.language` global variable to carry the code of the currently
    selected system language.
  * Enabled the % operator on float numbers.
  * Added line numbers to interactive mode.
  * Raise a build error when return statements are missing.
  * Raise a build error for unreachable code.
  * Limit code generation to only the elements needed for the execution rather
    than building the entire source code.
  * Improved implicit casting of pointers to pointers.

### Backwards Incompatible Changes

  * Removed the `run` command which is no longer needed.
  * Replaced the `dump_llvm_ir` command with a function.

### Fixes

  * Fixed an issue with detecting current system language.
  * Fixed an issue with build script

### Internal Changes

  * Use version 7.0.1 of LLVM instead of the old version 3.3.
  * Migrated build scripts to Python instead of Bash.
  * Use regular inheritance instead of virtual inheritance in Alusus classes.
  * Added RootScopeHandler dynamic class to allow easier overriding the handling
    of elements added to the root scope.

That's in addition to many other smaller fixes and additions to the standard
runtime liraries.
</details>


## Version 0.4.1 (2019-03-13)
<details>

### What's New

  * Added support for passing process arguments to the running start function.
  * If the start function returns a non-zero value the result is used as an exit
    code for the Core.
</details>


## Version 0.4.0 (2019-02-25)
<details>

### What's New

  * Added support for macros which allow the programmer to put a group of
    commands into a macro that can then be reused elsewhere. This feature is
    conceptually similar to C macros, but its implementation is different.
    While macros in C are executed as a preprocessor working on characters, in
    Alusus macros are part of the parsing process, which leads to the following
    differences:
    - In Alusus macros are limited to the scope in which they are defined unlike
      C macros which can't be scoped. In other words, if you define a macro in
      Alusus within a certain scope (a module for example) then tried to use it
      outside of that scope the compiler will error out unless you mention the
      full path leading to that macro.
    - In Alusus you can define multiple macros with the same name if they are
      defined in different scopes. In C you can't do that.
    - In Alusus parsing errors inside macros are detected during the parsing of
      the macro itself, whereas in C parsing errors won't be detected until the
      macro is used somewhere.
    - In Alusus you can't define macros containing partial commands or partial
      rules like you can in C.
  * Added the command `use` which allows the programmer to tell the compiler to
    search for identifiers within a certain scope by default. For example,
    instead of having to mention `Srl.Console.print` multiple times, the user
    can type `use Srl.Console` and then elsewhere only type `print`.
  * Added support for constant definitions, which allow the user to give a name
    to a certain constant value. For example: `def PI: 3.141592`.
  * Empty brackets can now be dropped from function definitions if those
    functions take no args and return nothing.
  * Defining a pointer without specifying its content type now defaults it to
    a void pointer.
  * Allow the definition of global vars and functions inside the bodies of user
    types. This is similar to the use of `static` keyword in C++ class members.
  * Pointer to user types are now implicitly casted to pointers of the type of
    the first member within that user type. For example, if you have a user type
    whose first element is an Int, then a pointer to that user type will now
    implicitly be castable to an Int pointer.
  * Added an experimental GUI library based on GTK. This is still experimental
    and it only includes a small subset of GTK, but the user can easily add
    any missing parts. The included elements are windows, header bars, message
    dialogs, buttons, toggle buttons, checkboxes, menus, entry fields as well as
    images. If the user needs anything outside of this it can be added by simply
    defining the needed functions. The user can refer to Alusus GTK library to
    know how it's done.

### Fixes

  * Fixed a bug in parsing expression lists.
  * Fixed a bug in function code generation.
  * Defining global variables of type array or user types is now possible.
  * Fixed an issue in detecting the system's display language.
  * Fixed a problem in parsing function args when those args have no names.
  * Few other internal fixes.
</details>


## Version 0.3.0 (2018-09-26)
<details>

### What's New

  * Improved the support for basic data types. The list now includes:
    - 8, 16, 32, and 64 bit integers.
    - 8, 16, 32, and 64 bit words (unsigned ints).
    - 32 and 64 bit floats.
    - boolean.
  * Basic types are now templates that take the size as argument. e.g. Int[16],
    Float[64]. Default size is considered if no params are provided.
  * Added support for function pointers.
  * Enabled pointer comparisons and casting between pointers and integers.
  * Added support for `else` clause in if statements.
  * Added support for `break` command in loops.
  * Added support for `continue` command in loops.
  * Added support for modifiers.
  * Added proper support for namespacing.
  * Enable merging definitions through the @merge modifier. This will allow
    adding more definitions into existing modules or types.
  * Signature can be omitted now from function definitions if it has no args and
    return void.
  * Added a Standard Runtime Library which includes the following sub modules:
    - Console: Functions used in the terminal.
    - System: Misc system functions.
    - Memory: Memory allocation and other related functions.
    - String: Manipulating and accessing strings.
    - File: File access functions.
    - Math: Math functions.
  * Removed the `link` command and replaced it with a modifier on normal
    function definitions.
  * Declaring user types is now done with the `type` keyword instead of
    `struct`.
  * Referencing arrays is now done with parenthesis instead of square brackets.
  * Renamed SCG (Standard Code Generator) into SPP (Standard Programming
    Paradigm).
  * Added `dump_ast` command to dump the AST tree of a certain element.
  * Renamed the `build` command, which only dumped the LLVM IR code, to
    `dump_llvm_ir`.
  * The `run` command now takes a reference to the entry point function, which
    now can be named anything.
  * Supported internationalization in build notices.
  * Improvements to implicit casting.
  * Various small improvements in expressions.
  * Added a simple interactive mode, though this is mostly useful for Alusus
    compiler or code generator developers rather than end users.

### Fixes

  * Improved build error messages.
  * Fixed issues where build error location was not reported correctly.
  * Fixed an issue in generating functions with non-ascii names.
  * Improved automated test coverage and unified all tests around simpler E2E
    tests.
  * Many bug fixes.

### Internal Changes

  * Complete re-write of the standard library to streamline it and make it more
    maintainable.
  * Major refactoring in the Core to simplify the code base.
  * Split target specific code in the standard library (SPP) from the rest of
    the library, making it easier in the future to target platforms other than
    LLVM.
  * Added support for template interfaces.
  * Implemented dynamic interfaces.
  * Standard libraries can now be dynamically modified at run time.
  * Removed dependency on Boost and Catch.
  * Switched the build to C++17.
  * Few changes in naming conventions.
  * Disabled RTTI, which is no longer needed.
</details>


## Version 0.2.1 (2015-11-28)
<details>

### What's New

  * Support for casting between different pointer types.
  * Support for casting from pointer to integer.
  * Added ~size operator for obtaining the size of a variable or an expression
    in memory.
  * Added char data type.
  * Refactored the Core's data framework to make it generic and streamlined.
    This change is needed by SCG to enable it to use the Core's data framework
    to store compiled code. This work is a preparation to start implementing
    namespaces and other object-oriented features.
  * Improved performance of the parser.

### Fixes

  * Fixed the naming convention of the SCG source code.
  * Various cleanup and minor bug fixes.
</details>


## Version 0.2.0 (2015-04-27)
<details>

### What's New

  * Support for automatic type deduction during variable definition. For example
    this statement will automatically determine the type of i as integer:
    def i = 5;
  * Support for explicit and implicit casting.
  * Support for unary -, prefix ++, and prefix -- operators.
  * Support for calling functions defined later in the module.
  * Enabled linking to third party shared libraries.
  * Replaced some operators with more familiar operators. The assignment
    operator is now = instead of :=, and the comparison operator is now
    == instead of =. The negation operator is now using ! instead of ^.
  * The 'import' command now searches through multiple paths for the requested
    file rather than only the current directory.
  * Support for UTF8 in the lexer.
  * Added 'alias' definition type. This is useful for localization of the
    language.
  * Arabic localization. It's now possible to write your source code in Arabic.
  * Improvement to compilation error reporting:
    - Bracketed code blocks are properly skipped now when trying to find the end
      of the statement after an error.
    - Error location is properly reported now. Error messages include the source
      file, line, and column at which the error is found.
    - More errors are reported before the compiler quits.
  * Eliminated the need to modify LD_LIBRARY_PATH environment variable to run
    the compiler.
  * Internal refactoring:
    - The SCG now uses the Core's exception classes.
    - Streamlined the classes in the Core::Data namespace to improve the design
      and eliminate unneeded complexity.
    - Streamlined the Core namespace by reducing the number of inner namespaces.
    - Switched the lexer to use the same data classes defined in Core::Data
      rather than its own separate classes.
    - Improved the design of the data references subsystem of the Core making it
      more generic and extensible.
    - Removed ParsedDataBrowser and replaced its references with calls to the
      improved data references subsystem.

### Fixes

  * Expressions with multiple binary operators now work properly.
  * Handling some memory leaks.
  * Various bug fixes.
</details>
