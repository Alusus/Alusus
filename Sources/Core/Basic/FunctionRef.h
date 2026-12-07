/**
 * @file Core/Basic/FunctionRef.h
 * Contains the header of class Core::Basic::FunctionRef.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef CORE_BASIC_FUNCTIONREF_H
#define CORE_BASIC_FUNCTIONREF_H

namespace Core::Basic
{

template <class F> class FunctionRef;

/**
 * @brief A non-owning reference to a callable.
 * @ingroup core_basic
 *
 * Unlike std::function, this doesn't copy the callable or allocate memory, and calling it goes through a single
 * function pointer. It's meant for callback args that are only called during the call that receives them. It only
 * refers to the callable, so it must not outlive it. Passing a lambda directly as a FunctionRef arg is safe since the
 * lambda lives until the call returns, but storing a FunctionRef to a temporary lambda in a variable isn't.
 */
template <class RT, class ...ARGS> class FunctionRef<RT(ARGS...)>
{
  //============================================================================
  // Member Variables

  private: void *callable;
  private: RT (*caller)(void *callable, ARGS... args);


  //============================================================================
  // Constructor

  public: template <
    class C,
    class = std::enable_if_t<!std::is_same_v<std::remove_cv_t<std::remove_reference_t<C>>, FunctionRef>>
  > FunctionRef(C &&c) :
    callable(const_cast<void*>(static_cast<void const*>(std::addressof(c)))),
    caller(&FunctionRef::call<std::remove_reference_t<C>>)
  {
  }


  //============================================================================
  // Operators

  public: RT operator()(ARGS... args) const
  {
    return this->caller(this->callable, std::forward<ARGS>(args)...);
  }


  //============================================================================
  // Member Functions

  private: template <class C> static RT call(void *callable, ARGS... args)
  {
    return (*static_cast<C*>(callable))(std::forward<ARGS>(args)...);
  }

}; // class

} // namespace

#endif
