#include "core/LocalScope.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "core/Assignment.h"
#include "core/Builtins.h"
#include "core/Expression.h"
#include "core/ModuleInstantiation.h"
#include "core/NativeFallbacks.h"
#include "core/UserModule.h"
#include "core/function.h"
#include "core/node.h"
#include "utils/printutils.h"

void LocalScope::addModuleInst(const std::shared_ptr<ModuleInstantiation>& modinst)
{
  assert(modinst);
  this->moduleInstantiations.push_back(modinst);
}

namespace {

const char *const FALLBACK_DECLARATION = "__native_fallbacks__";

/*
 * The names a scope has offered as portability fallbacks.
 *
 * Read straight off the AST rather than evaluated: this is a declaration, not
 * a computation, and reading it at parse time is what lets the decision be
 * made before anything is looked up. A list that is not written out in full is
 * therefore not a list we can honour, and saying so is better than silently
 * leaving the channel off -- the whole point of moving off the old
 * filename-matched guard.
 */
std::vector<std::string> declaredFallbacks(const AssignmentList& assignments)
{
  std::vector<std::string> names;
  for (const auto& assignment : assignments) {
    if (assignment->getName().str() != FALLBACK_DECLARATION) {
      continue;
    }
    const auto *list = dynamic_cast<const Vector *>(assignment->getExpr().get());
    if (!list) {
      LOG(message_group::Warning, assignment->location(), "",
          "%1$s must be a list of names written out in full, for example [\"dim\", \"part\"]. "
          "It was ignored, so the fallbacks defined here stay in force.",
          FALLBACK_DECLARATION);
      continue;
    }
    for (const auto& child : list->getChildren()) {
      const auto *name = dynamic_cast<const Literal *>(child.get());
      if (name && name->isString()) {
        names.push_back(name->toString());
      } else {
        LOG(message_group::Warning, assignment->location(), "",
            "%1$s takes names written as strings; an entry that was not one has been ignored.",
            FALLBACK_DECLARATION);
      }
    }
  }
  return names;
}

}  // namespace

void LocalScope::addModule(const std::shared_ptr<class UserModule>& module)
{
  assert(module);
  /*
   * Bound unconditionally. Whether a definition stands aside for a builtin is
   * settled once the scope is complete -- see resolveNativeFallbacks() -- and
   * cannot be decided here, because the declaration that waives it may not
   * have been parsed yet.
   */
  this->modules.insert_or_assign(Identifier(module->name), module);
  this->astModules.emplace_back(module->name, module);
}

void LocalScope::resolveNativeFallbacks()
{
  const std::vector<std::string> declared = declaredFallbacks(this->assignments);
  const auto& builtinModules = Builtins::instance().getModules();

  IdentifierMap<std::shared_ptr<UserModule>> rebound;
  bool waived_any = false;

  for (const auto& entry : this->astModules) {
    const std::string& name = entry.first;
    const bool native = builtinModules.find(Identifier(name)) != nullptr;
    const bool offered = std::find(declared.begin(), declared.end(), name) != declared.end();

    /*
     * Offered as a fallback for a name we implement: leave it unbound so calls
     * reach the builtin. A name offered that we do NOT implement binds
     * normally, which is what lets a shim written for a later binary keep
     * working on this one.
     */
    if (native && offered) {
      NativeFallbacks::instance().recordWaived(name);
      waived_any = true;
      continue;
    }

    /*
     * Bound over a name we implement, without offering itself. Perfectly
     * legal -- it is their module and they are welcome to it -- and silent
     * until somebody asks for the channel it displaced.
     */
    if (native) {
      NativeFallbacks::instance().recordShadow(name, entry.second->location());
    }
    rebound.insert_or_assign(Identifier(name), entry.second);
  }

  /* Untouched unless something was actually waived, so the ordinary model
   * pays nothing for a mechanism it never invoked. */
  if (waived_any) {
    this->modules = std::move(rebound);
  }
}

void LocalScope::addFunction(const std::shared_ptr<class UserFunction>& func)
{
  assert(func);
  const Identifier name(func->name);
  this->functions.insert_or_assign(name, func);
  this->function_bits |= name.bit();
  this->astFunctions.emplace_back(func->name, func);
}

void LocalScope::addAssignment(const std::shared_ptr<Assignment>& assignment)
{
  this->assignments.push_back(assignment);
}

template <>
std::optional<UserFunction *> LocalScope::lookup(const Identifier& name) const
{
  if (const auto *search = this->functions.find(name)) {
    return search->get();
  }
  return {};
}

template <>
std::optional<UserModule *> LocalScope::lookup(const Identifier& name) const
{
  if (const auto *search = this->modules.find(name)) {
    return search->get();
  }
  return {};
}

void LocalScope::print(std::ostream& stream, const std::string& indent, const bool inlined) const
{
  for (const auto& f : this->astFunctions) {
    f.second->print(stream, indent);
  }
  for (const auto& m : this->astModules) {
    m.second->print(stream, indent);
  }
  for (const auto& assignment : this->assignments) {
    assignment->print(stream, indent);
  }
  for (const auto& inst : this->moduleInstantiations) {
    inst->print(stream, indent, inlined);
  }
}

std::shared_ptr<AbstractNode> LocalScope::instantiateModules(
  const std::shared_ptr<const Context>& context, const std::shared_ptr<AbstractNode>& target) const
{
  for (const auto& modinst : this->moduleInstantiations) {
    const auto node = modinst->evaluate(context);
    if (node) {
      target->children.push_back(node);
    }
  }
  return target;
}

std::shared_ptr<AbstractNode> LocalScope::instantiateModules(
  const std::shared_ptr<const Context>& context, const std::shared_ptr<AbstractNode>& target,
  const std::vector<size_t>& indices) const
{
  for (size_t index : indices) {
    assert(index < this->moduleInstantiations.size());
    const auto node = moduleInstantiations[index]->evaluate(context);
    if (node) {
      target->children.push_back(node);
    }
  }
  return target;
}
