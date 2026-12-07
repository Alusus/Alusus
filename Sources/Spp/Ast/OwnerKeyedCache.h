/**
 * @file Spp/Ast/OwnerKeyedCache.h
 * Contains the header of class Spp::Ast::OwnerKeyedCache.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SPP_AST_OWNERKEYEDCACHE_H
#define SPP_AST_OWNERKEYEDCACHE_H

namespace Spp::Ast
{

/**
 * @brief Caches a value looked up relative to a node's owner.
 * @ingroup spp_ast
 *
 * Built-in types read their template vars (e.g. the content type of a pointer) by looking them up from their owner,
 * which is the template instance holding those vars. The vars of an instance don't change after the instance is
 * created, so the result is cached and only looked up again if the node is moved to a different owner. A failed
 * lookup throws and leaves the cache untouched, so it's retried on the next call.
 */
template <class T> class OwnerKeyedCache
{
  //============================================================================
  // Member Variables

  private: Core::Ast::Node const *owner = 0;
  private: T value = T();


  //============================================================================
  // Member Functions

  public: template <class F> T get(Core::Ast::Node const *currentOwner, F lookup)
  {
    if (currentOwner == 0 || currentOwner != this->owner) {
      this->value = lookup();
      this->owner = currentOwner;
    }
    return this->value;
  }

}; // class

} // namespace

#endif
